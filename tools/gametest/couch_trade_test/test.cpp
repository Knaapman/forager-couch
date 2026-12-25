// In-memory YYC cells and script doubles. No hooks or game.
#define COUCH_HOLD_FIXTURE
#define COUCH_FOUR
#include "couch_trade.h"
#include "couch.h"
#include "puppet.h"
#include <limits>
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <vector>
#define CHECK(e) do { if(!(e)) {std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e); std::exit(1);} } while(false)

namespace yyc {
struct CInstance { int id,kind; double x; bool asleep=false; };
}
namespace sim {
using namespace yyc;
double hit[2]={-4,-4},stationGap=27;
using coop::couch_trade::Supports;
using coop::couch_trade::Inspect;
using coop::couch_trade::Active;
using coop::couch_trade::Close;
using coop::couch_trade::Bookmark;
using coop::couch_trade::Resume;
using coop::couch_trade::Step;
using coop::couch_trade::Draw;
struct Table {
    int capacity=6,height=9;
    std::vector<std::vector<double>> rows=std::vector<std::vector<double>>(9,{-4,0,-4});
};
CInstance p1{1,22,0},p2{2,22,18},vault{10,114,10},market{11,128,20},bank{12,125,2};
Table chest,shop;
std::map<int,CInstance> remote;
std::map<int,Table> contents;
std::vector<int> active;
int room=kRoomGame,opens=0,last=0,reads=0,icons=0;
double wallet=450,coinGain=1;
bool native=false,borrowed=false,brokenBag=false,badType=false;
std::map<int,int> bag;
std::vector<std::vector<double>> grid;
std::map<int,double> prices;
int gridWidth=16,unlocked=16,epoch=1,writeCount=0,skipWrite=0,buys=0,sales=0,events=0,pinned=0,toolbar=0;
double payout=0,eventCost=0;
double activeTool=-4,selectedSlot=3;
bool full=false,route=false,buff=true,gems=false,crafted=false;
void EnsureGrid() {
    if(!grid.empty()) return;
    grid.assign(gridWidth,{-4,0});
    int i=0;
    for(auto [id,n]:bag) grid.at(i++)={double(id),double(n)};
}
void ReadGrid() {
    bag.clear();
    for(const auto& row:grid) if(row[0]>=0 && row[1]>0) bag[int(row[0])]+=int(row[1]);
}
std::set<std::string> lines;
std::vector<int> valueReads;
double w=1280,h=720;
coop::gui::Rect rect{};
std::map<int,double> ends;
}

