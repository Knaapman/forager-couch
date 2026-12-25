// Production placement routing and backpack reconciliation against synthetic
// cursors. No game DLL, native code addresses, hook library or physical pads.
#include "yyc.h"
#include <intrin.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <map>
#include <array>
#include <limits>

#define CHECK(expr) do { if(!(expr)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr); std::exit(1); } } while(false)
namespace sim {
int view=0;
std::map<uint32_t,int> tags;
void* caller=nullptr;
}
namespace yyc {
struct CInstance {int id,object,x,y;bool live=true;};
template<> void* At<void*>(uint32_t address){ return &sim::tags[address]; }
template<> const int* At<const int*>(uint32_t address){
    CHECK(address==0x01b8e118);return &sim::view;
}
template<> ScriptFn At<ScriptFn>(uint32_t address);
}
// Only the synthetic call-site tag changes. Never inspect a real stack.
#define _ReturnAddress() sim::caller
#include "couch_place.cpp"
#include "couch_compass.h"
#undef _ReturnAddress
#include "couch_bag.cpp"
namespace yyc { RValue* GlobalVar(int){CHECK(false);return nullptr;} }
namespace coop::couch_skills {
bool Purchase(yyc::CInstance*,int,int) {CHECK(false);return false;}
}

// Host meals use these accessors in the bag translation unit. None
// should run when exercising building or stock reconciliation.
// These paths are exclusive to the sigil card, never placement.
namespace coop::couch {
bool P1Down(){CHECK(false);return false;}
bool Active(){CHECK(false);return false;}
}
namespace couch_input { unsigned FocusEpoch(){CHECK(false);return 0;} }
#ifdef COUCH_FOUR
// A placement must never enter the guest consumable path.
namespace couch_input { bool SharedMenu(){CHECK(false);return false;} }
namespace coop::couch_items { bool NativeUI(yyc::CInstance*){CHECK(false);return false;} }
#endif
namespace yyc {
RValue String(const char*){CHECK(false);return {};}
BuiltinFn BuiltinAddress(const char*){CHECK(false);return nullptr;}
}

