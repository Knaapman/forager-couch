#include "party_seats.h"
#include "couch_actor.h"
#include "couch_dig.h"
#include "couch_tools.h"
#include "couch.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include "log.h"
#include "couch_sample.h"
#include "puppet.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace coop::actor {
namespace {
using namespace yyc;
using namespace couch_tools;
Tool current{yyc::kNoOne, Pick, 1, "melee"};
struct Shot { double x=0, y=0, tx=0, ty=0; int frames=0; Kind kind=Bow; };
Shot shot;
std::array<Shot,2> flanks{};
int period=27;
bool quiver=false, wings=false, scepter=false;
struct Arc { double x=0, y=0, ax=0, ay=0; int frames=0; };
Arc arc;
bool swinging = false;
int warning = 0, retryAmmo=0;

constexpr int kDamage = 0x197, kKilledByPlayer = 0x5DF;
constexpr uint32_t kRoomSpeed = 0x01AD8750;
constexpr uint32_t kDmgPlayer = 0x00727030; // emotes::HurtLocal
constexpr int kObject = 80, kHerb = 81;
constexpr int kBoss=24,kSlimeKing=27,kToxicGuardian=45;
constexpr uint32_t kVisible=0x01AD8C80; // CanHit checks the instance's visible flag.
bool Boss(int object) {
    // Both sigil bosses derive from parEnemy directly, not parBoss.
    return balance::Boss(object);
}
bool Enemy(CInstance* actor,int object) {
    return object==obj::parEnemy || (object>0 && object!=obj::player &&
           CallReal(actor,"object_is_ancestor",{double(object),obj::parEnemy})==1);
}
bool Attackable(CInstance* target,int object) {
    // Keep targeting and side effects off hidden phases, including when
    // another member of a volley just changed the encounter.
    return !Boss(object) || GetBuiltinReal(target,kVisible)==1;
}
bool ReadHealth(int id,double& n) {
    RValue hp{};
    const bool valid=GetVar(id,slot::hp,&hp) && IsNumber(hp) && std::isfinite(ToReal(hp));
    if(valid) n=ToReal(hp);
    Free(&hp);
    return valid;
}
double Health(int id) {
    double n=0;
    ReadHealth(id,n);
    return n;
}

void FriendlyHit(CInstance* p1) {
    // Don't end the world with an accidental team hit.
    const int id = static_cast<int>(GetBuiltinReal(p1, va::YYVar_id));
    const double hp = Health(id);
    if (hp < 2) return; // Native defeat starts below one full heart.
    RValue dmg = Real(1), result{};
    RValue* args[] = {&dmg};
    At<ScriptFn>(kDmgPlayer)(p1,p1,&result,1,args);
    Free(&result);
    if (FindInstance(id)) Log("couch: friendly hit P%d -> P1 hp %.1f -> %.1f",party::Seat(),hp,Health(id));
}

// Native objPlayer Step_2 adds Combat to dmg before User 0 reads it.
// P2 skips that step and supplies its own tool damage for this strike.
struct Perks {
    bool combat=false, ballistics=false, renewal=false;
};
Perks Skills(CInstance* p1) {
    auto* global=GlobalVar(slot::skillUnlocked);
    if(!global || (global->kind & kKindMask)!=kArray) return {};
    auto skills=*global; // Borrowed from the current save.
    RValue len{};
    const bool ok=CallBuiltin("array_length_1d",p1,1,&skills,&len) && IsNumber(len);
    const double n=ok?ToReal(len):0;
    Free(&len);
    if(!(n>=64 && n<=512 && n==std::floor(n))) return {};
    const auto learned=[&](int i) {
        const auto v=ArrayElement(&skills,i);
        return IsNumber(v) && ToReal(v)==2;
    };
    return {learned(52),learned(40),learned(56)};
}

// SpiritOrbAllocation raises the saved player's wrath by a quarter.
// The live dmg field also includes the active tool and temporary effects,
// which must not transfer just because P1 changes their selection.
double Wrath(CInstance* p1) {
    RValue stat{};
    const int id=int(GetBuiltinReal(p1,va::YYVar_id));
    const double n=GetVar(id,0x903,&stat) && IsNumber(stat)?ToReal(stat):0.;
    Free(&stat);
    return n>=0 && n<=1.e6?n:0.;
}

// Player Step_2 asks ItemGet(ToolSelected(),8) for base damage.
// P2's tool can differ, so ask the same read-only item table directly.
double ToolDamage(CInstance* p1) {
    if(current.id==kNoOne) return 1.;
    RValue item=Real(current.id),field=Real(8),out{};
    RValue* args[]={&item,&field};
    At<ScriptFn>(0x006C5F10)(p1,p1,&out,2,args);
    const double n=IsNumber(out)?ToReal(out):0.;
    Free(&out);
    if(n>0 && n<=10000) return n;
    // Unknown or missing field: use conservative starter values.
    return current.id==115?1.5:1.;
}

int ReadPeriod(int first,int gloves) {
    // ItemGet Step_1 changes the *saved* atkSpd as each glove is made.
    // The permanent stat already accounts for gloves, never apply twice.
    RValue stat{};
    const double n=GetVar(first,0x7d,&stat) && IsNumber(stat)?ToReal(stat):0.;
    Free(&stat);
    if(n>=1 && n<=120) return int(std::ceil(n-1.e-6));
    return int(std::ceil(27.-2.7*std::clamp(gloves,0,8)));
}

void OnKill(CInstance* p2,bool renewal) {
    auto& p=home::Data();
    if(p.hp<=0 || puppet::Instance(couch::GuestPeer())!=p2) return;
    // parEnemy Destroy uses 10% of max energy for Renewal. PlayerFind
    // points at a drawing puppet during the native event. P2's persistent
    // health and energy are separate from that instance's dummy values.
    const auto hp=p.hp,energy=p.energy;
    if(renewal && p.energy<p.energyMax)
        p.energy=(std::min)(p.energyMax,p.energy+.1f*p.energyMax);
    if(wings && p.hp<p.hpMax) {
        const double roll=CallReal(p2,"random",{100});
        if(roll>=0 && roll<30) p.hp=(std::min)(p.hpMax,p.hp+1);
    }
    if(p.hp!=hp || p.energy!=energy) home::Dirty();
}

void NativeHit(CInstance* p2, CInstance* target, int actorId, RValue* prior) {
    puppet::BeginActing(couch::GuestPeer());
    __try {
        PerformEvent(target, p2, kEvOther, kEvUser0);
    } __finally {
        puppet::EndActing();
        if(prior && FindInstance(actorId)==p2) SetVar(actorId,kDamage,prior);
    }
}

// Match sync_hits::ApplyHit's native User 0, without the network side effects.
void Damage(CInstance* p2, int id, double amount, bool renewal=false,bool melee=true) {
    CInstance* target = FindInstance(id);
    if (!target || IsDeactivated(target)) return;
    const double before = Health(id);
    if (before <= 0) return;
    const double x=GetBuiltinReal(target,va::YYVar_x), y=GetBuiltinReal(target,va::YYVar_y);
    const double object=GetBuiltinReal(target,va::YYVar_object_index);
    if(!Attackable(target,int(object))) return;
    const bool track=melee && (balance::fight.enabled || balance::meter.running);
    const bool enemy=(renewal || wings || track) && Enemy(p2,int(object));
    const bool reward=(renewal || wings) && enemy;
    const double base=amount;
    if(melee && enemy && balance::fight.enabled && (party::Extended() || !couch::P1Down()) && home::Data().hp>0 &&
       balance::fight.room==int(GetBuiltinReal(p2,va::YYVar_room)))
        amount=balance::fight.Amount(amount,party::Seat(),id,int(object),target);
    RValue timer = Real(GetBuiltinReal(target, kRoomSpeed)), dmg = Real(amount);
    const int actorId=static_cast<int>(GetBuiltinReal(p2,va::YYVar_id));
    RValue prior{};
    const bool restore=GetVar(actorId,kDamage,&prior) && IsNumber(prior);
    SetVar(id, kKilledByPlayer, &timer);
    SetVar(actorId,kDamage,&dmg);
    // Boss overrides of Other_10 apply the shared Destruction skill
    // themselves. No direct HP or phase writes, even on a finishing blow.
    NativeHit(p2,target,actorId,restore?&prior:nullptr);
    Free(&prior);
    auto* remaining=FindInstance(id);
    if(remaining && remaining!=target) return;
    const bool present = remaining!=nullptr;
    double after=0;
    if(present && (IsDeactivated(target) || GetBuiltinReal(target,va::YYVar_object_index)!=object ||
                   !ReadHealth(id,after))) return;
    if(track && enemy) balance::Applied(party::Seat(),id,int(object),target,before,after,amount<base);
    if (after < before) couch_input::Vibrate(party::Seat(),.32f,58);
    if (after <= 0) {
        couch_items::Harvest(x,y);
        if(reward && FindInstance(actorId)==p2) OnKill(p2,renewal);
    }
    // Personal progression is a partner-only track. Keep the vanilla XP
    // reward untouched, and never award a level for hitting an immune target.
    if (!home::Config().progression && after < before) {
        auto& p = home::Data();
        if (p.level < 100) {
            p.xp = (std::min)(p.xp,10*p.level-1) + (after <= 0 ? 3 : 1);
            if (p.xp >= 10*p.level) {
                p.xp -= 10*p.level;
                ++p.level;
                home::Notify("p2 level up");
            }
            home::Dirty();
        }
    }
    Log("couch: P%d hit id=%d tool=%d hp=%.1f -> %.1f%s object=%d",party::Seat(),id, current.id, before,
        after, present ? "" : " destroyed",int(object));
}
struct Preview {
    int target=0, delay=0, tool=0;
    float x=0, y=0, ax=0, ay=0;
    double cx=0, cy=0;
    ULONGLONG updated=0;
    bool danger=false,explicitAim=false,checkAlly=false;
    double allyX=0,allyY=0;
    int parent=0;
    CInstance* resource=nullptr; // identity only. Never dereference this cached address.
};
Preview preview;
#ifdef COUCH_FOUR
CInstance* markers[5]{};
#endif
bool objectLayer=false,herbLayer=false;
int host=0;
#ifdef COUCH_FOUR
party::GuestBank couch_actorcurrentSeats(current,shot,flanks,period,quiver,wings,scepter,arc,swinging,warning,retryAmmo,preview,host);
#endif

// Both prediction and the attack use this selection. The attack always
// queries the live world independently of the throttled display cache.
bool Clear(CInstance* self,double x,double y,double tx,double ty,int except=0,bool barriers=false) {
    const auto solid=CallReal(self,"collision_line",{x,y,tx,ty,271,1,1});
    if(solid>0 && solid!=except) return false;
    if(!barriers && GetBuiltinReal(self,va::YYVar_room)==kRoomGame) return true;
    const auto wall=CallReal(self,"collision_line",{x,y,tx,ty,195,1,1});
    return wall<=0 || wall==except;
}
struct SwingTarget {
    int id=0,object=0;
    double score=0, x=0, y=0;
    bool puzzle=false;
    int parent=0;
};
struct SwingHits {
    std::array<SwingTarget,4> list{};
    int count=0;
    void Add(SwingTarget t,int limit) {
        // Keep the best aimed candidate first. Prefer enemies to vegetation
        // on swords that can cut both. One resource per pickaxe swing.
        int i=0;
        while(i<count && list[i].score<=t.score) ++i;
        if(i>=limit) return;
        if(count<limit) ++count;
        for(int j=count-1;j>i;--j) list[j]=list[j-1];
        list[i]=t;
    }
};
// Test the native boss mask toward the tip of the swing. A wall behind
// the contact point can obstruct the boss's origin without blocking a hit.
bool MeleeContact(CInstance* actor,CInstance* target,int id,int object,
                  double x,double y,double tx,double ty,double& cx,double& cy) {
    if(!Boss(object)) return true;
    const auto left=GetBuiltinReal(target,va::YYVar_bbox_left);
    const auto right=GetBuiltinReal(target,va::YYVar_bbox_right);
    const auto top=GetBuiltinReal(target,va::YYVar_bbox_top);
    const auto bottom=GetBuiltinReal(target,va::YYVar_bbox_bottom);
    if(!(left<=right && top<=bottom)) return false;
    const double u=std::clamp(tx,left,right),v=std::clamp(ty,top,bottom);
    if(CallReal(actor,"collision_line",{x,y,u,v,double(object),1,1})==id) {cx=u;cy=v;}
    return true;
}
SwingHits MeleeTargets(CInstance* p2, float x, float y, float ax, float ay) {
    const bool sword=current.kind==Sword;
    // sync_hits.cpp documents objSwordCollision hitting plants and rocks
    // with the cosmic sword. Keep the same ability on its nuclear upgrade.
    const bool cut=sword && (current.id==284 || current.id==304);
    const double reach=sword?36:30;
    const double tx=x+16.*ax, ty=y+16.*ay;
    SwingHits hits;
    // A single nearest object can be a station, an already broken
    // resource, or just beyond reach. Probe a small fan to find a valid
    // alternative. Deduplicate before applying any native event so a
    // destroyed object can never be hit twice by a second probe.
    int visited[30]{};
    int count=0;
    auto candidate=[&](int parent, double u, double v){
        const int id = int(CallReal(p2,"instance_nearest",{u,v,double(parent)}));
        if (id<=0 || count>=30 || std::find(visited,visited+count,id)!=visited+count) return;
        visited[count++]=id;
        CInstance* target = FindInstance(id);
        if (!target || IsDeactivated(target)) return;
        const double object = GetBuiltinReal(target, va::YYVar_object_index);
        if ((parent==obj::parEnemy && !Enemy(p2,int(object))) || !Attackable(target,int(object)) ||
            object == obj::parStructure ||
            CallReal(p2,"object_is_ancestor",{object,obj::parStructure})) return;
        const double ox=GetBuiltinReal(target,va::YYVar_x),oy=GetBuiltinReal(target,va::YYVar_y);
        double cx=ox,cy=oy-2;
        if(!MeleeContact(p2,target,id,int(object),x,y-2,tx,ty-2,cx,cy)) return;
        const double dx=cx-x,dy=cy-(y-2);
        const double score=std::hypot(dx-16*ax,dy-16*ay);
        const double distance=std::hypot(dx,dy);
        if(!(distance<=reach) || Health(id)<=0) return;
        if(sword) {
            if(distance>5 && dx*ax+dy*ay<.5*distance) return;
        } else if(score>=23) return;
        if(!Clear(p2,x,y-2,x+dx,y+dy-2,id)) return;
        hits.Add({id,int(object),score+(cut && (parent==kHerb || parent==kObject)?40:0),ox,oy,false,parent},sword?4:1);
    };
    for (const int parent : {obj::parEnemy, kHerb, kObject}) {
        if (sword && !cut && parent!=obj::parEnemy) continue;
        candidate(parent,tx,ty);
        candidate(parent,x,y);
        candidate(parent,x+ax*28,y+ay*28);
        candidate(parent,tx-ay*12,ty+ax*12);
        candidate(parent,tx+ay*12,ty-ax*12);
        if (sword) {
            for(double side:{-1.,1.}) {
                candidate(parent,x+24*ax-side*ay*19,y+24*ay+side*ax*19);
                candidate(parent,x+12*ax-side*ay*22,y+12*ay+side*ax*22);
            }
        }
    }
    // A group of adds can occupy every nearest-enemy probe. Independently
    // check boss masks without changing a sword's four-target cap.
    for(int group:{kBoss,kSlimeKing,kToxicGuardian}) candidate(group,tx,ty);
    return hits;
}

struct Impact {
    double x,y,distance;
    int target;
    bool blocked;
};
struct Flight {
    std::array<SwingTarget,8> hits{};
    int count=0;
    bool pierce=false;
    void Add(SwingTarget t) {
        if(count>=int(hits.size())) return;
        for(int i=0;i<count;++i) if(hits[i].id==t.id) return;
        hits[count++]=t;
    }
};
// Rod casts use the same camera-independent aim vector as the bow. Only
// touch existing, finite timers. The object's native step decides whether
// to thaw or charge, and remains responsible for doors, loot and rewards.
// See upstream puzzles.cpp (kKinds) and shots.cpp (kSlotFreeze).
constexpr int kFreeze=0x443,kBurn=0xD7,kWatcher=0x565,kElectrified=0x1D2;
bool Timer(int id,int key,double& result) {
    RValue value{};
    const bool ok=GetVar(id,key,&value) && IsNumber(value) &&
        std::isfinite(ToReal(value)) && ToReal(value)>=0 && ToReal(value)<=1.e6;
    if(ok) result=ToReal(value);
    Free(&value);
    return ok;
}
void Extend(int id,int key,double duration) {
    double previous;
    if(!Timer(id,key,previous) || previous>=duration) return;
    auto value=Real(duration);
    SetVar(id,key,&value);
}
constexpr int kBossKey=75,kSmallFrozen=153,kIceBlock=178,kDoor=209;
bool Meltable(CInstance* actor,int object,int id,double& ice) {
    if(!Timer(id,kFreeze,ice) || ice<=0) return false;
    if(object==kBossKey || object==kSmallFrozen)
        return GetBuiltinReal(actor,va::YYVar_room)==16;
    if(object==kDoor) {
        RValue frozen{};
        const bool valid=GetVar(id,0x447,&frozen) &&
            (IsNumber(frozen) || (frozen.kind&kKindMask)==kBool) && ToReal(frozen)==1;
        Free(&frozen);
        if(!valid) return false;
    }
    return object==kDoor || object==kIceBlock;
}
void Element(CInstance* actor,const SwingTarget& hit) {
    if(!hit.puzzle) {
        if(current.kind==Ice) Extend(hit.id,kFreeze,90);
        if(current.kind==Fire) Extend(hit.id,kBurn,90);
        return;
    }
    if(current.kind==Thunder) {
        if(hit.object==175) Extend(hit.id,kWatcher,30);
        else if(hit.object==193 || hit.object==194) Extend(hit.id,kElectrified,1);
    } else if(current.kind==Ice && hit.object==151) {
        Extend(hit.id,kFreeze,90);
    } else if(current.kind==Fire) {
        double ice;
        if(!Meltable(actor,hit.object,hit.id,ice)) return;
        if(hit.object==kBossKey || hit.object==kSmallFrozen) {
            // These Crystal Cave objects read freeze directly. Unlike the
            // frozen door and block they don't consume a burn timer. Match
            // a 90-unit fire impact and let their next native step unlock
            // interaction. Never set usable, solved, following or loot.
            RValue reduced=Real((std::max)(0.,ice-90.));
            SetVar(hit.id,kFreeze,&reduced);
        } else {
            // The door / block consumes burn to animate its own thaw.
            Extend(hit.id,kBurn,90);
        }
        Log("couch: P%d fire impact object=%d id=%d ice=%.1f",party::Seat(),hit.object,hit.id,ice);
    }
}
SwingTarget PuzzleOnRay(CInstance* p2,double x,double y,double ax,double ay) {
    SwingTarget closest;
    closest.score=145;
    auto consider=[&](int object) {
        // The small boss key's mask starts only two pixels above its
        // origin. A level shot from the same row otherwise sails over it.
        const double lift=object==kBossKey?2.:5.;
        const auto raw=CallReal(p2,"collision_line",{x,y-lift,x+ax*144,y+ay*144-lift,double(object),0,1});
        if(!(raw>0 && raw<2147483647 && raw==std::floor(raw))) return;
        const int id=int(raw);
        auto* t=FindInstance(id);
        if(!t || IsDeactivated(t) || GetBuiltinReal(t,va::YYVar_object_index)!=object) return;
        double ice;
        if(current.kind==Fire && !Meltable(p2,object,id,ice)) return;
        const double tx=GetBuiltinReal(t,va::YYVar_x),ty=GetBuiltinReal(t,va::YYVar_y);
        const double d=(tx-x)*ax+(ty-y+lift)*ay;
        if(!(d>0 && d<closest.score && std::hypot(tx-x,ty-y)<=148)) return;
        if(!Clear(p2,x,y-lift,tx,ty-lift,id,true)) return;
        closest={id,object,d,tx,ty,true};
    };
    if(current.kind==Thunder) for(int object:{175,193,194}) consider(object);
    if(current.kind==Fire) for(int object:{kBossKey,kSmallFrozen,kIceBlock,kDoor}) consider(object);
    if(current.kind==Ice) consider(151);
    return closest;
}
// Aiming samples the same short segments as firing, without spending
// ammunition. Never use a cached prediction to apply actual damage.
Impact Trace(CInstance* p2,double x,double y,double ax,double ay,Flight* path=nullptr) {
    const auto puzzle=PuzzleOnRay(p2,x,y,ax,ay);
    for(int d=4;d<=144;d+=4) {
        const double sx=x+ax*d, sy=y+ay*d-5;
        // Test the segment *before* accepting a radius hit. Otherwise a
        // thin obstacle between samples lets an arrow hit through a wall.
        if(!Clear(p2,sx-ax*4,sy-ay*4,sx,sy,puzzle.id,true))
            return {sx,sy,double(d),0,true};
        if(puzzle.id && d>=puzzle.score) {
            if(path) path->Add(puzzle);
            return {puzzle.x,puzzle.y-5,puzzle.score,puzzle.id,false};
        }
        const int id=int(CallReal(p2,"collision_circle",{sx,sy,4,obj::parEnemy,0,1}));
        auto* e=id>0?FindInstance(id):nullptr;
        if(e && !IsDeactivated(e) && Health(id)>0) {
            const int object=int(GetBuiltinReal(e,va::YYVar_object_index));
            if(!Enemy(p2,object) || !Attackable(e,object)) continue;
            const auto ex=GetBuiltinReal(e,va::YYVar_x),ey=GetBuiltinReal(e,va::YYVar_y)-5;
            if(Clear(p2,sx,sy,ex,ey,id,true)) {
                if(path) path->Add({id,object,double(d),ex,ey+5.});
                if(!path || !path->pierce || path->count==int(path->hits.size()))
                    return {sx,sy,double(d),id,false};
            }
        }
    }
    return {x+144*ax,y+144*ay-5,145.,0,false};
}
// The warning and actual volley share the same spread and hit test.
// Only trace an extra lane in the preview when P1 lies on that ray.
int LaneCount(bool ballistics) {
    return (Rod(current.kind) ? current.tier>1 : ballistics) ? 3 : 1;
}
struct Direction { double u,v; };
Direction Lane(double ax,double ay,int i) {
    if(!i) return {ax,ay};
    const double angle=i==1?-.2617993878:.2617993878;
    return {ax*std::cos(angle)-ay*std::sin(angle),ay*std::cos(angle)+ax*std::sin(angle)};
}
bool Intercepts(CInstance* p2,double x,double y,double u,double v,double dx,double dy,
                double limit,bool ranged) {
    const double along=u*dx+v*dy;
    const double lift=ranged?5:2;
    return along>0 && along<limit && std::abs(u*dy-v*dx)<7 &&
           Clear(p2,x,y-lift,x+dx,y+dy-lift,0,ranged);
}
bool ShowAim() {
    return home::Data().hp>0 && !couch::P1Down() &&
           !home::SettingsOpen() && !couch_items::BagOpen() && !couch_input::SharedMenu();
}

// Keep ranged sights and projectiles in Draw End. A controller pick
// cursor belongs on the ground, behind the player's sprite.
void DrawAim() {
    if(current.kind==Pick) return;
    if (!preview.updated || GetTickCount64()-preview.updated>300 || preview.tool!=current.id || !ShowAim()) return;
    if(preview.target>0) {
        auto* target=FindInstance(preview.target);
        if(!target || IsDeactivated(target) || (current.kind==Pick && Health(preview.target)<=0)) return;
    }
    const double x=std::round(preview.cx), y=std::round(preview.cy);
    const int navy=gui::Rgb(15,26,44);
    const int color=preview.danger ? gui::Rgb(255,131,129) : preview.target>0 ? gui::Rgb(255,230,117) : home::Color(party::ColorIndex(party::Seat(),home::Config().color1,home::Config().color2));
    // Open centre keeps the sprite visible. Draw with explicit colours
    // without changing the engine's active blend or alpha.
    auto mark=[&](double x1,double y1,double x2,double y2){
        static const char* line = BuiltinAddress("draw_line_width_color") ? "draw_line_width_color" :
            BuiltinAddress("draw_line_width_colour") ? "draw_line_width_colour" : nullptr;
        if (line) {
            gui::Call(line,{x1,y1,x2,y2,3,double(navy),double(navy)});
            gui::Call(line,{x1,y1,x2,y2,1,double(color),double(color)});
        } else {
            if (x1>x2) std::swap(x1,x2);
            if (y1>y2) std::swap(y1,y2);
            gui::Fill({x1-1,y1-1,x2+1,y2+1},navy);
            gui::Fill({x1,y1,x2,y2},color);
        }
    };
    if(current.kind==Shovel) {
        for(double direction:{-1.,1.}) for(double side:{-1.,1.}) {
            mark(x+direction*4,y+side*7,x+direction*7,y+side*7);
            mark(x+direction*7,y+side*4,x+direction*7,y+side*7);
        }
        return;
    }
    if (preview.target>0 || current.kind==Bow || Rod(current.kind)) {
        mark(x-6,y,x-3,y); mark(x+3,y,x+6,y);
        mark(x,y-6,x,y-3); mark(x,y+3,x,y+6);
    }
    if (!preview.target) mark(x-1,y,x+1,y);
}
} // namespace

