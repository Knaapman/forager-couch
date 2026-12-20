// Real combat detour, synthetic event_user, instances and script VM.
// Standalone x86 test. No Steam client, game process or hook library.
#include "yyc.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <cstdarg>
#include <cstring>
#include <limits>

#define CHECK(x) do { if(!(x)) {std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);} } while(false)
namespace yyc {
struct CInstance {int id,kind;bool asleep=false;};
template<> ScriptFn At<ScriptFn>(uint32_t);
}
#include "couch_combat.cpp"
#include "couch_growth.h"

namespace sim {
using namespace yyc;
using namespace coop::balance;
using Callback=void(__cdecl*)(CInstance*,CInstance*,int);
Callback event=nullptr;
bool reject=true;
constexpr DWORD kFault=0xE000A019;
struct State {
    CInstance host{101,obj::player},guest{201,obj::player},enemy{401,36},box{501,300};
    CInstance replacement{401,36},otherHost{101,obj::player};
    StackFrame leaf{nullptr,"gml_Script_UsePickaxe",1};
    int room=kRoomGame,travel=0,zone=0,calls=0,writes=0,records=0;
    bool active=true,down=false,death=false,present=true,acting=false;
    bool badHp=false,badDamage=false,noEnemy=false,noHost=false,immune=false,boolZone=false;
    bool replace=false,swapHost=false,reenter=false,fault=false,vanish=false,loseHp=false;
    RValue damage=Real(15);
    double hp=100,seen=0;
    char last[512]{};
    coop::home::Settings config;
    coop::home::Partner partner;
};
State s;
StackFrame* frame=&s.leaf;
void __cdecl Native(CInstance* target,CInstance* other,int n) {
    ++s.calls;
    s.seen=IsNumber(s.damage)?ToReal(s.damage):0;
    if(s.fault) RaiseException(kFault,0,0,nullptr);
    if(s.reenter) {
        s.reenter=false;
        const int writes=s.writes;
        event(target,other,n);
        CHECK(s.writes==writes);
        return;
    }
    if(n || target!=&s.enemy || !other || s.immune) return;
    s.hp-=s.seen;
    if(s.vanish) s.noEnemy=true;
    if(s.loseHp) s.badHp=true;
    if(s.replace) s.enemy.asleep=true;
    if(s.swapHost) s.host.asleep=true;
}
RValue* __cdecl VoidZone(CInstance* self,CInstance* other,RValue* out,int n,RValue** args) {
    CHECK(self==&s.host && self==other && !n && !args);
    *out=Real(s.zone);
    if(s.boolZone) out->kind=kBool;
    if(s.zone<0) out->kind=kUndefined;
    return out;
}
}

