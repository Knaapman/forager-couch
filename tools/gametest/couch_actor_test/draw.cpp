// Exercise the real Draw_0 and builtin-read wrappers against fake game calls.
// Neither MinHook nor any game DLL is loaded by the fixture.
#include <cstdio>
#include <cstdlib>
#include "puppet.cpp"
#define CHECK(e) do { if(!(e)) { std::fprintf(stderr,"FAIL draw line %d: %s\n",__LINE__,#e); std::exit(1); } } while(false)

namespace yyc {
struct CInstance {int id;};
CInstance p1{61},p2{62};
uintptr_t g_imageDelta=0;
CInstance* FindInstance(int id) {return id==62?&p2:id==61?&p1:nullptr;}
RValue Real(double n) {RValue v{};v.real=n;return v;}
bool IsNumber(const RValue& v) {return v.kind==kInt32 || v.kind==kReal;}
double GetBuiltinReal(CInstance* p,uint32_t k) {
    if(k==va::YYVar_id) return p->id;
    if(k==va::YYVar_room) return kRoomGame;
    return 0;
}
double CallReal(CInstance*,const char*,std::initializer_list<double>) {return kNoOne;}
void SetBuiltinReal(CInstance*,uint32_t key,double) {CHECK(key==coop::puppet::kYYVarImageBlend);}
double ToReal(const RValue& v) {return v.real;}
bool CallBuiltin(const char*,CInstance*,int,RValue*,RValue*) {CHECK(false);}
double drawnSwing=0;
bool GetVar(int id,int key,RValue* out) {
    CHECK(id==62 && (key==0x89D || key==0x913 || key==0x91C || key==0x57));
    *out=Real(key==0x89D?drawnSwing:key==0x57?0:1);
    return true;
}
void SetVar(int id,int key,RValue* value) {
    CHECK(id==62 && (key==0x89D || key==0x913 || key==0x91C || key==0x57 || key==0x409));
    if(key==0x89D) drawnSwing=value->real;
}
void Free(RValue*) {}
}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID,LPVOID,LPVOID*) {CHECK(false);}
extern "C" const char* WINAPI MH_StatusToString(MH_STATUS) {CHECK(false);}
namespace coop {
void Log(const char*,...) {}
namespace couch_place { int TimerOwner(yyc::CInstance*) {CHECK(false);} }
namespace actor {
int grounds=0;
void EnableGroundLayer(bool,bool) {}
int groundPhase=0;
void DrawResourceAim(yyc::CInstance* target,bool herb) {
    CHECK(target==&yyc::p2 && groundPhase==(herb?2:0));
    ++groundPhase;
}
void DrawGroundAim(yyc::CInstance* p) {
    CHECK(p==&yyc::p2);
    ++grounds;
}
void EnemyContact(yyc::CInstance*,yyc::CInstance*,int,yyc::RValue**) {CHECK(false);}
bool ToxicBeam(yyc::CInstance*,int,yyc::RValue**) {CHECK(false);}
}
namespace look {
bool operator==(const Look&,const Look&) {CHECK(false);}
void Apply(yyc::CInstance*,const Look&) {CHECK(false);}
}
namespace familiars {bool HasDroidLook(yyc::CInstance*,int) {CHECK(false);}}
namespace gui {
void Begin(yyc::CInstance*) {CHECK(false);}
void End() {CHECK(false);}
void Text(double,double,const std::string&,double,int,int) {CHECK(false);}
}
namespace couch {
bool Active(){return true;}
bool HostCueHidden(){return false;}
int PrimaryTint(){return 0xFFFFFF;}
bool P1Down(){return false;}
void Tick(yyc::CInstance*) {CHECK(false);}
void BeforeP1Step(yyc::CInstance*) {CHECK(false);}
void Hurt(int,yyc::RValue**) {CHECK(false);}
void Draw(yyc::CInstance*) {CHECK(false);}
}
}
namespace coop::puppet {
using namespace yyc;
constexpr int mx=71,my=72;
int draws=0;
bool fail=false;
int __cdecl FakeBuiltin(CInstance*,int key,int,RValue* out) {
    *out=Real(500+key);
    if(key==my) {out->kind=kInt32;out->i32=500+key;}
    return 27;
}
double Read(CInstance* self,int key) {
    RValue out{};
    CHECK(GetBuiltinHook(self,key,kNoArrayIndex,&out)==27);
    return out.kind==kInt32?out.i32:out.real;
}
void __cdecl FakeDraw(CInstance* self,CInstance*) {
    ++draws;
    CHECK(actor::grounds==(draws+1)/2);
    const auto& guest=g_puppets.front();
    const bool aimed=self==&p2 && guest.hasAim;
    CHECK(Read(self,mx)==(aimed?guest.aimX:500+mx));
    CHECK(Read(self,my)==(aimed?guest.aimY:500+my));
    CHECK(Read(self,90)==590 && Read(&p1,mx)==571 && Read(&p1,my)==572);
    if(fail) RaiseException(0xE0991001,0,0,nullptr);
}
void DrawAndCheck(bool interrupt=false) {
    fail=interrupt;
    bool caught=false;
    __try {DrawHook(&p2,&p2);}
    __except(GetExceptionCode()==0xE0991001?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {caught=true;}
    CHECK(caught==interrupt && !g_drawAim.actor && !g_drawingPuppet && g_actorId==0);
    CHECK(Read(&p2,mx)==571 && Read(&p2,my)==572);
    fail=false;
    DrawHook(&p1,&p1);
}
void __cdecl ResourceBody(CInstance* self,CInstance* other) {
    CHECK(self==&p2 && other==&p1 && (actor::groundPhase==1 || actor::groundPhase==3));
    ++actor::groundPhase;
}
void Test() {
    originalObjectDraw=originalHerbDraw=ResourceBody;
    ResourceDraw<false>(&p2,&p1);
    ResourceDraw<true>(&p2,&p1);
    CHECK(actor::groundPhase==4);
    puts("PASS both resource and herb draw wrappers paint the cursor before the original sprite");
    g_origDraw=FakeDraw;
    g_origGetBuiltin=FakeBuiltin;
    g_mouseXId=mx;g_mouseYId=my;
    g_puppets.emplace_back();
    auto& guest=g_puppets.back();
    guest.id=62;guest.instance=&p2;guest.player=couch::kPeer;
    DrawAndCheck();
    guest.hasAim=true;
    for(int angle=0;angle<360;++angle) {
        const double a=angle*3.141592653589793/180.;
        guest.aimX=676+23*std::cos(a);guest.aimY=640+23*std::sin(a);
        DrawAndCheck();
    }
    DrawAndCheck(true);
    CHECK(draws==724 && actor::grounds==362);
    puts("PASS one ground cursor pass before each P2 sprite and none on P1");
    puts("PASS native draw wrapper routes both P2 aim axes at 360 headings, restores P1 after a simulated draw fault");
    ShowSwing(62,{140,1,1,-1,0},true);CHECK(drawnSwing==140);
    ShowSwing(62,{-105,1,1,1,0},true);CHECK(drawnSwing==-105);
    ShowSwing(62,{0,1,1,1,0},true);CHECK(drawnSwing==0);
    puts("PASS native tool rotation slot follows local recoil even through a fast turn");
}
}
int main(){coop::puppet::Test();}