void Reset() {
    current = {kNoOne, Pick, 1, "melee"};
    shot = {};
    flanks={};
    period=27;
    quiver=wings=scepter=false;
    arc = {};
    preview = {};
#ifdef COUCH_FOUR
    markers[party::Seat()]=nullptr;
#endif
    host = 0;
    swinging = false;
    warning=retryAmmo=0;
}

void Equip(CInstance* p1, int direction) {
    auto& p = home::Data();
    host=int(GetBuiltinReal(p1,va::YYVar_id));
    auto owned=couch_tools::Read(p1,false);
    period=ReadPeriod(host,owned.gloves);
    quiver=owned.quiver;
    wings=owned.wings;
    scepter=owned.scepter;
    const auto& available=owned.best;
    int index = Pick, count = 0;
    for (auto& t : tools) if (t.id == p.tool) index = t.kind;
    for (auto& t : available) count += t.tier > 0;
    if (!count) {
        current = {kNoOne, Pick, 1, "melee"};
        if (p.tool != 0) { p.tool = 0; home::Dirty(); }
        return;
    }
    if (!available[index].tier || direction) {
        const int kinds=int(available.size());
        do { index=(index+(direction<0?kinds-1:1))%kinds; } while (!available[index].tier);
    }
    if(available[index].kind==Shovel && available[index].id!=current.id) {
        // Dig reads the puppet's gear, which otherwise mirrors only once a second.
        if(auto* second=puppet::Instance(couch::GuestPeer())) couch_items::SyncGear(p1,second);
    }
    current = available[index];
    if (p.tool != current.id) {
        p.tool = current.id;
        home::Dirty();
        Log("couch: partner equipped %s (%d)", current.name, current.id);
    }
    if (direction) home::Notify(count > 1 ? current.name : "craft another tool first");
}