namespace yyc {
// TopFrame looks up this one local pointer cell. No external addresses run.
uintptr_t g_imageDelta=reinterpret_cast<uintptr_t>(&sim::frame)-va::StackTraceTop;
template<> ScriptFn At<ScriptFn>(uint32_t address) {
    CHECK(address==0x00834630);
    return sim::VoidZone;
}
RValue Real(double d) {RValue r{};r.real=d;return r;}
bool IsNumber(const RValue& r) {
    const auto kind=r.kind&kKindMask;
    return kind==kReal || kind==kInt32 || kind==kInt64;
}
double ToReal(const RValue& r) {
    switch(r.kind&kKindMask) {
        case kInt32:return r.i32;
        case kInt64:return double(r.i64);
        case kReal:case kBool:return r.real;
        default:return 0.;
    }
}
void Free(RValue* r) {*r={};r->kind=kUndefined;}
CInstance* FindInstance(int id) {
    auto& s=sim::s;
    if(id==s.host.id && !s.noHost) return s.swapHost && s.host.asleep?&s.otherHost:&s.host;
    if(id==s.enemy.id && !s.noEnemy) return s.replace && s.enemy.asleep?&s.replacement:&s.enemy;
    return nullptr;
}
bool IsDeactivated(const CInstance* who) {CHECK(who);return who->asleep;}
RValue world=Real(1);
RValue* GlobalVar(int key){CHECK(key==slot::saveFile);return &world;}
double GetBuiltinReal(CInstance* who,uint32_t key) {
    CHECK(who);
    if(key==va::YYVar_room) return sim::s.room;
    if(key==va::YYVar_id) return who->id;
    CHECK(key==va::YYVar_object_index);
    return who->kind;
}
double CallReal(CInstance* who,const char* name,std::initializer_list<double> args) {
    auto& s=sim::s;
    if(!std::strcmp(name,"instance_exists")) {
        CHECK(who==&s.host && args.size()==1);
        return s.travel==*args.begin();
    }
    CHECK(!std::strcmp(name,"object_is_ancestor") && who==&s.enemy && args.size()==2);
    CHECK(*args.begin()==who->kind && args.begin()[1]==obj::parEnemy);
    return who->kind==36 || who->kind==35 || who->kind==27;
}
bool GetVar(int id,int key,RValue* value) {
    auto& s=sim::s;
    if(id==s.host.id) {
        CHECK(key==0x197);
        *value=s.damage;
        return !s.badDamage;
    }
    CHECK(id==s.enemy.id && key==slot::hp);
    *value=Real(s.hp);
    return !s.badHp;
}
void SetVar(int id,int key,RValue* value) {
    auto& s=sim::s;
    CHECK(id==s.host.id && key==0x197 && FindInstance(id)==&s.host);
    s.damage=*value;
    ++s.writes;
}
}
namespace coop {
void Log(const char* fmt,...) {
    va_list ap;va_start(ap,fmt);
    const int n=std::vsnprintf(sim::s.last,sizeof sim::s.last,fmt,ap);
    va_end(ap);
    CHECK(n>0 && n<int(sizeof sim::s.last));
    ++sim::s.records;
}
bool couch::Active(){return sim::s.active;}
bool couch_items::HostStation(yyc::CInstance* station){return station==&sim::s.box;}
bool couch::P1Down(){return sim::s.down;}
bool couch::NativeDeathActive(){return sim::s.death;}
bool puppet::IsActing(){return sim::s.acting;}
yyc::CInstance* puppet::Instance(net::PeerId id) {
    CHECK(id==couch::kPeer);
    return sim::s.present?&sim::s.guest:nullptr;
}
home::Settings& home::Config(){return sim::s.config;}
home::Partner& home::Data(){return sim::s.partner;}
}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID detour,LPVOID* original) {
    CHECK(reinterpret_cast<uintptr_t>(target)-yyc::g_imageDelta==0x016F2D00);
    CHECK(detour && original);
    if(sim::reject) return MH_ERROR_UNSUPPORTED_FUNCTION;
    sim::event=reinterpret_cast<sim::Callback>(detour);
    *original=reinterpret_cast<LPVOID>(&sim::Native);
    return MH_OK;
}

