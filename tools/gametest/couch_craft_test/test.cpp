// Standalone doubles. Synthetic game objects and a few representative item
// rows. No Steam, game assets, saves, hooks or controller API calls.
#include "yyc.h"
#include "couch.h"
#include "puppet.h"
#include <limits>
#include "couch_craft.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>
#define CHECK(expr) do { if(!(expr)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr); std::exit(1); } } while(false)

namespace yyc {
struct CInstance {
    int id,kind,x;
    int item=-4,runs=0,original=-4,duration=0;
    bool asleep=false;
    double timer=0,goal=90;
};
}
namespace sim {
using namespace yyc;
double hit[2]={-4,-4},stationGap=27;
CInstance p1{1,22,0},p2{2,22,100},station{100,110,0},other{101,110,100};
std::map<int,int> bag;
// Deliberately absent from Backpack(). ItemCount and RemoveItem can use
// storage even if there is no corresponding stack in the shared backpack.
std::map<int,int> vault;
int unreadableStock=-1;
std::map<int,int> stockQueries;
std::map<int,int> spent;
std::vector<double> cost;
// Most scenarios need a single mutable price. Mixed recipe books also
// exercise distinct material rows and unlocks at the same station.
std::map<int,std::vector<double>> prices;
std::set<int> lockedItems;
std::vector<int> stationOutputs,stationOffers;
bool exposeCatalog=false, temporarilyUnreadable=false, incompatibleStructure=false;
bool removedOfferOnPayment=false;
const std::vector<double>& Price(int id) {
    auto it=prices.find(id);
    return it==prices.end()?cost:it->second;
}
std::string note;
std::map<int,std::string> labels;
bool missingSlot=false,menu=false,locked=false,failedWrite=false,brokenBag=false;
bool replaced=false,guestMenu=false,extraStructure=false,forgeUnlocked=false;
bool nuclearUpgrade=false;
int room=kRoomGame;
int structureType=109,stonePrice=13;
int fresh=0;
int debits=0,gains=0,reads=0,time=90,limit=10,failItem=-1,jobSize=2,rowSize=7,fault=0,recipient=0;
std::set<std::string> text;
std::vector<int> drawnIcons;
double screenW=1280,screenH=720;
bool measure=false;
double originX=0,originY=0,panelScale=1,previousEnd=0,panelHeight=0;
}

namespace couch_input { unsigned epoch=0; unsigned FocusEpoch(){return epoch;} bool SharedMenu() {return sim::guestMenu;} }
namespace coop::puppet {
yyc::CInstance* Instance(net::PeerId id) {CHECK(id==couch::GuestPeer());return &sim::p2;}
}
namespace yyc {
CInstance* FindInstance(int id) {
    static CInstance replacement{1,22,0};
    if(id==1) return sim::replaced?&replacement:&sim::p1;
    if(id==2) return &sim::p2;
    return id==100?&sim::station:id==101?&sim::other:nullptr;
}
bool IsDeactivated(const CInstance* actor) { return actor->asleep; }
double GetBuiltinReal(CInstance* actor,uint32_t key) {
    CHECK(actor!=&sim::p1 || !sim::replaced);
    if(key==va::YYVar_id) return actor->id;
    if(key==va::YYVar_object_index) return actor->kind;
    if(key==va::YYVar_x) return actor->x;
    if(key==va::YYVar_y) return 0;
    CHECK(key==va::YYVar_room); return sim::room;
}
void PerformEvent(CInstance*,CInstance* actor,int ev,int which) {
    CHECK(actor==&sim::p1 && ev==kEvOther && which==kEvUser0+1);
    sim::menu=true;
}
RValue Real(double x) { RValue v{};v.real=x;return v; }
double ToReal(const RValue& x){ CHECK(x.kind==kReal);return x.real; }
bool IsNumber(const RValue& x){ return x.kind==kReal; }
RValue Tag(int id,uint32_t kind=kArray){ RValue v{};v.kind=kind;v.i32=id;return v; }
void Free(RValue*){}
std::string ToString(const RValue& x){
    CHECK(x.kind==kString);
    if(x.i32==1903) return "Forager";
    if(x.i32==1904) return "furnace";
    if(x.i32==1906) return "forge";
    if(x.i32==1921) return "nuclear forge";
    if(x.i32==113) return "objCookpot";
    if(x.i32==121) return "objMill";
    if(x.i32==123) return "objInscriptionTable";
    if(x.i32==127) return "objFactory";
    if(x.i32==134) return "objSpiritCrystal";
    if(x.i32==135) return "objSigilMaker";
    if(x.i32==122) return "objCauldron";
    if(x.i32==124) return "objFlowerPress";
    if(x.i32==136) return "objCarpentryStation";
    if(x.i32==137) return "objMasonryTable";
    return x.i32==110?"objForge":x.i32==111?"objSewingStation":"objBank";
}
bool GetVar(int id,int key,RValue* out) {
    if(id==200 && key==0x83E){ *out=Tag(1900); return true; }
    if(id==200 && key==0x839){ *out=Tag(1909); return true; }
    if(id==200 && key==0x5cc){ *out=Tag(1000); return true; }
    auto* a=FindInstance(id);
    CHECK(a && a->kind!=125 && !a->asleep);
    if(key==0x836) {
        if(!sim::exposeCatalog) return false;
        *out=Real(0);
        return true;
    }
    if(key==0x149 && sim::missingSlot) return false;
    if(sim::fresh && ((key==0x149 && a->original==-4) || (key==0x14c && !a->duration))) {
        if(sim::fresh==1) return false;
        if(sim::fresh==2) out->kind=kUndefined;
        if(sim::fresh==3) *out=Tag(1000);
        return true;
    }
    if(key==0x146) *out=Tag(id);
    else if(key==0x149) *out=Real(a->original);
    else if(key==0x14d) *out=Real(a->timer);
    else if(key==0x14e) *out=Real(a->goal);
    else {CHECK(key==0x14c); *out=Real(a->duration);}
    return true;
}
void SetVar(int id,int key,RValue* in) {
    auto* a=FindInstance(id);
    CHECK(a && (key==0x14c || key==0x149));
    (key==0x14c?a->duration:a->original)=int(ToReal(*in));
}
constexpr int kRowsBase=1100,kPricesBase=1500,kItemRows=320;
int LengthOf(int id) {
    if(id==1900) return 1+int(sim::extraStructure)+int(sim::nuclearUpgrade);
    if(id==1901 || id==1905 || id==1920) return 15;
    if(id==1909) return 4;
    if(id==1902) return 2;
    if(id==1907) return int(sim::stationOutputs.size());
    if(id==1908) return int(sim::stationOffers.size());
    if(id==100 || id==101) return sim::jobSize;
    if(id==1000) return kItemRows;
    if(id>=kRowsBase && id<kRowsBase+kItemRows) return sim::rowSize;
    CHECK(id>=kPricesBase && id<kPricesBase+kItemRows);
    return int(sim::Price(id-kPricesBase).size());
}
RValue ArrayElement(RValue* array,int index) {
    const int id=array->i32;
    CHECK(array->kind==kArray && index>=0 && index<LengthOf(id));
    if(id==1900) {
        if(sim::nuclearUpgrade && index==1+int(sim::extraStructure)) return Tag(1920);
        return Tag(sim::extraStructure && index==0?1905:1901);
    }
    if(id==1909) return Real(500+index);
    if(id==1901 || id==1905 || id==1920) {
        if(index==0) return Real(-1);
        if(index==1) return Real(sim::incompatibleStructure?109:id==1905 || id==1920?110:sim::structureType);
        if(index==2) return Tag(id==1920?1921:id==1905?1906:1904,kString);
        if(index==5) return Tag(1902);
        if(index==8) return Tag(1907);
        CHECK(index==14); return Tag(1903,kString);
    }
    if(id==1902) return Real(index?sim::stonePrice:1);
    if(id==1907) return Real(sim::stationOutputs.at(index));
    if(id==1908) return Real(sim::stationOffers.at(index));
    if(id==1000) return Tag(kRowsBase+index);
    if(id>=kRowsBase && id<kRowsBase+kItemRows) {CHECK(index==6);return Tag(kPricesBase+id-kRowsBase);}
    if(id>=kPricesBase && id<kPricesBase+kItemRows) return Real(sim::Price(id-kPricesBase).at(index));
    auto* a=FindInstance(id);
    CHECK(a && index<2);
    return Real(index?a->runs:a->item);
}
bool GetVarAt(int id,int key,int index,RValue* out) {
    CHECK(key==0x146);
    auto array=Tag(id);
    *out=ArrayElement(&array,index);
    return true;
}
void SetVarAt(int id,int key,int index,RValue* in) {
    auto* a=FindInstance(id);
    CHECK(a && key==0x146 && index>=0 && index<2);
    if(!index && sim::failedWrite && ToReal(*in)>0) return;
    (index?a->runs:a->item)=int(ToReal(*in));
}
bool CallBuiltin(const char* name,CInstance*,int argc,RValue* args,RValue* out) {
    CHECK(argc==1);
    if(std::string(name)=="distance_to_object") { *out=Real(sim::stationGap);return true; }
    if(std::string(name)=="object_get_name") *out=Tag(int(ToReal(*args)),kString);
    else {
        CHECK(std::string(name)=="array_length_1d" && args->kind==kArray);
        *out=Real(LengthOf(args->i32));
    }
    return true;
}
double CallReal(CInstance* actor,const char* fn,std::initializer_list<double> args) {
    const std::string name(fn);
    if(name=="collision_line") {
        CHECK(args.size()==7 && args.begin()[4]==271 && args.begin()[0]==actor->x);
        return sim::hit[actor==&sim::p1?0:1];
    }
    if(name=="instance_number" || (name=="instance_find" && *args.begin()!=2)) {
        int n=0;
        for(auto* s:{&sim::station,&sim::other}) if(s->kind==*args.begin() && !s->asleep) {
            if(name=="instance_find" && args.begin()[1]==n) return s->id;
            ++n;
        }
        CHECK(name=="instance_number");
        return n;
    }
    if(name=="instance_find") {CHECK(*args.begin()==2);return 200;}
    if(args.size() && *args.begin()>=500 && *args.begin()<=503 && name.rfind("ds_",0)==0) {
        const auto* a=args.begin();
        if(name=="ds_exists") return a[1]==kDsTypeList;
        const int size=a[0]==500?1+int(sim::extraStructure):0;
        if(name=="ds_list_size") return size;
        CHECK(name=="ds_list_find_value" && a[1]>=0 && a[1]<size);
        return a[1];
    }
    if(name=="instance_exists") {CHECK(*args.begin()==215);return sim::menu;}
    if(name=="sprite_exists") {CHECK(args.size()==1);return *args.begin()==761;}
    if(name=="sprite_get_width" || name=="sprite_get_height") {
        CHECK(args.size()==1 && *args.begin()==761);
        return 16;
    }
    CHECK(name=="instance_nearest" && args.size()==3 && args.begin()[2]==obj::parStructure);
    return actor==&sim::p1?100:101;
}
RValue* __cdecl Item(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(argc==2 && (args[1]->real==7 || args[1]->real==12));
    const bool unlocked=!sim::locked && !sim::lockedItems.count(int(args[0]->real));
    *out=Real(args[1]->real==7?sim::time:unlocked);return out;
}
RValue* __cdecl Stock(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(!sim::replaced && !sim::p1.asleep);
    CHECK(argc==1);const int id=int(args[0]->real);
    ++sim::stockQueries[id];
    if(id==sim::unreadableStock) return out;
    if(sim::debits && sim::fault==116){sim::fault=0;return out;}
    if(sim::debits && sim::fault==117)return out;
    const auto carried=sim::bag.find(id),stored=sim::vault.find(id);
    *out=Real((carried==sim::bag.end()?0:carried->second)+(stored==sim::vault.end()?0:stored->second));
    return out;
}
RValue* __cdecl Max(CInstance*,CInstance*,RValue* out,int argc,RValue**) {
    CHECK(argc==1);*out=Real(sim::limit);return out;
}
RValue* __cdecl Remove(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(!sim::replaced && !sim::p1.asleep);
    CHECK(argc==2); ++sim::debits;
    const int id=int(args[0]->real);
    if(id!=sim::failItem) {
        int left=int(args[1]->real);
        for(auto* stock:{&sim::bag,&sim::vault}) {
            auto it=stock->find(id);
            if(it==stock->end()) continue;
            const int used=(std::min)(it->second,left);
            it->second-=used;left-=used;
            if(!it->second) stock->erase(it);
            if(!left) break;
        }
        CHECK(!left);
    }
    if(sim::removedOfferOnPayment) sim::stationOffers.clear();
    if(sim::fault==13 && sim::debits==1) sim::replaced=true;
    if(sim::debits==4) {
        switch(sim::fault) {
        case 1: sim::station.x+=1; break;
        case 2: sim::station.kind=125; break;
        case 3: sim::station.asleep=true; break;
        case 4: sim::station.item=72;sim::station.runs=3; break;
        case 5: sim::p1.x=70; break;
        case 6: sim::cost[1]+=1; break;
        case 7: sim::locked=true; break;
        case 8: sim::bag.at(0)+=3; break; // an earlier charge was returned
        case 9: sim::bag.at(id)-=1; break; // native script charged more
        case 10: sim::jobSize=3; break;
        case 11: sim::time=10; break;
        case 12: sim::missingSlot=true; break;
        case 14: sim::p1.asleep=true; break;
        case 15: sim::station.x+=1;sim::other.x+=1;break;
        case 16: coop::couch_craft::Close(2);break;
        case 17: sim::p2.asleep=true;break;
        case 18: sim::hit[0]=sim::hit[1]=77;break;
        }
    }
    return out;
}
RValue* __cdecl Gain(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(!sim::replaced && !sim::p1.asleep);
    CHECK(argc==2); ++sim::gains;
    sim::bag[int(args[0]->real)]+=int(args[1]->real);
    if(sim::fault==15) sim::replaced=true;
    return out;
}
RValue* __cdecl Structure(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK((argc==1 || argc==2) && args[0]->real>=0 &&
          args[0]->real<=int(sim::extraStructure)+int(sim::nuclearUpgrade));
    if(argc==1) *out=Real(sim::bag[1]>=sim::stonePrice?1:0);
    else if(args[1]->real==5) *out=Tag(1902);
    else {CHECK(args[1]->real==11);*out=Real(!sim::extraStructure || args[0]->real || sim::forgeUnlocked);}
    return out;
}
RValue* __cdecl NativeRecipes(CInstance* first,CInstance* other,RValue* out,int argc,RValue** args) {
    CHECK(sim::exposeCatalog && other==&sim::p1 && !sim::incompatibleStructure);
    CHECK((first==&sim::station || first==&sim::other) && argc==1 && ToReal(*args[0])==0);
    if(!sim::temporarilyUnreadable) *out=Tag(1908);
    return out;
}
template<> ScriptFn At<ScriptFn>(uint32_t key) {
    if(key==0x0070D250) return NativeRecipes;
    if(key==0x0070DD60 || key==0x00840EA0) return Structure;
    if(key==0x006C5F10) return Item;
    if(key==0x006AB090) return Stock;
    if(key==0x008406F0) return Max;
    if(key==script::RemoveItem) return Remove;
    CHECK(key==0x006AC690);return Gain;
}
}
namespace coop {
void Log(const char*,...) {}
namespace home {
void Notify(const std::string& msg,int owner) { sim::note=msg;sim::recipient=owner; }
Settings& Config() {// These legacy reconciliation probes deliberately simulate split ownership.
    // The alpha uses shared stock in production and has separate shared-bag cases.
    static Settings s=[](){Settings c;c.bags=1;return c;}();return s;}
Partner& Data() {static Partner p;return p;}
int Color(int) {return 1;}
}
namespace couch_items {
bool Backpack(yyc::CInstance* first,std::map<int,int>& counts) {
    CHECK(first==&sim::p1); ++sim::reads;
    counts=sim::bag;return !sim::brokenBag;
}
void ReconcileSpend(yyc::CInstance* first,const std::map<int,int>& before) {
    CHECK(first==&sim::p1 && !sim::replaced && !sim::p1.asleep);
    for(auto [id,n]:before) {
        const auto it=sim::bag.find(id);
        const int used=n-(it==sim::bag.end()?0:it->second);
        if(used>0) {
            sim::spent[id]+=used;
            auto& shares=home::Data().items;
            if(shares.count(id) && (shares.at(id)-=used)<=0) shares.erase(id);
        }
    }
}
std::string Label(yyc::CInstance*,int id){
    const auto it=sim::labels.find(id);
    return it==sim::labels.end()?"item "+std::to_string(id):it->second;
}
void DrawIcon(yyc::CInstance*,int item,double,double,double){sim::drawnIcons.push_back(item);}
}
namespace gui {
void SpritePart(int sprite,int,double,double,double w,double h,double,double,double,double,int){
    CHECK(sprite==761 && w==16 && h==16);
}
double GuiWidth(){return sim::screenW;}
double GuiHeight(){return sim::screenH;}
void Box9(int,int,const Rect& r,double,double,int){
    sim::originX=r.x1;sim::originY=r.y1;sim::panelScale=(r.x2-r.x1)/432.;
    sim::panelHeight=(r.y2-r.y1)/sim::panelScale;
    Fill(r,0,1.);
}
void Fill(const Rect& r,int,double){
    CHECK(r.x1>=0 && r.y1>=0 && r.x2<=GuiWidth() && r.y2<=GuiHeight() &&
          (r.y1>=GuiHeight()/2 || r.y2<=GuiHeight()/2));
}
void Text(double x,double y,const std::string& s,double scale,int,int align){
    CHECK(x>=0 && x<=GuiWidth() && y>=0 && y<=GuiHeight());sim::text.insert(s);
    CHECK(y>=sim::originY && y<=sim::originY+sim::panelHeight*sim::panelScale);
    if(sim::measure) {
        const auto row=int(.5+(y-sim::originY)/sim::panelScale);
        if(row!=246 && row!=352) return;
        // Approximate advance, not a pixel measurement of the game's font.
        const double width=18.*scale*s.size();
        if(align==kAlignLeft) sim::previousEnd=x+width;
        else CHECK(align==kAlignRight && sim::previousEnd+4*sim::panelScale<=x-width);
    }
}
}
}

