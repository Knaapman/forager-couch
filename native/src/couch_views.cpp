#include "couch.h"
#include "couch_land.h"
#include "couch_compass.h"
#include "couch_home.h"
#include "couch_vitals.h"
#include "couch_items.h"
#include "couch_place.h"
#include "log.h"
#include "gui.h"
#include "MinHook.h"
#include <algorithm>
#include <cmath>

namespace coop::couch {
namespace {
using namespace yyc;
EventFn original, originalGui;
bool ready=false, unavailable=false;
double baseW=0,baseH=0;
int host=-1, guest=-1;
int failures=0, retryIn=0;
// Keep the two actors in the culling envelope even while the game owns
// the camera. Store only coordinates, never a game pointer across events.
struct Party {
    bool valid=false;
    double l=0,r=0,t=0,b=0;
};
Party party;
struct Lens {
    double id, x,y,w,h, px,py,pw,ph;
    double followX,followY;
    double appliedWidth,appliedHeight;
    double left,top,actorX,actorY;
    double panelShift,panelZoom;
    bool placing;
};
struct Layout {
    bool active=false;
    int room=-1;
    double mainCamera=-1;
    Lens lens[2]{};
    int mode=1;
    bool split=false, initialized=false,closePlayers=false;
    double cx=0,cy=0,zoom=1,blend=0,menuPan=0;
    double l=0,r=0,t=0,b=0;
    double portWidth=0,portHeight=0;
    unsigned refresh=0;
    bool checkCull=true;
};
Layout layout;
// Keep the world sprites untouched. Project a short name above each head
// only while the pair is hard to distinguish. In forced split, label the
// player who owns that view. No duplicate names across the divider.
void ClosePlayers(double w,double h,double s,const home::WorldGlyph& glyph) {
    if(!layout.closePlayers || P1Down() || home::Data().hp<=0 ||
       layout.lens[0].placing || layout.lens[1].placing ||
       couch_items::BagOpen(1) || couch_items::BagOpen(2)) return;
    const auto& c=home::Config();
    const int mode=layout.mode;
    const double pw=mode==2?w*.5:w,ph=mode==3?h*.5:h;
    struct Point { double x=0,y=0; } pts[2];
    for(int i=0;i<2;++i){
        const auto& actor=layout.lens[i];
        const auto& eye=layout.lens[mode==1?0:i];
        if(!(eye.appliedWidth>0 && eye.appliedHeight>0)) return;
        const double left=mode==2?pw*i:0,top=mode==3?ph*i:0;
        const double px=left+pw*(actor.actorX-eye.left)/eye.appliedWidth;
        const double py=top+ph*(actor.actorY-eye.top-16)/eye.appliedHeight-16*s;
        const double floor=top+(mode==3 && i?28:106)*s;
        if(!std::isfinite(px) || !std::isfinite(py) || py<floor || py>top+ph-40*s) return;
        pts[i]={std::clamp(px,left+24*s,left+pw-24*s),py};
    }
    if(mode==1 && std::abs(pts[0].x-pts[1].x)<48*s && std::abs(pts[0].y-pts[1].y)<32*s){
        const auto mid=std::clamp(.5*(pts[0].x+pts[1].x),48*s,w-48*s);
        const int left=pts[0].x<=pts[1].x?0:1;
        pts[left].x=mid-24*s;
        pts[1-left].x=mid+24*s;
        pts[0].y=pts[1].y=(std::min)(pts[0].y,pts[1].y);
    }
    // Both close-player labels belong together on a shared camera. Raise
    // the pair as a unit if either would cover an action button. In split
    // view P2's target is only painted in the second view.
    if(glyph.visible) {
        const auto& eye=layout.lens[mode==1?0:1];
        const double gx=(mode==2?pw:0)+pw*(glyph.x-eye.left)/eye.appliedWidth;
        const double gy=(mode==3?ph:0)+ph*(glyph.y-eye.top)/eye.appliedHeight;
        const double rx=9*pw/eye.appliedWidth+24*s, ry=9*ph/eye.appliedHeight+20*s;
        const int first=mode==1?0:1;
        double lift=0;
        for(int i=first;i<2;++i)
            if(std::abs(pts[i].x-gx)<rx && std::abs(pts[i].y-gy)<ry)
                lift=(std::max)(lift,pts[i].y-gy+ry);
        for(int i=first;i<2;++i) {
            pts[i].y-=lift;
            if(pts[i].y<(mode==3?ph+28*s:106*s)) return;
        }
    }
    for(int i=0;i<2;++i) {
        const double x=std::round(pts[i].x),y=std::round(pts[i].y);
        const int tint=home::Color(i?c.color2:c.color1);
        home::vitals::Badge(x,y,i?"p2":"p1",s,tint);
        gui::Fill({x-4*s,y+11*s,x+4*s,y+14*s},tint);
        gui::Fill({x-2*s,y+14*s,x+2*s,y+16*s},tint);
    }
}
void Markers(double w,double h,const home::WorldGlyph& glyph) {
    const auto& c=home::Config();
    if(!c.hud || !layout.active || !layout.initialized || layout.room!=kRoomGame || !Active() ||
       couch_input::SharedMenu() || w<120 || h<120) return;
    const int mode=layout.mode;
    const double s=(std::min)({w/1120.,h/650.,1.45});
    const bool settings=home::SettingsOpen();
    if(!settings) ClosePlayers(w,h,s,glyph);
    const int marks[]={couch_land::Marker(1),couch_land::Marker(2)};
    const bool panel[]={!layout.lens[0].placing && couch_items::BagOpen(1),
                        !layout.lens[1].placing && (couch_items::BagOpen(2) || settings)};
    for(int i=0;i<(mode==1?1:2);++i) {
        auto& eye=layout.lens[i];
        if(mode==1?(panel[0] && panel[1]):panel[i]) continue;
        if(!(eye.appliedWidth>0 && eye.appliedHeight>0)) continue;
        const double pw=mode==2?w*.5:w,ph=mode==3?h*.5:h;
        const double l=mode==2?pw*i:0,t=mode==3?ph*i:0;
        gui::Rect box{l,t,l+pw,t+ph};
        // The shared camera sees both islands even under an open bag.
        // Reproject only into the exposed strip so hidden pins become
        // directional arrows and visible pins keep their world location.
        if(mode==1) {
            const double edge=456.*(std::min)({w/1000.,h/660.,1.4});
            if(panel[0]) box.x1+=edge;
            if(panel[1]) box.x2-=settings?w*.5:edge;
        }
        compass::Projection drawn[3];
        int n=0;
        auto draw=[&](double x,double y,int index,bool pin,bool rescue) {
            const double u=(x-eye.left)/eye.appliedWidth,v=(y-eye.top)/eye.appliedHeight;
            if(!std::isfinite(u) || !std::isfinite(v)) return;
            if(!pin && u>.03 && u<.97 && v>.08 && v<.94) {
                if(!eye.placing) return;
                const double strip=h*(mode==3 ? (i?.9:.41) : .79);
                if(std::abs((u-.5)*pw)>220*s || std::abs(t+v*ph-strip)>45*s) return;
            }
            if(pin && std::hypot(x-eye.actorX,y-eye.actorY)<19) return;
            auto p=compass::Project(box,(l+u*pw-box.x1)/(box.x2-box.x1),v,s,mode==3?i+1:0);
            if(mode!=1 && !eye.placing && p.edge)
                compass::ClearPlayer(p,box,l+pw*(eye.actorX-eye.left)/eye.appliedWidth,
                                     t+ph*(eye.actorY-eye.top)/eye.appliedHeight,s);
            if(eye.placing) {
                // Clear the private "A place / B cancel" strip.
                const double strip=h*(mode==3 ? (i?.9:.41) : .79);
                if(std::abs(p.x-l-pw*.5)<230*s && std::abs(p.y-strip)<51*s) p.y=strip-51*s;
            }
            // Reserve room for the teammate before nearby destination pins.
            for(int j=0;j<n;++j) if(std::hypot(p.x-drawn[j].x,p.y-drawn[j].y)<54*s) return;
            drawn[n++]=p;
            compass::Draw(p,s,home::Color(index?c.color2:c.color1),index+1,pin,rescue);
        };
        if(eye.placing) {
            draw(eye.actorX,eye.actorY,i,false,i?home::Data().hp<=0:P1Down());
            continue;
        }
        if(mode!=1 && !settings) {
            const auto& other=layout.lens[1-i];
            draw(other.actorX,other.actorY,1-i,false,i?P1Down():home::Data().hp<=0);
        }
        for(int j=0;j<2;++j) {
            const int index=(i || (mode==1 && panel[1]))?j:1-j;
            const int tile=marks[index];
            if(tile>=0 && tile<49) draw(96+(tile%7)*192,96+(tile/7)*192,index,true,false);
        }
    }
}
// WorldControl draws even when objPlayer.Step is suspended. Sample the
// live screen here, separately from the controller handoff in couch::Tick.
// Neither a private bag nor one of our two building cursors pauses play.
enum class Cover { Clear, Context, Screen };
int CoverObject(CInstance* world,const char* name) {
    // Asset indices are per type. Require an exact object name match
    // before ever treating a dynamically resolved index as an object.
    RValue arg=String(name),result{};
    const bool found=CallBuiltin("asset_get_index",world,1,&arg,&result);
    const double id=found && IsNumber(result)?ToReal(result):-1;
    Free(&result);Free(&arg);
    if(!(id>=0 && id<512 && std::floor(id)==id)) return -1;
    RValue index=Real(id),actual{};
    const bool same=CallBuiltin("object_get_name",world,1,&index,&actual) &&
                    (actual.kind&kKindMask)==kString && ToString(actual)==name;
    Free(&actual);
    return same?int(id):-1;
}
Cover NativeCover(CInstance* world) {
    // Room 9 still needs home::Draw to transfer skill control even in a
    // fade. The native death animation, item card, orb choice and travel
    // screens own the whole display in playable rooms.
    if(!IsPartyRoom(int(GetBuiltinReal(world,va::YYVar_room)))) return Cover::Clear;
    if(NativeDeathActive()) return Cover::Screen;
    constexpr int itemGet=289,transition=287,zoneLoader=324,orbAllocation=265;
    for(int id:{itemGet,transition,zoneLoader,orbAllocation})
        if(CallReal(world,"instance_exists",{double(id)})!=0) return Cover::Screen;
    if(DiscoveryCard(world)) return Cover::Screen;
    if(!Active()) return Cover::Clear;
    // An actual conversation owns the display even after the controls
    // change hands. Transient world text only suppresses nearby cues.
    static const int speech=CoverObject(world,"objText");
    const bool text=speech>=0 && CallReal(world,"instance_exists",{double(speech)})!=0;
    const bool menu=host>0 && couch_items::FullScreenMenu(FindInstance(host));
    if(text && (menu || couch_input::SharedMenu())) return Cover::Screen;
    if(text || menu || couch_input::SharedMenu()) return Cover::Context;
    return Cover::Clear;
}
void __cdecl WorldGui(CInstance* self,CInstance* other) {
    originalGui(self,other);
    const auto glyph=home::actionGlyph;
    home::actionGlyph={};
    const auto cover=NativeCover(self);
    home::nativeOverlayHidden=cover==Cover::Screen;
    if(home::nativeOverlayHidden) return;
    const gui::ContextHints hints(cover==Cover::Clear);
    gui::Begin(self);
    const double w=gui::GuiWidth(), h=gui::GuiHeight();
    const int ink=gui::Rgb(22,28,44);
    if(gui::ContextHintsAllowed()) {
        if(layout.mode==2) gui::Fill({w/2-2,36,w/2+2,h-76},ink,layout.blend);
        if(layout.mode==3) gui::Fill({0,h/2-2,w,h/2+2},ink,layout.blend);
        Markers(w,h,glyph);
    }
    for(int i=0;i<2;++i) {
        auto& area=couch_place::previews[i];
        area={};
        const auto& eye=layout.lens[i];
        if(!layout.active || !eye.placing || !(eye.appliedHeight>0)) continue;
        if(auto* preview=couch_place::Focus(i+1)) {
            const double y=GetBuiltinReal(preview,va::YYVar_y);
            area={(y-eye.top)/eye.appliedHeight,(eye.actorY-eye.top)/eye.appliedHeight,eye.appliedHeight};
        }
    }
    home::Draw(self,layout.mode);
    gui::End();
}


bool Matches(CInstance* p) {
    return CallReal(p,"view_get_camera",{0})==layout.mainCamera &&
           CallReal(p,"view_get_camera",{1})==layout.lens[0].id &&
           CallReal(p,"view_get_camera",{2})==layout.lens[1].id &&
           CallReal(p,"view_get_surface_id",{1})<0 &&
           CallReal(p,"view_get_surface_id",{2})<0;
}
void Port(CInstance* p,double n,double x,double y,double w,double h) {
    CallReal(p,"view_set_xport",{n,x});
    CallReal(p,"view_set_yport",{n,y});
    CallReal(p,"view_set_wport",{n,w});
    CallReal(p,"view_set_hport",{n,h});
}
void Restore(CInstance* p) {
    if(!layout.active) return;
    // A native screen can exchange camera 0 without exchanging the two
    // borrowed ports. Release each only if it still has our camera.
    const double current=CallReal(p,"view_get_camera",{0});
    const int room=int(GetBuiltinReal(p,va::YYVar_room));
    if(current==layout.mainCamera || room==kRoomGame || room==layout.room) {
        CallReal(p,"view_set_visible",{0,1});
        for(int i=0;i<2;++i) {
            double n=i+1.;
            auto& c=layout.lens[i];
            if(c.id==current || CallReal(p,"view_get_camera",{n})!=c.id ||
               CallReal(p,"view_get_surface_id",{n})>=0) continue;
            CallReal(p,"view_set_visible",{n,0});
            Port(p,n,c.px,c.py,c.pw,c.ph);
            CallReal(p,"camera_set_view_size",{c.id,c.w,c.h});
            CallReal(p,"camera_set_view_pos",{c.id,c.x,c.y});
        }
    }
    layout={};
    Log("split: restored original view");
}
bool Acquire(CInstance* p) {
    if(!CallReal(p,"view_get_visible",{0})) return false;
    layout.mainCamera=CallReal(p,"view_get_camera",{0});
    if(!(layout.mainCamera>=0 && std::isfinite(layout.mainCamera))) return false;
    for(int i=0;i<2;++i) {
        double n=i+1.;
        auto& c=layout.lens[i];
        c.id=CallReal(p,"view_get_camera",{n});
        if(!(c.id>=0 && std::isfinite(c.id)) || c.id==layout.mainCamera || CallReal(p,"view_get_visible",{n}) ||
           CallReal(p,"view_get_surface_id",{n})>=0) return false;
        c.x=CallReal(p,"camera_get_view_x",{c.id});
        c.y=CallReal(p,"camera_get_view_y",{c.id});
        c.w=CallReal(p,"camera_get_view_width",{c.id});
        c.h=CallReal(p,"camera_get_view_height",{c.id});
        c.px=CallReal(p,"view_get_xport",{n});
        c.py=CallReal(p,"view_get_yport",{n});
        c.pw=CallReal(p,"view_get_wport",{n});
        c.ph=CallReal(p,"view_get_hport",{n});
    }
    if(layout.lens[0].id==layout.lens[1].id) return false;
    layout.room=int(GetBuiltinReal(p,va::YYVar_room));
    layout.active=true;
    return true;
}
void LostCamera() {
    if(!failures) Log("split: waiting for free cameras");
    // A map transition can reserve a camera for a few steps. Falling
    // back immediately would teleport a distant P2 to P1. Give the
    // original party a short grace period, then use the native tether
    // and continue checking for a free pair once a second.
    ++failures;
    if(!party.valid || failures>=24) {
        party={};
        unavailable=true;
        retryIn=59;
    }
}
void Bound(int slot,double edge,bool low) {
    auto* v=GlobalVar(slot);
    if(v && IsNumber(*v) && (low ? edge<ToReal(*v) : edge>ToReal(*v))) {
        Free(v);
        *v=Real(edge);
    }
}
void Expand() {
    if(layout.initialized && layout.room==kRoomGame) {
        Bound(slot::cameraLeft,layout.l,true);
        Bound(slot::cameraRight,layout.r,false);
        Bound(slot::cameraTop,layout.t,true);
        Bound(slot::cameraBottom,layout.b,false);
    } else if(party.valid && Active()) {
        Bound(slot::cameraLeft,party.l,true);
        Bound(slot::cameraRight,party.r,false);
        Bound(slot::cameraTop,party.t,true);
        Bound(slot::cameraBottom,party.b,false);
    }
}

// WorldControl may refresh its own bounds immediately before processing
// sleepers. Widen them at the actual script call, keeping vanilla's own
// activation lists and cleanup paths intact.
ScriptFn cull, wake;
template<ScriptFn* Next>
RValue* __cdecl Cull(CInstance* self,CInstance* other,RValue* result,int argc,RValue** args) {
    // CullObject runs for individual objects. Recheck the globals once
    // per batch, on both sides of ProcessCulls, and at WorldControl.
    if((layout.active || party.valid) && self && (Next==&wake || layout.checkCull)) {
        if(GetBuiltinReal(self,va::YYVar_room)==kRoomGame) Expand();
        layout.checkCull=Next==&wake;
    }
    return (*Next)(self,other,result,argc,args);
}

void __cdecl EndWorld(CInstance* self,CInstance* other) {
    layout.checkCull=true;
    original(self,other);
    layout.checkCull=true;
    if(!ready && !layout.active) return;
    const int roomId=int(GetBuiltinReal(self,va::YYVar_room));
    if(layout.active && (layout.room!=roomId || !Matches(self))) Restore(self);
    // Keep the original camera as the movement tether in dungeons and
    // interiors. Borrow only unused views while a pack covers the actors.
    // No spare pair, no replacement view. Never widen indoor cull bounds.
    const bool indoor=roomId!=kRoomGame;
    if(indoor && (!IsPartyRoom(roomId) || !ready || !Active() ||
        couch_input::SharedMenu() || !(couch_items::BagOpen(1) || couch_items::BagOpen(2) || home::SettingsOpen()) ||
        CallReal(self,"view_get_surface_id",{0})>=0)) {
        party={};ready=false;Restore(self);return;
    }
    if(!ready) {Restore(self);return;}
    ready=false;
    CInstance* players[]={FindInstance(host),FindInstance(guest)};
    if(!players[0] || !players[1]) {party={};Restore(self); return;}
    if(retryIn>0) {--retryIn;return;}
    if(!layout.active && !Acquire(self)) {if(!indoor) LostCamera();return;}
    // Keep view 0 intact so the game still owns its zoom and normal UI.
    const double width=CallReal(self,"view_get_wport",{0});
    const double height=CallReal(self,"view_get_hport",{0});
    const double viewH=CallReal(self,"camera_get_view_height",{layout.mainCamera});
    if(!(width>=120 && width<=65536 && height>=120 && height<=65536 && viewH>=60 && viewH<=10000)) {Restore(self);if(!indoor) LostCamera();return;}
    if(!layout.initialized) Log("split: reserved cameras %.0f %.0f",layout.lens[0].id,layout.lens[1].id);
    unavailable=false;
    failures=0;
    baseH=viewH;
    baseW=baseH*width/height;
    double x[2],y[2],cursorX[2]{},cursorY[2]{};
    for(int i=0;i<2;++i) {
        auto& lens=layout.lens[i];
        x[i]=lens.actorX=GetBuiltinReal(players[i],va::YYVar_x);
        y[i]=lens.actorY=GetBuiltinReal(players[i],va::YYVar_y)-6;
        if(!std::isfinite(x[i]) || !std::isfinite(y[i])) {party={};Restore(self);return;}
        lens.placing=false;
        if(auto* preview=couch_place::Focus(i+1)) {
            cursorX[i]=GetBuiltinReal(preview,va::YYVar_x);
            cursorY[i]=GetBuiltinReal(preview,va::YYVar_y)-6;
            lens.placing=std::isfinite(cursorX[i]) && std::isfinite(cursorY[i]);
        }
        auto follow=[&](double current,double target) {
            return !layout.initialized || std::abs(target-current)>18 ? target :
                   current+.34*(target-current);
        };
        lens.followX=follow(lens.followX,x[i]);
        lens.followY=follow(lens.followY,y[i]);
    }
    party={true,(std::min)(x[0],x[1])-24,(std::max)(x[0],x[1])+24,
                (std::min)(y[0],y[1])-32,(std::max)(y[0],y[1])+32};
    const int requested=indoor?0:home::Config().view;
    const double dx=std::abs(x[0]-x[1]),dy=std::abs(y[0]-y[1]);
    // Hysteresis prevents flicker while crossing the edge of a sprite.
    const double threshold=layout.closePlayers?30.:24.;
    layout.closePlayers=dx<=threshold && dy<=threshold;
    const double scale=(std::max)((dx+98)/baseW,(dy+132)/baseH);
    // Hysteresis avoids repeatedly splitting at the edge of a shared view.
    const double distance=(std::max)(dx/(std::min)(baseW*.6,146.),dy/(std::min)(baseH*.51,108.));
    // Measure the occupied GUI edges, excluding live placement cursors.
    const bool panel[]={couch_items::BagOpen(1) && !layout.lens[0].placing,
                        (couch_items::BagOpen(2) || home::SettingsOpen()) && !layout.lens[1].placing};
    const bool browsing=panel[0] || panel[1] || home::SettingsOpen() ||
                        layout.lens[0].placing || layout.lens[1].placing;
    double guiW=0,guiH=0;
    if(panel[0] || panel[1]) {
        guiW=CallReal(self,"display_get_gui_width",{});
        guiH=CallReal(self,"display_get_gui_height",{});
        if(!(guiW>=120 && guiW<=65536 && guiH>=120 && guiH<=65536)) guiW=guiH=0;
    }
    if(indoor && !guiW) {party={};Restore(self);return;}
    // With one (or both) backpacks open, keep nearby players on one
    // island. The midpoint belongs in the exposed part of the screen.
    // Reserve full sprite margins, space below the HUD and above the
    // bottom toolbar. Allow some extra separation before splitting again.
    const double panelFraction=guiW?456.*(std::min)({guiW/1000.,guiH/660.,1.4})/guiW:0.;
    const double coveredL=panel[0]?panelFraction:0.;
    const double coveredR=panel[1]?panelFraction:0.;
    const double gap=1.-coveredL-coveredR;
    const bool single=panel[0]!=panel[1];
    const double spare=single && layout.split ? 10. : 0.;
    const double fit=(std::max)((dx+40.)/(gap*baseW),(dy+40.)/(baseH*.76));
    const bool paired=guiW && requested<2 && !home::SettingsOpen() &&
        !layout.lens[0].placing && !layout.lens[1].placing &&
        (indoor ? fit<=(layout.split?1.38:1.5) :
        (!single || distance<=(layout.split?.83:1.)) &&
        dy+40.+spare<baseH*.76 &&
        dx+40.+spare<gap*baseW);
    bool split=!paired && (browsing || requested>=2 || (requested==0 && distance>(layout.split ? .76 : 1.)));
    // Choose once at separation and retain that axis as long as both views are visible.
    const bool horizontal=indoor || requested==3 || (requested==0 && split &&
        (layout.mode==1 ? dy>dx && y[1]>y[0] : layout.mode==3)) || (!split && layout.mode==3);
    const double mx=(x[0]+x[1])*.5, my=(y[0]+y[1])*.5;
    if(!layout.initialized) {
        layout.cx=mx;
        layout.cy=my;
        layout.blend=split ? 1 : 0;
    }
    layout.split=split;
    const double maximum=requested==1 ? 2.2 : 1.45;
    const double target=std::clamp(scale,1.,maximum);
    layout.zoom+=.11*(target-layout.zoom);
    layout.zoom=(std::max)(layout.zoom,(std::min)(maximum,(std::max)((dx+44)/baseW,(dy+64)/baseH)));
    if(indoor && paired) layout.zoom=(std::max)(layout.zoom,fit);
    layout.cx+=.23*(mx-layout.cx);
    layout.cy+=.23*(my-layout.cy);
    if(std::abs(mx-layout.cx)>16) layout.cx=mx;
    if(std::abs(my-layout.cy)>16) layout.cy=my;
    // At blend 0 both cameras show adjacent halves of the same view. As
    // they part, each eases to the actor's position and native pixel scale.
    layout.blend=std::clamp(layout.blend+(split ? .075 : -.065),0.,1.);
    if(paired) {layout.blend=0;layout.cx=mx;layout.cy=my;}
    else if(browsing || (scale>1.55 && split)) layout.blend=1;
    const double f=layout.blend*layout.blend*(3-2*layout.blend);
    const int mode=f==0 ? 1 : horizontal ? 3 : 2;
    const bool portsChanged=layout.mode!=mode || layout.portWidth!=width ||
                            layout.portHeight!=height || layout.refresh++%120==0;
    layout.portWidth=width;
    layout.portHeight=height;
    if(mode!=layout.mode) Log("split: view %d at separation %.0f, %.0f",mode,dx,dy);
    layout.mode=mode;
    const double zoom=layout.zoom*(1-f)+(horizontal ? 1.32 : 1.)*f;
    // Ease toward the open area, clamping on the first frame so even a
    // player standing behind the newly opened menu stays visible. Let
    // the camera settle back to normal when the menu closes.
    if(mode!=1) layout.menuPan=0;
    else if(paired) {
        const double targetPan=(coveredL-coveredR)*.5;
        const double room=(std::max)(0.,(gap-(dx+40.)/(baseW*zoom))*.5);
        layout.menuPan=std::clamp(layout.menuPan+.26*(targetPan-layout.menuPan),
                                  targetPan-room,targetPan+room);
    } else {
        const double room=(std::max)(0.,.5-(dx*.5+20.+std::abs(mx-layout.cx))/(baseW*zoom));
        layout.menuPan=std::clamp(layout.menuPan*.7,-room,room);
        if(std::abs(layout.menuPan)<.001) layout.menuPan=0;
    }
    const double halfW=std::floor(width/2),halfH=std::floor(height/2);
    // The GUI is often 1280x720 even on a 4K monitor. Match DrawBag,
    // Build, Land and Craft's widest panel in GUI coordinates. The
    // projection below uses the real viewport, including an odd pixel.
    double panelEnd[2]{};
    if(guiW) {
        const double s=(std::min)({guiW/1000.,guiH/(mode==3 ? 878. : 660.),1.4});
        panelEnd[0]=(mode==3 && guiW>1.55*guiH ? .109*guiW : 24*s)+432*s;
        panelEnd[1]=456*s;
    }
    layout.l=party.l; layout.t=party.t;
    layout.r=party.r; layout.b=party.b;
    for(int i=0;i<2;++i) {
        auto& lens=layout.lens[i];
        const double n=i+1., cam=lens.id;
        if(i && mode==1) {CallReal(self,"view_set_visible",{n,0});continue;}
        const double pw=mode==2 ? (i ? width-halfW : halfW) : width;
        const double ph=mode==3 ? (i ? height-halfH : halfH) : height;
        double w=baseW*zoom*pw/width, h=baseH*zoom*ph/height;
        // A centred avatar disappears behind its own menu. Centre it in
        // the exposed strip instead. Hearts stay fixed in the HUD.
        // Never adjust the partner's lens or the placement camera here.
        if(lens.placing || mode==1) lens.panelShift=lens.panelZoom=0;
        else if(panel[i] && guiW) {
            const double cover=std::clamp(panelEnd[i]/(guiW*pw/width),0.,.94);
            lens.panelZoom=std::clamp(36./((1.-cover)*w),1.,1.65)-1.;
            lens.panelShift=(i ? -.5 : .5)*cover;
        } else {
            // Return smoothly to the actor without delaying menu opening.
            lens.panelShift*=.66;
            lens.panelZoom*=.66;
            if(std::abs(lens.panelShift)<.001) lens.panelShift=lens.panelZoom=0;
        }
        w*=1.+lens.panelZoom*f;
        h*=1.+lens.panelZoom*f;
        const double startX=layout.cx+(mode==2 ? (i-.5)*w : 0);
        const double startY=layout.cy+(mode==3 ? (i-.5)*h : 0);
        // The owner of a half may be on the opposite side of the merged
        // world. Keep both subjects in frame during the crossover.
        double left=mode==1 ? layout.cx-w*(.5+layout.menuPan) :
            std::clamp(startX*(1-f)+lens.followX*f-w/2,x[i]-.91*w,x[i]-.09*w);
        double top=mode==1 ? layout.cy-h/2 :
            std::clamp(startY*(1-f)+lens.followY*f-h/2,y[i]-.81*h,y[i]-.19*h);
        if(lens.panelShift) {
            if(panel[i]) left=x[i]-w*(.5+lens.panelShift);
            else left=std::clamp(left-w*lens.panelShift*f,x[i]-.91*w,x[i]-.09*w);
        }
        if(lens.placing) {
            // Fit the builder and cursor together on that player's side.
            // Once too far apart, favour the cursor and mark the builder
            // at the edge instead of shrinking the whole island to fit.
            const double ax=x[i]-cursorX[i],ay=y[i]-cursorY[i];
            const double grow=std::clamp((std::max)(std::abs(ax)/(.74*w),std::abs(ay)/(.48*h)),1.,1.6);
            w*=grow; h*=grow;
            const auto midway=[](double delta,double extent) {
                const double keep=std::clamp(2.-std::abs(delta)/extent,0.,1.);
                return .5*std::clamp(delta,-extent,extent)*keep;
            };
            left=cursorX[i]+midway(ax,.74*w)-.5*w;
            top=cursorY[i]+midway(ay,.48*h)-.445*h;
        }
        if(portsChanged) Port(self,n,mode==2 ? i*halfW : 0,mode==3 ? i*halfH : 0,pw,ph);
        if(portsChanged || std::abs(w-lens.appliedWidth)>.01 || std::abs(h-lens.appliedHeight)>.01) {
            CallReal(self,"camera_set_view_size",{cam,w,h});
            lens.appliedWidth=w;
            lens.appliedHeight=h;
        }
        lens.left=left; lens.top=top;
        CallReal(self,"camera_set_view_pos",{cam,left,top});
        CallReal(self,"view_set_visible",{n,1});
        layout.l=(std::min)(layout.l,left);
        layout.r=(std::max)(layout.r,left+lens.appliedWidth);
        layout.t=(std::min)(layout.t,top);
        layout.b=(std::max)(layout.b,top+lens.appliedHeight);
    }
    layout.initialized=true;
    if(indoor) party={};
    else Expand();
    CallReal(self,"view_set_visible",{0,0});
}
}
bool DiscoveryCard(CInstance* world) {
    if(!world) return false;
    // Both discovery cards have their own Step events that wait for an
    // interaction. They can appear independently of objItemGet.
    static const int cards[]={CoverObject(world,"objNewBuff"),CoverObject(world,"objNewSeed")};
    for(int id:cards)
        if(id>=0 && CallReal(world,"instance_exists",{double(id)})!=0) return true;
    return false;
}

bool HostCueHidden() {
    if(!Active()) return false;
    if(couch_items::BagOpen(1)) return true;
    return layout.active && layout.mode>1 && *At<const int*>(0x01b8e118)==2;
}

bool GuestCueAllowed(CInstance* actor) {
    // DrawEnd runs before WorldGui establishes its scoped hint guard.
    if(!actor || !Active() || NativeCover(actor)!=Cover::Clear) return false;
    if(layout.active && layout.mode!=1) {
        const int view=*At<const int*>(0x01b8e118); // view_current
        if(view==1) return false;
    }
    return true;
}
bool InstallViews() {
    if(MH_CreateHook(yyc::At<void*>(0x004D0DC0),reinterpret_cast<void*>(&Cull<&cull>),
                     reinterpret_cast<void**>(&cull))!=MH_OK ||
       MH_CreateHook(yyc::At<void*>(0x004D21D0),reinterpret_cast<void*>(&Cull<&wake>),
                     reinterpret_cast<void**>(&wake))!=MH_OK)
        Log("split: cull hooks unavailable, using end step bounds only");
    return MH_CreateHook(yyc::At<void*>(0x008F4BD0),reinterpret_cast<void*>(&EndWorld),
                         reinterpret_cast<void**>(&original))==MH_OK &&
           MH_CreateHook(yyc::At<void*>(0x00934370),reinterpret_cast<void*>(&WorldGui),
                         reinterpret_cast<void**>(&originalGui))==MH_OK;
}
void SetViews(CInstance* a,CInstance* b,bool toggle) {
    if(toggle) {
        auto& mode=home::Config().view;
        mode=(mode+1)%4;
        home::SaveSettings();
        unavailable=false;
        failures=retryIn=0;
        const char* names[]={"dynamic view","shared view","vertical split","horizontal split"};
        const char* dutch[]={"automatisch beeld","gedeeld beeld","links en rechts","boven en onder"};
        home::Notify(home::Config().dutch ? dutch[mode] : names[mode]);
    }
    ready=a && b;
    if(!ready) return;
    host=int(GetBuiltinReal(a,va::YYVar_id));
    guest=int(GetBuiltinReal(b,va::YYVar_id));
}
bool SplitRequested(){return !unavailable && home::Config().view!=1;}
#ifdef COUCH_INPUT_TEST
// Geometry only. A passing result says nothing about draw order or occlusion.
std::string LabView() {
    if(!layout.active || !layout.initialized) return party.valid?"native party":"native";
    std::string result="view"+std::to_string(layout.mode);
    for(int i=0;i<2;++i) {
        const auto& eye=layout.lens[layout.mode==1?0:i];
        auto* p=FindInstance(i?guest:host);
        if(!p) {result+=" missing";continue;}
        const double x=GetBuiltinReal(p,va::YYVar_x)-eye.left;
        const double y=GetBuiltinReal(p,va::YYVar_y)-eye.top;
        result+= x>=0 && x<eye.appliedWidth && y>=0 && y<eye.appliedHeight?" in":" out";
    }
    return result;
}
#endif
bool ViewLimits(float& dx,float& dy) {
    if(unavailable) return false;
    if(home::Config().view==1) {
        dx=float((std::max)(80.,baseW*2.2-100));
        dy=float((std::max)(60.,baseH*2.2-112));
    } else {
        dx=dy=1536.f; // full overworld, still reject off-room jumps
    }
    return true;
}
void StopViews(CInstance* self) {
    home::actionGlyph={};
    home::nativeOverlayHidden=false;
    ready=unavailable=false;
    failures=retryIn=0;
    host=guest=-1;
    baseW=baseH=0;
    party={};
    Restore(self);
}
}