void FriendlySwing(CInstance* p1, float dx, float dy) {
    if (!home::Config().friendly || couch::P1Down()) return;
    const auto swing = puppet::ReadSwing(p1);
    const bool now = std::abs(swing.toolSwing) >= 100;
    const double x=GetBuiltinReal(p1,va::YYVar_x),y=GetBuiltinReal(p1,va::YYVar_y)-2;
    if (!swinging && now && dx*swing.facing >= 0 && std::hypot(dx,dy) < 23 &&
        Clear(p1,x,y,x+dx,y+dy)) {
        const auto hp=home::Data().hp;
        couch::FriendlyHurt();
        Log("couch: friendly hit P1 -> P%d hp %.1f -> %.1f",party::Seat(),hp,home::Data().hp);
    }
    swinging = now;
}

static bool BeamHit(CInstance* laser,int argc,RValue** args) {
    // Repeat only the two precise collision queries for an existing hit,
    // never simulate a laser or issue damage from the movement tick.
    // Step_0 reads x, y and the two interpolated coordinates in slot 626h.
    if(!laser || IsDeactivated(laser) || !couch::Active() || puppet::IsActing() ||
       GetBuiltinReal(laser,va::YYVar_object_index)!=318 || argc!=2 || !args ||
       !args[0] || !IsNumber(*args[0]) || ToReal(*args[0])!=1) return false;
    auto* guest=puppet::Instance(couch::GuestPeer());
    auto* lead=host>0?FindInstance(host):nullptr;
    if(!guest || !lead || lead==guest || IsDeactivated(lead) || IsDeactivated(guest) ||
       GetBuiltinReal(lead,va::YYVar_object_index)!=obj::player ||
       GetBuiltinReal(guest,va::YYVar_object_index)!=obj::player) return false;
    auto identity=[](CInstance* object) {
        const double n=GetBuiltinReal(object,va::YYVar_id);
        const int id=n>0 && n<2147483647 && n==std::floor(n)?int(n):0;
        return id && FindInstance(id)==object?id:0;
    };
    const int source=identity(laser),first=identity(lead),second=identity(guest);
    if(!source || !first || !second) return false;
    RValue end{},size{};
    const bool valid=GetVar(source,0x626,&end) && (end.kind & kKindMask)==kArray &&
        CallBuiltin("array_length_1d",laser,1,&end,&size) && IsNumber(size) && ToReal(size)==2;
    Free(&size);
    const auto x=GetBuiltinReal(laser,va::YYVar_x),y=GetBuiltinReal(laser,va::YYVar_y);
    double tx=0,ty=0;
    bool point=false;
    if(valid) {
        const auto a=ArrayElement(&end,0),b=ArrayElement(&end,1);
        if(IsNumber(a) && IsNumber(b)) {tx=ToReal(a);ty=ToReal(b);point=true;}
    }
    Free(&end);
    if(!point || !(std::hypot(tx-x,ty-y)<=100000)) return false;
    auto contact=[&](int id) {
        const auto hit=CallReal(laser,"collision_line",{x,y,tx,ty,double(id),1,0});
        return hit==id?1:hit==kNoOne?0:-1;
    };
    if(contact(second)!=1) return false;
    const int hostHit=contact(first);
    if(hostHit<0) return false;
    const auto hp=home::Data().hp;
    couch::Hurt(argc,args);
    if(hp!=home::Data().hp)
        Log("couch: P%d toxic beam %d hp %.1f -> %.1f also P1=%d",party::Seat(),source,hp,home::Data().hp,hostHit);
    // P2 can roll or already be protected. That never transfers this hit
    // to the other player. For dual contact P1 still uses native damage.
    return !hostHit || couch::P1Down() || FindInstance(first)!=lead || FindInstance(source)!=laser;
}