#include "couch_craft.cpp"
#include "couch_build.cpp"

namespace sim {
using namespace coop::couch_craft;
void Ready() {
    hit[0]=hit[1]=-4;
    guestMenu=extraStructure=forgeUnlocked=nuclearUpgrade=false;
    coop::home::Data().items.clear();
    p1={1,22,0};p2={2,22,100};station={100,110,0};other={101,110,100};
    bag={{0,24},{1,20},{3,8},{4,10}}; cost={0,3,1,1,3,1,4,2};
    vault.clear();unreadableStock=-1;
    missingSlot=menu=locked=failedWrite=brokenBag=replaced=false;
    fresh=0;
    stationOutputs.clear();stationOffers.clear();
    exposeCatalog=temporarilyUnreadable=incompatibleStructure=removedOfferOnPayment=false;
    debits=gains=reads=0;time=90;limit=10;failItem=-1;jobSize=2;
    rowSize=7;fault=recipient=0;
    text.clear();note.clear();labels.clear();spent.clear();prices.clear();lockedItems.clear();
}
void Press(int owner,unsigned button) {
    couch_input::Pad pad{};
    pad.connected=true;pad.pressed=pad.down=button;
    Step(&p1,&p2,pad,owner);
}
void Advance(int owner,bool connected=true,int slot=-1) {
    couch_input::Pad pad{};
    pad.connected=connected;pad.slot=slot;
    StepDeferred(&p1,owner==1?&p1:&p2,pad,owner);
}
void StartWatch() {menu=true;Observe(&p1,&p2,true);}
void EndWatch(){menu=false;Observe(&p1,&p2,false);}
void Buy(CInstance& a,int item=40,int runs=2) {
    a.item=a.original=item; a.runs=runs; a.duration=90;
    for(size_t i=0;i<cost.size();i+=2) {
        int id=int(cost[i]);
        int& n=bag.at(id);n-=int(cost[i+1])*runs;CHECK(n>=0);
        if(!n) bag.erase(id);
    }
}
void VerifyEmpty() {
    CHECK(learned.empty() && debits==0 && gains==0);
}
void Teach() {
    Reset();Ready(); StartWatch(); Buy(station); EndWatch(); Ready();
    CHECK(learned.size()==1 && learned.at(110).size()==1);
}
void Busy(CInstance& target,int owner) {
    target.item=target.original=54;target.duration=90;target.runs=2;target.timer=45;
    CHECK(Inspect(&p1,&target,owner) && ForOwner(owner).phase==Phase::Status);
}
void Queue(CInstance& target,int owner) {
    Busy(target,owner);
    Press(owner,XINPUT_GAMEPAD_A);
    CHECK(ForOwner(owner).phase==Phase::Next && BlocksFullMenu(owner));
    Press(owner,XINPUT_GAMEPAD_DPAD_RIGHT);
    Press(owner,XINPUT_GAMEPAD_A);
    CHECK(ForOwner(owner).phase==Phase::Waiting && ForOwner(owner).quantity==2 && BlocksFullMenu(owner));
    CHECK(target.item==54 && target.runs==2 && !debits && !gains && !menu);
    for(int i=0;i<25;++i) {
        Observe(&p1,&p2,false);
        Press(owner,0);
    }
    CHECK(ForOwner(owner).phase==Phase::Waiting && !debits);
    target.runs=1;
    Press(owner,0);
}
void Finish(CInstance& target) {
    target.item=-4;target.runs=0;target.timer=0;
}
void FullCraft(CInstance& target,int owner,int runs=1) {
    CHECK(Inspect(&p1,&target,owner));
    Press(owner,XINPUT_GAMEPAD_Y);
    CHECK(menu && !Active(owner));
    StartWatch();Buy(target,40,runs);EndWatch();Finish(target);
}

// Inspect the most recent rendered panel only. Controls and stock updates
// must be observable through the UI, including after switching players.
void Frame(int owner) {
    text.clear();
    drawnIcons.clear();
    CHECK(Active(owner));
    Draw(&p1,true,owner);
}
bool Shows(const std::string& part) {
    for(const auto& line:text) if(line.find(part)!=std::string::npos) return true;
    return false;
}
void WorkshopChecks() {
    using namespace coop;
    using namespace coop::party;
    Clear(); Bind(1,0);Bind(2,1);
#ifdef COUCH_FOUR
    Bind(3,2);Bind(4,3);
#endif
    const int last=LastSeat();
    int total=0;
    for(const auto& type:stations::entries) if(type.route==stations::Route::Craft) {
        ++total;
        for(bool advanced:{false,true}) {
            couch_craft::Reset();Ready();
            structureType=station.kind=other.kind=type.object;
            exposeCatalog=true;rowSize=13;cost={0,1};
            stationOffers={17,9,83,2,4,24};
            stationOutputs={9,2,4,24};
            if(!advanced) lockedItems={9,2,24};
            for(int s=1;s<=last;++s) {
                Scope scope(s);
                const int lane=Lane(s);
                auto& target=s==1?station:other;
                CHECK(Inspect(&p1,&target,lane));
                const auto& ui=ForOwner(lane);
                CHECK(ui.nativeCatalog && ui.recipes.size()==stationOffers.size());
                for(int id:stationOffers) {
                    const auto& r=ui.recipes[ui.row];
                    CHECK(r.item==id && r.concealed==bool(lockedItems.count(id)));
                    CHECK(r.concealed?(r.name=="???????" && r.cost.empty()):r.cost.size()==1);
                    Frame(lane);Press(lane,XINPUT_GAMEPAD_DPAD_DOWN);
                }
                for(int k=0;k<s;++k) Press(lane,XINPUT_GAMEPAD_DPAD_DOWN);
                Press(lane,XINPUT_GAMEPAD_B);
            }
            for(int s=last;s>=1;--s) {
                Scope scope(s); const int lane=Lane(s);
                CHECK(Inspect(&p1,s==1?&station:&other,lane));
                const auto& ui=ForOwner(lane);
                CHECK(ui.quantity==1 && ui.row==(lockedItems.count(stationOffers[s])?0:s));
                Close(lane);
            }
            CHECK(!debits && !gains && !menu);
        }
    }
    CHECK(total==13);
    std::puts("PASS 13 craft routes, early and advanced synthetic catalogues, every seat, native order, concealment and independent memory");
    couch_craft::Reset();Ready();
    structureType=station.kind=other.kind=110;
    exposeCatalog=true;rowSize=13;cost={0,1};
    stationOffers=stationOutputs={17,9};
    for(int s=1;s<=2;++s) {
        CHECK(Inspect(&p1,s==1?&station:&other,s));
        if(s==2) Press(s,XINPUT_GAMEPAD_DPAD_DOWN);
        Press(s,XINPUT_GAMEPAD_A);
    }
    CHECK(orders.size()==2 && station.item==17 && other.item==9);
    ChangeSignalRoom(kRoomGame);
    CHECK(Inspect(&p1,&station,1));
    Press(1,XINPUT_GAMEPAD_LEFT_THUMB);Frame(1);
    CHECK(Shows("production") && Shows("2 working") && Shows("a1  by 1") && Shows("a1  by 2"));
    Press(1,XINPUT_GAMEPAD_DPAD_DOWN);Press(1,XINPUT_GAMEPAD_X);
    double x=-1,y=-1;
    CHECK(Ping(1,kRoomGame,x,y) && x==other.x);
    Press(1,XINPUT_GAMEPAD_A);Press(1,XINPUT_GAMEPAD_B);
    CHECK(Active(1) && hostPanel.phase==Phase::Status && debits==2);
    Close(1);Finish(other);note.clear();PollOrders(&p1);
    CHECK(recipient==2 && note=="item 9   station free" && orders.size()==1);
    note.clear();station.item=9;PollOrders(&p1);CHECK(note.empty() && orders.empty());
    std::puts("PASS live order ownership, individual free alert, stale job rejection, read-only production board and machine ping");
    const auto now=SignalClock::now();
    for(int s=2;s<=last;++s) {
        CHECK(Mark(s,kRoomGame,s,9,now) && !Mark(s,kRoomGame,33,12,now));
        CHECK(Ping(s,kRoomGame,x,y,now) && x==s && y==9);
        CHECK(!Ping(s,kRoomGame,x,y,now+std::chrono::seconds(5)));
        Bind(s,s+10);
        CHECK(!Ping(s,kRoomGame,x,y,now));
    }
    ChangeSignalRoom(-1);CHECK(!Ping(1,kRoomGame,x,y));
    std::puts("PASS simultaneous pings respect expiry, rate limit, room changes and controller reassignment");
    couch_craft::Reset();Ready();Clear();structureType=109;rowSize=7;
}
void RecipeBooks() {
    constexpr unsigned start=XINPUT_GAMEPAD_START, pin=XINPUT_GAMEPAD_RIGHT_THUMB,
        left=XINPUT_GAMEPAD_DPAD_LEFT,right=XINPUT_GAMEPAD_DPAD_RIGHT,
        up=XINPUT_GAMEPAD_DPAD_UP,down=XINPUT_GAMEPAD_DPAD_DOWN,
        lb=XINPUT_GAMEPAD_LEFT_SHOULDER,rb=XINPUT_GAMEPAD_RIGHT_SHOULDER,
        a=XINPUT_GAMEPAD_A,b=XINPUT_GAMEPAD_B,x=XINPUT_GAMEPAD_X,y=XINPUT_GAMEPAD_Y;
    auto furnace=[] {
        Reset();Ready();
        station.kind=other.kind=kFurnace;rowSize=13;
        cost.clear();prices={{4,{0,2}},{23,{1,2,4,1}}};
        labels={{0,"wood"},{1,"stone"},{4,"coal"},{23,"brick"}};
        lockedItems={23};
    };
    auto thread=[] {
        Reset();Ready();
        station.kind=other.kind=111;rowSize=13;
        cost.clear();prices={{20,{7,3}}};
        labels={{7,"fiber"},{20,"thread"}};
        bag={{7,1}};
    };
    for(int owner:{1,2}) {
        furnace();
        auto& actor=owner==1?p1:p2;
        const auto initial=actor.x;
        actor.x=station.x+42;stationGap=26;
        CHECK(Inspect(&p1,&station,owner));
        stationGap=27;
        Press(owner,a);
        CHECK(!Active(owner) && spent.empty());
        actor.x=initial;
    }
    std::puts("PASS either crafter moving beyond the mask gap before confirmation spends nothing");
    furnace();bag.clear();lockedItems.clear();
    CHECK(Inspect(&p1,&station,1));
    couch_input::Pad held{};
    held.connected=true;held.y=1;held.pressed=held.down=start;
    Step(&p1,&p2,held,1);
    held.down=held.pressed=0;
    for(int tick=0;tick<30;++tick) Step(&p1,&p2,held,1);
    Frame(1);CHECK(Shows("wood") && !Shows("brick"));
    Press(1,down);Press(1,pin);
    CHECK(Progress(1,0).find("2 stone")!=std::string::npos);
    CHECK(Progress(1,1).find("1 coal")!=std::string::npos);
    CHECK(Progress(1,2)==Progress(1,0));
    Press(1,pin);CHECK(Progress(1).empty());
    std::puts("PASS held stick does not advance on entry and every pinned shortage is reachable on successive HUD turns");

    for(int owner:{1,2}) {
        furnace();
        exposeCatalog=true;structureType=kFurnace;
        stationOutputs=stationOffers={4,23};
        auto& target=owner==1?station:other;
        auto& ui=ForOwner(owner);
        const auto initial=bag;
        CHECK(Inspect(&p1,&target,owner) && ui.recipes.size()==2 && ui.recipes[0].item==4 &&
              ui.recipes[1].item==23 && ui.recipes[1].concealed);
        Press(owner,start);Frame(owner);
        CHECK(text.count("wood") && text.count("materials ready") && text.count("x1") && text.count("view only"));
        for(unsigned next:{rb,down}) {
            Press(owner,next);Frame(owner);
            CHECK(Shows("???????") && Shows("locked recipe") && !Shows("brick") && !Shows("stone"));
            CHECK(!Shows("20 / 2") && !Shows("10 / 1") && drawnIcons.empty());
            CHECK(ui.recipes.size()==2 && ui.recipes[0].item==4);
            Press(owner,next==rb?lb:up);Frame(owner);
            CHECK(Shows("wood") && !Shows("brick"));
        }
        Press(owner,down);
        for(bool unlock:{false,true}) {
            if(unlock) {
                lockedItems.clear();
                for(int tick=0;tick<12;++tick) Press(owner,0);
            }
            for(unsigned button:{a,x,y,x|couch_input::kRT,a|y}) Press(owner,button);
            if(!unlock) Press(owner,pin);
            Frame(owner);
            CHECK(Shows("stone")==unlock && Shows("brick")==unlock && ui.recipes.size()==2 &&
                  ui.phase==Phase::Browse && Progress(owner).empty());
            CHECK(!menu && !debits && !gains && bag==initial && !target.runs && spent.empty());
        }
        Press(owner,b);Frame(owner);
        CHECK(!Shows("stone") && ui.row==0 && ui.quantity==1 && ui.recipes[0].item==4);
        Press(owner,start);Press(owner,start);Frame(owner);
        CHECK(!Shows("wood") && Active(owner) && !menu && !debits);
    }
    std::puts("PASS locked native slots keep their place and reveal their recipe only after unlocking in the read-only book");

    for(int owner:{1,2}) {
        auto& ui=ForOwner(owner);
        auto& target=owner==1?station:other;
        const auto open=[&] {
            furnace();
            exposeCatalog=true;structureType=kFurnace;
            stationOffers=stationOutputs={4,23};
            lockedItems.clear();
            CHECK(Inspect(&p1,&target,owner));
            Press(owner,start);Frame(owner);
            CHECK(Shows("coal") && ui.book.selection.recipe.item==4);
            for(int tick=0;tick<11;++tick) Press(owner,0);
        };

        open();stationOffers={23};
        Press(owner,pin);Frame(owner);
        CHECK(Shows("brick") && goals[owner-1].recipe.cost.empty());
        Press(owner,pin);
        CHECK(goals[owner-1].recipe.item==23);

        open();stationOffers={23};
        Press(owner,couch_input::kRT);Frame(owner);
        CHECK(Shows("brick") && ui.book.parents.empty() && Shows("rt open"));
        Press(owner,couch_input::kRT);
        CHECK(ui.book.selection.recipe.item==4 && ui.book.parents.size()==1);

        open();stationOffers={23};
        Press(owner,right);
        couch_input::Pad heldRight{};
        heldRight.connected=true;heldRight.down=right;
        for(int tick=0;tick<30;++tick) Step(&p1,&p2,heldRight,owner);
        CHECK(ui.book.selection.recipe.item==23 && ui.book.selection.quantity==1);
        Press(owner,0);Press(owner,right);
        CHECK(ui.book.selection.quantity==2);

        open();stationOffers={23,4};
        Press(owner,pin);
        CHECK(ui.book.row==1 && goals[owner-1].recipe.item==4 && !debits);
    }
    std::puts("PASS a native book refresh cannot redirect a pin, ingredient link or held quantity to a replacement offer");

    for(int i=0;i<7;++i) {
        thread();locked=i==0;
        if(i==1) rowSize=12;
        if(i==2) prices[20]={7,3,7,2};
        if(i==3) prices[20]={6,3};
        if(i==4) labels[20]="unknown item";
        if(i==5) time=0;
        if(i==6) prices[20]={7};
        CHECK(Inspect(&p1,&other,2) && panel.recipes.empty());
        Press(2,start);Frame(2);
        CHECK(Shows("no verified recipes") && !Shows("thread") && !Shows("fiber") && !Shows("unknown item"));
        Press(2,pin);CHECK(Progress(2).empty());
        Press(2,a);Press(2,x);Press(2,y);Press(2,b);
        CHECK(Active(2) && panel.recipes.empty() && !menu && !debits && !gains && !other.runs);
    }
    std::puts("PASS fallback lists never introduce rows or pin hidden recipes that are absent from the native catalogue");

    thread();
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1);
    Frame(1);CHECK(Shows("need materials") && !Shows("a craft x1"));
    Press(1,a);Frame(1);
    CHECK(Shows("need materials") && !Shows("fiber") && !Shows("a craft x1") && !debits);
    Press(1,start);Frame(1);
    CHECK(Shows("need materials") && Shows("fiber") && Shows("x1"));
    Press(1,start);bag[7]=30;
    for(int n=0;n<12;++n) Press(1,0);
    Press(1,start);Frame(1);CHECK(Shows("materials ready"));
    locked=true;Press(1,a);Press(1,b);Press(1,a);
    CHECK(Active(1) && !menu && !debits && !station.runs && bag.at(7)==30);
    std::puts("PASS an unaffordable order displays a shortage, A cannot open the book, and relocking prevents a stale purchase");

