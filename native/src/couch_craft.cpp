#include "party_seats.h"
#include "party_rules.h"
#include "party_ping.h"
#include "couch_requests.h"
#include "couch_stations.h"
// Independent station panels. Only Y invokes the global native menu.
#include "couch_craft.h"
#include "couch_companion.h"
#include "phone_transport.h"
#include "couch_filter.h"
#include "couch.h"
#include "puppet.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include "log.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <vector>

namespace coop::couch_craft {
namespace {
using namespace yyc;
constexpr int kFurnace=109;
constexpr int kStructureIndex=0x836, kStructures=0x83E;
constexpr int kStructureOutputs=8;
constexpr uint32_t kStationRecipes=0x0070D250; // StructureItemsFilterForGear(index)
constexpr int kCrafting=0x146;
constexpr int kOriginal=0x149, kDuration=0x14C, kUiCrafting=215; // stations.cpp
constexpr int kTimer=0x14D, kTimerTarget=0x14E;
constexpr int kMaxBatch=10;
constexpr int kFurnaceMax=100;
constexpr int kRows=4;
constexpr uint32_t kMaxCraft=0x008406F0; // GetItemMaxCraftAmount(item)
constexpr uint32_t kItemGet=0x006C5F10;
constexpr uint32_t kItemCount=0x006AB090;
using Cost=std::vector<std::pair<int,int>>;
struct Recipe {
    int item;
    std::string name;
    int available=0;
    Cost cost;
    int expectedDuration=0;
    std::vector<int> stock;
    bool recognized=false;
    int batchLimit=kMaxBatch;
    bool native=false;
    bool concealed=false;
};
struct Candidate {
    int id=kNoOne, object=kNoOne;
    double x=0,y=0;
};
struct Job {
    int item=-1,runs=0;
    double fraction=-1;
    std::string label;
};
struct Machine {
    Candidate target;
    Job job;
    std::string name;
    int owner=0;
};
struct Workshop {
    bool open=false,partial=false;
    int row=0,axis=0,tick=0,idle=0;
    std::vector<Machine> machines;
};
// Only remember identities. Prices, stock, queue and confirmation always
// come from the live station again. Keys use the actual seat, not its lane.
std::map<int,int> lastRecipe[5];
struct Order {
    Candidate target;
    int seat,item,runs;
    unsigned generation;
    std::string label;
    bool alert;
};
std::map<int,Order> orders;
// A station returning to idle does not prove that an item was collected.
// Keep its notification short and tied to the original player and machine.
struct FreeStation { Order order{}; ULONGLONG until=0; };
FreeStation recentlyFree[5]{};
void RememberFree(const Order& o) {
    recentlyFree[o.seat]={o,GetTickCount64()+6500};
}
// The native queue holds just one job. A follow-up is a session-only order.
enum class Phase { Browse, Status, Next, Waiting };
// These snapshots contain data only. They are never passed to the order path.
struct Plan {
    Recipe recipe{};
    int quantity=1;
    int unlocked=-1;
    std::vector<std::string> names;
    std::string station;
};
struct Book {
    bool open=false,list=false,nativeCatalog=false;
    bool stockView=false,stockRead=false;
    std::map<int,int> pack;
    Workshop workshop;
    bool quantityNeutral=false;
    std::vector<Recipe> entries;
    int row=0,axis=0,tick=0,held=0,page=0,link=0;
    Plan selection;
    std::vector<Plan> parents;
    std::vector<int> links;
};
struct Need {
    std::string name;
    int item,have,required;
};
struct Shopping {
    std::vector<Need> rows;
    std::vector<std::string> lines;
};
Plan goals[2];
bool suspended=false;
Shopping lists[3]; // P1, P2, both. Each pad chooses its own HUD.
bool combined[2]{};
const Shopping& List(int owner) { return lists[combined[owner-1]?2:owner-1]; }
struct Panel {
    Candidate target;
    Phase phase=Phase::Browse;
    int row=0;
    int quantity=1;
    int previewed=0;
    unsigned previewEpoch=0;
    int previewDevice=-1;
    bool batchChord=false;
    int tick=0,catalogTicks=0;
    int axis=0;
    int warning=0;
    bool batchChanged=false;
    bool nativeCatalog=false;
    bool phoneHidden=false,keepOnTv=false;
    std::string name;
    std::vector<Recipe> recipes;
    catalogue::Tabs tabs;
    Job job;
    Book book;
};
Panel hostPanel, panel;
Panel& ForOwner(int owner) { return owner==1 ? hostPanel : panel; }
struct Deferred {
    Candidate target;
    Job job;
    Recipe recipe{};
    int quantity=1, host=kNoOne, actor=kNoOne, slot=-1;
    unsigned roster=0, focus=0;
    bool background=false, paying=false;
};
Deferred deferred[party::capacity+1];
Deferred& Pending(int owner) { return deferred[party::Owner(owner)]; }
// Keep only plain numbers, strings and copied costs. No borrowed GML values
// or instance pointers may survive the frame. Never persist observed recipes.
struct Reminder {
    Candidate target;
    int item=-1;
    std::string label,status;
};
Reminder reminders[2];
struct ReturnPoint {
    Candidate target;
    int item=-1;
};
ReturnPoint bookmarks[2];
#ifdef COUCH_FOUR
// lists[2] is a single team shopping list. All other guest state, including
// the tab positions inside each panel, follows the selected actor.
party::GuestBank couch_craftgoalsSeats(goals[1],lists[1],combined[1],panel,reminders[1],bookmarks[1]);
#endif
// A cross-seat lookup must not switch banks during a draw or payment.
// While P3 or P4 is live, its backing cell holds P2. References returned
// here are confined to this game-thread scope.
template<class T> T& AtSeat(T& live,int who) {
#ifdef COUCH_FOUR
    const int current=party::Seat();
    if(who!=current) return std::get<T>(couch_craftgoalsSeats.stored[(who==2?current:who)-3]);
#else
    (void)who;
#endif
    return live;
}
int LastSeat() {
#ifdef COUCH_FOUR
    if(party::Extended()) return 4;
#endif
    return 2;
}
bool Included(int who) {return LastSeat()==2 || party::Joined(who);}
Plan& GoalFor(int who){return who==1?goals[0]:AtSeat(goals[1],who);}
Panel& StationFor(int who){return who==1?hostPanel:AtSeat(panel,who);}
bool AnyGoals() {
    for(int who=1;who<=LastSeat();++who)
        if(Included(who) && !GoalFor(who).recipe.cost.empty()) return true;
    return false;
}
bool OtherQueued(int seat,int id) {
    for(int who=1;who<=LastSeat();++who) {
        if(who==seat || !Included(who)) continue;
        const auto& partner=deferred[who];
        if(partner.target.id==id && partner.roster==party::revision) return true;
    }
    return false;
}
bool PartnerQueued(int owner,int id) { return OtherQueued(party::Owner(owner),id); }
// Zero excludes no seat. The last native run can finish just before the
// guest's queued payment, while the station is still reserved.
bool Reserved(int id) { return OtherQueued(0,id); }
unsigned polling=0;
using Counts=std::map<int,int>;
struct Observation {
    bool menu=false;
    int probe=0;
    int requested=kNoOne;
    int timeout=0;
    int owner=1;
    std::vector<Candidate> stations;
    Counts before,partner;
};
Observation observation;
std::map<int,std::vector<Recipe>> learned;
struct SingleProof {
    Candidate station;
    int item,held,duration;
    Cost price;
};
std::map<int,SingleProof> singles;

std::string Kind(CInstance* station) {
    if(!station || IsDeactivated(station)) return {};
    RValue arg=Real(GetBuiltinReal(station,va::YYVar_object_index)), name{};
    if(arg.real==kFurnace) return "furnace";
    CallBuiltin("object_get_name",station,1,&arg,&name);
    auto key=ToString(name);
    Free(&name);
    const auto* e=stations::Match(int(arg.real),key);
    return e && e->route==stations::Route::Craft ? e->label : std::string{};

}

int Integer(double n) { return n>=0 && n<=1000000000 && n==std::floor(n) ? int(n) : -1; }

int TotalCost(int per,int quantity) {
    if(per<=0 || quantity<=0 || per>(std::numeric_limits<int>::max)()/quantity) return -1;
    return per*quantity;
}

bool BasicFurnace(int item,const Cost& cost) {
    if(item==4) return cost.size()==1 && cost[0]==std::make_pair(0,2);
    return item>=23 && item<=25 && cost.size()==2 &&
           cost[0]==std::make_pair(item-22,2) && cost[1]==std::make_pair(4,1);
}

int Read(CInstance* first,uint32_t scriptId,int item,int field=-1) {
    RValue arg=Real(item), key=Real(field), out{};
    out.kind=kUndefined;
    RValue* args[]={&arg,&key};
    At<ScriptFn>(scriptId)(first,first,&out,field<0?1:2,args);
    const double n=(IsNumber(out) || (out.kind & kKindMask)==kBool) ? ToReal(out) : -1;
    Free(&out);
    // Some native cap calculations return a ratio. Whole units only.
    return Integer(scriptId==kMaxCraft ? std::floor(n) : n);
}

int Length(CInstance* first,RValue& array) {
    if ((array.kind & kKindMask)!=kArray) return 0;
    RValue len{};
    const int size=CallBuiltin("array_length_1d",first,1,&array,&len) && IsNumber(len) ? Integer(ToReal(len)) : 0;
    Free(&len);
    return size;
}

// The Data object's recipe table stores flat material/quantity pairs. Read
// the raw table, not a localised description or the ItemGet display result.
Cost Ingredients(CInstance* first,int item,bool extended=false,bool requireFields=false,bool native=false) {
    const int data=Integer(CallReal(first,"instance_find",{2,0}));
    if (data<=0 || item<0) return {};
    RValue items{};
    Cost cost;
    const int rows=GetVar(data,0x5CC,&items) ? Length(first,items) : 0;
    if (item<rows && rows<=65536) {
        auto row=ArrayElement(&items,item);
        if (Length(first,row)>(requireFields?12:6)) {
            auto recipe=ArrayElement(&row,6);
            const int n=Length(first,recipe);
            if (n>=2 && n<=(native?24:12) && n%2==0) {
                for (int i=0;i<n;i+=2) {
                    const auto material=ArrayElement(&recipe,i);
                    const auto amount=ArrayElement(&recipe,i+1);
                    const int id=IsNumber(material)?Integer(ToReal(material)):-1;
                    const int qty=IsNumber(amount)?Integer(ToReal(amount)):-1;
                    // Only three known sigil recipes exceed the normal
                    // bound, and only on their matching bulk ingredient.
                    const bool bulkSigil=(item==237 && id==10) || (item==238 && id==9) ||
                                         (item==240 && id==56);
                    if (id<0 || id>=rows || id==item || qty<1 || qty>(native?10000:bulkSigil?500:100) ||
                        std::any_of(cost.begin(),cost.end(),[&](auto v){return v.first==id;})) {
                        cost.clear(); break;
                    }
                    cost.emplace_back(id,qty);
                }
            }
        }
    }
    Free(&items);
    // Other recipes need either a matching catalog entry or a verified batch.
    if(extended) return cost;
    if(BasicFurnace(item,cost)) return cost;
    return {};
}

// A material signature is only a way to recognize ordinary repeatable jobs.
// The game supplies all amounts. Never derive them from a display label or
// a guide, and never rely on a numeric id alone. Some outputs (e.g. steel)
// have a different item row when made with a flower press.
struct Supply {
    const char* station;
    int item;
    const char* name;
    std::vector<int> materials;
};
const Supply supplies[]={
    {"furnace",28,"steel",{24,25,4}},
    {"furnace",39,"royal steel",{28,31,32,33,34,4}},
    {"furnace",30,"glass",{22,4}},
    {"furnace",69,"bread",{37,4}},
    {"furnace",82,"cooked fish",{67,4}},
    {"furnace",83,"cooked meat",{62,4}},
    {"forge",111,"coin",{25}},
    {"forge",110,"key",{24,25}},
    {"forge",84,"arrow",{0,1}},
    {"forge",112,"bottle",{30,20}},
    {"sewing station",20,"thread",{7}},
    {"sewing station",27,"leather",{21,20}},
    {"sewing station",40,"royal clothing",{27,31,32,33,34,20}},
    {"mill",37,"flour",{36}},
    {"mill",57,"sugar",{56}},
    {"mill",58,"cheese",{61}},
    {"mill",59,"mayo",{60}},
    {"mill",87,"animal feed",{6,10,8}},
    {"mill",103,"tree sapling",{55}},
    {"mill",104,"cotton seeds",{7}},
    {"mill",105,"beet seeds",{56}},
    {"mill",106,"wheat seeds",{36}},
    {"mill",107,"pepper seeds",{65}},
    {"mill",108,"pumpkin seeds",{66}},
    {"mill",233,"berry seeds",{54}},
    {"mill",218,"animal lure",{87,211}},
    {"cookpot",72,"sushi",{68,67}},
    {"cookpot",75,"fruit salad",{54,55,64}},
    {"cookpot",73,"soup",{61,56,66}},
    {"cookpot",77,"meat skewer",{83,65}},
    {"cookpot",76,"ice cream",{61,57}},
    {"cookpot",71,"cookies",{37,57}},
    {"cookpot",70,"pizza",{58,69}},
    {"cookpot",74,"sandwich",{69,58,59}},
    {"inscription table",26,"paper",{0,6}},
    {"inscription table",44,"green pigment",{64,68,10}},
    {"inscription table",45,"purple pigment",{56,13,15}},
    {"inscription table",97,"sage scroll",{26,44,63}},
    {"inscription table",98,"builder scroll",{26,45,11}},
    {"inscription table",99,"druid scroll",{26,44,18}},
    {"inscription table",100,"wizard scroll",{26,45,17}},
    {"inscription table",101,"miner scroll",{26,45,28}},
    {"inscription table",102,"demon scroll",{26,45,19}},
    {"cauldron",85,"bomb",{10,24,4}},
    {"cauldron",88,"healing potion",{6,55,36,11}},
    {"cauldron",89,"thunderstrike",{33,16,66,11}},
    {"cauldron",90,"ana's delight",{32,57,6,14}},
    {"cauldron",91,"liquid luck",{34,13,9,12}},
    {"cauldron",92,"wisdom draught",{34,26,56,12}},
    {"cauldron",93,"mandragora",{32,15,64,14}},
    {"cauldron",94,"bloodfury cocktail",{31,85,65,17}},
    {"cauldron",95,"dragon philtre",{31,18,28,17}},
    {"cauldron",96,"greedy mixture",{33,27,13,11}},
    {"flower press",186,"landfill",{22,8}},
    {"sigil maker",237,"slime sigil",{42,10,211}},
    {"sigil maker",238,"skull sigil",{214,9,211}},
    {"sigil maker",240,"beet sigil",{215,56,211}},
    {"factory",38,"plastic",{40,35,4}},
    {"factory",41,"fiberglass",{30,38}},
    {"factory",42,"electronics",{39,210,16}},
    {"factory",314,"nuclear fuel cell",{311,312}},
    {"factory",315,"nuclear machinery",{215,314,313}},
    {"spirit forge",191,"great skull",{9}},
    {"spirit forge",214,"void steel",{42,212,191}},
    {"spirit forge",215,"cosmic steel",{214,213,211}}
};

bool Unlocked(CInstance* first,int item) {
    return Read(first,kItemGet,item,12)==1;
}
bool CatalogEntry(CInstance* first,const Supply& spec,Recipe& result) {
    if(!Unlocked(first,spec.item)) return false;
    auto cost=Ingredients(first,spec.item,true,true);
    if(cost.size()!=spec.materials.size() || !std::all_of(cost.begin(),cost.end(),[&](auto v){
        return std::find(spec.materials.begin(),spec.materials.end(),v.first)!=spec.materials.end();
    })) return false;
    auto label=couch_items::Label(first,spec.item);
    for(char& c:label) if(c>='A' && c<='Z') c=char(c+('a'-'A'));
    if(label!=spec.name) return false;
    const int time=Read(first,kItemGet,spec.item,7);
    if(time<=0 || time>3600) return false;
    result={spec.item,std::move(label),0,std::move(cost),time,{},true};
    return true;
}
void AddSupplies(CInstance* first,Panel& ui) {
    for (const auto& spec:supplies) {
        Recipe row{};
        if(ui.name==spec.station && CatalogEntry(first,spec,row))
            ui.recipes.push_back(std::move(row));
    }
}

bool Idle(CInstance* first,int station) {
    RValue job{};
    bool idle=false;
    const int size=GetVar(station,kCrafting,&job)?Length(first,job):0;
    if(size==2) {
        const auto item=ArrayElement(&job,0), runs=ArrayElement(&job,1);
        idle=IsNumber(item) && ToReal(item)==kNoOne && IsNumber(runs) && ToReal(runs)==0;
    }
    Free(&job);
    return idle;
}

bool Near(CInstance* second, CInstance* station) {
    if (!second || !station || IsDeactivated(station))
        return false;
    const double dx=GetBuiltinReal(second,va::YYVar_x)-GetBuiltinReal(station,va::YYVar_x);
    const double dy=GetBuiltinReal(second,va::YYVar_y)-GetBuiltinReal(station,va::YYVar_y);
    return stations::WithinRange(second,station,std::hypot(dx,dy));
}

Candidate Identify(CInstance* station) {
    return {Integer(GetBuiltinReal(station,va::YYVar_id)),
            Integer(GetBuiltinReal(station,va::YYVar_object_index)),
            GetBuiltinReal(station,va::YYVar_x),GetBuiltinReal(station,va::YYVar_y)};
}

bool Same(CInstance* station,const Candidate& wanted) {
    if(!station || IsDeactivated(station)) return false;
    const auto now=Identify(station);
    return now.id==wanted.id && now.object==wanted.object && now.x==wanted.x && now.y==wanted.y;
}

bool InReach(CInstance* first,CInstance* actor,const Candidate& target) {
    auto* station=FindInstance(target.id);
    return first && GetBuiltinReal(first,va::YYVar_room)==kRoomGame &&
        Same(station,target) && stations::Reachable(actor,target.id,target.x,target.y);
}

// Never read an out-of-bounds YYC array cell. A read can grow the array.
bool Running(CInstance* first,int station,int& item,int& runs) {
    RValue job{};
    bool ok=false;
    if(GetVar(station,kCrafting,&job) && Length(first,job)==2) {
        const auto value=ArrayElement(&job,0), count=ArrayElement(&job,1);
        item=IsNumber(value)?Integer(ToReal(value)):-1;
        runs=IsNumber(count)?Integer(ToReal(count)):-1;
        ok=item>=0 && item<=65535 && runs>=1;
    }
    Free(&job);
    return ok;
}

bool Matches(int id,int slot,int expected) {
    RValue v{};
    const bool match=GetVar(id,slot,&v) && IsNumber(v) && ToReal(v)==expected;
    Free(&v);
    return match;
}

double JobProgress(int id) {
    RValue timer{},target{};
    double ratio=-1;
    if(GetVar(id,kTimer,&timer) && IsNumber(timer) && GetVar(id,kTimerTarget,&target) && IsNumber(target)) {
        const double a=ToReal(timer),b=ToReal(target);
        if(b>0 && std::isfinite(b) && a>=0 && a<=b) ratio=a/b;
    }
    Free(&timer);
    Free(&target);
    return ratio;
}

struct StationRecipes {
    std::vector<int> repeatable, visible;
};
bool CopyItems(CInstance* first,RValue& values,std::vector<int>& ids) {
    if((values.kind&kKindMask)!=kArray) return false;
    RValue len{};
    const int count=CallBuiltin("array_length_1d",first,1,&values,&len) && IsNumber(len)?
        Integer(ToReal(len)):-1;
    Free(&len);
    if(count<0 || count>512) return false;
    for(int i=0;i<count;++i) {
        const auto value=ArrayElement(&values,i);
        const int id=IsNumber(value)?Integer(ToReal(value)):-1;
        if(id<0 || id>=65536) return false;
        if(std::find(ids.begin(),ids.end(),id)==ids.end()) ids.push_back(id);
    }
    return true;
}
bool ReadStationRecipes(CInstance* first,const Candidate& target,StationRecipes& out) {
    auto* station=FindInstance(target.id);
    if(!Same(station,target)) return false;
    RValue indexValue{};
    const int index=GetVar(target.id,kStructureIndex,&indexValue) && IsNumber(indexValue)?
        Integer(ToReal(indexValue)):-1;
    Free(&indexValue);
    if(index<0) return false;

    const int data=Integer(CallReal(first,"instance_find",{2,0}));
    if(data<=0) return false;
    RValue table{};
    const int count=GetVar(data,kStructures,&table)?Length(first,table):0;
    bool valid=false;
    if(index<count && count<=1024) {
        auto row=ArrayElement(&table,index);
        if(Length(first,row)>=15) {
            const auto object=ArrayElement(&row,1);
            // The structure index alone is insufficient if an object was
            // replaced or a different mod supplied the row for this ID.
            if(IsNumber(object) && ToReal(object)==target.object &&
               ToString(ArrayElement(&row,14))=="Forager") {
                auto values=ArrayElement(&row,kStructureOutputs);
                // The native row uses zero when it has no ordinary outputs.
                valid=(IsNumber(values) && ToReal(values)==0) || CopyItems(first,values,out.repeatable);
            }
        }
    }
    Free(&table);
    if(!valid || !Same(FindInstance(target.id),target)) return false;

    // CreateCraftingMenu uses this lookup before drawing the original menu.
    // It adds the next eligible gear upgrades and omits ones already queued.
    // Neither this query nor the checks below open the original menu.
    RValue value=Real(index), result{};
    result.kind=kUndefined;
    RValue* args[]={&value};
    At<ScriptFn>(kStationRecipes)(station,first,&result,1,args);
    const bool ok=(IsNumber(result) && ToReal(result)==0) || CopyItems(first,result,out.visible);
    Free(&result);
    return ok;
}
void AddNativeRecipes(CInstance* first,Panel& ui,const StationRecipes& entries) {
    for(int item:entries.visible) {
        const int unlocked=Read(first,kItemGet,item,12);
        if(unlocked==0) {
            // CreateCraftingMenu leaves locked slots in the native list
            // with a question-mark label and no identifiable item.
            ui.recipes.push_back({item,"???????",0,{},0,{},true,1,true,true});
            continue;
        }
        if(unlocked!=1) continue;
        auto cost=Ingredients(first,item,true,true,true);
        const int time=Read(first,kItemGet,item,7);
        if(cost.empty() || time<=0 || time>3600) continue;
        auto label=couch_items::Label(first,item);
        if(label.empty()) continue;
        for(auto& c:label) if(c>='A' && c<='Z') c=char(c+('a'-'A'));
        const bool repeatable=std::find(entries.repeatable.begin(),entries.repeatable.end(),item)!=entries.repeatable.end();
        const int limit=ui.target.object==kFurnace && BasicFurnace(item,cost)?kFurnaceMax:
            repeatable?kMaxBatch:1;
        ui.recipes.push_back({item,std::move(label),0,std::move(cost),time,{},true,limit,true});
    }
}

bool Tracked(const Panel& ui,const Reminder& reminder) {
    return reminder.target.id==ui.target.id && reminder.target.object==ui.target.object &&
           reminder.target.x==ui.target.x && reminder.target.y==ui.target.y && reminder.item==ui.job.item;
}

bool Tracking(const Panel& ui,int owner) { return Tracked(ui,reminders[owner-1]); }
bool MatchesOrder(const Order& o,const Candidate& target,int item,int runs) {
    return o.target.id==target.id && o.target.object==target.object &&
           o.target.x==target.x && o.target.y==target.y && o.item==item && runs<=o.runs &&
           Included(o.seat) && party::roster[o.seat].generation==o.generation;
}
bool AutoAlert(const Panel& ui,int owner) {
    const int seat=party::Owner(owner);
#ifdef COUCH_FOUR
    if(!home::Config().personal[seat-1].production) return false;
#endif
    const auto it=orders.find(ui.target.id);
    return it!=orders.end() && it->second.alert && it->second.seat==seat &&
           MatchesOrder(it->second,ui.target,ui.job.item,ui.job.runs);
}
void PollOrders(CInstance* first) {
    // At most one notice per seat per poll, and no "completed" claim for
    // cancelled jobs. A visible status card or manual watch owns its alert.
    int freeCount[5]{};
    std::string labels[5];
    for(auto it=orders.begin();it!=orders.end();) {
        auto& o=it->second;
        auto* station=FindInstance(o.target.id);
        if(station && IsDeactivated(station)) {++it;continue;}
        if(Same(station,o.target) && MatchesOrder(o,o.target,o.item,o.runs)) {
            int item=0,runs=0;
            if(Running(first,o.target.id,item,runs)) {
                if(MatchesOrder(o,o.target,item,runs)) {o.runs=runs;++it;continue;}
            } else if(Idle(first,o.target.id)) {
                if(Reserved(o.target.id)) {++it;continue;}
                RememberFree(o);
                const auto& p=StationFor(o.seat);
                const auto& watch=o.seat==1?reminders[0]:AtSeat(reminders[1],o.seat);
                if(o.alert && p.target.id!=o.target.id && watch.target.id!=o.target.id) {
                    ++freeCount[o.seat];
                    labels[o.seat]=o.label;
                }
            }
        }
        it=orders.erase(it);
    }
    for(int s=1;s<=LastSeat();++s) if(freeCount[s]) {
#ifdef COUCH_FOUR
        if(!home::Config().personal[s-1].production) continue;
#endif
        const auto msg=freeCount[s]==1?labels[s]+"   station free":std::to_string(freeCount[s])+" stations free";
        party::As(s,[&]{home::Notify(msg,party::Lane(s));});
    }
}
void ScanWorkshop(CInstance* first,Workshop& board) {
    const int selected=board.machines.empty()?-1:board.machines[board.row].target.id;
    board.machines.clear();
    board.partial=false;
    board.tick=board.idle=board.row=0;
    // Do this only while the board is open. Cap work on automation-heavy
    // islands, and never cache a pointer or walk an unverified object type.
    int budget=256;
    for(const auto& type:stations::entries) {
        if(type.route!=stations::Route::Craft) continue;
        const int n=Integer(CallReal(first,"instance_number",{double(type.object)}));
        if(n<0 || n>budget) board.partial=true;
        for(int i=0;i<n && budget>0;++i,--budget) {
            const int id=Integer(CallReal(first,"instance_find",{double(type.object),double(i)}));
            auto* p=id>0?FindInstance(id):nullptr;
            if(!p || IsDeactivated(p)) continue;
            const auto target=Identify(p);
            if(target.id!=id || target.object!=type.object || !std::isfinite(target.x) ||
               !std::isfinite(target.y) || Kind(p).empty()) continue;
            int item=0,runs=0;
            if(!Running(first,id,item,runs)) {
                if(Idle(first,id)) ++board.idle;
                continue;
            }
            const auto it=orders.find(id);
            const int owner=it!=orders.end() && MatchesOrder(it->second,target,item,runs)?it->second.seat:0;
            if(id==selected) board.row=int(board.machines.size());
            board.machines.push_back({target,{item,runs,JobProgress(id),couch_items::Label(first,item)},type.label,owner});
        }
    }
}
bool RefreshCatalog(CInstance* first,Panel& ui);
bool Refresh(CInstance* first,Panel& ui);
void WorkshopStep(CInstance* first,Panel& ui,const couch_input::Pad& pad,int owner) {
    auto& w=ui.book.workshop;
    if(pad.pressed&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_LEFT_THUMB|XINPUT_GAMEPAD_START)) {
        ui.book={};
        ui.tabs.tilted=true;
        ui.axis=pad.y<-.6?-1:pad.y>.6?1:0;
        ui.previewed=0;
        if(ui.phase!=Phase::Status) {
            const int shown=ui.quantity;
            if(!RefreshCatalog(first,ui)) Refresh(first,ui);
            ui.batchChanged|=shown!=ui.quantity;
        }
        return;
    }
    if(++w.tick>=45) {ScanWorkshop(first,w);return;}
    const int n=int(w.machines.size());
    if(!n) return;
    const int axis=pad.y<-.6?-1:pad.y>.6?1:0;
    int delta=axis!=w.axis?axis:0;
    w.axis=axis;
    if(pad.pressed & XINPUT_GAMEPAD_DPAD_UP) delta=-1;
    if(pad.pressed & XINPUT_GAMEPAD_DPAD_DOWN) delta=1;
    if(pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) delta=-4;
    if(pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) delta=4;
    if(delta) {w.row=(w.row+n*4+delta)%n;return;}
    if(pad.pressed!=XINPUT_GAMEPAD_X || (pad.down&~(XINPUT_GAMEPAD_X|couch_input::kLT))) return;
    const auto& m=w.machines[w.row];
    int item=0,runs=0;
    if(!Same(FindInstance(m.target.id),m.target) || !Running(first,m.target.id,item,runs) ||
       item!=m.job.item || runs>m.job.runs) {ScanWorkshop(first,w);return;}
    if(home::Config().hud && party::Mark(party::Owner(owner),kRoomGame,m.target.x,m.target.y))
        home::Notify("station marked",owner);
}
void PollReminders(CInstance* first) {
    // Nothing here writes a queue or gives rewards. An empty queue could mean
    // cancellation, so announce only that the station is free.
    for(int who=1;who<=LastSeat();++who) {
        if(!Included(who)) continue;
        auto& r=who==1?reminders[0]:AtSeat(reminders[1],who);
        if(r.item<0 || Tracked(StationFor(who),r)) continue;
        auto* station=FindInstance(r.target.id);
        if(station && IsDeactivated(station)) {r.status.clear();continue;}
        if(!Same(station,r.target)) { r={}; continue; }
        int item=0,runs=0;
        if(Running(first,r.target.id,item,runs) && item==r.item) {
            // A watched job gets a quiet progress line in the existing
            // HUD rotation. No recurring popups and no promised rewards.
            r.status=r.label+"   "+std::to_string(runs)+" left";
            const auto part=JobProgress(r.target.id);
            if(part>=0) r.status+="   "+std::to_string(int(part*100))+"%";
            continue;
        }
        if(Reserved(r.target.id)) continue;
        if(Idle(first,r.target.id)) party::As(who,[&]{
            const auto& local=reminders[party::Lane(who)-1];
            home::Notify(local.label+"   station free",party::Lane(who));
        });
        r={};
    }
}

void Watch(CInstance* first,CInstance* second,int id) {
    auto& candidates=observation.stations;
    if(id<=0 || std::any_of(candidates.begin(),candidates.end(),[&](auto v){return v.id==id;})) return;
    auto* station=FindInstance(id);
    if((!Near(first,station) && !Near(second,station)) || Kind(station).empty() || !Idle(first,id)) return;
    candidates.push_back(Identify(station));
}

// Verify the entire bag, including stacks disappearing on the last debit.
// Vault-funded, discounted or unrelated concurrent changes don't qualify.
bool Paid(const Counts& before,const Counts& after,const Cost& cost,int runs) {
    Counts expected=before;
    for(auto [id,qty]:cost) {
        auto it=expected.find(id);
        const int needed=TotalCost(qty,runs);
        if(it==expected.end() || needed<0 || it->second<needed) return false;
        it->second-=needed;
        if(!it->second) expected.erase(it);
    }
    return expected==after;
}

// Two separate, paid single crafts at the same explicitly selected station
// can demonstrate a repeatable backpack supply. Require the previous output
// to have entered the bag in between. Never infer a multi-run allowance.
bool RepeatedSingle(const Candidate& target,int item,int duration,const Cost& cost) {
    if(observation.requested!=target.id) return false;
    const auto prior=singles.find(target.id);
    const auto stack=observation.before.find(item);
    const int held=stack==observation.before.end()?0:stack->second;
    if(prior!=singles.end()) {
        const auto& proof=prior->second;
        if(proof.item==item && proof.held<held && proof.duration==duration &&
           proof.price==cost && Same(FindInstance(target.id),proof.station)) {
            singles.erase(prior);
            return true;
        }
    } else if(singles.size()>=64) singles.erase(singles.begin());
    singles[target.id]={target,item,held,duration,cost};
    return false;
}

void Learn(CInstance* first,CInstance* second) {
    if(observation.stations.empty()) return;
    int item=0,runs=0;
    const Candidate* found=nullptr;
    for(const auto& candidate:observation.stations) {
        auto* station=FindInstance(candidate.id);
        if(!Same(station,candidate) || (!Near(first,station) && !Near(second,station)) || Kind(station).empty()) return;
        if(Idle(first,candidate.id)) continue;
        if(found || !Running(first,candidate.id,item,runs)) return;
        found=&candidate;
    }
    if(!found || runs<1 || runs>1000 || !Matches(found->id,kOriginal,item)) return;
    const bool builtIn=found->object==kFurnace && (item==4 || (item>=23 && item<=25));
    const bool guestSpend=observation.owner==2 && observation.requested==found->id &&
        !observation.partner.empty() && couch_input::SharedMenu() && home::Config().bags &&
        observation.partner==home::Data().items;
    if(builtIn && !guestSpend) return;
    auto cost=Ingredients(first,item,!builtIn);
    Counts after;
    if(cost.empty() || !couch_items::Backpack(first,after) ||
       !Paid(observation.before,after,cost,runs) || Read(first,kItemGet,item,12)!=1) return;
    const int duration=Read(first,kItemGet,item,7);
    if(duration<=0 || duration>3600 || !Matches(found->id,kDuration,duration)) return;
    // The full menu already paid. Only attribute its exact backpack delta
    // to P2 for an explicit, uninterrupted handoff. No native writes, no
    // inference on a cancelled, vault-funded or mixed transaction.
    if(guestSpend) couch_items::ReconcileSpend(first,observation.before);
    if(builtIn || (runs==1 && !RepeatedSingle(*found,item,duration,cost))) return;
    singles.erase(found->id);
    auto& list=learned[found->object];
    auto it=std::find_if(list.begin(),list.end(),[&](const auto& r){return r.item==item;});
    if(runs==1 && it!=list.end()) return;
    Recipe recipe{item,couch_items::Label(first,item),0,std::move(cost),duration,{}};
    if(runs==1) recipe.batchLimit=1;
    if(it!=list.end()) *it=std::move(recipe);
    else if(list.size()<64) {
        list.push_back(std::move(recipe));
        home::Notify("lt+a   repeat recipe",observation.owner);
        Log("couch: observed native station %d item %d runs %d duration %d",found->object,item,runs,duration);
    }
}

// ItemCount includes accessible Vaults. Cache within a single read pass only,
// never across game ticks or between a displayed offer and its payment.
int IngredientCount(CInstance* first,int item,Counts* snapshot=nullptr) {
    if(!snapshot) return Read(first,kItemCount,item);
    auto [it,inserted]=snapshot->emplace(item,-1);
    if(inserted) it->second=Read(first,kItemCount,item);
    return it->second;
}

int Available(CInstance* first,const Recipe& recipe,std::vector<int>* stock=nullptr) {
    int n=Read(first,kMaxCraft,recipe.item);
    if(stock) stock->clear();
    for (const auto& entry:recipe.cost) {
        const int have=IngredientCount(first,entry.first);
        if(stock) stock->push_back(have);
        n=entry.second>0?(std::min)(n,have/entry.second):0;
    }
    return std::clamp(n,0,recipe.batchLimit);
}

bool Valid(CInstance* first,const Recipe& recipe) {
    return !recipe.cost.empty() &&
           Ingredients(first,recipe.item,recipe.expectedDuration>0,recipe.recognized,recipe.native)==recipe.cost &&
           Read(first,kItemGet,recipe.item,12)==1 &&
           (!recipe.expectedDuration || Read(first,kItemGet,recipe.item,7)==recipe.expectedDuration);
}

bool Refresh(CInstance* first,Panel& ui) {
    if(ui.recipes.empty()) {ui.tabs.rows.clear();return false;}
    const bool filtered=ui.tabs.mode!=catalogue::Tabs::All;
    const int start=filtered?0:ui.row/kRows*kRows;
    const int end=filtered?int(ui.recipes.size()):(std::min)(start+kRows,int(ui.recipes.size()));
    for(int i=start;i<end;++i) {
        auto& recipe=ui.recipes[i];
        if(Valid(first,recipe)) recipe.available=Available(first,recipe,&recipe.stock);
        else {
            recipe.available=0;
            recipe.stock.assign(recipe.cost.size(),-1);
        }
    }
    const bool changed=ui.tabs.Filter(int(ui.recipes.size()),ui.row,[&](int i){
        const auto& recipe=ui.recipes[i];
        if(ui.tabs.mode==catalogue::Tabs::All) return true;
        if(recipe.concealed) return false;
        return (recipe.available>0)==(ui.tabs.mode==catalogue::Tabs::Ready);
    });
    if(changed && filtered) {
        ui.previewed=ui.warning=0;
        ui.quantity=1;
        ui.batchChanged=false;
    }
    const int limit=(std::max)(1,ui.recipes[ui.row].available);
    // Keep an oversized request intact until the owner deliberately edits
    // it. A partner spending materials must not silently reduce an order.
    if(ui.quantity>kMaxBatch) {
        if(ui.quantity>limit) ui.previewed=0;
    } else ui.quantity=std::clamp(ui.quantity,1,limit);
    return filtered && changed;
}

void Collect(CInstance* first,Panel& ui,bool trace=false) {
    StationRecipes entries;
    ui.nativeCatalog=ReadStationRecipes(first,ui.target,entries);
    if(ui.nativeCatalog) {
        AddNativeRecipes(first,ui,entries);
        return;
    }
    if(ui.target.object==kFurnace) for (const int item : {4,23,24,25}) {
        auto cost=Ingredients(first,item,false);
        if(cost.empty() || !Unlocked(first,item)) continue;
        if(trace) for (auto ingredient:cost)
            Log("couch: recipe=%d needs %d of item %d",item,ingredient.second,ingredient.first);
        ui.recipes.push_back({item,couch_items::Label(first,item),0,cost,0,{},false,kFurnaceMax});
    }
    AddSupplies(first,ui);
    auto it=learned.find(ui.target.object);
    if(it!=learned.end()) for(const auto& row:it->second) {
        if(!Valid(first,row) || std::any_of(ui.recipes.begin(),ui.recipes.end(),
                [&](const auto& r){return r.item==row.item;})) continue;
        ui.recipes.push_back(row);
    }
}

void ListRecipes(CInstance* first,Panel& ui) {
    ui.recipes.clear();
    ui.tabs={};
    // A held aim when entering a station (including RT repeat) belongs
    // to the world. The next deliberate flick starts at the centre.
    ui.tabs.tilted=true;
    ui.row=0;
    ui.quantity=1;
    ui.previewed=0;
    ui.batchChord=false;
    ui.catalogTicks=0;
    Collect(first,ui,true);
    Refresh(first,ui);
}

// Stock changes and recipe unlocks are independent. Compare the actual
// offer, never its position or the transient amount of material in hand.
bool SameOffer(const Recipe& a,const Recipe& b) {
    return a.item==b.item && a.name==b.name && a.cost==b.cost &&
        a.expectedDuration==b.expectedDuration && a.recognized==b.recognized &&
        a.batchLimit==b.batchLimit && a.native==b.native && a.concealed==b.concealed;
}

bool RefreshCatalog(CInstance* first,Panel& ui) {
    ui.catalogTicks=0;
    Panel next;
    next.name=ui.name;
    next.target=ui.target;
    Collect(first,next);
    // Loss of structure data for one refresh must not replace the real
    // catalogue with the shorter fallback. An order still needs a fresh read.
    if(ui.nativeCatalog && !next.nativeCatalog) return false;
    ui.nativeCatalog=next.nativeCatalog;
    if(std::equal(next.recipes.begin(),next.recipes.end(),ui.recipes.begin(),ui.recipes.end(),SameOffer))
        return false;
    int row=0;
    bool preserve=false;
    if(!ui.recipes.empty()) {
        const auto& focus=ui.recipes[ui.row];
        for(size_t i=0;i<next.recipes.size();++i) if(next.recipes[i].item==focus.item) {
            row=int(i);
            preserve=SameOffer(next.recipes[i],focus);
            break;
        }
    }
    ui.recipes=std::move(next.recipes);
    // An empty follow-up has no selectable order. Restore the running-job
    // controls instead of showing the idle menu's invalid Y prompt.
    if(ui.recipes.empty() && ui.phase==Phase::Next) ui.phase=Phase::Status;
    ui.row=row;
    ui.previewed=ui.warning=0;
    if(!preserve) ui.quantity=1;
    const int shown=ui.quantity;
    Refresh(first,ui);
    ui.batchChanged=preserve && (ui.batchChanged || shown!=ui.quantity);
    return true;
}

// Read stock directly, including storage. A masked recipe may keep its
// place in the book or a pin, but it never reads or displays ingredients.
bool ReadPlan(CInstance* first,Plan& p,Counts* snapshot=nullptr) {
    auto& r=p.recipe;
    p.unlocked=-1;
    const int flag=Read(first,kItemGet,r.item,12);
    if(flag==0) {
        p.unlocked=0;
        r.stock.clear();
        return true;
    }
    if(flag!=1) return false;
    if(r.cost.empty() || Ingredients(first,r.item,r.expectedDuration>0,true,r.native)!=r.cost ||
       (r.expectedDuration && Read(first,kItemGet,r.item,7)!=r.expectedDuration)) return false;
    p.unlocked=1;
    r.stock.clear();
    const bool needNames=p.names.empty();
    for(auto [id,per]:r.cost) {
        if(needNames) p.names.push_back(couch_items::Label(first,id));
        r.stock.push_back(IngredientCount(first,id,snapshot));
    }
    return true;
}

int Short(const Plan& p,size_t index) {
    const int have=p.recipe.stock[index];
    const int total=TotalCost(p.recipe.cost[index].second,p.quantity);
    return have<0 || total<0 ? -1 : (std::max)(0,total-have);
}

// Add requirements, never stock or precomputed shortages. A shared
// stack that covers either request alone might not cover both together.
void UpdateGoals(CInstance* first) {
    Counts stock;
    for(int who=1;who<=LastSeat();++who) if(Included(who)) {
        auto& p=GoalFor(who);
        if(!p.recipe.cost.empty() && !ReadPlan(first,p,&stock)) p={};
    }
    for(int view=0;view<=LastSeat();++view) {
        if(view && !Included(view)) continue;
        auto& list=view==0?lists[2]:view==1?lists[0]:AtSeat(lists[1],view);
        list={};
        std::string prefix="team   ";
        bool unknown=false;
        for(int who=1;who<=LastSeat();++who) {
            if(!Included(who) || (view && view!=who)) continue;
            const auto& p=GoalFor(who);
            const auto& r=p.recipe;
            if(r.cost.empty() || p.unlocked!=1) continue;
            if(view) prefix=r.name+" x"+std::to_string(p.quantity)+"   ";
            for(size_t j=0;j<r.cost.size();++j) {
                auto [id,per]=r.cost[j];
                const int total=TotalCost(per,p.quantity);
                auto row=std::find_if(list.rows.begin(),list.rows.end(),[&](const Need& m){return m.item==id;});
                if(row==list.rows.end()) list.rows.push_back({p.names[j],id,r.stock[j],total});
                else if(total<0 || row->required<0 || row->required>(std::numeric_limits<int>::max)()-total)
                    row->required=-1;
                else row->required+=total;
            }
        }
        for(const auto& row:list.rows) {
            if(row.have<0 || row.required<0) unknown=true;
            else if(row.required>row.have)
                list.lines.push_back(prefix+"need "+std::to_string(row.required-row.have)+" "+row.name);
        }
        if(!list.rows.empty() && list.lines.empty())
            list.lines.push_back(prefix+(unknown?"check stock":"materials ready"));
    }
}

bool Pinned(const Plan& p,int owner) {
    const auto& pin=goals[owner-1];
    return !pin.recipe.cost.empty() && pin.recipe.item==p.recipe.item &&
           pin.recipe.cost==p.recipe.cost && pin.quantity==p.quantity;
}

// Only independently verified, single-source rows may be followed.
// Never infer a station from a name or assume one run yields one unit.
bool IngredientSource(CInstance* first,int item,Plan& p) {
    if(item==4 || (item>=23 && item<=25)) {
        auto cost=Ingredients(first,item,false,true);
        if(cost.empty() || !Unlocked(first,item)) return false;
        p.station="furnace";
        p.recipe={item,couch_items::Label(first,item),0,std::move(cost),0,{},false,kFurnaceMax};
        return true;
    }
    for(const auto& spec:supplies) if(item==spec.item) {
        if(!p.station.empty() || !CatalogEntry(first,spec,p.recipe)) return false;
        p.station=spec.station;
    }
    return !p.station.empty();
}

void Links(CInstance* first,Book& book) {
    book.links.clear();
    book.link=book.held=0;
    if(book.selection.unlocked!=1 || book.parents.size()>=6) return;
    const auto& cost=book.selection.recipe.cost;
    for(int i=0;i<int(cost.size());++i) {
        const int id=cost[i].first;
        if(std::any_of(book.parents.begin(),book.parents.end(),[&](const Plan& p){return p.recipe.item==id;}))
            continue;
        Plan source;
        if(IngredientSource(first,id,source)) book.links.push_back(i);
    }
}

void SelectPage(CInstance* first,Book& book,int owner,int quantity=1) {
    book.parents.clear();
    auto& p=book.selection;
    p={};
    p.recipe=book.entries[book.row];
    const auto& pin=goals[owner-1];
    if(pin.recipe.item==p.recipe.item && pin.recipe.cost==p.recipe.cost)
        quantity=pin.quantity;
    p.quantity=std::clamp(quantity,1,p.recipe.batchLimit);
    ReadPlan(first,p);
    Links(first,book);
}

void OpenBook(CInstance* first,Panel& ui,int owner) {
    // Separate storage by construction. The editable order keeps its own
    // item, quantity and validation even when the catalog is different.
    Panel catalog;
    catalog.name=ui.name;
    catalog.target=ui.target;
    Collect(first,catalog);
    auto& book=ui.book;
    book={};
    book.open=true;
    book.nativeCatalog=catalog.nativeCatalog || ui.nativeCatalog;
    if(ui.nativeCatalog && !catalog.nativeCatalog) book.entries=ui.recipes;
    else book.entries=std::move(catalog.recipes);
    ui.previewed=0;
    if(book.entries.empty()) return;
    const int item=ui.recipes.empty() || ui.tabs.Empty()?ui.job.item:ui.recipes[ui.row].item;
    for(int i=0;i<int(book.entries.size());++i)
        if(book.entries[i].item==item) book.row=i;
    SelectPage(first,book,owner,ui.quantity);
}

bool RefreshBookCatalog(CInstance* first,Panel& ui,int owner) {
    auto& book=ui.book;
    if(!book.nativeCatalog) return false;
    Panel catalog;
    catalog.name=ui.name;
    catalog.target=ui.target;
    Collect(first,catalog);
    if(!catalog.nativeCatalog) return false;
    if(std::equal(catalog.recipes.begin(),catalog.recipes.end(),book.entries.begin(),book.entries.end(),SameOffer))
        return false;
    const int current=book.entries.empty()?-1:book.entries[book.row].item;
    const auto selected=std::find_if(catalog.recipes.begin(),catalog.recipes.end(),
        [current](const Recipe& r){return r.item==current;});
    const bool found=selected!=catalog.recipes.end();
    const bool changed=!found || current<0 || !SameOffer(book.entries[book.row],*selected);
    const auto row=found?int(selected-catalog.recipes.begin()):0;
    const int quantity=found?book.selection.quantity:1;
    book.entries=std::move(catalog.recipes);
    book.row=row;
    if(!changed) return false;
    book.selection={};
    if(!book.entries.empty()) SelectPage(first,book,owner,quantity);
    return true;
}

void BookStep(CInstance* first,Panel& ui,const couch_input::Pad& pad,int owner) {
    auto& book=ui.book;
    if(book.workshop.open) {WorkshopStep(first,ui,pad,owner);return;}
    const int axis=pad.y<-.6?-1:pad.y>.6?1:0;
    const auto tap=[&](unsigned button) {
        return pad.pressed==button && !(pad.down&~(button|couch_input::kLT));
    };
    if((pad.pressed & XINPUT_GAMEPAD_B) && (book.list || !book.parents.empty())) {
        if(book.list) book.list=false;
        else {
            book.selection=std::move(book.parents.back());
            book.parents.pop_back();
        }
        if(!book.entries.empty()) {
            ReadPlan(first,book.selection);
            Links(first,book);
        }
        book.axis=axis;
        return;
    }
    if((pad.pressed & XINPUT_GAMEPAD_B) || pad.pressed==XINPUT_GAMEPAD_START) {
        book={};
        ui.tabs.tilted=true;
        const int shown=ui.quantity;
        if(ui.phase==Phase::Status || !RefreshCatalog(first,ui)) Refresh(first,ui);
        ui.batchChanged|=shown!=ui.quantity;
        ui.axis=pad.y<-.6?-1:pad.y>.6?1:0;
        return;
    }
    if(tap(XINPUT_GAMEPAD_LEFT_THUMB)) {
        book.list=!book.list;
        book.axis=axis;
        book.page=book.held=0;
        if(book.list) UpdateGoals(first);
        else if(!book.entries.empty()) {
            ReadPlan(first,book.selection);
            Links(first,book);
        }
        return;
    }
    int delta=axis!=book.axis?axis:0;
    book.axis=axis;
    if(pad.pressed & (XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_LEFT_SHOULDER)) delta=-1;
    if(pad.pressed & (XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_RIGHT_SHOULDER)) delta=1;
    if(book.list) {
        if(tap(XINPUT_GAMEPAD_A)) book.stockView=!book.stockView;
        if(book.stockView && (tap(XINPUT_GAMEPAD_A) || ++book.tick%20==0)) {
            book.pack.clear();
            book.stockRead=couch_items::Backpack(first,book.pack);
        }
        if(tap(XINPUT_GAMEPAD_X)) {
            combined[owner-1]=!combined[owner-1];
            book.page=0;
        }
        const int pages=(std::max)(1,(int(List(owner).rows.size())+5)/6);
        book.page=(book.page+pages+delta)%pages;
        return;
    }
    constexpr unsigned lr=XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT;
    const auto direction=(pad.down|pad.pressed)&lr;
    if(!direction || (pad.pressed&lr)) book.quantityNeutral=false;
    const bool refresh=++book.tick%12==0;
    if(refresh && book.parents.empty() && RefreshBookCatalog(first,ui,owner)) {
        // The pad was acting on the previous offer. A held quantity change
        // must not carry over to the replacement on subsequent frames.
        book.quantityNeutral=direction!=0;
        return;
    }
    const int n=int(book.entries.size());
    if(!n) return;
    if(delta) {
        book.row=(book.row+n+delta)%n;
        SelectPage(first,book,owner);
        return;
    }
    auto& p=book.selection;
    if(refresh) {
        const int prior=p.unlocked;
        if(!ReadPlan(first,p) || prior!=p.unlocked) Links(first,book);
    }
    if(p.unlocked!=1) return;
    if(!book.links.empty() && tap(XINPUT_GAMEPAD_X)) {
        book.link=(book.link+1)%int(book.links.size());
        return;
    }
    if(!book.links.empty() && tap(couch_input::kRT)) {
        Plan source;
        const int item=p.recipe.cost[book.links[book.link]].first;
        if(ReadPlan(first,p) && p.unlocked==1 && IngredientSource(first,item,source) &&
           ReadPlan(first,source) && source.unlocked==1) {
            book.parents.push_back(std::move(p));
            p=std::move(source);
            const auto& pin=goals[owner-1];
            if(pin.recipe.item==item && pin.recipe.cost==p.recipe.cost)
                p.quantity=std::clamp(pin.quantity,1,p.recipe.batchLimit);
        }
        Links(first,book);
        return;
    }
    if(!direction || direction==lr || book.quantityNeutral) book.held=0;
    else {
        if(pad.pressed&lr) book.held=0;
        if(!book.held || (book.held>=22 && book.held%4==0)) {
            const int step=book.held<60?1:5;
            const int change=direction==XINPUT_GAMEPAD_DPAD_RIGHT?step:-step;
            p.quantity=std::clamp(p.quantity+change,1,p.recipe.batchLimit);
        }
        ++book.held;
    }
    if(tap(XINPUT_GAMEPAD_RIGHT_THUMB)) {
        auto& goal=goals[owner-1];
        if(Pinned(p,owner)) goal={};
        else if(ReadPlan(first,p) && p.unlocked==1) goal=p;
        UpdateGoals(first);
    }
}

bool LargeAllowed(const Candidate& target,const Recipe& recipe) {
    return target.object==kFurnace && recipe.batchLimit==kFurnaceMax &&
           BasicFurnace(recipe.item,recipe.cost) &&
           (recipe.native || (!recipe.recognized && !recipe.expectedDuration));
}
bool CanOrder(CInstance* first,const Candidate& target,const Recipe& recipe) {
    if(!Valid(first,recipe)) return false;
    if(!recipe.native) return true;
    StationRecipes entries;
    return ReadStationRecipes(first,target,entries) &&
           std::find(entries.visible.begin(),entries.visible.end(),recipe.item)!=entries.visible.end();
}
bool Affordable(CInstance* first,const Candidate& target,const Recipe& recipe,int quantity) {
    return quantity>=1 && quantity<=kFurnaceMax && (quantity<=kMaxBatch || LargeAllowed(target,recipe)) &&
           CanOrder(first,target,recipe) && Available(first,recipe)>=quantity;
}

bool LivePlayer(CInstance* player,int id) {
    // Resolve the original ID before touching a pointer held across a native callback.
    return player && id>0 && FindInstance(id)==player && !IsDeactivated(player) &&
           GetBuiltinReal(player,va::YYVar_id)==id && GetBuiltinReal(player,va::YYVar_room)==kRoomGame;
}

bool DeferredPresent(CInstance* first,CInstance* actor,int owner,const Deferred& order) {
    if(order.roster!=party::revision || order.focus!=couch_input::FocusEpoch() ||
       !LivePlayer(first,order.host) || !LivePlayer(actor,order.actor) ||
       PartnerQueued(owner,order.target.id)) return false;
    if(!order.background) return Active(owner) && InReach(first,actor,order.target);
#ifdef COUCH_FOUR
    const unsigned controllers=party::Bit(1)|party::Bit(party::Owner(owner));
    if((party::game.online&controllers)!=controllers) return false;
#endif
    auto* station=FindInstance(order.target.id);
    return Same(station,order.target) && GetBuiltinReal(station,va::YYVar_room)==kRoomGame &&
           !party::Fighting() && !party::Fallen() && !party::Voting() && !party::game.failed &&
           !couch::P1Down() && !home::SettingsOpen() && !home::nativeOverlayHidden &&
           !couch_input::SharedMenu() && !couch_items::NativeUI(first);
}

bool Change(CInstance* first,int host,uint32_t fn,int item,int n) {
    if(!LivePlayer(first,host)) return false;
    RValue arg=Real(item), amount=Real(n), result{};
    RValue* args[]={&arg,&amount};
    At<ScriptFn>(fn)(first,first,&result,2,args);
    Free(&result);
    return LivePlayer(first,host);
}

bool Start(CInstance* first,int host,CInstance* actor,const Candidate& target,const Recipe& recipe,int quantity,bool& uncertain,int owner,
           unsigned phoneRoster=0,const Deferred* order=nullptr) {
    // Same four fields as uiCrafting Other_13. The normal HandleCrafting
    // tick owns progress, cancellation, rewards, XP and the finished item.
    constexpr int original=kOriginal, duration=kDuration;
    constexpr uint32_t gain=0x006AC690;
    const int station=target.id;
    if(!LivePlayer(first,host) || !actor) return false;
    const int player=Integer(GetBuiltinReal(actor,va::YYVar_id));
    auto present=[&] {
        if(order) {
            const auto& pending=Pending(owner);
            return pending.target.id==station && pending.paying && DeferredPresent(first,actor,owner,*order);
        }
        if(phoneRoster && (party::revision!=phoneRoster || party::Fighting() || party::Fallen() ||
           party::Voting() || party::game.failed || !(party::game.online&party::Bit(party::Owner(owner))) ||
           PartnerQueued(owner,station) || ForOwner(owner).phase!=Phase::Browse || ForOwner(owner).book.open))
            return false;
        return LivePlayer(first,host) && LivePlayer(actor,player) && Active(owner) &&
               ForOwner(owner).target.id==station && InReach(first,actor,target);
    };
    if(!present()) return false;
    if(!Affordable(first,target,recipe,quantity)) return false;
    RValue time=Real(Read(first,kItemGet,recipe.item,7));
    if (time.real<=0 || time.real>3600 || !present() || !Idle(first,station) ||
        (recipe.expectedDuration && time.real!=recipe.expectedDuration)) return false;
    // A brand new mill can have an idle crafting pair before the game
    // creates its previous-item and duration fields. Only allow a first
    // write for a built-in recipe. Observed recipes still require both.
    auto metadataOk=[&](bool found,const RValue& value) {
        if(!found || (value.kind&kKindMask)==kUndefined) return recipe.recognized;
        return IsNumber(value) && std::isfinite(ToReal(value));
    };
    if(recipe.expectedDuration) {
        for(int slot : {original,duration}) {
            RValue old{};
            const bool found=GetVar(station,slot,&old);
            const bool valid=metadataOk(found,old);
            Free(&old);
            if(!valid) return false;
        }
    }
    Counts baseline;
    for (auto [id,per]:recipe.cost) {
        const int before=Read(first,kItemCount,id);
        const int needed=TotalCost(per,quantity);
        if(needed<0 || before<needed) return false;
        baseline.emplace(id,before);
    }
    Cost paid;
    paid.reserve(recipe.cost.size());
    auto rollback=[&]() {
        for (auto entry:paid) {
            if(!LivePlayer(first,host)) { uncertain=true; return false; }
            const int before=Read(first,kItemCount,entry.first);
            // Return only an observed debit that is still absent. Another
            // callback may already have returned some or all of it.
            if(before<0) { uncertain=true; continue; }
            const int due=baseline.at(entry.first)-before;
            if(due!=entry.second) uncertain=true;
            const int refund=std::clamp(due,0,entry.second);
            if(!refund) continue;
            if(!Change(first,host,gain,entry.first,refund)) { uncertain=true; return false; }
            const int after=Read(first,kItemCount,entry.first);
            if(after!=before+refund) uncertain=true;
            Log("couch: station refund item %d amount %d before %d after %d",
                entry.first,refund,before,after);
        }
        return false;
    };
    for (auto entry:recipe.cost) {
        entry.second=TotalCost(entry.second,quantity);
        if(entry.second<0) return rollback();
        const int before=Read(first,kItemCount,entry.first);
        if (before!=baseline.at(entry.first) || !present() ||
            !Idle(first,station)) return rollback();
        if(!Change(first,host,script::RemoveItem,entry.first,entry.second)) {
            uncertain=true;
            return false; // No inventory reads or refunds on a replacement player.
        }
        int after=Read(first,kItemCount,entry.first);
        if(after<0 && LivePlayer(first,host)) after=Read(first,kItemCount,entry.first);
        Log("couch: station debit item %d before %d after %d",entry.first,before,after);
        // A callback may also spend this item. Only this order's requested
        // amount can be ours, even if a larger decrease was observed.
        if (after>=0 && after<before)
            paid.emplace_back(entry.first,(std::min)(entry.second,before-after));
        if (after<0 || before-after>entry.second || after>before) uncertain=true;
        if (after<0 || before-after!=entry.second) return rollback();
    }
    // Validate the entire charge again. Per-item immediate checks alone miss
    // an earlier stack changing during a later debit.
    for (auto [id,amount]:paid) {
        if(Read(first,kItemCount,id)!=baseline.at(id)-amount) return rollback();
    }
    if (!present() || !Idle(first,station) || !CanOrder(first,target,recipe) ||
        Read(first,kItemGet,recipe.item,7)!=time.real) return rollback();
    // crafting[1] counts remaining runs. Duration still applies to one run.
    RValue item=Real(recipe.item), count=Real(quantity), none=Real(kNoOne), zero=Real(0), oldTime{},oldRecipe{};
    // The four original recipes already work on newly built furnaces
    // where some of these slots may be uninitialised until the first job.
    const bool hadTime=GetVar(station,duration,&oldTime);
    const bool hadRecipe=GetVar(station,original,&oldRecipe);
    if(recipe.expectedDuration && (!metadataOk(hadTime,oldTime) || !metadataOk(hadRecipe,oldRecipe))) {
        Free(&oldTime);
        Free(&oldRecipe);
        return rollback();
    }
    if(!hadTime || (oldTime.kind&kKindMask)==kUndefined) {Free(&oldTime);oldTime=zero;}
    if(!hadRecipe || (oldRecipe.kind&kKindMask)==kUndefined) {Free(&oldRecipe);oldRecipe=none;}
    SetVar(station,duration,&time);
    SetVar(station,original,&item);
    SetVarAt(station,kCrafting,1,&count);
    SetVarAt(station,kCrafting,0,&item);
    int actual=0,runs=0;
    const bool ok=Running(first,station,actual,runs) && actual==recipe.item && runs==quantity &&
                  Matches(station,original,recipe.item) && Matches(station,duration,int(time.real));
    if (!ok) {
        SetVarAt(station,kCrafting,0,&none);
        SetVarAt(station,kCrafting,1,&zero);
        SetVar(station,duration,&oldTime);
        SetVar(station,original,&oldRecipe);
    }
    Free(&oldTime);
    Free(&oldRecipe);
    if (!ok) {
        if (Idle(first,station)) return rollback();
        uncertain=true;
        Log("couch: could not verify idle station %d after aborted start; skipped duplicate refund",station);
        return false;
    }
    Log("couch: P%d quick craft %d x%d at %d duration %.0f",party::Owner(owner),recipe.item,quantity,station,time.real);
    return true;
}

const char* Commit(CInstance* first,CInstance* actor,int owner,const Recipe* phoneRecipe=nullptr,
                   const Deferred* order=nullptr) {
    auto& ui=ForOwner(owner);
    // Native item scripts may close the panel and invalidate its vector.
    const auto recipe=order?order->recipe:phoneRecipe?*phoneRecipe:ui.recipes[ui.row];
    const auto target=order?order->target:ui.target;
    const int quantity=order?order->quantity:phoneRecipe?1:ui.quantity;
    const unsigned roster=phoneRecipe?party::revision:0;
    const bool background=order && order->background;
    // Measure P2's share at the actual payment, including deferred batches.
    // A preview, refund or payment from a vault consumes no backpack share.
    Counts before;
    const int host=Integer(GetBuiltinReal(first,va::YYVar_id));
    if(owner==2 && home::Config().bags && !couch_items::Backpack(first,before)) {
        if(!background) Close(owner);
        home::Notify("check backpack",owner);
        return "Check the backpack on TV.";
    }
    bool uncertain=false;
    const bool ok=Start(first,host,actor,target,recipe,quantity,uncertain,owner,roster,order);
    if(phoneRecipe && (roster!=party::revision || !Active(owner) || ui.target.id!=target.id))
        return "Player or station changed. Check the TV.";
    if(ok) {
        const int seat=party::Owner(owner);
        // A watch belongs to the old run, not to the next player who
        // happens to make the same item before the next status poll.
        for(int who=1;who<=LastSeat();++who) {
            auto& watch=who==1?reminders[0]:AtSeat(reminders[1],who);
            if(watch.target.id==target.id) watch={};
            if(recentlyFree[who].order.target.id==target.id) recentlyFree[who]={};
        }
        lastRecipe[seat][target.object]=recipe.item;
        if(orders.size()<128 || orders.count(target.id))
            orders[target.id]={target,seat,recipe.item,quantity,party::roster[seat].generation,recipe.name,true};
    }
    if(!background && (ok || !phoneRecipe || uncertain)) Close(owner);
    if(ok && !before.empty() && LivePlayer(first,host)) couch_items::ReconcileSpend(first,before);
    if (ok && quantity>1)
        home::Notify(std::string("craft started x")+std::to_string(quantity),owner);
    else home::Notify(uncertain?"check station and materials":ok?"craft started":"craft unavailable",owner);
    return ok?"":uncertain?"Check the station and materials on TV.":"Craft unavailable. Review the recipe.";
}

void CancelPending(int owner,bool notify=true) {
    auto& order=Pending(owner);
    if(order.target.id==kNoOne) return;
    order={};
    if(ForOwner(owner).phase==Phase::Waiting) Close(owner);
    if(notify) home::Notify("next batch cancelled",owner);
}

void AdvancePending(CInstance* first,CInstance* actor,const couch_input::Pad& pad,int owner) {
    auto& order=Pending(owner);
    if(order.target.id==kNoOne || order.paying) return;
    if(!pad.connected || pad.slot!=order.slot || !DeferredPresent(first,actor,owner,order)) {
        CancelPending(owner);
        return;
    }
    const int id=order.target.id;
    int item=0,runs=0;
    if(Running(first,id,item,runs)) {
        if(item!=order.job.item || runs>order.job.runs) {
            CancelPending(owner);
            return;
        }
        order.job.runs=runs;
        order.job.fraction=JobProgress(id);
        if(!order.background) ForOwner(owner).job=order.job;
        return;
    }
    // A cancelled multi-run job or an unreadable price cannot trigger a purchase.
    if(order.job.runs!=1 || !Idle(first,id) || !Affordable(first,order.target,order.recipe,order.quantity)) {
        CancelPending(owner);
        return;
    }
    if(!order.background) {
        auto& ui=ForOwner(owner);
        if(Tracking(ui,owner)) reminders[owner-1]={};
        if(AutoAlert(ui,owner)) { RememberFree(orders.at(id));orders.erase(id); }
    }
    order.paying=true;
    const Deferred confirmed=order;
    Commit(first,actor,owner,nullptr,&confirmed);
    order={};
}
}  // namespace

