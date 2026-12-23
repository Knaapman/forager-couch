#include "party_seats.h"
#include "couch_stations.h"
// Vault and market inventory Step handlers own both sides of their transfers.
// Read the live stock here. A full transaction goes through the original UI,
// never a sequence of synthetic RemoveItem, GainItem or currency writes.
#include "couch_trade.h"
#include "couch_filter.h"
#include "couch.h"
#include "puppet.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <vector>

namespace coop::couch_trade {
namespace {
using namespace yyc;
// Steam build 6160665. Both Create events initialize slot[i,0..2] and
// maxSlots. ItemCount reads vault columns 0/1. objMarket Other_13 fills
// column 2 with the unit price used by objMarketInventory Step_0.
constexpr int kSlots=0x7C4,kCapacity=0x639,kWallet=0x10C,kEmpty=-4;
constexpr int kRows=9;
enum class Kind { None,Vault,Market };
struct Row {
    int item=kEmpty,pack=-1;
    double count=0,price=-1;
    std::string label;
};
struct Target {
    int host=0,id=0,object=0;
    double x=0,y=0;
    Kind kind=Kind::None;
};
constexpr int kVault=114,kScanLimit=96,kPerPage=6;
struct Location {
    std::string island;
    double count;
    bool here;
};
struct Search {
    int item=kEmpty,page=0;
    std::string label;
    std::vector<Location> hits;
    double total=-1;
    int Pages() const { return (std::max)(1,(int(hits.size())+kPerPage-1)/kPerPage); }
};
struct Panel : Target {
    int rows=0,selected=0,axis=0,tick=0;
    double coins=-1;
    std::array<Row,kRows> stock{};
    int quantity=1;
    Search search;
    catalogue::Tabs tabs;
    bool Filter(){
        return tabs.Filter(rows,selected,[&](int i) {
            if(tabs.mode==catalogue::Tabs::All) return true;
            const auto& item=stock[i];
            if(item.item==kEmpty || item.count<1) return false;
            const bool market=kind==Kind::Market;
            if(market?(coins<0 || item.price<=0):item.pack<0) return false;
            const bool yes=market?coins>=item.price:item.pack>0;
            return yes==(tabs.mode==catalogue::Tabs::Ready);
        });
    }
};
Panel panels[2];
struct Mark { Target target; int row=0,item=kEmpty; catalogue::Tabs tabs; };
Mark marks[2];
#ifdef COUCH_FOUR
party::GuestBank couch_tradepanelsSeats(panels[1],marks[1]);
#endif

int Id(double v) {
    return v>0 && v<=(std::numeric_limits<int>::max)() && std::floor(v)==v ? int(v) : 0;
}
int Instance(CInstance* p) { return p?Id(GetBuiltinReal(p,va::YYVar_id)):0; }
Kind Identify(CInstance* target) {
    if(!target || IsDeactivated(target)) return Kind::None;
    RValue arg=Real(GetBuiltinReal(target,va::YYVar_object_index)),out{};
    if(!Id(arg.real)) return Kind::None;
    const auto name=CallBuiltin("object_get_name",target,1,&arg,&out)?ToString(out):"";
    Free(&out);
    const auto* entry=stations::Match(int(arg.real),name);
    if(!entry || entry->route!=stations::Route::Trade) return Kind::None;
    return entry->object==kVault?Kind::Vault:Kind::Market;
}
bool Host(CInstance* first,int id) {
    return id>0 && first && FindInstance(id)==first && !IsDeactivated(first) &&
           GetBuiltinReal(first,va::YYVar_room)==kRoomGame;
}
bool Same(CInstance* target,const Target& ui) {
    return target && !IsDeactivated(target) && Instance(target)==ui.id &&
           GetBuiltinReal(target,va::YYVar_object_index)==ui.object &&
           GetBuiltinReal(target,va::YYVar_x)==ui.x && GetBuiltinReal(target,va::YYVar_y)==ui.y;
}
bool Near(CInstance* actor,const Target& ui) {
    return stations::Reachable(actor,ui.id,ui.x,ui.y);
}

double Read(int id,int key,int index=kNoArrayIndex) {
    RValue cell{};
    const bool ok=index==kNoArrayIndex ? GetVar(id,key,&cell) : GetVarAt(id,key,index,&cell);
    const double n=ok && IsNumber(cell)?ToReal(cell):-1;
    Free(&cell);
    return std::isfinite(n)?n:-1;
}
bool Count(double n) { return n>=0 && n<=9007199254740991. && std::floor(n)==n; }
int Size(CInstance* first,RValue& slots,int row=-1) {
    RValue args[]={slots,Real(row)},out{};
    const auto fn=row<0?"array_height_2d":"array_length_2d";
    const int n=CallBuiltin(fn,first,row<0?1:2,args,&out) && IsNumber(out)?Id(ToReal(out)):0;
    Free(&out);
    return n;
}
bool ReadRows(CInstance* first,Panel& ui,RValue& slots,int n) {
    if(!GetVar(ui.id,kSlots,&slots) || (slots.kind&kKindMask)!=kArray) return false;
    const int rows=Size(first,slots);
    // Vault Create allocates all nine rows even before the slot upgrade.
    if(rows<n || rows>kRows) return false;
    for(int i=0;i<n;++i) {
        // A YYC read past the end of a row could grow that row.
        if(Size(first,slots,i)!=3) return false;
        const int base=i*kArray2dStride;
        const double item=Read(ui.id,kSlots,base),qty=Read(ui.id,kSlots,base+1);
        if(!Count(qty)) return false;
        if(item==kEmpty && qty==0) continue;
        if(!Count(item) || item>65535) return false;
        Row& r=ui.stock[i];
        r.item=int(item);
        r.count=qty;
        if(ui.kind==Kind::Market) {
            const double price=Read(ui.id,kSlots,base+2);
            if(Count(price) && price>0) r.price=price;
        }
    }
    return true;
}
bool Load(CInstance* first,Panel& ui) {
    const int n=Id(Read(ui.id,kCapacity));
    RValue slots{};
    const bool ok=(n==6 || n==9) && ReadRows(first,ui,slots,n);
    Free(&slots);
    if(ok) ui.rows=n;
    return ok;
}
// Search only active vaults. Retain plain display data, never remote
// instances, menus, or transfer targets. Discard a partial or duplicate scan.
void Locate(CInstance* first,Panel& ui) {
    auto& query=ui.search;
    query.hits.clear();
    query.total=-1;
    ui.tick=0;
    const int n=Id(CallReal(first,"instance_number",{kVault}));
    if(n<=0 || n>kScanLimit) return;
    std::vector<Location> hits;
    std::set<int> seen;
    double total=0;
    for(int i=0;i<n;++i) {
        const int id=Id(CallReal(first,"instance_find",{kVault,double(i)}));
        if(!id || !seen.insert(id).second) return;
        auto* vault=FindInstance(id);
        if(Identify(vault)!=Kind::Vault || Instance(vault)!=id) return;
        Panel data;
        data.kind=Kind::Vault;
        data.id=id;
        if(!Load(first,data)) return;
        double stored=0;
        for(const auto& row:data.stock) if(row.item==query.item) {
            if(row.count>9007199254740991.-stored) return;
            stored+=row.count;
        }
        if(stored<=0) continue;
        if(stored>9007199254740991.-total) return;
        total+=stored;
        // Same 7-by-7 overworld and tile size as the land map.
        const double x=GetBuiltinReal(vault,va::YYVar_x),y=GetBuiltinReal(vault,va::YYVar_y);
        std::string code="?";
        if(x>=0 && y>=0 && x<7*192 && y<7*192) code={char('a'+int(x)/192),char('1'+int(y)/192)};
        hits.push_back({code,stored,id==ui.id});
    }
    if(!seen.count(ui.id) || CallReal(first,"instance_number",{kVault})!=n) return;
    std::stable_sort(hits.begin(),hits.end(),[](const auto& a,const auto& b) {
        return a.here!=b.here?a.here:a.island<b.island;
    });
    query.hits=std::move(hits);
    query.total=total;
    query.page=(std::min)(query.page,query.Pages()-1);
}
int Limit(const Row& r) {
    return r.item!=kEmpty && r.count>0?int((std::min)(r.count,1000000000.)):1;
}
int Affordable(const Row& r,double coins) {
    if(!Count(coins) || !Count(r.price) || r.price<=0 || r.count<1) return 1;
    const auto n=static_cast<long long>(coins)/static_cast<long long>(r.price);
    return int(std::clamp<long long>(n,1,Limit(r)));
}
void Refresh(CInstance* first,Panel& ui) {
    const int focused=ui.rows?ui.stock[ui.selected].item:kEmpty;
    ui.tick=0;
    ui.rows=0;
    ui.stock={};
    ui.coins=ui.kind==Kind::Market ? Read(ui.host,kWallet) : -1;
    // Never display a stale snapshot after a failed validation.
    if(!Load(first,ui)) { ui.stock={};ui.quantity=1;ui.Filter();return; }
    const int n=ui.rows;
    ui.selected=(std::min)(ui.selected,n-1);
    // Keep the inspected item in focus when another player sorts or moves
    // the stack. A sold-out item leaves the cursor on the same slot.
    if(focused!=kEmpty && ui.stock[ui.selected].item!=focused) {
        for(int i=0;i<n;++i) if(ui.stock[i].item==focused) {ui.selected=i;break;}
    }
    const auto& choice=ui.stock[ui.selected];
    ui.quantity=choice.item==focused?(std::min)(ui.quantity,Limit(choice)):1;
    std::map<int,int> bag;
    const bool known=couch_items::Backpack(first,bag);
    for(auto& row:ui.stock) if(row.item!=kEmpty) {
        // Label and DrawIcon bounds-check against the running Data.items table.
        row.label=couch_items::Label(first,row.item);
        if(known) row.pack=bag[row.item];
    }
    if(ui.Filter()) ui.quantity=1;
}
std::string Amount(double n) { return Count(n)?std::to_string(static_cast<long long>(n)):"-"; }
std::string Estimate(const Row& row,int qty,double coins,bool nl) {
    if(qty<1 || qty>row.count || !Count(row.price) || row.price<=0 ||
       static_cast<long long>(row.price)>9007199254740991LL/qty)
        return nl?"prijs onbekend":"price unavailable";
    const double price=row.price*qty;
    std::string line="x"+std::to_string(qty)+"   "+Amount(price)+(nl?" munten":" coins");
    if(!Count(coins)) return line;
    line+="   "+Amount(std::abs(coins-price));
    if(coins<price) return line+(nl?" tekort":" short");
    return line+(nl?" over":" left");
}
} // namespace

bool Supports(CInstance* target) { return Identify(target)!=Kind::None; }
bool Active(int owner) { return (owner==1 || owner==2) && panels[owner-1].id>0; }
void Close(int owner) { if(Active(owner)) panels[owner-1]={}; }
void Reset() {
    Close(1);
    Close(2);
    marks[0]=marks[1]={};
}

bool Inspect(CInstance* first,CInstance* target,int owner) {
    if((owner!=1 && owner!=2) || !first || !target) return false;
    Panel ui;
    ui.tabs.tilted=true; // release the aim stick before filtering
    ui.host=Instance(first);
    ui.kind=Identify(target);
    if(!Host(first,ui.host) || ui.kind==Kind::None) return false;
    ui.id=Instance(target);
    ui.object=Id(GetBuiltinReal(target,va::YYVar_object_index));
    ui.x=GetBuiltinReal(target,va::YYVar_x);
    ui.y=GetBuiltinReal(target,va::YYVar_y);
    if(!ui.id || FindInstance(ui.id)!=target || !std::isfinite(ui.x) || !std::isfinite(ui.y) ||
       !Near(owner==1?first:puppet::Instance(couch::GuestPeer()),ui)) return false;
    Refresh(first,ui);
    panels[owner-1]=ui;
    return true;
}

int Bookmark(int owner) {
    if(!Active(owner)) return -1;
    const auto& ui=panels[owner-1];
    marks[owner-1]={ui,ui.selected,ui.stock[ui.selected].item,ui.tabs};
    return ui.id;
}

bool Resume(CInstance* first,CInstance* actor,int owner,int id) {
    if((owner!=1 && owner!=2) || id<=0 || Active(owner)) return false;
    const auto mark=marks[owner-1];
    marks[owner-1]={};
    auto* target=FindInstance(id);
    if(mark.target.id!=id || !Host(first,mark.target.host) || !Same(target,mark.target) ||
       !Near(actor,mark.target) || Identify(target)!=mark.target.kind || !Inspect(first,target,owner)) return false;
    auto& ui=panels[owner-1];
    ui.tabs=mark.tabs;ui.tabs.tilted=true;
    if(mark.row<ui.rows && ui.stock[mark.row].item==mark.item) ui.selected=mark.row;
    else if(mark.item!=kEmpty) for(int i=0;i<ui.rows;++i) {
        if(ui.stock[i].item==mark.item) {ui.selected=i;break;}
    }
    ui.Filter();
    return true;
}

bool Step(CInstance* first,CInstance* second,const couch_input::Pad& pad,int owner) {
    if(!Active(owner)) return false;
    auto& ui=panels[owner-1];
    CInstance* target=FindInstance(ui.id);
    if(!pad.connected || !Host(first,ui.host) ||
       !Same(target,ui) || !Near(owner==1?first:second,ui) || couch_input::SharedMenu()) {
        Close(owner);
        return false;
    }
    constexpr unsigned b=XINPUT_GAMEPAD_B,x=XINPUT_GAMEPAD_X;
    if(ui.search.item!=kEmpty) {
        if((pad.pressed&b) || pad.pressed==x) {
            ui.search={};ui.tabs.tilted=true;
            Refresh(first,ui);
            return false;
        }
        const int page=int(bool(pad.pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER))-
                       int(bool(pad.pressed&XINPUT_GAMEPAD_LEFT_SHOULDER));
        if(++ui.tick>=90 || page || pad.pressed==XINPUT_GAMEPAD_A) Locate(first,ui);
        const int pages=ui.search.Pages();
        ui.search.page=(ui.search.page+page+pages)%pages;
        return false; // no native menu while inspecting remote vaults
    }
    if(pad.pressed&b) {Close(owner);return false;}
    const int prior=ui.tabs.Empty()?kEmpty:ui.stock[ui.selected].item;
    if(ui.tabs.Flick(pad.rx,prior)){
        Refresh(first,ui);
        ui.tabs.Restore(ui.stock,ui.selected,[](const Row& row){return row.item;});
        ui.Filter();
        ui.quantity=1;
        return false;
    }
    // PanelButtons emits this edge only after a fresh, uninterrupted Y hold.
    // The full menu re-reads current funds, stock and capacity itself.
    if(pad.pressed==XINPUT_GAMEPAD_Y && pad.down==XINPUT_GAMEPAD_Y) {
        const bool open=Identify(target)==ui.kind && !couch_items::NativeUI(first);
        Close(owner);
        if(!open) return false;
        PerformEvent(target,first,kEvOther,kEvUser0+1);
        return true;
    }
    const int axis=pad.y>.55f?1:pad.y<-.55f?-1:0;
    int delta=int(bool(pad.pressed&XINPUT_GAMEPAD_DPAD_DOWN))-int(bool(pad.pressed&XINPUT_GAMEPAD_DPAD_UP));
    if(!delta && axis!=ui.axis) delta=axis;
    ui.axis=axis;
    const int adjust=int(pad.pressed==XINPUT_GAMEPAD_DPAD_RIGHT)-int(pad.pressed==XINPUT_GAMEPAD_DPAD_LEFT);
    if(++ui.tick>=15 || delta || adjust || pad.pressed==x || pad.pressed==XINPUT_GAMEPAD_A) Refresh(first,ui);
    if(ui.tabs.Empty()) return false;
    if(delta) {
        ui.tabs.position=(ui.tabs.position+ui.tabs.Size()+delta)%ui.tabs.Size();
        ui.selected=ui.tabs.rows[ui.tabs.position];
        ui.quantity=1;
        return false;
    }
    const auto& row=ui.stock[ui.selected];
    if(row.item==kEmpty || row.item!=prior) return false;
    if(ui.kind==Kind::Market) {
        if(adjust) ui.quantity=std::clamp(ui.quantity+adjust,1,Limit(row));
        if(pad.pressed==x) ui.quantity=ui.quantity>1?1:Affordable(row,ui.coins);
    } else if(pad.pressed==x) {
        ui.search.item=row.item;
        ui.search.label=row.label;
        Locate(first,ui);
    }
    return false;
}

void Draw(CInstance* world,bool bottom,int owner) {
    if(!world || !Active(owner)) return;
    const auto& ui=panels[owner-1];
    const bool market=ui.kind==Kind::Market;
    const auto& config=home::Config();
    const bool nl=config.dutch!=0;
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s;
    const int visible=ui.tabs.Size();
    const int pitch=visible<=6?31:23;
    const int compact=ui.search.item!=kEmpty?0:!visible?118:(std::max)(0,200-visible*pitch);
    const double y=h*(bottom ? (owner==1 ? .25 : .75) : .5)-207*s;
    const int accent=home::Color(party::ColorIndex(party::Owner(owner),config.color1,config.color2));
    const int gold=gui::Rgb(255,230,151),white=gui::kWhite;
    auto text=[&](double dx,double dy,const std::string& str,double scale,int colour,double width,bool right=false) {
        if(dy>=318) dy-=compact;
        const double fit=(std::min)(scale,width/(18.*(std::max)(size_t(1),str.size())));
        gui::Text(x+dx*s,y+dy*s,str,fit*s,colour,right?gui::kAlignRight:gui::kAlignLeft);
    };
    gui::PersonalPanel({x,y,x+432*s,y+(414-compact)*s},s);
    const auto title=("p"+std::to_string(party::Owner(owner))+" ")+(market?(nl?"markt":"market"):(nl?"kluis":"vault"));
    text(18,30,title,1.03,accent,182);
    if(market) text(414,30,(nl?"munten ":"coins ")+Amount(ui.coins),.83,gold,205,true);
    if(ui.search.item!=kEmpty) {
        const auto& q=ui.search;
        const int offset=q.page*kPerPage;
        text(414,30,std::to_string(q.page+1)+"/"+std::to_string(q.Pages()),.75,white,130,true);
        couch_items::DrawIcon(world,q.item,x+32*s,y+70*s,28*s);
        text(56,70,q.label,.93,white,354);
        if(q.total<0) text(18,168,nl?"zoeken mislukt":"scan unavailable",.90,white,392);
        else {
            text(18,108,nl?"actieve kluizen":"active vaults",.83,gold,218);
            text(414,108,Amount(q.total),.83,gold,160,true);
            for(int i=offset;i<(std::min)(int(q.hits.size()),offset+kPerPage);++i) {
                const auto& hit=q.hits[i];
                const auto name=(nl?"eiland ":"island ")+hit.island+
                    (hit.here?(nl?"   hier":"   here"):"");
                const double cy=144.+(i-offset)*30.;
                text(20,cy,name,.78,hit.here?accent:white,222);
                text(414,cy,Amount(hit.count),.78,white,160,true);
            }
            if(q.hits.empty()) text(18,178,nl?"geen voorraad":"none in active vaults",.8,white,390);
        }
        text(18,327,nl?"alleen actieve kluizen":"active vaults only",.76,gold,395);
        text(18,356,nl?"lb rb pagina   a vernieuw":"lb rb pages   a refresh",.72,white,395);
        text(18,384,nl?"b terug naar kluis":"b back to nearby vault",.74,white,395);
        return;
    }
    ui.tabs.Draw(x,y,s,accent,nl,market?(nl?"koop":"can buy"):(nl?"in tas":"in pack"),
        market?(nl?"tekort":"short"):(nl?"mist":"absent"));
    if(visible) {
        text(20,89,nl?"voorwerp":"item",.67,gold,201);
        text(296,89,nl?"aantal":"qty",.67,gold,68,true);
        text(412,89,market?(nl?"prijs":"each"):(nl?"tas":"pack"),.67,gold,107,true);
        for(int row=0;row<visible;++row) {
            const int i=ui.tabs.rows[row];
            const double cy=112.+pitch*row;
            const auto& r=ui.stock[i];
            if(i==ui.selected) gui::Fill({x+12*s,y+(cy-12)*s,x+420*s,y+(cy+12)*s},accent,.23);
            if(r.item==kEmpty) {
                text(46,cy,nl?"leeg":"empty",.65,white,170);
                continue;
            }
            couch_items::DrawIcon(world,r.item,x+29*s,y+cy*s,21*s);
            text(46,cy,r.label,.73,white,176);
            text(296,cy,Amount(r.count),.73,white,68,true);
            text(412,cy,Amount(market?r.price:r.pack),.73,market?gold:white,108,true);
        }
        const auto& selected=ui.stock[ui.selected];
        if(selected.item!=kEmpty) {
            text(18,318,selected.label,.76,accent,235);
            text(414,318,(nl?"teamtas ":"team pack ")+Amount(selected.pack),.72,white,154,true);
            if(market) text(18,340,Estimate(selected,ui.quantity,ui.coins,nl),.69,gold,395);
            else if(const auto value=couch_items::ValueLabel(world,selected.item); !value.empty())
                text(414,340,value,.69,gold,154,true);
        }
    } else {
        const bool unknown=!ui.rows || (market && !Count(ui.coins)) ||
            std::any_of(ui.stock.begin(),ui.stock.end(),[&](const Row& row){
                return row.item!=kEmpty && (market?row.price<=0:row.pack<0);
            });
        text(18,135,unknown?(nl?"voorraad onbekend":"stock unavailable"):
             (nl?"geen resultaten":"no matches   rs to switch"),.80,white,395);
    }
    if(!visible || ui.stock[ui.selected].item==kEmpty)
        text(18,352,nl?"omhoog/omlaag   a vernieuw   b terug":"up/down   a refresh   b back",.72,white,395);
    else if(market) {
        const auto hint=std::string(nl?"l/r aantal   x ":"l/r qty   x ")+(ui.quantity>1?"1":"max")+
                        (nl?"   a vernieuw   b terug":"   a refresh   b back");
        text(18,362,hint,.68,white,395);
    } else text(18,362,nl?"x zoek   a vernieuw   b terug":"x locate   a refresh   b back",.72,white,395);
    if(party::Owner(owner)>2){
        text(18,384,market?"p1 can open trade":"p1 can transfer",.72,gold,395);
        return;
    }
    const auto full=market?(nl?"houd y   handel pauzeert beiden":"hold y   trade pauses all"):
                           (nl?"houd y   verplaatsen pauzeert":"hold y   transfers pause all");
    text(18,384,full,.72,gold,395);
}
}