    for(int owner:{1,2}) {
        furnace();
        auto& target=owner==1?station:other;
        auto& ui=ForOwner(owner);
        Busy(target,owner);
        for(Phase phase:{Phase::Status,Phase::Next}) {
            if(phase==Phase::Next) Press(owner,a);
            CHECK(ui.phase==phase);
            Press(owner,start);Frame(owner);CHECK(Shows("wood") && BlocksFullMenu(owner));
            Press(owner,right);Press(owner,a);Press(owner,x);Press(owner,y);
            Frame(owner);CHECK(Shows("wood") && Shows("x2") && !Tracking(ui,owner));
            Press(owner,phase==Phase::Status?start:b);
            CHECK(Active(owner) && ui.phase==phase && !menu && !debits && !gains);
            CHECK(BlocksFullMenu(owner)==(phase==Phase::Next));
            CHECK(target.item==54 && target.runs==2 && ui.quantity==1);
        }
        target.runs=1;Press(owner,0);Finish(target);Press(owner,0);
        CHECK(ui.phase==Phase::Browse && !debits && !target.runs && !BlocksFullMenu(owner));
    }
    std::puts("PASS inspection from status and follow-up panels leaves the current job untouched and never queues a purchase");

    furnace();bag={{0,5}};limit=1000;
    CHECK(Inspect(&p1,&station,1) && Inspect(&p1,&other,2));
    Press(1,start);Press(2,start);
    for(int n=0;n<103;++n) Press(1,right);
    for(int n=0;n<5;++n) Press(2,right);
    Frame(1);CHECK(text.count("wood") && text.count("x100") && text.count("5 / 200") && text.count("195") && text.count("need materials"));
    Frame(2);CHECK(text.count("wood") && text.count("x6") && text.count("5 / 12") && text.count("7") && text.count("need materials"));
    for(int owner:{1,2}) {
        Press(owner,pin);Press(owner,b);Press(owner,b);
        CHECK(!Active(owner) && !debits && !gains && !menu);
    }
    auto refresh=[] {for(int i=0;i<20;++i) Observe(&p1,&p2,false);};
    auto deficit=[](int owner,int amount) {
        const auto status=Progress(owner);
        CHECK(status.find("need "+std::to_string(amount)+" wood")!=std::string::npos);
    };
    refresh();
    deficit(1,195);deficit(2,7);
    bag[0]=12;refresh();
    deficit(1,188);CHECK(Progress(2).find("ready")!=std::string::npos);
    bag[0]=5;refresh();
    deficit(1,195);deficit(2,7);
    CHECK(Inspect(&p1,&other,2));
    Press(2,start);Frame(2);CHECK(text.count("r3 unpin") && text.count("x6"));
    Press(2,pin);Frame(2);CHECK(text.count("r3 pin") && Progress(2).empty());
    Press(2,right);Press(2,pin);deficit(2,9);deficit(1,195);
    prices[4][1]=3;
    for(int i=0;i<12;++i) Press(2,0);
    Frame(2);CHECK(Shows("recipe changed") && !Shows("r3") && !Shows("wood"));
    refresh();CHECK(Progress(1).empty() && Progress(2).empty());
    Press(2,pin);CHECK(Progress(2).empty());
    prices[4][1]=2;
    for(int i=0;i<12;++i) Press(2,0);
    Frame(2);CHECK(text.count("r3 pin") && text.count("wood"));
    Press(2,pin);deficit(2,9);
    CHECK(!debits && !gains && !station.runs && !other.runs && bag.at(0)==5 && spent.empty());
    Reset();CHECK(Progress(1).empty() && Progress(2).empty());
    std::puts("PASS both owners pin different quantities beyond stock, track live material deficits after closing and clear goals on reset");

    thread();
    CHECK(Inspect(&p1,&other,2) && panel.recipes.size()==1);
    Press(2,start);Press(2,right);Press(2,pin);Press(2,b);Press(2,b);
    refresh();
    CHECK(!Active(2) && Progress(1).empty());
    CHECK(Progress(2).find("fiber")!=std::string::npos && Progress(2).find("5")!=std::string::npos);
    bag[7]=6;locked=true;refresh();
    CHECK(Progress(2).empty());
    locked=false;refresh();
    CHECK(Progress(2).find("ready")!=std::string::npos);
    locked=true;refresh();
    CHECK(Progress(2).empty() && !debits && !other.runs && bag.at(7)==6);
    std::puts("PASS a formerly known recipe pin hides its name and material requirements while the recipe is locked");