std::string Progress(int owner,unsigned page) {
    if(owner!=1 && owner!=2) return {};
    const auto& lines=List(owner).lines;
    const auto& job=reminders[owner-1].status;
    const auto& order=Pending(owner);
    const bool queued=order.background && order.roster==party::revision;
#ifdef COUCH_FOUR
    if(!home::Config().personal[party::Owner(owner)-1].goals)
        return queued && (job.empty() || page%2) ? order.recipe.name+"   queued" : job;
#endif
    const auto& request=couch_requests::team.progress;
    const auto total=lines.size()+queued+!job.empty()+!request.empty();
    if(!total) return {};
    auto index=page%total;
    if(index<lines.size()) return lines[index];
    index-=lines.size();
    if(queued) {
        if(index==0) return order.recipe.name+"   queued";
        --index;
    }
    return index==0 && !job.empty()?job:request;
}
bool Supports(CInstance* station) { return !Kind(station).empty(); }
void CancelDeferred() {
    for(int seat=1;seat<=party::capacity;++seat) {
        if(deferred[seat].target.id==kNoOne) continue;
        party::As(seat,[&]{ CancelPending(party::Lane(seat),seat<=LastSeat() && Included(seat)); });
    }
}

void StepDeferred(CInstance* first,CInstance* actor,const couch_input::Pad& pad,int owner) {
    if(Pending(owner).background) AdvancePending(first,actor,pad,owner);
}