namespace sim {
using namespace yyc;
using Exists=bool(__cdecl*)(CInstance*,CInstance*,int);
struct Hooks {
    Exists exists=nullptr;
    EventFn step=nullptr,draw=nullptr;
    ScriptFn down=nullptr,pressed=nullptr,interact=nullptr;
    int registered=0;
} hooks;
CInstance first{11,22,360,600},second{12,22,450,620},third{13,22,500,700},fourth{14,22,520,720};
CInstance p3{34,282,500,700},p4{35,282,520,720};
CInstance p1{31,282,360,608},p2{32,282,448,624},native{33,282,560,500};
constexpr int structure1=6,structure2=13,wood=2,stone=7;
constexpr unsigned a=XINPUT_GAMEPAD_A,b=XINPUT_GAMEPAD_B;
int room=kRoomGame,woodCount=12,stoneCount=9,depth=0,dirty=0,estimates=0;
int snapshots=0,originalInputs=0,destroyed=0,timerWrites=0,ordinarySteps=0;
int drawn[5]{},placed[4]{},direction[4]{},timerOwner[4]{};
unsigned held[4]{};
bool nested=false,rejectTile=false,skipInput=false,gridValid=true,removeHost=false;
bool invalidTimer=false,customEstimate=false,drawingCompass=false;
double estimate=0,timer=0,width=1280,height=720,moreTimers[2]{};
std::string text;
coop::gui::Rect rect{};

int seat(int owner) {
#ifdef COUCH_FOUR
    return coop::party::Owner(owner);
#else
    return owner;
#endif
}
void pad(int owner,unsigned buttons=0,float x=0,float y=0,bool connected=true) {
    auto& previous=held[seat(owner)-1];
    couch_input::Pad report{};
    report.connected=connected;report.slot=owner-1;report.x=x;report.y=y;
    report.down=buttons;report.pressed=buttons&~previous;report.released=previous&~buttons;
    previous=buttons;
    coop::couch_place::Step(report,owner);
}
void begin(int owner) {
    auto& cursor=owner==1?p1:seat(owner)==2?p2:seat(owner)==3?p3:p4;
    cursor.live=true;
    cursor.object=282;
    held[seat(owner)-1]=0;
    coop::couch_place::Begin(&first,cursor.id,owner==1?structure1:structure2,owner);
}
double ask(ScriptFn fn,CInstance* cursor,int key=0) {
    auto arg=Real(key);RValue* args[]={&arg};
    RValue result{};
    CHECK(fn(cursor,&first,&result,key?1:0,key?args:nullptr)==&result);
    return ToReal(result);
}
double __cdecl cost(int structure) {
    CHECK(structure==structure1 || structure==structure2);
    return woodCount>=3 && stoneCount>=(structure==structure2?2:1)?1.:0.;
}
RValue* __cdecl afford(CInstance* self,CInstance* other,RValue* r,int n,RValue** args) {
    CHECK(self==&first && other==self && self->live && n==1 && room==kRoomGame);
    const int structure=int(args[0]->real);++estimates;
    CHECK(structure==structure1 || structure==structure2);
    *r=Real(customEstimate?estimate:cost(structure));
    return r;
}
RValue* __cdecl ordinary(CInstance*,CInstance*,RValue* r,int,RValue**) {
    ++originalInputs;*r=Real(42);return r;
}
bool __cdecl ordinaryExists(CInstance*,CInstance*,int){return true;}
void __cdecl ordinaryDraw(CInstance* cursor,CInstance*) {
    CHECK(cursor==&native || cursor==&p1 || cursor==&p2 || cursor==&p3 || cursor==&p4);
    ++drawn[cursor->id-31];
}
void __cdecl ordinaryStep(CInstance* cursor,CInstance*) {
    using namespace coop::couch_place;
    CHECK(cursor->live);
    if(cursor==&native) {
        ++ordinarySteps;
        CHECK(ask(hooks.down,cursor,1)==42 && ask(hooks.pressed,cursor)==42 &&
              ask(hooks.interact,cursor)==42 && !TimerOwner(cursor));
        return;
    }
    CHECK(cursor==&p1 || cursor==&p2 || cursor==&p3 || cursor==&p4);
    const int i=cursor==&p1?0:cursor==&p2?1:cursor==&p3?2:3;
#ifdef COUCH_FOUR
    CHECK(!i || coop::party::Seat()==i+1);
#endif
    ++depth;CHECK(depth<=2);
    timerOwner[i]=TimerOwner(cursor);
    CHECK(!TimerOwner(&first) && !TimerOwner(i?&p1:&p2));
    // Scripts running as another instance in the same event stay native.
    CHECK(ask(hooks.down,&first,1)==42 && ask(hooks.pressed,&first)==42 &&
          ask(hooks.interact,&first)==42);
    if(nested && cursor==&p1) hooks.step(&p2,&first);
    if(nested && cursor==&p3) hooks.step(&p4,&first);
    CHECK(timerOwner[i]==TimerOwner(cursor));
    CHECK(ask(hooks.pressed,cursor,3)==0 && ask(hooks.down,cursor)==0 &&
          ask(hooks.down,cursor,5)==0);
    direction[i]=0;
    for(int key=1;key<=4;++key) {
        if(ask(hooks.down,cursor,key)==1) {
            CHECK(!direction[i]);direction[i]=key;
        }
    }
    if(direction[i]==1) cursor->y-=16;
    if(direction[i]==2) cursor->x+=16;
    if(direction[i]==3) cursor->y+=16;
    if(direction[i]==4) cursor->x-=16;
    if(!skipInput) {
        const auto attempt=ask(hooks.interact,cursor);
        CHECK(attempt==0 || attempt==1);
        CHECK(!ask(hooks.interact,cursor)); // a script can query twice
        if(attempt && !rejectTile) {
            CHECK(cost(i?structure2:structure1)==1);
            woodCount-=3;stoneCount-=i?2:1;++placed[i];
        }
    }
    if(removeHost) first.live=false;
    --depth;
}
}
// Fake registration table. Store C++ function pointers locally and provide
// fake originals. No MinHook code is linked or executed by this fixture.
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID detour,LPVOID* original) {
    using namespace sim;
    auto bind=[&](auto& location,auto fn) {
        CHECK(!location && detour && original);
        location=reinterpret_cast<decltype(fn)>(detour);
        *original=reinterpret_cast<void*>(fn);
        ++hooks.registered;
    };
    if(target==At<void*>(0x016ec160)) bind(hooks.exists,&ordinaryExists);
    else if(target==At<void*>(0x010077f0)) bind(hooks.draw,&ordinaryDraw);
    else if(target==At<void*>(0x00fff910)) bind(hooks.step,&ordinaryStep);
    else if(target==At<void*>(0x004da820)) bind(hooks.down,&ordinary);
    else if(target==At<void*>(0x004dada0)) bind(hooks.pressed,&ordinary);
    else if(target==At<void*>(0x004e3240)) bind(hooks.interact,&ordinary);
    else CHECK(false);
    return MH_OK;
}
namespace yyc {
using namespace sim;
template<> ScriptFn At<ScriptFn>(uint32_t address) {
    CHECK(address==0x00840ea0);return &afford;
}
RValue Real(double x){RValue out{};out.real=x;return out;}
double ToReal(const RValue& r){return r.real;}
bool IsNumber(const RValue& r){return r.kind==kReal;}
void Free(RValue*){}
std::string ToString(const RValue&){CHECK(false);return {};}
RValue ArrayElement(RValue*,int){CHECK(false);return {};}
bool CallBuiltin(const char*,CInstance*,int,RValue*,RValue*){CHECK(false);return false;}
bool IsDeactivated(const CInstance*){CHECK(false);return false;}
CInstance* FindInstance(int id) {
    for(auto* p:{&first,&second,&third,&fourth,&p1,&p2,&p3,&p4,&native}) if(p->live && p->id==id)return p;
    return nullptr;
}
double GetBuiltinReal(CInstance* obj,uint32_t key) {
    CHECK(obj && obj->live);
    if(key==va::YYVar_object_index) return obj->object;
    if(key==va::YYVar_id) return obj->id;
    if(key==va::YYVar_x) return obj->x;
    if(key==va::YYVar_y) return obj->y;
    CHECK(key==va::YYVar_room);return room;
}
bool GetVar(int id,int key,RValue* r) {
    CHECK(FindInstance(id));
    if((id==third.id || id==fourth.id) && key==0x7c) {
        *r=Real(moreTimers[id-third.id]);return true;
    }
    if(id==second.id && key==0x7c) {
        *r=Real(timer);if(invalidTimer)r->kind=kUndefined;return true;
    }
    CHECK(id==first.id && key==0x5a4);
    ++snapshots;*r=Real(17);return gridValid;
}
void SetVar(int id,int key,RValue* r) {
    if(id==third.id || id==fourth.id) {
        CHECK(key==0x7c && r->real>=0);
        moreTimers[id-third.id]=r->real;
        return;
    }
    CHECK(id==second.id && key==0x7c && r->real>=0);timer=r->real;++timerWrites;
}
double CallReal(CInstance* self,const char* fn,std::initializer_list<double> args) {
    const std::string name(fn);const auto* v=args.begin();
    if(name=="instance_destroy") {
        CHECK(args.size()==1 && self==FindInstance(int(v[0])) && self->object==282 && self!=&native);
        self->live=false;++destroyed;return 0;
    }
    CHECK(self==&first && v[0]==17);
    if(name=="ds_exists")return v[1]==5;
    if(name=="ds_grid_width")return 3;
    if(name=="ds_grid_height")return 2;
    CHECK(name=="ds_grid_get" && args.size()==3 && v[1]>=0 && v[1]<=2);
    // Split wood across slots to exercise the production snapshot merge.
    if(v[2]==0)return v[1]<2?wood:stone;
    return v[1]==0?woodCount/2:v[1]==1?woodCount-woodCount/2:stoneCount;
}
}
namespace coop {
void Log(const char*,...){}
// These panel dependencies link the real bag code but have no role in
// validating a placement. Detect accidental calls instead of simulating UI.
namespace couch_build {
bool Active(int){return false;}
void Close(int){}
void Draw(yyc::CInstance*,int,bool){CHECK(false);}
}
namespace couch_land {
bool Active(int){return false;}
void Close(int){}
void Draw(int,bool){CHECK(false);}
bool ToggleMarker(int,int){CHECK(false);return false;}
int Marker(int){CHECK(false);return -1;}
}
namespace couch_trade {
bool Active(int){return false;}
void Close(int){}
void Draw(yyc::CInstance*,bool,int){CHECK(false);}
}
namespace couch_craft {
bool Active(int){return false;}
void Close(int){}
void Draw(yyc::CInstance*,bool,int){CHECK(false);}
}
namespace puppet {
yyc::CInstance* Instance(net::PeerId id) {
#ifdef COUCH_FOUR
    CHECK(id==couch::GuestPeer());
    if(id==2) return sim::third.live?&sim::third:nullptr;
    if(id==3) return sim::fourth.live?&sim::fourth:nullptr;
#endif
    CHECK(id==couch::kPeer);return sim::second.live?&sim::second:nullptr;
}
}
namespace home {
Settings& Config(){static Settings s;return s;}
#ifdef COUCH_FOUR
bool StorePersonal(int,const Personal&){CHECK(false);return false;}
bool StorePins(int,const belt::Pins&){CHECK(false);return false;}
bool SettingsOpen(){return false;}
Partner& Data(int who){static Partner p[3];CHECK(who>=2 && who<=4);return p[who-2];}
Partner& Data(){return Data(party::Seat());}
void Dirty(int who){CHECK(who>=2 && who<=4);++sim::dirty;}
#else
Partner& Data(){static Partner p;return p;}
#endif
void Dirty(){++sim::dirty;}
int Color(int n){return n;}
void Notify(const std::string&,int){CHECK(false);}
}
namespace gui {
double GuiWidth(){return sim::width;}
double GuiHeight(){return sim::height;}
void SpritePart(int,int,double,double,double,double,double,double,double,double,int){CHECK(false);}
void Box9(int,int,const Rect& r,double,double,int){Fill(r,0,1.);}
void Fill(const Rect& r,int,double) {
    CHECK(r.x1>=0 && r.y1>=0 && r.x1<r.x2 && r.y1<r.y2 && r.x2<=sim::width && r.y2<=sim::height);
    sim::rect=r;
}
void Text(double x,double y,const std::string& str,double scale,int,int) {
    CHECK(scale>0 && (sim::drawingCompass || sim::rect.Contains(x,y)));sim::text=str;
}
}
}
int main() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch_place;
    CHECK(Install() && hooks.registered==6);
    CHECK(!Active(1) && !Active(2) && !Focus(-1) && !Focus(3));
    hooks.step(&native,&first);
    CHECK(ordinarySteps==1 && originalInputs==3);
    begin(1);begin(2);
    CHECK(Focus(1)==&p1 && Focus(2)==&p2);
    pad(1,XINPUT_GAMEPAD_DPAD_RIGHT);pad(2,XINPUT_GAMEPAD_DPAD_UP);
    hooks.step(&p2,&first);hooks.step(&p1,&first);
    CHECK(p1.x==376 && p2.y==608 && p1.y==608 && p2.x==448);
    CHECK(timerOwner[0]==0 && timerOwner[1]==second.id && !TimerOwner(&p2));
    CHECK(ask(hooks.interact,&p2)==42 && !depth);
    puts("PASS six fake hook bindings, native pass-through and simultaneous independent cursor motion");
    pad(1,0,-.8f,.3f);pad(2,XINPUT_GAMEPAD_DPAD_DOWN,-1.f,0.f);
    nested=true;hooks.step(&p1,&first);nested=false;
    CHECK(direction[0]==4 && direction[1]==3 && p1.x==360 && p2.y==624);
    CHECK(!depth && !TimerOwner(&p2) && ask(hooks.down,&p2,2)==42);
    pad(1,0,-.4f,.3f);pad(2,0,.4f,-.89f);
    hooks.step(&p1,&first);hooks.step(&p2,&first);
    CHECK(!direction[0] && direction[1]==1);
    pad(1);pad(2);hooks.step(&p2,&first);CHECK(!direction[1]);
    puts("PASS stick dead zone, D-pad priority, neutral release and nested event restoration");

    for(int owner:{1,2}) {
        auto* cur=owner==1?&p1:&p2;
        for(auto chord:{XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_START,XINPUT_GAMEPAD_DPAD_RIGHT}) {
            pad(owner);pad(owner,a|chord);hooks.step(cur,&first);
        }
        pad(owner);pad(owner,a,-1,0);hooks.step(cur,&first);pad(owner);
    }
    CHECK(!placed[0] && !placed[1] && !estimates);
    puts("PASS moving a cursor or pressing another button cannot spend on an unseen tile");
    auto& share=home::Data().items;
    share={{wood,5},{stone,4}};
    pad(1,a);hooks.step(&p1,&first);
    CHECK(placed[0]==1 && !placed[1] && woodCount==9 && stoneCount==8 &&
          estimates==1 && snapshots==0 && !dirty);
    for(int hold=0;hold<90;++hold) {pad(1,a);hooks.step(&p1,&first);}
    CHECK(placed[0]==1 && estimates==1);
    pad(1);pad(1,a);
    skipInput=true;hooks.step(&p1,&first);skipInput=false;hooks.step(&p1,&first);
    CHECK(placed[0]==1 && estimates==1);
    pad(1);pad(1,a);hooks.step(&p1,&first);hooks.step(&p1,&first);
    CHECK(placed[0]==2 && woodCount==6 && stoneCount==7 && estimates==2 && snapshots==0);
    CHECK(share.at(wood)==5 && share.at(stone)==4);
    puts("PASS a press is consumed once across repeated queries, held buttons and an event that never asks");

    pad(2,a);hooks.step(&p2,&first);