    Reset();Ready();rowSize=13;
    FullCraft(station,1);bag[40]=1;FullCraft(station,1);
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.at(0).batchLimit==1);
    Press(1,start);Press(1,right);Frame(1);
    CHECK(Shows("item 40") && Shows("x1"));
    Press(1,pin);Press(1,b);Press(1,b);
    bag[4]=2;refresh();
    CHECK(Progress(1).find("ready")!=std::string::npos && !station.runs && !debits);

    furnace();prices={{39,{28,1,31,2,32,3,33,4,34,5,4,6}}};
    labels={{39,"royal steel"},{28,"steel"},{31,"ruby"},{32,"emerald"},
            {33,"topaz"},{34,"amethyst"},{4,"coal"}};
    screenW=640;screenH=480;
    for(int owner:{1,2}) {
        CHECK(Inspect(&p1,owner==1?&station:&other,owner));
        Press(owner,start);Frame(owner);
        for(int id:{28,31,32,33,34,4}) CHECK(text.count(labels.at(id)));
        if(owner==1) {
            couch_input::Pad lost{};Step(&p1,&p2,lost,owner);
        } else {
            p2.x+=39;Press(owner,a);
        }
        CHECK(!Active(owner) && !menu && !debits && !gains);
    }
    screenW=1280;screenH=720;
    std::puts("PASS learned single-order limits, six-ingredient panels at 640x480 and safe exit on disconnect or lost reach");
    Reset();Ready();
}

void IngredientBooks() {
    constexpr unsigned start=XINPUT_GAMEPAD_START, pin=XINPUT_GAMEPAD_RIGHT_THUMB,
        list=XINPUT_GAMEPAD_LEFT_THUMB, rt=couch_input::kRT, right=XINPUT_GAMEPAD_DPAD_RIGHT,
        a=XINPUT_GAMEPAD_A,b=XINPUT_GAMEPAD_B,x=XINPUT_GAMEPAD_X,rb=XINPUT_GAMEPAD_RIGHT_SHOULDER;
    auto refresh=[] {for(int i=0;i<20;++i) Observe(&p1,&p2,false);};
    auto bottle=[] {
        Reset();Ready();rowSize=13;cost.clear();
        prices={{112,{30,2,20,4}},{30,{22,2,4,1}},{4,{0,2}},{20,{7,3}}};
        labels={{112,"bottle"},{30,"glass"},{4,"coal"},{0,"wood"},
                {22,"sand"},{20,"thread"},{7,"fiber"}};
        bag={{30,6},{20,12},{0,1},{4,3}};
    };
    for(int who:{1,2}) {
        bottle();
        auto* target=who==1?&station:&other;
        const auto initial=bag;
        CHECK(Inspect(&p1,target,who));
        Press(who,right);Press(who,start);Frame(who);
        CHECK(Shows("forge") && Shows("bottle") && Shows("x next") && Shows("rt open"));
        Press(who,rt);Frame(who);
        CHECK(Shows("furnace") && Shows("glass") && Shows("sand") && !Shows("locked"));
        Press(who,rt);Frame(who);
        CHECK(Shows("coal") && Shows("wood") && !Shows("rt open"));
        Press(who,right);Press(who,pin);Press(who,a);
        CHECK(Progress(who).find("need 3 wood")!=std::string::npos);
        Press(who,b);Frame(who);CHECK(Shows("glass") && !Shows("wood"));
        Press(who,b);Frame(who);CHECK(Shows("bottle") && Shows("x2"));
        Press(who,x);Press(who,rt);Frame(who);
        CHECK(Shows("sewing station") && Shows("thread") && Shows("fiber"));
        Press(who,start);Frame(who);
        CHECK(ForOwner(who).quantity==2 && !ForOwner(who).book.open && !menu);
        CHECK(!debits && !gains && initial==bag && !target->runs);
    }
    std::puts("PASS either pad browses verified cross-station chains, pins a component and returns to the unchanged unpaid order");

    bottle();CHECK(Inspect(&p1,&station,1));Press(1,start);
    labels[30]="glass shard";Press(1,rt);Frame(1);
    CHECK(Shows("bottle") && !Shows("sand") && !Shows("x next"));
    prices[20]={7,3,7,5};Press(1,rt);Frame(1);
    CHECK(Shows("bottle") && !Shows("rt open"));
    Press(1,rt|a);Press(1,pin|a);CHECK(Progress(1).empty() && !debits && !menu);
    Press(1,b);prices[20]={7,3};labels[30]="glass";
    Press(1,start);Press(1,rt);prices[30]={22,1};Press(1,rt);Frame(1);
    CHECK(Shows("recipe changed") && !Shows("rt open") && !Shows("wood") && !debits);
    std::puts("PASS changed labels, malformed ingredient prices and stale parent recipes cannot create misleading links or purchases");

    bottle();lockedItems.insert(30);
    CHECK(Inspect(&p1,&station,1));Press(1,start);Frame(1);
    CHECK(Shows("glass") && !Shows("sand") && !Shows("x next"));
    // Glass can appear by name as an ingredient in an unlocked Bottle
    // recipe, but inspecting the locked glass recipe would leak its price.
    Press(1,rt);Frame(1);
    CHECK(Shows("thread") && !Shows("sand") && !debits);
    std::puts("PASS a visible ingredient is never a route into the hidden recipe that makes it");

    Reset();Ready();rowSize=13;station.kind=other.kind=kFurnace;cost={0,2};
    labels={{0,"wood"},{4,"coal"}};bag={{0,10}};
    CHECK(Inspect(&p1,&station,1) && Inspect(&p1,&other,2));
    for(int who:{1,2}) {
        Press(who,start);
        for(int i=0;i<3;++i) Press(who,right);
        Press(who,pin);Press(who,list);Frame(who);
        CHECK(Shows("my list") && Shows("10 / 8") && Progress(who).find("ready")!=std::string::npos);
    }
    Press(2,x);Frame(2);
    CHECK(Shows("team list") && Shows("10 / 16") && text.count("6") && Shows("no items reserved"));
    CHECK(Progress(2)=="team   need 6 wood" && Progress(1).find("ready")!=std::string::npos);
    stockQueries.clear();bag[0]=16;refresh();
    CHECK(stockQueries.size()==1 && stockQueries.at(0)==1 && Progress(2)=="team   materials ready");
    bag[0]=-1;refresh();Frame(2);
    CHECK(Shows("? / 16") && Progress(2)=="team   check stock");
    bag[0]=10;Press(1,b);Press(1,pin);Frame(2);
    CHECK(Shows("10 / 8") && Progress(1).empty() && Progress(2)=="team   materials ready");
    Press(2,a);Press(2,rt);Press(2,pin);Press(2,b);Press(2,b);Press(2,b);
    CHECK(Progress(2)=="team   materials ready" && !debits && !gains && !menu);
    room=14;
    Observe(&p1,&p2,false);
    CHECK(Progress(2).empty() && combined[1] && !Active(1) && !Active(2) && learned.empty());
    room=kRoomGame;bag[0]=1;
    Observe(&p1,nullptr,false);Observe(&p1,&p2,true);
    CHECK(Progress(2).empty() && combined[1]);
    p2.asleep=true;Observe(&p1,&p2,false);CHECK(Progress(2).empty());
    p2.asleep=false;Observe(&p1,&p2,false);
    CHECK(Progress(2)=="team   need 7 wood" && combined[1] && !combined[0]);
    SuspendTracking();bag[0]=32;Observe(&p1,&p2,false);
    CHECK(Progress(2)=="team   materials ready" && !debits && !gains && !menu);
    SuspendTracking();labels[4]="different";Observe(&p1,&p2,false);
    CHECK(Progress(2).empty() && goals[1].recipe.cost.empty());
    namespace build=coop::couch_build;
    bag[1]=7;labels[1]="stone";
    couch_input::Pad select{};select.connected=true;select.pressed=select.down=pin;
    for(int owner:{1,2}) {
        CHECK(build::Open(&p1,owner));
        CHECK(build::Step(&p1,select,owner)==build::Action::None);
    }
    build::Track(&p1);
    CHECK(build::Progress(1)=="furnace   6 stone" && build::Progress(2)==build::Progress(1));
    room=14;build::Track(&p1);
    CHECK(!build::Active(1) && !build::Active(2) && build::Progress(2).empty());
    room=kRoomGame;stonePrice=5;build::Track(&p1);CHECK(build::Progress(1)=="furnace ready");
    build::SuspendTracking();stonePrice=10;build::Track(&p1);CHECK(build::Progress(2)=="furnace   3 stone");
    build::SuspendTracking();structureType=123;build::Track(&p1);
    CHECK(build::Progress(1).empty() && build::Progress(2).empty());
    build::ClearTracking();
    std::puts("PASS room and reconnect restore validated recipes, building costs and HUD choices from fresh stock");
    Reset();CHECK(!combined[0] && !combined[1] && Progress(2).empty());
    std::puts("PASS opt-in team lists add both requested quantities before one shared stock read and preserve each pad's display preference");

    Ready();rowSize=13;cost.clear();station.kind=kFurnace;other.kind=122;
    prices={{39,{28,1,31,2,32,3,33,4,34,5,4,6}},{85,{10,4,24,2,4,1}}};
    labels={{39,"royal steel"},{85,"bomb"},{10,"ore"},{24,"iron"},{4,"coal"}};
    screenW=640;screenH=480;bag.clear();
    CHECK(Inspect(&p1,&station,1) && Inspect(&p1,&other,2));
    for(int who:{1,2}) {Press(who,start);Press(who,pin);Press(who,list);Press(who,x);}
    for(int who:{1,2}) {
        Frame(who);
        CHECK(Shows("1/2") && Shows("0 / 7") && Shows("royal steel") && Shows("bomb"));
        Press(who,rb);Frame(who);CHECK(Shows("2/2") && Shows("iron") && Shows("ore"));
    }
    prices[39].clear();refresh();Frame(2);
    CHECK(!Shows("1/2") && Shows("0 / 1") && !Shows("royal steel") && !debits && !gains);
    screenW=1280;screenH=720;
    std::puts("PASS two-page team plans combine common materials and collapse safely after one pin expires on small split views");

    bottle();CHECK(Inspect(&p1,&station,1));Press(1,start);Press(1,pin);Press(1,b);Press(1,b);
    Busy(station,1);Press(1,x);Press(1,b);refresh();
    CHECK(note.empty() && Progress(1,0).find("bottle")!=std::string::npos);
    CHECK(Progress(1,1).find("2 left   50%")!=std::string::npos && Progress(2).empty());
    station.asleep=true;refresh();CHECK(Progress(1,1)==Progress(1,0) && note.empty());
    station.asleep=false;station.runs=1;station.goal=0;refresh();
    CHECK(Progress(1,1).find("1 left")!=std::string::npos && Progress(1,1).find("%")==std::string::npos);
    Finish(station);refresh();
    CHECK(recipient==1 && note=="item 54   station free" && Progress(1,1)==Progress(1,0));
    note.clear();refresh();CHECK(note.empty() && !menu && !debits && !gains);
    Reset();Ready();
    std::puts("PASS watched jobs rotate with pin shortages without repeated popups and report only a verified idle station");
}