void SuspendTracking() {
    CancelDeferred();
    couch_requests::team={};
    orders.clear();
    for(auto& note:recentlyFree) note={};
    observation={};
    learned.clear();
    singles.clear();
    reminders[0]=reminders[1]={};
    bookmarks[0]=bookmarks[1]={};
    for(auto& list:lists) list={};
    for(auto& p:goals) {
        p.recipe.stock.clear();
        p.recipe.available=0;
        p.unlocked=-1;
        p.names.clear();
    }
    suspended=true;
    polling=0;
    Close(1);
    Close(2);
}
void Reset() {
    SuspendTracking();
    for(auto& memory:lastRecipe) memory.clear();
    goals[0]=goals[1]={};
    combined[0]=combined[1]=false;
    suspended=false;
}
void Observe(CInstance* first,CInstance* second,bool menu) {
    if(!first || !second || GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) {
        SuspendTracking();
        return;
    }
    if(suspended) {
        if(menu) return;
        // A new puppet or host ID is normal after a room change. Resolve
        // each current actor, then rebuild display data from the catalog.
        // No station, order or observation is restored from a recipe pin.
        if(AnyGoals()) {
            for(auto* p:{first,second})
                if(!LivePlayer(p,Integer(GetBuiltinReal(p,va::YYVar_id)))) return;
            for(int who=1;who<=LastSeat();++who) {
                if(!Included(who)) continue;
                auto& p=GoalFor(who);
                if(p.recipe.cost.empty()) continue;
                auto name=couch_items::Label(first,p.recipe.item);
                if(p.recipe.recognized)
                    for(auto& c:name) if(c>='A' && c<='Z') c=char(c+('a'-'A'));
                if(name!=p.recipe.name) p={};
            }
            UpdateGoals(first); // validates cost, duration and unlock state
        }
        suspended=false;
    }
    if(!menu) {
        if(observation.menu) Learn(first,second);
        if(observation.menu || (observation.requested>0 && --observation.timeout<=0)) observation={};
        if(++polling%20==0) {
            if(polling%60==0) couch_requests::RefreshTeam(first);
            if(!orders.empty()) PollOrders(first);
            PollReminders(first);
            if(AnyGoals() || !lists[2].rows.empty()) UpdateGoals(first);
        }
        return;
    }
    // Never let an order survive a shared screen, even for an interaction
    // that did not pass through the usual bookmark and restore path.
    CancelDeferred();
    // The global menu flag can precede creation of the crafting UI.
    if(!observation.menu) { observation.menu=true; observation.probe=12; }
    if(!observation.partner.empty() && (!couch_input::SharedMenu() ||
       !home::Config().bags || observation.partner!=home::Data().items)) observation.partner.clear();
    if(observation.probe<=0) return;
    --observation.probe;
    if(CallReal(first,"instance_exists",{kUiCrafting})!=1) return;
    observation.probe=0;
    // Y records the exact station. For ordinary A find the nearest to each
    // player. Ambiguous changes, missing queues or movement fail closed.
    if(observation.requested>0) Watch(first,second,observation.requested);
    else for(auto* actor:{first,second}) {
        const double x=GetBuiltinReal(actor,va::YYVar_x), y=GetBuiltinReal(actor,va::YYVar_y);
        Watch(first,second,Integer(CallReal(actor,"instance_nearest",{x,y,obj::parStructure})));
    }
    if(!observation.stations.empty() && !couch_items::Backpack(first,observation.before))
        observation.stations.clear();
    if(!observation.stations.empty() && observation.owner==2 && observation.requested>0 &&
       couch_input::SharedMenu() && home::Config().bags) observation.partner=home::Data().items;
}