bool ToxicBeam(CInstance* laser,int argc,RValue** args) {
    if(!party::Extended()) return BeamHit(laser,argc,args);
    bool consumed=false;
    const auto id=laser?int(GetBuiltinReal(laser,va::YYVar_id)):0;
    for(int i=2;i<=4;++i) if(party::Joined(i) && FindInstance(id)==laser){
        party::Scope select(i);
        if(BeamHit(laser,argc,args)) consumed=true;
    }
    return consumed;
}

void EnemyContact(CInstance* attacker,CInstance* partner,int argc,RValue** args) {
    // DmgPlayer is called with the victim as other for both body contact
    // and enemy projectiles. Do not redirect these attacks to PlayerFind.
    if(!attacker || !partner || !couch::Active() || puppet::IsActing() ||
       partner!=puppet::Instance(couch::GuestPeer()) || IsDeactivated(attacker)) return;
    const int kind=int(GetBuiltinReal(attacker,va::YYVar_object_index));
    const int id=int(GetBuiltinReal(attacker,va::YYVar_id));
    if(FindInstance(id)!=attacker) return;
    // Skeleton arrow/boomerang, Dark Beet projectile and toxic projectile
    // are hostile-only. Ice bolts are shared with players and need an
    // identified enemy source. None of these projectiles has enemy HP.
    if(kind==38) {
        // objElectricSpikes.Collision passes its own dmg directly. A
        // live trap can have no enemy HP. Reject stale or unrelated calls.
        if(argc!=1 || !args || !args[0] || !IsNumber(*args[0])) return;
        RValue value{};
        const bool valid=GetVar(id,kDamage,&value) && IsNumber(value) &&
            ToReal(value)==ToReal(*args[0]) && ToReal(value)>0 && std::isfinite(ToReal(value));
        Free(&value);
        if(!valid) return;
    } else if(kind==308) {
        RValue owner{};
        const double value=GetVar(id,slot::owner,&owner) && IsNumber(owner)?ToReal(owner):0;
        Free(&owner);
        auto* source=value>0 && value<2147483647 && std::floor(value)==value?
                     FindInstance(int(value)):nullptr;
        if(!source || IsDeactivated(source) ||
           !Enemy(attacker,int(GetBuiltinReal(source,va::YYVar_object_index)))) return;
    } else if(kind!=305 && kind!=306 && kind!=307 && kind!=317) {
        if(!Enemy(attacker,kind) || Health(id)<=0 || !Attackable(attacker,kind)) return;
    }
    auto overlaps=[&](uint32_t lo,uint32_t hi) {
        const double a=GetBuiltinReal(attacker,lo),b=GetBuiltinReal(attacker,hi);
        const double c=GetBuiltinReal(partner,lo),d=GetBuiltinReal(partner,hi);
        return a<=b && c<=d && a<=d+1 && c<=b+1;
    };
    if(overlaps(va::YYVar_bbox_left,va::YYVar_bbox_right) &&
       overlaps(va::YYVar_bbox_top,va::YYVar_bbox_bottom)) {
        // Keep the contact direction in the local combat trace. Hurt can
        // remove an actor, so sample both coordinates before dispatch.
        const bool melee=kind!=38 && kind!=308 && kind!=305 && kind!=306 && kind!=307 && kind!=317;
        const double dx=GetBuiltinReal(attacker,va::YYVar_x)-GetBuiltinReal(partner,va::YYVar_x);
        const double dy=GetBuiltinReal(attacker,va::YYVar_y)-GetBuiltinReal(partner,va::YYVar_y);
        const auto before=home::Data().hp;
        couch::Hurt(argc,args);
        if(kind==308 && argc==1 && args && args[0] && IsNumber(*args[0]) &&
           home::Data().hp>0 && home::Data().hp<before && puppet::Instance(couch::GuestPeer())==partner) {
            // objIceBolt.Collision at 0106A405 applies two room-seconds
            // only after DmgPlayer returns 1. Never freeze on a blocked hit.
            const double speed=GetBuiltinReal(partner,kRoomSpeed);
            if(speed>=1 && speed<=240 && speed==std::floor(speed)) couch::IceHit(int(speed)*2);
        }
        if(before!=home::Data().hp) {
            Log("couch: P%d contact object=%d hp=%.1f -> %.1f",party::Seat(),kind,before,home::Data().hp);
            if(before>home::Data().hp && std::isfinite(dx) && std::isfinite(dy))
                Log("couch: P%d impact object=%d source=%s dx=%.2f dy=%.2f",party::Seat(),kind,
                    melee?"enemy":"hazard",dx,dy);
        }
    }
}