namespace coop {void Log(const char*,...) {} }
namespace coop::puppet {
yyc::CInstance* Instance(net::PeerId id) {CHECK(id==couch::GuestPeer());return &sim::p2;}
}
namespace yyc {
CInstance* FindInstance(int id) {
    for(auto* obj:{&sim::p1,&sim::p2,&sim::vault,&sim::market,&sim::bank})
        if(obj->id==id) return obj;
    auto it=sim::remote.find(id);
    return it==sim::remote.end()?nullptr:&it->second;
}
double CallReal(CInstance* first,const char* name,std::initializer_list<double> args) {
    if(std::string(name)=="collision_line") {
        CHECK(args.size()==7 && args.begin()[4]==271 && args.begin()[0]==first->x);
        return sim::hit[first==&sim::p1?0:1];
    }
    CHECK(first==&sim::p1 && args.size());
    if(std::string(name)=="instance_find" && *args.begin()==2) return 202;
    if(*args.begin()==100) {
        if(std::string(name)=="ds_exists") return 1;
        if(std::string(name)=="ds_grid_width") return sim::gridWidth;
        CHECK(std::string(name)=="ds_grid_height");
        return 2;
    }
    CHECK(*args.begin()==114);
    if(std::string(name)=="instance_number") return double(sim::active.size());
    CHECK(std::string(name)=="instance_find" && args.size()==2);
    return sim::active.at(size_t(args.begin()[1]));
}
bool IsDeactivated(const CInstance* p) { return p->asleep; }
double GetBuiltinReal(CInstance* p,uint32_t key) {
    if(key==va::YYVar_id) return p->id;
    if(key==va::YYVar_room) return sim::room;
    if(key==va::YYVar_x) return p->x;
    if(key==va::YYVar_y) return 0;
    CHECK(key==va::YYVar_object_index);
    return p->kind;
}
RValue Real(double x) { RValue v{};v.real=x;return v; }
double ToReal(const RValue& x) { CHECK(x.kind==kReal);return x.real; }
bool IsNumber(const RValue& x) { return x.kind==kReal; }
RValue Tag(int id,uint32_t kind=kArray) { RValue v{};v.kind=kind;v.i32=id;return v; }
RValue String(const char* x) {
    const std::string s=x;
    CHECK(s=="OnItemBuy" || s=="item" || s=="quantity" || s=="value");
    return Tag(s=="OnItemBuy"?1:s=="item"?2:s=="quantity"?3:4,kString);
}
RValue ArrayElement(RValue* array,int idx) {
    CHECK(array->kind==kArray);
    if(array->i32==202) { CHECK(idx>=0 && idx<400);return Tag(1000+idx); }
    CHECK(array->i32>=1000 && (idx==3 || idx==7));
    const int item=array->i32-1000;
    if(idx==7) return Real(item==23?5:0); // Stone lacks a raw duration.
    return Real(sim::prices.count(item)?sim::prices[item]:1.);
}
void Free(RValue* v) { v->kind=kUndefined; }
std::string ToString(const RValue& x) {
    CHECK(x.kind==kString);
    return x.i32==114?"objVault":x.i32==128?"objMarket":"objBank";
}
sim::Table& TableFor(int id) {
    if(id>=20) return sim::contents.at(id);
    CHECK(id==10 || id==11);
    return id==10?sim::chest:sim::shop;
}
bool CallBuiltin(const char* name,CInstance* self,int n,RValue* args,RValue* result) {
    const std::string fn(name);
    if(fn=="distance_to_object") { *result=Real(sim::stationGap);return true; }
    if(fn=="ds_grid_get" || fn=="ds_grid_set") {
        CHECK(self==&sim::p1 && args[0].real==100);
        sim::EnsureGrid();
        auto& cell=sim::grid.at(int(args[1].real)).at(int(args[2].real));
        if(fn=="ds_grid_set") {
            CHECK(n==4);
            if(++sim::writeCount!=sim::skipWrite) cell=args[3].real;
            sim::ReadGrid();
        } else {CHECK(n==3); *result=Real(cell);}
        return true;
    }
    if(fn=="array_length_1d") {
        CHECK(n==1 && args->kind==kArray);
        *result=Real(args->i32==202?400:16);
        return true;
    }
    if(fn=="object_get_name") {
        CHECK(n==1 && ToReal(args[0])==self->kind);
        *result=Tag(self->kind,kString);
    } else {
        CHECK(self==&sim::p1 && args[0].kind==kArray);
        auto& table=TableFor(args[0].i32);
        if(fn=="array_height_2d") {
            CHECK(n==1);
            *result=Real(table.height);
        } else {
            CHECK(fn=="array_length_2d" && n==2);
            const int row=int(ToReal(args[1]));
            CHECK(row>=0 && row<table.height && row<table.capacity);
            *result=Real(double(table.rows.at(row).size()));
        }
    }
    return true;
}
bool GetVar(int id,int key,RValue* out) {
    if(key==0x10C) { CHECK(id==1); *out=Real(sim::wallet);return true; }
    if(key==0x10B) { CHECK(id==1); *out=Real(sim::coinGain);return true; }
    if(key==0x89C) { CHECK(id==1); *out=Real(sim::selectedSlot);return true; }
    if(key==0x5CC) { CHECK(id==202); *out=Tag(202);return true; }
    if(key==0x5A4 || key==0x5A6) { CHECK(id==1); *out=Real(key==0x5A4?100:sim::unlocked);return true; }
    auto& t=TableFor(id);
    if(key==0x639) *out=Real(t.capacity);
    else {CHECK(key==0x7C4); *out=Tag(id,sim::badType?kString:kArray);}
    return true;
}
bool GetVarAt(int id,int key,int index,RValue* out) {
    CHECK(key==0x7C4 && index>=0);
    auto& t=TableFor(id);
    const int row=index/kArray2dStride,col=index%kArray2dStride;
    CHECK(row<t.height && row<t.capacity && col<int(t.rows.at(row).size()));
    ++sim::reads;
    *out=Real(t.rows[row][col]);
    return true;
}
void SetVar(int id,int key,RValue* value) {
    CHECK(id==1 && (key==0x10C || key==0x89C) && ToReal(*value)>=0);
    if(++sim::writeCount!=sim::skipWrite) (key==0x10C?sim::wallet:sim::selectedSlot)=value->real;
}
void SetVarAt(int id,int key,int index,RValue* value) {
    CHECK((id==10 || id==11) && key==0x7C4 && index>=0);
    auto& t=TableFor(id);
    const int row=index/kArray2dStride,col=index%kArray2dStride;
    CHECK(row<t.capacity && col<2);
    if(++sim::writeCount!=sim::skipWrite) t.rows.at(row).at(col)=ToReal(*value);
}
template<uint32_t Fn> RValue* __cdecl Mock(CInstance* first,CInstance* other,RValue* out,int n,RValue** args) {
    using namespace sim;
    CHECK(first==&p1 && other==first);
    *out=Real(0);
    if constexpr(Fn==0x006C5F10) {
        CHECK(n==2 && args[1]->real==7);
        const int id=int(args[0]->real);
        // ItemGet uses clamp(base value,5,600) if raw field 7 is undefined.
        *out=Real(id==1 || id==16 || id==23?5:id==77?10:0);
    }
    else if constexpr(Fn==0x007047B0) {CHECK(!n);*out=Real(activeTool);}
    else if constexpr(Fn==0x00838BD0 || Fn==0x00838D80) {
        CHECK(n==1);
        const auto id=ToReal(*args[0]);
        CHECK(Fn==0x00838BD0?(id==12 || id==29):id==20);
        *out=Real(id==20?buff:id==12?gems:crafted);
    }
    else if constexpr(Fn==0x006AA0F0) {CHECK(n==1);*out=Real(!full);}
    else if constexpr(Fn==0x00701640 || Fn==0x00830D10) {
        CHECK(!n);
        if constexpr(Fn==0x00701640) ++toolbar;else ++pinned;
    }
    else if constexpr(Fn==0x0069BFC0) {
        CHECK(n==7 && args[0]->i32==1 && args[1]->i32==2 && args[3]->i32==3 && args[5]->i32==4);
        CHECK(args[2]->real>=0 && args[4]->real>0 && buys==events+1);
        ++events;eventCost=args[6]->real;
    }
    else if constexpr(Fn==0x006AC690) {
        CHECK(n==2);
        const int item=int(args[0]->real),qty=int(args[1]->real);
        CHECK(item>=0 && item<400 && qty>0);
        ++buys;
        if(route) {
            CHECK(chest.rows[1][0]==item);
            chest.rows[1][1]+=qty;
        } else {
            bag[item]+=qty;
            grid.clear();
        }
    } else if constexpr(Fn==0x006BA220) {
        CHECK(n==2);
        const int item=int(args[0]->real),qty=int(args[1]->real);
        CHECK(item>=0 && item<400 && qty>0);
        ++sales;
        payout+=std::ceil(prices.at(item)*qty*(buff?1.8:1)*(gems && item==32?1.2:1)*
            (crafted && (item==23 || item==1 || item==16 || item==77)?1.25:1));
    }
    return out;
}
template<> ScriptFn At<ScriptFn>(uint32_t va) {
    switch(va) {
    case 0x006AA0F0:return Mock<0x006AA0F0>;
    case 0x006C5F10:return Mock<0x006C5F10>;
    case 0x007047B0:return Mock<0x007047B0>;
    case 0x00838BD0:return Mock<0x00838BD0>;
    case 0x00838D80:return Mock<0x00838D80>;
    case 0x00701640:return Mock<0x00701640>;
    case 0x00830D10:return Mock<0x00830D10>;
    case 0x0069BFC0:return Mock<0x0069BFC0>;
    case 0x006AC690:return Mock<0x006AC690>;
    case 0x006BA220:return Mock<0x006BA220>;
    default: CHECK(false);return nullptr;
    }
}
void PerformEvent(CInstance* target,CInstance* first,int type,int number) {
    CHECK(first==&sim::p1 && type==kEvOther && number==kEvUser0+1);
    CHECK(!sim::native && !sim::borrowed && (target==&sim::vault || target==&sim::market));
    sim::native=true;
    sim::last=target->id;
    ++sim::opens;
}
}
namespace couch_input {
bool SharedMenu() {return sim::borrowed;}
unsigned FocusEpoch() {return sim::epoch;}
}
namespace coop::home {
Settings& Config() {static Settings s;return s;}
int Color(int) {return 1;}
}
namespace coop::couch_items {
void ValidateShares(yyc::CInstance* p) {CHECK(p==&sim::p1);}
void ReconcileSpend(yyc::CInstance* p,const std::map<int,int>& before) {CHECK(p==&sim::p1 && !before.empty());}
bool NativeUI(yyc::CInstance* first) {CHECK(first==&sim::p1);return sim::native;}
bool Backpack(yyc::CInstance* first,std::map<int,int>& counts) {
    CHECK(first==&sim::p1);
    counts=sim::bag;
    return !sim::brokenBag;
}
std::string Label(yyc::CInstance*,int item) {
    CHECK(item>=0 && item<=65535);
    return item==4?"coal":item==23?"brick":item==27?"a very long localised item label":"stone";
}
std::string ValueLabel(yyc::CInstance* first,int item) {
    CHECK(first==&sim::p1 && item>=0 && item<=65535);
    sim::valueReads.push_back(item);
    return item==4?"value 0.5 C":"";
}
void DrawIcon(yyc::CInstance*,int item,double x,double y,double size) {
    CHECK(item>=0 && x-size*.5>=sim::rect.x1 && x+size*.5<=sim::rect.x2);
    CHECK(y-size*.5>=sim::rect.y1 && y+size*.5<=sim::rect.y2);
    ++sim::icons;
}
}
namespace coop::gui {
double GuiWidth(){return sim::w;}
double GuiHeight(){return sim::h;}
Rect backing{};
void Box9(int,int,const Rect& r,double,double,int) {
    CHECK(backing.x1>r.x1 && backing.y1>r.y1 && backing.x2<r.x2 && backing.y2<r.y2);
    CHECK(backing.x2-backing.x1>(r.x2-r.x1)*.95 && backing.y2-backing.y1>(r.y2-r.y1)*.95);
    backing={};
    CHECK(r.x1>=0 && r.y1>=0 && r.x2<=sim::w && r.y2<=sim::h);
    sim::rect=r;
    sim::ends.clear();
}
void Fill(const Rect& r,int color,double alpha) {
    if(color==Rgb(19,31,54) && alpha==.78) {
        CHECK(!backing.x2);
        backing=r;
        return;
    }
    CHECK(r.x1>=sim::rect.x1 && r.y1>=sim::rect.y1 && r.x2<=sim::rect.x2 && r.y2<=sim::rect.y2);
}
void Text(double x,double y,const std::string& str,double scale,int,int align) {
    sim::lines.insert(str);
    const auto& r=sim::rect;
    // Conservative text advance, not a game font measurement.
    const double width=18.*str.size()*scale;
    const double left=align==kAlignRight?x-width:align==kAlignCenter?x-width*.5:x;
    CHECK(left>=r.x1 && left+width<=r.x2 && y>=r.y1 && y<=r.y2);
    const int row=int(std::round((y-r.y1)*432./(r.x2-r.x1)));
    CHECK(left>=sim::ends[row]);
    sim::ends[row]=left+width;
}
}

