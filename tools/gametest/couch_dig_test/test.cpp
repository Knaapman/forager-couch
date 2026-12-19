// Production shovel bridge against instrumented GameMaker doubles.
#include "couch_dig.h"
#include "couch.h"
#include "couch_home.h"
#include "couch_items.h"
#include "puppet.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

#define CHECK(expr) do { if(!(expr)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr); std::exit(1); } } while(false)

namespace yyc {
struct CInstance {
    int id;
    double x=39,y=65;
    int room=kRoomGame,object=obj::player,tool=120,n=16;
    bool dead=false;
    double energy=9,damage=12,meal=22,cap=72;
    double selection=-4;
};
}
namespace fake {
using namespace yyc;
CInstance host{101},guest{202},replacement{202};
CInstance* actor=&guest;
coop::home::Partner partner;
int calls=0,dirty=0,drops=0,rumble=0,alerts=0,writes=0,act=0;
bool active=true,down=false,shared=false,settings=false,bag=false,native=false;
bool list=true,pad=true,missing=false,reject=false;
bool aliasCursor=false,refuseCursor=false;
int cursorWrites=0;
double cost=.35;
enum Mode {Normal,ChangeActor,Deactivate,Recurse,Exception,LeaveGame};
Mode mode=Normal;
bool use(int tool=120) { return coop::couch_dig::Use(&host,&guest,tool); }
RValue* __cdecl gate(CInstance* self,CInstance* other,RValue* result,int argc,RValue** args) {
    CHECK(self==&guest && other==&guest && act==1 && actor==&guest && argc==0 && !args);
    *result=Real(guest.selection==6 ? 1 : 0);
    return result;
}
RValue* __cdecl script(CInstance* self,CInstance* other,RValue* result,int argc,RValue** args) {
    CHECK(self==&guest && other==&guest && act==1 && actor==&guest);
    CHECK(argc==1 && args && args[0] && args[0]->kind==kReal && args[0]->real==guest.tool);
    CHECK(guest.energy==guest.cap && guest.damage==0 && guest.meal==0 && guest.selection==6 && host.selection==-4);
    ++calls;
    guest.energy-=cost;
    guest.damage=cost;
    if(mode==ChangeActor) actor=&replacement;
    if(mode==Deactivate) guest.dead=true;
    if(mode==Recurse) CHECK(!use());
    if(mode==Exception) RaiseException(0xE0001111,0,0,nullptr);
    if(mode==LeaveGame) active=false;
    *result=Real(0);
    return result;
}
void reset() {
    CHECK(act==0);
    host=CInstance{101}; guest=CInstance{202}; actor=&guest;
    partner={}; partner.tool=120;partner.energy=46;partner.items[4]=11;
    calls=dirty=drops=rumble=alerts=writes=cursorWrites=0;
    aliasCursor=refuseCursor=false;
    active=list=pad=true;
    down=shared=settings=bag=native=missing=reject=false;
    cost=.35;mode=Normal;
}
void restored() {
    CHECK(guest.energy==9 && guest.damage==12 && guest.meal==22 && !act);
    CHECK(guest.selection==-4 && host.selection==-4);
    CHECK(host.energy==9 && host.damage==12 && host.meal==22);
    CHECK(partner.items.size()==1 && partner.items.at(4)==11);
}
bool raised() {
    __try { use(); }
    __except(GetExceptionCode()==0xE0001111?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { return true; }
    return false;
}
}
namespace yyc {
template<> ScriptFn At<ScriptFn>(uint32_t addr) {
    if(addr==0x004E5D00)return fake::gate;
    CHECK(addr==0x006E6520);return fake::script;
}
RValue Real(double x) {RValue v{};v.real=x;return v;}
double ToReal(const RValue& x) {CHECK(x.kind==kReal);return x.real;}
bool IsNumber(const RValue& x) {return x.kind==kReal;}
void Free(RValue*) {}
CInstance* FindInstance(int id) {return id==101?&fake::host:id==202?fake::actor:nullptr;}
bool IsDeactivated(const CInstance* p) {return p->dead;}
double GetBuiltinReal(CInstance* p,uint32_t k) {
    CHECK(p && !p->dead);
    switch(k) {
        case va::YYVar_object_index:return p->object;
        case va::YYVar_room:return p->room;
        case va::YYVar_id:return p->id;
        case va::YYVar_x:return p->x;
        case va::YYVar_y:return p->y;
        default:CHECK(false);return 0;
    }
}
RValue* GlobalVar(int k) {CHECK(k==0x6BD);static auto options=Real(89);return &options;}
double CallReal(CInstance* p,const char* name,std::initializer_list<double> args) {
    CHECK(p==&fake::host && *args.begin()==89);
    if(!std::strcmp(name,"ds_exists")) return fake::list ? -1. : 0.;
    CHECK(fake::list);
    if(!std::strcmp(name,"ds_list_size"))return 6;
    CHECK(!std::strcmp(name,"ds_list_find_value") && args.size()==2 && args.begin()[1]==5);
    return fake::pad ? 2. : 0.;
}
bool GetVar(int id,int k,RValue* out) {
    auto* p=FindInstance(id);
    CHECK(p && !p->dead);
    if(k==0x535 || k==0x797){
        out->kind=kArray;out->i32=k==0x797 && fake::aliasCursor?101:id;
        out->flags=k;return true;
    }
    CHECK(p==&fake::guest);
    if(k==0x1C9 && fake::missing)return false;
    CHECK(k==0x1DF || k==0x1E0 || k==0x1C9 || k==0x1E2);
    *out=Real(k==0x1DF?p->energy:k==0x1E0?p->damage:k==0x1C9?p->meal:p->cap);
    return true;
}
void SetVarAt(int id,int k,int index,RValue* value) {
    auto* p=FindInstance(id);
    CHECK(p==&fake::guest && !p->dead && k==0x797 && index==1 && value->kind==kReal);
    ++fake::cursorWrites;
    if(!fake::refuseCursor)p->selection=value->real;
}
void SetVar(int id,int k,RValue* value) {
    auto* p=FindInstance(id);
    CHECK(p==&fake::guest && !p->dead && value->kind==kReal);
    ++fake::writes;
    CHECK(k==0x1DF || k==0x1E0 || k==0x1C9);
    if(k==0x1C9 && fake::reject) return;
    (k==0x1DF?p->energy:k==0x1E0?p->damage:p->meal)=value->real;
}
bool CallBuiltin(const char* name,CInstance* p,int argc,RValue* args,RValue* result) {
    CHECK(!std::strcmp(name,"array_length_1d") && argc==1 && args->kind==kArray && p==FindInstance(args->i32));
    *result=Real(p->n);return true;
}
RValue ArrayElement(RValue* array,int index) {
    auto* p=FindInstance(array->i32);CHECK(index==1 && p->n>1 && p->n<=128);
    return Real(array->flags==0x797?p->selection:p->tool);
}
}
namespace coop {
void Log(const char*,...) {}
namespace couch {
bool Active(){return fake::active;}
bool P1Down(){return fake::down;}
}
namespace puppet {
yyc::CInstance* Instance(net::PeerId id) {CHECK(id==couch::kPeer);return fake::actor;}
void BeginActing(net::PeerId id) {CHECK(id==couch::kPeer && !fake::act);++fake::act;}
void EndActing(){CHECK(fake::act==1);--fake::act;}
bool IsActing(){return fake::act>0;}
net::PeerId ActingPlayer(){return couch::kPeer;}
}
namespace home {
Partner& Data(){return fake::partner;}
void Dirty(){++fake::dirty;}
void Notify(const std::string&,int player){CHECK(player==2);++fake::alerts;}
bool SettingsOpen(){return fake::settings;}
}
namespace couch_items {
bool BagOpen(int owner){CHECK(owner==2);return fake::bag;}
bool NativeUI(yyc::CInstance* p){CHECK(p==&fake::host);return fake::native;}
void Harvest(double x,double y){CHECK(x==40 && y==72 && !fake::act);++fake::drops;}
}
}
namespace couch_input {
bool SharedMenu(){return fake::shared;}
void Vibrate(int player,float,int ms){CHECK(player==2 && ms>0);++fake::rumble;}
}
#include "couch_dig.cpp"

int main() {
    using namespace fake;
    reset();
    pad=false;for(int i=0;i<5;++i)CHECK(!use());
    CHECK(alerts==1);list=false;pad=true;CHECK(!use() && !calls && !writes);
    std::puts("PASS mouse input and missing option list fail closed with one notice");

    reset();
    for(int id:{120,187,188,189,190}) {
        partner.tool=host.tool=guest.tool=id;cost=1.75;
        CHECK(use(id));restored();
    }
    CHECK(calls==5 && dirty==5 && drops==5 && rumble==5 && partner.energy==37.25f);
    std::puts("PASS five equipped tiers, standing tile, exact multi-tile cost and restored native fields");

    reset();
    host.tool=187;CHECK(!use());guest.tool=187;CHECK(!use(187));host.tool=120;CHECK(!use());
    partner.tool=host.tool=guest.tool=186;CHECK(!use(186));CHECK(!calls && !writes);
    std::puts("PASS missing, stale and non-shovel equipment rejected before mutation");

    reset();
    host.n=1;CHECK(!use());host.n=16;guest.n=129;CHECK(!use());
    guest.n=16;missing=true;CHECK(!use());missing=false;guest.cap=0;CHECK(!use());
    guest.cap=72;guest.damage=std::numeric_limits<double>::quiet_NaN();CHECK(!use() && !calls && !writes);
    std::puts("PASS invalid arrays and missing or malformed energy fields rejected");

    reset();
    for(bool* b:{&down,&shared,&settings,&bag,&native}) {*b=true;CHECK(!use());*b=false;}
    guest.room=23;CHECK(!use());guest.room=host.room;guest.x=1344;CHECK(!use());guest.x=39;
    partner.hp=0;CHECK(!use());partner.hp=3;partner.energy=0;CHECK(!use() && !calls && !writes);
    std::puts("PASS blocked menus, rooms, coordinates, downed and exhausted players");

    reset();
    cost=0;CHECK(use() && calls==1 && !dirty && !drops && !rumble && partner.energy==46);restored();
    std::puts("PASS native miss causes no charge, reward or vibration");

    reset();
    mode=Recurse;partner.energy=.2f;CHECK(use() && calls==1 && dirty==1 && partner.energy==0);restored();
    std::puts("PASS nested swing suppressed and last fractional energy clamped to zero");

    reset();
    reject=true;CHECK(!use() && !calls && !dirty && writes==6);restored();
    reset();
    aliasCursor=true;CHECK(!use() && !calls && !cursorWrites && !writes);restored();
    aliasCursor=false;refuseCursor=true;CHECK(!use() && !calls && cursorWrites==2);restored();
    std::puts("PASS aliased cursors and failed scratch or cursor writes never dispatch");

    for(Mode m:{ChangeActor,Deactivate,LeaveGame}) {
        reset();mode=m;CHECK(!use() && calls==1 && !act && !dirty && !drops && !rumble);
        CHECK(writes==(m==LeaveGame?6:3));
        CHECK(cursorWrites==(m==LeaveGame?2:1));
    }
    std::puts("PASS actor replacement, deactivation and session exits avoid stale writes and rewards");

    reset();mode=Exception;CHECK(raised() && calls==1 && !dirty);restored();
    std::puts("PASS native exception unwinds actor routing and restores scratch state");
    return 0;
}
