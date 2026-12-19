// Local-only second actor. A network puppet supplies the real objPlayer and all
// rendering. Its normal Step stays suppressed to avoid double-consuming P1 input.
#include "couch.h"
#include "couch_xp.h"
#include "couch_tools.h"
#include "couch_perks.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "couch_input.h"
#include "couch_home.h"
#include "couch_actor.h"
#include "couch_items.h"
#include "couch_place.h"
#include "gui.h"
#include "log.h"
#include "puppet.h"
#include "session.h"

namespace coop::couch {
namespace {
using yyc::CInstance;
using yyc::CallReal;
using yyc::GetBuiltinReal;
using yyc::va::YYVar_x;
using yyc::va::YYVar_y;

constexpr int kParSolid = 271; // walls, closed doors, obstacles, structures and resources
constexpr int kBarrier = 195;
constexpr int kInteriorExit = 276; // objDoorBackToGame in all three upstream interior_plans.inc layouts
constexpr uint32_t kRoomWidth = 0x01AD8748, kRoomHeight = 0x01AD88E8; // skilltab.cpp
constexpr int kGameMode = 0x527;
constexpr uint32_t kIsMenuOpen = 0x00835040;
constexpr int kInvulFrames = 0x5A7; // session.cpp RespawnIfDead
constexpr int kRescueWindow = 720, kAssistFrames = 90;
constexpr int kDodgeCooldown = 45;
constexpr float kDodgeCost = 4;
struct Dodge {
    float dx=0,dy=0;
    int frames=0,cooldown=0;
    bool consumeX=false;
};
struct Rescue {
    int player = -1;
    int remaining = 0;
    int progress = 0;
    int cooldown = 0;
    bool abort = false, missing = false, distant = false;
    bool failed = false;
    double fatalHp = 0;
};
struct Local {
    bool joined = false;
    int slot = -1, room = -1, world = -1, player = -1;
    float x = 0, y = 0, aimX = 1, aimY = 0;
    float facing = 1, stride = 0;
    int revive = 0, exhaust = 0, recoil = 0;
    int cooldown = 0, invulnerable = 0;
    double previousHp=-1;
    unsigned frames = 0;
    Dodge dodge;
    couch_perks::Abilities perks;
    int aura=0,exchange=0;
    bool starving=false;
    bool returnAfterDeath=false;
    int recall=0,statMode=-1;
    Rescue rescue;
};
Local g;
// Some builds step the skill tree's temporary avatar. Never attach a
// companion to it. Only resume in the room and save we actually left.
struct ReturnSeat {int slot=-1, pad=-1, wait=0, room=-1;} returning;
int WorldSlot() {
    auto* v=yyc::GlobalVar(yyc::slot::saveFile);
    double n=v && yyc::IsNumber(*v)?yyc::ToReal(*v):-1;
    return n>=0 && n<=99 && n==std::floor(n)?int(n):-1;
}

bool MenuOpen(CInstance* p1) {
    yyc::RValue out{};
    yyc::At<yyc::ScriptFn>(kIsMenuOpen)(p1, p1, &out, 0, nullptr);
    const bool open = yyc::ToReal(out) != 0;
    yyc::Free(&out);
    return open;
}

bool Walkable(CInstance* self, double x, double y) {
    if (!(x >= 4 && y >= 4 && x < GetBuiltinReal(self,kRoomWidth)-4 &&
          y < GetBuiltinReal(self,kRoomHeight)-4)) return false;
    const int room=int(GetBuiltinReal(self,yyc::va::YYVar_room));
    if(room!=yyc::kRoomGame) {
        return CallReal(self,"collision_rectangle",{x-3, y-3, x+3, y, kParSolid, 1, 1})<=0 &&
            CallReal(self,"collision_rectangle",{x-3, y-3, x+3, y, kBarrier, 1, 1})<=0 &&
            (!IsInterior(room) || CallReal(self,"collision_rectangle",{x-3,y-3,x+3,y,kInteriorExit,1,1})<=0);
    }
    yyc::RValue a = yyc::Real(x), b = yyc::Real(y), result{};
    yyc::RValue* args[] = {&a, &b};
    yyc::At<yyc::ScriptFn>(yyc::script::WaterCollision)(self, self, &result, 2, args);
    const bool water = yyc::ToReal(result) != 0;
    yyc::Free(&result);
    if (water && CallReal(self, "position_meeting", {x, y, 115}) == 0) return false; // bridges
    return CallReal(self, "collision_rectangle", {x-3, y-3, x+3, y, kParSolid, 1, 1}) <= 0;
}

// Prefer the current shared/split view limits. The stock camera is the
// fallback when the two spare cameras could not be reserved.
struct Limits {
    double left, top, right, bottom;
    bool Contains(double x, double y) const { return x >= left && x <= right && y >= top && y <= bottom; }
};
Limits Screen(CInstance* self, float x, float y) {
    float dx, dy;
    if (GetBuiltinReal(self,yyc::va::YYVar_room)==yyc::kRoomGame && ViewLimits(dx,dy)) return {x-dx,y-dy,x+dx,y+dy};
    const double cam = CallReal(self, "view_get_camera", {0});
    if (cam >= 0) {
        const double w = CallReal(self, "camera_get_view_width", {cam});
        const double h = CallReal(self, "camera_get_view_height", {cam});
        if (w >= 100 && h >= 90) {
            const double l = CallReal(self, "camera_get_view_x", {cam});
            const double t = CallReal(self, "camera_get_view_y", {cam});
            Limits view{l+14, t+36, l+w-14, t+h-18};
            if (view.Contains(x, y)) return view;
        }
    }
    return {x-100, y-55, x+100, y+55};
}

bool Unobstructed(CInstance* p1,float x,float y,float tx,float ty) {
    if(CallReal(p1,"collision_line",{x,y-2.,tx,ty-2.,kParSolid,1,1})>0) return false;
    if (g.room==yyc::kRoomGame) return true;
    if (CallReal(p1,"collision_line",{x,y-2.,tx,ty-2.,kBarrier,1,1})>0) return false;
    return !IsInterior(g.room) || CallReal(p1,"collision_line",{x,y-2.,tx,ty-2.,kInteriorExit,1,1})<=0;
}
void Regroup(CInstance* p1, float x, float y, const Limits& view) {
    g.dodge.frames=g.revive=g.recall=0;
    g.x = x;
    g.y = y;
    // Try all eight neighbouring directions before accepting an overlap.
    constexpr float offsets[][2]={{16,0},{-16,0},{0,16},{0,-16},{12,12},{-12,12},{12,-12},{-12,-12},
                                  {8,0},{-8,0},{0,8},{0,-8}};
    for (auto& d:offsets) {
        const float tx=x+d[0],ty=y+d[1];
        if (view.Contains(tx,ty) && Walkable(p1,tx,ty) && Unobstructed(p1,x,y,tx,ty)) {
            g.x=tx;
            g.y=ty;
            return;
        }
    }
}

void Spend(float energy);

// LT + X is a separate action. A held X remains consumed even if the
// trigger is released first, the roll is on cooldown or the player tires.
bool DodgeStep(CInstance* p2,const couch_input::Pad& pad,const Limits& view) {
    auto& d=g.dodge;
    if(d.cooldown>0) --d.cooldown;
    if(d.frames>0) --d.frames;
    if(!(pad.down&XINPUT_GAMEPAD_X)) d.consumeX=false;
    if(P1Down()) d.frames=0;
    if((pad.down&couch_input::kLT) && (pad.pressed&XINPUT_GAMEPAD_X)) {
        d.consumeX=true;
        if(!d.cooldown && !P1Down() && !(pad.down&XINPUT_GAMEPAD_B)) {
            if(home::Data().energy<kDodgeCost) {
                home::Notify("too tired to dodge");
                return false;
            }
            const auto move=std::hypot(pad.x,pad.y),aim=std::hypot(pad.rx,pad.ry);
            d.dx=move>.16f?pad.x/move : aim>.22f?pad.rx/aim : g.aimX;
            d.dy=move>.16f?pad.y/move : aim>.22f?pad.ry/aim : g.aimY;
            d.frames=9;
            d.cooldown=kDodgeCooldown;
            g.recoil=0;
            g.stride=0;
            Spend(kDodgeCost);
            if(std::abs(d.dx)>.1f) g.facing=d.dx<0?-1.f:1.f;
            couch_input::Vibrate(2,.18f,65);
        }
    }
    if(!d.frames) return false;
    // At most one pixel per collision probe. A dash cannot skip a water
    // tile, a thin dungeon door or the shared view boundary.
    constexpr int distances[]={1,1,2,2,3,3,4,4,4};
    for(int i=0;i<distances[d.frames-1];++i) {
        const float tx=g.x+d.dx,ty=g.y+d.dy;
        if(!view.Contains(tx,ty) || !Walkable(p2,tx,ty)) break;
        g.x=tx;
        g.y=ty;
    }
    return true;
}

void Move(CInstance* p2, const couch_input::Pad& pad, const Limits& view) {
    const float len = std::hypot(pad.x, pad.y);
    const float aim = std::hypot(pad.rx, pad.ry);
    if (aim > 0.18f) {
        g.aimX = pad.rx / aim;
        g.aimY = pad.ry / aim;
    } else if (len > 0.08f) {
        g.aimX = pad.x / len;
        g.aimY = pad.y / len;
    }
    if (std::abs(g.aimX) > 0.1f) g.facing = g.aimX < 0 ? -1.f : 1.f;
    if (len <= 0.08f) {
        g.stride = 0;
        return;
    }
    const bool run=(pad.down&XINPUT_GAMEPAD_B) && home::Data().energy>0;
    const float speed = g.perks.Speed()*(run?1.18f:1.f)/(std::max)(1.f,len);
    const float oldX=g.x, oldY=g.y;
    // A fully upgraded pair of boots can cross a thin lip of water,
    // a closed door or the view edge in a frame. Probe every pixel.
    const int steps=(std::max)(1,int(std::ceil(speed*len)));
    for(int i=1;i<=steps;++i) {
        const float tx=g.x+speed*pad.x/steps,ty=g.y+speed*pad.y/steps;
        if(tx!=g.x && view.Contains(tx,g.y) && Walkable(p2,tx,g.y)) g.x=tx;
        if(ty!=g.y && view.Contains(g.x,ty) && Walkable(p2,g.x,ty)) g.y=ty;
    }
    const float distance=std::hypot(g.x-oldX,g.y-oldY);
    if(distance>0) {
        g.stride+=.29f*distance;
        Spend(couch_perks::WalkCost(distance,run));
    } else g.stride=0;
}

void Pose(CInstance* p1, float py) {
    puppet::State s{};
    s.x = g.x;
    s.y = g.y;
    s.depth = static_cast<float>(GetBuiltinReal(p1, yyc::va::YYVar_depth)) + py - g.y;
    // Vanilla fades scenery around the primary actor. A second actor can
    // vanish completely behind an opaque station (e.g. the back of a furnace).
    // Only adjust the companion's render order where a solid covers its feet.
    if(GetBuiltinReal(p1,yyc::va::YYVar_room)==yyc::kRoomGame) {
        const int id=int(CallReal(p1,"collision_rectangle",{g.x-8.,g.y+1.,g.x+8.,g.y+28.,kParSolid,0,1}));
        if(auto* front=id>0 ? yyc::FindInstance(id) : nullptr) {
            const double layer=GetBuiltinReal(front,yyc::va::YYVar_depth);
            if(layer>-4096 && layer<=s.depth) s.depth=float(layer-1);
        }
    }
    s.sprite = static_cast<int>(GetBuiltinReal(p1, yyc::va::YYVar_sprite_index));
    s.imageIndex = static_cast<float>(GetBuiltinReal(p1, yyc::va::YYVar_image_index));
    s.xscale = s.yscale = 1;
    const auto& data = home::Data();
    s.hp = data.hp;
    s.hpMax = data.hpMax;
    std::memcpy(s.name, "p2", 3);
    s.aimX = g.x + 23*g.aimX;
    s.aimY = g.y + 23*g.aimY;
    s.tool = data.hp > 0 ? SelectedTool() : yyc::kNoOne;
    const float recoil = g.recoil / 8.f;
    const float bounce = std::sin(g.stride) * 0.07f;
    s.swing = {-120.f * recoil, 1 + bounce + 0.15f*recoil, 1 - bounce - 0.12f*recoil, g.facing, 0};
    s.blend = g.invulnerable > 0 && g.invulnerable % 10 < 5 ? gui::Rgb(255,130,130) : home::Color(home::Config().color2);
    if(g.dodge.frames>0) {
        s.swing.squashX=1.18f;
        s.swing.squashY=.68f;
        s.swing.angle=-g.facing*19.f;
    }
    if (data.hp <= 0) {
        s.blend = gui::Rgb(180,170,170);
        s.swing.squashY = .55f;
    }
    puppet::Update(p1, kPeer, s);
}

// In stock-camera rooms the lead player can move the camera while the
// companion is reading a personal panel. Regroup before drawing that panel,
// including while P2 is down, so nobody is stranded beyond the view.
void KeepInView(CInstance* p1,float x,float y,const Limits& view) {
    if (view.Contains(g.x,g.y)) return;
    Regroup(p1,x,y,view);
    auto& p=home::Data();
    p.x=g.x;
    p.y=g.y;
    home::Dirty();
    Pose(p1,y);
}

bool Evasion(CInstance* first) {
    using namespace yyc;
    const auto* v=GlobalVar(slot::skillUnlocked);
    if(!v || (v->kind&kKindMask)!=kArray) return false;
    auto arr=*v;
    RValue len{};
    const auto count=CallBuiltin("array_length_1d",first,1,&arr,&len) && IsNumber(len)?ToReal(len):0.;
    Free(&len);
    if(!(count>=64 && count<=512 && count==std::floor(count))) return false;
    const auto unlocked=ArrayElement(&arr,53);
    return IsNumber(unlocked) && ToReal(unlocked)==2;
}
void Stats(CInstance* p1) {
    auto& p = home::Data();
    const auto kit=couch_tools::Read(p1,false);
    g.perks={kit.boots,Evasion(p1),kit.shield,kit.fairy};
    if(!kit.fairy) g.aura=0;
    const int mode=home::Config().progression;
    const int id=int(GetBuiltinReal(p1,yyc::va::YYVar_id));
    const auto number=[&](int slot) {
        yyc::RValue v{};
        const double n=yyc::GetVar(id,slot,&v) && yyc::IsNumber(v)?yyc::ToReal(v):-1;
        yyc::Free(&v);
        return n;
    };
    g.perks.nativeSpeed=number(0x63A);
    float hp,energy;
    if(mode) {
        const auto level=number(0x603),xp=number(0x90E);
        if(level>=1 && level<=10000) p.level=int(level);
        if(xp>=0 && xp<=10000000) p.xp=int(xp);
        hp=couch_perks::Capacity(number(0x576),p.hpMax,3,1,20);
        energy=couch_perks::Capacity(number(0x1E2),p.energyMax,72,10,100000);
    } else {
        hp=3.f+(std::min)(7,(p.level-1)/5);
        energy=100.f+(std::min)(100,(p.level-1)*2);
    }
    const bool switched=g.statMode>=0 && g.statMode!=mode;
    if(p.hpMax!=hp || p.energyMax!=energy || switched) home::Dirty();
    p.hp=couch_perks::Current(p.hp,p.hpMax,hp,switched);
    p.energy=couch_perks::Current(p.energy,p.energyMax,energy,switched);
    p.hpMax=hp;
    p.energyMax=energy;
    g.statMode=mode;
#ifdef COUCH_INPUT_TEST
    if(g.frames%120==0) Log("partner upgrades boots %d evade %d aura %d max %.1f/%.1f",kit.boots,g.perks.Dodge(),kit.fairy,hp,energy);
#endif
}

void Spend(float energy) {
    auto& p = home::Data();
    p.energy = (std::max)(0.f, p.energy - energy);
    home::Dirty();
}

void Survive(CInstance* p1, const couch_input::Pad& pad) {
    auto& p = home::Data();
    if (pad.pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
        home::Notify(couch_items::Meal(p1));
    }
    // objPlayer normally schedules its fairy alarm every 150 game
    // seconds. The companion skips that event, so run its own timer.
    if(p.hp>0 && g.perks.fairy && ++g.aura>=9000) {
        g.aura=0;
        const auto oldHP=p.hp,oldEnergy=p.energy;
        p.hp=(std::min)(p.hpMax,p.hp+1);
        p.energy=(std::min)(p.energyMax,p.energy+24);
        if(p.hp!=oldHP || p.energy!=oldEnergy) home::Dirty();
    }
    if (p.energy > 0) g.exhaust = 0;
    else if (++g.exhaust >= 300) {
        g.exhaust = 0;
        g.starving=true;
        Hurt(0,nullptr);
        g.starving=false;
        if(p.hp>0 && p.energy<=0) {
            p.energy=(std::min)(6.f,p.energyMax);
            home::Dirty();
            home::Notify("hungry  down to eat");
        }
    }
}

bool Reachable(CInstance* p1,float px,float py,float range) {
    return std::hypot(g.x-px,g.y-py)<=range && Unobstructed(p1,px,py,g.x,g.y);
}
// Either survivor can be stranded on the wrong side of an obstacle.
// Charging gets P2 back beside the lead player. It neither heals anyone
// nor contributes frames to the separate nearby revive.
bool HoldRegroup(CInstance* p1,float px,float py,const couch_input::Pad& pad,const Limits& view) {
    constexpr unsigned chord=couch_input::kLT|XINPUT_GAMEPAD_B;
    if((pad.down&chord)!=chord) {g.recall=0;return false;}
    if(++g.recall>=kAssistFrames) {
        Regroup(p1,px,py,view);
        home::Dirty();
        if(!P1Down()) home::Notify("p1 stay close to revive");
    }
    return true;
}
void Downed(CInstance* p1,float px,float py,const couch_input::Pad& pad,const Limits& view) {
    auto& p = home::Data();
    if(!Reachable(p1,px,py,27)) {
        g.revive=0;
        HoldRegroup(p1,px,py,pad,view);
        return;
    }
    g.recall=0;
    if (++g.revive >= kAssistFrames) {
        p.hp = (std::max)(1.f,std::ceil(p.hpMax/2));
        p.energy = (std::max)(p.energy,30.f);
        g.invulnerable = 120;
        g.revive = g.exhaust = 0;
        puppet::SetEnemiesSeeAll(true);
        home::Dirty();
        home::Notify("p2 revived");
        Log("couch: P1 revived P2");
    }
}
void WritePlayerStat(int id, int slot, double n) {
    auto value=yyc::Real(n);
    yyc::SetVar(id,slot,&value);
}

void HelpP1(CInstance* p1, const couch_input::Pad& pad, float px, float py) {
    auto& r=g.rescue;
    if (!P1Down() || r.abort || home::Data().hp<=0) return;
    if ((pad.down & XINPUT_GAMEPAD_A) && Reachable(p1,px,py,26)) {
        if (++r.progress >= kAssistFrames) {
            WritePlayerStat(r.player,yyc::slot::hp,1);
            WritePlayerStat(r.player,kInvulFrames,120);
            r={};
            r.cooldown=600;
            home::Notify("p1 revived",1);
            Log("couch: P2 revived P1");
        }
    } else r.progress=0;
}
} // namespace

bool Active() { return g.joined; }
bool P1Down() { return g.joined && g.rescue.remaining>0; }
bool NativeDeathActive() {return g.joined && g.rescue.failed;}

// Do this once, before the original death screen polls its controller.
// The ordinary Tick path is suspended while the game resolves a death.
static void NativeDeath(CInstance* first) {
    g.rescue.failed=true;
    home::ResetPanel();
    couch_items::Reset();
    StopViews(first);
}

// Native events can remove or replace either object before they return.
// A stale actor must not reach menu scripts, movement or view updates.
struct PartyCheck {
    CInstance *first,*second;
    int player,guest;
    PartyCheck(CInstance* a,CInstance* b) : first(a),second(b),
        player(int(GetBuiltinReal(a,yyc::va::YYVar_id))),
        guest(int(GetBuiltinReal(b,yyc::va::YYVar_id))) {}
    bool Valid() const {
        if(yyc::FindInstance(player)==first && yyc::FindInstance(guest)==second &&
           int(GetBuiltinReal(first,yyc::va::YYVar_room))==g.room) return true;
        SetViews(nullptr,nullptr,false);
        return false;
    }
};

// Begin Step is the original game's death check. A rescue only suspends an
// observed fatal state. Keep one valid heart while waiting, including for any
// autosave. On failure replay the original HP just before native Begin Step.
void BeforeP1Step(CInstance* p1) {
    auto& r=g.rescue;
    if (!g.joined || !p1) return;
    const int room=int(GetBuiltinReal(p1,yyc::va::YYVar_room));
    if (!IsPartyRoom(room)) { r={}; return; }
    const int world=WorldSlot();
    if (g.world>=0 && world>=0 && world!=g.world) { r={}; return; }
    const int id=int(GetBuiltinReal(p1,yyc::va::YYVar_id));
    const bool arriving=g.room!=room || g.player!=id;
    // Never replay the old avatar's fatal hit on its replacement. A move
    // between playable rooms keeps the party's rescue cooldown. A pending
    // rescue can follow only the original avatar, with a fresh hold.
    if (P1Down() && r.player!=id) { r={}; return; }
    if (arriving) {
        g.previousHp=-1;
        r.progress=0;
    }
    if (!P1Down()) {
        yyc::RValue hp{};
        const bool valid=yyc::GetVar(id,yyc::slot::hp,&hp) && yyc::IsNumber(hp)
                         && std::isfinite(yyc::ToReal(hp));
        const double n=valid ? yyc::ToReal(hp) : 0.;
        yyc::Free(&hp);
        if (!valid) return;
        if(g.previousHp>n && couch_items::BagOpen(1)) home::Alert(1);
        g.previousHp=n;
        if (n>=1) {
            // A native revival must also restore P2 control.
            if (r.failed) {
                r.failed=false;
                r.cooldown=600;
                g.returnAfterDeath=true;
            } else if (r.cooldown>0) --r.cooldown;
            return;
        }
        if (r.failed) return;
        if (arriving || r.cooldown>0) { NativeDeath(p1); return; }
        const auto* mode=yyc::GlobalVar(kGameMode);
        if (!mode || !yyc::IsNumber(*mode) || yyc::ToReal(*mode)!=0 || !home::Config().enabled ||
            home::Data().hp<=0 || !puppet::Instance(kPeer) || couch_items::NativeUI(p1) ||
            home::SettingsOpen() || couch_input::SharedMenu()) { NativeDeath(p1); return; }
        couch_items::ClosePersonal();
        r.player=id;
        r.fatalHp=n;
        r.remaining=kRescueWindow;
        home::Notify("p1 down   hold a nearby",1);
        Log("couch: P1 down id=%d hp=%.1f",id,n);
    } else if (r.abort || --r.remaining<=0 || home::Data().hp<=0 ||
               (!arriving && !puppet::Instance(kPeer)) || !home::Config().enabled) {
        WritePlayerStat(id,kInvulFrames,0);
        WritePlayerStat(id,yyc::slot::hp,r.fatalHp);
        Log("couch: P1 rescue failed, native death check hp %.1f",r.fatalHp);
        r={};
        NativeDeath(p1);
        return;
    }
    WritePlayerStat(id,yyc::slot::hp,1);
    WritePlayerStat(id,kInvulFrames,2);
}
void Draw(CInstance* p2) {
    if(NativeDeathActive()) return;
    actor::DrawShot();
    const auto& p = home::Data();
    const double x=g.x, y=g.y-16.;
    if (P1Down()) {
        const auto& r=g.rescue;
        // The helper may be a whole screen away. Anchor the countdown to
        // the player who is actually down, even with separate cameras.
        auto* fallen=yyc::FindInstance(r.player);
        if(!fallen) return;
        const double fx=GetBuiltinReal(fallen,yyc::va::YYVar_x);
        const double fy=GetBuiltinReal(fallen,yyc::va::YYVar_y)-43;
        const std::string label=(r.missing?"p2 reconnect   ":"p2 hold a   ")+std::to_string((r.remaining+59)/60);
        gui::Fill({fx-45,fy-6,fx+45,fy+8},0);
        gui::Text(fx,fy,label,.29,gui::Rgb(255,215,132),gui::kAlignCenter);
        gui::Fill({fx-45,fy+6,fx+45,fy+8},gui::Rgb(90,35,29));
        gui::Fill({fx-45,fy+6,fx-45+90.*r.remaining/kRescueWindow,fy+8},gui::Rgb(243,101,72));
        if(r.progress) gui::Fill({fx-45,fy+9,fx-45+90.*r.progress/kAssistFrames,fy+11},gui::Rgb(136,243,216));
        if(r.distant && !r.missing && p.hp>0) {
            gui::Text(x,y-14,"hold lt+b to regroup",.31,gui::Rgb(255,215,132),gui::kAlignCenter);
            if(g.recall) {
                gui::Fill({x-20,y-10,x+20,y-8},gui::Rgb(36,36,55));
                gui::Fill({x-20,y-10,x-20+40.*g.recall/kAssistFrames,y-8},gui::Rgb(136,243,216));
            }
        }
        return;
    }
    if (p.hp <= 0) {
        gui::Text(x,y-26,g.revive?"p1 stay close":"hold lt+b to regroup",.33,gui::Rgb(255,215,132),gui::kAlignCenter);
        gui::Fill({x-20,y-22,x+20,y-20},gui::Rgb(36,36,55));
        gui::Fill({x-20,y-22,x-20+40.*(g.revive+g.recall)/kAssistFrames,y-20},gui::Rgb(136,243,216));
        return;
    }
    if(g.dodge.frames>0) {
        const auto& d=g.dodge;
        for(int i=0;i<3;++i) {
            const double u=x-(7+i*4)*d.dx,v=y+10-(7+i*4)*d.dy;
            gui::Fill({u-1,v-1,u+1,v+1},home::Color(home::Config().color2),1.-.25*i);
        }
    }
    if(g.exchange>0 && g.exchange<100) {
        gui::Fill({x-36,y-34,x+36,y-20},gui::Rgb(15,26,44));
        gui::Text(x,y-28,"swap controls",.32,gui::kWhite,gui::kAlignCenter);
        gui::Fill({x-35,y-23,x-35+.70*g.exchange,y-21},home::Color(home::Config().color2));
    }
    const int gold=gui::Rgb(255,210,90);
    if (p.cosmetic==1) {
        gui::Fill({x-5,y-2,x+5,y},gold);
        for (double d : {-4.,0.,4.}) gui::Fill({x+d-1,y-4,x+d+1,y-2},gold);
    } else if (p.cosmetic==2) {
        gui::Fill({x-5,y-3,x+5,y-2},gold);
        gui::Fill({x-4,y-5,x+4,y-4},gold);
        for (double d : {-5.,4.}) gui::Fill({x+d,y-4,x+d+1,y-3},gold);
    } else if (p.cosmetic==3) {
        for (double a : {0.,2.094,4.189}) {
            const double u=x+11*std::cos(g.frames*.045+a), v=y+9+7*std::sin(g.frames*.045+a);
            gui::Fill({u-1,v-1,u+1,v+1},gold);
        }
    }
    couch_items::Draw(p2);
}
void Reset() {
    couch_xp::Reset();
    returning={};
    if (!g.joined) return;
    puppet::SetEnemiesSeeAll(false);
    actor::Reset();
    couch_items::Reset();
    g = {};
    Log("couch: P2 left");
}

void Hurt(int argc, yyc::RValue** args) {
    auto& p=home::Data();
    if (!g.joined || g.invulnerable || g.dodge.frames>3 || p.hp <= 0 || home::SettingsOpen()) return;
    const float amount = argc && args && args[0] && yyc::IsNumber(*args[0])
                             ? static_cast<float>(yyc::ToReal(*args[0])) : 1.f;
    if (amount > 0 && std::isfinite(amount)) {
        auto* first=g.player>0?yyc::FindInstance(g.player):nullptr;
        if(!g.starving && first && g.perks.Dodge() && g.perks.Avoid(CallReal(first,"random",{100}))) {
            g.invulnerable=45;
            home::Notify("dodged");
            return;
        }
        const int diff=home::Config().difficulty;
        p.hp = (std::max)(0.f,p.hp-amount*(diff==0 ? .5f : diff==2 ? 1.5f : 1.f));
        if(couch_items::BagOpen(2)) home::Alert(2);
        couch_input::Vibrate(2,.6f,120);
        g.invulnerable = diff==0 ? 90 : diff==2 ? 45 : 60;
        if(!p.hp && first && !puppet::IsActing() && !yyc::IsDeactivated(first) &&
           int(GetBuiltinReal(first,yyc::va::YYVar_room))==g.room && couch_items::TryFairy(first)) {
            g.invulnerable=120;
            g.exhaust=0;
            home::Notify("fairy saved p2");
            Log("couch: P2 revived by bottled fairy");
            return;
        }
        if (!p.hp) {
            g.dodge.frames=g.revive=g.recall=0;
            puppet::SetEnemiesSeeAll(false);
            home::Notify("p2 down  move p1 close");
            Log("couch: P2 downed");
        }
        home::Dirty();
    }
}

void Tick(CInstance* p1) {
    if (session::CurrentRole() != session::Role::kNone || !p1) return;
    const int room=int(GetBuiltinReal(p1,yyc::va::YYVar_room));
    const int player=int(GetBuiltinReal(p1,yyc::va::YYVar_id));
    const int world=IsPartyRoom(room) ? WorldSlot() : -1;
    const bool arriving=g.joined && (g.room!=room || g.player!=player);
    const bool native=g.joined && !arriving && couch_items::NativeUI(p1);
    auto pad=couch_input::Poll(couch_items::BagOpen(2) || home::SettingsOpen() || native,
                               g.joined || returning.pad>=0,native);
    // Both sticks must be held intentionally in open play. This exchanges
    // who drives the two actors, leaving health, inventory and saves alone.
    const bool safe=g.joined && !arriving && g.room==room && world==g.world &&
        IsPartyRoom(room) && !g.rescue.failed && !P1Down() && home::Data().hp>0 &&
        !g.recoil && !g.dodge.frames && !g.recall && !home::SettingsOpen() &&
        !couch_items::BagOpen(1) && !couch_items::BagOpen(2) &&
        !couch_input::SharedMenu() && !native;
    g.exchange=couch_input::Exchange(safe);
    if(g.exchange==100) {
        home::Notify("controls swapped   hold both l3 to return");
        couch_input::Vibrate(1,.4f,140);
        couch_input::Vibrate(2,.4f,140);
    }
    const bool start = (pad.pressed & XINPUT_GAMEPAD_START) != 0;
    if (g.joined && world>=0 && g.world>=0 && world!=g.world) {
        StopViews(p1);
        puppet::Destroy(p1,kPeer);
        Reset();
        return;
    }
    // Keep the rescue timer running through a transient disconnect. A real
    // leave chord still hands the fatal hit back to the original game.
    if(P1Down() && !pad.connected && home::Config().enabled) {
        if(!g.rescue.missing) Log("couch: rescue waiting for P2 reconnect");
        g.rescue.missing=true;
        g.rescue.progress=g.recall=0;
        return;
    }
    if(P1Down() && pad.connected && g.rescue.missing) {
        g.rescue.missing=false;
        g.slot=pad.slot;
        Log("couch: P2 reconnected during rescue");
    }
    if (g.joined && (!home::Config().enabled || !pad.connected || g.slot != pad.slot ||
                     (start && (pad.down & XINPUT_GAMEPAD_BACK)))) {
        if (P1Down()) { g.rescue.abort=true; return; }
        StopViews(p1);
        puppet::Destroy(p1, kPeer);
        Reset();
        // Consume a pending Back press so releasing the leave chord does
        // not immediately open the settings on top of solo play.
        if (!pad.connected || (start && (pad.down & XINPUT_GAMEPAD_BACK))) home::Handle(p1,pad);
        if (!pad.connected) home::Notify("p2 disconnected   reconnect and press start");
        return;
    }
    const bool overworld=room==yyc::kRoomGame;
    const bool soloRoom=room==9;
    if(returning.pad>=0 && (!pad.connected || pad.slot!=returning.pad ||
       !home::Config().enabled || (start && (pad.down & XINPUT_GAMEPAD_BACK)) ||
       (!soloRoom && room!=returning.room))) returning={};
    if (!IsPartyRoom(room)) {
        if (g.joined) {
            const ReturnSeat seat{g.world,pad.slot,12,g.room};
            StopViews(p1);
            puppet::Destroy(p1, kPeer);
            Reset();
            if(soloRoom && seat.slot>=0) returning=seat;
        }
        if (home::SettingsOpen()) home::ResetPanel();
        return;
    }
    if(arriving){
        StopViews(p1);
        puppet::Destroy(p1,kPeer);
        couch_items::Reset();
        home::ResetPanel();
        actor::Reset();
        // A held confirm, attack or dodge from before the fade must not
        // interact with objects near the new door. Release once to rearm.
        couch_input::GuardGuestExit();
        pad.down=pad.pressed=pad.released=0;
        pad.x=pad.y=pad.rx=pad.ry=0;
        g.recoil=0;
        g.stride=0;
        Log("couch: party changed room %d -> %d, host %d -> %d",g.room,room,g.player,player);
    }
    g.room=room;
    g.player=player;
    if (world>=0) g.world=world;
    if (g.rescue.failed) return;
    if (!P1Down() && home::Handle(p1,pad)) {
        g.dodge.frames=g.recall=0;
        auto* partner=g.joined && !arriving ? puppet::Instance(kPeer) : nullptr;
        if(partner && !home::Testing() && !couch_items::NativeUI(p1)) {
            if(!overworld) {
                const float x=float(GetBuiltinReal(p1,YYVar_x)),y=float(GetBuiltinReal(p1,YYVar_y));
                KeepInView(p1,x,y,Screen(p1,x,y));
            }
            const PartyCheck pair(p1,partner);
            couch_items::HostStep(p1);
            if(!pair.Valid()) return;
            if(overworld) SetViews(p1,partner,false);
        } else {
            couch_items::ClosePersonal();
            SetViews(nullptr,nullptr,false);
        }
        return;
    }
    if (!g.joined) {
        const bool resume=returning.pad>=0 && returning.slot==world;
        if(!resume) returning={};
        if (!home::Config().enabled || (!start && !resume) || !pad.connected || (pad.down & XINPUT_GAMEPAD_BACK)) return;
        if(resume && !start) {
            if(returning.wait>0) {--returning.wait; return;}
            if(pad.down || std::hypot(pad.x,pad.y)>.2 || std::hypot(pad.rx,pad.ry)>.2 ||
               couch_items::NativeUI(p1)) return;
        }
        const auto* mode = yyc::GlobalVar(kGameMode);
        if (mode && yyc::ToReal(*mode) != 0) { returning={};home::Notify("co-op needs a classic world");return; }
        if (couch_items::NativeUI(p1)) { home::Notify("close the menu to join");return; }
        returning={};
        home::Joined();
        home::BeforeJoin();
        g.joined = true;
        g.slot = pad.slot;
        g.world = world;
        Log("couch: P2 join slot=%d", g.slot);
    }
    auto& p=home::Data();
    const float px = static_cast<float>(GetBuiltinReal(p1, YYVar_x));
    const float py = static_cast<float>(GetBuiltinReal(p1, YYVar_y));
    const Limits view = Screen(p1, px, py);
    CInstance* p2 = puppet::Instance(kPeer);
    if (!p2) {
        Stats(p1);
        actor::Equip(p1,0);
        Regroup(p1, px, py, view);
        if (overworld && !arriving && p.hp>0 && std::isfinite(p.x) && std::isfinite(p.y) && std::hypot(p.x-px,p.y-py)>=10 && std::hypot(p.x-px,p.y-py)<128 &&
            view.Contains(p.x,p.y) && Walkable(p1,p.x,p.y) && Unobstructed(p1,px,py,p.x,p.y)) { g.x=p.x; g.y=p.y; }
        p.x=g.x;
        p.y=g.y;
        home::Dirty();
        Pose(p1, py);
        p2 = puppet::Instance(kPeer);
        if (!p2) {
            StopViews(p1);
            if(P1Down()) g.rescue.abort=true;
            else Reset();
            return;
        }
        puppet::SetEnemiesSeeAll(p.hp>0);
        Log("couch: P2 regroup %.1f,%.1f", g.x, g.y);
    }
    if(g.returnAfterDeath && !couch_items::NativeUI(p1)) {
        // If both fell, return control only after the native player has
        // actually respawned. P2 still needs the ordinary nearby revive.
        g.returnAfterDeath=false;
        Regroup(p1,px,py,view);
        p.x=g.x;
        p.y=g.y;
        home::Dirty();
        puppet::SetEnemiesSeeAll(p.hp>0);
        Pose(p1,py);
    }
    if(!overworld) KeepInView(p1,px,py,view);
    if(overworld && !MenuOpen(p1)) couch_place::AdvanceTimer(p2);
    bool consumed=false;
    if (!P1Down()) {
        const PartyCheck pair(p1,p2);
        couch_items::HostStep(p1);
        if(!pair.Valid()) return;
        if(p.hp>0) {
            consumed=couch_items::Tick(p1,p2,pad);
            if(!pair.Valid()) return;
        }
    }
    if (consumed) {
        g.dodge.frames=0;
        actor::Aim(nullptr,0,0,0,0,false);
        if (couch_items::BagOpen()) {
            SetViews(p1,p2,false);
            if (g.invulnerable>0) --g.invulnerable;
            if (g.cooldown>0) --g.cooldown;
            if (g.dodge.cooldown>0) --g.dodge.cooldown;
            g.stride=0;
            if(g.recoil>0) --g.recoil;
            actor::Step();
            ++g.frames;
            if(g.frames%60==0 || g.statMode!=home::Config().progression) Stats(p1);
            if((p.tool && p.tool!=SelectedTool()) || g.frames%60==0) actor::Equip(p1,0);
            Survive(p1,couch_input::Pad{});
            Pose(p1,py);
        }
        // A consumed button (e.g. closing a pack) isn't necessarily a
        // native menu. Dropping the cameras here flashed P1 for one frame.
        else if(overworld && !couch_items::NativeUI(p1)) SetViews(p1,p2,false);
        else SetViews(nullptr, nullptr, false);
        return;
    }
    if (p.hp<=0) {
        if (couch_items::BagOpen()) couch_items::CloseBag();
        if (couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
        if (MenuOpen(p1)) { g.recall=0; SetViews(nullptr,nullptr,false); return; }
    }
    if(overworld) SetViews(p1, p2, (pad.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) != 0);
    else if(couch_items::BagOpen(1)) SetViews(p1,p2,false);
    else if(pad.pressed & XINPUT_GAMEPAD_RIGHT_THUMB)
        home::Notify(IsInterior(room)?"interior   shared view":"dungeon   shared view");
    if (g.cooldown > 0) --g.cooldown;
    if (g.invulnerable > 0) --g.invulnerable;
    if (g.recoil > 0) --g.recoil;
    ++g.frames;
    actor::Step();
    if (g.frames%60==0 || g.statMode!=home::Config().progression) Stats(p1);
    if (!view.Contains(g.x,g.y)) Regroup(p1,px,py,view);
    if (!P1Down()) actor::FriendlySwing(p1,g.x-px,g.y-py);
    if (p.hp <= 0) {
        if (P1Down()) return;
        Downed(p1,px,py,pad,view);
        p.x=g.x;
        p.y=g.y;
        Pose(p1,py);
        return;
    }
    if (!P1Down() && (pad.down & couch_input::kLT) && (pad.pressed & XINPUT_GAMEPAD_B)) {
        Regroup(p1,px,py,view);
        home::Notify("back with p1");
        Log("couch: P2 teleport to P1");
    }
    if(P1Down()) {
        g.rescue.distant=!Reachable(p1,px,py,26);
        if(g.rescue.distant && HoldRegroup(p1,px,py,pad,view)) {
            g.rescue.progress=0;
            g.rescue.distant=g.recall>0;
            g.stride=0;
            p.x=g.x;
            p.y=g.y;
            Survive(p1,pad);
            Pose(p1,py);
            return;
        }
    }
    g.recall=0;
    const int delta = int(bool(pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER))
                    - int(bool(pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER));
    if (delta || g.frames%60==0 || (p.tool && p.tool!=SelectedTool())) actor::Equip(p1,delta);
    const bool dodging=DodgeStep(p2,pad,view);
    if(!dodging) Move(p2,pad,view);
    Survive(p1,pad);
    const bool assisting=P1Down() && (pad.down&XINPUT_GAMEPAD_A);
    if (P1Down()) HelpP1(p1,pad,px,py);
    if (p.x != g.x || p.y != g.y) { p.x=g.x; p.y=g.y; home::Dirty(); }
    const bool action=(pad.down&couch_input::kRT) || ((pad.down&XINPUT_GAMEPAD_X) && !g.dodge.consumeX);
    const bool attack = p.hp>0 && !dodging && !g.cooldown && !assisting && action &&
                        actor::AttackReady(p1);
    if (attack) {
        g.cooldown = actor::Period() * (p.energy <= 0 ? 2 : 1);
        g.recoil = 8;
        if(const auto cost=actor::AttackEnergy();cost>0) Spend(cost);
    }
    Pose(p1,py);
    actor::Aim(p2,g.x,g.y,g.aimX,g.aimY,p.hp>0 && !dodging && !g.rescue.progress && home::Config().hud &&
               std::hypot(pad.rx,pad.ry)>.22f);
    if (attack) actor::Strike(p1,p2,g.x,g.y,g.aimX,g.aimY);
#ifdef COUCH_INPUT_TEST
    if (g.frames % 120 == 1)
        Log("couch: P1 %.1f,%.1f P2 %.1f,%.1f hp=%.1f energy=%.1f tool=%d", px, py, g.x, g.y, p.hp,p.energy,p.tool);
#endif
}
} // namespace coop::couch