static bool Show(CInstance* first,CInstance* station,int owner,bool inspect) {
    if (!first || !station || (owner!=1 && owner!=2) ||
        GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) return false;
    auto& ui=ForOwner(owner);
    const auto kind=Kind(station);
    if(kind.empty()) return false;
    auto target=Identify(station);
    const int id=target.id;
    auto* actor=owner==1?first:puppet::Instance(couch::GuestPeer());
    if(id<=0 || FindInstance(id)!=station || !InReach(first,actor,target)) return false;
    auto& order=Pending(owner);
    if(order.background && order.target.id==id) {
        if(order.paying) return false;
        if(DeferredPresent(first,actor,owner,order)) {
            ui={};
            ui.target=order.target;
            ui.name=kind;
            ui.phase=Phase::Waiting;
            ui.job=order.job;
            ui.quantity=order.quantity;
            ui.recipes.push_back(order.recipe);
            order.background=false;
            return true;
        }
        CancelPending(owner);
    }
    if (!Idle(first,id)) {
        int item=0,runs=0;
        if(Running(first,id,item,runs)) {
            const auto label=couch_items::Label(first,item);
            if(inspect) {
                ui={};
                ui.target=target;
                ui.name=kind;
                ui.phase=Phase::Status;
                ui.job={item,runs,JobProgress(id),label};
                return true;
            }
            home::Notify(label+" x"+std::to_string(runs)+" left",owner);
        }
        else home::Notify("use the full station menu",owner);
        return false;
    }
    ui={};
    ui.name=kind;
    ui.target=target;
    ListRecipes(first,ui);
    const auto& memory=lastRecipe[party::Owner(owner)];
    if(const auto prior=memory.find(target.object);prior!=memory.end()) {
        for(int i=0;i<int(ui.recipes.size());++i) if(ui.recipes[i].item==prior->second && !ui.recipes[i].concealed) {
            ui.row=i;
            Refresh(first,ui);
            break;
        }
    }
    if (!inspect && ui.recipes.empty() && target.object==kFurnace) {
        Close(owner);
        home::Notify("no recipes available",owner);
        return false;
    }
    Log("couch: P%d %s %d preview, %zu recipes",party::Owner(owner),ui.name.c_str(),id,ui.recipes.size());
    return true;
}

