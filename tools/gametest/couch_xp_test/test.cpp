// Production XP detour, acting context and recipient lookup. No Steam,
// game process or actual MinHook calls. The fake original records each award.
#include "yyc.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#define CHECK(e) do { if(!(e)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e); std::exit(1); } }while(false)

namespace yyc {
struct CInstance { int id; };
}
#include "local_events.cpp"
#pragma warning(push)
#pragma warning(disable: 4127) // SkippedHook<I> compares a compile-time event index.
#include "puppet.cpp"
namespace coop::couch { bool HostCueHidden(){return false;} }
#pragma warning(pop)

namespace sim {
using namespace yyc;
namespace puppet=coop::puppet;
constexpr DWORD kFault=0xE000A018;
CInstance owner{101},guest{202},drop{303},enemy{404};
int enemyKind=36,hostX=32,guestX=4,collections=0;
EventFn collectHook=nullptr;
ScriptFn hook=nullptr;
bool active=false,nested=false,fault=false;
int calls=0;
coop::home::Settings config;
struct Record {
    CInstance* self;
    CInstance* other;
    RValue* result;
    int argc;
    RValue** args;
    RValue* first;
    RValue* second;
    RValue value;
};
Record record{};

RValue* __cdecl OriginalFind(CInstance*,CInstance*,RValue* result,int,RValue**) {
    *result=Real(owner.id);
    return result;
}
int Recipient(CInstance* requester=&drop) {
    RValue result{};
    CHECK(puppet::PlayerFindHook(requester,&owner,&result,0,nullptr)==&result);
    return int(ToReal(result));
}
RValue* __cdecl NativeAward(CInstance* self,CInstance* other,RValue* r,int n,RValue** args) {
    ++calls;
    CHECK(puppet::g_sharedXp==active);
    CHECK(Recipient()==owner.id);
    auto* a=args && n>0?args[0]:nullptr;
    record={self,other,r,n,args,a,args && n>1?args[1]:nullptr,a?*a:RValue{}};
    if(fault) RaiseException(kFault,0,0,nullptr);
    if(nested) {
        nested=false;
        const auto outer=record;
        RValue inner=Real(18),result{};
        RValue* innerArgs[]={&inner};
        CHECK(hook(&drop,&owner,&result,1,innerArgs)==&result);
        CHECK(record.self==&drop && record.other==&owner && record.argc==1);
        CHECK(ToReal(record.value)==10 && innerArgs[0]==&inner && inner.real==18);
        CHECK(puppet::g_sharedXp && Recipient()==owner.id && args[0]==a && ToReal(*a)==5);
        record=outer;
    }
    *r=Real(777);
    return r;
}
void __cdecl NativeCollect(CInstance* item,CInstance* collector) {
    CHECK(item==&drop && collector==&owner && !puppet::IsActing() && Recipient()==owner.id);
    ++collections;
}
}