void StationParity() {
    constexpr unsigned a=XINPUT_GAMEPAD_A,y=XINPUT_GAMEPAD_Y;
    namespace build=coop::couch_build;
    for(int owner:{1,2}) {
        Reset();Ready();
        auto& wall=hit[owner-1];
        auto& stationRef=owner==1?station:other;
        auto& ui=ForOwner(owner);
        stationRef.kind=kFurnace;
        cost={0,2};
        const auto initial=bag;
        wall=77;CHECK(!Inspect(&p1,&stationRef,owner));
        wall=std::numeric_limits<double>::quiet_NaN();CHECK(!Open(&p1,&stationRef,owner));
        wall=stationRef.id;CHECK(Inspect(&p1,&stationRef,owner));
        const int id=Bookmark(owner);Close(owner);
        wall=77;CHECK(!Resume(&p1,owner==1?&p1:&p2,owner,id));
        for(unsigned button:{a,y}) {
            wall=-4;CHECK(Open(&p1,&stationRef,owner));
            wall=77;Press(owner,button);
            CHECK(!Active(owner) && !stationRef.runs && !menu && !debits && bag==initial);
        }
        wall=-4;Queue(stationRef,owner);
        Finish(stationRef);wall=77;Press(owner,0);
        CHECK(!Active(owner) && !stationRef.runs && !debits && bag==initial);
        Teach();CHECK(Inspect(&p1,&stationRef,owner));
        const auto before=bag;
        fault=18;Press(owner,a);
        CHECK(!Active(owner) && !stationRef.runs && gains==4 && bag==before && spent.empty());

        Reset();Ready();
        stationRef.kind=kFurnace;cost={};
        prices[4]={0,2};prices[23]={1,2,4,1};
        lockedItems={4,23};
        CHECK(Inspect(&p1,&stationRef,owner) && ui.recipes.empty());
        lockedItems.erase(23);
        for(int i=0;i<30;++i) Press(owner,0);
        CHECK(ui.recipes.size()==1 && ui.recipes[ui.row].item==23);
        Press(owner,XINPUT_GAMEPAD_DPAD_RIGHT);
        lockedItems.clear();Press(owner,a);
        CHECK(ui.recipes.size()==2 && ui.row==1 && ui.recipes[1].item==23 &&
              ui.quantity==2 && !debits);
        lockedItems.insert(23);Press(owner,a);
        CHECK(ui.recipes.size()==1 && ui.row==0 && ui.recipes[0].item==4 &&
              ui.quantity==1 && !debits);
        Press(owner,a);
        CHECK(stationRef.item==4 && stationRef.runs==1 && debits==1);

        Reset();Ready();stationRef.kind=kFurnace;cost={0,2};
        Busy(stationRef,owner);Press(owner,a);
        CHECK(ui.phase==Phase::Next);
        lockedItems.insert(4);Press(owner,a);
        CHECK(ui.phase==Phase::Status && ui.recipes.empty() && !debits && !menu);
        Close(owner);

        Reset();Ready();extraStructure=true;
        couch_input::Pad key{};key.connected=true;
        CHECK(build::Open(&p1,owner) && build::Selected(owner)==1);
        forgeUnlocked=true;
        for(int i=0;i<30;++i) CHECK(build::Step(&p1,key,owner)==build::Action::None);
        CHECK(build::Selected(owner)==1);
        key.pressed=XINPUT_GAMEPAD_DPAD_UP;
        CHECK(build::Step(&p1,key,owner)==build::Action::None && build::Selected(owner)==0);
        CHECK(build::Step(&p1,key,owner)==build::Action::None && build::Selected(owner)==1);
        forgeUnlocked=false;key.pressed=a;
        CHECK(build::Step(&p1,key,owner)==build::Action::None && build::Selected(owner)==1);
        CHECK(build::Step(&p1,key,owner)==build::Action::Place && build::Selected(owner)==1);
        build::Close(owner);

        Reset();Ready();extraStructure=true;bag[1]=0;
        key.pressed=XINPUT_GAMEPAD_DPAD_UP;
        CHECK(build::Open(&p1,owner));
        CHECK(build::Step(&p1,key,owner)==build::Action::None && build::Selected(owner)==0);
        text.clear();build::Draw(&p1,owner,true);
        CHECK(text.count("???????") && text.count("locked") && !text.count("forge") &&
              !text.count("material") && !text.count("cost unavailable") && !text.count("r3 track"));
        key.pressed=a;
        CHECK(build::Step(&p1,key,owner)==build::Action::None && build::Selected(owner)==0);
        key.pressed=0;key.rx=0;build::Step(&p1,key,owner);
        key.rx=-1;CHECK(build::Step(&p1,key,owner)==build::Action::None);
        text.clear();build::Draw(&p1,owner,true);
        CHECK(build::Selected(owner)==1 && !text.count("???????") && !text.count("forge") && text.count("material"));
        key.rx=0;build::Step(&p1,key,owner);
        key.rx=1;CHECK(build::Step(&p1,key,owner)==build::Action::None && build::Selected(owner)==0);
        key.rx=0;key.pressed=a;forgeUnlocked=true;bag[1]=100;
        CHECK(build::Step(&p1,key,owner)==build::Action::None && build::Selected(owner)==0);
        text.clear();build::Draw(&p1,owner,true);
        CHECK(text.count("forge") && text.count("material") && !text.count("???????"));
        CHECK(build::Step(&p1,key,owner)==build::Action::Place);
        build::Close(owner);
    }
    std::puts("PASS both owners reject blocked stations at open, resume, payment, Y and queue completion, refunding a late obstruction");
    std::puts("PASS both menus refresh partner unlocks, preserve identity and require a new confirmation after list changes");
    std::puts("PASS Build masks locked blueprints in All, omits them from Missing and reveals the focused slot after unlock");

    Reset();Ready();extraStructure=forgeUnlocked=nuclearUpgrade=true;bag[1]=100;
    for(int owner:{1,2}) {
        CHECK(build::Open(&p1,owner));
        auto& buildPanel=build::panels[owner-1];
        CHECK(buildPanel.group().rows.size()==2 && build::Selected(owner)==0);
        text.clear();build::Draw(&p1,owner,true);
        CHECK(text.count("forge") && !text.count("nuclear forge"));
        build::Close(owner);
        CHECK(!build::Resume(&p1,owner,2) && !build::Active(owner));
    }
    std::puts("PASS a native Nuclear Forge record with valid cost and unlock is absent from both Build menus and cannot resume placement");

    for(int mode=0;mode<=7;++mode) {
        Reset();Ready();auto& target=mode==1?station:other;
        coop::home::Config().bags=mode==7?0:1;
        target.kind=kFurnace;cost={0,2};bag={{0,6}};
        auto& share=coop::home::Data().items;
        share={{0,3}};
        const int owner=mode==1?1:2;
        CHECK(Inspect(&p1,&target,owner));Press(owner,y);
        guestMenu=owner==2;StartWatch();
        if(mode==2) {guestMenu=false;StartWatch();guestMenu=true;}
        if(mode==3) share[0]=2;
        if(mode!=4) Buy(target,4,1);
        if(mode==5) bag[0]=6;
        if(mode==6) bag[3]=1;
        const auto paidBag=bag;
        EndWatch();EndWatch();
        CHECK(bag==paidBag && !debits && !gains && learned.empty());
        CHECK(mode==0?(spent[0]==2 && share.at(0)==1 && bag.at(0)-share.at(0)==3):
              (spent.empty() && share.at(0)==(mode==3?2:3)));
    }
    coop::home::Config().bags=1;
    std::puts("PASS native P2 furnace payment reconciles one exact 6-to-4 split once, skipping P1, control changes, transfers, cancellations, vaults and mixed changes");
    Reset();Ready();
}
void FurnaceBatches() {
    constexpr unsigned X=XINPUT_GAMEPAD_X, A=XINPUT_GAMEPAD_A, RT=couch_input::kRT;
    constexpr unsigned big=RT|X;
    auto prepare=[](int item=4,int material=240,int cap=1000) {
        Reset();Ready();
        station.kind=other.kind=kFurnace;
        cost=item==4?std::vector<double>{0,2}:std::vector<double>{double(item-22),2,4,1};
        bag={{item==4?0:item-22,material},{4,120}};
        limit=cap;
    };
    for(int owner:{1,2}) for(int item:{4,23,24,25}) {
        prepare(item); p2.x=0;
        CHECK(Open(&p1,&station,owner));
        CHECK(ForOwner(owner).quantity==1);
        Press(owner,X);
        CHECK(ForOwner(owner).quantity==10);
        Press(owner,XINPUT_GAMEPAD_DPAD_RIGHT);
        CHECK(ForOwner(owner).quantity==10);
        Press(owner,X);Press(owner,big|A);CHECK(ForOwner(owner).quantity==1);
        couch_input::Pad pad{};
        pad.connected=true;pad.down=big|couch_input::kLT;pad.pressed=X;
        Step(&p1,&p2,pad,owner);
        CHECK(ForOwner(owner).quantity==100 && !debits);
        Press(owner,A);CHECK(!debits); // no draw since selecting 100
        Draw(&p1,true,owner);
        CHECK(text.count("240 / 200") && text.count("a craft x100"));
        CHECK(item==4 || text.count("120 / 100"));
        pad.pressed=A;pad.down=RT|A;
        Step(&p1,&p2,pad,owner);
        pad.down=A;pad.released=RT;
        Step(&p1,&p2,pad,owner);
        pad.pressed=0;pad.down=0;pad.released=A;
        Step(&p1,&p2,pad,owner);
        CHECK(!debits);
        Press(owner,A);
        CHECK(station.item==item && station.runs==100 && station.duration==90);
        CHECK(debits==(item==4?1:2) && !gains);
        const int base=item==4?0:item-22;
        CHECK(bag.at(base)==40 && bag.at(4)==(item==4?120:20));
        CHECK(owner==1?spent.empty():spent.at(base)==200);
    }
    std::puts("PASS both owners, all four basic recipes, exact x100 costs, ordinary X cap, mandatory preview and safe chord release");

    for(int owner:{1,2}) for(int scenario:{0,1,2}) {
        prepare(4,240);p2.x=0;CHECK(Open(&p1,&station,owner));
        Press(owner,big);Draw(&p1,true,owner);
        CHECK(ForOwner(owner).previewed==100);
        couch_input::Pad p{};p.connected=scenario!=2;
        if(scenario==0)++couch_input::epoch;
        if(scenario==1)p.slot=3;
        p.down=p.pressed=A;
        Step(&p1,&p2,p,owner);
        CHECK(!debits && !ForOwner(owner).previewed && Active(owner)==p.connected);
        if(p.connected) {
            Draw(&p1,true,owner);
            Step(&p1,&p2,p,owner);
            CHECK(debits==1 && station.runs==100);
        }
    }
    puts("PASS large batch approvals expire with focus, device changes or disconnected owners");

    for(int scenario:{116,117,118}) {
        prepare(4,2);p2.x=0;fault=scenario;
        CHECK(Open(&p1,&station,2));
        if(scenario==117)failItem=0;
        if(scenario==118)brokenBag=true;
        Press(2,A);
        if(scenario==116)CHECK(station.runs==1 && debits==1 && !bag.count(0));
        else CHECK(!station.runs && bag.at(0)==2 && debits==(scenario==117?1:0));
        CHECK(!gains);
    }
    puts("PASS missing count is never proof of payment, retry transient reads and require P2 snapshot");
    for(unsigned remain:{X,RT,big}) {
        prepare(4,20); CHECK(Open(&p1,&station,1));
        Press(1,big);Draw(&p1,true,1);
        CHECK(hostPanel.quantity==1);
        couch_input::Pad pad{};pad.connected=true;
        pad.down=remain;pad.released=big&~remain;
        Step(&p1,&p2,pad,1);
        pad.pressed=pad.down=A;pad.released=remain;
        Step(&p1,&p2,pad,1);CHECK(!debits);
        Press(1,0);Press(1,A);CHECK(debits==1 && station.runs==1);
    }

    prepare(4,240,67); CHECK(Open(&p1,&station,1));
    Press(1,big);Draw(&p1,true,1);CHECK(hostPanel.quantity==67);
    Press(1,X);CHECK(hostPanel.quantity==1);
    Press(1,big);Draw(&p1,true,1);Press(1,XINPUT_GAMEPAD_DPAD_LEFT);
    CHECK(hostPanel.quantity==66);
    Press(1,A);CHECK(!debits);Draw(&p1,true,1);Press(1,A);
    CHECK(bag.at(0)==108 && station.runs==66);
    prepare(4,23);CHECK(Open(&p1,&station,1));
    Press(1,big);CHECK(hostPanel.quantity==11);
    Press(1,XINPUT_GAMEPAD_DPAD_LEFT);Press(1,XINPUT_GAMEPAD_DPAD_RIGHT);
    CHECK(hostPanel.quantity==10);
    std::puts("PASS the lower of native cap and stock governs the preview, manual changes require review and ordinary arrows stop at ten");

    for(int who:{1,2}) for(bool same:{false,true}) {
        prepare(4,300);if(same) p2.x=0;
        CHECK(Open(&p1,&station,1) && Open(&p1,same?&station:&other,2));
        for(int i:{1,2}) { Press(i,big);Draw(&p1,true,i); }
        Press(who,A); Press(3-who,A);
        CHECK(debits==1 && bag.at(0)==100 && station.runs+other.runs==100);
        if(!same) {
            for(int i=0;i<30;++i) Press(3-who,0);
            Draw(&p1,true,3-who);
            CHECK(ForOwner(3-who).quantity==100 && text.count("need x100"));
            Press(3-who,A);Press(3-who,A);CHECK(debits==1);
            bag[0]=200;
            Press(3-who,A);CHECK(debits==1);
            Draw(&p1,true,3-who);Press(3-who,A);
            CHECK(debits==2 && !bag.count(0) && station.runs==100 && other.runs==100);
        }
    }
    std::puts("PASS shared stock and same-station races for either winner, no smaller payment or blind purchase after replenishment");

    for(int scenario=0;scenario<5;++scenario) {
        prepare(24);CHECK(Open(&p1,&station,1));
        const auto initial=bag;
        Press(1,big);Draw(&p1,true,1);
        if(scenario==0) limit=99;
        if(scenario==1) locked=true;
        if(scenario==2) cost[1]=3;
        if(scenario==3) failItem=4;
        if(scenario==4) failedWrite=true;
        Press(1,A);
        CHECK(station.runs==0 && bag==initial && spent.empty());
        CHECK(scenario<3?!debits:(debits==2 && gains==scenario-2));
    }
    std::puts("PASS stale native limits, recipe and unlock changes block payment, x100 failed charges and station writes refund exact debits");

    for(bool enough:{false,true}) {
        prepare(4,200); Busy(station,1); Press(1,A);
        Press(1,big);Draw(&p1,true,1);CHECK(text.count("a queue x100"));
        Press(1,A); CHECK(hostPanel.phase==Phase::Waiting && !debits);
        station.runs=1;Press(1,0);Finish(station);
        if(!enough) bag[0]=199;
        Press(1,0);
        CHECK(!Active(1));
        CHECK(enough?(station.runs==100 && debits==1 && !bag.count(0)):
                     (!station.runs && !debits && bag.at(0)==199 && note=="next batch cancelled"));
    }
    prepare();Busy(station,1);Press(1,A);Press(1,big);Draw(&p1,true,1);
    Finish(station);Press(1,A);Press(1,A);CHECK(!debits);
    Draw(&p1,true,1);Press(1,A);CHECK(debits==1 && station.runs==100);
    std::puts("PASS exact x100 queue starts or cancels after stock changes and a newly idle station requires a fresh preview");

    Teach();limit=1000;for(auto& it:bag) it.second=1000;
    CHECK(Open(&p1,&station,1));Press(1,big);CHECK(hostPanel.quantity==1);
    Press(1,X);CHECK(hostPanel.quantity==10);
    prepare();rowSize=13;cost={22,2,4,1};bag={{22,500},{4,200}};labels[30]="glass";
    CHECK(Open(&p1,&station,1) && !hostPanel.recipes.empty());
    Press(1,big);CHECK(hostPanel.quantity==1);
    Press(1,X);CHECK(hostPanel.quantity==10);
    prepare(4,1000000000,1000000000);CHECK(Open(&p1,&station,1));
    Press(1,big);CHECK(hostPanel.quantity==100);
    auto r=hostPanel.recipes.front();
    bool uncertain=false;
    for(int count:{-1,0,101,(std::numeric_limits<int>::max)()})
        CHECK(!Start(&p1,p1.id,&p1,hostPanel.target,r,count,uncertain,1) && !debits);
    r.recognized=true;
    CHECK(!Start(&p1,p1.id,&p1,hostPanel.target,r,100,uncertain,1) && !debits);
    CHECK(TotalCost((std::numeric_limits<int>::max)(),100)<0 && TotalCost(21474836,100)==2147483600);
    CHECK(TotalCost(21474837,100)<0 && TotalCost(1,0)<0 && TotalCost(-1,5)<0);
    std::puts("PASS learned and secondary furnace recipes retain normal limits, oversized inputs and product overflow are rejected");

    for(int width:{640,1280,1920}) for(int owner:{1,2}) {
        prepare();p2.x=0;
        measure=true;screenW=width;screenH=width==640?480:width*9/16;
        CHECK(Open(&p1,&station,owner));Draw(&p1,true,owner);
        CHECK(text.count("x 10  rt+x 100") && text.count("have / need"));
        Press(owner,big);Draw(&p1,true,owner);
        CHECK(text.count("a craft x100") && text.count("x 1  rt+x 100"));
        bag[0]=77;Press(owner,A);Draw(&p1,true,owner);
        CHECK(text.count("short  x 1") && !debits);
    }
    measure=false;screenW=1280;screenH=720;
    Reset();Ready();
    std::puts("PASS English bulk hints, costs and shortages at three simulated panel sizes for both owners");
}
}
int main() {
    using namespace sim;
    using namespace coop::couch_craft;
    constexpr unsigned Y=XINPUT_GAMEPAD_Y,A=XINPUT_GAMEPAD_A,B=XINPUT_GAMEPAD_B,
        Right=XINPUT_GAMEPAD_DPAD_RIGHT,RB=XINPUT_GAMEPAD_RIGHT_SHOULDER;
    WorkshopChecks();
    StationParity();
    FurnaceBatches();
    RecipeBooks();
    IngredientBooks();
    Ready();
    for(int k=0;k<200;++k) Observe(&p1,&p2,false);
    CHECK(reads==0);
    station.kind=125;
    CHECK(!Supports(&station) && !Open(&p1,&station,1));
    station.kind=110;
    CHECK(Supports(&station) && Open(&p1,&station,1));
    Draw(&p1,true,1);
    CHECK(text.count("repeat a recipe"));
    Press(1,A);CHECK(Active(1) && !debits && !menu);
    Press(1,Y); CHECK(!Active(1) && menu);
    StartWatch(); StartWatch();
    CHECK(reads==1);
    Buy(station); EndWatch();
    CHECK(reads==2 && learned.at(110).size()==1 && !debits);
    CHECK(!Open(&p1,&station,1) && note=="item 40 x2 left");
    std::puts("PASS unsupported station denied, no gameplay scans, native handoff, batch and busy status");

    Ready();other.kind=111;
    CHECK(Open(&p1,&station,1) && Open(&p1,&other,2));
    CHECK(hostPanel.recipes.size()==1 && panel.recipes.empty());
    Press(2,A);CHECK(!debits);Press(2,B);
    Press(1,Right); Draw(&p1,true,1);
    CHECK(text.count("24 / 6") && text.count("10 / 4") && text.count("a craft x2"));
    Press(1,A);
    CHECK(station.item==40 && station.runs==2 && station.duration==90 && station.original==40);
    CHECK(bag.at(0)==18 && bag.at(1)==18 && bag.at(3)==6 && bag.at(4)==6 && debits==4);
    Reset();Ready();CHECK(Open(&p1,&station,1) && hostPanel.recipes.empty());
    std::puts("PASS station type isolation, four materials, displayed price, exact x2 charges and session reset");

    for(int i=0;i<18;++i) {
        Reset();Ready();
        if(i==0) brokenBag=true;
        if(i==1) menu=false;else menu=true;
        Observe(&p1,&p2,true);
        if(i==2) Buy(station,40,1);
        else Buy(station);
        if(i==3) --bag.at(1);
        if(i==4) ++bag.at(1);
        if(i==5) locked=true;
        if(i==6) station.original=39;
        if(i==7) station.duration=99;
        if(i==8) station.asleep=true;
        if(i==9) station.x=10;
        if(i==10) station.kind=111;
        if(i==11) cost[0]=1;
        if(i==12) cost[1]=1.5;
        if(i==13) cost[0]=40;
        if(i==14) cost.pop_back();
        if(i==15) jobSize=1;
        if(i==16) {other.item=40;other.runs=2;}
        if(i==17) station.runs=999;
        EndWatch();VerifyEmpty();
    }
    std::puts("PASS ignored missing, single, ambiguous, malformed, locked or mismatched native evidence");

    Reset();Ready();
    Observe(&p1,&p2,true);
    StartWatch();Buy(station);EndWatch();
    CHECK(learned.at(110).size()==1);
    std::puts("PASS late crafting UI can teach a verified recipe");
    for(int i=0;i<10;i++) {
        Teach();
        CHECK(Open(&p1,&other,2) && panel.recipes.size()==1);
        if(i==0) locked=true;
        if(i==1) cost[1]=2;
        if(i==2) sim::time=99;
        if(i==3) limit=0;
        if(i==4) other.kind=111;
        if(i==5) other.asleep=true;
        if(i==6) other.x=200;
        if(i==7) bag.erase(4);
        if(i==8) jobSize=3;
        if(i==9) missingSlot=true;
        Press(2,A);
        CHECK(other.item==-4 && !debits && !gains);
    }
    std::puts("PASS stale previews fail before payment on lock, recipe, timer, limit, station or bag changes");

    for(int i=0;i<2;++i) {
        Teach();
        CHECK(Open(&p1,&other,2));Press(2,Right);
        const auto initial=bag;
        if(i==0) failItem=4;else failedWrite=true;
        Press(2,A);
        CHECK(!Active(2) && bag==initial && other.item==-4 && other.runs==0 &&
            other.duration==0 && other.original==-4 && gains==(i==0?3:4));
    }
    std::puts("PASS a rejected debit or queue write restores four-material batches");

    Teach();
    CHECK(Open(&p1,&station,1));
    Press(1,XINPUT_GAMEPAD_X|A);CHECK(!debits && hostPanel.quantity==5);
    Press(1,XINPUT_GAMEPAD_X);CHECK(hostPanel.quantity==1);
    sim::limit=3;
    Press(1,XINPUT_GAMEPAD_X);CHECK(hostPanel.quantity==3);
    bag.at(4)=4;
    Press(1,A);CHECK(Active(1) && hostPanel.quantity==2 && !debits);
    Press(1,A);CHECK(station.runs==2 && !bag.count(4));
    std::puts("PASS max shortcut respects materials and native limit and requires a separate confirmation");

    Reset();
    for(int id=40;id<46;++id) {
        Ready();StartWatch();Buy(other,id);EndWatch();
    }
    Ready();CHECK(Open(&p1,&station,1) && Open(&p1,&other,2));
    Press(2,RB|A);CHECK(!debits && panel.row==4 && hostPanel.row==0);
    Draw(&p1,true,1);Draw(&p1,true,2);
    CHECK(text.count("item 40") && text.count("item 44"));
    Press(1,A);Press(2,A);
    CHECK(station.item==40 && other.item==44 && debits==8 && bag.at(0)==18 && bag.at(4)==6);
    std::puts("PASS independent paging, no confirm on navigation and concurrent craft at different stations");

    // Independent hand-written examples. A native row can use a different
    // material order or a different amount than a public recipe guide.
    Reset();Ready();
    station.kind=111;rowSize=13;cost={7,3};labels[20]="Thread";bag={{7,14}};
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1);
    CHECK(hostPanel.recipes[0].item==20 && hostPanel.recipes[0].available==4);
    Press(1,XINPUT_GAMEPAD_X);Draw(&p1,true,1);
    CHECK(text.count("14 / 12") && text.count("thread"));
    Press(1,A);
    CHECK(station.item==20 && station.runs==4 && bag.at(7)==2 && debits==1);
    Ready();rowSize=13;cost={1,1,0,1};labels[84]="arrow";
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1);
    Press(1,A);CHECK(station.item==84 && bag.at(1)==19 && bag.at(0)==23 && debits==2);
    std::puts("PASS sewing and forge supplies without demonstrations use exact table amounts and reversed material order");

    for(int i=0;i<9;++i) {
        Reset();Ready();
        station.kind=111;rowSize=13;cost={7,2};labels[20]="thread";bag={{7,4}};
        if(i==0) station.kind=110;
        if(i==1) labels[20]="unknown item";
        if(i==2) cost[0]=6;
        if(i==3) rowSize=12;
        if(i==4) locked=true;
        if(i==5) sim::time=0;
        if(i==6) cost={7,2,7,2};
        if(i==7) cost={7,2,1,2};
        CHECK(Inspect(&p1,&station,1));
        if(i<8) CHECK(hostPanel.recipes.empty());
        else {CHECK(hostPanel.recipes.size()==1);rowSize=6;}
        Press(1,A);CHECK(bag.at(7)==4 && station.item==-4 && debits==0);
    }
    std::puts("PASS unknown label, wrong station, ingredient mismatch, missing fields, lock, duration and stale row excluded");

    const std::map<std::string,int> kinds={{"furnace",109},{"forge",110},{"sewing station",111},
        {"cookpot",113},{"mill",121},{"inscription table",123},{"factory",127},{"spirit forge",134},
        {"sigil maker",135},{"cauldron",122},{"flower press",124}};
    std::set<int> unique;
    for(const auto& spec:supplies) {
        Reset();Ready();
        station.kind=kinds.at(spec.station);rowSize=13;labels[spec.item]=spec.name;
        CHECK(unique.insert(spec.item).second);
        cost.clear();bag.clear();
        for(int id:spec.materials) {
            cost.push_back(id);cost.push_back(3);bag[id]=6;
        }
        CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1);
        Press(1,Right); Draw(&p1,true,1);
        CHECK(text.count("6 / 6") && text.count(spec.name));
        Press(1,A);
        CHECK(station.item==spec.item && station.runs==2 && bag.empty() && debits==int(spec.materials.size()));
    }
    CHECK(unique.size()==65);
    int spirits=0;
    for(const auto& spec:supplies) if(std::string(spec.station)=="spirit forge") {
        Reset();Ready();other.kind=134;rowSize=13;labels[spec.item]=spec.name;
        CHECK(spec.item==191 || spec.item==214 || spec.item==215);
        cost.clear();bag.clear();
        for(int id:spec.materials) {
            cost.push_back(id);cost.push_back(3);bag[id]=6;
        }
        CHECK(Inspect(&p1,&other,2) && panel.recipes.size()==1);
        Press(2,A);
        CHECK(other.item==spec.item && other.runs==1 && debits==int(spec.materials.size()));
        for(int id:spec.materials) CHECK(bag.at(id)==3);
        ++spirits;
    }
    CHECK(spirits==3 && !coop::stations::Match(134,"objForge") && !coop::stations::Match(110,"objSpiritCrystal"));
    std::puts("PASS P2 Spirit Forge queues all three recipes once with matching name and object ID");
    std::puts("PASS 65 candidate shapes across eleven station types, including six-material charges and panel bounds");

    for(int i=1;i<=4;++i) {
        Reset();Ready();
        fresh=i==4?1:i;failedWrite=i==4;
        other.kind=121;rowSize=13;cost={54,6};labels[233]="Berry Seeds";bag={{54,24}};
        CHECK(Inspect(&p1,&other,2) && panel.recipes.size()==1);
        Press(2,A);
        if(i<=2) CHECK(other.item==233 && other.original==233 && other.duration==90 &&
                       other.runs==1 && bag.at(54)==18 && debits==1);
        else CHECK(other.item==-4 && other.original==-4 && other.duration==0 && !other.runs &&
                   bag.at(54)==24 && debits==i-3 && gains==i-3);
    }
    std::puts("PASS first mill order allows absent or undefined history, rejects malformed fields and refunds failed writes");

    for(int i=0;i<6;++i) {
        Reset();Ready();
        other.kind=135;rowSize=13;cost={211,10,10,500,42,2};
        labels[237]="Slime Sigil";bag={{211,20},{10,1000},{42,4}};
        if(i==1) cost[3]=501;
        if(i==2) cost[1]=101;
        if(i==3) cost[5]=500;
        if(i==4) cost[2]=9;
        const auto initial=bag;
        CHECK(Inspect(&p1,&other,2));
        CHECK(panel.recipes.size()==size_t(i==0 || i==5));
        if(i==5) cost[3]=400;
        Press(2,Right);Press(2,A);
        if(i==0) CHECK(other.item==237 && other.runs==2 && bag.empty() && spent.at(10)==1000);
        else CHECK(other.item==-4 && !debits && initial==bag && spent.empty());
    }
    std::puts("PASS sigil bulk input only accepts the matching material, rechecks payment and charges P2 correctly");

    Reset();Ready();
    station.kind=122;other.kind=124;rowSize=13;cost={6,10,36,10,11,1,55,10};
    labels[88]="Healing Potion";bag={{6,10},{55,10},{36,10},{11,1}};
    CHECK(Inspect(&p1,&station,1) && Inspect(&p1,&other,2));
    CHECK(hostPanel.recipes.size()==1 && panel.recipes.empty());
    Press(2,A);CHECK(!debits);Press(1,A);
    CHECK(station.item==88 && station.runs==1 && bag.empty() && other.item==-4 && !menu);
    std::puts("PASS private cauldron works while partner browses a flower press, with no global screen");

    for(int owner:{1,2}) {
        Reset();
        for(int id=40;id<46;++id) {
            Ready();StartWatch();Buy(other,id);EndWatch();
        }
        Ready();
        auto& target=owner==1?station:other;
        auto& ui=ForOwner(owner);
        target.item=target.original=45;target.runs=4;target.duration=90;
        CHECK(Inspect(&p1,&target,owner));Draw(&p1,true,owner);
        CHECK(text.count("rt repeat"));
        Press(owner,couch_input::kRT|A);
        CHECK(ui.phase==Phase::Status && !debits);
        Press(owner,couch_input::kRT);Draw(&p1,true,owner);
        CHECK(ui.phase==Phase::Next && ui.row==5 && ui.recipes[5].item==45 && ui.quantity==1);
        CHECK(text.count("item 45") && text.count("a queue x1") && !debits && !menu);
        Press(owner,A);CHECK(ui.phase==Phase::Waiting && !debits);
        target.runs=1;Press(owner,0);Finish(target);Press(owner,0);
        CHECK(target.item==45 && target.runs==1 && debits==4 && !menu && !Active(owner));
    }
    std::puts("PASS RT previews the running recipe across pages and requires A before either owner can queue one run");

    Teach();Busy(other,2);
    Press(2,couch_input::kRT);
    CHECK(note=="no quick repeat" && panel.phase==Phase::Status && panel.recipes.empty() && !menu && !debits);
    Press(2,A);CHECK(panel.phase==Phase::Next && !debits && panel.recipes.front().item==40);
    std::puts("PASS a running job never authorizes an unknown quick recipe or auto-selects an unrelated item on RT");

    Reset();Ready();
    station.kind=111;rowSize=13;cost={7,2};labels[20]="thread";bag={{7,120}};
    StartWatch();Buy(station,20,20);EndWatch();CHECK(learned.at(111).size()==1);
    station.item=-4;station.runs=0;
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1);
    Press(1,XINPUT_GAMEPAD_X);CHECK(hostPanel.quantity==10);
    Press(1,A);CHECK(station.item==20 && station.runs==10 && bag.at(7)==60);
    std::puts("PASS large native demonstration deduplicates recognized recipes and retains quick batch limit");

    for(int i=1;i<=12;++i) {
        Teach();CHECK(Inspect(&p1,&station,1));auto initial=bag;
        fault=i;
        Press(1,A);
        if(i==9) {
            --initial.at(4); // unrelated consumption is not part of this refund
            CHECK(note=="check station and materials");
        }
        CHECK(!Active(1) && bag==initial && debits==4);
        CHECK(station.item==(i==4?72:-4) && station.runs==(i==4?3:0));
        CHECK(gains==(i==8?3:4));
    }
    std::puts("PASS station and payment revalidation after the final charge prevents double refunds and queue replacement");
    for(int i=13;i<=17;++i) {
        Teach();CHECK(Inspect(&p1,&other,2));const auto initial=bag;
        fault=i;
        Press(2,A);
        CHECK(!Active(2) && other.item==-4 && other.runs==0 && spent.empty());
        CHECK(debits==(i==13?1:4));
        if(i<=15) CHECK(note=="check station and materials" && gains==(i==15?1:0));
        else CHECK(gains==4 && bag==initial);
    }
    std::puts("PASS debit and refund callbacks stop on a replaced or deactivated host and safely handle panel or guest loss");

    Teach();
    CHECK(Inspect(&p1,&other,2));Press(2,Right);
    CHECK(Bookmark(2)==101 && Bookmark(1)==-1 && Bookmark(0)==-1);
    Close(2);bag[4]=2;
    CHECK(Resume(&p1,&p2,2,101) && panel.quantity==1 && panel.recipes[0].available==1);
    CHECK(Bookmark(2)==101);Close(2);other.x=101;
    CHECK(!Resume(&p1,&p2,2,101) && !Active(2) && !debits);
    CHECK(Inspect(&p1,&other,2) && Bookmark(2)==101);Close(2);
    p2.x=190; CHECK(!Resume(&p1,&p2,2,101));
    p2.x=101;
    CHECK(Inspect(&p1,&other,2) && Bookmark(2)==101);Close(2);
    other.item=40;other.runs=3;other.timer=45;
    CHECK(Resume(&p1,&p2,2,101) && panel.job.item==40 && !debits);
    Draw(&p1,true,2);CHECK(text.count("50%") && text.count("x alert when free"));
    Press(2,A|Y);CHECK(Active(2) && !menu && !debits && other.runs==3);
    other.runs=2;other.goal=0;Press(2,0);
    CHECK(panel.job.runs==2 && panel.job.fraction<0);
    text.clear();Draw(&p1,true,2);CHECK(!text.count("current run"));
    other.runs=0;other.item=-4;Press(2,A);
    CHECK(!Active(2) && !debits && note=="station free");
    std::puts("PASS interrupted panels rebuild with fresh stock, reject moved targets and show live read-only job status");
    Reset();Ready();
    other.item=40;other.runs=3;
    CHECK(Inspect(&p1,&other,2));
    Press(2,A|Y);CHECK(Active(2) && !menu);
    Press(2,Y);CHECK(!Active(2) && menu && !debits && other.runs==3);
    std::puts("PASS only a deliberate Y opens the native action for a running station");

    Reset();Ready();
    station.item=other.item=40;station.runs=other.runs=2;
    CHECK(Inspect(&p1,&station,1) && Inspect(&p1,&other,2));
    Press(2,XINPUT_GAMEPAD_X);Press(1,XINPUT_GAMEPAD_X);
    CHECK(Tracking(panel,2) && Tracking(hostPanel,1));
    Press(1,XINPUT_GAMEPAD_X);CHECK(Tracking(panel,2) && !Tracking(hostPanel,1));
    Press(1,B);Press(2,B);
    station.item=other.item=-4;station.runs=other.runs=0;other.asleep=true;
    for(int i=0;i<40;++i) Observe(&p1,&p2,false);
    CHECK(note.empty());
    other.asleep=false;
    for(int i=0;i<40;++i) Observe(&p1,&p2,false);
    CHECK(note=="item 40   station free" && recipient==2 && !debits && !gains);
    note.clear();
    for(int i=0;i<40;++i) Observe(&p1,&p2,false);
    CHECK(note.empty());
    station.item=40;station.runs=3;
    CHECK(Inspect(&p1,&station,1));Press(1,XINPUT_GAMEPAD_X);Press(1,B);
    station.x=10;station.item=-4;station.runs=0;
    for(int i=0;i<40;++i) Observe(&p1,&p2,false);
    CHECK(note.empty() && reminders[0].item<0);
    CHECK(Bookmark(2)==-1 && !Resume(&p1,&p2,2,101));
    std::puts("PASS per-player station alerts respect sleep, reassignment, cancellation and one-shot delivery");

    Teach();
    CHECK(Inspect(&p1,&station,1));
    Press(1,XINPUT_GAMEPAD_X);CHECK(hostPanel.quantity==5);
    bag.at(4)=4;
    for(int i=0;i<24;++i) Press(1,0);
    Draw(&p1,true,1);
    CHECK(hostPanel.quantity==2 && text.count("qty changed") && text.count("a review x2"));
    Press(1,A);
    CHECK(!debits && Active(1) && !hostPanel.batchChanged);
    Press(1,A);
    CHECK(station.runs==2 && !bag.count(4));
    std::puts("PASS a periodic refresh reducing the selected batch cannot silently charge a smaller quantity");

    Reset();
    for(int id=40;id<46;++id) {
        Ready();StartWatch();Buy(other,id);EndWatch();
    }
    Ready();CHECK(Inspect(&p1,&station,1));
    Press(1,RB);Press(1,Right);
    CHECK(hostPanel.row==4 && hostPanel.quantity==2 && Bookmark(1)==100);
    Close(1);
    learned.at(110).erase(learned.at(110).begin());
    CHECK(Resume(&p1,&p1,1,100) && hostPanel.quantity==1 && hostPanel.row==3);
    CHECK(hostPanel.recipes[3].item==44 && !debits);
    Draw(&p1,true,1);CHECK(text.count("item 44"));
    std::puts("PASS menu recovery keeps the item selected despite changed page order and resets the batch");

    Reset();Ready();
    CHECK(Inspect(&p1,&other,2));Press(2,Y);
    for(int i=0;i<5;++i) EndWatch();
    CHECK(observation.requested==101 && observation.owner==2);
    StartWatch();CHECK(observation.stations.size()==1 && observation.stations[0].id==101);
    Buy(other);EndWatch();
    CHECK(learned.at(110).size()==1 && recipient==2);
    Ready();CHECK(Inspect(&p1,&other,2));Press(2,Y);
    for(int i=0;i<15;++i) EndWatch();
    CHECK(observation.requested==kNoOne);
    std::puts("PASS the exact station and owner survive a delayed Y handoff and expire after a failed handoff");

    for(int owner:{1,2}) {
        Teach();auto& target=owner==1?station:other;
        const auto initial=bag;
        Queue(target,owner);
        Draw(&p1,true,owner);
        CHECK(text.count("queued") && text.count("x cancel") && text.count("b close and keep queued"));
        Press(owner,Y);Press(owner,A);Press(owner,Right);
        CHECK(!menu && bag==initial && target.runs==1 && target.item==54 && ForOwner(owner).quantity==2);
        Finish(target);Press(owner,0);Press(owner,0);
        CHECK(!Active(owner) && target.item==40 && target.runs==2 && debits==4 && !gains);
        CHECK(bag.at(0)==18 && bag.at(4)==6 && recipient==owner);
        if(owner==2) CHECK(spent.size()==4 && spent.at(0)==6 && spent.at(4)==4);
        else CHECK(spent.empty());
    }
    std::puts("PASS each owner can queue a private follow-up, pay only at idle and spend the correct share once");

    for(int owner:{1,2}) {
        Teach();auto& target=owner==1?station:other;
        auto& actor=owner==1?p1:p2;
        coop::party::game.online=coop::party::Mask()|3;
        Queue(target,owner);Press(owner,B);
        CHECK(!Active(owner) && note=="next batch queued" && !debits);
        CHECK(Progress(owner).find("queued")!=std::string::npos);
        actor.x+=100;
        Advance(owner);
        CHECK(Pending(owner).background && !debits);
        Finish(target);Advance(owner);Advance(owner);
        CHECK(!Active(owner) && !Pending(owner).background && target.item==40 && target.runs==2);
        CHECK(debits==4 && !gains && recipient==owner);
    }
    std::puts("PASS each controller can close and walk away while the batch starts once at the same live station");

    // Reproduce the Steam Forge route with exactly enough metal. The game,
    // not the mod, decrements runs and delivers outputs. Simulate only its
    // timer transitions and verify the mod never grants output or double pays.
    for(int owner:{1,2}) for(bool detach:{false,true}) {
        Reset();Ready();coop::party::game.online=coop::party::Mask()|3;
        auto& target=owner==1?station:other;
        exposeCatalog=true;structureType=110;rowSize=13;
        stationOffers=stationOutputs={111,110};
        labels={{111,"coin"},{110,"key"},{24,"iron ingot"},{25,"gold ingot"}};
        prices={{111,{25,1}},{110,{24,4,25,2}}};
        bag={{24,4},{25,4},{110,13}};
        CHECK(Inspect(&p1,&target,owner));
        Press(owner,Right);Press(owner,A);
        CHECK(target.item==111 && target.runs==2 && bag.at(25)==2 && debits==1);
        CHECK(Inspect(&p1,&target,owner));
        Press(owner,A);Press(owner,XINPUT_GAMEPAD_DPAD_DOWN);Press(owner,A);
        CHECK(Pending(owner).recipe.item==110 && Pending(owner).quantity==1);
        if(detach) Press(owner,B);
        auto tick=[&]{if(detach) Advance(owner);else if(Active(owner)) Press(owner,0);};
        tick();target.runs=1;tick();
        CHECK(target.item==111 && Reserved(target.id) && bag.at(24)==4 && bag.at(25)==2 && debits==1);
        Finish(target);PollOrders(&p1);tick();tick();
        CHECK(target.item==110 && target.runs==1 && !Reserved(target.id) && debits==3 && !gains);
        CHECK(!bag.count(24) && !bag.count(25) && bag.at(110)==13);
        Finish(target);tick();PollOrders(&p1);tick();
        CHECK(!Active(owner) && !target.runs && debits==3 && !gains && bag.at(110)==13);
    }
    std::puts("PASS exact Forge handoff from two Coins to one Key with the panel open or closed on either seat");

    Teach();coop::party::game.online=coop::party::Mask()|3;
    CHECK(Inspect(&p1,&station,1));Press(1,A);
    CHECK(station.runs==1 && debits==4);
    p2.x=0;CHECK(Inspect(&p1,&station,2));Press(2,A);Press(2,A);
    for(bool detach:{false,true}) {
        if(detach) Press(2,B);
        const auto jobs=PhoneJobs(&p1);
        CHECK(jobs.size()==2 && debits==4);
        CHECK(std::count_if(jobs.begin(),jobs.end(),[&](const auto& job){
            return job.seat==2 && job.stationId==station.id && job.queued && !job.free && job.quantity==1;
        })==1);
        CHECK(std::count_if(jobs.begin(),jobs.end(),[&](const auto& job){
            return job.seat==1 && job.stationId==station.id && !job.queued && !job.free && job.quantity==1;
        })==1);
    }
    p2.x=100;Finish(station);
    // A guest's deferred step runs after Observe. Align the last run with
    // its 20-frame poll so an intermediate idle tick cannot leak an alert.
    polling=19;note.clear();Observe(&p1,&p2,false);
    CHECK(note.empty() && PhoneJobs(&p1).empty() && debits==4);
    Advance(2);
    const auto paidFollowUp=PhoneJobs(&p1);
    CHECK(paidFollowUp.size()==1 && paidFollowUp[0].seat==2 && !paidFollowUp[0].queued &&
          !paidFollowUp[0].free && paidFollowUp[0].quantity==1 && debits==8);
    std::puts("PASS phone jobs distinguish the waiting player's unpaid batch from the other player's paid job");

    for(bool pollFirst:{false,true}) {
        Teach();coop::party::game.online=coop::party::Mask()|3;
        CHECK(Inspect(&p1,&station,1));Press(1,A);
        p2.x=0;CHECK(Inspect(&p1,&station,2));
        Press(2,XINPUT_GAMEPAD_X);CHECK(Tracking(ForOwner(2),2));
        Press(2,A);Press(2,A);Press(2,B);
        CHECK(Pending(2).background && reminders[1].item==40);
        Finish(station);note.clear();
        if(pollFirst) { PollOrders(&p1);PollReminders(&p1);CHECK(note.empty()); }
        Advance(2);CHECK(debits==8 && station.runs==1 && station.item==40);
        PollReminders(&p1);
        CHECK(reminders[1].item==-1 && Progress(2).empty());
        Finish(station);note.clear();PollOrders(&p1);PollReminders(&p1);
        CHECK(note=="item 40   station free" && recipient==2);
    }
    std::puts("PASS a reminder ends at handoff even if the next player repeats the same recipe");

    Teach();coop::party::game.online=coop::party::Mask()|3;
    CHECK(Inspect(&p1,&station,1));Press(1,A);
    p2.x=0;CHECK(Inspect(&p1,&station,2));
    Press(2,A);Press(2,A);Press(2,B);
    Finish(station);bag[4]=1;note.clear();
    PollOrders(&p1);CHECK(note.empty());
    Advance(2);CHECK(note=="next batch cancelled" && recipient==2 && debits==4);
    PollOrders(&p1);CHECK(note=="item 40   station free" && recipient==1);
    const auto freed=PhoneJobs(&p1);
    CHECK(freed.size()==1 && freed.front().seat==1 && freed.front().free);
    note.clear();PollOrders(&p1);CHECK(note.empty());
    std::puts("PASS failed follow-up leaves the original player's station free alert intact exactly once");

    Teach();coop::party::game.online=coop::party::Mask()|3;
    Queue(other,2);Press(2,B);
    p1.x=100;CHECK(Inspect(&p1,&other,1));Press(1,A);
    CHECK(note=="partner queued a batch" && ForOwner(1).phase==Phase::Status);
    CHECK(Inspect(&p1,&other,2) && ForOwner(2).phase==Phase::Waiting);
    Press(2,XINPUT_GAMEPAD_X);CHECK(!Active(2) && !Pending(2).background);
    Finish(other);Advance(2);CHECK(!debits && !other.runs);
    std::puts("PASS a detached batch keeps its station reservation and can be reopened and explicitly cancelled");

    for(int i=0;i<12;++i) {
        Teach();coop::party::game.online=coop::party::Mask()|3;
        Queue(other,2);Press(2,B);
        if(i==0) Observe(&p1,&p2,true);
        if(i==1) Advance(2,false);
        if(i==2) Advance(2,true,1);
        if(i==3) ++couch_input::epoch;
        if(i==4) ++coop::party::revision;
        if(i==5) {other.item=52;Advance(2);}
        if(i==6) {other.runs=4;Advance(2);}
        if(i==7) other.asleep=true;
        if(i==8) other.x+=1;
        if(i==9) ++cost[1];
        if(i==10) bag[4]=3;
        if(i==11) room=14;
        const auto initial=bag;
        Finish(other);Advance(2);Advance(2);room=kRoomGame;
        CHECK(!Pending(2).background && !debits && !gains && spent.empty() && initial==bag && !other.runs);
    }