#ifdef COUCH_FOUR
    CHECK(placed[1]==1 && !snapshots && woodCount==3 && stoneCount==5 && !dirty);
    CHECK(share.at(wood)==5 && share.at(stone)==4);
    pad(2);pad(2,a);rejectTile=true;hooks.step(&p2,&first);rejectTile=false;
    CHECK(placed[1]==1 && !snapshots && !dirty && woodCount==3);
    pad(2);pad(2,a);hooks.step(&p2,&first);
    CHECK(placed[1]==2 && !snapshots && woodCount==0 && stoneCount==3 && share.at(wood)==5);
    puts("PASS shared P2 placement spends native wood and stone without consuming stale reservations");
#else
    CHECK(placed[1]==1 && snapshots==2 && woodCount==3 && stoneCount==5 && dirty==2);
    CHECK(share.at(wood)==2 && share.at(stone)==2);
    pad(2);pad(2,a);rejectTile=true;hooks.step(&p2,&first);rejectTile=false;
    CHECK(placed[1]==1 && snapshots==4 && dirty==2 && woodCount==3);
    pad(2);pad(2,a);hooks.step(&p2,&first);
    CHECK(placed[1]==2 && snapshots==6 && woodCount==0 && stoneCount==3 && share.empty());
    puts("PASS production backpack snapshots merge split stacks and debit only actual P2 placement costs");