namespace yyc {
uintptr_t g_imageDelta=0x10000;
RValue Real(double d) {RValue v{};v.real=d;return v;}
bool IsNumber(const RValue& v) {
    const auto kind=v.kind&kKindMask;
    return kind==kReal || kind==kInt32 || kind==kInt64;
}
double ToReal(const RValue& v) {
    CHECK(IsNumber(v));
    switch(v.kind&kKindMask) {
        case kInt32:return v.i32;
        case kInt64:return double(v.i64);
        default:return v.real;
    }
}
void Free(RValue* v) {*v={};}
CInstance* FindInstance(int id) {return id==101?&sim::owner:id==202?&sim::guest:nullptr;}
RValue* GlobalVar(int key) {static RValue world=Real(4);CHECK(key==slot::saveFile);return &world;}
double CallReal(CInstance*,const char*,std::initializer_list<double>) {CHECK(false);return 0;}
bool CallBuiltin(const char* name,CInstance* who,int n,RValue* values,RValue* out) {
    CHECK(std::strcmp(name,"object_is_ancestor")==0 && n==2);
    CHECK(who==&sim::enemy || who==&sim::drop);
    *out=Real(who==&sim::enemy && ToReal(values[1])==obj::parEnemy);
    return true;
}
double GetBuiltinReal(CInstance* who,uint32_t key) {
    if(key==va::YYVar_room)return kRoomGame;
    if(key==va::YYVar_id)return who->id;
    if(key==va::YYVar_object_index) {
        if(who==&sim::owner)return 85;
        CHECK(who==&sim::enemy || who==&sim::drop);
        return who==&sim::enemy?sim::enemyKind:281;
    }
    CHECK(key==va::YYVar_x || key==va::YYVar_y);
    if(key==va::YYVar_y) return 0;
    return who==&sim::owner?sim::hostX:who==&sim::guest?sim::guestX:0;
}
void SetBuiltinReal(CInstance*,uint32_t,double) {CHECK(false);}
bool GetVar(int,int,RValue*) {CHECK(false);return false;}
void SetVar(int,int,RValue*) {CHECK(false);}
}
namespace coop {
void Log(const char*,...) {}
bool couch::Active(){return sim::active;}
bool couch::P1Down(){return false;}
int couch::PrimaryTint(){CHECK(false);return 0;}
void couch::BeforeP1Step(yyc::CInstance*){CHECK(false);}
void couch::Tick(yyc::CInstance*){CHECK(false);}
void couch::Draw(yyc::CInstance*){CHECK(false);}
void couch::Hurt(int,yyc::RValue**){CHECK(false);}
bool look::operator==(const look::Look&,const look::Look&){CHECK(false);return false;}
void look::Apply(yyc::CInstance*,const look::Look&){CHECK(false);}
void actor::EnableGroundLayer(bool,bool){CHECK(false);}
void actor::DrawGroundAim(yyc::CInstance*){CHECK(false);}
void actor::DrawResourceAim(yyc::CInstance*,bool){CHECK(false);}
bool actor::ToxicBeam(yyc::CInstance*,int,yyc::RValue**){CHECK(false);return false;}
void actor::EnemyContact(yyc::CInstance*,yyc::CInstance*,int,yyc::RValue**){CHECK(false);}
void gui::Begin(yyc::CInstance*){CHECK(false);}
void gui::Text(double,double,const std::string&,double,int,int){CHECK(false);}
void gui::End(){CHECK(false);}
home::Settings& home::Config(){return sim::config;}
int couch_place::TimerOwner(yyc::CInstance*) {CHECK(false);return 0;}
yyc::CInstance* couch_items::SharedCollector(yyc::CInstance* other) {
    CHECK(couch::Active() && other==&sim::guest);
    return &sim::owner;
}
void couch_items::Pickup(yyc::CInstance* drop,yyc::CInstance* first,yyc::EventFn pickup) {
    CHECK(first==&sim::owner && pickup==sim::NativeCollect);
    pickup(drop,first);
}
}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID detour,LPVOID* original) {
    CHECK(target && detour && original);
    const auto address=reinterpret_cast<uintptr_t>(target)-yyc::g_imageDelta;
    if(address==0x00730600) {
        CHECK(!sim::hook);
        sim::hook=reinterpret_cast<yyc::ScriptFn>(detour);
        *original=reinterpret_cast<LPVOID>(&sim::NativeAward);
    } else {
        CHECK(address==0x00FF5580);
        sim::collectHook=reinterpret_cast<yyc::EventFn>(detour);
        *original=reinterpret_cast<LPVOID>(&sim::NativeCollect);
    }
    return MH_OK;
}
extern "C" const char* WINAPI MH_StatusToString(MH_STATUS){CHECK(false);return "";}