bool Open(CInstance* first,CInstance* station,int owner) { return Show(first,station,owner,false); }
bool Inspect(CInstance* first,CInstance* station,int owner) { return Show(first,station,owner,true); }
bool Active(int owner) { return (owner==1 || owner==2) && ForOwner(owner).target.id!=kNoOne; }
bool BlocksFullMenu(int owner) {
    if(!Active(owner)) return false;
    const auto& ui=ForOwner(owner);
    return ui.book.open || ui.phase==Phase::Next || ui.phase==Phase::Waiting ||
           PartnerQueued(owner,ui.target.id);
}
int Bookmark(int owner) {
    if(!Active(owner)) return -1;
    const auto& ui=ForOwner(owner);
    bookmarks[owner-1]={ui.target,ui.recipes.empty() || ui.tabs.Empty()?-1:ui.recipes[ui.row].item};
    return ui.target.id;
}
bool Resume(CInstance* first,CInstance* actor,int owner,int id) {
    if((owner!=1 && owner!=2) || id<=0 || Active(owner)) return false;
    const auto mark=bookmarks[owner-1];
    bookmarks[owner-1]={};
    if(mark.target.id!=id || !InReach(first,actor,mark.target) || !Inspect(first,FindInstance(id),owner)) return false;
    // Keep a selection by item id only. Rebuild quantity and cost, even if the
    // same row number would now select something else.
    auto& ui=ForOwner(owner);
    auto it=std::find_if(ui.recipes.begin(),ui.recipes.end(),[&](const auto& r){return r.item==mark.item;});
    if(it!=ui.recipes.end()) {
        ui.row=int(it-ui.recipes.begin());
        Refresh(first,ui);
    }
    return true;
}
#ifdef COUCH_INPUT_TEST
std::string LabFurnace(int owner) {
    if (!Active(owner)) return {};
    const auto& ui=ForOwner(owner);
    auto label=ui.name;
    std::replace(label.begin(),label.end(),' ','_');
    if(ui.phase==Phase::Status) return label+"_running_"+std::to_string(ui.job.item)+"x"+std::to_string(ui.job.runs);
    if(ui.phase==Phase::Next) label+="_next_";
    if(ui.phase==Phase::Waiting) label+="_queued_";
    return label+std::to_string(ui.row)+"x"+std::to_string(ui.quantity);
}
#endif
void Close(int owner) {
    if(owner!=1 && owner!=2) return;
    auto& ui=ForOwner(owner);
    if(ui.phase==Phase::Waiting && !Pending(owner).background) Pending(owner)={};
    ui={};
}