#include "couch_trade.cpp"

namespace sim {
constexpr unsigned a=XINPUT_GAMEPAD_A,b=XINPUT_GAMEPAD_B,y=XINPUT_GAMEPAD_Y;
void Reset() {
    coop::couch_trade::Reset();
    coop::home::nativeOverlayHidden=false;
    coop::home::requireDecisionDraw=false;
    remote.clear();contents.clear();active={10};
    hit[0]=hit[1]=-4;
    p1={1,22,0};p2={2,22,18};vault={10,114,10};market={11,128,20};
    native=borrowed=brokenBag=badType=false;
    room=kRoomGame;wallet=450;coinGain=1;opens=last=reads=0;
    valueReads.clear();
    shop={};chest={};shop.height=6;
    chest.rows[0]={4,33,1};chest.rows[1]={23,7,0};chest.rows[8]={27,80,0};
    shop.rows[0]={23,40,9};shop.rows[1]={4,16,5};
    bag={{4,30},{23,14}};
    grid.clear();prices={{4,.5},{23,2}};
    gridWidth=unlocked=16;epoch=1;
    full=route=gems=crafted=false;buff=true;
    payout=eventCost=0;
    activeTool=-4;selectedSlot=3;
    writeCount=skipWrite=buys=sales=events=pinned=toolbar=0;
    coop::home::Config().dutch=0;
}
bool Key(int owner,unsigned key=0,float axis=0,bool connected=true) {
    couch_input::Pad pad;
    pad.connected=connected;
    pad.slot=coop::party::Owner(owner)-1;
    pad.down=pad.pressed=key;
    pad.y=axis;
    return Step(&p1,&p2,pad,owner);
}
void Paint(int owner,bool bottom=false) {
    lines.clear();icons=0;
    Draw(&p1,bottom,owner);
}
void Hold(int owner,int steps=60,bool press=true,int slot=-1) {
    couch_input::Pad p;
    p.connected=true;
    p.slot=slot<0?coop::party::Owner(owner)-1:slot;
    p.down=a;
    for(int tick=0;tick<steps;++tick) {
        p.pressed=tick==0 && press?a:0;
        CHECK(!Step(&p1,&p2,p,owner));
    }
}
}
int main() {
    using namespace sim;
    Reset();wallet=6;
    CHECK(Inspect(&p1,&vault,1) && Inspect(&p1,&market,2));
    auto flick=[](int owner,float x){
        couch_input::Pad p{};p.connected=true;p.rx=x;
        CHECK(!Step(&p1,&p2,p,owner));
    };
    flick(2,1);Paint(2);CHECK(icons==2);flick(2,0);
    flick(2,1);flick(2,1);Paint(2);CHECK(icons==1 && lines.count("5") && !lines.count("9"));
    Paint(1);CHECK(icons==2);
    flick(2,0);flick(2,1);Paint(2);CHECK(icons==1 && lines.count("9") && !lines.count("5"));
    wallet=100;Key(2,a);Paint(2);CHECK(icons==0 && !opens);
    flick(2,0);flick(2,1);Paint(2);CHECK(icons==2);
    bag.erase(23);flick(1,0);flick(1,1);Paint(1);CHECK(icons==1 && lines.count("33"));
    flick(1,0);flick(1,1);Paint(1);CHECK(icons==1 && lines.count("7"));
    brokenBag=true;Key(1,a);Paint(1);CHECK(icons==0 && lines.count("stock unavailable"));
    std::puts("PASS market affordability and vault pack filters, independent focus and live unknown stock");
    for(int owner:{1,2}) for(auto* target:{&vault,&market}) {
        Reset();
        auto& wall=hit[owner-1];
        wall=77;CHECK(!Inspect(&p1,target,owner));
        wall=target->id;CHECK(Inspect(&p1,target,owner));
        const int id=Bookmark(owner);Close(owner);
        wall=77;CHECK(!Resume(&p1,owner==1?&p1:&p2,owner,id));
        wall=-4;CHECK(Inspect(&p1,target,owner));
        wall=77;CHECK(!Key(owner,y) && !Active(owner) && !opens);
        wall=std::numeric_limits<double>::quiet_NaN();CHECK(!Inspect(&p1,target,owner));
    }
    for(int owner:{1,2}) for(auto* target:{&vault,&market}) {
        Reset();
        auto& actor=owner==1?p1:p2;
        const auto initial=actor.x;
        actor.x=target->x+42;stationGap=26;
        CHECK(Inspect(&p1,target,owner));
        stationGap=27;
        CHECK(!Key(owner,y) && !Active(owner) && !opens);
        actor.x=initial;
    }
    std::puts("PASS private trade at extended reach requires the native mask gap on opening and handoff");
    std::puts("PASS both owners recheck the path on vault and market open, resume and full menu handoff");
    Reset();
    CHECK(Supports(&vault) && Supports(&market) && !Supports(&bank) && !Supports(nullptr));
    CHECK(!Inspect(&p1,&bank,1) && !Inspect(&p1,&market,0) && !Inspect(nullptr,&market,1));
    CHECK(!Active(-1) && !Active(3) && !Key(-1,y));
    CHECK(Inspect(&p1,&vault,1) && Inspect(&p1,&market,2));
    Paint(1);
    CHECK(icons==2 && lines.count("coal") && lines.count("33") && lines.count("team pack 30") && !lines.count("80"));
    CHECK(lines.count("lb/rb store   hold y pauses   b back"));
    Paint(2);
    CHECK(icons==2 && lines.count("coins 450") && lines.count("9") && lines.count("40") && lines.count("team pack 14"));
    CHECK(lines.count("lb/rb sell   hold y pauses   b back"));
    std::puts("PASS exact station types, concurrent stock, hidden upgrade rows and wallet");
    CHECK(!Key(2,XINPUT_GAMEPAD_DPAD_DOWN));Paint(2);CHECK(lines.count("team pack 30"));
    CHECK(!Key(1,0,1) && !Key(1,0,1));Paint(1);CHECK(lines.count("team pack 14"));
    std::swap(chest.rows[1],chest.rows[3]); CHECK(!Key(1,a));Paint(1);CHECK(lines.count("team pack 14"));
    CHECK(!Key(2,b) && !Active(2) && Active(1) && opens==0);
    std::puts("PASS independent cursors, held stick debouncing and individual exit");
    for(int owner:{1,2}) {
        Reset();
        CHECK(Inspect(&p1,&vault,owner));Paint(owner);
        CHECK(lines.count("value 0.5 C") && valueReads==std::vector<int>{4});
        CHECK(!Key(owner,XINPUT_GAMEPAD_DPAD_DOWN));Paint(owner);
        CHECK(!lines.count("value 0.5 C") && valueReads==std::vector<int>({4,23}));
        CHECK(!Key(owner,XINPUT_GAMEPAD_DPAD_DOWN));Paint(owner);
        CHECK(!lines.count("value 0.5 C") && valueReads==std::vector<int>({4,23}));
        CHECK(!Key(owner,b) && Inspect(&p1,&market,owner));Paint(owner);
        CHECK(!lines.count("value 0.5 C") && lines.count("x1   9 coins   441 left") &&
              valueReads==std::vector<int>({4,23}) && !opens && wallet==450);
    }
    std::puts("PASS both vault cursors show only the selected item's readable native value, while Market uses its offer price");
    Reset();CHECK(Inspect(&p1,&market,1));
    wallet=23;shop.rows[0]={4,11,25};bag[4]=27;
    for(int i=0;i<15;++i) CHECK(!Key(1));
    Paint(1);CHECK(lines.count("11") && lines.count("coins 23") && lines.count("25") && lines.count("team pack 27"));
    shop.rows[0]={-4,0,25};CHECK(!Key(1,a));Paint(1);
    CHECK(!lines.count("25") && !lines.count("11") && icons==1 && opens==0 && wallet==23 && bag[4]==27);
    std::puts("PASS automatic reprice, sellout and manual refresh without any payment");
    Reset();CHECK(Inspect(&p1,&market,2));
    shop.rows[0].resize(2);CHECK(!Key(2,a));Paint(2);
    CHECK(!icons && lines.count("stock unavailable") && !lines.count("40"));
    shop.rows[0]={4,22,15};CHECK(!Key(2,a));Paint(2);CHECK(icons==2 && lines.count("22"));
    badType=true;CHECK(!Key(2,a));Paint(2);CHECK(!icons);
    badType=false;shop.height=5;CHECK(!Key(2,a));Paint(2);CHECK(!icons);
    shop.height=9;shop.capacity=7;CHECK(!Key(2,a));Paint(2);CHECK(!icons);
    std::puts("PASS bounded reads, stale stock removal and recovery from malformed geometry");
    for(double bad:{-1.,1.5,65536.,std::numeric_limits<double>::quiet_NaN()}) {
        Reset();chest.rows[0][0]=bad;
        CHECK(Inspect(&p1,&vault,1));Paint(1);CHECK(!icons && lines.count("stock unavailable"));
    }
    Reset();shop.rows[0][1]=1.25;CHECK(Inspect(&p1,&market,2));Paint(2);CHECK(!icons);
    shop.rows[0]={23,40,-1};wallet=std::numeric_limits<double>::infinity();brokenBag=true;
    CHECK(!Key(2,a));Paint(2);CHECK(lines.count("team pack -") && lines.count("coins -") && !lines.count("9"));
    std::puts("PASS malformed item, stock, price, pack and wallet data never become fabricated values");
    for(int reason=0;reason<8;++reason) {
        Reset();CHECK(Inspect(&p1,&market,2));
        if(reason==0) market.kind=125;
        if(reason==1) market.asleep=true;
        if(reason==2) market.id=81;
        if(reason==3) market.x+=1;
        if(reason==4) p2.x=100;
        if(reason==5) room=0;
        if(reason==6) borrowed=true;
        CHECK(!Key(2,y,0,reason!=7) && !Active(2) && !opens);
    }
    std::puts("PASS stale target, lost range, room change, borrowed controls and disconnect close safely");
    Reset();CHECK(Inspect(&p1,&vault,1) && Inspect(&p1,&vault,2));
    CHECK(!Key(2,a|y) && !Key(1,y|couch_input::kLT) && opens==0);
    CHECK(Key(2,y) && !Active(2) && opens==1 && last==10);
    CHECK(!Key(1,y) && !Key(2,y) && opens==1);
    Reset();badType=true;CHECK(Inspect(&p1,&market,1) && Key(1,y) && opens==1 && last==11);
    std::puts("PASS clean Y dispatches one original event, including unsupported stock, with no second handoff");
    Reset();CHECK(Bookmark(1)<0 && Inspect(&p1,&market,2));
    CHECK(!Key(2,XINPUT_GAMEPAD_DPAD_DOWN));const int id=Bookmark(2);Close(2);
    std::swap(shop.rows[3],shop.rows[1]);shop.rows[3][2]=57;wallet=120;
    CHECK(Resume(&p1,&p2,2,id));Paint(2);
    CHECK(lines.count("team pack 30") && lines.count("57") && lines.count("coins 120"));
    Close(2);CHECK(!Resume(&p1,&p2,2,id));
    CHECK(Inspect(&p1,&market,2) && Bookmark(2)==id);Close(2);market.x+=1;
    CHECK(!Resume(&p1,&p2,2,id) && !Active(2) && !opens);
    std::puts("PASS one-use bookmark rechecks identity, position and stock before recovering a moved selection");
    constexpr unsigned x=XINPUT_GAMEPAD_X,right=XINPUT_GAMEPAD_DPAD_RIGHT,left=XINPUT_GAMEPAD_DPAD_LEFT;
    Reset();wallet=30;CHECK(Inspect(&p1,&market,1) && Inspect(&p1,&market,2));
    CHECK(!Key(1,x));Paint(1);CHECK(lines.count("x3   27 coins   3 left"));
    CHECK(lines.count("l/r qty  x 1  hold a buy"));
    Paint(2);CHECK(lines.count("x1   9 coins   21 left"));
    CHECK(!Key(1,right));Paint(1);CHECK(lines.count("x4   36 coins   6 short"));
    CHECK(!Key(1,left));Paint(1);CHECK(lines.count("x3   27 coins   3 left"));
    shop.rows[0]={23,2,20};wallet=17;
    CHECK(!Key(1,a));Paint(1);CHECK(lines.count("x2   40 coins   23 short"));
    CHECK(!Key(1,x));Paint(1);CHECK(lines.count("x1   20 coins   3 short"));
    CHECK(wallet==17 && shop.rows[0][1]==2 && !opens);
    shop.rows[0]={23,5,9007199254740991.};CHECK(!Key(1,right));Paint(1);
    CHECK(lines.count("price unavailable"));
    shop.rows[0]={4,1,7};CHECK(!Key(1,a));Paint(1);CHECK(lines.count("x1   7 coins   10 left"));
    std::puts("PASS separate market estimates, maximum, shortfall, repricing, stock limits and exact integer guard");
    Reset();CHECK(Inspect(&p1,&vault,1) && Inspect(&p1,&vault,2));
    for(int i=20;i<27;++i) {
        active.push_back(i);remote[i]={i,114,double(192*(i-20))};
        contents[i].rows[0]={4,2,0};
    }
    CHECK(!Key(2,x)); Paint(2);
    CHECK(lines.count("active vaults") && lines.count("47") && lines.count("island a1   here") && lines.count("1/2"));
    CHECK(!Key(2,XINPUT_GAMEPAD_RIGHT_SHOULDER));Paint(2);CHECK(lines.count("island g1") && lines.count("2/2"));
    CHECK(!Key(2,y|x) && !opens);Paint(1);CHECK(lines.count("team pack 30") && !lines.count("active vaults"));
    active={10,20};contents[20].rows[0][1]=8;
    CHECK(!Key(2,a));Paint(2);CHECK(lines.count("41") && lines.count("1/1"));
    CHECK(!Key(2,b) && Active(2));Paint(2);CHECK(lines.count("team pack 30"));
    CHECK(!Key(2,x));
    contents[20].rows[0][1]=100;
    for(int tick=0;tick<90;++tick) CHECK(!Key(2));
    Paint(2);CHECK(lines.count("133") && !lines.count("41"));
    CHECK(!Key(2,x) && Active(2));
    CHECK(!Key(2,x) && Key(2,y) && opens==1 && last==10 && !Active(2));
    Reset();CHECK(Inspect(&p1,&vault,1) && !Key(1,x));hit[0]=77;
    CHECK(!Key(1,y) && !opens && !Active(1));
    {coop::party::Scope select(3);
     Reset();CHECK(Inspect(&p1,&vault,2) && !Key(2,x) && !Key(2,y) && !opens);
     CHECK(!Key(2,b) && Active(2) && !Key(2,b) && !Active(2));}
    std::puts("PASS read-only active vault lookup, island labels, paging and local-only full menu handoff");
    for(int error=0;error<7;++error) {
        Reset();active.push_back(20);remote[20]={20,114,200.};contents[20].rows[0]={4,2,0};
        CHECK(Inspect(&p1,&vault,1));CHECK(!Key(1,x));Paint(1);CHECK(lines.count("35"));
        if(error==0) remote[20].asleep=true;
        if(error==1) active.push_back(10);
        if(error==2) contents[20].rows[3].resize(1);
        if(error==3) remote[20].kind=128;
        if(error==4) active.resize(100);
        if(error==5) contents[20].rows[0][1]=9007199254740991.;
        if(error==6) active={20};
        CHECK(!Key(1,a));Paint(1);
        CHECK(lines.count("scan unavailable") && !lines.count("35") && !opens);
        CHECK(Bookmark(1)==10);coop::couch_trade::Reset();
        CHECK(!Active(1) && !Resume(&p1,&p1,1,10));
    }
    std::puts("PASS invalid vault scans suppress partial results and teardown discards all local selections");
    Reset();shop.capacity=shop.height=chest.capacity=9;
    wallet=9007199254740991.;shop.rows[8]={27,9007199254740991.,9007199254740991.};
    CHECK(Inspect(&p1,&market,1) && Inspect(&p1,&vault,2));
    for(auto width:{960.,1280.,1920.,3440.}) for(bool split:{false,true}) for(int lang:{0,1}) {
        w=width;h=width==3440.?1440.:width*9/16;
        coop::home::Config().dutch=lang;
        Paint(1,split);CHECK(icons==3);const auto r=rect;
        Paint(2,split);CHECK(icons==3);
        CHECK(split?r.y2<=rect.y1:r.x2<=rect.x1);
    }
    std::puts("PASS nine-row tables, long labels, large values, shared and split layout bounds");
    constexpr unsigned swap=XINPUT_GAMEPAD_RIGHT_SHOULDER;
    for(int seat=1;seat<=4;++seat) {
        coop::party::Scope select(seat);
        const int lane=coop::party::Lane(seat);
        Reset();chest.rows[0][2]=4;activeTool=4;
        CHECK(Inspect(&p1,&vault,lane));
        CHECK(!Key(lane,left));
        Hold(lane,59);Paint(lane,true);
        CHECK(!writeCount && lines.count("hold a   take x33"));
        Hold(lane,90,false);
        CHECK(bag[4]==63 && chest.rows[0][0]==-4 && chest.rows[0][1]==0 && chest.rows[0][2]==4);
        CHECK(!Key(lane,swap));Paint(lane);
        CHECK(lines.count("p"+std::to_string(seat)+" store"));
        CHECK(!Key(lane,right));Hold(lane);
        CHECK(bag[4]==61 && chest.rows[0][0]==4 && chest.rows[0][1]==2 && chest.rows[0][2]==4);
        CHECK(selectedSlot==3 && !Key(lane,x));Hold(lane);
        CHECK(!bag.count(4) && grid[0][0]==-4 && grid[0][1]==0 && chest.rows[0][1]==63);
        CHECK(toolbar==3 && pinned==3 && !opens && selectedSlot==0);
    }
    std::puts("PASS all four controllers can withdraw, deposit and move full or partial stacks without a shared menu");
    Reset();bag={{27,4}};
    chest.rows[2][2]=4;chest.rows[4][2]=27;
    CHECK(Inspect(&p1,&vault,2) && !Key(2,swap));
    Hold(2);
    CHECK(chest.rows[2][0]==-4 && chest.rows[3][0]==-4 && chest.rows[4][0]==27 &&
          chest.rows[4][1]==1 && chest.rows[4][2]==27 && bag.at(27)==3);
    Reset();bag={{27,4}};
    for(int i=2;i<6;++i) chest.rows[i][2]=23;
    CHECK(Inspect(&p1,&vault,2) && !Key(2,swap));
    Hold(2);CHECK(!writeCount && bag.at(27)==4 && chest.rows[8][1]==80);
    Reset();bag={{27,4}};unlocked=1;
    CHECK(Inspect(&p1,&vault,1));Hold(1);
    CHECK(!writeCount && chest.rows[0][1]==33 && !bag.count(4));
    unlocked=2;Hold(1);
    CHECK(bag.at(4)==1 && grid[1][0]==4 && chest.rows[0][1]==32);
    Reset();chest.rows[0]={4,0,4};CHECK(Inspect(&p1,&vault,1) && !Key(1,swap));
    Hold(1);
    CHECK(bag.at(4)==29 && chest.rows[0][1]==1 && chest.rows[0][2]==4);
    std::puts("PASS reserved Vault destinations, hidden upgrades and physical pack capacity");
    for(int seat=1;seat<=4;++seat) {
        coop::party::Scope select(seat);
        const int lane=coop::party::Lane(seat);
        Reset();wallet=29.75;
        CHECK(Inspect(&p1,&market,lane) && !Key(lane,x));Paint(lane);
        CHECK(lines.count("x3   27 coins   2.75 left"));
        Hold(lane);
        CHECK(wallet==2.75 && buys==1 && events==1 && eventCost==27 && shop.rows[0][1]==37 && bag[23]==17);
        Hold(lane,100,false);Hold(lane);
        CHECK(buys==1 && events==1 && wallet==2.75 && !opens);
        CHECK(!Key(lane,swap) && !Key(lane,x));Paint(lane,true);
        CHECK(lines.count("x30   27 coins est."));
        Hold(lane);
        CHECK(sales==1 && wallet==2.75 && !bag.count(4) && payout==27 && shop.rows[1][1]==16);
        CHECK(!opens && toolbar==1 && pinned==1);
    }
    Reset();gems=crafted=true;bag={{23,3},{32,7}};prices[32]=10;
    CHECK(Inspect(&p1,&market,2) && !Key(2,swap) && !Key(2,x));Paint(2);
    CHECK(lines.count("x3   14 coins est."));
    Hold(2,59);buff=false;Hold(2,1,false);Paint(2);
    CHECK(!sales && lines.count("x3   8 coins est."));
    Hold(2);CHECK(sales==1 && payout==8);
    CHECK(!Key(2,x));Paint(2);CHECK(lines.count("x7   84 coins est."));
    Hold(2);CHECK(sales==2 && payout==92);
    Reset();buff=false;bag={{1,560}};prices[1]=1;coinGain=4.125;
    CHECK(Inspect(&p1,&market,2) && !Key(2,swap) && !Key(2,right));Paint(2);
    CHECK(lines.count("for 1") && lines.count("4.125") && lines.count("x2   8.25 coins est."));
    Hold(2,59);coinGain=3.5;Hold(2,1,false);Paint(2);
    CHECK(!sales && lines.count("x2   7 coins est."));
    coinGain=4.125;for(int tick=0;tick<15;++tick) CHECK(!Key(2));
    Hold(2);CHECK(sales==1 && payout==2 && wallet==450 && bag.at(1)==558);
    // Level 65 live regression. The native script treats Stone as a
    // positive ItemGet(7), even though its raw table field is empty.
    Reset();buff=false;crafted=true;bag={{1,560}};prices[1]=1;coinGain=2.75;wallet=2232.25;
    CHECK(Inspect(&p1,&market,2) && !Key(2,swap) && !Key(2,right));Paint(2);
    CHECK(lines.count("x2   8.25 coins est."));
    Hold(2);CHECK(sales==1 && payout==3 && wallet==2232.25 && wallet+payout*coinGain==2240.5);
    wallet+=payout*coinGain;payout=0;
    for(int count=1;count<10;++count) CHECK(!Key(2,right));
    Paint(2);CHECK(lines.count("x10   35.75 coins est."));
    Hold(2);CHECK(sales==2 && payout==13 && wallet==2240.5 && wallet+payout*coinGain==2276.25);
    Reset();buff=false;crafted=true;coinGain=2.75;wallet=2276.25;
    bag={{16,2},{77,10}};prices[16]=5;prices[77]=10;
    CHECK(Inspect(&p1,&market,2) && !Key(2,swap) && !Key(2,x));Paint(2);
    CHECK(lines.count("x2   35.75 coins est."));
    Hold(2);CHECK(payout==13 && wallet+payout*coinGain==2312);
    wallet=2334;payout=0;
    CHECK(!Key(2,x));Paint(2);CHECK(lines.count("x10   343.75 coins est."));
    Hold(2);CHECK(payout==125 && wallet+payout*coinGain==2677.75);
    Reset();buff=false;coinGain=4.125;
    CHECK(Inspect(&p1,&market,1) && !Key(1,swap) && !Key(1,right) && !Key(1,right));Paint(1);
    CHECK(lines.count("x3   8.25 coins est.")); // ceil(0.5 * 3) * 4.125
    coinGain=std::numeric_limits<double>::quiet_NaN();for(int tick=0;tick<15;++tick) CHECK(!Key(1));Paint(1);
    CHECK(lines.count("x3   2 coin drops") && !lines.count("x3   8.25 coins est."));
    std::puts("PASS all seats use one market charge, native buy event and native sale payout with live skill and buff quotes");
    Reset();route=true;full=true;
    CHECK(Inspect(&p1,&market,2));Hold(2);
    CHECK(!writeCount && !buys && wallet==450 && shop.rows[0][1]==40);
    full=false;Hold(2);
    CHECK(buys==1 && events==1 && wallet==441 && chest.rows[1][1]==8 && bag[23]==14);
    std::puts("PASS native capacity veto and automatic storage routing never trigger a second award");
    Reset();shop.rows[0][1]=1;wallet=9;
    for(int seat=1;seat<=4;++seat) {
        coop::party::Scope select(seat);
        const int lane=coop::party::Lane(seat);
        CHECK(Inspect(&p1,&market,lane));Hold(lane,59);
    }
    for(int seat:{3,4,2,1}) {
        coop::party::Scope select(seat);
        const int lane=coop::party::Lane(seat);
        Hold(lane,1,false);Paint(lane,true);
        CHECK(lines.count(seat==3?"bought x1":"stock changed   check again"));
        Close(lane);
    }
    CHECK(buys==1 && events==1 && wallet==0 && shop.rows[0][1]==0 && bag[23]==15);
    // Alternate seats and storage directions in one long session. The
    // unselected stack, other tabs and price must survive every order.
    unsigned seed=6160665u;
    Reset();bag={{4,30}};chest.rows[0][2]=4;
    for(int tick=0;tick<256;++tick) {
        seed=1664525u*seed+1013904223u;
        const int seat=1+int(seed>>30);
        coop::party::Scope select(seat);
        const int lane=coop::party::Lane(seat);
        CHECK(Inspect(&p1,&vault,lane));
        const int old=bag.count(4)?bag.at(4):0;
        const bool storing=old && (old==63 || bool(seed&0x8000));
        if(storing) CHECK(!Key(lane,swap));
        const int quantity=1+int((seed>>16)%unsigned(storing?old:63-old));
        for(int i=1;i<quantity;++i) CHECK(!Key(lane,right));
        Hold(lane);
        const int now=bag.count(4)?bag.at(4):0;
        CHECK(now==old+(storing?-quantity:quantity) && now+chest.rows[0][1]==63 &&
              chest.rows[0][2]==4 && chest.rows[1][1]==7 && wallet==450);
        Close(lane);
    }
    // Two different stations are competing for the last team item.
    Reset();bag={{4,1}};
    CHECK(Inspect(&p1,&market,1) && Inspect(&p1,&vault,2) && !Key(1,swap) && !Key(2,swap));
    Hold(1,59);Hold(2,59);Hold(2,1,false);Hold(1,1,false);
    CHECK(chest.rows[0][1]==34 && !sales && bag.empty());
    std::puts("PASS four simultaneous confirmations can spend the final stock and wallet only once");
    for(int reason=0;reason<14;++reason) {
        Reset();
        CHECK(Inspect(&p1,&market,2));Hold(2,59);
        switch(reason) {
        case 0: ++epoch;break;
        case 1: Hold(2,1,false,3);break;
        case 2: CHECK(!Key(2));break;
        case 3: CHECK(!Key(2,a|x));break;
        case 4: shop.rows[0][2]=10;break;
        case 5: shop.rows[0][1]=39;break;
        case 6: wallet=8;break;
        case 7: bag[23]++;break;
        case 8: native=true;break;
        case 9: hit[1]=77;break;
        case 10: CHECK(!Key(2,0,0,false));break;
        case 11: CHECK(!Key(2,b));break;
        case 12: ++coop::party::roster[2].generation;break;
        case 13: coop::home::nativeOverlayHidden=true;break;
        }
        Hold(2,65,false);CHECK(!writeCount && !buys && !events && !opens);
    }
    for(int omit=0;omit<=2;++omit) {
        Reset();CHECK(Inspect(&p1,&market,2));
        coop::home::requireDecisionDraw=true;
        Paint(2);
        for(int tick=0;tick<60;++tick) {
            coop::home::BeginDecisionFrame();
            Hold(2,1,tick==0);
            if(tick==0) CHECK(coop::home::decisions[1].action=="buy x1 brick 9 coins");
            if(omit!=1 || tick!=58) Paint(2);
            if(omit!=2 || tick!=58) coop::home::decisions[1].shownAt=GetTickCount64();
        }
        CHECK(buys==int(!omit));
    }
    std::puts("PASS focus, pad, release, chord, price, count, funds, pack, menu, stale draws and covered panels cancel holds");
    for(int kind=0;kind<4;++kind) for(int fail=1;fail<=(kind>=2?2:4)+(kind%2);++fail) {
        Reset();skipWrite=fail;
        bag={{27,1}};chest.rows[0][1]=1;activeTool=27;
        CHECK(Inspect(&p1,kind>=2?&market:&vault,2));
        if(kind%2) CHECK(!Key(2,swap));
        const auto initial=bag;
        const auto v=chest.rows,m=shop.rows;
        Hold(2);
        CHECK(writeCount>0 && !buys && !events && !sales && !toolbar && !pinned);
        CHECK(wallet==450 && initial==bag && v==chest.rows && m==shop.rows && selectedSlot==3);
    }
    std::puts("PASS failure of any changed cell rolls back both sides before irreversible effects");
    Reset();bag.clear();gridWidth=unlocked=32;
    for(int item=0;item<25;++item) bag[item]=1;
    CHECK(Inspect(&p1,&market,1) && !Key(1,swap));
    for(int step=1;step<=3;++step) {
        for(int lang=0;lang<2;++lang) {
            coop::home::Config().dutch=lang;
            Paint(1,true);
            CHECK(icons==(step<3?9:7) && lines.count("lt rt  "+std::to_string(step)+"/3"));
        }
        if(step<3) CHECK(!Key(1,couch_input::kRT));
    }
    CHECK(!Key(1,couch_input::kLT));Paint(1);CHECK(lines.count("lt rt  2/3"));
    std::puts("PASS English and Dutch long pack paging stays inside the same split panel");
    for(int reason=0;reason<6;++reason) {
        Reset();
        if(reason==0) chest.rows[0][2]=-1;
        if(reason==1) chest.rows[0][0]=501;
        if(reason==2) prices[4]=0;
        if(reason==3) unlocked=17;
        if(reason==4) bag[4]=1000000000;
        if(reason==5) {EnsureGrid();grid[0][1]=29;}
        CHECK(Inspect(&p1,reason==2?&market:&vault,2));
        if(reason==2) CHECK(!Key(2,swap));
        Hold(2);CHECK(!writeCount && !sales);
    }
    std::puts("PASS malformed reservations, metadata, sale prices, capacities, overflow and pack discrepancies block writes");
    Reset();CHECK(Inspect(&p1,&market,2) && !Key(2,swap) && !Key(2,XINPUT_GAMEPAD_DPAD_DOWN));
    Hold(2,59);const int rememberedId=Bookmark(2);Close(2);
    CHECK(Resume(&p1,&p2,2,rememberedId));Hold(2,65,false);Paint(2);
    CHECK(lines.count("p2 sell") && lines.count("team pack 14") && !writeCount && !sales);
    std::puts("PASS interrupted sale returns to the pack selection without restoring its hold");
    return 0;
}