void Step() {
    if (shot.frames > 0) --shot.frames;
    for(auto& arrow:flanks) if(arrow.frames>0) --arrow.frames;
    if (arc.frames > 0) --arc.frames;
    if (warning > 0) --warning;
    if (retryAmmo>0) --retryAmmo;
}
void Aim(CInstance* p2,float x,float y,float ax,float ay,bool enabled,bool explicitAim) {
#ifdef COUCH_FOUR
    struct Publish { ~Publish(){markers[party::Seat()]=preview.resource;} } publish;
#endif
    // The left stick and last heading are valid pickaxe directions too.
    // Keep ranged previews off until the player aims or attacks.
    if (!enabled || !p2 || !ShowAim() || (!explicitAim && current.kind!=Pick)) {preview={}; return;}
    const auto now=GetTickCount64();
    const bool refresh=!preview.updated || now-preview.updated>90 || preview.tool!=current.id ||
        preview.delay<=0 || std::abs(ax-preview.ax)+std::abs(ay-preview.ay)>.22f ||
        std::abs(x-preview.x)+std::abs(y-preview.y)>3 || (explicitAim && !preview.explicitAim);
    if(current.kind==Shovel) {
        // Native controller digging targets the tile beneath the player.
        // Outline that tile as a location aid, not a legality prediction.
        preview={};
        if(GetBuiltinReal(p2,va::YYVar_room)!=kRoomGame) return;
        preview.cx=std::floor(x/16.)*16.+8.;
        preview.cy=std::floor(y/16.)*16.+8.;
    } else if (current.kind==Bow || Rod(current.kind)) {
        auto* first=home::Config().friendly && host>0 ? FindInstance(host) : nullptr;
        const double allyX=first?GetBuiltinReal(first,va::YYVar_x):0;
        const double allyY=first?GetBuiltinReal(first,va::YYVar_y):0;
        const bool changed=preview.checkAlly!=(first!=nullptr) ||
            (first && (allyX!=preview.allyX || allyY!=preview.allyY ||
                       x!=preview.x || y!=preview.y || ax!=preview.ax || ay!=preview.ay));
        if(refresh || changed || std::abs(ax-preview.ax)+std::abs(ay-preview.ay)>.12f) {
            const auto hit=Trace(p2,x,y,ax,ay);
            preview.checkAlly=first!=nullptr;
            preview.allyX=allyX;preview.allyY=allyY;
            preview.delay=6;
            preview.x=x;preview.y=y;preview.ax=ax;preview.ay=ay;
            preview.target=hit.target;
            preview.danger=hit.blocked;
            preview.cx=hit.target || hit.blocked ? hit.x:x+42.*ax;
            preview.cy=hit.target || hit.blocked ? hit.y:y+42.*ay-5;
            if(first) {
                const double dx=allyX-x,dy=allyY-y;
                const int count=LaneCount(current.kind==Bow && Skills(first).ballistics);
                for(int i=0;i<count;++i) {
                    const auto [u,v]=Lane(ax,ay,i);
                    if(!Intercepts(p2,x,y,u,v,dx,dy,145.,true)) continue;
                    Flight lane{};
                    lane.pierce=current.id==287;
                    // Keep the first enemy as the central sight. A piercing
                    // arrow may still reach P1 after crossing that enemy.
                    const auto stop=i || lane.pierce ? Trace(p2,x,y,u,v,&lane) : hit;
                    if(u*dx+v*dy>=stop.distance) continue;
                    preview.target=0;
                    preview.danger=true;
                    preview.cx=allyX;preview.cy=allyY-5;
                    break;
                }
            }
        }
        --preview.delay;
    } else {
        preview.danger=false;
        if (refresh) {
            const auto best=MeleeTargets(p2,x,y,ax,ay).list[0];
            preview.target=best.id;
            preview.parent=best.parent;
            preview.resource=(best.parent==kHerb || best.parent==kObject)?FindInstance(best.id):nullptr;
            preview.delay=4;
            preview.x=x; preview.y=y;
            preview.ax=ax; preview.ay=ay;
        }
        --preview.delay;
        // Don't promise a resource hit if friendly fire would intercept it.
        if (home::Config().friendly && host>0) {
            if (auto* p1=FindInstance(host)) {
                const double dx=GetBuiltinReal(p1,va::YYVar_x)-x, dy=GetBuiltinReal(p1,va::YYVar_y)-y;
                if (Intercepts(p2,x,y,ax,ay,dx,dy,23,false)) {
                    preview.target=0;
                    preview.delay=0;
                    preview.danger=true;
                    preview.cx=x+dx;
                    preview.cy=y+dy-5;
                }
            }
        }
        auto* target=preview.target>0 ? FindInstance(preview.target) : nullptr;
        if (target && !IsDeactivated(target) && Health(preview.target)>0) {
            preview.cx=(GetBuiltinReal(target,va::YYVar_bbox_left)+GetBuiltinReal(target,va::YYVar_bbox_right))*.5;
            preview.cy=(GetBuiltinReal(target,va::YYVar_bbox_top)+GetBuiltinReal(target,va::YYVar_bbox_bottom))*.5;
        } else if(!preview.danger) {
            if(preview.target) preview.delay=0;
            preview.target=0;
            preview.cx=x+16.*ax;
            preview.cy=y+16.*ay;
        }
    }
    preview.updated=now;
    preview.tool=current.id;
    preview.explicitAim=explicitAim;
}