bool Step(CInstance* first,CInstance* second,const couch_input::Pad& pad,int owner) {
    if (!Active(owner)) return false;
    auto& ui=ForOwner(owner);
    const int id=ui.target.id;
    CInstance* station=FindInstance(id);
    CInstance* actor=owner==1 ? first : second;
    const bool waiting=ui.phase==Phase::Waiting;
    const bool closing=!ui.book.open && (pad.pressed & XINPUT_GAMEPAD_B);
    const bool reachable=pad.connected && InReach(first,actor,ui.target);
    if(closing || !reachable) {
        if(closing && reachable && ui.phase==Phase::Browse && !ui.tabs.Empty() &&
           !ui.recipes[ui.row].concealed)
            lastRecipe[party::Owner(owner)][ui.target.object]=ui.recipes[ui.row].item;
        if(waiting) {
            auto& order=Pending(owner);
            if(closing && reachable && pad.pressed==XINPUT_GAMEPAD_B &&
               !(pad.down & ~(unsigned(XINPUT_GAMEPAD_B)|couch_input::kLT)) &&
               order.target.id==id && pad.slot==order.slot && DeferredPresent(first,actor,owner,order)) {
                order.background=true;
                home::Notify("next batch queued",owner);
            } else CancelPending(owner);
        }
        Close(owner);
        return false;
    }
    // Never let the first button after viewing a phone-only selection spend
    // resources on a different TV row. B above still closes immediately.
    if(ui.phoneHidden && (pad.pressed || (pad.down&~couch_input::kLT) ||
       std::abs(pad.x)>.55 || std::abs(pad.y)>.55)) {
        ui.phoneHidden=false;ui.keepOnTv=true;
        return false;
    }
    // A large order belongs to the player who reviewed it. Never let
    // the first A after a focus or device change spend a stale preview.
    if(ui.previewed && (ui.previewEpoch!=couch_input::FocusEpoch() || ui.previewDevice!=pad.slot))
        ui.previewed=0;
    ui.previewDevice=pad.slot;
    // Holding LT to use quick crafting is fine. A chord must never request
    // the game's full menu or inadvertently interrupt a native job.
    auto alone=[&](unsigned button) {
        return pad.pressed==button && !(pad.down & ~(button|couch_input::kLT));
    };
    // No action from a planning frame can fall through to a native menu,
    // a job reminder, a queue or a payment, even on the way back.
    if(ui.book.open) {
        BookStep(first,ui,pad,owner);
        return false;
    }
    if(waiting) {
        if(alone(XINPUT_GAMEPAD_X)) CancelPending(owner);
        else AdvancePending(first,actor,pad,owner);
        return false;
    }
    if(alone(XINPUT_GAMEPAD_LEFT_THUMB)) {
        ui.book={};
        ui.book.open=ui.book.workshop.open=true;
        ui.previewed=0;
        ui.book.workshop.axis=pad.y<-.6?-1:pad.y>.6?1:0;
        ScanWorkshop(first,ui.book.workshop);
        return false;
    }
    if(alone(XINPUT_GAMEPAD_START)) {
        OpenBook(first,ui,owner);
        ui.book.axis=pad.y<-.6?-1:pad.y>.6?1:0;
        return false;
    }
    if(party::Owner(owner)>2 && alone(XINPUT_GAMEPAD_Y)) {
        home::Notify("p1/p2 full menu",owner);
        return false;
    }
    const bool taken=PartnerQueued(owner,id);
    if(ui.phase!=Phase::Browse) {
        int item=0,runs=0;
        const bool running=Running(first,id,item,runs);
        if(!running && Idle(first,id)) {
            if(Tracking(ui,owner)) reminders[owner-1]={};
            if(AutoAlert(ui,owner)) { RememberFree(orders.at(id));orders.erase(id); }
            if(ui.phase==Phase::Next && !taken) {
                // Consume the transition frame. A stale A/Y from the busy
                // screen cannot start anything once this becomes an idle menu.
                ui.job={};
                ui.phase=Phase::Browse;
                ui.previewed=0;
                const int shown=ui.quantity;
                Refresh(first,ui);
                ui.batchChanged|=shown!=ui.quantity;
                home::Notify("station free",owner);
            } else {
                Close(owner);
                home::Notify(taken?"partner queued a batch":"station free",owner);
            }
            return false;
        }
        if(!running || item!=ui.job.item || runs>ui.job.runs) {
            Close(owner);
            return false;
        }
        ui.job.runs=runs;
        ui.job.fraction=JobProgress(id);
        if(ui.phase==Phase::Status) {
            if(alone(XINPUT_GAMEPAD_X)) {
                if(Tracking(ui,owner) || AutoAlert(ui,owner)) {
                    if(Tracking(ui,owner)) reminders[owner-1]={};
                    const auto it=orders.find(id);
                    if(it!=orders.end() && it->second.seat==party::Owner(owner)) it->second.alert=false;
                }
                else reminders[owner-1]={ui.target,item,ui.job.label,ui.job.label+"   "+std::to_string(runs)+" left"};
            } else if(taken) {
                if(alone(XINPUT_GAMEPAD_A) || alone(XINPUT_GAMEPAD_Y) || alone(couch_input::kRT))
                    home::Notify("partner queued a batch",owner);
            } else if(alone(XINPUT_GAMEPAD_Y)) {
                Close(owner);
                PerformEvent(station,first,kEvOther,kEvUser0+1);
                return true;
            } else if(alone(XINPUT_GAMEPAD_A) || alone(couch_input::kRT)) {
                ListRecipes(first,ui);
                if(alone(couch_input::kRT)) {
                    // An active job by itself cannot teach a recipe. Jump
                    // to the current item only if it is independently valid.
                    // Always review one run, even for an infinite queue.
                    auto match=std::find_if(ui.recipes.begin(),ui.recipes.end(),
                        [item](const Recipe& r){return r.item==item && !r.concealed;});
                    if(match==ui.recipes.end()) {
                        ui.recipes.clear();
                        ui.tabs={};
                        home::Notify("no quick repeat",owner);
                        return false;
                    }
                    ui.row=int(match-ui.recipes.begin());
                    Refresh(first,ui);
                }
                if(ui.recipes.empty()) home::Notify("no quick recipes",owner);
                else ui.phase=Phase::Next;
            }
            return false;
        }
    } else if(!Idle(first,id) || taken) {
        home::Notify(taken?"partner queued a batch":"station busy",owner);
        Close(owner);
        return false;
    }
    if (alone(XINPUT_GAMEPAD_Y) && ui.phase==Phase::Browse) {
        observation={};
        observation.requested=id;
        observation.timeout=12;
        observation.owner=owner;
        Close(owner);
        PerformEvent(station,first,kEvOther,kEvUser0+1);
        return true;
    }
    // Never replace a queued recipe. Only the two editable phases reach
    // this point. A changed list consumes the frame, including any A edge.
    if((++ui.catalogTicks>=30 || alone(XINPUT_GAMEPAD_A)) && RefreshCatalog(first,ui))
        return false;
    if(ui.recipes.empty()) return false;
    if(ui.tabs.Flick(pad.rx,ui.recipes[ui.row].item)) {
        ui.tabs.Restore(ui.recipes,ui.row,[](const Recipe& r){return r.item;});
        ui.quantity=1;
        ui.warning=ui.previewed=0;
        ui.batchChanged=false;
        Refresh(first,ui);
        return false;
    }
    constexpr unsigned chord=couch_input::kRT|XINPUT_GAMEPAD_X;
    // Track both halves until the last release, even if stock was too
    // low for a large preview. A fresh A must be a separate gesture.
    const bool releasingChord=ui.batchChord && (pad.released&chord);
    if((pad.down&chord)==chord) ui.batchChord=true;
    else if(!(pad.down&chord)) ui.batchChord=false;
    const bool confirm=alone(XINPUT_GAMEPAD_A) && !releasingChord;
    // Confirm only a quantity the player has already seen. A simultaneous
    // inventory change must not turn a requested batch into a smaller purchase.
    if ((++ui.tick%12==0 && !confirm) || (confirm && ui.tabs.mode!=catalogue::Tabs::All)) {
        const int shown=ui.quantity;
        if(Refresh(first,ui)) return false;
        if(shown!=ui.quantity) ui.batchChanged=true;
    }
    if(ui.tabs.Empty()) return false;
    if (ui.warning) --ui.warning;
    const int axis=pad.y<-.6?-1:pad.y>.6?1:0;
    int delta=axis!=ui.axis?axis:0;
    ui.axis=axis;
    if (pad.pressed & XINPUT_GAMEPAD_DPAD_UP) delta=-1;
    if (pad.pressed & XINPUT_GAMEPAD_DPAD_DOWN) delta=1;
    const int n=ui.tabs.Size();
    const int page=int(bool(pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER))-
                   int(bool(pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER));
    if (delta || page) {
        ui.warning=0;
        ui.batchChanged=false;
        ui.quantity=1;
        ui.previewed=0;
        int pos=ui.tabs.position;
        if(page) {
            const int pages=(n+kRows-1)/kRows;
            pos=(std::min)(n-1,((pos/kRows+pages+page)%pages)*kRows+pos%kRows);
        } else pos=(pos+n+delta)%n;
        ui.row=ui.tabs.rows[pos];
        if(Refresh(first,ui)) return false;
    }
    const int adjust=int(bool(pad.pressed & XINPUT_GAMEPAD_DPAD_RIGHT))-
                     int(bool(pad.pressed & XINPUT_GAMEPAD_DPAD_LEFT));
    const bool changeBatch=(pad.pressed & XINPUT_GAMEPAD_X)!=0;
    if(changeBatch && (pad.down&couch_input::kRT)) {
        // RT on the job page still means repeat. Here, X must be a fresh
        // press. Allow LT to remain held from the station shortcut.
        if(delta || page || (pad.down&chord)!=chord || (pad.down&~(chord|couch_input::kLT)) ||
           (pad.pressed&~(chord|couch_input::kLT))) return false;
        const int shown=ui.quantity;
        if(Refresh(first,ui)) return false;
        ui.batchChanged|=shown!=ui.quantity;
        const auto& r=ui.recipes[ui.row];
        if(LargeAllowed(ui.target,r) && r.available>kMaxBatch) {
            ui.quantity=r.available;
            ui.previewed=0;
            ui.warning=0;
            ui.batchChanged=false;
        }
        return false;
    }
    if (adjust || changeBatch) {
        ui.batchChanged=false;
        ui.previewed=0;
        if(Refresh(first,ui)) return false;
        const int cap=ui.recipes[ui.row].available;
        const int normal=std::clamp(cap,1,kMaxBatch);
        if(changeBatch) ui.quantity=ui.quantity==1?normal:1;
        else if(ui.quantity>kMaxBatch) {
            if(adjust<0 || ui.quantity<cap) ui.quantity+=adjust;
        } else ui.quantity=std::clamp(ui.quantity+adjust,1,normal);
        ui.warning=cap?0:75;
    }
    if (confirm && !delta && !adjust && !page && !changeBatch) {
        const auto& chosen=ui.recipes[ui.row];
        const int quantity=ui.quantity;
        if(ui.batchChanged) {
            Refresh(first,ui);
            ui.batchChanged=false;
            ui.warning=0;
            return false;
        }
        if(quantity>kMaxBatch && (ui.previewed!=quantity || (pad.released&chord))) {
            Refresh(first,ui);
            return false;
        }
        if (!Affordable(first,ui.target,chosen,quantity)) {
            Refresh(first,ui);
            ui.warning=75;
            return false;
        }
        if(ui.phase==Phase::Next) {
            if(taken) home::Notify("partner queued a batch",owner);
            else if(Pending(owner).target.id!=kNoOne) home::Notify("one queued batch per player",owner);
            else {
                Pending(owner)={ui.target,ui.job,chosen,quantity,
                    Integer(GetBuiltinReal(first,va::YYVar_id)),Integer(GetBuiltinReal(actor,va::YYVar_id)),
                    pad.slot,party::revision,couch_input::FocusEpoch()};
                ui.phase=Phase::Waiting;
                Log("couch: P%d queued item %d x%d after %d at %d",party::Owner(owner),chosen.item,quantity,ui.job.item,id);
            }
        } else Commit(first,actor,owner);
    }
    return false;
}