#endif
    pad(1);pad(2);
    woodCount=3;stoneCount=3;share={{wood,3},{stone,2}};
    pad(1,a);pad(2,a);
    hooks.step(&p2,&first);hooks.step(&p1,&first);
    CHECK(placed[1]==3 && placed[0]==2 && !woodCount && stoneCount==1 && (home::Config().bags?share.empty():share.at(wood)==3));
    Draw(1,false);CHECK(text.find("need materials")!=std::string::npos);
    Draw(2,false);CHECK(text.find("a place")!=std::string::npos);
    for(int i=0;i<64;++i) pad(1);
    Draw(1,false);CHECK(text.find("need materials")!=std::string::npos);
    pad(1);Draw(1,false);CHECK(text.find("a place")!=std::string::npos);
    pad(2);woodCount=3;stoneCount=3;share={{wood,1}};
    pad(1,a);pad(2,a);hooks.step(&p1,&first);hooks.step(&p2,&first);
    CHECK(placed[1]==3 && placed[0]==3 && !woodCount && stoneCount==2 && (home::Config().bags?share.empty():share.at(wood)==1));
    Draw(2,true);CHECK(text.find("need materials")!=std::string::npos);
    puts("PASS both event orders recheck the last materials, prevent overspending and expire the owner warning");

    const auto debits=placed[1];
    customEstimate=true;woodCount=12;stoneCount=8;
    for(double value:{-1.,0.,.9,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
        estimate=value;pad(2);pad(2,a);hooks.step(&p2,&first);
        CHECK(placed[1]==debits);
    }
    customEstimate=false;
    const int initial=estimates;
    room=14;pad(2);pad(2,a);hooks.step(&p2,&first);
    room=kRoomGame;first.live=false;pad(2);pad(2,a);hooks.step(&p2,&first);
    first.live=true;CHECK(estimates==initial && placed[1]==debits && woodCount==12);
    puts("PASS invalid affordability, missing host and wrong room cannot place structures");

    const auto before=snapshots;
    share={{wood,2},{stone,1}};
    home::Config().bags=0;pad(2);pad(2,a);hooks.step(&p2,&first);
    CHECK(placed[1]==debits+1 && snapshots==before && share.at(wood)==2);
    home::Config().bags=1;gridValid=false;pad(2);pad(2,a);hooks.step(&p2,&first);
    gridValid=true;CHECK(placed[1]==debits+1 && snapshots==before+1 && share.at(wood)==2);
    removeHost=true;pad(2);pad(2,a);hooks.step(&p2,&first);
    removeHost=false;first.live=true;
    CHECK(placed[1]==debits+2 && snapshots==before+2 && share.at(wood)==2);
    home::Config().bags=home::Settings{}.bags;
    puts("PASS shared bag, unavailable inventory and host lifetime changes skip unsafe P2 reconciliation");

    second.live=false;pad(2);hooks.step(&p2,&first);CHECK(!timerOwner[1]);
    second.live=true;hooks.step(&p2,&first);CHECK(timerOwner[1]==second.id);
    timer=2.5;
    AdvanceTimer(&second);CHECK(timer==1.5);
    AdvanceTimer(&second);AdvanceTimer(&second);AdvanceTimer(&second);
    CHECK(timer==0 && timerWrites==3);
    timer=5;invalidTimer=true;AdvanceTimer(&second);invalidTimer=false;
    CHECK(timer==5 && timerWrites==3);
    puts("PASS independent P2 timer routing, missing companion fallback, numeric cooldown and zero floor");

    for(view=0;view<3;++view) {
        hooks.draw(&p1,&first);hooks.draw(&p2,&first);hooks.draw(&native,&first);
        CHECK(drawn[0]==(view==0?1:2) && drawn[1]==(view<2?1:2) && drawn[2]==view+1);
    }
    for(auto size:std::array<std::array<int,2>,5>{{{800,600},{1280,720},{1920,1080},{2560,1080},{3840,2160}}}) {
        width=size[0];height=size[1];
        Draw(1,false);CHECK(rect.x2<width/2 && text.find("p1")==0);
        Draw(2,false);CHECK(rect.x1>width/2 && text.find("p2")==0);
        Draw(1,true);CHECK(rect.y2<height/2);
        Draw(2,true);CHECK(rect.y1>height/2);
    }
    puts("PASS preview visibility by camera and owner-specific hints fit both split layouts at five sizes");
    for(int i:{0,1}) for(bool stacked:{true,false}) {
        width=1280;height=720;
        previews[i]={.73,.19,220.};
        rect={};
        Draw(i+1,stacked);
        const double ph=height/(stacked?2.:1.);
        const double y=(rect.y1+rect.y2)*.5/ph-(stacked?i:0);
        CHECK(y>0 && y<1 && !previews[i].Covers(y,(rect.y2-rect.y1)*.5/ph));
        CHECK(!stacked || rect.y1>=ph*(i+.39));
        if(stacked) {
            previews[i]={.77,.41,180.};
            rect={};
            Draw(i+1,true);
            CHECK(rect.y2==0); // No free lane. Keep warning and world readable.
        }
        previews[i]={};
    }
    puts("PASS lower placement target moves the hint clear of preview and builder on both sides");

    caller=At<void*>(0x009a31ff);
    CHECK(hooks.exists(&first,&first,282));
    pad(1,a|b);CHECK(!Active(1) && Active(2) && !p1.live && destroyed==1);
    CHECK(!hooks.exists(&first,&first,282));
    CHECK(hooks.exists(&second,&first,282) && hooks.exists(&first,&first,283));
    caller=nullptr;CHECK(hooks.exists(&first,&first,282));
    CHECK(!couch_items::BagOpen(1) && couch_items::BagOpen(2));
    pad(2,a,0,0,false);CHECK(!Active(2) && destroyed==2);
    caller=At<void*>(0x009a31ff);CHECK(hooks.exists(&first,&first,282));
    caller=nullptr;Close(2);CHECK(destroyed==2);
    AdvanceTimer(&second);CHECK(timer==4);
    puts("PASS only host movement ignores a lone partner preview, B and unplug cancel only their own cursor");

    begin(1);begin(2);pad(1,a);pad(2,a);
    p1.live=false;p2.object=109;
    CHECK(!Focus(1) && !Focus(2));Close(1);Close(2);
    CHECK(destroyed==2 && p2.live);
    begin(1);begin(2);const int n=estimates;
    hooks.step(&p1,&first);hooks.step(&p2,&first);
    CHECK(estimates==n && Active(1) && Active(2));
    couch_items::CloseBag(2);CHECK(destroyed==3 && !Active(2) && Active(1));
    couch_items::CloseBag(1);CHECK(destroyed==4 && !Active(1));
    CHECK(!TimerOwner(&p1) && !TimerOwner(&p2));
    puts("PASS removed and repurposed cursor IDs are discarded without destroying unrelated objects or replaying A");
#ifdef COUCH_FOUR
#include "four.inc"
#endif
}