void EnableGroundLayer(bool herb,bool enabled) {
    (herb?herbLayer:objectLayer)=enabled;
}
static bool PickVisible() {
    return current.kind==Pick && preview.updated && preview.tool==current.id &&
           GetTickCount64()-preview.updated<=300 && couch::Active() && !couch::NativeDeathActive() && ShowAim();
}
static double CursorFrame(CInstance* p2) {
    const double n=GetBuiltinReal(p2,va::YYVar_image_index);
    return n>=0 && n<10?std::floor(n):0;
}
static double MarkerField(int id,int key) {
    RValue v{};
    const auto value=GetVar(id,key,&v) && IsNumber(v)?ToReal(v):0.;
    Free(&v);
    return std::isfinite(value)?value:0.;
}
#ifdef COUCH_FOUR
bool Marked(CInstance* target,int seat){return markers[seat]==target;}
#endif
void DrawResourceAim(CInstance* target,bool herb) {
    // All scenery passes through here. Only query fields on the live, selected instance.
    if(!target || target!=preview.resource || preview.target<=0 ||
       preview.parent!=(herb?kHerb:kObject) || !PickVisible() ||
       FindInstance(preview.target)!=target || IsDeactivated(target) || Health(preview.target)<=0) return;
    auto* p2=puppet::Instance(couch::GuestPeer());
    if(!p2) return;
    const auto size=herb?1.:MarkerField(preview.target,0x799);
    const double sprite=size==2?1211:size==3?1212:size==4?1213:1209;
    const double x=GetBuiltinReal(target,va::YYVar_x);
    const double y=GetBuiltinReal(target,va::YYVar_y)+(herb?0.:MarkerField(preview.target,0x432));
    if(std::isfinite(x) && std::isfinite(y))
        CallReal(target,"draw_sprite",{sprite,CursorFrame(p2),x,y});
}
void DrawGroundAim(CInstance* p2) {
    if(!p2 || !PickVisible()) return;
    if(preview.target>0) {
        if((preview.parent==kObject && objectLayer) || (preview.parent==kHerb && herbLayer)) return;
        auto* target=FindInstance(preview.target);
        if(!target || IsDeactivated(target) || Health(preview.target)<=0) return;
    } else if(!preview.danger) return;
    const double x=std::round(preview.cx),y=std::round(preview.cy);
    if(preview.danger)
        CallReal(p2,"draw_sprite_ext",{1209,CursorFrame(p2),x,y,1,1,0,double(gui::Rgb(255,131,129)),1});
    else CallReal(p2,"draw_sprite",{1209,CursorFrame(p2),x,y});
}