namespace sim {
void Fire(RValue input,double expected,bool fromGuest=false,bool unchanged=false) {
    const auto before=input;
    auto* self=fromGuest?&guest:&owner;
    puppet::g_actorId=fromGuest?guest.id:0;
    puppet::g_actingDepth=fromGuest?2:0;
    CHECK(Recipient()==self->id && !puppet::g_sharedXp);
    RValue extra=Real(5),result{};
    RValue* args[]={&input,&extra};
    const int count=calls;
    const bool twice=nested;
    CHECK(hook(self,&drop,&result,2,args)==&result);
    CHECK(args[0]==&input && !std::memcmp(&before,&input,sizeof(input)));
    CHECK(args[1]==&extra && extra.real==5);
    CHECK(Recipient()==self->id && !puppet::g_sharedXp && puppet::g_actingDepth==(fromGuest?2:0));
    if(!unchanged && expected==0) {CHECK(calls==count);return;}
    CHECK(calls==count+(twice?2:1) && result.real==777);
    CHECK(record.self==self && record.other==&drop && record.result==&result);
    CHECK(record.argc==2 && record.args==args && record.second==&extra);
    if(unchanged) {
        CHECK(record.first==&input && !std::memcmp(&record.value,&before,sizeof(input)));
    } else CHECK(record.first && ToReal(record.value)==expected);
}
void Reset(int pace) {
    active=false;
    config.xpPace=pace;
    Fire(Real(9),9,false,true);
    active=true;
}
void Missing(int n,RValue** args) {
    const int count=calls;
    RValue result{};
    CHECK(hook(&guest,&drop,&result,n,args)==&result);
    CHECK(calls==count+1 && result.real==777);
    CHECK(record.self==&guest && record.other==&drop && record.argc==n && record.args==args);
    CHECK(!record.first && !puppet::g_sharedXp && Recipient()==guest.id);
}
void Combat() {
    Reset(2);
    // Point the production stack accessor at an in-process fake YYC frame.
    const auto previousDelta=g_imageDelta;
    StackFrame frame{};
    StackFrame* top=&frame;
    g_imageDelta=reinterpret_cast<uintptr_t>(&top)-va::StackTraceTop;
    frame.name="gml_Object_parObject_Destroy_0";
    auto& tags=coop::mining::tags;tags.Begin(2);
    auto& save=*GlobalVar(slot::saveFile);
    for(double invalid:{-1.,4.5,100.}) {
        save=Real(invalid);
        CHECK(coop::mining::World(&owner)==-1);
    }
    save=Real(4);
    CHECK(coop::mining::World(&owner)==4);
    Fire(Real(1),1);const double carry=coop::couch_xp::team.carry;
    tags.Mark(&owner,owner.id,85);tags.Begin(2);
    Fire(Real(9),9,false,true);
    CHECK(coop::couch_xp::team.carry==carry);
    Fire(Real(1),0);
    tags.Mark(&owner,owner.id,85);frame.name="gml_Script_UsePickaxe";
    Fire(Real(9),5);
    tags.Clear();Reset(2);
    puts("PASS rod XP is paid in full without spending manual fractions or exempting an unrelated caller");
    auto& meter=coop::balance::meter;
    for(int mode:{-1,0,1,2}) {
        const int pace=mode<0?0:mode;
        Reset(pace);
        active=mode>=0;
        meter.Step(true,active,pace,{});
        tags.Begin(pace,true);
        tags.Mark(&owner,owner.id,85);tags.Begin(pace,true);
        frame.name="gml_Object_parObject_Destroy_0";
        Fire(Real(9),9,false,true);
        const int other=pace==2?5:pace==1?6:9;
        Fire(Real(9),other,false,!pace); // same resource cannot match twice
        tags.Mark(&owner,owner.id,85);tags.Begin(pace,true);tags.Begin(pace,true);
        Fire(Real(9),other,false,!pace); // expired mark remains unclassified
        CHECK(meter.sample.xpBase==27 && meter.sample.xpAward==9+2*other);
        CHECK(meter.sample.rodAwards==1 && meter.sample.rodXp==9);
        meter.Flush();tags.Clear();
    }
    Reset(2);
    puts("PASS solo and all team paces distinguish only a confirmed rod award, leaving repeat and late XP unclassified");
    puppet::Puppet puppet2{};
    puppet2.player=coop::couch::kPeer;puppet2.id=guest.id;puppet2.instance=&guest;
    puppet::g_puppets.push_back(puppet2);
    puppet::SetEnemiesSeeAll(true);
    for(int kind:{26,27,32,34,36,41,42,45}) {
        enemyKind=kind;
        frame.name="gml_Object_objThunderSpiritBoss_Step_0";
        guestX=4;CHECK(Recipient(&enemy)==guest.id);
        guestX=40;CHECK(Recipient(&enemy)==owner.id);
        guestX=4;
        top=nullptr;CHECK(Recipient(&enemy)==guest.id);
        top=&frame;
        frame.name="gml_Object_parEnemy_Other_100";
        CHECK(Recipient(&enemy)==guest.id);
        for(const auto* script:{"gml_Object_objThunderSpiritBoss_Other_10","gml_Object_parEnemy_Other_10",
                                "gml_Object_objSlimeKing_Destroy_0","gml_Object_parEnemy_Destroy_0",
                                "gml_Script_DmgPlayer","gml_Script_GearGet","gml_Script_HasBuff"}) {
            frame.name=script;
            CHECK(Recipient(&enemy)==owner.id);
        }
    }
    puts("PASS enemies still chase the nearest player without borrowing P2 damage, health or on-kill bonuses for P1");
    frame.name="gml_Object_objSlimeKing_Other_10";
    guestX=40;
    puppet::BeginActing(coop::couch::kPeer);
    CHECK(Recipient(&enemy)==guest.id);
    frame.name="gml_Object_parEnemy_Destroy_0";
    CHECK(Recipient(&enemy)==guest.id);
    RValue input=Real(9),result{};
    RValue* args[]={&input};
    CHECK(hook(&enemy,&guest,&result,1,args)==&result && ToReal(record.value)==5);
    CHECK(Recipient(&enemy)==guest.id && puppet::IsActing());
    puts("PASS a distant P2 strike retains its actor during destruction and after one shared XP award");
    for(const auto* script:{"gml_Script_ItemCount","gml_Script_HasEmptySlot",
                            "gml_Script_GainItem","gml_Script_RemoveItem"}) {
        frame.name=script;
        CHECK(Recipient(&enemy)==owner.id && Recipient(&drop)==owner.id && puppet::IsActing());
    }
    frame.name="gml_Object_parResource_Other_10";
    CHECK(collectHook && !collections);
    collectHook(&drop,&guest);
    CHECK(collections==1 && Recipient(&drop)==guest.id);
    puppet::EndActing();
    guestX=4;
    frame.name="gml_Script_GainItem";
    CHECK(Recipient(&enemy)==owner.id);
    frame.name="gml_Object_objSlimeKing_Step_0";
    CHECK(Recipient(&enemy)==guest.id);
    puts("PASS P2 loot and stock callbacks use the real backpack once and restore the combat context");
    puppet::SetEnemiesSeeAll(false);
    puppet::g_puppets.clear();
    g_imageDelta=previousDelta;
}
void Fault() {
    Reset(2);
    puppet::g_actorId=guest.id;
    puppet::g_actingDepth=2;
    RValue input=Real(9),result{};
    RValue* args[]={&input};
    fault=true;
    __try {
        hook(&guest,&drop,&result,1,args);
        CHECK(false);
    } __except(GetExceptionCode()==kFault?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {
        fault=false;
    }
    CHECK(ToReal(record.value)==5 && args[0]==&input && input.real==9);
    CHECK(!puppet::g_sharedXp && Recipient()==guest.id && puppet::g_actingDepth==2);
    Fire(Real(9),5,true);
}
}
int main() {
    using namespace sim;
    puppet::g_origPlayerFind=OriginalFind;
    CHECK(coop::InstallLocalEvents() && hook);
    for(int pace:{0,1,2}) {
        Reset(pace);
        active=false;
        Fire(Real(.25),.25,false,true);
        Fire(Real(1),1,false,true);
        Fire(Real(100),100,false,true);
    }
    puts("PASS solo XP preserves all amounts and argument addresses at every pace");
    for(int pace:{0,1,2,-1,3}) {
        Reset(pace);
        const int expected=pace==2?5:pace==1?6:9;
        for(bool fromGuest:{false,true}) {
            Fire(Real(9),expected,fromGuest,expected==9);
            RValue i32{};i32.kind=kInt32;i32.i32=18;
            Fire(i32,2*expected,fromGuest,expected==9);
            RValue i64{};i64.kind=kInt64;i64.i64=90;
            Fire(i64,10*expected,fromGuest,expected==9);
        }
    }
    puts("PASS real PlayerFind routes owner and guest awards to one recipient at full, two thirds or five ninths");
    puts("PASS real and integer arguments, unknown pace fallback, extra arguments and original return value");
    for(int pace:{1,2}) {
        Reset(pace);
        const int numerator=pace==1?6:5;
        const int start=calls;
        for(int i=1;i<=900;++i) {
            const int due=(i*numerator+4)/9;
            const int prior=((i-1)*numerator+4)/9;
            Fire(Real(1),due-prior,i%2==1);
            CHECK(calls-start==due);
        }
        Fire(Real(9),numerator,true);
    }
    puts("PASS nine one-point events pay six or five, shared across controllers without extra minimum awards over 900 events");
    for(int pace:{1,2}) {
        Reset(pace);
        const int numerator=pace==1?6:5;
        int total=0,paid=0;
        for(int i=0;i<1000;++i) {
            const int amount=1+(17*i)%43;
            total+=amount;
            const int due=(total*numerator+4)/9;
            Fire(Real(amount),due-paid,i%3==0);
            paid=due;
        }
    }
    puts("PASS 1000 mixed awards at each reduced pace match cumulative integer rounding");
    Reset(2);Fire(Real(4.5),3,true);Fire(Real(4.5),2);
    Reset(1);Fire(Real(.75),1);Fire(Real(.75),0,true);Fire(Real(1.5),1);
    puts("PASS positive fractional inputs round at the half point and carry into the next player's award");
    Reset(2);Fire(Real(1),1,true);
    config.xpPace=1;Fire(Real(1),1);
    config.xpPace=2;Fire(Real(1),1,true);
    config.xpPace=0;Fire(Real(1),1,true,true);
    config.xpPace=2;Fire(Real(1),1);
    Reset(2);Fire(Real(1),1,true);
    coop::couch_xp::Reset();Fire(Real(1),1,true);
    Fire(Real(1),0);Fire(Real(1),1,true);
    puts("PASS pace changes, solo XP and a session reset each clear residual fractions");
    Reset(2);Fire(Real(1),1,true);
    RValue* missing[]={nullptr};
    Missing(0,nullptr);Missing(1,nullptr);Missing(1,missing);Missing(0,missing);
    for(auto kind:{kUndefined,kBool,kArray,kString}) {
        auto value=Real(9);value.kind=kind;
        Fire(value,0,true,true);
    }
    for(double value:{0.,-1.,std::numeric_limits<double>::infinity(),
                       -std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})
        Fire(Real(value),0,true,true);
    Fire(Real(1),0);
    puts("PASS missing, nonnumeric, nonpositive and nonfinite inputs pass unchanged without corrupting carry");
    Reset(2);nested=true;Fire(Real(9),5,true);
    puts("PASS nested XP scales each distinct callback once and restores the outer argument and recipient");
    Reset(2);
    auto& meter=coop::balance::meter;
    meter.Step(true,true,2,{});
    Fire(Real(1),1);Fire(Real(1),0,true);Fire(Real(7),4,true);
    CHECK(meter.sample.xpBase==9 && meter.sample.xpAward==5);
    meter.Step(true,false,2,{});active=false;
    Fire(Real(7),7,false,true);
    CHECK(meter.sample.steps==1 && meter.sample.xpBase==7 && meter.sample.xpAward==7);
    meter.Flush();active=true;
    puts("PASS measurement counts suppressed awards without changing rounding or carrying into solo");
    Fault();
    puts("PASS a simulated native exception restores the original argument and P2 context before the next award");
    Combat();
    return 0;
}
