// Each builder drives a separate Forager preview. Native Step events run in
// sequence and each checks the current shared funds before placing anything.
#include "couch_place.h"
#ifdef COUCH_FOUR
#include "party_seats.h"
#include "couch_vitals.h"
#endif
#include "couch_input.h"
#include "couch_home.h"
#include "couch_items.h"
#include "couch.h"
#include "puppet.h"
#include "gui.h"
#include "log.h"
#include "MinHook.h"
#include <algorithm>
#include <cmath>
#include <intrin.h>

namespace coop::couch_place {
namespace {
using namespace yyc;
struct Cursor {
    int owner=0, id=kNoOne, host=kNoOne, structure=-1;
    int direction=0;
    bool confirm=false;
    unsigned insufficient=0;
};
Cursor cursors[cursorCount];
// Translate a caller's guest lane exactly once. Native hooks hold the
// absolute seat and can run when a different guest is selected.
int SeatFor(int owner) {
#ifdef COUCH_FOUR
    return party::Owner(owner);
#else
    return owner;
#endif
}
thread_local Cursor* routed=nullptr;
EventFn step,draw;
using ExistsFn=bool(__cdecl*)(CInstance*,CInstance*,int);
ExistsFn exists;
ScriptFn down,pressed,interact;
thread_local CInstance* routing=nullptr;

CInstance* Current(int owner) {
    if(owner<1 || owner>cursorCount) return nullptr;
    auto& cursor=cursors[owner-1];
    if (!cursor.owner) return nullptr;
    auto* p=FindInstance(cursor.id);
    if (!p || GetBuiltinReal(p,va::YYVar_object_index)!=282) {
        cursor={};
        return nullptr;
    }
    return p;
}
Cursor* Match(CInstance* instance) {
    for(auto& c:cursors) if(c.owner && Current(c.owner)==instance) return &c;
    return nullptr;
}
// objPlayer Step 0, canMove check: ignore only the partner's preview.
// Every other caller, including saving, cutscenes, movement restrictions
// during island creation and normal single-player, sees the vanilla result.
bool __cdecl Exists(CInstance* self,CInstance* other,int object) {
    if(object==282 && _ReturnAddress()==At<void*>(0x009a31ff) && !Current(1)) {
        for(int seat=2;seat<=cursorCount;++seat) {
            if(Current(seat) && self==FindInstance(cursors[seat-1].host)) return false;
        }
    }
    return exists(self,other,object);
}
void __cdecl PlaceDraw(CInstance* self,CInstance* other) {
    if(auto* mine=Match(self)) {
        // GameMaker view_current, read only. 0 is the single native camera.
        const int view=*At<const int*>(0x01b8e118);
#ifdef COUCH_FOUR
        if(party::Extended() || party::roster[mine->owner].pane.view) {
            if(!party::Contains(view,mine->owner)) return;
        } else
#endif
        if((view==1 || view==2) && view!=mine->owner) return;
    }
    draw(self,other);
}
bool Affordable(const Cursor& cursor) {
    auto* first=FindInstance(cursor.host);
    if(!first || GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) return false;
    auto id=Real(cursor.structure);
    RValue* args[]={&id};
    RValue result{};
    At<ScriptFn>(0x00840ea0)(first,first,&result,1,args);
    const double n=ToReal(result);
    Free(&result);
    return std::isfinite(n) && n>=1;
}

void StepWithStock(CInstance* self,CInstance* other,Cursor& mine) {
    auto* player=FindInstance(mine.host);
    std::map<int,int> before;
    const int id=mine.host;
    const bool captured=player && couch_items::Backpack(player,before);
    // Keep the preview responsive but do not spend against a missing
    // snapshot. Otherwise a P2 build can be charged entirely to P1.
    if(!captured) { mine.confirm=false; mine.insufficient=65; }
    step(self,other);
    if(captured && FindInstance(id)==player) couch_items::ReconcileSpend(player,before);
}
void RoutedStep(CInstance* self,CInstance* other,Cursor* mine) {
    auto* previousInstance=routing;
    auto* previousCursor=routed;
    routing=self;
    routed=mine;
    __try {
        if(mine->confirm && mine->owner>=2 && home::Config().bags) StepWithStock(self,other,*mine);
        else step(self,other);
    }
    __finally { routing=previousInstance; routed=previousCursor; mine->confirm=false; }
}
void __cdecl PlaceStep(CInstance* self,CInstance* other) {
    Cursor* mine=Match(self);
    if (!mine) { step(self,other); return; }
#ifdef COUCH_FOUR
    // Native Step callbacks run after our pad dispatch. Select the builder
    // again for the timer and both inventory snapshots. Keep the scope
    // outside the __try block in RoutedStep.
    party::As(mine->owner,[&]{ RoutedStep(self,other,mine); });
#else
    RoutedStep(self,other,mine);
#endif
}
RValue* Answer(RValue* result,bool yes) {
    *result=Real(yes?1.:0.);
    return result;
}
// Only intercept the cursor's *own* game actions. Scripts called as another
// instance (including mod events) still read the normal controller.
RValue* __cdecl Down(CInstance* self,CInstance* other,RValue* r,int n,RValue** args) {
    if(!routing || routing!=self) return down(self,other,r,n,args);
    const int key=n>0?int(ToReal(*args[0])):-1;
    return Answer(r,key>=1 && key<=4 && key==routed->direction);
}
RValue* __cdecl Pressed(CInstance* self,CInstance* other,RValue* r,int n,RValue** args) {
    if(skillChoice && skillChoice==self) return Answer(r,false);
    if(!routing || routing!=self) return pressed(self,other,r,n,args);
    // B is handled once in Step. Avoid native P1 cancellation leaking in.
    return Answer(r,false);
}
RValue* __cdecl Interact(CInstance* self,CInstance* other,RValue* r,int n,RValue** args) {
    if(skillChoice && skillChoice==self) {
#ifdef COUCH_INPUT_TEST
        Log("skill hold routed to selection");
#endif
        return Answer(r,true);
    }
    if(!routing || routing!=self) return interact(self,other,r,n,args);
    auto& cursor=*routed;
    if(!cursor.confirm) return Answer(r,false);
    cursor.confirm=false;
    // The other pad could have spent materials since the picker opened.
    bool ok=Affordable(cursor);
    cursor.insufficient=ok?0u:65u;
    Log("couch: P%d confirm structure %d at %.0f %.0f affordable=%d",party::Owner(cursor.owner),cursor.structure,
        GetBuiltinReal(self,va::YYVar_x),GetBuiltinReal(self,va::YYVar_y),int(ok));
    return Answer(r,ok);
}
} // namespace

int TimerOwner(CInstance* self) {
    if(!routed || routed->owner<2 || routing!=self) return 0;
#ifdef COUCH_FOUR
    auto* guest=puppet::Instance(couch::GuestPeer());
#else
    auto* guest=puppet::Instance(couch::kPeer);
#endif
    return guest?int(GetBuiltinReal(guest,va::YYVar_id)):0;
}
// Partner Step is suppressed. Advance its placement timer on the same
// gameplay clock as the host, including after backing out of a preview.
void AdvanceTimer(CInstance* guest) {
    const int id=int(GetBuiltinReal(guest,va::YYVar_id));
    RValue cd{};
    if(GetVar(id,0x7c,&cd) && IsNumber(cd) && ToReal(cd)>0) {
        auto next=Real((std::max)(0.,ToReal(cd)-1));
        SetVar(id,0x7c,&next);
    }
    Free(&cd);
}
bool Install() {
    auto hook=[](uint32_t address,auto replacement,auto& original) {
        return MH_CreateHook(At<void*>(address),reinterpret_cast<void*>(replacement),
                             reinterpret_cast<void**>(&original))==MH_OK;
    };
    return hook(0x016ec160,Exists,exists) && hook(0x010077f0,PlaceDraw,draw) &&
           hook(0x00fff910,PlaceStep,step) && hook(0x004da820,Down,down) &&
           hook(0x004dada0,Pressed,pressed) && hook(0x004e3240,Interact,interact);
}
#ifdef COUCH_FOUR
int Count() {
    int count=0;
    for(int seat=1;seat<=cursorCount;++seat) if(Current(seat)) ++count;
    return count;
}
#endif
bool Active(int owner) { return Current(SeatFor(owner))!=nullptr; }
CInstance* Focus(int owner) { return Current(SeatFor(owner)); }
void Begin(CInstance* first,int id,int structure,int owner) {
    owner=SeatFor(owner);
    if(owner<1 || owner>cursorCount || !first) return;
    previews[owner-1]={};
    cursors[owner-1]={owner,id,int(GetBuiltinReal(first,va::YYVar_id)),structure};
}
void Close(int owner) {
    owner=SeatFor(owner);
    if(!Current(owner)) return;
    previews[owner-1]={};
    auto& cursor=cursors[owner-1];
    auto* self=Current(owner);
    int id=cursor.id;
    cursor={};
    if(self) CallReal(self,"instance_destroy",{double(id)});
    Log("couch: P%d placement ended",party::Owner(owner));
}
void Step(const couch_input::Pad& pad,int owner) {
    if(!Active(owner)) return;
    if(!pad.connected || (pad.pressed & XINPUT_GAMEPAD_B)) {
        Close(owner);
        return;
    }
    owner=SeatFor(owner);
    auto& cursor=cursors[owner-1];
    if(cursor.insufficient) --cursor.insufficient;
    unsigned b=pad.down;
    const bool vertical=std::abs(pad.y)>std::abs(pad.x);
    cursor.direction=(b & XINPUT_GAMEPAD_DPAD_UP)?1:(b & XINPUT_GAMEPAD_DPAD_RIGHT)?2:
        (b & XINPUT_GAMEPAD_DPAD_DOWN)?3:(b & XINPUT_GAMEPAD_DPAD_LEFT)?4:
        vertical?(pad.y<-.55?1:pad.y>.55?3:0):(pad.x<-.55?4:pad.x>.55?2:0);
    // Native Step moves the cursor before it asks about confirmation.
    // Do not spend on a different tile from the one visible at the press.
    cursor.confirm=!cursor.direction && pad.pressed==XINPUT_GAMEPAD_A && b==XINPUT_GAMEPAD_A;
}
void Draw(int owner,bool bottom) {
    if(!Active(owner) || !gui::ContextHintsAllowed()) return;
    owner=SeatFor(owner);
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    if(!(w>0 && h>0)) return;
    double left=bottom?0:owner==1?0:w*.5,top=bottom && owner==2?h*.5:0;
    double pw=bottom?w:w*.5,ph=bottom?h*.5:h;
    const auto& cfg=home::Config();
    int color=home::Color(owner==1?cfg.color1:cfg.color2);
#ifdef COUCH_FOUR
    if(party::Extended() || party::roster[owner].pane.view) {
        if(!party::Joined(owner)) return;
        const auto& pane=party::roster[owner].pane;
        left=w*pane.x; top=h*pane.y; pw=w*pane.w; ph=h*pane.h;
        bottom=pane.h<1;
        color=home::Color(party::ColorIndex(owner,cfg.color1,cfg.color2));
    }
#endif
    if(!(pw>0 && ph>0)) return;
    double s=(std::min)({w/1000.,h/660.,pw/430.,ph/290.,1.4});
    double center=previews[owner-1].HintY(23*s/ph,bottom);
    double x=left+pw*.5;
#ifdef COUCH_FOUR
    if(party::Extended() || party::roster[owner].pane.view) {
        const auto* plan=home::vitals::CurrentPanels(owner,w,h);
        const auto field=plan?plan->free:gui::Rect{left,top,left+pw,top+ph};
        const int view=party::roster[owner].pane.view;
        int rank=0,count=0;
        unsigned members=0;
        for(int i=1;i<=cursorCount;++i) if(party::Joined(i) && party::roster[i].pane.view==view) {
            members|=party::Bit(i);
            if(Current(i)) {++count;if(i<owner) ++rank;}
        }
        // Every simultaneous builder gets a disjoint horizontal slot.
        // Use the exposed field, not the area behind a teammate's pack.
        if(!count) return;
        const double lane=(field.x2-field.x1)/count;
        if(lane<220*s) return;
        x=field.x1+(rank+.5)*lane;
        s=(std::min)(s,lane/420.);
        const double half=23*s/ph;
        center=-1;
        for(double at:{.79,.34,.57,.67,.26,.48,.18,.88}) {
            if(top+ph*(at-half)<field.y1 || top+ph*(at+half)>field.y2) continue;
            if(bottom && at-half<.39 && at+half>.25) continue;
            bool clear=true;
            for(int i=1;i<=cursorCount;++i) if((members&party::Bit(i)) &&
                previews[i-1].Obstructs(at,half)) {clear=false;break;}
            if(clear) {center=at;break;}
        }
    }
#endif
    if(center<0) return;
    const double y=top+ph*center;
    gui::Fill({x-198*s,y-19*s,x+198*s,y+19*s},gui::Rgb(19,28,47),.95);
    const bool warn=cursors[owner-1].insufficient!=0;
    gui::Text(x,y,"p"+std::to_string(owner)+"  "+(warn?"need materials":"a place   b cancel"),
              s*.86,warn?gui::Rgb(255,154,151):color,gui::kAlignCenter);
}
} // namespace coop::couch_place
