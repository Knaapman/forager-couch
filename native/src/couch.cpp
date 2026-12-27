#include "party_rules.h"
#include "party_ping.h"
#include "couch_views.h"
#include "party_seats.h"
// Local-only second actor. A network puppet supplies the real objPlayer and all
// rendering. Its normal Step stays suppressed to avoid double-consuming P1 input.
#include "couch.h"
#include "couch_companion.h"
#include "couch_phones.h"
#include "couch_xp.h"
#include "couch_tools.h"
#include "couch_belt.h"
#include "couch_perks.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>

#include "couch_input.h"
#include "couch_home.h"
#include "couch_actor.h"
#include "couch_items.h"
#include "couch_place.h"
#include "gui.h"
#include "log.h"
#include "couch_sample.h"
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
// Rescue prompts show real seconds even if the runner drops below 60 FPS.
// Use a high-resolution monotonic timestamp; a nominal 60 Hz frame is 1000
// units and a 30 Hz frame is 2000. All other combat logic stays step-based.
constexpr int kSecond=60000, kRescueWindow=12*kSecond, kAssistTime=3*kSecond/2;
#ifdef COUCH_ACTOR_SELFTEST
int64_t offlineClock=0;
int64_t RescueNow() { return offlineClock; }
#else
int64_t RescueNow() {
    using Stamp=std::chrono::duration<int64_t,std::ratio<1,kSecond>>;
    return std::chrono::duration_cast<Stamp>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
#endif
constexpr int kReviveProtection=120;
constexpr int kHealthMax=0x576, kEnergy=0x1DF, kEnergyMax=0x1E2;
constexpr int kDodgeCooldown = 45;
constexpr float kDodgeCost = 4;
struct Dodge {
    float dx=0,dy=0;
    int frames=0,cooldown=0;
    bool consumeX=false;
};
struct Rescue {
    int player = -1, down = 0;
    int remaining = 0, window = kRescueWindow;
    int progress = 0, delta = 0;
    int64_t previous = 0;
    bool abort = false, missing = false, distant = false, armed = false, paused = false;
    bool failed = false;
    double fatalHp = 0;
};
struct Local {
    bool joined = false;
    int slot = -1, room = -1, world = -1, player = -1;
    float x = 0, y = 0, aimX = 1, aimY = 0;
    float facing = 1, stride = 0;
    int exhaust = 0, recoil = 0;
    int cooldown = 0, invulnerable = 0, iced = 0;
    double previousHp=-1;
    unsigned frames = 0;
    Dodge dodge;
    couch_perks::Abilities perks;
    int aura=0,exchange=0;
    bool starving=false;
    bool returnAfterDeath=false;
    bool beltGuard=false;
    int beltLead=-1;
    int recall=0,statMode=-1;
    Rescue rescue;
};
Local g;
#ifdef COUCH_FOUR
party::GuestBank couchgSeats(g);
#endif
std::atomic<bool> rescueInput{false};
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
    bool overworld=false;
    bool Contains(double x, double y) const { return x >= left && x <= right && y >= top && y <= bottom; }
    // A view change is not a map transition. If the camera narrows around
    // P1, let a distant guest walk back or slide along the boundary, but
    // never travel farther outside it. Indoor tethers stay strict.
    bool Allows(float x,float y,float tx,float ty) const {
        return Contains(tx,ty) || (overworld &&
            (tx>=left || tx>=x) && (tx<=right || tx<=x) &&
            (ty>=top || ty>=y) && (ty<=bottom || ty<=y));
    }
    float Ease(float from,float step,double lo,double hi) const {
        if(!overworld || !step) return step;
        const double room=step>0?hi-from:from-lo;
        return step*float(std::clamp(room/12.,.2,1.));
    }
};
Limits Screen(CInstance* self, float x, float y) {
    float dx, dy;
    const bool overworld=GetBuiltinReal(self,yyc::va::YYVar_room)==yyc::kRoomGame;
    if (overworld && ViewLimits(dx,dy)) return {x-dx,y-dy,x+dx,y+dy,true};
    const double cam = CallReal(self, "view_get_camera", {0});
    if (cam >= 0) {
        const double w = CallReal(self, "camera_get_view_width", {cam});
        const double h = CallReal(self, "camera_get_view_height", {cam});
        if (w >= 100 && h >= 90) {
            const double l = CallReal(self, "camera_get_view_x", {cam});
            const double t = CallReal(self, "camera_get_view_y", {cam});
            Limits view{l+14, t+36, l+w-14, t+h-18,overworld};
            if (view.Contains(x, y)) return view;
        }
    }
    return {x-100, y-55, x+100, y+55,overworld};
}

