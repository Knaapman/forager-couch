// Standalone doubles. Synthetic game objects and a few representative item
// rows. No Steam, game assets, saves, hooks or controller API calls.
#include "yyc.h"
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
CInstance p1{1,22,0},p2{2,22,100},station{100,501,0},other{101,501,100};
std::map<int,int> bag;
std::map<int,int> spent;
std::vector<double> cost;
std::string note;
std::map<int,std::string> labels;
bool missingSlot=false,menu=false,locked=false,failedWrite=false,brokenBag=false;
int fresh=0;
int debits=0,gains=0,reads=0,time=90,limit=10,failItem=-1,jobSize=2,rowSize=7,fault=0,recipient=0;
std::set<std::string> text;
double screenW=1280,screenH=720;
bool measure=false;
double originX=0,originY=0,panelScale=1,previousEnd=0;
}

namespace yyc {
CInstance* FindInstance(int id) {
    if(id==1) return &sim::p1;
    if(id==2) return &sim::p2;
    return id==100?&sim::station:id==101?&sim::other:nullptr;
}
bool IsDeactivated(const CInstance* actor) { return actor->asleep; }
double GetBuiltinReal(CInstance* actor,uint32_t key) {
    if(key==va::YYVar_id) return actor->id;
    if(key==va::YYVar_object_index) return actor->kind;
    if(key==va::YYVar_x) return actor->x;
    if(key==va::YYVar_y) return 0;
    CHECK(key==va::YYVar_room); return kRoomGame;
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
    if(x.i32==504) return "objCookpot";
    if(x.i32==505) return "objMill";
    if(x.i32==506) return "objInscriptionTable";
    if(x.i32==507) return "objFactory";
    if(x.i32==508) return "objSpiritForge";
    if(x.i32==509) return "objSigilMaker";
    if(x.i32==510) return "objCauldron";
    if(x.i32==511) return "objFlowerPress";
    return x.i32==501?"objForge":x.i32==502?"objSewingStation":"objBank";
}
bool GetVar(int id,int key,RValue* out) {
    if(id==200 && key==0x5cc){ *out=Tag(1000); return true; }
    auto* a=FindInstance(id);
    CHECK(a && a->kind!=503 && !a->asleep);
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
int LengthOf(int id) {
    if(id==100 || id==101) return sim::jobSize;
    if(id==1000) return 320;
    if(id==1100) return sim::rowSize;
    CHECK(id==1200);return int(sim::cost.size());
}
RValue ArrayElement(RValue* array,int index) {
    const int id=array->i32;
    CHECK(array->kind==kArray && index>=0 && index<LengthOf(id));
    if(id==1000) return Tag(1100);
    if(id==1100) {CHECK(index==6); return Tag(1200);}
    if(id==1200) return Real(sim::cost.at(index));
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
    if(std::string(name)=="object_get_name") *out=Tag(int(ToReal(*args)),kString);
    else {
        CHECK(std::string(name)=="array_length_1d" && args->kind==kArray);
        *out=Real(LengthOf(args->i32));
    }
    return true;
}
double CallReal(CInstance* actor,const char* fn,std::initializer_list<double> args) {
    const std::string name(fn);
    if(name=="instance_find") {CHECK(*args.begin()==2);return 200;}
    if(name=="instance_exists") {CHECK(*args.begin()==215);return sim::menu;}
    CHECK(name=="instance_nearest" && args.size()==3 && args.begin()[2]==obj::parStructure);
    return actor==&sim::p1?100:101;
}
RValue* __cdecl Item(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(argc==2 && (args[1]->real==7 || args[1]->real==12));
    *out=Real(args[1]->real==7?sim::time:!sim::locked);return out;
}
RValue* __cdecl Stock(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(argc==1);const auto it=sim::bag.find(int(args[0]->real));
    *out=Real(it==sim::bag.end()?0:it->second);return out;
}
RValue* __cdecl Max(CInstance*,CInstance*,RValue* out,int argc,RValue**) {
    CHECK(argc==1);*out=Real(sim::limit);return out;
}
RValue* __cdecl Remove(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(argc==2); ++sim::debits;
    const int id=int(args[0]->real);
    if(id!=sim::failItem) {
        int& qty=sim::bag.at(id);
        qty-=int(args[1]->real);
        CHECK(qty>=0);
        if(!qty) sim::bag.erase(id);
    }
    if(sim::debits==4) {
        switch(sim::fault) {
        case 1: sim::station.x+=1; break;
        case 2: sim::station.kind=503; break;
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
        }
    }
    return out;
}
RValue* __cdecl Gain(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(argc==2); ++sim::gains;
    sim::bag[int(args[0]->real)]+=int(args[1]->real);
    return out;
}
template<> ScriptFn At<ScriptFn>(uint32_t key) {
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
Settings& Config() {static Settings s;return s;}
int Color(int) {return 1;}
}
namespace couch_items {
bool Backpack(yyc::CInstance* first,std::map<int,int>& counts) {
    CHECK(first==&sim::p1); ++sim::reads;
    counts=sim::bag;return !sim::brokenBag;
}
void ReconcileSpend(yyc::CInstance* first,const std::map<int,int>& before) {
    CHECK(first==&sim::p1);
    for(auto [id,n]:before) {
        const auto it=sim::bag.find(id);
        const int used=n-(it==sim::bag.end()?0:it->second);
        if(used>0) sim::spent[id]+=used;
    }
}
std::string Label(yyc::CInstance*,int id){
    const auto it=sim::labels.find(id);
    return it==sim::labels.end()?"item "+std::to_string(id):it->second;
}
void DrawIcon(yyc::CInstance*,int,double,double,double){}
}
namespace gui {
double GuiWidth(){return sim::screenW;}
double GuiHeight(){return sim::screenH;}
void Box9(int,int,const Rect& r,double,double,int){
    sim::originX=r.x1;sim::originY=r.y1;sim::panelScale=(r.x2-r.x1)/432.;
    Fill(r,0,1.);
}
void Fill(const Rect& r,int,double){
    CHECK(r.x1>=0 && r.y1>=0 && r.x2<=GuiWidth() && r.y2<=GuiHeight() &&
          (r.y1>=GuiHeight()/2 || r.y2<=GuiHeight()/2));
}
void Text(double x,double y,const std::string& s,double scale,int,int align){
    CHECK(x>=0 && x<=GuiWidth() && y>=0 && y<=GuiHeight());sim::text.insert(s);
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

namespace sim {
using namespace coop::couch_craft;
void Ready() {
    p1={1,22,0};p2={2,22,100};station={100,501,0};other={101,501,100};
    bag={{0,24},{1,20},{3,8},{4,10}}; cost={0,3,1,1,3,1,4,2};
    missingSlot=menu=locked=failedWrite=brokenBag=false;
    fresh=0;
    debits=gains=reads=0;time=90;limit=10;failItem=-1;jobSize=2;
    rowSize=7;fault=recipient=0;
    text.clear();note.clear();labels.clear();spent.clear();
}
void Press(int owner,unsigned button) {
    couch_input::Pad pad{};
    pad.connected=true;pad.pressed=pad.down=button;
    Step(&p1,&p2,pad,owner);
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
    CHECK(learned.size()==1 && learned.at(501).size()==1);
}
void Busy(CInstance& target,int owner) {
    target.item=target.original=54;target.duration=90;target.runs=2;target.timer=45;
    CHECK(Inspect(&p1,&target,owner) && ForOwner(owner).phase==Phase::Status);
}
void Queue(CInstance& target,int owner) {
    Busy(target,owner);
    Press(owner,XINPUT_GAMEPAD_A);
    CHECK(ForOwner(owner).phase==Phase::Next);
    Press(owner,XINPUT_GAMEPAD_DPAD_RIGHT);
    Press(owner,XINPUT_GAMEPAD_A);
    CHECK(ForOwner(owner).phase==Phase::Waiting && ForOwner(owner).quantity==2);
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
        CHECK(!Start(&p1,&p1,hostPanel.target,r,count,uncertain,1) && !debits);
    r.recognized=true;
    CHECK(!Start(&p1,&p1,hostPanel.target,r,100,uncertain,1) && !debits);
    CHECK(TotalCost((std::numeric_limits<int>::max)(),100)<0 && TotalCost(21474836,100)==2147483600);
    CHECK(TotalCost(21474837,100)<0 && TotalCost(1,0)<0 && TotalCost(-1,5)<0);
    std::puts("PASS learned and secondary furnace recipes retain normal limits, oversized inputs and product overflow are rejected");

    for(int dutch:{0,1}) for(int width:{640,1280,1920}) for(int owner:{1,2}) {
        prepare();p2.x=0;
        measure=true;screenW=width;screenH=width==640?480:width*9/16;
        coop::home::Config().dutch=dutch;
        CHECK(Open(&p1,&station,owner));Draw(&p1,true,owner);
        CHECK(text.count("x 10  rt+x 100") && text.count(dutch?"heb / nodig":"have / need"));
        Press(owner,big);Draw(&p1,true,owner);
        CHECK(text.count(dutch?"a maak x100":"a craft x100") && text.count("x 1  rt+x 100"));
        bag[0]=77;Press(owner,A);Draw(&p1,true,owner);
        CHECK(text.count(dutch?"tekort  x 1":"short  x 1") && !debits);
    }
    measure=false;screenW=1280;screenH=720;coop::home::Config().dutch=0;
    Reset();Ready();
    std::puts("PASS English and Dutch bulk hints, costs and shortages at three simulated panel sizes for both owners");
}
}
int main() {
    using namespace sim;
    using namespace coop::couch_craft;
    constexpr unsigned Y=XINPUT_GAMEPAD_Y,A=XINPUT_GAMEPAD_A,B=XINPUT_GAMEPAD_B,
        Right=XINPUT_GAMEPAD_DPAD_RIGHT,RB=XINPUT_GAMEPAD_RIGHT_SHOULDER;
    FurnaceBatches();
    Ready();
    for(int k=0;k<200;++k) Observe(&p1,&p2,false);
    CHECK(reads==0);
    station.kind=503;
    CHECK(!Supports(&station) && !Open(&p1,&station,1));
    station.kind=501;
    CHECK(Supports(&station) && Open(&p1,&station,1));
    Draw(&p1,true,1);
    CHECK(text.count("repeat a recipe"));
    Press(1,A);CHECK(Active(1) && !debits && !menu);
    Press(1,Y); CHECK(!Active(1) && menu);
    StartWatch(); StartWatch();
    CHECK(reads==1);
    Buy(station); EndWatch();
    CHECK(reads==2 && learned.at(501).size()==1 && !debits);
    CHECK(!Open(&p1,&station,1) && note=="item 40 x2 left");
    std::puts("PASS unsupported station denied, no gameplay scans, native handoff, batch and busy status");

    Ready();other.kind=502;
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
        if(i==10) station.kind=502;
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
    CHECK(learned.at(501).size()==1);
    std::puts("PASS late crafting UI can teach a verified recipe");
    for(int i=0;i<10;i++) {
        Teach();
        CHECK(Open(&p1,&other,2) && panel.recipes.size()==1);
        if(i==0) locked=true;
        if(i==1) cost[1]=2;
        if(i==2) sim::time=99;
        if(i==3) limit=0;
        if(i==4) other.kind=502;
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
    station.kind=502;rowSize=13;cost={7,3};labels[20]="Thread";bag={{7,14}};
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
        station.kind=502;rowSize=13;cost={7,2};labels[20]="thread";bag={{7,4}};
        if(i==0) station.kind=501;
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

    const std::map<std::string,int> kinds={{"furnace",109},{"forge",501},{"sewing station",502},
        {"cookpot",504},{"mill",505},{"inscription table",506},{"factory",507},{"spirit forge",508},
        {"sigil maker",509},{"cauldron",510},{"flower press",511}};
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
    CHECK(unique.size()==64);
    std::puts("PASS 64 candidate shapes across eleven station types, including six-material charges and panel bounds");

    for(int i=1;i<=4;++i) {
        Reset();Ready();
        fresh=i==4?1:i;failedWrite=i==4;
        other.kind=505;rowSize=13;cost={54,6};labels[233]="Berry Seeds";bag={{54,24}};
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
        other.kind=509;rowSize=13;cost={211,10,10,500,42,2};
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
    station.kind=510;other.kind=511;rowSize=13;cost={6,10,36,10,11,1,55,10};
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
    station.kind=502;rowSize=13;cost={7,2};labels[20]="thread";bag={{7,120}};
    StartWatch();Buy(station,20,20);EndWatch();CHECK(learned.at(502).size()==1);
    station.item=-4;station.runs=0;
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1);
    Press(1,XINPUT_GAMEPAD_X);CHECK(hostPanel.quantity==10);
    Press(1,A);CHECK(station.item==20 && station.runs==10 && bag.at(7)==60);
    std::puts("PASS large native demonstration deduplicates recognized recipes and retains quick batch limit");

    for(int i=1;i<=12;++i) {
        Teach();CHECK(Inspect(&p1,&station,1));const auto initial=bag;
        fault=i;
        Press(1,A);
        CHECK(!Active(1) && bag==initial && debits==4);
        CHECK(station.item==(i==4?72:-4) && station.runs==(i==4?3:0));
        CHECK(gains==(i==8?3:4));
    }
    std::puts("PASS station and payment revalidation after the final charge prevents double refunds and queue replacement");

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
    learned.at(501).erase(learned.at(501).begin());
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
    CHECK(learned.at(501).size()==1 && recipient==2);
    Ready();CHECK(Inspect(&p1,&other,2));Press(2,Y);
    for(int i=0;i<15;++i) EndWatch();
    CHECK(observation.requested==kNoOne);
    std::puts("PASS the exact station and owner survive a delayed Y handoff and expire after a failed handoff");

    for(int owner:{1,2}) {
        Teach();auto& target=owner==1?station:other;
        const auto initial=bag;
        Queue(target,owner);
        Draw(&p1,true,owner);
        CHECK(text.count("queued") && text.count("b cancel") && text.count("keep this panel open"));
        Press(owner,Y);Press(owner,A);Press(owner,XINPUT_GAMEPAD_X);Press(owner,Right);
        CHECK(!menu && bag==initial && target.runs==1 && target.item==54 && ForOwner(owner).quantity==2);
        Finish(target);Press(owner,0);Press(owner,0);
        CHECK(!Active(owner) && target.item==40 && target.runs==2 && debits==4 && !gains);
        CHECK(bag.at(0)==18 && bag.at(4)==6 && recipient==owner);
        if(owner==2) CHECK(spent.size()==4 && spent.at(0)==6 && spent.at(4)==4);
        else CHECK(spent.empty());
    }
    std::puts("PASS each owner can queue a private follow-up, pay only at idle and spend the correct share once");

    for(int i=0;i<16;++i) {
        Teach();Queue(other,2);
        if(i==0) Press(2,B);
        if(i==1) p2.x+=39;
        if(i==2) other.x+=1;
        if(i==3) other.kind=502;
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
    std::puts("PASS B, disconnect, reset, invalid job, lost reach or a changed recipe, price or stock cancel without payment");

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
    CHECK(learned.at(501).size()==1 && singles.empty() && recipient==2);
    CHECK(Inspect(&p1,&station,1) && hostPanel.recipes.size()==1 && hostPanel.recipes[0].available==1);
    Press(1,XINPUT_GAMEPAD_X);Press(1,Right);
    Draw(&p1,true,1);CHECK(text.count("one at a time") && hostPanel.quantity==1);
    Press(1,A);CHECK(station.item==40 && station.runs==1 && debits==4);
    Ready();FullCraft(station,1,2);
    CHECK(learned.at(501).size()==1 && learned.at(501).front().batchLimit==10);
    CHECK(Inspect(&p1,&other,2) && panel.recipes[0].available==3);
    std::puts("PASS two exact single purchases plus backpack output teach a single-run recipe, then a proven batch raises its limit");

    for(int i=0;i<9;++i) {
        Reset();Ready();FullCraft(station,1);
        if(i) bag[40]=1;
        if(i==1) cost[1]+=1;
        if(i==2) station.x=7;
        if(i==3) station.kind=502;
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
}