#ifdef COUCH_FOUR
    Teach();coop::party::game.online=coop::party::Mask()|3;
    Queue(other,2);Press(2,B);
    coop::party::game.online&=~coop::party::Bit(1);
    Finish(other);Advance(2);
    CHECK(!Pending(2).background && !debits && !other.runs);
#endif
    std::puts("PASS detached batches fail closed on menus, controller changes, invalid stations, jobs, prices and stock");

    for(int i=0;i<16;++i) {
        Teach();Queue(other,2);
        if(i==0) Press(2,XINPUT_GAMEPAD_X);
        if(i==1) p2.x+=39;
        if(i==2) other.x+=1;
        if(i==3) other.kind=111;
        if(i==4) other.asleep=true;
        if(i==5) locked=true;
        if(i==6) cost[1]+=1;
        if(i==7) sim::time=45;
        if(i==8) sim::limit=1;
        if(i==9) bag[4]=3;
        if(i==10) jobSize=3;
        if(i==11) missingSlot=true;
        if(i==12) {other.item=52;Press(2,0);}
        if(i==13) {other.runs=4;Press(2,0);}
        if(i==14) {couch_input::Pad lost{};Step(&p1,&p2,lost,2);}
        if(i==15) Reset();
        const auto initial=bag;
        Finish(other);Press(2,0);Press(2,A);
        CHECK(!Active(2) && !debits && !gains && spent.empty() && initial==bag && other.item==-4 && other.runs==0);
    }
    std::puts("PASS X, disconnect, reset, invalid job, lost reach or a changed recipe, price or stock cancel without payment");

    for(int i=0;i<2;++i) {
        Teach();Queue(other,2);const auto initial=bag;
        if(i) failedWrite=true;else failItem=4;
        Finish(other);Press(2,0);
        CHECK(!Active(2) && other.item==-4 && !other.runs && other.original==54);
        CHECK(bag==initial && debits==4 && gains==(i?4:3) && spent.empty());
    }
    std::puts("PASS failed payments or writes on a deferred batch refund only actual debits and leave allocation unchanged");

    for(int winner:{1,2}) {
        Teach();p2.x=0;const int partner=3-winner;
        Busy(station,1);Busy(station,2);
        Press(1,A);Press(2,A);
        Press(winner,A);Press(partner,A);
        CHECK(ForOwner(winner).phase==Phase::Waiting && ForOwner(partner).phase==Phase::Next);
        CHECK(note=="partner queued a batch" && !debits && !menu);
        Press(partner,B);
        CHECK(Inspect(&p1,&station,partner));
        Press(partner,Y);Press(partner,A);
        CHECK(ForOwner(partner).phase==Phase::Status && !menu && station.item==54);
        CHECK(BlocksFullMenu(partner));
        station.runs=1;Press(winner,0);
        Finish(station);Press(partner,A);Press(winner,0);
        CHECK(!Active(1) && !Active(2) && station.item==40 && station.runs==1 && debits==4);
    }
    std::puts("PASS one reservation per station, with either player winning and no mixed cancellation or duplicate start");

    Teach();bag[4]=6;
    Queue(station,1);Queue(other,2);
    CHECK(debits==0);
    Finish(station);Finish(other);
    Press(1,0);Press(2,0);
    CHECK(!Active(1) && !Active(2) && station.item==40 && other.item==-4);
    CHECK(debits==4 && bag.at(4)==2 && spent.empty() && note=="next batch cancelled");
    std::puts("PASS simultaneous completions at separate stations recheck shared stock and never shrink a queued batch");

    Teach();Busy(station,1);Press(1,A);Press(1,Right);
    Draw(&p1,true,1);CHECK(text.count("a queue x2") && !text.count("y full menu   pauses both"));
    Press(1,Y);CHECK(!menu && hostPanel.phase==Phase::Next);
    Finish(station);Press(1,A);
    CHECK(Active(1) && hostPanel.phase==Phase::Browse && !debits);
    Press(1,A|Y);CHECK(Active(1) && !menu && !debits);
    Press(1,A);CHECK(!Active(1) && station.item==40 && station.runs==2);
    std::puts("PASS a finishing job cannot repurpose a preview confirmation or mixed input as a purchase or native action");

    Teach();Queue(other,2);CHECK(Bookmark(2)==101);Close(2);
    Finish(other);CHECK(Resume(&p1,&p2,2,101));Press(2,0);
    CHECK(panel.phase==Phase::Browse && panel.quantity==1 && !debits && spent.empty());
    Close(2);
    Busy(other,2);Press(2,A);Press(2,A);Finish(other);Press(2,0);
    CHECK(!Active(2) && !debits && !gains && note=="next batch cancelled");
    std::puts("PASS a shared-menu interruption or an aborted multi-run job cannot revive an earlier payment instruction");

    Reset();Ready();station.kind=109;locked=true;
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.empty());
    Press(1,A|Y);CHECK(!menu && Active(1) && !debits);
    Press(1,Y);CHECK(menu && !Active(1) && !debits);
    std::puts("PASS an idle furnace without matching rows keeps the explicit native Y fallback");

    Reset();Ready();FullCraft(other,2);
    CHECK(learned.empty() && singles.size()==1);
    bag[40]=1;
    FullCraft(other,2);
    CHECK(learned.at(110).size()==1 && singles.empty() && recipient==2);
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1 && hostPanel.recipes[0].available==1);
    Press(1,XINPUT_GAMEPAD_X);Press(1,Right);
    Draw(&p1,true,1);CHECK(text.count("one at a time") && hostPanel.quantity==1);
    Press(1,A);CHECK(station.item==40 && station.runs==1 && debits==4);
    Ready();FullCraft(station,1,2);
    CHECK(learned.at(110).size()==1 && learned.at(110).front().batchLimit==10);
    CHECK(Inspect(&p1,&other,2) && panel.recipes[0].available==3);
    std::puts("PASS two exact single purchases plus backpack output teach a single-run recipe, then a proven batch raises its limit");

    for(int i=0;i<9;++i) {
        Reset();Ready();FullCraft(station,1);
        if(i) bag[40]=1;
        if(i==1) cost[1]+=1;
        if(i==2) station.x=7;
        if(i==3) station.kind=111;
        if(i==4) Reset();
        if(i==5) locked=true;
        if(i==6) {StartWatch();Buy(station,40,1);EndWatch();}
        else if(i==7) FullCraft(other,2);
        else {
            if(i==8) sim::time=15;
            FullCraft(station,1);
        }
        VerifyEmpty();
    }
    std::puts("PASS one-off purchases and ambiguous, reset, moved, mismatched or uncollected singles stay out of quick crafting");

    for(int i=0;i<2;++i) {
        Teach();Queue(station,1);
        if(i) Observe(&p1,nullptr,false);else Observe(&p1,&p2,true);
        Finish(station);EndWatch();Press(1,0);
        CHECK(!Active(1) && !debits && !gains && station.item==-4 && !station.runs);
    }
    std::puts("PASS external global screens and missing actors cancel a waiting batch even without a bookmark");
#include "tabs.inc"
    return 0;
}
namespace coop::couch { bool Active(){return true;} bool P1Down(){return false;} }
namespace coop::couch_items {bool NativeUI(yyc::CInstance*){return sim::menu;}}
namespace coop::home {
bool SettingsOpen(){return false;}
#ifdef COUCH_FOUR
Partner& Data(int seat){static Partner guests[5];return guests[seat];}
#endif
}