namespace sim {
void Setup(bool together=false) {
    End();
    s=State{};
    frame=&s.leaf;
    s.config.combat={25,50,together?1:0,12};
    s.config.measure=1;
    Frame(&s.host);
}
void Swing() {event(&s.enemy,&s.host,0);}
void Fault() {
    s.fault=true;
    __try { Swing(); CHECK(false); }
    __except(GetExceptionCode()==kFault?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {
        s.fault=false;
    }
}
void Guards() {
    for(int i=0;i<17;++i) {
        Setup();
        int n=0;
        auto* target=&s.enemy;
        auto* other=&s.host;
        switch(i) {
            case 0:n=1;break;
            case 1:target=nullptr;break;
            case 2:other=nullptr;break;
            case 3:s.acting=true;break;
            case 4:s.noHost=true;break;
            case 5:s.host.asleep=true;break;
            case 6:s.enemy.asleep=true;break;
            case 7:s.host.kind=55;break;
            case 8:s.enemy.kind=81;break;
            case 9:s.enemy.kind=obj::player;break;
            case 10:s.enemy.id=0;break;
            case 11:s.noEnemy=true;break;
            case 12:s.badHp=true;break;
            case 13:s.hp=0;break;
            case 14:s.hp=std::numeric_limits<double>::quiet_NaN();break;
            case 15:hostId=0;break;
            case 16:s.hp=std::numeric_limits<double>::infinity();break;
        }
        event(target,other,n);
        CHECK(s.calls==1 && !s.writes && !meter.sample.p1Hits);
    }
    puts("PASS other events, missing actors, P2 acting, inactive targets, resources and invalid HP bypass scaling");
    for(int i=0;i<5;++i) {
        Setup();
        auto* other=&s.host;
        switch(i) {
            case 0:frame=nullptr;break;
            case 1:s.leaf.name=nullptr;break;
            case 2:s.leaf.name="gml_Script_UseSwordOther";break;
            case 3:other=&s.guest;break;
            case 4:s.box.kind=306;other=&s.box;break;
        }
        event(&s.enemy,other,0);
        CHECK(s.calls==1 && !s.writes && !meter.sample.p1Hits);
    }
    puts("PASS absent, unrelated or ambiguous player hit sources reach the original event once");
    for(int i=0;i<6;++i) {
        Setup();
        switch(i) {
            case 0:s.badDamage=true;break;
            case 1:s.damage.kind=kUndefined;break;
            case 2:s.damage=Real(0);break;
            case 3:s.damage=Real(-3);break;
            case 4:s.damage=Real(std::numeric_limits<double>::infinity());break;
            case 5:s.damage.kind=kBool;break;
        }
        Swing();CHECK(s.calls==1 && !s.writes);
    }
    puts("PASS missing, nonnumeric, nonpositive and infinite damage is never rewritten");
}
void Rooms() {
    Setup();s.boolZone=true;Frame(&s.host);
    CHECK(meter.running && fight.enabled && hostId==s.host.id);
    s.zone=1;Frame(&s.host);
    CHECK(!meter.running && !fight.enabled && !hostId);
    for(int room=8;room<=24;++room) {
        Setup();s.room=room;Frame(&s.host);
        const bool ok=room==8 || (room>=14 && room<=17);
        CHECK((hostId!=0)==ok && meter.running==ok && fight.enabled==ok);
    }
    for(int i=0;i<5;++i) {
        Setup();
        switch(i) {
            case 0:s.zone=1;break;
            case 1:s.zone=-1;break;
            case 2:s.death=true;break;
            case 3:s.travel=287;break;
            case 4:s.travel=324;break;
        }
        Frame(&s.host);
        CHECK(!hostId && !meter.running && !fight.enabled && s.records==1);
        Swing();CHECK(s.calls==1 && !s.writes);
    }
    puts("PASS islands and four dungeon rooms participate, Void, menus, Galaxy, death and both transitions opt out");
    for(int i=0;i<4;++i) {
        Setup();
        if(i==0)s.down=true;
        if(i==1)s.partner.hp=0;
        if(i==2)s.present=false;
        if(i==3)s.active=false;
        Frame(&s.host);
        Swing();CHECK(!s.writes && !fight.enabled && meter.sample.p1Hits==1);
    }
    Setup();s.room=14;Swing();CHECK(s.calls==1 && !s.writes);
    puts("PASS a downed or missing partner, solo and a pending room change leave direct damage unchanged");
    for(int i=0;i<5;++i) {
        Setup(true);
        Applied(2,s.enemy.id,36,&s.enemy,90,80);
        CHECK(fight.Extra(1,s.enemy.id,36,&s.enemy)==50);
        switch(i) {
            case 0:s.room=17;break;
            case 1:s.host.id=120;break;
            case 2:s.config.combat.boss=75;break;
            case 3:s.down=true;break;
            case 4:s.present=false;break;
        }
        Frame(&s.host);
        s.down=false;s.present=true;Frame(&s.host);Swing();
        CHECK(fight.enabled && s.calls==1 && !s.writes && s.seen==15);
    }
    puts("PASS room, player, rules, downed state and partner loss invalidate recent joint hits");
}
void Mining() {
    using namespace coop::mining;
    Setup();s.config.combat={};s.config.measure=0;s.config.xpPace=2;Frame(&s.host);
    CHECK(!fight.enabled && !meter.running && tags.pace==2);
    s.enemy.kind=85;s.box.kind=119;
    auto strike=[](){s.leaf.name="gml_Script_HandleMiningRods";event(&s.enemy,&s.box,0);};
    auto match=[](){s.leaf.name="gml_Object_parObject_Destroy_0";return tags.Consume(&s.enemy,2);};
    s.hp=0;strike();Frame(&s.host);
    CHECK(match() && !match() && s.calls==1 && !s.writes);
    s.hp=5;strike();CHECK(!match());
    s.hp=-1;s.box.kind=22;strike();CHECK(!match());
    s.box.kind=119;s.leaf.name="gml_Script_DustSpawn";event(&s.enemy,&s.box,0);CHECK(!match());
    s.badHp=true;strike();s.badHp=false;CHECK(!match());
    puts("PASS only a confirmed lethal mining-rod event marks the resource with combat and logging disabled");
    for(int i=0;i<8;i++){
        Setup();s.hp=-1;s.box.kind=119;strike();
        switch(i){
            case 0: Frame(&s.host);Frame(&s.host);break;
            case 1: ++s.enemy.id;break;
            case 2: ++s.enemy.kind;break;
            case 3: world=Real(2);break;
            case 4: s.room=14;break;
            case 5: s.active=false;Frame(&s.host);break;
            case 6: s.zone=1;Frame(&s.host);break;
            case 7: s.config.xpPace=1;Frame(&s.host);break;
        }
        CHECK(!match());world=Real(1);
    }
    puts("PASS slot, target, room, party and pace boundaries invalidate stale mining credits");
    Setup();
    CInstance trees[64]{};
    for(auto& tree:trees){tree.id=401+int(&tree-trees);tree.kind=85;tags.Mark(&tree,tree.id,85);}
    s.leaf.name="gml_Object_parObject_Destroy_0";Frame(&s.host);
    for(auto& tree:trees)CHECK(tags.Consume(&tree,2) && !tags.Consume(&tree,2));
    puts("PASS 64 concurrent rod kills stay separate and each award is consumed once");

    for(bool joined:{false,true}) {
        Setup();s.active=joined;s.config.xpPace=0;Frame(&s.host);
        CHECK(tags.enabled && !tags.pace && meter.running && meter.joined==joined);
        s.hp=0;s.enemy.kind=85;s.box.kind=119;strike();Frame(&s.host);
        s.leaf.name="gml_Object_parHerb_Destroy_0";
        CHECK(tags.Consume(&s.enemy,0) && !tags.Consume(&s.enemy,0));
        strike();s.active=!joined;Frame(&s.host);
        s.leaf.name="gml_Object_parObject_Destroy_0";
        CHECK(!tags.Consume(&s.enemy,0));
        strike();s.config.measure=0;Frame(&s.host);
        CHECK(!tags.enabled && !tags.last);
        strike();CHECK(!tags.last);
        s.config.measure=1;s.room=14;Frame(&s.host);
        CHECK(meter.running && !tags.enabled);
    }
    Setup();s.hp=0;s.enemy.kind=85;s.box.kind=119;strike();
    s.config.measure=0;Frame(&s.host);
    CHECK(match() && !meter.running);
    puts("PASS normal and solo attribution is opt-in on islands and toggling the meter preserves gameplay tags");
}
void Combat() {
    Setup();
    s.damage.kind=kInt32;s.damage.i32=15;s.damage.flags=41;
    const auto saved=s.damage;
    Swing();
    CHECK(s.seen==10 && s.hp==90 && s.writes==2 && !std::memcmp(&saved,&s.damage,sizeof saved));
    CHECK(meter.sample.p1Hits==1 && meter.sample.p1Damage==10);
    s.leaf.name="gml_Script_UseSword";s.enemy.kind=35;Swing();CHECK(s.seen==12);
    frame=nullptr;s.enemy.kind=27;event(&s.enemy,&s.box,0);CHECK(s.seen==10);
    s.enemy.kind=obj::parEnemy;event(&s.enemy,&s.box,0);CHECK(s.seen==12);
    CHECK(s.calls==4 && s.writes==8 && meter.sample.p1Damage==44);
    CHECK(meter.sample.scaled[0]==4 && meter.sample.bossHits[0]==2 && meter.sample.bossDamage[0]==20);
    CHECK(!meter.sample.scaled[1] && !meter.sample.bossHits[1]);
    puts("PASS pickaxe, sword and hitbox scale only direct damage, restore the typed original and measure actual loss");
    Setup(true);
    Swing();CHECK(s.seen==15 && !s.writes);
    CHECK(fight.Extra(2,s.enemy.id,36,&s.enemy)==50);
    Applied(2,s.enemy.id,36,&s.enemy,90,90);
    Swing();CHECK(s.seen==15 && !s.writes);
    Applied(2,s.enemy.id,36,&s.enemy,70,60);
    for(int i=0;i<180;++i) Frame(&s.host);
    Swing();CHECK(s.seen==10 && meter.sample.hits==1);
    Applied(2,s.enemy.id,36,&s.enemy,50,40);
    for(int i=0;i<181;++i) Frame(&s.host);
    Swing();CHECK(s.seen==15 && s.writes==2);
    puts("PASS shared target scales after real partner damage through step 180 and expires on step 181");
    Setup();s.immune=true;Swing();CHECK(s.hp==100 && !meter.sample.p1Hits);
    s.immune=false;s.hp=3;Swing();CHECK(s.hp==-7 && meter.sample.p1Damage==3);
    Setup();s.hp=6;s.vanish=true;Swing();
    CHECK(s.noEnemy && meter.sample.p1Hits==1 && meter.sample.p1Damage==6);
    puts("PASS immune enemies do not count and observed damage stops at zero HP on overkill or removal");
    Setup();s.replace=true;Swing();CHECK(!meter.sample.p1Hits && s.writes==2);
    Setup();s.swapHost=true;Swing();CHECK(s.writes==1);
    puts("PASS reused target and player IDs cannot receive the old target measurement or a stale damage restore");
    Setup();s.reenter=true;Swing();
    CHECK(s.calls==2 && s.writes==2 && s.hp==90 && meter.sample.p1Hits==1);
    Fault();CHECK(s.writes==4 && ToReal(s.damage)==15 && meter.sample.p1Hits==1);
    Swing();CHECK(s.writes==6 && s.hp==80 && meter.sample.p1Damage==20);
    puts("PASS nested dispatch scales once and a simulated native exception restores damage and clears the guard");
    Setup();s.loseHp=true;Swing();
    CHECK(s.hp==90 && s.writes==2 && !meter.sample.p1Hits && !meter.sample.p1Damage);
    puts("PASS a failed read after the hit cannot look like lethal damage");
}
void Team() {
    Setup(true);
    Applied(2,s.enemy.id,36,&s.enemy,100,99);
    s.immune=true;Swing();CHECK(s.seen==14.5 && s.hp==100);
    s.immune=false;Swing();CHECK(s.seen==14.5 && s.hp==85.5);
    Swing();CHECK(s.seen==15 && s.hp==70.5 && s.writes==4);
    CHECK(meter.sample.scaled[0]==1 && meter.sample.bossHits[0]==2 && meter.sample.bossDamage[0]==29.5);
    End();CHECK(std::strstr(s.last,"p1Scaled=1 p2Scaled=0 p1BossHits=2 p2BossHits=1 p1BossDamage=29.5000 p2BossDamage=1.0000"));
    puts("PASS one light hit can only reduce one strong hit and immunity cannot spend it");
    Setup(true);
    auto& e=s.enemy;
    Applied(1,e.id,36,&e,100,99);
    CHECK(fight.Amount(15,2,e.id,36,&e)==14.5);
    CHECK(fight.Amount(15,2,e.id,36,&s.replacement)==15);
    CHECK(fight.Amount(15,2,e.id,27,&e)==15);
    CHECK(fight.Amount(15,2,e.id+128,36,&e)==15);
    Applied(1,e.id,27,&e,1,0);
    CHECK(fight.Amount(15,2,e.id,36,&e)==14.5);
    Applied(2,e.id,36,&e,1,0);
    CHECK(fight.Amount(15,2,e.id,36,&e)==15);
    puts("PASS P2 gets the same cap and a different enemy, cache collision or stale death cannot spend the hit");
    for(int extra=25;extra<=100;extra+=25)
    for(int one=1;one<=32;one*=2)
    for(int two=1;two<=32;two*=2)
    for(int gap1 : {1,4,181})
    for(int gap2 : {1,4,181}) {
        Fight f;
        const Rules r{extra,extra,1,12};
        double solo[2]{},sum=0;
        for(int i=0;i<365;++i) {
            f.Begin(r,8,true);
            for(int seat=1;seat<=2;++seat) {
                if(i%(seat==1?gap1:gap2)) continue;
                const double base=seat==1?one:two;
                const double hit=f.Amount(base,seat,e.id,36,&e);
                CHECK(hit>0 && hit<=base && hit>=base/(1.+extra/100.));
                solo[seat-1]+=base;sum+=hit;
                f.Hit(seat,e.id,36,&e,100,100-hit);
                CHECK(sum+1.e-7>=solo[0] && sum+1.e-7>=solo[1] && sum<=solo[0]+solo[1]+1.e-7);
            }
        }
    }
    puts("PASS 1296 simulated melee combinations stay between the stronger solo and the unscaled pair");
}
int spawns=0;
yyc::RValue* __cdecl MockSingle(CInstance*,CInstance*,RValue* out,int argc,RValue** args) {
    CHECK(argc==0 && !args);
    ++spawns;
    *out=Real(s.enemy.id);
    return out;
}
yyc::RValue* __cdecl MockSpawn(CInstance* first,CInstance* other,RValue* out,int argc,RValue** args) {
    ++spawns;
    return coop::growth::Survey<1>(first,other,out,argc,args);
}
void Growth() {
    namespace g=coop::growth;
    Setup();s.enemy.id=100050;s.leaf.name="gml_Object_Test_Step_0";
    g::originals[0]=MockSpawn;g::originals[1]=MockSingle;
    RValue out{};
    auto call=[&](){CHECK(g::Survey<0>(&s.host,&s.host,&out,0,nullptr)==&out && ToReal(out)==s.enemy.id);};
    call();CHECK(spawns==2 && !s.records);
    g::installed=true;call();
    CHECK(spawns==4 && s.records==1 && std::strstr(s.last,"source=gml_Object_Test_Step_0 result=live object=36"));
    s.leaf.name="gml_not a valid name";
    s.enemy.id=kNoOne;call();
    CHECK(spawns==6 && s.records==2 && std::strstr(s.last,"source=unknown result=none"));
    puts("PASS study observes one outer call, handles noone and never changes the native result");
    s.room=14;Frame(&s.host);
    int prior=s.records;call();CHECK(s.records==prior && spawns==8);
    s.room=kRoomGame;Frame(&s.host);
    prior=s.records;
    for(int i=0;i<270;++i) call();
    CHECK(spawns==548 && s.records==prior+257 && !g::budget);
    puts("PASS study skips dungeons and limits samples without suppressing native calls");
}
void Measurement() {
    Setup();
    meter.XP(9.25,9.25,true);
    meter.XP(9,5);
    meter.XP(1,0);
    for(int i=1;i<3600;++i) Frame(&s.host);
    CHECK(!s.records && meter.sample.steps==3600);
    Frame(&s.host);
    CHECK(s.records==1 && std::strstr(s.last,"steps=3600 ") && meter.sample.steps==1);
    CHECK(std::strstr(s.last,"xpBase=19.2500 xpAward=14.2500 ") &&
          std::strstr(s.last,"rodAwards=1 rodXp=9.2500"));
    CHECK(!meter.sample.rodAwards && !meter.sample.rodXp);
    s.config.combat=presets[2];Frame(&s.host);
    CHECK(s.records==2 && std::strstr(s.last,"preset=custom-25-50-0-12 steps=1 "));
    CHECK(std::strstr(s.last,"rodAwards=0 rodXp=0.0000"));
    s.config.xpPace=0;Frame(&s.host);
    CHECK(s.records==3 && std::strstr(s.last,"preset=balanced steps=1 "));
    End();End();CHECK(s.records==4 && std::strstr(s.last,"pace=0 preset=balanced steps=1 "));
    puts("PASS minute boundary, custom settings, pace changes and repeated shutdown never mix or double count intervals");
    Setup();s.active=false;Frame(&s.host);
    CHECK(s.records==1 && meter.running && !meter.joined);
    Swing();CHECK(!s.writes && s.hp==85 && meter.sample.p1Damage==15);
    End();CHECK(s.records==2 && std::strstr(s.last,"mode=solo pace=0 preset=original steps=1"));
    CHECK(std::strstr(s.last,"p1Hits=1 p1Damage=15.0000"));
    Setup();s.config.measure=0;Frame(&s.host);Swing();
    CHECK(!meter.running && s.records==1 && s.seen==10);
    s.config.combat={};s.config.xpPace=0;Frame(&s.host);Swing();
    CHECK(!hostId && !meter.running && !fight.enabled && s.seen==15 && s.records==1);
    puts("PASS switching to solo flushes the co-op interval, measuring is optional and disabling both tears down");
}
}
int main() {
    using namespace sim;
    CHECK(!Install());
    s.config.measure=1;Frame(&s.host);CHECK(!meter.running && !hostId);
    reject=false;CHECK(Install() && event);
    puts("PASS failed installation keeps measurement inactive and a fake hook captures production event_user");
    Setup();
    s.leaf.name="gml_Object_parObject_Step_0";
    event(&s.box,&s.box,1);CHECK(s.calls==0);
    event(&s.enemy,&s.enemy,1);CHECK(s.calls==1);
    s.acting=true;event(&s.box,&s.box,1);CHECK(s.calls==2);
    s.acting=false;s.active=false;event(&s.box,&s.box,1);CHECK(s.calls==3);
    s.active=true;s.leaf.name="gml_Object_luiManager_Other_10";
    event(&s.box,&s.box,1);CHECK(s.calls==4);
    puts("PASS native P1 station routing excludes scripted, guest, solo and unsupported events");
    Guards();Rooms();Mining();Combat();Team();Measurement();Growth();
    return 0;
}
