// Synthetic instances and bounded YYC arrays. No write APIs, hooks or game.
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
    std::vector<std::vector<double>> rows=std::vector<std::vector<double>>(9,{-4,0,0});
};
CInstance p1{1,22,0},p2{2,22,18},vault{10,114,10},market{11,128,20},bank{12,125,2};
Table chest,shop;
std::map<int,CInstance> remote;
std::map<int,Table> contents;
std::vector<int> active;
int room=kRoomGame,opens=0,last=0,reads=0,icons=0;
double wallet=450;
bool native=false,borrowed=false,brokenBag=false,badType=false;
std::map<int,int> bag;
std::set<std::string> lines;
std::vector<int> valueReads;
double w=1280,h=720;
coop::gui::Rect rect{};
std::map<int,double> ends;
}

namespace coop::puppet {
yyc::CInstance* Instance(net::PeerId id) {CHECK(id==couch::kPeer);return &sim::p2;}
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
    CHECK(first==&sim::p1 && args.size() && *args.begin()==114);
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
    if(id!=11) CHECK(col<2);
    ++sim::reads;
    *out=Real(t.rows[row][col]);
    return true;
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
}
namespace coop::home {
Settings& Config() {static Settings s;return s;}
int Color(int) {return 1;}
}
namespace coop::couch_items {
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
    remote.clear();contents.clear();active={10};
    hit[0]=hit[1]=-4;
    p1={1,22,0};p2={2,22,18};vault={10,114,10};market={11,128,20};
    native=borrowed=brokenBag=badType=false;
    room=kRoomGame;wallet=450;opens=last=reads=0;
    valueReads.clear();
    shop={};chest={};shop.height=6;
    chest.rows[0]={4,33,1};chest.rows[1]={23,7,0};chest.rows[8]={27,80,0};
    shop.rows[0]={23,40,9};shop.rows[1]={4,16,5};
    bag={{4,30},{23,14}};
    coop::home::Config().dutch=0;
}
bool Key(int owner,unsigned key=0,float axis=0,bool connected=true) {
    couch_input::Pad pad;
    pad.connected=connected;
    pad.down=pad.pressed=key;
    pad.y=axis;
    return Step(&p1,&p2,pad,owner);
}
void Paint(int owner,bool bottom=false) {
    lines.clear();icons=0;
    Draw(&p1,bottom,owner);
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
    CHECK(lines.count("hold y   transfers pause all"));
    Paint(2);
    CHECK(icons==2 && lines.count("coins 450") && lines.count("9") && lines.count("40") && lines.count("team pack 14"));
    CHECK(lines.count("hold y   trade pauses all"));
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
    CHECK(lines.count("l/r qty   x 1   a refresh   b back"));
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
    CHECK(!Key(2,y) && !opens);Paint(1);CHECK(lines.count("team pack 30") && !lines.count("active vaults"));
    active={10,20};contents[20].rows[0][1]=8;
    CHECK(!Key(2,a));Paint(2);CHECK(lines.count("41") && lines.count("1/1"));
    CHECK(!Key(2,b) && Active(2));Paint(2);CHECK(lines.count("team pack 30"));
    CHECK(!Key(2,x));
    contents[20].rows[0][1]=100;
    for(int tick=0;tick<90;++tick) CHECK(!Key(2));
    Paint(2);CHECK(lines.count("133") && !lines.count("41"));
    CHECK(!Key(2,x) && Active(2));
    std::puts("PASS read-only active vault lookup, island labels, paging, independent input and no remote menu");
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
    return 0;
}