void DrawShot() {
    DrawAim();
    if (arc.frames>0) {
        // A short, tapered arc in room coordinates. It shares the same
        // forward cone as the hit probes and is visible in both views.
        const double radius=36.-arc.frames*1.6;
        for(int i=0;i<8;++i) {
            const double a=-1.0472+.2618*i,b=a+.2618;
            auto sx=[&](double v){return arc.x+radius*(arc.ax*std::cos(v)-arc.ay*std::sin(v));};
            auto sy=[&](double v){return arc.y+radius*(arc.ay*std::cos(v)+arc.ax*std::sin(v))-5;};
            gui::Call("draw_line_width_color",{sx(a),sy(a),sx(b),sy(b),
                (i>=2 && i<=5 && arc.frames>2)?2.:1.,double(home::Color(party::ColorIndex(party::Seat(),home::Config().color1,home::Config().color2))),gui::kWhite});
        }
    }
    auto draw=[](const Shot& s){
        if(s.frames<=0) return;
        if(!Rod(s.kind)) {
            gui::Call("draw_line_width_color",{s.x,s.y,s.tx,s.ty,1,
                      gui::Rgb(255,244,170),gui::Rgb(245,165,85)});
            return;
        }
        const int tint=s.kind==Thunder?gui::Rgb(255,221,69):
                       s.kind==Ice?gui::Rgb(76,208,255):gui::Rgb(255,88,36);
        const double dx=s.tx-s.x,dy=s.ty-s.y,length=(std::max)(1.,std::hypot(dx,dy));
        double x=s.x,y=s.y;
        for(int i=1;i<=6;++i) {
            const double offset=s.kind==Thunder && i<6 ? ((i+s.frames)%2?2.:-2.) : 0.;
            const double u=s.x+dx*i/6.-offset*dy/length,v=s.y+dy*i/6.+offset*dx/length;
            gui::Call("draw_line_width_color",{x,y,u,v,s.frames>2?3.:1.,double(tint),double(tint)});
            if(s.frames>2) gui::Call("draw_line_width_color",{x,y,u,v,1,gui::kWhite,gui::kWhite});
            x=u;y=v;
        }
    };
    draw(shot);
    for(const auto& arrow:flanks) draw(arrow);
}
int Period() {
    // P2 casts use a personal recovery period. The Magic Scepter removes
    // the extra recharge time but keeps P2's normal swing cadence.
    if(Rod(current.kind) && !scepter) return (std::max)(period,current.kind==Thunder?24:36);
    return current.kind==Shovel?(std::max)(20,period):period;
}
// The native controller step chooses a different arc on each side.
// The mirrored hand already changes the sprite transform, so the two
// rotations do not have the same magnitude.
float ToolSwing(float facing,float recoil) {
    return (facing>0 ? -120.f : 140.f)*std::clamp(recoil,0.f,1.f);
}
float AttackEnergy() {
    if(Rod(current.kind)) return current.kind==Thunder?.5f:.75f;
    // The digging action accounts for its own cost on success.
    return current.kind==Pick?.35f:current.kind==Sword?.25f:0.f;
}