namespace {bool PhoneBrowsing(const Panel& ui,int seat);}
void Draw(CInstance* world,bool bottom,int owner) {
    if (!Active(owner)) return;
    auto& ui=ForOwner(owner);
    const double w=gui::GuiWidth(), h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) :  w-456*s;
    const double y=h*(bottom ? (owner==1 ? .25 : .75) : .5)-207*s;
    const int accent=home::Color(owner==1 ? home::Config().color1 : home::Config().color2);
    const int gold=gui::Rgb(255,230,151), white=gui::kWhite;
#ifdef COUCH_FOUR
    const int phoneSeat=party::Owner(owner);
    ui.phoneHidden=!ui.keepOnTv && PhoneBrowsing(ui,phoneSeat) &&
        phone::StationShown(phoneSeat,party::roster[phoneSeat].generation,ui.target.id);
    if(ui.phoneHidden) {
        gui::Fill({x,y+177*s,x+432*s,y+231*s},gui::Rgb(24,18,40));
        gui::Text(x+216*s,y+205*s,"p"+std::to_string(phoneSeat)+" phone   x tv   b close",.75*s,accent,gui::kAlignCenter);
        return;
    }
#endif
    catalogue::Compact panelSize{224,330};
    if(!ui.book.open && ui.phase!=Phase::Waiting && ui.phase!=Phase::Status && !ui.recipes.empty()){
        if(ui.tabs.Empty()) panelSize.unusedCosts=110;
        else {
            const int start=ui.tabs.position/kRows*kRows;
            const int visible=(std::min)(kRows,ui.tabs.Size()-start);
            panelSize.unusedRows=(kRows-visible)*29;
            panelSize.unusedCosts=32;
            for(int i=start;i<start+visible;++i)
                if(ui.recipes[ui.tabs.rows[i]].cost.size()>2) panelSize.unusedCosts=0;
        }
    }
    auto text=[&](double dx,double dy,const std::string& str,double scale,int colour,int align=gui::kAlignLeft){
        gui::Text(x+dx*s,y+panelSize.Y(dy)*s,str,scale*s,colour,align);
    };
    auto band=[&](double dy,double height,int colour) {
        dy=panelSize.Y(dy);
        gui::Fill({x+10*s,y+dy*s,x+422*s,y+(dy+height)*s},colour,.97);
    };
    gui::PersonalPanel({x,y,x+432*s,y+panelSize.Height()*s},s);
    const auto& source=ui.book.selection.station;
    const auto heading=std::string(owner==1?"p1 ":"p2 ")+
        (ui.book.workshop.open?"production":ui.book.list?(combined[owner-1]?"team list":"my list"):source.empty()?ui.name:source);
    text(18,30,heading,(std::min)(1.04,(ui.book.open?11.:13.)/heading.size()),accent);
    const bool waiting=ui.phase==Phase::Waiting;
    const bool taken=PartnerQueued(owner,ui.target.id);
    const bool extra=party::Owner(owner)>2;
    const char* full=extra?"p1/p2 full menu":party::Extended()?"hold y   full menu pauses all":"hold y   full menu pauses both";
    if(ui.book.open) {
        const auto& book=ui.book;
        const int red=gui::Rgb(255,154,151);
        const int green=gui::Rgb(159,236,168);
        text(412,30,"b back",.80,white,gui::kAlignRight);
        band(51,2,gui::Rgb(46,66,92));
        if(book.workshop.open) {
            const auto& board=book.workshop;
            const int n=int(board.machines.size());
            const int start=board.row/4*4;
            text(18,75,std::to_string(n)+" working",.78,green);
            text(412,75,std::to_string(board.idle)+" idle",.78,white,gui::kAlignRight);
            if(!n) text(216,197,"no active batches",.92,gold,gui::kAlignCenter);
            for(int i=start;i<(std::min)(start+4,n);++i) {
                const auto& m=board.machines[i];
                const int dy=111+(i-start)*60;
                band(dy-14,55,i==board.row?gui::Rgb(37,76,101):gui::Rgb(31,49,73));
                couch_items::DrawIcon(world,m.job.item,x+36*s,y+(dy+12)*s,32*s);
                const auto label=m.job.label.empty()?"in progress":m.job.label;
                text(64,dy,label,(std::min)(.81,11./label.size()),white);
                const auto runs="x"+std::to_string(m.job.runs);
                text(412,dy,runs,(std::min)(.81,6./runs.size()),gold,gui::kAlignRight);
                auto place=m.name;
                if(m.target.x>=0 && m.target.x<1344 && m.target.y>=0 && m.target.y<1344)
                    place+="  "+std::string(1,char('a'+int(m.target.x)/192))+std::to_string(1+int(m.target.y)/192);
                // P2 inside a guest's GUI transform is a placeholder for
                // that guest. Keep attribution to a real P2 unambiguous.
                if(m.owner) place+="  by "+std::to_string(m.owner);
                text(64,dy+24,place,(std::min)(.68,13./place.size()),accent);
                if(m.job.fraction>=0) text(412,dy+24,std::to_string(int(100*m.job.fraction))+"%",.68,green,gui::kAlignRight);
            }
            band(341,2,gui::Rgb(46,66,92));
            if(n) text(18,361,"up/down "+std::to_string(board.row+1)+"/"+std::to_string(n),.7,white);
            if(n && home::Config().hud) text(412,361,"x mark",.76,accent,gui::kAlignRight);
            text(18,390,board.partial?"scan limited":"loaded stations",.70,gold);
            if(n>4) text(412,390,"lb rb page",.70,white,gui::kAlignRight);
            return;
        }
        if(book.list) {
            const auto& list=List(owner);
            const bool team=combined[owner-1];
            const int pages=(std::max)(1,(int(list.rows.size())+5)/6);
            const int page=book.page%pages;
            if(list.rows.empty()) {
                text(18,137,"no recipes pinned",.9,gold);
                text(18,182,"r3 in the book to pin",.76,white);
            } else {
                const bool compact=team && LastSeat()>2;
                for(int who=1;who<=LastSeat();++who) {
                    if(!Included(who) || (!team && party::Owner(owner)!=who)) continue;
                    const auto& pin=GoalFor(who);
                    const auto& r=pin.recipe;
                    const auto prefix=compact?std::to_string(who)+"  ":"p"+std::to_string(who)+"  ";
                    const auto caption=prefix+(r.cost.empty()?"no pin":pin.unlocked!=1?"locked recipe":
                        r.name+" x"+std::to_string(pin.quantity));
                    const int col=compact?(who-1)%2:0, row=compact?(who-1)/2:who-1;
                    text(18+col*202,team?70+row*26:83,caption,(std::min)(.78,(compact?10.:21.)/caption.size()),gold);
                }
                band(114,27,gui::Rgb(37,76,101));
                text(20,127,"material",.68,white);
                text(330,127,book.stockView?"pack / stored":"have / need",.64,white,gui::kAlignRight);
                text(412,127,"short",.67,white,gui::kAlignRight);
                for(int j=0;j<6 && page*6+j<int(list.rows.size());++j) {
                    const auto& row=list.rows[page*6+j];
                    const int dy=158+j*27;
                    const int diff=row.have<0 || row.required<0?-1:(std::max)(0,row.required-row.have);
                    couch_items::DrawIcon(world,row.item,x+29*s,y+dy*s,21*s);
                    text(48,dy,row.name,(std::min)(.74,8./(std::max)(1.,double(row.name.size()))),white);
                    auto counts=(row.have<0?"?":std::to_string(row.have))+" / "+
                                      (row.required<0?"?":std::to_string(row.required));
                    if(book.stockView) {
                        const int carried=book.pack.count(row.item)?book.pack.at(row.item):0;
                        counts=!book.stockRead || carried<0 || row.have<carried?"? / ?":
                            std::to_string(carried)+" / "+std::to_string(row.have-carried);
                    }
                    text(330,dy,counts,(std::min)(.75,7.2/counts.size()),white,gui::kAlignRight);
                    text(412,dy,diff<0?"?":diff?std::to_string(diff):"-",.72,diff?red:green,gui::kAlignRight);
                }
            }
            if(pages>1) text(18,321,"lb rb  "+std::to_string(page+1)+"/"+std::to_string(pages),.72,white);
            if(!list.rows.empty()) text(412,321,book.stockView?"a totals":"a storage",.73,accent,gui::kAlignRight);
            band(341,2,gui::Rgb(46,66,92));
            text(18,361,team?"x  my list and hud":"x  team list and hud",.78,accent);
            text(18,390,"no items reserved",.7,white);
            text(412,390,"view only",.72,white,gui::kAlignRight);
            return;
        }
        text(277,30,"l3 list",.68,white,gui::kAlignCenter);
        if(book.entries.empty()) {
            text(18,119,"no verified recipes",.93,gold);
            text(18,173,"b back to station",.72,white);
            return;
        }
        const auto& p=book.selection;
        const auto& r=p.recipe;
        const bool revealed=p.unlocked!=0 && !r.concealed;
        if(revealed) couch_items::DrawIcon(world,r.item,x+33*s,y+79*s,34*s);
        else text(33,79,"?",1.1,gold,gui::kAlignCenter);
        const std::string title=revealed?r.name:"???????";
        text(62,79,title,(std::min)(.94,15./(std::max)(1.,double(title.size()))),gold);
        if(revealed) text(412,79,"x"+std::to_string(p.quantity),.94,accent,gui::kAlignRight);
        bool missing=false,unknown=false;
        if(p.unlocked==1) {
            band(103,28,gui::Rgb(37,76,101));
            text(20,117,"material",.68,white);
            text(330,117,"have / need",.67,white,gui::kAlignRight);
            text(412,117,"short",.67,white,gui::kAlignRight);
            const double step=r.cost.empty()?29.:(std::min)(29.,174./r.cost.size());
            const double density=std::clamp(step/25.,.61,1.);
            for(size_t i=0;i<r.cost.size();++i) {
                const auto [id,per]=r.cost[i];
                const double dy=149+i*step;
                const int have=r.stock[i],diff=Short(p,i);
                if(!book.links.empty() && book.links[book.link]==int(i))
                    band(dy-std::floor(step*.45),std::floor(step*.9),gui::Rgb(34,81,104));
                unknown|=diff<0;
                missing|=diff>0;
                couch_items::DrawIcon(world,id,x+29*s,y+dy*s,23*s*density);
                const auto& name=p.names[i];
                text(48,dy,name,(std::min)(.75*density,8./(std::max)(1.,double(name.size()))),white);
                const auto counts=(have<0?std::string("?"):std::to_string(have))+" / "+
                                  std::to_string(TotalCost(per,p.quantity));
                text(330,dy,counts,(std::min)(.76*density,7.2/counts.size()),white,gui::kAlignRight);
                text(412,dy,diff<0?"?":diff?std::to_string(diff):"-",.72*density,diff?red:green,gui::kAlignRight);
            }
            text(412,322,unknown?"check stock":missing?"need materials":"materials ready",.82,
                 (missing||unknown)?gold:green,gui::kAlignRight);
        } else text(18,154,revealed?"recipe changed   reopen":"locked recipe",.79,gold);
        band(341,2,gui::Rgb(46,66,92));
        text(18,360,"lb rb  "+std::to_string(book.row+1)+"/"+std::to_string(book.entries.size()),.70,white);
        if(book.links.size()>1) text(214,360,"x next",.68,accent,gui::kAlignCenter);
        if(p.unlocked==1) {
            text(412,360,"l/r qty",.72,white,gui::kAlignRight);
            text(18,390,Pinned(p,owner)?"r3 unpin":"r3 pin",.8,accent);
        }
        if(!book.links.empty()) text(214,390,"rt open",.78,accent,gui::kAlignCenter);
        text(412,390,"view only",.72,white,gui::kAlignRight);
        return;
    }
    text(412,30,"b close",.80,white,gui::kAlignRight);
    if(!waiting) text(277,30,"l3 jobs",.65,accent,gui::kAlignCenter);
    if(waiting) {
        const auto& job=ui.job;
        const auto& recipe=ui.recipes[ui.row];
        band(52,2,gui::Rgb(46,66,92));
        text(18,82,"in progress",.82,gold);
        text(412,82,"x"+std::to_string(job.runs),.82,gold,gui::kAlignRight);
        couch_items::DrawIcon(world,job.item,x+44*s,y+126*s,38*s);
        text(87,126,job.label,(std::min)(.94,16./(std::max)(1.,double(job.label.size()))),white);
        band(165,9,gui::Rgb(46,66,92));
        if(job.fraction>0) gui::Fill({x+10*s,y+165*s,x+(10+412*job.fraction)*s,y+174*s},gold);
        text(18,210,"queued",.82,accent);
        text(412,210,"x"+std::to_string(ui.quantity),.85,accent,gui::kAlignRight);
        couch_items::DrawIcon(world,recipe.item,x+44*s,y+257*s,38*s);
        text(87,257,recipe.name,(std::min)(.94,16./(std::max)(1.,double(recipe.name.size()))),white);
        band(300,2,gui::Rgb(46,66,92));
        text(18,337,"b close and keep queued",.81,accent);
        text(412,377,"x cancel",.75,white,gui::kAlignRight);
        text(18,377,"pays and starts when free",.75,white);
        return;
    }
    if(ui.phase==Phase::Status) {
        const auto& job=ui.job;
        band(52,2,gui::Rgb(46,66,92));
        text(18,84,"in progress",.82,gold);
        couch_items::DrawIcon(world,job.item,x+45*s,y+145*s,46*s);
        text(88,145,job.label,(std::min)(.97,16./(std::max)(1.,double(job.label.size()))),white);
        text(18,202,"runs left",.8,white);
        text(412,202,std::to_string(job.runs),.85,gold,gui::kAlignRight);
        if(job.fraction>=0) {
            text(18,249,"current run",.78,white);
            text(412,249,std::to_string(int(job.fraction*100))+"%",.83,accent,gui::kAlignRight);
            band(273,12,gui::Rgb(46,66,92));
            if(job.fraction>0) gui::Fill({x+10*s,y+273*s,x+(10+412*job.fraction)*s,y+285*s},accent);
        }
        text(18,309,taken?"partner queued a batch":"a next batch",.8,gold);
        if(!taken) text(412,309,"rt repeat",.78,gold,gui::kAlignRight);
        text(18,344,Tracking(ui,owner) || AutoAlert(ui,owner)?"x stop reminder":"x alert when free",.8,accent);
        text(18,378,"start book",.73,accent);
        if(!taken) text(412,378,extra?"p1/p2 menu":"hold y may pause",.70,white,gui::kAlignRight);
        return;
    }
    if(ui.recipes.empty()) {
        if(ui.nativeCatalog) {
            text(18,89,"no unlocked recipes",.94,gold);
            text(18,173,"start   recipe book",.8,accent);
            text(18,380,full,.71,gold);
            return;
        }
        text(18,89,"repeat a recipe",.94,gold);
        text(18,136,extra?"p1/p2 full menu":"hold y for full menu",.8,white);
        text(18,173,"craft 2 at once from your bag",.73,white);
        text(18,210,"then use lt+a here again",.8,white);
        text(18,270,"only matching recipes",.8,white);
        text(18,300,"appear for this session",.8,white);
        text(18,340,"start   recipe book",.8,accent);
        text(18,380,full,.71,gold);
        return;
    }
    ui.tabs.Draw(x,y,s,accent);
    const int start=ui.tabs.position/kRows*kRows;
    const int pages=(ui.tabs.Size()+kRows-1)/kRows;
    text(18,90,pages>1?"lb rb  "+std::to_string(start/kRows+1)+"/"+std::to_string(pages):"recipe",.69,white);
    text(228,90,"start book",.67,accent,gui::kAlignCenter);
    text(412,90,"can make",.70,gold,gui::kAlignRight);
    if(ui.tabs.Empty()) {
        const bool anyUnlocked=std::any_of(ui.recipes.begin(),ui.recipes.end(),
            [](const Recipe& recipe){return !recipe.concealed;});
        const char* empty=!anyUnlocked?"no unlocked recipes":
            ui.tabs.mode==catalogue::Tabs::Ready?"nothing ready":"all recipes ready";
        text(216,185,empty,.89,white,gui::kAlignCenter);
        text(216,231,"move right stick to switch",.72,accent,gui::kAlignCenter);
        text(216,276,"start   recipe book",.74,gold,gui::kAlignCenter);
        text(18,389,full,.70,gold);
        return;
    }
    for (int i=start;i<(std::min)(start+kRows,ui.tabs.Size());++i) {
        const auto& row=ui.recipes[ui.tabs.rows[i]];
        const int cy=116+(i-start)*29;
        if (i==ui.tabs.position) band(cy-13,27,gui::Rgb(37,76,101));
        if(row.concealed) text(29,cy,"?",.81,gold,gui::kAlignCenter);
        else couch_items::DrawIcon(world,row.item,x+29*s,y+cy*s,24*s);
        text(54,cy,row.name,(std::min)(.86,14./row.name.size()),white);
        text(412,cy,row.concealed?"locked":std::to_string(row.available),.84,
             row.available?gold:gui::Rgb(242,146,153),gui::kAlignRight);
    }
    band(224,2,gui::Rgb(46,66,92));
    const auto& recipe=ui.recipes[ui.row];
    if(recipe.concealed) {
        text(18,246,"locked recipe",.79,gold);
        text(18,389,full,.70,gold);
        return;
    }
    const bool large=ui.quantity>kMaxBatch;
    const bool shortfall=large && recipe.available<ui.quantity;
    text(18,246,"have / need",.77,white);
    if(ui.batchChanged) text(412,246,"qty changed",.77,gold,gui::kAlignRight);
    else if(shortfall) text(412,246,"short  x 1",.75,gui::Rgb(255,154,151),gui::kAlignRight);
    else if(LargeAllowed(ui.target,recipe) && recipe.available>kMaxBatch)
        text(412,246,std::string(ui.quantity==1?"x 10  rt+x ":"x 1  rt+x ")+
            std::to_string(recipe.available),.72,accent,gui::kAlignRight);
    else if(ui.warning) text(412,246,"check recipe",.77,gui::Rgb(255,154,151),gui::kAlignRight);
    else if(ui.recipes[ui.row].batchLimit==1) text(412,246,"one at a time",.72,accent,gui::kAlignRight);
    else text(412,246,ui.quantity==1?"x max":"x one",.77,accent,gui::kAlignRight);
    const size_t columns=recipe.cost.size()>4?3:2;
    const size_t costRows=(recipe.cost.size()+columns-1)/columns;
    const double step=costRows<=2?32.:63./costRows;
    const double density=(std::min)(1.,step/22.);
    for (size_t i=0;i<recipe.cost.size();++i) {
        const auto ingredient=recipe.cost[i];
        const double left=24+418.*(i%columns)/columns;
        const double dy=(costRows<=2?275.:262.+step*.5)+step*(i/columns);
        const int have=recipe.stock[i], need=TotalCost(ingredient.second,ui.quantity);
        couch_items::DrawIcon(world,ingredient.first,x+left*s,y+panelSize.Y(dy)*s,23*s*density);
        auto label=(have<0?std::string("?"):std::to_string(have))+" / "+std::to_string(need);
        const bool shortItem=have>=0 && have<need;
        const auto red=gui::Rgb(250,148,148);
        const double cell=418./columns;
        const auto deficit=shortItem?"-"+std::to_string(need-have):std::string{};
        const double room=cell-34;
        const double scale=(std::min)(.78*density,(room-(shortItem?10:0))/(18.*(label.size()+deficit.size())));
        text(left+18,dy,label,scale,have<need?red:white);
        if(shortItem) text(left+cell-16,dy,deficit,scale,red,gui::kAlignRight);
    }
    band(330,2,gui::Rgb(46,66,92));
    const bool next=ui.phase==Phase::Next;
    const char* action=shortfall?"need x":ui.batchChanged?"a review x":
                       next?"a queue x":"a craft x";
    if(!recipe.available && !large) {
        const bool unknown=std::find(recipe.stock.begin(),recipe.stock.end(),-1)!=recipe.stock.end();
        bool missing=false;
        for(size_t i=0;i<recipe.cost.size();++i) missing|=recipe.stock[i]<recipe.cost[i].second;
        text(18,352,unknown?"check stock":missing?"need materials":"check recipe",.70,gui::Rgb(255,154,151));
    } else text(18,352,std::string(action)+std::to_string(ui.quantity),.8,accent);
    text(412,352,"left/right qty",.72,gold,gui::kAlignRight);
    if(taken) text(18,389,"partner queued a batch",.75,gold);
    else if(next) text(18,389,"starts when free   "+std::to_string(ui.job.runs)+" left",.73,gold);
    else text(18,389,full,.70,gold);
    if(large && !shortfall && !taken) {
        ui.previewed=ui.quantity;
        ui.previewEpoch=couch_input::FocusEpoch();
    } else ui.previewed=0;
}
namespace {
bool PhoneBrowsing(const Panel& ui,int seat) {
    if(!party::Joined(seat) || !(party::game.online&party::Bit(seat)) ||
       party::Fighting() || party::Fallen() || party::Voting() || party::game.failed ||
       !ui.nativeCatalog || ui.target.id<=0 || ui.phase!=Phase::Browse ||
       ui.book.open || ui.quantity!=1 || ui.batchChanged || ui.batchChord) return false;
    return !OtherQueued(seat,ui.target.id);
}
}
#ifdef COUCH_FOUR
std::string PhoneCraft(CInstance* first,int seat,int item,int station,const std::vector<std::pair<int,int>>& needs) {
    if(!first || !party::Joined(seat) || station<=0 || item<0 || item>65535 || needs.empty() ||
       !couch::Active() || home::SettingsOpen() || home::nativeOverlayHidden || couch_input::SharedMenu() ||
       couch::P1Down() || (seat>1 && !(home::Data(seat).hp>0))) return "Continue on TV.";
    const unsigned roster=party::revision;
    party::Scope scope(seat);
    const int owner=party::Lane(seat);
    const auto& ui=ForOwner(owner);
    if(ui.target.id!=station || !PhoneBrowsing(ui,seat)) return "Open this station for one craft on TV.";
    const auto target=ui.target;
    auto* actor=seat==1?first:puppet::Instance(couch::GuestPeer());
    if(!actor || (seat>1 && actor==first) ||
       !LivePlayer(first,Integer(GetBuiltinReal(first,va::YYVar_id))) ||
       !LivePlayer(actor,Integer(GetBuiltinReal(actor,va::YYVar_id))) ||
       GetBuiltinReal(actor,va::YYVar_object_index)!=obj::player ||
       couch_items::NativeUI(first) || !InReach(first,actor,target))
        return "Move back to the station.";
    if(!Idle(first,station) || PartnerQueued(owner,station)) return "This station is busy.";
    auto entry=std::find_if(ui.recipes.begin(),ui.recipes.end(),[&](const Recipe& r) {
        return r.item==item && r.native && !r.concealed && r.recognized && r.cost==needs;
    });
    if(entry==ui.recipes.end()) return "Recipe changed. Review it again.";
    // Keep only a copy across runner calls. This never borrows a different
    // seat's selection or changes the TV cursor to match the phone.
    const Recipe chosen=*entry;
    if(!Affordable(first,target,chosen,1)) return "Check the recipe and materials.";
    if(roster!=party::revision || !PhoneBrowsing(ui,seat) || ui.target.id!=station ||
       !Same(FindInstance(station),target)) return "Station changed. Review it again.";
    return Commit(first,actor,owner,&chosen);
}
#endif