bool Unobstructed(CInstance* p1,float x,float y,float tx,float ty) {
    if(CallReal(p1,"collision_line",{x,y-2.,tx,ty-2.,kParSolid,1,1})>0) return false;
    if (g.room==yyc::kRoomGame) return true;
    if (CallReal(p1,"collision_line",{x,y-2.,tx,ty-2.,kBarrier,1,1})>0) return false;
    return !IsInterior(g.room) || CallReal(p1,"collision_line",{x,y-2.,tx,ty-2.,kInteriorExit,1,1})<=0;
}
void Regroup(CInstance* p1, float x, float y, const Limits& view, const home::Partner* saved=nullptr) {
    g.dodge.frames=g.rescue.progress=g.recall=0;
    g.rescue.armed=false;
    struct Point {float x,y;};
    Point occupied[party::capacity-2]{};
    int count=0;
#ifdef COUCH_FOUR
    if(party::Extended()) {
        party::InterruptSeat(party::Seat());
        // A simultaneous join binds all seats first. Reserve only the
        // live actors, never an incoming guest's stale saved position.
        for(int i=2;i<=party::capacity;++i){
            if(i==party::Seat() || !party::Joined(i) || !puppet::Instance(net::PeerId(i-1))) continue;
            const auto& p=home::Data(i);
            occupied[count++]={p.x,p.y};
        }
    }
#endif
    g.x=x;g.y=y;
    // Keep the best legal fallback in a cramped doorway. A saved spot
    // must pass the same checks as a fresh spawn and cannot steal a seat.
    float best=0;
    auto place=[&](float tx,float ty){
        if(!view.Contains(tx,ty)) return false;
        float gap=std::hypot(tx-x,ty-y);
        for(int i=0;i<count;++i)
            gap=(std::min)(gap,std::hypot(tx-occupied[i].x,ty-occupied[i].y));
        if(gap<=best || !Walkable(p1,tx,ty) || !Unobstructed(p1,x,y,tx,ty)) return false;
        g.x=tx;g.y=ty;best=gap;
        return !count || gap>=14;
    };
    if(saved){
        const float distance=std::hypot(saved->x-x,saved->y-y);
        if(distance>=10 && distance<128 && place(saved->x,saved->y)) return;
    }
    constexpr Point offsets[]={{16,0},{-16,0},{0,16},{0,-16},{12,12},{-12,12},{12,-12},{-12,-12},
                               {8,0},{-8,0},{0,8},{0,-8}};
    for (int i=0;i<12;++i) {
        const auto& d=offsets[(i+party::Index())%12];
        if(place(x+d.x,y+d.y)) return;
    }
    if(count){
        // Stay inside the host's rescue reach even on the outer ring.
        constexpr Point outer[]={{24,0},{-24,0},{0,24},{0,-24},{16,16},{-16,16},{16,-16},{-16,-16}};
        for(auto d:outer) if(place(x+d.x,y+d.y)) return;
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
    if((pad.down&couch_input::kLT) && (pad.pressed&XINPUT_GAMEPAD_X)) {
        d.consumeX=true;
        const bool assisting=P1Down() && (pad.down&XINPUT_GAMEPAD_A);
        if(!d.cooldown && !assisting && !(pad.down&XINPUT_GAMEPAD_B)) {
            if(home::Data().energy<kDodgeCost) {
                home::Notify("too tired to dodge");
                return false;
            }
            const auto move=std::hypot(pad.x,pad.y),aim=std::hypot(pad.rx,pad.ry);
            d.dx=move>.16f?pad.x/move : aim>.22f?pad.rx/aim : g.aimX;
            d.dy=move>.16f?pad.y/move : aim>.22f?pad.ry/aim : g.aimY;
            // The first neutral-stick attack after a roll follows the roll.
            g.aimX=d.dx;
            g.aimY=d.dy;
            d.frames=9;
            d.cooldown=kDodgeCooldown;
            g.recoil=0;
            g.stride=0;
            Spend(kDodgeCost);
            if(std::abs(d.dx)>.1f) g.facing=d.dx<0?-1.f:1.f;
            couch_input::Vibrate(party::Seat(),.18f,65);
        }
    }
    if(!d.frames) return false;
    // At most one pixel per collision probe. A dash cannot skip a water
    // tile, a thin dungeon door or the shared view boundary.
    constexpr int distances[]={1,1,2,2,3,3,4,4,4};
    for(int i=0;i<distances[d.frames-1];++i) {
        const float tx=g.x+d.dx,ty=g.y+d.dy;
        if(!view.Allows(g.x,g.y,tx,ty) || !Walkable(p2,tx,ty)) break;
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
    } else if (len > couch_input::kMoveThreshold) {
        g.aimX = pad.x / len;
        g.aimY = pad.y / len;
    }
    if (std::abs(g.aimX) > 0.1f) g.facing = g.aimX < 0 ? -1.f : 1.f;
    if (len <= couch_input::kMoveThreshold) {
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
        const float tx=g.x+view.Ease(g.x,speed*pad.x/steps,view.left,view.right);
        const float ty=g.y+view.Ease(g.y,speed*pad.y/steps,view.top,view.bottom);
        if(tx!=g.x && view.Allows(g.x,g.y,tx,g.y) && Walkable(p2,tx,g.y)) g.x=tx;
        if(ty!=g.y && view.Allows(g.x,g.y,g.x,ty) && Walkable(p2,g.x,ty)) g.y=ty;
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
    s.name[1]=char(48+party::Seat());
    s.aimX = g.x + 23*g.aimX;
    s.aimY = g.y + 23*g.aimY;
    s.tool = data.hp > 0 && belt::Active(party::Seat())<0 ? SelectedTool() : yyc::kNoOne;
    const float recoil = g.recoil / 8.f;
    const float bounce = std::sin(g.stride) * 0.07f;
    s.swing = {actor::ToolSwing(g.facing,recoil), 1 + bounce + 0.15f*recoil, 1 - bounce - 0.12f*recoil, g.facing, 0};
    s.blend = g.invulnerable > 0 && g.invulnerable % 10 < 5 ? gui::Rgb(255,130,130) : home::Color(party::ColorIndex(party::Seat(),home::Config().color1,home::Config().color2));
    if(g.iced>0) s.blend=gui::Rgb(105,208,255);
    if(g.dodge.frames>0) {
        s.swing.squashX=1.18f;
        s.swing.squashY=.68f;
        s.swing.angle=-g.facing*19.f;
    }
    if (data.hp <= 0) {
        s.blend = gui::Rgb(180,170,170);
        s.swing.squashY = .55f;
    }
    puppet::Update(p1, GuestPeer(), s);
}

void SyncPosition() {
    auto& p=home::Data();
    if(p.x==g.x && p.y==g.y) return;
    p.x=g.x;p.y=g.y;home::Dirty();
}

// In stock-camera rooms the lead player can move the camera while the
// companion is reading a personal panel. Regroup before drawing that panel,
// including while P2 is down, so nobody is stranded beyond the view.
void KeepInView(CInstance* p1,float x,float y,const Limits& view) {
#ifdef COUCH_FOUR
    if(!view.overworld && view.Contains(g.x,g.y))
        SampleTether(party::Seat(),g.room,g.player,x,y,g.x,g.y,view.left,view.top,view.right,view.bottom);
#endif
    if (view.overworld || view.Contains(g.x,g.y)) return;
    Regroup(p1,x,y,view);
    SyncPosition();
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
    if (P1Down() && pad.pressed==XINPUT_GAMEPAD_DPAD_DOWN && pad.down==pad.pressed &&
        !couch_items::NativeUI(p1) && !couch_input::SharedMenu()) {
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
// nor contributes time to the separate nearby revive.
bool HoldRegroup(CInstance* p1,float px,float py,const couch_input::Pad& pad,const Limits& view,int delta) {
    constexpr unsigned chord=couch_input::kLT|XINPUT_GAMEPAD_B;
    if((pad.down&chord)!=chord) {g.recall=0;return false;}
    g.recall+=delta;
    if(g.recall>=kAssistTime) {
        Regroup(p1,px,py,view);
        home::Dirty();
        if(P2Down()) home::Notify("p1 hold a nearby",1);
    }
    return true;
}
void InterruptAssist() {
    g.rescue.progress=g.recall=0;
    g.rescue.armed=false;
}

double HalfHearts(double capacity) {
    return (std::max)(1.,std::ceil(capacity*.5));
}
double ReviveEnergy(double current,double cap) {
    return std::clamp(current,(std::min)(cap,30.),cap);
}
void RestorePartner(bool respawn=false) {
    belt::Clear(party::Seat());
    auto& p=home::Data();
    // A native party defeat returns the host at one heart. Only an
    // uninterrupted assist earns the more generous half-heart-bar heal.
    p.hp=respawn?1.f:float(HalfHearts(p.hpMax));
    p.energy=float(ReviveEnergy(p.energy,p.energyMax));
    g.invulnerable=kReviveProtection;
    g.iced=0;
    g.exhaust=0;
    puppet::SetEnemiesSeeAll(true);
    home::Dirty();
}
void WritePlayerStat(int id, int slot, double n) {
    auto value=yyc::Real(n);
    yyc::SetVar(id,slot,&value);
}

double PlayerStat(int id,int key,double fallback) {
    yyc::RValue v{};
    const auto n=yyc::GetVar(id,key,&v) && yyc::IsNumber(v)?yyc::ToReal(v):fallback;
    yyc::Free(&v);
    return std::isfinite(n)?n:fallback;
}

void RestoreHost(int id) {
    // Match the native stat slots used by HostMeal. Never copy P2's
    // individual capacity or invent energy if the host fields are absent.
    const auto cap=couch_perks::Capacity(PlayerStat(id,kHealthMax,0),0,1,1,20);
    const auto energy=PlayerStat(id,kEnergy,-1),limit=PlayerStat(id,kEnergyMax,-1);
    WritePlayerStat(id,yyc::slot::hp,HalfHearts(cap));
    if(energy>=0 && energy<30 && energy<=limit && limit>=10 && limit<=100000)
        WritePlayerStat(id,kEnergy,ReviveEnergy(energy,limit));
    WritePlayerStat(id,kInvulFrames,kReviveProtection);
}

// Require a release after knockdown, transfer, regroup or disconnection.
// The first deliberate A starts the hold. Walking away or changing rooms
// cannot carry progress over to a different target.
void Assist(CInstance* p1,const couch_input::Pad& survivor,float px,float py) {
    auto& r=g.rescue;
    if(!Reviving() || r.abort || r.missing || !survivor.connected) return;
    r.distant=!Reachable(p1,px,py,26);
    if(!(survivor.down&XINPUT_GAMEPAD_A)) {
        r.progress=0;
        r.armed=true;
        return;
    }
    if(!r.armed || r.distant || (!r.progress && !(survivor.pressed&XINPUT_GAMEPAD_A))) {
        r.progress=0;
        r.armed=false;
        return;
    }
    r.progress+=r.delta;
    if(r.progress<kAssistTime) return;
    const int down=r.down;
    if(down==1) {
        if(home::Data().hp<=0) return; // the helper fell on this very step
        RestoreHost(r.player);
    } else {
        // Host damage may have arrived after Begin Step on the last hold.
        if(PlayerStat(r.player,yyc::slot::hp,0)<1) return;
        RestorePartner();
    }
    r={};
    rescueInput=false;
    g.recall=0;
    couch_input::GuardGuestExit();
    home::Notify(down==1?"p1 revived":"p2 revived",down);
    balance::meter.Revive(3-down);
    Log("couch: P%d revived P%d",3-down,down);
}
} // namespace

bool Active() { return g.joined || party::Extended(); }
bool Reviving() { if(party::Extended()) return party::Fallen()!=0; return g.joined && g.rescue.remaining>0; }
bool P1Down() { if(party::Extended()) return party::Down(1);  return Reviving() && g.rescue.down==1; }
bool P2Down() { if(party::Extended()) return party::Down(party::Seat());  return Reviving() && g.rescue.down==2; }
#ifdef COUCH_FOUR
bool GuestFrozen(int seat,int room) {
    if(seat<2 || !party::Joined(seat)) return false;
    const auto current=party::Seat();
    const auto& guest=seat==current?g:std::get<Local>(couchgSeats.stored[(seat==2?current:seat)-3]);
    return guest.joined && room==guest.room && guest.iced>0;
}
#endif
bool BlockRescueA() { return rescueInput.load(); }
RescueMeter RescueState() {
    const auto& r=g.rescue;
    return {r.missing,r.distant,(r.remaining+kSecond-1)/kSecond,double(r.remaining)/r.window,
            double(r.distant?g.recall:r.progress)/kAssistTime};
}
bool NativeDeathActive() { if(party::Extended()) return party::game.failed; return g.joined && g.rescue.failed;}

// Do this once, before the original death screen polls its controller.
// The ordinary Tick path is suspended while the game resolves a death.
static void NativeDeath(CInstance* first) {
    if(g.rescue.failed) return;
    rescueInput=false;
#ifdef COUCH_FOUR
    // A wipe can cancel a vote before PartyTick releases the confirm button.
    couch_input::BlockConfirm(false);
#endif
    g.rescue={};
    g.rescue.failed=true;
    g.recall=0;
    home::ResetPanel();
    couch_items::Reset(true);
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

// Keep weapons on the existing actor path. A pinned meal is a temporary
// choice on this seat only. Releasing both use buttons is required after
// a meal, even when the last unit disappears and the weapon returns.
static bool ToolStep(CInstance* first,CInstance* guest,const couch_input::Pad& pad){
    auto& p=home::Data();
    const int delta=int(bool(pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER))
                   -int(bool(pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER));
    const bool refresh=g.frames%60==0 || (p.tool && p.tool!=SelectedTool());
#ifdef COUCH_FOUR
    const int seat=party::Seat();
    const bool held=(pad.down & (XINPUT_GAMEPAD_X|couch_input::kRT))!=0;
    const bool armed=!g.beltGuard;
    if(!held) g.beltGuard=false;
    const int prior=belt::Active(seat);
    if(prior>=0 && held) g.beltGuard=true;
    if(delta){
        const auto gear=couch_tools::Read(first,true);
        const int next=belt::Next(gear,seat,p.tool,delta,[&](int item){
            return couch_items::BeltAvailable(first,item);
        });
        if(belt::Quick(next)){
            if(refresh) actor::Equip(first,0);
            belt::Choose(seat,next);
            g.beltLead=couch_input::Primary().slot;
            g.beltGuard=held;
            home::Notify("x  "+couch_items::Label(first,next),2);
            return true;
        }
        belt::Clear(seat);
        if(prior>=0 && next>0){
            if(p.tool!=next){p.tool=next;home::Dirty();}
            actor::Equip(first,0);
            home::Notify(ToolName(),2);
            return true;
        }
    } else if(prior>=0){
        const bool use=armed && held && pad.pressed==pad.down &&
            (pad.down==XINPUT_GAMEPAD_X || pad.down==couch_input::kRT);
        if(use || g.frames%15==0){
            if(!belt::Pinned(couch_tools::Read(first,true),prior) ||
               !couch_items::BeltAvailable(first,prior)) {
                belt::Clear(seat);
                if(use) home::Notify("item unavailable",2);
            } else if(use && pad.connected && pad.slot==g.slot && !g.dodge.frames &&
                      !g.dodge.consumeX && !Reviving() && !party::Voting() && p.hp>0 &&
                      !couch_input::SharedMenu() && !couch_items::NativeUI(first)) {
                const PartyCheck pair(first,guest);
                const auto message=couch_items::BeltMeal(first,prior);
                if(!pair.Valid()) return false;
                home::Notify(message,2);
                if(!couch_items::BeltAvailable(first,prior)) belt::Clear(seat);
            }
        }
    }
#else
    (void)guest;
#endif
    if(delta || refresh) actor::Equip(first,delta);
    return true;
}

// Some full-screen cards bypass IsMenuOpen. Begin Step must see them
// before it charges the rescue clock, even on the first covered frame.
static int RewardId(CInstance* p1) {
    const double id=CallReal(p1,"instance_find",{289.,0.});
    return id>0 && id<2147483647 && id==std::floor(id) ? int(id) : 0;
}
static bool ScreenCovered(CInstance* p1) {
    return CallReal(p1,"instance_exists",{287.}) || CallReal(p1,"instance_exists",{324.}) ||
           CallReal(p1,"instance_exists",{265.}) || DiscoveryCard(p1);
}
bool NativeScreenCovered(CInstance* p1) {
    return RewardId(p1) || ScreenCovered(p1);
}

static bool RescuePaused(CInstance* p1) {
    return couch_items::NativeUI(p1) || NativeScreenCovered(p1);
}

// The skill avatar is temporary. An unreadable slot can also occur
// during a fade. Never write the fallen host's HP into an unidentified
// player. Stop the timer here and require a fresh assist afterwards.
static void ParkRescue() {
    InterruptAssist();
    g.rescue.paused=true;
    g.rescue.delta=0;
    g.rescue.previous=RescueNow();
    rescueInput=false;
}

// Begin Step owns the native defeat check. A fallen host temporarily keeps
// one heart so the engine still has a live avatar. Regular game saves stay
// enabled and can persist this value. Never transfer an old fatal hit to a
// new world or avatar. Fresh world joins recover saved zero HP in Tick.
#ifdef COUCH_FOUR
// Quick aid works both in normal play and during a boss. Never carry a
// hold across the start or end of combat, including a boss phase gap.
struct PotionHold {
    int target=0;
    int64_t start=0;
    bool armed=false;
};
static struct PotionInput {
    PotionHold hold[5]{};
    unsigned roster=0,focus=0;
    int64_t last=0;
    bool ready=false;
} potion;
static void EndCombat(){
    potion={};
    party::combat={};
    couch_input::CombatLock(false);
}
static bool BossPresent(CInstance* first){
    // parBoss covers the dungeon bosses. Slime King and Toxic Guardian
    // inherit directly from parEnemy on the supported Steam build.
    return CallReal(first,"instance_exists",{24.})>0 ||
           CallReal(first,"instance_exists",{27.})>0 ||
           CallReal(first,"instance_exists",{45.})>0;
}
static void CombatFrame(CInstance* first){
    if(!first || !Active() || NativeDeathActive()){EndCombat();return;}
    const int room=int(GetBuiltinReal(first,yyc::va::YYVar_room));
    if(!IsPartyRoom(room) || WorldSlot()!=g.world){EndCombat();return;}
    const bool boss=BossPresent(first);
    const bool was=party::Fighting();
    party::combat.Sample(room,boss);
    const bool locked=party::Fighting();
    // Existing native screens, dialogue, rewards and fades must always
    // be dismissible. The lock only prevents opening a new screen.
    const bool native=locked && RescuePaused(first);
    // A previous sample still marked ready means its End Step was
    // skipped (a transition, reward, roster change or interrupted tick).
    if(potion.ready || was!=locked || boss!=locked || native) potion={};
    potion.ready=boss==locked && !native;
    couch_input::CombatLock(locked && !native);
    if(was==locked) return;
    Log("party: combat menus %s",locked?"blocked":"restored");
    if(!locked) return;
    party::game.vote={};
    couch_input::BlockConfirm(false);
    if(home::SettingsOpen()) home::ResetPanel();
    for(int i=2;i<=4;++i) if(party::Joined(i) || i==2) party::As(i,[]{
        couch_items::ClosePersonal();
        home::CancelDecision(2);
    });
    home::CancelDecision(1);
    if(!native && couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
    if(!native && !Reviving()) home::Notify("boss   down to eat",1);
}
static int64_t lastSample=0;
static int partyDelta=0;
static bool pausedLast=true;
static bool voteInterrupted=false;
static void PartyBegin(CInstance* first){
    voteInterrupted=false;
    const auto now=RescueNow(),elapsed=now-lastSample;
    lastSample=now;
    const int room=int(GetBuiltinReal(first,yyc::va::YYVar_room));
    const bool live=IsPartyRoom(room) && g.world==WorldSlot() && g.world>=0;
    const bool paused=!live || RescuePaused(first);
    const bool gap=elapsed<0 || elapsed>kSecond/4;
    partyDelta=(gap || paused || pausedLast)?0:(std::min)(int(elapsed),kSecond/10);
    pausedLast=paused;
    const int host=int(GetBuiltinReal(first,yyc::va::YYVar_id));
    if(gap || paused || room!=g.room || host!=g.player){
        party::Interrupt();partyDelta=0;
        voteInterrupted=party::Voting();
        party::game.vote={};
        if(paused) couch_input::BlockConfirm(false);
        for(int i=2;i<=4;++i) if(party::Joined(i)) party::As(i,[]{g.recall=0;});
    }
    if(!live) {rescueInput=false;return;}
    // A replacement avatar must never inherit the old host's lethal hit.
    if(g.player!=host) party::game.falls[1]={};
    const double hp=PlayerStat(host,yyc::slot::hp,-1e9);
    if(hp==-1e9) return;
    if(party::game.failed) {
        if(hp>=1 && !paused){
            party::game={};
            // NativeDeath stores its guard in the primary guest bank
            // even when seat 2 is vacant. Never leak it into a later join.
            for(int i=2;i<=4;++i) party::As(i,[&]{
                g.returnAfterDeath=party::Joined(i);g.rescue={};g.recall=0;
            });
        }
        return;
    }
    const auto prev=party::Fallen();
    if(hp<1) party::Knock(1,home::Config().combat.rescue);
    for(int i=2;i<=4;++i) if(party::Joined(i) && home::Data(i).hp<=0)
        party::As(i,[&]{if(!g.returnAfterDeath) party::Knock(i,home::Config().combat.rescue);});
    const auto fallen=party::Fallen();
    if(fallen!=prev){
        if((fallen&1) && !(prev&1)) balance::meter.Fall(1);
        Log("party: down mask=%u active=%u",fallen,party::Mask());
        home::ResetPanel();
        for(int i=2;i<=4;++i) if(party::Joined(i)) party::As(i,[]{couch_items::ClosePersonal();});
        if(couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
    }
    rescueInput=fallen && !paused;
    if(!fallen) return;
    const bool expired=party::Expired(partyDelta);
    if(expired || !home::Config().enabled){
        const unsigned active=party::Mask();
        const char* cause=!expired ? "co-op disabled" :
            (fallen&active)==active ? "all down" : "rescue timeout";
        party::game={};party::game.failed=true;
        WritePlayerStat(host,kInvulFrames,0);
        WritePlayerStat(host,yyc::slot::hp,0);
        NativeDeath(first);
        Log("party: defeat handed to Forager, cause=%s down=%u active=%u",cause,fallen,active);
    } else if(P1Down()){
        WritePlayerStat(host,yyc::slot::hp,1);
        WritePlayerStat(host,kInvulFrames,2);
    }
}
#endif
void BeforeP1Step(CInstance* p1) {
#ifdef COUCH_FOUR
    CombatFrame(p1);
    if(p1 && party::Extended()){PartyBegin(p1);return;}
#endif
    auto& r=g.rescue;
    if(!g.joined || !p1) return;
    const int room=int(GetBuiltinReal(p1,yyc::va::YYVar_room));
    const int world=WorldSlot();
    const int id=int(GetBuiltinReal(p1,yyc::va::YYVar_id));
    if(Reviving() && (room==9 || (IsPartyRoom(room) && world<0))) {
        ParkRescue();
        return;
    }
    if(!IsPartyRoom(room) || world!=g.world || (P1Down() && r.player!=id)) {
        r={};
        rescueInput=false;
        return;
    }
    // A replacement host in this world can still help a downed partner.
    // Carry only P2's remaining time. P1's original fatal hit belongs
    // exclusively to the avatar which took it.
    if(P2Down() && r.player!=id) {
        r.player=id;
        InterruptAssist();
    }
    const bool arriving=g.room!=room || g.player!=id;
    if(arriving) {
        g.previousHp=-1;
        InterruptAssist();
    }
    yyc::RValue hp{};
    const bool valid=yyc::GetVar(id,yyc::slot::hp,&hp) && yyc::IsNumber(hp)
                     && std::isfinite(yyc::ToReal(hp));
    const double n=valid ? yyc::ToReal(hp) : 0.;
    yyc::Free(&hp);
    if(!valid) { InterruptAssist();r.paused=true;r.delta=0;return; }
    if(g.previousHp>n && couch_items::BagOpen(1)) home::Alert(1);
    g.previousHp=n;
    if(r.failed) {
        if(n>=1) {r={};g.returnAfterDeath=true;}
        return;
    }
    const bool first=n<1;
    const bool second=home::Data().hp<=0;
    if(!Reviving()) {
        if(!first && (!second || g.returnAfterDeath)) return;
        const auto* mode=yyc::GlobalVar(kGameMode);
        if(arriving || !mode || !yyc::IsNumber(*mode) || yyc::ToReal(*mode)!=0 ||
           !home::Config().enabled || !puppet::Instance(kPeer) || (first && second)) {
            if(first) NativeDeath(p1);
            return;
        }
        // A private panel, pending purchase or borrowed controller cannot
        // supply the first rescue press. Keep the native menu closable.
        if(home::SettingsOpen()) home::ResetPanel();
        couch_items::ClosePersonal();
        if(couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
        r={};
        r.player=id;
        r.down=first?1:2;
        r.fatalHp=first?n:0;
        const auto& rules=home::Config().combat;
        r.window=r.remaining=rules.Valid()?kSecond*rules.rescue:kRescueWindow;
        r.paused=RescuePaused(p1);
        r.previous=RescueNow();
        if(first) balance::meter.Fall(1);
        home::Notify(first?"p1 down   hold a nearby":"p2 down   hold a nearby",first?2:1);
        Log("couch: P%d down host=%d window=%ds",r.down,id,r.window/kSecond);
    } else {
        const bool both=P1Down()?second:first;
        // A missing actor may be rebuilt after a reconnect or room load.
        // Only a failed recreation, both players falling, or expiry ends it.
        const bool failed=r.abort || both || !home::Config().enabled;
        // Always resample, including menus, transitions and unplugged
        // pads. Only active gameplay spends the countdown; unplugging a
        // pad cancels the hold but cannot stop time in a running world.
        const auto now=RescueNow(),elapsed=now-r.previous;
        r.previous=now;
        const bool gap=elapsed<0 || elapsed>kSecond/4;
        if(gap) InterruptAssist(); // frame stalls cannot finish a hold
        const bool resuming=r.paused;
        r.paused=arriving || RescuePaused(p1);
        r.delta=resuming || r.paused || gap ? 0 : (std::min)(int(elapsed),kSecond/10);
        if(failed || (r.remaining-=r.delta)<=0) {
            const double fatal=r.down==1?r.fatalHp:first?n:0;
            WritePlayerStat(id,kInvulFrames,0);
            WritePlayerStat(id,yyc::slot::hp,fatal);
            Log("couch: P%d rescue failed, native death check hp %.1f",r.down,fatal);
            NativeDeath(p1);
            return;
        }
    }
    rescueInput=!r.paused;
    if(P1Down()) {
        WritePlayerStat(id,yyc::slot::hp,1);
        WritePlayerStat(id,kInvulFrames,2);
    }
}
void Draw(CInstance* p2) {
    if(NativeDeathActive()) return;
    actor::DrawShot();
    const auto& p = home::Data();
    const double x=g.x, y=g.y-16.;
    // The rescue prompt is rendered once on the HUD, even with two cameras.
    if(P1Down() || p.hp<=0) return;
    if(g.dodge.frames>0) {
        const auto& d=g.dodge;
        for(int i=0;i<3;++i) {
            const double u=x-(7+i*4)*d.dx,v=y+10-(7+i*4)*d.dy;
            gui::Fill({u-1,v-1,u+1,v+1},home::Color(party::ColorIndex(party::Seat(),home::Config().color1,home::Config().color2)),1.-.25*i);
        }
    }
    if(g.exchange>0 && g.exchange<100) {
        gui::Fill({x-36,y-34,x+36,y-20},gui::Rgb(15,26,44));
        gui::Text(x,y-28,"swap controls",.32,gui::kWhite,gui::kAlignCenter);
        gui::Fill({x-35,y-23,x-35+.70*g.exchange,y-21},home::Color(party::ColorIndex(party::Seat(),home::Config().color1,home::Config().color2)));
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
    if(!g.iced) couch_items::Draw(p2);
}
// A departed seat can return to this save with its pinned recipes. The
// world ID outlives that seat so a title or slot change still clears them.
static void CloseSeat(bool keepGoals) {
    belt::Clear(party::Seat());
#ifdef COUCH_FOUR
    EndCombat();
#endif
    rescueInput=false;
    balance::End();
    couch_input::Reward(0);
    couch_xp::Reset();
    returning={};
    if(!g.joined && g.world<0) return;
    const int world=keepGoals?g.world:-1;
    if(g.joined) {
        puppet::SetEnemiesSeeAll(false);
        actor::Reset();
        Log("couch: P%d left",party::Seat());
    }
    couch_items::Reset(world>=0);
    Local next{};
    next.world=world;
    if(world>=0) {
        // Reconnecting to the same session neither cures status effects
        // nor readies a second instant attack. No elapsed time is charged
        // to an absent player. A title/slot change clears these counters.
        next.room=g.room;
        next.exhaust=g.exhaust;
        next.iced=g.iced;
        next.cooldown=g.cooldown;
        next.dodge.cooldown=g.dodge.cooldown;
        next.aura=g.aura;
    }
    g=next;
}
void Reset() {
#ifdef COUCH_FOUR
    companion::Suspend();
    phones::Leave();
#endif
    party::ChangeSignalRoom(-1);
#ifdef COUCH_FOUR
    for(int i=3;i<=4;++i) party::As(i,[]{CloseSeat(false);});
    party::Clear();
    party::game={};
    lastSample=0;pausedLast=true;voteInterrupted=false;
    couch_input::BlockConfirm(false);
#endif
    CloseSeat(false);
}

// Native IceBolt sets other.freeze after DmgPlayer confirms a hit. P2's
// player Step and End Step are suppressed, so keep a bounded local timer.
// It never writes a player field or survives a room change, death or leave.
void IceHit(int steps) {
    if(!g.joined || g.rescue.failed || g.invulnerable==kReviveProtection ||
       home::Data().hp<=0 || steps<=0 || steps>480) return;
    if(!g.iced) home::Notify("p2 frozen",2);
    g.iced=(std::max)(g.iced,steps);
    g.dodge.frames=0;
    g.stride=0;
    InterruptAssist();
}

static void DamagePartner(int argc, yyc::RValue** args, bool friendly) {
    auto& p=home::Data();
    if (!g.joined || g.rescue.failed || g.invulnerable || g.dodge.frames>3 || p.hp <= 0) return;
    // Both directions of friendly fire cost at most one heart. Never
    // trigger a rescue or use up a fairy on a teammate's swing.
    if(friendly && p.hp<2) return;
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
        if(friendly) p.hp-=1;
        else p.hp = (std::max)(0.f,p.hp-amount*(diff==0 ? .5f : diff==2 ? 1.5f : 1.f));
        if(couch_items::BagOpen(2) || home::SettingsOpen()) home::Alert(2);
        couch_input::Vibrate(party::Seat(),.6f,120);
        g.invulnerable = diff==0 ? 90 : diff==2 ? 45 : 60;
        if(!p.hp) g.iced=0;
        if(!p.hp && first && !puppet::IsActing() && !yyc::IsDeactivated(first) &&
           int(GetBuiltinReal(first,yyc::va::YYVar_room))==g.room && couch_items::TryFairy(first)) {
            g.invulnerable=120;
            g.exhaust=0;
            home::Notify("fairy saved p"+std::to_string(party::Seat()));
            Log("couch: P%d revived by bottled fairy",party::Seat());
            return;
        }
        if (!p.hp) {
            g.dodge.frames=g.rescue.progress=g.recall=0;
            rescueInput=true;
            if(!party::Extended()) puppet::SetEnemiesSeeAll(false);
            home::Notify("p"+std::to_string(party::Seat())+" down   hold a nearby",1);
            balance::meter.Fall(party::Seat());
            Log("couch: P%d downed",party::Seat());
        }
        home::Dirty();
    }
}

void Hurt(int argc, yyc::RValue** args) { DamagePartner(argc,args,false); }
void FriendlyHurt() { DamagePartner(0,nullptr,true); }

// Personal panels and held world actions can consume every button for
// many frames. Gameplay still advances, just without steering or attacks.
static void IdlePartner(CInstance* p1,float px,float py) {
    if(g.invulnerable>0) --g.invulnerable;
    if(g.cooldown>0) --g.cooldown;
    if(g.dodge.cooldown>0) --g.dodge.cooldown;
    g.stride=0;
    if(g.recoil>0) --g.recoil;
    actor::Step();
    ++g.frames;
    if(g.frames%60==0 || g.statMode!=home::Config().progression) Stats(p1);
    const int tool=home::Data().tool;
    if((tool && tool!=SelectedTool()) || g.frames%60==0) actor::Equip(p1,0);
    if(!P1Down()) actor::FriendlySwing(p1,g.x-px,g.y-py);
    Survive(p1,couch_input::Pad{});
    Pose(p1,py);
}

#ifdef COUCH_FOUR
using Controllers=std::array<couch_input::Pad,5>;
// Choose by distance first. A full-health friend must never silently
// redirect a potion to somebody behind them. Reject near ties too.
static int PotionTarget(CInstance* first,int player,int sender){
    const float x=float(GetBuiltinReal(first,YYVar_x)),y=float(GetBuiltinReal(first,YYVar_y));
    const float sx=sender==1?x:home::Data(sender).x,sy=sender==1?y:home::Data(sender).y;
    int target=0;
    float best=100,next=100;
    for(int i=1;i<=4;++i) if(i!=sender && party::Joined(i)){
        const float tx=i==1?x:home::Data(i).x,ty=i==1?y:home::Data(i).y;
        const float distance=std::hypot(tx-sx,ty-sy);
        if(!(distance<=48) || !Unobstructed(first,sx,sy,tx,ty)) continue;
        if(distance<best){next=best;best=distance;target=i;}
        else if(distance<next) next=distance;
    }
    if(!target || next-best<4) return 0;
    const auto hp=target==1?PlayerStat(player,yyc::slot::hp,0):home::Data(target).hp;
    const auto maxHp=target==1?PlayerStat(player,kHealthMax,0):home::Data(target).hpMax;
    return hp>=1 && hp<maxHp ? target : 0;
}
// Read the same raw reports as rescue. CombatShortcut and rescue only
// eat on an unmodified Down press, never the chord or its release.
static bool PotionStep(CInstance* first,int player,int room,int world,const Controllers& pads,bool blocked){
    if(!potion.ready) return true;
    potion.ready=false;
    const auto now=RescueNow();
    const unsigned focus=couch_input::FocusEpoch();
    if(potion.focus!=focus || potion.roster!=party::revision ||
       now<potion.last || now-potion.last>kSecond/5) potion={};
    potion.last=now;potion.focus=focus;potion.roster=party::revision;
    constexpr unsigned trigger=couch_input::kLT,down=XINPUT_GAMEPAD_DPAD_DOWN;
    bool any=false;
    for(int i=1;i<=4;++i) if(party::Joined(i) && (pads[i].down&trigger)) any=true;
    if(!any || blocked || party::game.online!=party::Mask() ||
       party::Count()<2 || Reviving() || NativeDeathActive() || party::Voting() ||
       home::nativeOverlayHidden || home::SettingsOpen() || !home::Config().enabled ||
       couch_input::SharedMenu() || yyc::IsDeactivated(first) ||
       PlayerStat(player,yyc::slot::hp,0)<1){
        potion={};return true;
    }
    bool busy[5]{};
    // A personal panel captures its owner's chord only. A different
    // player can still help a hurt friend who is browsing recipes.
    busy[1]=couch_items::BagOpen(1) || PlayerStat(player,0x443,0)>0;
    for(int i=1;i<=4;++i) if(party::Joined(i)){
        if(!pads[i].connected || pads[i].slot<0 || pads[i].slot!=party::roster[i].device){
            potion={};return true;
        }
        if(i==1) continue;
        party::Scope select(i);
        auto* avatar=puppet::Instance(GuestPeer());
        if(!g.joined || g.returnAfterDeath || !avatar || yyc::IsDeactivated(avatar) ||
           g.slot!=pads[i].slot || g.player!=player || g.room!=room || g.world!=world ||
           !(home::Data().hp>=1)){potion={};return true;}
        busy[i]=couch_items::BagOpen(2) || g.iced || g.dodge.frames || g.recall;
    }
    for(int i=1;i<=4;++i) if(party::Joined(i)){
        const auto& pad=pads[i];
        auto& hold=potion.hold[i];
        if(busy[i]){hold={};continue;}
        if(pad.down==trigger && pad.pressed==trigger){hold={0,0,true};continue;}
        if(!hold.armed || (pad.down==trigger && !hold.target && !pad.pressed)) continue;
        if(pad.down!=(trigger|down) || pad.pressed!=(hold.target?0u:down)){
            hold={};continue;
        }
        const int target=PotionTarget(first,player,i);
        if(!target || (hold.target && target!=hold.target)){
            home::Notify(hold.target?"heal cancelled":"move near one hurt ally",i);
            hold={};continue;
        }
        if(!hold.target){
            hold.target=target;hold.start=now;
            home::Notify("hold to heal player "+std::to_string(target),i);
        } else if(now-hold.start>=3*kSecond/4){
            // Only one overlapping hold can spend on this wound. Another
            // pair can still help each other using the updated stock.
            for(int j=1;j<=4;++j) if(potion.hold[j].target==target){
                potion.hold[j]={};
                if(j!=i) home::Notify("heal cancelled",j);
            }
            if(BossPresent(first)!=party::Fighting() || RescuePaused(first)){potion={};return true;}
            couch_items::GivePotion(first,i,target);
            if(yyc::FindInstance(player)!=first || yyc::IsDeactivated(first) ||
               int(GetBuiltinReal(first,yyc::va::YYVar_room))!=room || WorldSlot()!=world ||
               party::revision!=potion.roster || RescuePaused(first)){
                potion={};return false;
            }
        }
    }
    return true;
}
static void TeamAction(CInstance* first,int player,float x,float y,Controllers& pads,bool blocked){
    float px[5]={0,x},py[5]={0,y};
    unsigned here=0,confirm=0,online=0;
    bool cancel=blocked;
    for(int i=1;i<=4;++i) if(party::Joined(i)){
        if(i>1){px[i]=home::Data(i).x;py[i]=home::Data(i).y;}
        if(std::hypot(px[i]-x,py[i]-y)<=96) here|=party::Bit(i);
        if(pads[i].connected) online|=party::Bit(i);
        if(pads[i].pressed & XINPUT_GAMEPAD_A) confirm|=party::Bit(i);
        if(pads[i].pressed & XINPUT_GAMEPAD_B) cancel=true;
    }
    const bool voting=party::Voting();
    party::VoteStep(here,online,confirm,cancel,partyDelta);
    if(voting) for(int i=2;i<=4;++i) if(i!=party::Caller()){
        pads[i].down&=~(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
        pads[i].pressed&=~(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
    }
    if(!party::Fallen() || blocked) return;
    for(int i=1;i<=4;++i) if(party::Joined(i) && !party::Down(i)){
        if(pads[i].connected && pads[i].pressed==XINPUT_GAMEPAD_DPAD_DOWN && pads[i].down==pads[i].pressed){
            if(i==1) home::Notify(couch_items::HostMeal(first),1);
            else party::As(i,[&]{home::Notify(couch_items::Meal(first),2);});
        }
        bool disabled=false;
        if(i==1) disabled=PlayerStat(player,0x443,0)>0;
        else party::As(i,[&]{disabled=g.iced || g.dodge.frames;});
        if(disabled){party::InterruptSeat(i);continue;}
        int target=0;
        float best=26.01f;
        for(int j=1;j<=4;++j) if(party::Down(j)){
            // Keep a valid ongoing rescue and leave other helpers free
            // to reach a second ally beside the first one.
            const int helper=party::game.falls[j].helper;
            if(helper && helper!=i) continue;
            if(party::game.target[i] && party::game.target[i]!=j) continue;
            const float dist=std::hypot(px[i]-px[j],py[i]-py[j]);
            if(dist<best && Unobstructed(first,px[i],py[i],px[j],py[j])){
                best=dist;target=j;
            }
        }
        const bool button=pads[i].down & XINPUT_GAMEPAD_A;
        if(party::Assist(i,target,button,pads[i].connected,partyDelta)){
            if(target==1) RestoreHost(player);
            else party::As(target,[]{ RestorePartner(); });
            balance::meter.Revive(i);
            Log("party: P%d revived P%d",i,target);
        }
        if(i>1 && button){pads[i].down=0;pads[i].pressed=0;}
    }
    rescueInput=party::Fallen()!=0;
}
static bool PartyGuest(CInstance* first,int room,int player,int world,float x,float y,
                       const Limits& view,couch_input::Pad pad,bool settings,bool incoming){
    int i=party::Seat();
    auto& p=home::Data();
    bool arriving=g.room!=room || g.player!=player;
    if(arriving || incoming || g.returnAfterDeath || p.hp<=0) belt::Clear(i);
    if(arriving){
        actor::Reset();couch_items::CloseBag(2);couch_input::GuardGuestExit();
        g.iced=g.recoil=g.recall=0;g.dodge={};g.stride=0;
    }
    g.room=room;g.player=player;g.world=world;
    auto* guest=puppet::Instance(GuestPeer());
    if(!guest || g.returnAfterDeath){
        Stats(first);actor::Equip(first,0);
        if(g.returnAfterDeath && p.hp<=0) RestorePartner(true);
        const bool sameSeat=!arriving && !incoming && !g.returnAfterDeath && view.overworld;
        g.returnAfterDeath=false;
        if(!sameSeat || !Walkable(first,g.x,g.y))
            Regroup(first,x,y,view,incoming && room==yyc::kRoomGame?&p:nullptr);
        p.x=g.x;p.y=g.y;home::Dirty();Pose(first,y);
        guest=puppet::Instance(GuestPeer());
        if(!guest){Log("party: P%d could not create avatar",i);return false;}
        Log("party: P%d actor=%d at %.1f,%.1f hp=%.1f",i,int(GetBuiltinReal(guest,yyc::va::YYVar_id)),g.x,g.y,p.hp);
    }
    if(arriving || incoming || !pad.connected) pad={};
    const bool panelBefore=i>2 && couch_items::BagOpen(2);
    if(panelBefore && ((pad.pressed|pad.down|pad.released)&XINPUT_GAMEPAD_Y)) {
        // Native menus only accept a borrowed controller in the P2 slot.
        // Never pass a third or fourth player's Y into the P2 handoff.
        constexpr unsigned keep=XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_START;
        pad.pressed&=keep;pad.down&=keep;pad.released&=keep;
    }
    if(party::Down(i) || p.hp<=0){
        // A downed player outside the host's reach may still call for
        // regroup. This uses rescue time and never contributes to a revive.
        if(party::Down(i) && !P1Down() && pad.connected && partyDelta>0 &&
           !party::game.falls[i].helper && !Reachable(first,x,y,26)){
            HoldRegroup(first,x,y,pad,view,partyDelta);
        } else g.recall=0;
        SyncPosition();
        actor::Aim(nullptr,0,0,0,0,false);Pose(first,y);return false;
    }
    g.recall=0;
    if(room==yyc::kRoomGame && !MenuOpen(first)) couch_place::AdvanceTimer(guest);
    const bool frozen=g.iced>0;
    if(frozen) --g.iced;
    if((i==2 && settings) || !pad.connected || frozen){
        actor::Aim(nullptr,0,0,0,0,false);IdlePartner(first,x,y);return false;
    }
    if((!Reviving() && !party::Voting()) || party::Caller()==i){
        const PartyCheck pair(first,guest);
        const bool used=couch_items::Tick(first,guest,pad);
        if(!pair.Valid()) return true;
        if(panelBefore && !couch_items::BagOpen(2)) couch_input::GuardGuestExit();
        if(used){
            g.dodge.frames=0;actor::Aim(nullptr,0,0,0,0,false);
            if(!couch_items::NativeUI(first)) IdlePartner(first,x,y);
            return true;
        }
    } else if(couch_items::BagOpen(2)){IdlePartner(first,x,y);return false;}
    if(g.cooldown>0) --g.cooldown;
    if(g.invulnerable>0) --g.invulnerable;
    if(g.recoil>0) --g.recoil;
    ++g.frames;actor::Step();
    if(g.frames%60==0 || g.statMode!=home::Config().progression) Stats(first);
    if(!P1Down()) actor::FriendlySwing(first,g.x-x,g.y-y);
    if((pad.down&couch_input::kLT) && (pad.pressed&XINPUT_GAMEPAD_B)){
        Regroup(first,x,y,view);home::Notify("back with p1",2);
    }
    if(!ToolStep(first,guest,pad)) return true;
    const bool dodging=DodgeStep(guest,pad,view);
    if(!dodging) Move(guest,pad,view);
    Survive(first,pad);
    SyncPosition();
    const bool action=!g.beltGuard && ((pad.down&couch_input::kRT) || ((pad.down&XINPUT_GAMEPAD_X) && !g.dodge.consumeX));
    const bool attack=p.hp>0 && !dodging && !g.cooldown && action && actor::AttackReady(first);
    if(attack){
        g.cooldown=actor::Period()*(p.energy<=0?2:1);g.recoil=8;
        if(const auto cost=actor::AttackEnergy();cost>0) Spend(cost);
    }
    Pose(first,y);
    actor::Aim(guest,g.x,g.y,g.aimX,g.aimY,belt::Active(party::Seat())<0 && p.hp>0 && !dodging,
               std::hypot(pad.rx,pad.ry)>.22f || action);
    if(attack) actor::Strike(first,guest,g.x,g.y,g.aimX,g.aimY);
    return attack;
}
static void SignalPlace(int seat,int room,double x,double y,const couch_input::Pad& pad){
    constexpr unsigned chord=couch_input::kLT|XINPUT_GAMEPAD_RIGHT_THUMB;
    if(room!=yyc::kRoomGame || !home::Config().hud || !pad.connected ||
       pad.down!=chord || !(pad.pressed&XINPUT_GAMEPAD_RIGHT_THUMB) ||
       couch_items::BagOpen(party::Lane(seat)) || party::Voting() || Reviving() ||
       home::SettingsOpen() || couch_input::SharedMenu()) return;
    if(party::Mark(seat,room,x,y)) couch_input::Vibrate(seat,.18f,65);
}
static bool PartyCover(int reward,bool covered){
    if(!reward && !covered) return false;
    if(couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
    if(home::SettingsOpen()) home::ResetPanel();
    for(int i=2;i<=4;++i) if(party::Joined(i)) party::As(i,[]{
        couch_items::ClosePersonal();actor::Aim(nullptr,0,0,0,0,false);
    });
    party::game.vote={};couch_input::BlockConfirm(false);
    couch_input::Reward(reward);SetViews(nullptr,nullptr,false);
    return true;
}
static void PartyTick(CInstance* first,couch_input::Pad second,int room,int player,int world,int reward,bool covered){
    Controllers pads{{{},couch_input::Primary(),second,couch_input::Extra(3),couch_input::Extra(4)}};
    if(room==9 || (world<0 && IsPartyRoom(room))){
        party::Interrupt();party::game.vote={};couch_input::BlockConfirm(false);
        SetViews(nullptr,nullptr,false);return;
    }
    const auto* mode=yyc::GlobalVar(kGameMode);
    if(!IsPartyRoom(room) || (g.world>=0 && g.world!=world) || !home::Config().enabled ||
        (mode && yyc::ToReal(*mode)!=0)){
        StopViews(first);
        for(int i=1;i<=3;++i) puppet::Destroy(first,net::PeerId(i));
        Reset();return;
    }
    const bool native=couch_items::NativeUI(first) || reward || covered;
    const bool arriving=g.room!=room || g.player!=player;
    const bool votingAtStart=party::Voting() || voteInterrupted;
    voteInterrupted=false;
    if(arriving){
        // Close the old room's panels before its input or positions can
        // reach a new actor. Destroy together so regroup ignores every
        // guest position from the old room, regardless of seat order.
        StopViews(first);
        home::ResetPanel();
        couch_input::SetSharedMenu(false);
        party::game.vote={};
        couch_input::BlockConfirm(false);
        for(int i=2;i<=4;++i) if(party::Joined(i)) party::As(i,[&]{
            couch_items::Reset(true);
            puppet::Destroy(first,GuestPeer());
        });
    }
    const bool protect=Reviving() || party::game.failed || PlayerStat(player,yyc::slot::hp,1)<1;
    unsigned added=0;
    for(int i=2;i<=4;++i){
        party::Scope select(i);
        auto& pad=pads[i];
        const bool start=(pad.pressed & XINPUT_GAMEPAD_START) && !(pad.down & XINPUT_GAMEPAD_BACK);
        const bool leave=couch_input::LeavePressed(pad) && !native && !home::SettingsOpen() &&
            !couch_input::SharedMenu() && !couch_items::BagOpen(2) && !party::Voting();
        if(g.joined){
            if(!protect && (leave || !pad.connected || g.slot!=pad.slot) && home::Data().hp>0){
                puppet::Destroy(first,GuestPeer());
                couch_items::CloseBag(2);actor::Reset();
                g.joined=false;g.slot=-1;g.exchange=0;g.dodge.frames=0;
                belt::Clear(i);
                party::Leave(i);party::game.vote={};
                if(i==2){home::ResetPanel();couch_input::SetSharedMenu(false);}
                Log("party: P%d left mask=%u",i,party::Mask());
            } else {
                if(pad.slot!=g.slot) pad={};
                party::Bind(i,g.slot);
            }
        } else if(!native && !protect && !votingAtStart && pad.connected && start && !leave){
            if(!home::BeforeJoin()) continue;
            g.joined=true;g.slot=pad.slot;
            g.returnAfterDeath=home::Data().hp<=0;
            party::Bind(i,g.slot);added|=party::Bit(i);
            Log("party: P%d joined controller=%d mask=%u",i,g.slot,party::Mask());
        }
    }
    const bool extended=party::Extended();
    if(!extended){
        party::game={};rescueInput=false;couch_input::BlockConfirm(false);
        if(!g.joined){
            // P2 can already be gone when the last guest leaves. The
            // normal duo exit won't run, so release P1's private panel
            // and controller capture here while retaining pinned goals.
            StopViews(first);
            puppet::SetEnemiesSeeAll(false);
            CloseSeat(true);
            home::ResetPanel();
            return;
        }
        // The pair's Handle pass resumes next tick. Do not leave a
        // settings capture over a native menu or reward in the meantime.
        if(native && home::SettingsOpen()) home::ResetPanel();
    }
    if(g.world<0) g.world=world;
    if(!g.joined){g.player=player;g.room=room;}
    if(party::game.failed) return;
    if(PartyCover(reward,covered)) return;
    couch_input::Reward(0);
    if(!extended){
        // P2 remains. A reward or discovery card used the same exit as
        // the party above. Let an existing native menu keep the camera.
        if(native || arriving) SetViews(nullptr,nullptr,false);
        else SetViews(first,puppet::Instance(kPeer),false);
        return;
    }
    const float x=float(GetBuiltinReal(first,YYVar_x)),y=float(GetBuiltinReal(first,YYVar_y));
    const auto view=Screen(first,x,y);
    // Resolve indoor movement before reading coordinates for a revive,
    // a vote or a potion. Downed and idle guests skip the movement pass.
    // On a transition the old room's positions are never actionable.
    bool ready=!native && !added;
    if(ready) for(int i=2;i<=4;++i) if(party::Joined(i)){
        party::Scope select(i);
        if(g.player!=player || g.room!=room || g.world!=world || g.returnAfterDeath ||
           !puppet::Instance(GuestPeer())) {ready=false;continue;}
        KeepInView(first,x,y,view);
        SyncPosition();
    }
    if(!ready) party::Interrupt();
    if(ready) {
        SignalPlace(1,room,x,y,pads[1]);
        for(int i=2;i<=4;++i) if(party::Joined(i)) {
            party::Scope select(i);
            SignalPlace(i,room,g.x,g.y,pads[i]);
        }
    }
    const bool assisting=Reviving();
    if(votingAtStart && !party::Voting()) for(int i=2;i<=4;++i){
        pads[i].down&=~(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
        pads[i].pressed&=~(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
    }
    TeamAction(first,player,x,y,pads,!ready);
    if(!PotionStep(first,player,room,world,pads,!ready || votingAtStart || assisting)) return;
    const bool justCancelled=votingAtStart && !party::Voting();
    couch_input::PanelButtons(pads[2],!native && couch_items::BagOpen(1),!native && couch_items::BagOpen(2));
    const bool reserved=arriving || Reviving() || party::Voting() || justCancelled || party::Fighting();
    if(reserved) home::BeginDecisionFrame();
    const bool settings=!reserved && home::Handle(first,pads[2]);
    if(!arriving && !P1Down() && !Reviving() && !justCancelled && (!party::Voting() || party::Caller()==1))
        couch_items::HostStep(first);
    if(yyc::FindInstance(player)!=first || int(GetBuiltinReal(first,yyc::va::YYVar_room))!=room) return;
    for(int i=2;i<=4;++i) if(party::Joined(i)){
        if(i>2 && (couch_input::SharedMenu() || couch_items::NativeUI(first))) break;
        bool acted;
        {
            party::Scope select(i);
            acted=PartyGuest(first,room,player,world,x,y,view,pads[i],settings,added&party::Bit(i));
        }
        if(yyc::FindInstance(player)!=first || int(GetBuiltinReal(first,yyc::va::YYVar_room))!=room) return;
        // A winning strike or a chest can open a native card during one
        // guest's turn. Stop here before another guest acts under it.
        if(acted && PartyCover(RewardId(first),ScreenCovered(first))) return;
    }
    puppet::SetEnemiesSeeAll(true);
    couch_input::BlockConfirm(party::Voting());
    if(couch_items::NativeUI(first)) SetViews(nullptr,nullptr,false);
    else SetViews(first,puppet::Instance(kPeer),false);
}
#endif
static void TickPair(CInstance* p1) {
    if (session::CurrentRole() != session::Role::kNone || !p1) return;
    const int room=int(GetBuiltinReal(p1,yyc::va::YYVar_room));
    const int player=int(GetBuiltinReal(p1,yyc::va::YYVar_id));
    const int world=IsPartyRoom(room) ? WorldSlot() : -1;
    party::ChangeSignalRoom(world<0?-1:room);
    const bool arriving=g.joined && (g.room!=room || g.player!=player);
    // Cards must block the very first Start + attack, including a return
    // from the skill tree. P1 keeps native reward ownership in solo play.
    const bool inWorld=IsPartyRoom(room);
    const int reward=inWorld ? RewardId(p1) : 0;
    const bool covered=inWorld && ScreenCovered(p1);
    const bool parked=Reviving() && (room==9 || (inWorld && world<0));
    const bool native=parked || reward || covered || ((g.joined || party::Extended()) && !arriving && couch_items::NativeUI(p1));

    if(Reviving()) {
        g.rescue.paused=native;
        rescueInput=!native;
        if(native) InterruptAssist();
    }
    auto pad=couch_input::Poll(couch_items::BagOpen(2) || home::SettingsOpen() || native,
                               g.joined || party::Extended() || returning.pad>=0,native);
#ifdef COUCH_FOUR
    party::Bind(1,couch_input::Primary().slot);
    phones::Poll();
    // Controller-only play should never probe the phone mailbox. Stopping
    // sharing immediately invalidates pending commands and panel requests.
    if(!phones::Running()) companion::Suspend();
    else if(Active() && inWorld && world>=0 && !arriving) {
        unsigned connected=0;
        for(int s=1;s<=4;++s) {
            const auto& device=s==1?couch_input::Primary():s==2?pad:couch_input::Extra(s);
            if(device.connected && device.slot==party::roster[s].device) connected|=party::Bit(s);
        }
        companion::Tick(p1,native || couch_input::SharedMenu() || home::SettingsOpen(),
                        world,room,player,connected);
    } else if(Active() || returning.pad>=0) companion::Pause();
    else companion::Suspend();
    if(g.joined && (arriving || g.beltLead!=couch_input::Primary().slot || g.returnAfterDeath || home::Data().hp<=0))
        belt::Clear(2);
    // The pair path has no TeamAction pass. Publish both raw connections
    // before either bag runs, including the first frame of an unplug.
    if(!party::Extended()) party::game.online=(couch_input::Primary().connected?1u:0u)|(pad.connected?2u:0u);
    const bool recruit=(couch_input::Extra(3).pressed|couch_input::Extra(4).pressed)&XINPUT_GAMEPAD_START;
    if(party::Extended() || (recruit && inWorld && world>=0 && home::Config().enabled && !native &&
        !home::SettingsOpen() && !Reviving() && !g.rescue.failed && !couch_input::SharedMenu() &&
        (g.joined || ((pad.pressed & XINPUT_GAMEPAD_START) && !(pad.down & XINPUT_GAMEPAD_BACK))))) {
        PartyTick(p1,pad,room,player,world,reward,covered);return;
    }
#endif
    const bool livePanels=g.joined && !arriving && !native && !couch_input::SharedMenu() &&
        !home::Testing() && !Reviving();
    couch_input::PanelButtons(pad,livePanels && couch_items::BagOpen(1),
        livePanels && !home::SettingsOpen() && couch_items::BagOpen(2));
    // Both sticks must be held intentionally in open play. This exchanges
    // who drives the two actors, leaving health, inventory and saves alone.
    const bool safe=g.joined && !party::Fighting() && !arriving && g.room==room && world==g.world &&
        IsPartyRoom(room) && !g.rescue.failed && !P1Down() && home::Data().hp>0 &&
        !g.recoil && !g.dodge.frames && !g.recall && !home::SettingsOpen() &&
        !couch_items::BagOpen(1) && !couch_items::BagOpen(2) &&
        !couch_input::SharedMenu() && !native;
    g.exchange=couch_input::Exchange(safe);
    if(g.exchange==100) {
        belt::Clear(2);
        home::Notify("controls swapped   hold both l3 to return");
        couch_input::Vibrate(1,.4f,140);
        couch_input::Vibrate(party::Seat(),.4f,140);
    }
    const bool start = (pad.pressed & XINPUT_GAMEPAD_START) != 0;
    const bool leave=couch_input::LeavePressed(pad) && !native && !home::SettingsOpen() &&
        !couch_input::SharedMenu() && !couch_items::BagOpen(2);
    const bool soloRoom=room==9;
    if(parked) {
        ParkRescue();
        couch_input::Reward(0);
        SetViews(nullptr,nullptr,false);
        if(soloRoom && g.room!=room) {
            StopViews(p1);
            puppet::Destroy(p1,kPeer);
            g.room=room;
        }
        return;
    }
    if((IsPartyRoom(room) && (world<0 || (g.world>=0 && world!=g.world))) ||
       (!IsPartyRoom(room) && !soloRoom && g.world>=0)) {
        const bool active=g.joined;
        if(active) {
            StopViews(p1);
            puppet::Destroy(p1,kPeer);
        }
        if(active || g.world>=0) Reset();
        if(active || world<0) return;
    }
    // A failed rescue belongs to the native defeat screen until Begin
    // Step sees a living host. A missing pad or a held leave chord cannot
    // tear down the seat or clear that guard in the intervening frames.
    if(g.joined && g.rescue.failed && IsPartyRoom(room) && world==g.world) return;
    // A fatal hit can occur after Begin Step and before this input sample.
    // Keep the seat until the next Begin Step starts the real rescue. An
    // unplug on that exact frame must not turn a fall into a fresh join.
    if(g.joined && !arriving && !Reviving() && !g.rescue.failed && !g.returnAfterDeath &&
       home::Config().enabled && IsPartyRoom(room) && (!pad.connected || g.slot!=pad.slot || leave) &&
       (home::Data().hp<=0 || PlayerStat(player,yyc::slot::hp,1)<1)) return;
    // Never let a held button, unplug or slot change complete an assist.
    // Time keeps running while the players reconnect either controller.
    if(Reviving() && home::Config().enabled && IsPartyRoom(room)) {
        auto& r=g.rescue;
        const bool missing=!pad.connected || !couch_input::Primary().connected;
        // Select + B cannot abandon the other actor to native defeat.
        // Ignore the leave edge without restarting a timer or P1 hold.
        if(leave) home::Notify("revive before leaving",2);
        if(missing || r.missing || g.slot!=pad.slot) {
            if(missing!=r.missing) Log("couch: rescue pads connected=%d",int(!missing));
            r.missing=missing;
            InterruptAssist();
            // Process a same-world arrival once even with a missing pad,
            // or every subsequent Begin Step would see an endless fade.
            if(missing && !arriving) return;
            if(!missing) g.slot=pad.slot;
        }
    }
    if (g.joined && !Reviving() && (!home::Config().enabled || !pad.connected || g.slot != pad.slot || leave)) {
        StopViews(p1);
        puppet::Destroy(p1, kPeer);
        CloseSeat(true);
        // Consume a pending Back press so releasing the leave chord does
        // not immediately open the settings on top of solo play.
        if (!party::Fighting() && (!pad.connected || leave)) home::Handle(p1,pad);
        if (!pad.connected) home::Notify("p2 disconnected   reconnect and press start");
        return;
    }
    const bool overworld=room==yyc::kRoomGame;
    if(returning.pad>=0 && (!pad.connected || pad.slot!=returning.pad ||
       !home::Config().enabled || leave ||
       (!soloRoom && room!=returning.room))) returning={};
    if (!IsPartyRoom(room)) {
        if (g.joined) {
            const ReturnSeat seat{g.world,pad.slot,12,g.room};
            StopViews(p1);
            puppet::Destroy(p1, kPeer);
            CloseSeat(soloRoom);
            if(soloRoom && seat.slot>=0) returning=seat;
        }
        if (home::SettingsOpen()) home::ResetPanel();
        return;
    }
    if(!g.joined && g.room!=room) g.iced=0;
    if(arriving){
        StopViews(p1);
        puppet::Destroy(p1,kPeer);
        couch_items::Reset(true);
        home::ResetPanel();
        actor::Reset();
        // A held confirm, attack or dodge from before the fade must not
        // interact with objects near the new door. Release once to rearm.
        couch_input::GuardGuestExit();
        pad.down=pad.pressed=pad.released=0;
        pad.x=pad.y=pad.rx=pad.ry=0;
        g.recoil=g.iced=0;
        g.stride=0;
        Log("couch: party changed room %d -> %d, host %d -> %d",g.room,room,g.player,player);
    }
    g.room=room;
    g.player=player;
    if (world>=0) g.world=world;
    if(reward || covered) {
        // Do not process the same A as loot, an interaction or a rescue.
        // Poll sees a panel until the display ends and gates held P2 input.
        if(couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
        if(home::SettingsOpen()) home::ResetPanel();
        couch_items::ClosePersonal();
        g.dodge.frames=g.recall=0;
        actor::Aim(nullptr,0,0,0,0,false);
        SetViews(nullptr,nullptr,false);
        couch_input::Reward(g.joined ? reward : 0);
        return;
    }
    couch_input::Reward(0);
    if (g.rescue.failed) return;
    if (Reviving() && native) {SetViews(nullptr,nullptr,false);return;}
#ifdef COUCH_FOUR
    if(potion.ready && !PotionStep(p1,player,room,world,Controllers{{{},couch_input::Primary(),pad}},
                                   native || arriving || !g.joined)) return;
#endif
    const bool frozen=g.iced>0 && !native && home::Data().hp>0;
    if(frozen && g.joined) --g.iced;
    if (!Reviving() && !party::Fighting() && home::Handle(p1,pad)) {
        g.dodge.frames=g.recall=0;
        auto* partner=g.joined && !arriving ? puppet::Instance(kPeer) : nullptr;
        actor::Aim(nullptr,0,0,0,0,false);
        const bool playing=partner && !couch_items::NativeUI(p1);
        if(playing) {
            const float x=float(GetBuiltinReal(p1,YYVar_x)),y=float(GetBuiltinReal(p1,YYVar_y));
            if(!overworld) KeepInView(p1,x,y,Screen(p1,x,y));
            IdlePartner(p1,x,y);
        }
        if(playing && !home::Testing()) {
            const PartyCheck pair(p1,partner);
            couch_items::HostStep(p1);
            if(!pair.Valid()) return;
            SetViews(p1,partner,false);
        } else {
            couch_items::ClosePersonal();
            SetViews(nullptr,nullptr,false);
        }
        return;
    }
    const bool incoming=!g.joined;
    if (incoming) {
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
        if(!home::BeforeJoin()) return;
        // Game Over may close the entire session before the native player
        // respawns. A persisted zero then has no live rescue to continue.
        // This also repairs older zero-HP records. A pad reconnect during
        // rescue retains its seat and timer, never entering this branch.
        g.returnAfterDeath=!resume && home::Data().hp==0 && PlayerStat(player,yyc::slot::hp,0)>=1;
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
        // Losing a render instance in the same live world does not
        // imply a join. Preserve the actor's current walkable location.
        if(incoming || arriving || !overworld || g.returnAfterDeath || !Walkable(p1,g.x,g.y))
            Regroup(p1, px, py, view);
        if (incoming && overworld && !arriving && p.hp>0 && std::isfinite(p.x) && std::isfinite(p.y) && std::hypot(p.x-px,p.y-py)>=10 && std::hypot(p.x-px,p.y-py)<128 &&
            view.Contains(p.x,p.y) && Walkable(p1,p.x,p.y) && Unobstructed(p1,px,py,p.x,p.y)) { g.x=p.x; g.y=p.y; }
        p.x=g.x;
        p.y=g.y;
        home::Dirty();
        Pose(p1, py);
        p2 = puppet::Instance(kPeer);
        if (!p2) {
            StopViews(p1);
            if(Reviving()) g.rescue.abort=true;
            else CloseSeat(true);
            return;
        }
        puppet::SetEnemiesSeeAll(p.hp>0);
        Log("couch: P2 regroup %.1f,%.1f", g.x, g.y);
    }
    if(Reviving() && g.rescue.missing) return;
    if(g.returnAfterDeath && !couch_items::NativeUI(p1)) {
        // Never start a second wipe cycle from the same party defeat.
        // Restore a downed partner only after a verified native respawn.
        g.returnAfterDeath=false;
        if(p.hp<=0) {
            RestorePartner(true);
            Log("couch: P2 respawn after party defeat or saved zero HP, slot=%d hp=%.1f",world,p.hp);
        }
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
    if (!Reviving() && p.hp>0) {
#ifdef COUCH_FOUR
        if(!native && !frozen && !arriving) {
            SignalPlace(1,room,px,py,couch_input::Primary());
            SignalPlace(2,room,g.x,g.y,pad);
        }
#endif
        const PartyCheck pair(p1,p2);
        couch_items::HostStep(p1);
        if(!pair.Valid()) return;
        if(p.hp>0) {
            auto input=pad;
            if(frozen && !couch_items::BagOpen(2)) {
                input.down=input.pressed=input.released=0;
                input.x=input.y=input.rx=input.ry=0;
            }
            consumed=couch_items::Tick(p1,p2,input);
            if(!pair.Valid()) return;
        }
    }
    if (consumed) {
        g.dodge.frames=0;
        actor::Aim(nullptr,0,0,0,0,false);
        if(!couch_items::NativeUI(p1)) {
            SetViews(p1,p2,false);
            IdlePartner(p1,px,py);
        } else SetViews(nullptr,nullptr,false);
        return;
    }
    if (p.hp<=0) {
        if (couch_items::BagOpen()) couch_items::CloseBag();
        if (couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
        if (MenuOpen(p1)) { g.recall=0; SetViews(nullptr,nullptr,false); return; }
    }
    const bool cameraTap=(pad.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) && !(pad.down & couch_input::kLT);
    if(overworld) SetViews(p1, p2, !party::Fighting() && cameraTap);
    else if(couch_items::BagOpen(1)) SetViews(p1,p2,false);
    else if(cameraTap)
        home::Notify(IsInterior(room)?"interior   shared view":"dungeon   shared view");
    if (g.cooldown > 0) --g.cooldown;
    if (g.invulnerable > 0) --g.invulnerable;
    if (g.recoil > 0) --g.recoil;
    ++g.frames;
    actor::Step();
    if (g.frames%60==0 || g.statMode!=home::Config().progression) Stats(p1);
    if (!P1Down()) actor::FriendlySwing(p1,g.x-px,g.y-py);
    if (p.hp <= 0) {
        if (P1Down()) return;
        if(P2Down()) {
            auto& r=g.rescue;
            const auto& survivor=couch_input::Primary();
            r.distant=!Reachable(p1,px,py,26);
            if(survivor.pressed==XINPUT_GAMEPAD_DPAD_DOWN && survivor.down==survivor.pressed)
                home::Notify(couch_items::HostMeal(p1),1);
            if(r.distant && HoldRegroup(p1,px,py,pad,view,g.rescue.delta)) r.progress=0;
            else {g.recall=0;Assist(p1,survivor,px,py);}
        }
        p.x=g.x;
        p.y=g.y;
        Pose(p1,py);
        return;
    }
    if(frozen) {
        if(g.dodge.cooldown>0) --g.dodge.cooldown;
        actor::Aim(nullptr,0,0,0,0,false);
        InterruptAssist();
        Survive(p1,couch_input::Pad{});
        Pose(p1,py);
        return;
    }
    if (!P1Down() && (pad.down & couch_input::kLT) && (pad.pressed & XINPUT_GAMEPAD_B)) {
        Regroup(p1,px,py,view);
        home::Notify("back with p1");
        Log("couch: P2 teleport to P1");
    }
    if(P1Down()) {
        if(pad.pressed==XINPUT_GAMEPAD_DPAD_DOWN && pad.down==pad.pressed)
            home::Notify(couch_items::Meal(p1),2);
        g.rescue.distant=!Reachable(p1,px,py,26);
        if(g.rescue.distant && HoldRegroup(p1,px,py,pad,view,g.rescue.delta)) {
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
    if(!ToolStep(p1,p2,pad)) return;
    const bool dodging=DodgeStep(p2,pad,view);
    if(!dodging) Move(p2,pad,view);
    Survive(p1,pad);
    const bool assisting=P1Down() && (pad.down&XINPUT_GAMEPAD_A);
    if(P1Down()) {
        if(dodging) InterruptAssist();
        else Assist(p1,pad,px,py);
    }
    SyncPosition();
    const bool action=!g.beltGuard && ((pad.down&couch_input::kRT) || ((pad.down&XINPUT_GAMEPAD_X) && !g.dodge.consumeX));
    const bool attack = p.hp>0 && !dodging && !g.cooldown && !assisting && action &&
                        actor::AttackReady(p1);
    if (attack) {
        g.cooldown = actor::Period() * (p.energy <= 0 ? 2 : 1);
        g.recoil = 8;
        if(const auto cost=actor::AttackEnergy();cost>0) Spend(cost);
    }
    Pose(p1,py);
    actor::Aim(p2,g.x,g.y,g.aimX,g.aimY,belt::Active(party::Seat())<0 && p.hp>0 && !dodging && !g.rescue.progress,
               std::hypot(pad.rx,pad.ry)>.22f || action);
    if (attack) actor::Strike(p1,p2,g.x,g.y,g.aimX,g.aimY);
#ifdef COUCH_INPUT_TEST
    if (g.frames % 120 == 1)
        Log("couch: P1 %.1f,%.1f P2 %.1f,%.1f hp=%.1f energy=%.1f tool=%d", px, py, g.x, g.y, p.hp,p.energy,p.tool);
#endif
}
void Tick(CInstance* p1) {
    TickPair(p1);
#ifdef COUCH_FOUR
    if(g.joined) party::Bind(2,g.slot);
    else party::Leave(2);
#endif
}
} // namespace coop::couch