static bool CastingRoom(CInstance* actor) {
    if(!actor || IsDeactivated(actor)) return false;
    const auto room=GetBuiltinReal(actor,va::YYVar_room);
    return room==kRoomGame || (room>=14 && room<=21 && room==std::floor(room));
}
bool AttackReady(CInstance* p1) {
    if(current.kind==Shovel) {
        if(!p1 || IsDeactivated(p1) || couch_items::NativeUI(p1) || !(home::Data().hp>0)) return false;
        if(GetBuiltinReal(p1,va::YYVar_room)!=kRoomGame) {
            if(!warning) {home::Notify("dig in the overworld",2);warning=90;}
            return false;
        }
        if(couch_tools::Read(p1,false).best[Shovel].id!=current.id) {Equip(p1,0);return false;}
        return true;
    }
    if(Rod(current.kind)) {
        if(!CastingRoom(p1) || couch_items::NativeUI(p1) || !(home::Data().hp>0)) return false;
        if(!std::isfinite(home::Data().energy) || !(home::Data().energy>=AttackEnergy())) {
            if(!warning) {home::Notify("need energy to cast",2);warning=90;}
            return false;
        }
        // The toolbar or equipment can change during another player's
        // action. Recheck the unlocked tier before charging for a cast.
        const auto owned=couch_tools::Read(p1,false);
        if(owned.best[current.kind].id!=current.id) {Equip(p1,0);return false;}
        scepter=owned.scepter;
        return true;
    }
    if(current.kind!=Bow) return true;
    if(!p1 || IsDeactivated(p1) || couch_items::NativeUI(p1) ||
       !(home::Data().hp>0) || current.id!=home::Data().tool) return false;
    if(retryAmmo && !quiver) return false;
    // The host can obtain or replace a bow or Quiver between periodic
    // refreshes. Decide payment from the same live gear sample as the shot.
    const auto owned=couch_tools::Read(p1,false);
    if(owned.best[Bow].id!=current.id) {Equip(p1,0);return false;}
    quiver=owned.quiver;
    if(quiver) return true;
    if(retryAmmo) return false;
    if (!couch_items::ConsumeArrow(p1)) {
        if (!warning) {
            home::Notify(home::Config().bags?"need arrows in p2 bag":"need an arrow");
            warning=90;
        }
        retryAmmo=8;
        return false;
    }
    return true;
}

void Strike(CInstance* p1, CInstance* p2, float x, float y, float ax, float ay) {
    if(current.kind==Shovel) {
        if(GetBuiltinReal(p2,va::YYVar_room)==kRoomGame) couch_dig::Use(p1,p2,current.id);
        return;
    }
    const bool rod=Rod(current.kind);
    if(rod && (!CastingRoom(p1) || !CastingRoom(p2) || puppet::Instance(couch::GuestPeer())!=p2 ||
              !couch::Active() || couch_items::NativeUI(p1) || home::Data().hp<=0 ||
              current.id!=home::Data().tool)) return;
    const bool ranged=current.kind==Bow || rod;
    const bool sword=current.kind==Sword;
    const auto perks=Skills(p1);
    const double damage=ToolDamage(p1)+perks.combat+Wrath(p1);
    const int hostId=int(GetBuiltinReal(p1,va::YYVar_id));
    const auto room=GetBuiltinReal(p2,va::YYVar_room);
    auto active=[&]{
        return FindInstance(hostId)==p1 && !IsDeactivated(p1) &&
            GetBuiltinReal(p1,va::YYVar_room)==room &&
            puppet::Instance(couch::GuestPeer())==p2 && GetBuiltinReal(p2,va::YYVar_room)==room &&
            home::Data().hp>0 && !couch_items::NativeUI(p1) && !couch::NativeScreenCovered(p1);
    };
    auto apply=[&](const SwingTarget& t) {
        // A previous hit can move a target or remove it entirely.
        auto* target=FindInstance(t.id);
        if(!target || IsDeactivated(target) || GetBuiltinReal(target,va::YYVar_object_index)!=t.object ||
            GetBuiltinReal(target,va::YYVar_x)!=t.x || GetBuiltinReal(target,va::YYVar_y)!=t.y) return;
        const double fromY=y-(ranged?5:2);
        double cx=t.x,cy=t.y-(ranged?5:2);
        if(!ranged && !MeleeContact(p2,target,t.id,t.object,x,fromY,x+16.*ax,fromY+16.*ay,cx,cy)) return;
        if(!Clear(p2,x,fromY,cx,cy,t.id,ranged)) return;
        if(!t.puzzle && (Health(t.id)<=0 || !Attackable(target,t.object))) return;
        if(rod) Element(p2,t);
        if(!t.puzzle) Damage(p2,t.id,damage,perks.renewal,!ranged);
    };
    const bool friendly=home::Config().friendly && !couch::P1Down();
    const double dx=GetBuiltinReal(p1,va::YYVar_x)-x,dy=GetBuiltinReal(p1,va::YYVar_y)-y;
    if(!ranged) {
        if(sword) arc={x,y,ax,ay,5};
        if(friendly && Intercepts(p2,x,y,ax,ay,dx,dy,23,false)) { FriendlyHit(p1); return; }
        const auto hits=MeleeTargets(p2,x,y,ax,ay);
        for(int i=0;i<hits.count;++i) {
            if(i && !active()) return;
            apply(hits.list[i]);
        }
        return;
    }

    // Trace an entire cast or paid arrow volley against the same world
    // before applying hits. Wide targets intercepting several rays are
    // affected once. Ballistics upgrades bows only.
    flanks={};
    Flight lanes[3]{};
    bool teamHit=false;
    const int count=LaneCount(perks.ballistics);
    for(int i=0;i<count;++i) {
        const auto [u,v]=Lane(ax,ay,i);
        auto& lane=lanes[i];
        lane.pierce=current.id==287;
        const auto hit=Trace(p2,x,y,u,v,&lane);
        auto& arrow=i?flanks[i-1]:shot;
        arrow={x,y-6.,hit.x,hit.y,6,current.kind};
        if(friendly && Intercepts(p2,x,y,u,v,dx,dy,hit.distance,true)) {
            const double along=u*dx+v*dy;
            while(lane.count && lane.hits[lane.count-1].score>=along) --lane.count;
            arrow.tx=x+dx;arrow.ty=y+dy-5;
            teamHit=true;
        }
    }
    int struck[24]{},n=0;
    for(int i=0;i<count;++i) for(int j=0;j<lanes[i].count;++j) {
        const auto& t=lanes[i].hits[j];
        if(std::find(struck,struck+n,t.id)!=struck+n) continue;
        if(n && !active()) return;
        struck[n++]=t.id;
        apply(t);
    }
    if(teamHit && (!n || active())) FriendlyHit(p1);
}
} // namespace coop::actor

namespace coop::couch {
int SelectedTool() { return actor::current.id; } // kNoOne is only the native drawing sentinel.
const char* ToolName() { return actor::current.name; }
int PrimaryTint() { return home::Color(home::Config().color1); }
} // namespace coop::couch