std::vector<companion::Work> PhoneJobs(CInstance* first) {
    std::vector<companion::Work> jobs;
    const auto now=GetTickCount64();
    const auto append=[&](const Order& order,bool free) {
        const auto& t=order.target;
        const auto* kind=stations::Lookup(t.object);
        auto* station=FindInstance(t.id);
        if(!kind || !station || IsDeactivated(station) || !Same(station,t) ||
           !MatchesOrder(order,t,order.item,order.runs)) return;
        int item=0,runs=0,percent=-1;
        if(free) {
            if(orders.count(t.id) || Reserved(t.id) || !Idle(first,t.id)) return;
        } else {
            if(!Running(first,t.id,item,runs) || !MatchesOrder(order,t,item,runs)) return;
            const auto part=JobProgress(t.id);
            if(part>=0) percent=int(part*100);
        }
        jobs.push_back({order.seat,t.id,runs,percent,order.label,kind->label,free});
    };
    // A follow-up belongs to the player who confirmed it, even when a
    // different player started the run currently in the station.
    for(int seat=1;seat<=LastSeat();++seat) {
        const auto& next=deferred[seat];
        const auto& t=next.target;
        if(t.id<=0 || next.paying || !Included(seat) || next.roster!=party::revision) continue;
        const auto* kind=stations::Lookup(t.object);
        int item=0,runs=0;
        if(!kind || !Same(FindInstance(t.id),t) || !Running(first,t.id,item,runs) ||
           item!=next.job.item || runs>next.job.runs) continue;
        jobs.push_back({seat,t.id,next.quantity,-1,next.recipe.name,kind->label,false,true});
    }
    for(const auto& [id,order]:orders) append(order,false);
    for(const auto& note:recentlyFree) if(note.until>now) append(note.order,true);
    return jobs;
}

// Copy only rows from an open native catalogue. Read stock on the game
// thread after copying: a phone can browse beyond the current four TV rows.
std::vector<companion::Recipe> VisibleRecipes(CInstance* first) {
    std::vector<companion::Recipe> result;
    if(!first || !LivePlayer(first,Integer(GetBuiltinReal(first,va::YYVar_id)))) return result;
    for(int seat=1;seat<=4;++seat) {
        if(!party::Joined(seat)) continue;
        const auto& ui=StationFor(seat);
        if(ui.target.id==kNoOne || !ui.nativeCatalog || !Same(FindInstance(ui.target.id),ui.target)) continue;
        const auto* station=stations::Lookup(ui.target.object);
        if(!station) continue;
        const bool browsing=PhoneBrowsing(ui,seat);
        for(const auto& row:ui.recipes) {
            if(!row.native || row.concealed || row.name.empty() || row.cost.empty()) continue;
            auto it=std::find_if(result.begin(),result.end(),[&](const auto& r){return r.item==row.item;});
            if(it==result.end()) {
                if(result.size()>=128) continue;
                result.push_back({row.item,row.name,station->label,row.cost});
                it=result.end()-1;
            }
            if(browsing && row.recognized && row.cost==it->needs) it->stations[seat]=ui.target.id;
        }
    }
    Counts counts;
    for(auto& recipe:result) for(const auto& ingredient:recipe.needs) {
        const int amount=IngredientCount(first,ingredient.first,&counts);
        if(amount>=0) recipe.stock.emplace(ingredient.first,amount);
    }
    return result;
}
} // namespace coop::couch_craft
