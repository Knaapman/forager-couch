#include "couch_combat.h"
#include "couch_xp.h"
#include "couch_sample.h"
#include "couch.h"
#include "couch_home.h"
#include "couch_items.h"
#include "puppet.h"
#include "MinHook.h"
#include <cstring>
#include <limits>

namespace coop::balance {
namespace {
using namespace yyc;
// Same event_user and sword hitbox as upstream sync_hits.cpp. No controller,
// projectile, environment or companion assumptions from the network mod.
constexpr uint32_t eventUser=0x016F2D00, isVoidZone=0x00834630;
constexpr int swordBox=300, dmg=0x197;
using Event=void(__cdecl*)(CInstance*,CInstance*,int);
Event original=nullptr;
thread_local bool inside=false;

bool InWorld(CInstance* first,int room) {
    if(room!=kRoomGame) return room>=14 && room<=17;
    RValue answer{};answer.kind=kUndefined;
    At<ScriptFn>(isVoidZone)(first,first,&answer,0,nullptr);
    const bool world=(IsNumber(answer) || (answer.kind&kKindMask)==kBool) && ToReal(answer)==0;
    Free(&answer);
    return world;
}
bool PlayerHit(CInstance* first,CInstance* other,const StackFrame* frame) {
    if(!other || !first) return false;
    if(other!=first) return GetBuiltinReal(other,va::YYVar_object_index)==swordBox;
    return frame && frame->name && (!std::strcmp(frame->name,"gml_Script_UsePickaxe") ||
                                    !std::strcmp(frame->name,"gml_Script_UseSword"));
}
double Hp(int id) {
    RValue hp{};
    const double n=GetVar(id,slot::hp,&hp) && IsNumber(hp)?ToReal(hp):std::numeric_limits<double>::quiet_NaN();
    Free(&hp);
    return n;
}
// Keep both seats on the same effective damage rule. Only the single hit
// sees a scaled player damage value. Never change a target's HP or max HP.
void __cdecl Strike(CInstance* target,CInstance* other,int n) {
    // At reduced pace this also runs with measurement off. Dust particles
    // can have the same owner but a different caller.
    // parObject's interaction has already resolved the selected object.
    // Other_11 dispatched directly by the full-menu shortcut bypasses this
    // path. The Step event's "other" can be the station itself.
    if(n==1 && !inside && target && couch::Active() && !puppet::IsActing()) {
        const auto* caller=TopFrame();
        if(caller && caller->name && !std::strcmp(caller->name,"gml_Object_parObject_Step_0")) {
            if(GetBuiltinReal(target,va::YYVar_object_index)==79 &&
               !couch_items::ClaimPet(int(GetBuiltinReal(target,va::YYVar_id)))) return;
            if(couch_items::HostStation(target)) return;
        }
    }
    if(n==0 && !inside && target && other && mining::tags.enabled) {
        const auto* caller=TopFrame();
        if(caller && caller->name && !std::strcmp(caller->name,"gml_Script_HandleMiningRods") &&
           GetBuiltinReal(other,va::YYVar_object_index)==119 && !IsDeactivated(target)) {
            const int id=int(GetBuiltinReal(target,va::YYVar_id));
            if(id>0 && FindInstance(id)==target) {
                const double hp=Hp(id);
                if(std::isfinite(hp) && hp<=0)
                    mining::tags.Mark(target,id,int(GetBuiltinReal(target,va::YYVar_object_index)));
            }
        }
    }
    if(n!=0 || inside || !target || !other || hostId<=0 ||
       (!fight.enabled && !meter.running) || puppet::IsActing())
        return original(target,other,n);
    const int firstId=hostId;
    auto* first=FindInstance(firstId);
    if(!first || IsDeactivated(first) || !PlayerHit(first,other,TopFrame()) ||
       IsDeactivated(target) || GetBuiltinReal(first,va::YYVar_object_index)!=obj::player)
        return original(target,other,n);
    const int kind=int(GetBuiltinReal(target,va::YYVar_object_index));
    if(kind!=obj::parEnemy && !(kind>0 && kind!=obj::player &&
        CallReal(target,"object_is_ancestor",{double(kind),obj::parEnemy})==1))
        return original(target,other,n);
    const int id=int(GetBuiltinReal(target,va::YYVar_id));
    if(id<=0 || FindInstance(id)!=target) return original(target,other,n);
    const double before=Hp(id);
    if(!(before>0) || !std::isfinite(before)) return original(target,other,n);
    const bool scale=fight.enabled && couch::Active() && !couch::P1Down() &&
        (party::Extended() || home::Data().hp>0) && fight.room==int(GetBuiltinReal(first,va::YYVar_room)) &&
        fight.Extra(1,id,kind,target)>0;
    RValue saved{};
    bool changed=false;
    inside=true;
    __try {
        if(scale && GetVar(firstId,dmg,&saved) && IsNumber(saved)) {
            const double base=ToReal(saved);
            const double amount=fight.Amount(base,1,id,kind,target);
            if(amount<base) {
                auto value=Real(amount);
                changed=true;
                SetVar(firstId,dmg,&value);
            }
        }
        original(target,other,n);
    } __finally {
        inside=false;
        if(changed && FindInstance(firstId)==first) SetVar(firstId,dmg,&saved);
        Free(&saved);
    }
    const auto* remaining=FindInstance(id);
    if(remaining && remaining!=target) return;
    if(remaining && (IsDeactivated(target) || GetBuiltinReal(target,va::YYVar_object_index)!=kind)) return;
    Applied(1,id,kind,target,before,remaining?Hp(id):0.,changed);
}
} // namespace

void Frame(yyc::CInstance* first) {
    const auto& c=home::Config();
    const bool coop=couch::Active();
    if(coop) couch_xp::team.Pace(c.xpPace);
    const int rate=coop && (c.xpPace==1 || c.xpPace==2)?c.xpPace:0;
    if(!ready || (!c.measure && !rate && (!coop || !(c.combat.normal || c.combat.boss)))) {
        if(hostId || meter.running || fight.enabled) End();
        return;
    }
    const int room=int(yyc::GetBuiltinReal(first,yyc::va::YYVar_room));
    if(couch::NativeDeathActive() || !InWorld(first,room) ||
       yyc::CallReal(first,"instance_exists",{287.}) || yyc::CallReal(first,"instance_exists",{324.})) {
        End();return;
    }
    const int id=int(yyc::GetBuiltinReal(first,yyc::va::YYVar_id));
    if(hostId && (hostId!=id || fight.room!=room || (coop!=meter.joined && meter.running))) End();
    hostId=id;
    mining::tags.Begin(room==kRoomGame?rate:0,room==kRoomGame && c.measure!=0);
#ifdef COUCH_FOUR
    static auto lastParty=party::revision;
    if(lastParty!=party::revision){fight.Clear();lastParty=party::revision;}
    int standing=(!couch::P1Down())?1:0;
    for(int i=2;i<=4;++i) if(party::Joined(i) && home::Data(i).hp>0 &&
        puppet::Instance(net::PeerId(i-1))) ++standing;
    fight.Begin(c.combat,room,coop && standing>=2);
    meter.Step(c.measure!=0,coop,c.xpPace,c.combat,party::Mask());
#else
    const bool up=coop && !couch::P1Down() && home::Data().hp>0 &&
                  puppet::Instance(couch::kPeer);
    fight.Begin(c.combat,room,up);
    meter.Step(c.measure!=0,coop,c.xpPace,c.combat);
#endif
}
bool Install() {
    ready=MH_CreateHook(yyc::At<void*>(eventUser),reinterpret_cast<void*>(&Strike),
                        reinterpret_cast<void**>(&original))==MH_OK;
    return ready;
}
} // namespace coop::balance
