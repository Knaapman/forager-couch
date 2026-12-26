#include "couch.h"
#ifdef COUCH_FOUR
#include "party_seats.h"
#include "phone_transport.h"
#include "couch_views.h"
#include "party_ping.h"
#include "party_rules.h"
#include "couch_strip.h"
#include <chrono>
#include "puppet.h"
#endif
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
Party envelope;
struct Lens {
    double id, x,y,w,h, px,py,pw,ph;
    double followX,followY;
    double appliedWidth,appliedHeight;
    double left,top,actorX,actorY;
    double panelShift,panelZoom;
    bool placing;
    int port;
#ifdef COUCH_FOUR
    spatial::Rect tile;
    bool shown;
    // The animation is tied to this group, not to the borrowed port.
    double originX,originY,originZ,age;
    double seamX,seamY;
    double foldX,foldY,foldZ;
    unsigned docked;
    double releaseAge,releaseX;
    int bossId,bossIndex;
#endif
};
struct Layout {
    bool active=false;
    int room=-1;
    double mainCamera=-1;
    Lens lens[4]{};
    int capacity=2;
#ifdef COUCH_FOUR
    bool adaptive=false;
    spatial::Tracker tracker{};
    spatial::Plan displayed{},merging{};
    double mergeAge=0,labels[4]{},sinceOpen[4]{};
    int cuePort[4]{};
    double guiW=0,guiH=0;
    std::chrono::steady_clock::time_point last{};
    spatial::Position bosses[8]{};
    int bossIds[8]{};
    int bossCount=0;
    spatial::Frame frame{};
    spatial::Position cursor[4]{};
    unsigned placing=0,panels=0;
#endif
    int mode=1;
    bool split=false, initialized=false,closePlayers=false;
    double cx=0,cy=0,zoom=1,blend=0,menuPan=0;
    double l=0,r=0,t=0,b=0;
    double portWidth=0,portHeight=0;
    unsigned refresh=0;
    bool checkCull=true;
};
Layout layout;
#ifdef COUCH_FOUR
// A reward or borrowed full menu can temporarily return every camera to
// Forager. Keep topology alone, never stale actor pointers or timing.
struct ReturnView {
    spatial::Plan plan;
    int room=-1,player=-1;
    unsigned active=0;
} suspended;
#endif
// Keep the world sprites untouched. Project a small arrow above each head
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
        compass::Draw({x,y,0,1,true,false},s,tint,i+1,false,false,true);
    }
}
#ifdef COUCH_FOUR
// A signal stays where it was sent. Float the badge above the sender
// until they move away. Hide it if every nearby spot is already in use.
bool PlaceSignal(compass::CueMap& cues,gui::Rect pane,double u,double v,
                 double sy,compass::Projection& at) {
    if(!std::isfinite(u) || !std::isfinite(v)) return false;
    const double x=pane.x1+u*(pane.x2-pane.x1),y=pane.y1+v*(pane.y2-pane.y1);
    const double s=cues.s;
    if(x<cues.area.x1 || x>cues.area.x2 || y<cues.area.y1 || y>cues.area.y2)
        return cues.Place(pane,u,v,false,at);
    // Player positions are at their feet, while actor clearance uses the
    // centre six world units higher. Keep an alternative on both sides
    // for a short pane whose top and bottom are occupied by the HUD.
    for(double offset:{-16*s,-22*sy-18*s,4*sy+18*s}) {
        for(int shift:{0,-1,1}) {
            at={x+shift*31*s,y+offset};
            if(cues.Claim(compass::Bounds(at,s,false))) return true;
        }
    }
    for(int dir:{-1,1}) {
        at={x+dir*(12*sy+20*s),y-6*sy};
        if(cues.Claim(compass::Bounds(at,s,false))) return true;
    }
    return false;
}
void Signals(compass::CueMap& cues,const Lens& eye,gui::Rect pane) {
    const auto& c=home::Config();
    const double s=cues.s,sy=(pane.y2-pane.y1)/eye.appliedHeight;
    for(int seat=1;seat<=4;++seat) {
        double x,y;
        if(!party::Ping(seat,layout.room,x,y)) continue;
        compass::Projection p;
        if(!PlaceSignal(cues,pane,(x-eye.left)/eye.appliedWidth,(y-eye.top)/eye.appliedHeight,sy,p)) continue;
        const auto accent=home::Color(party::ColorIndex(seat,c.color1,c.color2));
        const auto ink=gui::Rgb(14,26,44);
        // A small attention badge, distinct from a flag or a rescue label.
        auto box=[&](double l,double t,double r,double b,int color) {
            gui::Fill({p.x+l*s,p.y+t*s,p.x+r*s,p.y+b*s},color,.98);
        };
        box(-10,-8,10,8,ink);box(-8,-11,8,11,ink);
        box(-8,-6,8,6,accent);box(-6,-9,6,9,accent);
        box(-2,-6,2,1,ink);box(-2,3,2,6,ink);
        if(p.edge) {
            p.x+=18*s*p.dx;p.y+=18*s*p.dy;
            compass::Draw(p,s,accent,seat,false,false,true);
        }
    }
}
#endif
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
            const bool arrow=!pin && !rescue;
            if(arrow && !eye.placing) {
                const double px=l+pw*(eye.actorX-eye.left)/eye.appliedWidth;
                const double py=t+ph*(eye.actorY-eye.top-4)/eye.appliedHeight;
                const double dx=l+pw*u-px,dy=t+ph*v-py;
                const double len=std::hypot(dx,dy);
                if(len>0) {
                    const double radius=17*(std::max)(pw/eye.appliedWidth,ph/eye.appliedHeight)+10*s;
                    p={px+dx*radius/len,py+dy*radius/len,dx/len,dy/len,true,false};
                    p.x=std::clamp(p.x,box.x1+10*s,box.x2-10*s);
                    p.y=std::clamp(p.y,box.y1+10*s,box.y2-10*s);
                }
            }
            compass::Draw(p,s,home::Color(index?c.color2:c.color1),index+1,pin,rescue,arrow);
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
#ifdef COUCH_FOUR
        if(mode==1 && (panel[0] || panel[1])) continue;
        compass::CueMap cues{box,s,{}};
        cues.area.y1+=(t>0?6:113)*s;
        cues.area.y2-=(t+ph<h?36:109)*s;
        for(int j=0;j<n;++j) cues.Block(compass::Bounds(drawn[j],s,false));
        const double sx=pw/eye.appliedWidth,sy=ph/eye.appliedHeight;
        for(int j=0;j<2;++j) {
            const auto& actor=layout.lens[j];
            const double x=l+(actor.actorX-eye.left)*sx,y=t+(actor.actorY-eye.top)*sy;
            cues.Block({x-12*sx,y-16*sy-25*s,x+12*sx,y+9*sy});
        }
        if(glyph.visible) {
            const double x=l+(glyph.x-eye.left)*sx,y=t+(glyph.y-eye.top)*sy;
            cues.Block({x-9*sx,y-9*sy,x+9*sx,y+9*sy});
        }
        Signals(cues,eye,box);
#endif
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
    const int room=int(GetBuiltinReal(world,va::YYVar_room));
    // rmFeats runs without a player Step. WorldControl can still draw the
    // last party's corner cards on top of feat icons and requirements.
    if(room==10) return Cover::Screen;
    if(!IsPartyRoom(room)) return Cover::Clear;
    if(NativeDeathActive()) return Cover::Screen;
    constexpr int itemGet=289,transition=287,zoneLoader=324,orbAllocation=265;
    constexpr int popup=212,trivia=261,leaderboard=267;
    for(int id:{itemGet,transition,zoneLoader,orbAllocation,popup,trivia,leaderboard})
        if(CallReal(world,"instance_exists",{double(id)})!=0) return Cover::Screen;
    if(DiscoveryCard(world)) return Cover::Screen;
    if(!Active()) return Cover::Clear;
    // The full-width grids spend the left margin on item slots too.
    // Detect their actual objects, including the first draw before an
    // owner is latched. Items and Gear still have a safe roster gutter.
    constexpr int storage=234,socket=235,market=263,trader=264;
    for(int id:{storage,socket,market,trader})
        if(CallReal(world,"instance_exists",{double(id)})!=0) return Cover::Screen;
    // An actual conversation owns the display even after the controls
    // change hands. Transient world text only suppresses nearby cues.
    static const int speech=CoverObject(world,"objText");
    const bool text=speech>=0 && CallReal(world,"instance_exists",{double(speech)})!=0;
    const bool menu=host>0 && couch_items::FullScreenMenu(FindInstance(host));
    if(text && (menu || couch_input::SharedMenu())) return Cover::Screen;
    if(text || menu || couch_input::SharedMenu()) return Cover::Context;
    return Cover::Clear;
}
#ifdef COUCH_FOUR
void SharedPanes() {
    for(int s=1;s<=4;++s) party::SetPane(s,0,0,0,1,1);
}
bool HasPanel(int seat) {
    party::Scope scope(seat);
    return couch_items::BagOpen(seat==1?1:2) || (seat==2 && home::SettingsOpen());
}
bool AnyPanel() {
    for(int s=1;s<=4;++s) if(party::Joined(s) && HasPanel(s)) return true;
    return false;
}
// Project markers into their actual pane. Screen order changes independently
// of seat number. Avoid duplicating an icon over a visible actor.
double Ease(double t);
// PartyDraw paints these after the world cues. Reserve the actual feedback
// lanes, including each owner's badge in a grouped or reuniting camera.
void ReserveHud(compass::CueMap& cues,const home::vitals::PanelPlan& panels,bool split) {
    const double u=(std::min)({panels.width/1120.,panels.height/650.,1.45});
    cues.area=panels.free;
    cues.area.x1+=5*u;
    cues.area.x2-=5*u;
    cues.area.y2-=33*u; // confirmations and crafting progress
    for(int seat=1;seat<=4;++seat) if(panels.members&party::Bit(seat)) {
        const auto area=home::vitals::FeedbackArea(panels,seat);
        if(split && !strip::Compact()) cues.Block({area.x1+7*u,area.y1+4*u,area.x1+45*u,area.y1+25*u});
        if(area.y2<panels.free.y2) cues.Block({area.x1,area.y2-33*u,area.x2,area.y2});
    }
}
void IndoorHints(CInstance* world,double w,double h,unsigned mask,const std::array<home::WorldGlyph,5>& glyphs) {
    const auto& c=home::Config();
    if(!mask || layout.active || !Active() || !c.hud || w<320 || h<180 ||
       !gui::ContextHintsAllowed() || couch_input::SharedMenu() || party::Fighting() ||
       party::Voting() || Reviving() || P1Down() || AnyPanel()) return;
    const int room=int(GetBuiltinReal(world,va::YYVar_room));
    if(!IsDungeon(room) && !IsInterior(room)) return;
    int player=-1;
    for(int seat=2;seat<=4;++seat) if(mask&party::Bit(seat)) {
        const auto& cue=tethers[seat];
        if(!party::Joined(seat) || cue.room!=room || cue.generation!=party::roster[seat].generation ||
           cue.player<=0 || glyphs[seat].visible || (player>0 && player!=cue.player)) mask&=~party::Bit(seat);
        else player=cue.player;
    }
    if(!mask) return;
    auto* first=FindInstance(player);
    if(!first || IsDeactivated(first) || GetBuiltinReal(first,va::YYVar_object_index)!=obj::player ||
       couch_items::FullScreenMenu(first) || !CallReal(world,"view_get_visible",{0}) ||
       CallReal(world,"view_get_surface_id",{0})>=0) return;
    const double cam=CallReal(world,"view_get_camera",{0});
    if(!(cam>=0 && std::isfinite(cam))) return;
    const double l=CallReal(world,"camera_get_view_x",{cam}),t=CallReal(world,"camera_get_view_y",{cam});
    const double cw=CallReal(world,"camera_get_view_width",{cam}),ch=CallReal(world,"camera_get_view_height",{cam});
    if(!(cw>=100 && ch>=90 && std::isfinite(l+t+cw+ch))) return;
    const double sx=w/cw,sy=h/ch,s=(std::min)({w/1120.,h/650.,1.45});
    compass::CueMap cues{{},s,{}};
    ReserveHud(cues,home::vitals::PlanPanels({},w,h,party::Mask(),0),false);
    spatial::Position pos[5]{};
    for(int seat=1;seat<=4;++seat) if(party::Joined(seat)) {
        auto* p=seat==1?first:puppet::Instance(net::PeerId(seat-1));
        if(!p || IsDeactivated(p)) return;
        const double x=(GetBuiltinReal(p,va::YYVar_x)-l)*sx,y=(GetBuiltinReal(p,va::YYVar_y)-t-6)*sy;
        if(!std::isfinite(x+y)) return;
        pos[seat]={x,y};
        cues.Block({x-12*sx,y-16*sy,x+12*sx,y+9*sy});
        if(glyphs[seat].visible) {
            const double gx=(glyphs[seat].x-l)*sx,gy=(glyphs[seat].y-t)*sy;
            cues.Block({gx-9*sx,gy-9*sy,gx+9*sx,gy+9*sy});
        }
    }
    for(int seat=2;seat<=4;++seat) if(mask&party::Bit(seat)) {
        const auto p=pos[seat];
        compass::Projection arrow;
        if(cues.Near(p.x,p.y,pos[1].x-p.x,pos[1].y-p.y,17*(std::max)(sx,sy)+10*s,arrow))
            compass::Draw(arrow,s,home::Color(party::ColorIndex(seat,c.color1,c.color2)),seat,false,false,true);
    }
}
void SpatialGui(double w,double h,const std::array<home::WorldGlyph,5>& glyphs) {
    const auto& c=home::Config();
    const auto& plan=layout.displayed;
    const auto& frame=layout.frame;
    const bool hints=gui::ContextHintsAllowed();
    int marks[4]={-1,-1,-1,-1},colors[4]{};
    bool down[4]{};
    for(int i=0;i<4;++i) {
        if(i<int(std::size(couch_place::previews))) couch_place::previews[i]={};
        if(!(frame.active&(1u<<i))) continue;
        party::Scope scope(i+1);
        marks[i]=couch_land::Marker(i?2:1);
        colors[i]=home::Color(party::ColorIndex(i+1,c.color1,c.color2));
        down[i]=i?home::Data().hp<=0:P1Down();
    }
    for(int n=0;n<plan.Count();++n) {
        const auto& eye=layout.lens[n];
        // The arrow, action prompt and compass must agree on which
        // image contains a guest while adjacent cameras are joining.
        unsigned members=0;
        for(int i=1;i<=4;++i)
            if((frame.active&party::Bit(i)) && party::CueView(i)==eye.port)
                members|=party::Bit(i);
        const auto& a=eye.tile;
        const double l=w*a.x,t=h*a.y,pw=w*a.w,ph=h*a.h;
        gui::Rect box{l,t,l+pw,t+ph};
        if(hints && w>=120 && h>=120) {
            const int ink=gui::Rgb(22,28,44);
            if(l>0) gui::Fill({l-2,(std::max)(36.,t),l+2,box.y2},ink,Ease(eye.seamX));
            if(t>0) gui::Fill({l,t-2,box.x2,t+2},ink,Ease(eye.seamY));
        }
        const double s=(std::min)({w/1120.,h/650.,pw/390.,ph/310.,1.45});
        const auto project=[&](spatial::Position p) {
            return spatial::Position{(p.x-eye.left)/eye.appliedWidth,(p.y-eye.top)/eye.appliedHeight};
        };
        spatial::Position pos[4]{};
        for(int i=0;i<4;++i) if(frame.active&(1u<<i)) {
            pos[i]=project(frame.actor[i]);
            if((members&(1u<<i)) && i<int(std::size(couch_place::previews))) {
                const double cursor=(layout.placing&(1u<<i))?project(layout.cursor[i]).y+6/eye.appliedHeight:-1000.;
                couch_place::previews[i]={cursor,pos[i].y,eye.appliedHeight};
            }
        }
        if(!hints || !c.hud || w<120 || h<120 || (layout.panels&members) ||
           couch_input::SharedMenu() || layout.room!=kRoomGame) continue;
        compass::CueMap cues{{},s,{}};
        auto hud=home::vitals::PlanPanels(a,w,h,plan.members[n],layout.panels);
        if(strip::Compact()) hud=home::vitals::ReadingPlan(hud,a);
        ReserveHud(cues,hud,plan.Count()>1);
        const double sx=pw/eye.appliedWidth,sy=ph/eye.appliedHeight;
        for(int i=0;i<4;++i) if(members&(1u<<i)) {
            const double x=l+pw*pos[i].x,y=t+ph*pos[i].y;
            cues.Block({x-12*sx,y-16*sy,x+12*sx,y+9*sy});
            if(glyphs[i+1].visible) {
                const auto g=project({glyphs[i+1].x,glyphs[i+1].y});
                const double gx=l+pw*g.x,gy=t+ph*g.y;
                cues.Block({gx-9*sx,gy-9*sy,gx+9*sx,gy+9*sy});
            }
        }
        const auto draw=[&](spatial::Position p,int number,int color,bool pin,bool rescue) {
            const bool compact=number && !pin && !rescue;
            compass::Projection at;
            if(compact && !(members&layout.placing)) {
                // In a group, show one cue per missing teammate. Use the
                // nearest visible member, never a point in the empty gap.
                int anchor=-1;
                double best=1e30;
                for(int j=0;j<4;++j) if((members&(1u<<j)) && !down[j]) {
                    const double d=std::hypot((p.x-pos[j].x)*pw,(p.y-pos[j].y)*ph);
                    if(d<best) {anchor=j;best=d;}
                }
                if(anchor>=0) {
                    const double x=l+pw*pos[anchor].x,y=t+ph*pos[anchor].y-4*sy;
                    const double radius=17*(std::max)(sx,sy)+10*s;
                    if(cues.Near(x,y,l+pw*p.x-x,t+ph*p.y-y,radius,at)) {
                        compass::Draw(at,s,color,number,false,false,true);
                        return;
                    }
                }
            }
            if(cues.Place(box,p.x,p.y,compact,at))
                compass::Draw(at,s,color,number,pin,rescue,compact);
        };
        const auto partners=[&](bool rescue) {
            const unsigned targets=frame.active&(~(members|plan.members[n])|layout.placing);
            for(int i=0;i<4;++i) if((targets&(1u<<i)) && down[i]==rescue) {
                const auto p=pos[i];
                if(p.x<=.035 || p.x>=.965 || p.y<=.1 || p.y>=.92) draw(p,i+1,colors[i],false,rescue);
            }
        };
        // A crowded edge must keep rescue, combat and pinned destinations
        // legible before spending space on ordinary party directions.
        partners(true);
        if(!(members&layout.placing)) {
            if(eye.bossIndex>=0 && eye.bossIndex<layout.bossCount) {
                const auto p=project(layout.bosses[eye.bossIndex]);
                // A boss hidden behind a player card is off the usable
                // screen too. Aim the cue at the same target as the lens.
                if(!cues.area.Contains(l+pw*p.x,t+ph*p.y))
                    draw(p,0,gui::Rgb(255,176,107),false,false);
            }
            Signals(cues,eye,box);
            for(int i=0;i<4;++i) if(marks[i]>=0 && marks[i]<49) {
                const spatial::Position p{96.+(marks[i]%7)*192,96.+(marks[i]/7)*192};
                if(std::hypot(p.x-frame.actor[i].x,p.y-frame.actor[i].y)>=19) draw(project(p),i+1,colors[i],true,false);
            }
        }
        partners(false);
        if(members&layout.placing) continue;
        for(int i=0;i<4;++i) if(members&(1u<<i)) {
            if(down[i]) continue;
            bool close=false;
            for(int j=0;j<4;++j) if(i!=j && (frame.active&(1u<<j)) &&
                std::abs(frame.actor[i].x-frame.actor[j].x)<=28 && std::abs(frame.actor[i].y-frame.actor[j].y)<=28)
                close=true;
            if(!close && layout.labels[i]<=0) continue;
            const double x=l+pw*pos[i].x,y=t+ph*pos[i].y;
            compass::Projection arrow;
            if(cues.Near(x,y,0,-1,16*sy+13*s,arrow)) {
                arrow.dy=1;
                compass::Draw(arrow,s,colors[i],i+1,false,false,true);
            }
        }
    }
}
#endif
void __cdecl WorldGui(CInstance* self,CInstance* other) {
    originalGui(self,other);
    const auto glyph=home::actionGlyph;
#ifdef COUCH_FOUR
    const auto glyphs=home::actionGlyphs;
    const unsigned warnings=edgeHints;
    edgeHints=0;
#endif
    home::ClearGlyphs();
    const auto cover=NativeCover(self);
    home::nativeOverlayHidden=cover==Cover::Screen;
    if(home::nativeOverlayHidden) return;
    const gui::ContextHints hints(cover==Cover::Clear);
    gui::Begin(self);
    const double w=gui::GuiWidth(), h=gui::GuiHeight();
#ifdef COUCH_FOUR
    if(cover==Cover::Clear && Active() && IsPartyRoom(int(GetBuiltinReal(self,va::YYVar_room))))
        phone::Draw(self);
    if(layout.adaptive) {
        SpatialGui(w,h,glyphs);
        home::Draw(self,party::Extended()?1:layout.mode,host);
        gui::End();
        return;
    }
    if(warnings) IndoorHints(self,w,h,warnings,glyphs);
#endif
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
    home::Draw(self,layout.mode,host);
    gui::End();
}


#ifdef COUCH_FOUR
bool Aliased(CInstance* p,const Lens& c) {
    for(int port=1;port<=4;++port)
        if(port!=c.port && CallReal(p,"view_get_camera",{double(port)})==c.id) return true;
    return false;
}
#endif
bool Matches(CInstance* p) {
    if(CallReal(p,"view_get_camera",{0})!=layout.mainCamera) return false;
#ifdef COUCH_FOUR
    double ids[5]{layout.mainCamera};
    if(layout.adaptive) {
        if(CallReal(p,"view_get_surface_id",{0})>=0) return false;
        for(int port=1;port<=4;++port) ids[port]=CallReal(p,"view_get_camera",{double(port)});
    }
#endif
    for(int i=0;i<layout.capacity;++i) {
        const auto& c=layout.lens[i];
        const double n=c.port;
#ifdef COUCH_FOUR
        if(layout.adaptive) {
            if(ids[c.port]!=c.id || std::count(ids,ids+5,c.id)!=1) return false;
        } else
#endif
        if(CallReal(p,"view_get_camera",{n})!=c.id) return false;
        if(CallReal(p,"view_get_surface_id",{n})>=0) return false;
#ifdef COUCH_FOUR
        if(layout.adaptive && !c.shown && CallReal(p,"view_get_visible",{n})) return false;
#endif
    }
    return true;
}
void Port(CInstance* p,double n,double x,double y,double w,double h) {
    CallReal(p,"view_set_xport",{n,x});
    CallReal(p,"view_set_yport",{n,y});
    CallReal(p,"view_set_wport",{n,w});
    CallReal(p,"view_set_hport",{n,h});
}
void Restore(CInstance* p) {
#ifdef COUCH_FOUR
    SharedPanes();
    home::vitals::ClearPanels();
#endif
    if(!layout.active) return;
    // A native screen can exchange camera 0 without exchanging the two
    // borrowed ports. Release each only if it still has our camera.
    const double current=CallReal(p,"view_get_camera",{0});
    const int room=int(GetBuiltinReal(p,va::YYVar_room));
    if(current==layout.mainCamera || room==kRoomGame || room==layout.room) {
        CallReal(p,"view_set_visible",{0,1});
        for(int i=0;i<layout.capacity;++i) {
            auto& c=layout.lens[i];
            const double n=c.port;
#ifdef COUCH_FOUR
            if(layout.adaptive && !c.shown && CallReal(p,"view_get_visible",{n})) continue;
#endif
            if(c.id==current || CallReal(p,"view_get_camera",{n})!=c.id ||
               CallReal(p,"view_get_surface_id",{n})>=0) continue;
            CallReal(p,"view_set_visible",{n,0});
            Port(p,n,c.px,c.py,c.pw,c.ph);
#ifdef COUCH_FOUR
            // Restore the port, but never write a shared camera's pose.
            if(layout.adaptive && Aliased(p,c)) continue;
#endif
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
        c.port=i+1;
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
    if(!envelope.valid || failures>=24) {
        envelope={};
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
    } else if(envelope.valid && Active()) {
        Bound(slot::cameraLeft,envelope.l,true);
        Bound(slot::cameraRight,envelope.r,false);
        Bound(slot::cameraTop,envelope.t,true);
        Bound(slot::cameraBottom,envelope.b,false);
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
    if((layout.active || envelope.valid) && self && (Next==&wake || layout.checkCull)) {
        if(GetBuiltinReal(self,va::YYVar_room)==kRoomGame) Expand();
        layout.checkCull=Next==&wake;
    }
    return (*Next)(self,other,result,argc,args);
}

#ifdef COUCH_FOUR
// Borrow only dormant room cameras. An occupied port or a shared camera
// id must never receive our viewport or be restored over its new owner.
void Reserve(CInstance* self,int wanted) {
    double ids[5]{layout.mainCamera};
    for(int i=1;i<=4;++i) ids[i]=CallReal(self,"view_get_camera",{double(i)});
    for(int port=1;port<=4 && layout.capacity<wanted;++port) {
        const double n=port,id=ids[port];
        if(!(id>=0 && std::isfinite(id)) || std::count(ids,ids+5,id)!=1) continue;
        bool reserved=false;
        for(int i=0;i<layout.capacity;++i) if(layout.lens[i].port==port) reserved=true;
        if(reserved || CallReal(self,"view_get_visible",{n}) || CallReal(self,"view_get_surface_id",{n})>=0) continue;
        Lens c{};
        c.port=port;c.id=id;
        c.x=CallReal(self,"camera_get_view_x",{id});
        c.y=CallReal(self,"camera_get_view_y",{id});
        c.w=CallReal(self,"camera_get_view_width",{id});
        c.h=CallReal(self,"camera_get_view_height",{id});
        c.px=CallReal(self,"view_get_xport",{n});
        c.py=CallReal(self,"view_get_yport",{n});
        c.pw=CallReal(self,"view_get_wport",{n});
        c.ph=CallReal(self,"view_get_hport",{n});
        if(!(c.w>0 && c.h>0 && std::isfinite(c.x+c.y+c.w+c.h+c.px+c.py+c.pw+c.ph))) continue;
        layout.lens[layout.capacity++]=c;
        Log("party view: reserved port %d camera %.0f",port,id);
    }
}
bool SpatialStart(CInstance* self,int room) {
    if(!CallReal(self,"view_get_visible",{0}) || CallReal(self,"view_get_surface_id",{0})>=0) return false;
    layout.mainCamera=CallReal(self,"view_get_camera",{0});
    if(!(layout.mainCamera>=0 && std::isfinite(layout.mainCamera))) return false;
    layout.capacity=0;
    Reserve(self,party::Count());
    if(!layout.capacity) {layout={};return false;}
    layout.room=room;
    layout.adaptive=layout.active=true;
    return true;
}
// Camera times are seconds. The fixture supplies an explicit clock so
// a slow compiler or a high-refresh display cannot change a transition.
#ifdef COUCH_HOLD_FIXTURE
double simulatedSeconds=1./60.;
#endif
double CameraSeconds() {
#ifdef COUCH_HOLD_FIXTURE
    return simulatedSeconds;
#else
    const auto now=std::chrono::steady_clock::now(),last=layout.last;
    layout.last=now;
    if(!last.time_since_epoch().count()) return 1./60.;
    return std::clamp(std::chrono::duration<double>(now-last).count(),.001,.1);
#endif
}
constexpr double transition=.30;
double Ease(double t) {
    t=std::clamp(t,0.,1.);
    return t*t*(3.-2.*t);
}
int Members(unsigned mask){
    int n=0;
    for(;mask;mask&=mask-1) ++n;
    return n;
}
struct PaneFit {
    spatial::Bounds track;
    double x0=0,x1=1,y0=0,y1=1;
    double w=0,h=0,fit=1,goal=1,cap=1;
    double top=23,bottom=22,side=19,overflow=0;
    double CenterX(double z) const {return track.X()+(.5-(x0+x1)*.5)*w*z;}
    double CenterY(double z) const {return track.Y()+(.5-(y0+y1)*.5)*h*z;}
    // Visibility is a hard limit even on the first frame after a teleport,
    // a camera loss or a menu change. Clamp both axes independently.
    void Clamp(double& x,double& y,double z) const {
        const double l=track.r+side-(x1-.5)*w*z,r=track.l-side+(.5-x0)*w*z;
        const double t=track.b+bottom-(y1-.5)*h*z,b=track.t-top+(.5-y0)*h*z;
        x=l>=r?(l+r)*.5:std::clamp(x,l,r);
        y=t>=b?(t+b)*.5:std::clamp(y,t,b);
    }
};
using PanelPlan=home::vitals::PanelPlan;
PanelPlan Panels(spatial::Rect tile,unsigned mask) {
    return home::vitals::PlanPanels(tile,layout.guiW,layout.guiH,mask,layout.panels);
}
// Slide an opening card in from the outer screen edge. The solver uses
// the fully open geometry, while the actual camera only needs to clear
// the visible portion. Never slide through a neighbouring viewport.
PanelPlan OpeningPanels(spatial::Rect tile,unsigned mask) {
    auto live=Panels(tile,mask);
    if(!live.panels) return live;
    const double pw=layout.guiW*tile.w,l=layout.guiW*tile.x,r=l+pw;
    double left=0,right=0;
    for(int s=1;s<=4;++s) if(live.panels&party::Bit(s)) {
        auto& area=live.panel[s];
        auto& b=area.box;
        const bool west=b.x1-l<r-b.x2;
        const bool outer=west?l<.5:r>layout.guiW-.5;
        const double full=west?live.left:live.right;
        const double open=outer && !(live.fixed&party::Bit(s))?Ease(layout.sinceOpen[s-1]/.18):1.;
        const double move=full*pw*(1.-open)*(west?-1.:1.);
        b.x1+=move;b.x2+=move;area.x+=move;
        auto& inset=west?left:right;
        inset=(std::max)(inset,full*open);
    }
    live.left=left;live.right=right;
    live.free.x1=l+left*pw;live.free.x2=r-right*pw;
    return live;
}
PaneFit Measure(unsigned mask,spatial::Rect tile,spatial::Bounds track,const PanelPlan& panels) {
    PaneFit f;
    f.w=baseW*tile.w;f.h=baseH*tile.h;
    f.x0=panels.left; f.x1=1.-panels.right;
    // Keep room for the HUD and the player's feet. A warning can appear
    // without changing the lens or moving a row under the player's thumb.
    const double ph=layout.guiH*tile.h;
    f.y0=std::clamp((panels.free.y1-tile.y*layout.guiH)/ph,0.,.39);
    f.y1=std::clamp((panels.free.y2-tile.y*layout.guiH)/ph,.75,1.);
    if(mask&layout.placing) {
        f.top=34;f.side=22;
        for(int i=0;i<4;++i) if((mask&layout.placing)&(1u<<i)) track.Add(layout.cursor[i]);
    }
    double dx=track.r-track.l,dy=track.b-track.t;
    const double spaceX=f.w*(f.x1-f.x0),spaceY=f.h*(f.y1-f.y0);
    f.fit=(std::max)({(dx+2*f.side)/spaceX,(dy+f.top+f.bottom)/spaceY,1.});
    f.cap=tile.w>.999 && tile.h>.999?1./.85:1./.75;
    // A long-range build preview should not zoom the entire party out.
    // In a dedicated pane keep as much of the builder in shot as possible,
    // with an edge arrow back to them once the cursor is out of reach.
    if((mask&layout.placing) && !(mask&(mask-1)) && f.fit>f.cap) {
        f.overflow=f.fit/f.cap;
        const double maxX=(std::max)(0.,spaceX*f.cap-2*f.side);
        const double maxY=(std::max)(0.,spaceY*f.cap-f.top-f.bottom);
        for(int i=0;i<4;++i) if(mask&(1u<<i)) {
            const auto p=layout.cursor[i];
            track.l=(std::max)(track.l,p.x-maxX);track.r=(std::min)(track.r,p.x+maxX);
            track.t=(std::max)(track.t,p.y-maxY);track.b=(std::min)(track.b,p.y+maxY);
        }
        dx=track.r-track.l;dy=track.b-track.t;
        f.fit=(std::max)({(dx+2*f.side)/spaceX,(dy+f.top+f.bottom)/spaceY,1.});
    }
    f.track=track;
    // Extra margin for the direction of travel is optional. Only hard
    // visibility may override readability if the room runs out of cameras.
    f.goal=(std::max)(f.fit,(std::min)(f.cap,(std::max)({1.,(dx+64.)/spaceX,
        (dy+68.)/spaceY,tile.h<.99?104./f.h:1.})));
    return f;
}
double CheckPane(unsigned mask,spatial::Rect tile,void* context) {
    auto& solver=*static_cast<spatial::Solver*>(context);
    const auto panel=Panels(tile,mask);
    const auto f=Measure(mask,tile,solver.group[mask],panel);
    // Geometry below the limit must not change the usual reunion
    // threshold. Poor text size is a preference, not a reason to show
    // three far-away players in a single tiny region of the fourth view.
    if(f.overflow>1.) return 1.+.04*(1.-1./f.overflow);
    const double overload=f.fit/f.cap;
    return overload>1.?overload:!panel.readable && (layout.panels&mask)?1.005:0.;
}
void Bosses(CInstance* self) {
    layout.bossCount=0;
    if(!party::Fighting()) return;
    for(int obj:{24,27,45}) {
        const auto count=CallReal(self,"instance_number",{double(obj)});
        for(int i=0;i<count && i<8 && layout.bossCount<8;++i) {
            const auto id=CallReal(self,"instance_find",{double(obj),double(i)});
            if(!(id>0 && id<2147483647 && std::floor(id)==id)) continue;
            auto* p=FindInstance(int(id));
            if(!p || IsDeactivated(p)) continue;
            const double x=GetBuiltinReal(p,va::YYVar_x),y=GetBuiltinReal(p,va::YYVar_y);
            if(!std::isfinite(x) || !std::isfinite(y)) continue;
            layout.bossIds[layout.bossCount]=int(id);
            layout.bosses[layout.bossCount++]={x,y};
        }
    }
}
int NearestBoss(double x,double y,int previous) {
    int nearest=-1,prior=-1;
    double best=1.e10,priorDistance=0;
    for(int i=0;i<layout.bossCount;++i) {
        const auto& p=layout.bosses[i];
        const double d=(x-p.x)*(x-p.x)+(y-p.y)*(y-p.y);
        if(d<best){best=d;nearest=i;}
        if(layout.bossIds[i]==previous) {prior=i;priorDistance=d;}
    }
    // Two similarly distant sigil bosses must not tug the camera back
    // and forth. Track instance IDs even when GameMaker reorders them.
    return prior>=0 && priorDistance<=1.44*best+144.?prior:nearest;
}
spatial::Position BossLead(double dx,double dy,double rx,double ry) {
    if(rx<=0 || ry<=0) return {};
    // Fade both axes together at the edge of useful tracking range.
    // A boss many screens east shouldn't turn a northbound camera south.
    const double extent=(std::max)(std::abs(dx)/rx,std::abs(dy)/ry);
    const double weight=1.-Ease((extent-1.10)/.40);
    return {weight*std::clamp(dx*.42,-.45*rx,.45*rx),
            weight*std::clamp(dy*.42,-.45*ry,.45*ry)};
}
// A party keeps the same borrowed port as long as possible even when
// its index changes in a new T layout. Restore still owns the original
// properties of the camera bound to each port.
void AssignPorts(const spatial::Plan& old,const spatial::Plan& next,const Lens* previous) {
    int choice[4]={-1,-1,-1,-1};
    unsigned used=0;
    for(int rank:{5,4,3,2,1}) for(int i=0;i<next.Count();++i) if(choice[i]<0) {
        for(int j=0;j<old.Count();++j) if(!(used&(1u<<j))) {
            const int score=next.members[i]==old.members[j]?5:Members(next.members[i]&old.members[j]);
            if(score!=rank) continue;
            choice[i]=j;used|=1u<<j;break;
        }
    }
    for(int i=0;i<layout.capacity;++i) {
        if(choice[i]<0) for(int j=0;j<layout.capacity;++j) if(!(used&(1u<<j))) {
            choice[i]=j;used|=1u<<j;break;
        }
        layout.lens[i]=previous[choice[i]];
    }
}
bool SameSeam(const spatial::Plan& p,const spatial::Rect& tile,bool x) {
    const double edge=x?tile.x:tile.y;
    if(edge<=0) return false;
    for(int j=0;j<p.Count();++j){
        const auto r=p.Tile(j);
        if(std::abs((x?r.x:r.y)-edge)>.105) continue;
        if(x?r.y<tile.y+tile.h && tile.y<r.y+r.h:r.x<tile.x+tile.w && tile.x<r.x+r.w) return true;
    }
    return false;
}
int Parent(const spatial::Plan& p,unsigned mask) {
    for(int i=0;i<p.Count();++i) if((mask&p.members[i])==mask) return i;
    return -1;
}
bool CanFold(const spatial::Plan& prior,const spatial::Plan& next,spatial::Solver& solver) {
    if(next.Count()>=prior.Count() || prior.Count()>layout.capacity || layout.placing) return false;
    unsigned actors=0;
    for(int i=0;i<prior.Count();++i) {
        const auto mask=prior.members[i];
        const auto old=prior.Tile(i);
        const int parent=Parent(next,mask);
        actors|=mask;
        if(parent<0 || CheckPane(mask,old,&solver)>1.) return false;
        if(mask&layout.panels) {
            const auto future=next.Tile(parent);
            if(next.members[parent]!=mask || old.x!=future.x || old.y!=future.y ||
               old.w!=future.w || old.h!=future.h) return false;
        }
    }
    return actors==layout.frame.active;
}
// Keep the children on screen as they approach crops of the proposed
// parent. A turn away or a new panel cancels the fold immediately.
spatial::Plan Present(const spatial::Plan& next,spatial::Solver& solver,double dt) {
    if(layout.initialized && CanFold(layout.displayed,next,solver)) {
        if(!(layout.merging==next)){layout.merging=next;layout.mergeAge=0;}
        layout.mergeAge+=dt;
        if(layout.mergeAge<transition) return layout.displayed;
    }
    layout.mergeAge=0;layout.merging={};
    return next;
}
struct Origin { double x=0,y=0,z=0; int weight=0; };
Origin Reproject(const Lens* previous,const spatial::Plan& old,unsigned mask,spatial::Rect tile) {
    Origin o;
    for(int j=0;j<old.Count();++j) {
        const int weight=Members(old.members[j]&mask);
        const auto& from=previous[j];
        if(!weight || !from.shown || !(from.appliedHeight>0 && from.tile.h>0 && from.tile.w>0)) continue;
        // Project the new centre through the old crops that actually
        // covered it. A visitor arriving from another column must not
        // drag a stationary player toward the off-screen continuation of
        // that column. Both halves still contribute to a full reunion.
        const auto& r=from.tile;
        if(r.x+r.w<=tile.x+.00001 || tile.x+tile.w<=r.x+.00001 ||
           r.y+r.h<=tile.y+.00001 || tile.y+tile.h<=r.y+.00001) continue;
        const double u=(tile.x+tile.w*.5-r.x)/r.w,v=(tile.y+tile.h*.5-r.y)/r.h;
        o.x+=weight*(from.left+from.appliedWidth*u);
        o.y+=weight*(from.top+from.appliedHeight*v);
        o.z+=weight*from.appliedHeight/(r.h*baseH);
        o.weight+=weight;
    }
    if(o.weight){o.x/=o.weight;o.y/=o.weight;o.z/=o.weight;}
    return o;
}
struct FoldPose {
    double x,y,z;
    // Signed clearance of the actor centre from the closest edge.
    double Margin(spatial::Position p,spatial::Rect tile) const {
        return (std::min)(baseW*tile.w*z*.5-std::abs(p.x-x),
                          baseH*tile.h*z*.5-std::abs(p.y-y));
    }
};
// If players have crossed, keeping each one clamped to their old half
// until the last frame makes them jump across the screen. Project each
// adjacent pair into the crops of its future view, including the two
// quarters of a T. Leave unrelated views and shared dividers in place.
unsigned FoldPairs(spatial::Solver& solver,double dt,FoldPose (&pose)[4]) {
    const auto& p=layout.displayed;
    if(layout.mergeAge<=0) return 0;
    const auto mix=Ease(layout.mergeAge/transition);
    unsigned folded=0;
    for(int k=0;k<layout.merging.Count();++k) {
        const auto mask=layout.merging.members[k];
        int child[2]{},count=0;
        for(int i=0;i<p.Count();++i) if(p.members[i]&mask) {
            if(count<2) child[count]=i;
            ++count;
        }
        if(count!=2) continue;
        const auto tile=layout.merging.Tile(k);
        const auto a=p.Tile(child[0]),b=p.Tile(child[1]);
        // A rotating T, a resized column or an unrelated third child
        // can't be treated as two halves of one unbroken image.
        if(std::abs((std::min)(a.x,b.x)-tile.x)>.0001 ||
           std::abs((std::min)(a.y,b.y)-tile.y)>.0001 ||
           std::abs(a.w*a.h+b.w*b.h-tile.w*tile.h)>.0001 ||
           std::abs((std::max)(a.x+a.w,b.x+b.w)-tile.x-tile.w)>.0001 ||
           std::abs((std::max)(a.y+a.h,b.y+b.h)-tile.y-tile.h)>.0001) continue;
        const auto parent=Measure(mask,tile,solver.group[mask],Panels(tile,mask));
        // The HUD offsets the eventual shared centre. When players are
        // close to the seam this can pull a cue into the other crop long
        // before the two images meet. Let the crops meet between groups
        // first, then ease the joined image into its final framing.
        const bool columns=a.x!=b.x;
        const auto& first=solver.group[p.members[child[0]]];
        const auto& second=solver.group[p.members[child[1]]];
        const double lo=columns?first.r:first.b,hi=columns?second.l:second.t;
        const double z=parent.goal;
        const double seam=columns?parent.CenterX(z)+(a.x+a.w-tile.x-.5*tile.w)*baseW*z:
                                  parent.CenterY(z)+(a.y+a.h-tile.y-.5*tile.h)*baseH*z;
        const double gap=lo>hi?(lo+hi)*.5:std::clamp(seam,lo,hi);
        const double shift=std::clamp(gap-seam,-18.,18.)*(1.-Ease((layout.mergeAge/transition-.75)*4.));
        for(int i:child) {
            auto& c=layout.lens[i];
            const auto& t=c.tile;
            const auto& bounds=solver.group[p.members[i]];
            if(layout.mergeAge<=dt) {
                c.foldX=c.left+c.appliedWidth*.5-bounds.X();
                c.foldY=c.top+c.appliedHeight*.5-bounds.Y();
                c.foldZ=c.appliedHeight/(baseH*t.h);
            }
            const double x=parent.CenterX(z)+(t.x+t.w*.5-tile.x-tile.w*.5)*baseW*z+(columns?shift:0.);
            const double y=parent.CenterY(z)+(t.y+t.h*.5-tile.y-tile.h*.5)*baseH*z+(columns?0.:shift);
            pose[i]={(1.-mix)*(bounds.X()+c.foldX)+mix*x,(1.-mix)*(bounds.Y()+c.foldY)+mix*y,
                     (1.-mix)*c.foldZ+mix*z};
        }
        int port[4]{};
        bool covered=true;
        for(int j=0;j<4;++j) if(mask&(1u<<j)) {
            const auto actor=layout.frame.actor[j];
            const int side=(p.members[child[0]]&(1u<<j))?0:1;
            const int here=child[side],there=child[1-side];
            const double room=pose[here].Margin(actor,layout.lens[here].tile);
            const double other=pose[there].Margin(actor,layout.lens[there].tile);
            if(room<0 && other<0) {covered=false;break;}
            if(room<0) port[j]=layout.lens[there].port;
        }
        // Hand off a prompt only when everyone is still on camera.
        if(!covered) continue;
        for(int j=0;j<4;++j) if(port[j]) layout.cuePort[j]=port[j];
        for(int i:child) folded|=1u<<i;
    }
    return folded;
}
void SpatialFrame(CInstance* self,int room) {
    const bool indoor=room!=kRoomGame;
    const auto fail=[&](){
        if(layout.initialized) suspended={layout.displayed,room,host,layout.tracker.active};
        Restore(self);
        if(!indoor) LostCamera();
    };
    if(!layout.active && !SpatialStart(self,room)) {fail();return;}
    const double width=CallReal(self,"view_get_wport",{0}),height=CallReal(self,"view_get_hport",{0});
    const double viewH=CallReal(self,"camera_get_view_height",{layout.mainCamera});
    if(!(width>=120 && width<=65536 && height>=120 && height<=65536 && viewH>=60 && viewH<=10000)) {
        fail();return;
    }
    const auto refresh=layout.refresh++;
    const bool resize=width!=layout.portWidth || height!=layout.portHeight;
    if(layout.capacity<party::Count() && (layout.frame.active!=party::Mask() || refresh%60==0))
        Reserve(self,party::Count());
    baseH=viewH;
    baseW=viewH*width/height;
    auto& frame=layout.frame;
    frame={party::Mask(),0,{},baseW,baseH};
    layout.placing=layout.panels=0;
    for(int i=0;i<4;++i) {
        const unsigned bit=1u<<i;
        if(!(frame.active&bit)) continue;
        party::Scope scope(i+1);
        auto* p=i==0?FindInstance(host):i==1 && guest>0?FindInstance(guest):puppet::Instance(net::PeerId(i));
        if(!p) {fail();return;}
        auto& pos=frame.actor[i];
        pos={GetBuiltinReal(p,va::YYVar_x),GetBuiltinReal(p,va::YYVar_y)-6};
        if(!std::isfinite(pos.x) || !std::isfinite(pos.y)) {fail();return;}
        if(auto* preview=couch_place::Focus(i?2:1)) {
            auto& target=layout.cursor[i];
            target={GetBuiltinReal(preview,va::YYVar_x),GetBuiltinReal(preview,va::YYVar_y)-6};
            if(std::isfinite(target.x) && std::isfinite(target.y)) layout.placing|=bit;
        }
        if(!(layout.placing&bit) && HasPanel(i+1)) layout.panels|=bit;
    }
    frame.seconds=CameraSeconds();
    const double dt=frame.seconds;
    for(int i=0;i<4;++i)
        layout.sinceOpen[i]=layout.panels&(1u<<i)?(std::min)(.18,layout.sinceOpen[i]+dt):0.;
    layout.guiW=CallReal(self,"display_get_gui_width",{});
    layout.guiH=CallReal(self,"display_get_gui_height",{});
    if(!(layout.guiW>=120 && layout.guiW<=65536 && layout.guiH>=120 && layout.guiH<=65536)) {
        layout.guiW=width;layout.guiH=height;
    }
    Bosses(self);
    frame.combat=party::Fighting();
    spatial::Solver solver(frame,layout.capacity);
    solver.frame.readers=layout.panels;
    // With no overlays, pressure comes solely from actors moving apart.
    // Prefer a new subdivision over rotating everyone's active windows.
    solver.actorBounds=!layout.panels && !layout.placing;
    solver.frame.pressure=CheckPane;
    solver.frame.context=&solver;
    if(!layout.initialized && suspended.room==room && suspended.player==host &&
       suspended.active==frame.active && suspended.plan.Count()<=layout.capacity)
        layout.tracker.Resume(suspended.plan,suspended.active);
    suspended={};
    const auto prior=layout.displayed;
    // The tracker can request a reunion before the divider has vanished.
    // Until that frame the visible panes, including their locked sides,
    // remain authoritative if someone changes direction or opens a menu.
    const bool folding=layout.mergeAge>0 && layout.tracker.active==frame.active;
    if(layout.mergeAge>0 && !folding) layout.tracker.Resume(prior,layout.tracker.active);
    if(folding && (!CanFold(prior,layout.merging,solver) || solver.Rate(layout.merging).pressure>1.))
        layout.tracker.Resume(prior,frame.active);
    // Reserve fixed seats only when every player actually has a camera.
    // On constrained maps keep the adaptive solver and its visibility
    // guarantees. Retry automatically when the borrowed ports return.
    const bool assigned=fixedSeats && party::Extended() && !indoor && layout.capacity>=party::Count();
    auto requested=assigned?AssignedSeats(frame.active):layout.tracker.Update(solver);
    if(assigned && (layout.tracker.active!=frame.active || !(layout.tracker.current==requested)))
        layout.tracker.Resume(requested,frame.active);
    bool together=false;
    if(folding && requested==layout.merging && !layout.tracker.Reunion(solver,prior,requested,together)) {
        layout.tracker.Resume(prior,frame.active);
        requested=prior;
    }
    const auto plan=Present(requested,solver,dt);
    layout.displayed=plan;
    const auto& all=solver.group[frame.active];
    envelope={true,all.l-24,all.r+24,all.t-32,all.b+32};
    layout.l=envelope.l;layout.r=envelope.r;layout.t=envelope.t;layout.b=envelope.b;
    layout.portWidth=width;layout.portHeight=height;
    const bool change=!layout.initialized || !(prior==plan);
    if(change) Log("party view: shape %d masks %x/%x/%x/%x capacity %d",plan.shape,
        plan.members[0],plan.members[1],plan.members[2],plan.members[3],layout.capacity);
    Lens previous[4];
    std::copy(layout.lens,layout.lens+4,previous);
    if(change && layout.initialized) AssignPorts(prior,plan,previous);
    std::fill(layout.cuePort,layout.cuePort+4,0);
    FoldPose fold[4]{};
    const unsigned folded=FoldPairs(solver,dt,fold);
    home::vitals::ClearPanels();
    for(auto& timer:layout.labels) timer=(std::max)(0.,timer-dt);
    for(int i=0;i<layout.capacity;++i) {
        auto& c=layout.lens[i];
        const double n=c.port;
        if(i>=plan.Count()) {
            if(c.shown) CallReal(self,"view_set_visible",{n,0});
            c.shown=false;
            continue;
        }
        const unsigned mask=plan.members[i];
        const auto tile=plan.Tile(i);
        const double px=std::floor(width*tile.x),py=std::floor(height*tile.y);
        const double pw=std::floor(width*(tile.x+tile.w))-px,ph=std::floor(height*(tile.y+tile.h))-py;
        const double dx=pw/width,dy=ph/height;
        c.tile={px/width,py/height,dx,dy};
        const auto panels=OpeningPanels(c.tile,mask);
        home::vitals::PublishPanels(panels);
        const auto f=Measure(mask,c.tile,solver.group[mask],panels);
        const int before=Parent(prior,mask);
        const bool same=layout.initialized && before>=0 && prior.members[before]==mask;
        const bool reshape=!same || resize || (change && (std::abs(prior.Tile(before).w-tile.w)>.001 ||
            std::abs(prior.Tile(before).h-tile.h)>.001 || std::abs(prior.Tile(before).x-tile.x)>.001 ||
            std::abs(prior.Tile(before).y-tile.y)>.001));
        for(int k=0;k<4;++k) if(mask&(1u<<k)) {
            party::SetPane(k+1,c.port,c.tile.x,c.tile.y,dx,dy,layout.cuePort[k]);
            if(!same && (layout.initialized || plan.Count()>1)) layout.labels[k]=1.;
        }
        double z=f.goal,cx=f.CenterX(z),cy=f.CenterY(z);
        c.bossIndex=NearestBoss(f.track.X(),f.track.Y(),same?c.bossId:0);
        c.bossId=c.bossIndex>=0?layout.bossIds[c.bossIndex]:0;
        if(c.bossIndex>=0) {
            const auto& boss=layout.bosses[c.bossIndex];
            // Show a nearby threat if the current magnification permits.
            // A distant one gets a compass cue, never a map-wide zoom.
            const double rx=(.5*(f.x1-f.x0)*f.w*z-18),ry=(.5*(f.y1-f.y0)*f.h*z-20);
            const auto lead=BossLead(boss.x-f.track.X(),boss.y-f.track.Y(),rx,ry);
            cx+=lead.x;cy+=lead.y;
        }
        const unsigned docked=layout.panels&mask;
        if(reshape || (docked&~c.docked)) c.releaseAge=.18;
        else if(c.docked&~docked) {
            c.releaseX=c.left+c.appliedWidth*.5-cx;
            c.releaseAge=0.;
        }
        c.docked=docked;
        if(c.releaseAge<.18) {
            c.releaseAge+=dt;
            cx+=c.releaseX*(1.-Ease(c.releaseAge/.18));
            c.followX=cx;
        }
        if(reshape) {
            const auto from=Reproject(previous,prior,mask,c.tile);
            c.followX=cx;c.followY=cy;
            c.originX=from.x;c.originY=from.y;c.originZ=from.z;
            c.age=from.weight?0.:transition;
            c.seamX=layout.initialized && SameSeam(prior,tile,true)?1.:0.;
            c.seamY=layout.initialized && SameSeam(prior,tile,false)?1.:0.;
        } else {
            // The camera is still while mining. Once an actor pushes past
            // the window it follows smoothly, without chasing every step.
            const double sx=(std::min)(6.,f.w*(f.x1-f.x0)*.05);
            const double sy=(std::min)(4.,f.h*(f.y1-f.y0)*.05);
            c.followX=std::clamp(c.followX,cx-sx,cx+sx);
            c.followY=std::clamp(c.followY,cy-sy,cy+sy);
            cx=c.followX;cy=c.followY;
        }
        if(c.age<transition){
            const auto mix=Ease(c.age/transition);
            cx=c.originX+(cx-c.originX)*mix;cy=c.originY+(cy-c.originY)*mix;
            z=c.originZ+(z-c.originZ)*mix;
            c.age+=dt;
        } else if(!reshape && c.appliedWidth>0 && c.appliedHeight>0) {
            const double ox=c.left+c.appliedWidth*.5,oy=c.top+c.appliedHeight*.5;
            const double oz=c.appliedHeight/f.h;
            const double pan=1.-std::exp(-dt*17.);
            cx=ox+pan*(cx-ox);cy=oy+pan*(cy-oy);
            z=oz+(1.-std::exp(-dt*11.))*(z-oz);
        }
        const double fade=dt/transition;
        c.seamX=(std::min)(1.,c.seamX+fade);c.seamY=(std::min)(1.,c.seamY+fade);
        const bool paired=(folded&(1u<<i))!=0;
        if(paired) {
            cx=fold[i].x;cy=fold[i].y;z=fold[i].z;
            if(!SameSeam(layout.merging,tile,true)) c.seamX=1.-layout.mergeAge/transition;
            if(!SameSeam(layout.merging,tile,false)) c.seamY=1.-layout.mergeAge/transition;
        } else if(layout.mergeAge>0) {
            const int j=Parent(layout.merging,mask);
            if(j>=0 && mask!=layout.merging.members[j]) {
                const auto group=layout.merging.members[j];
                const auto parent=layout.merging.Tile(j);
                const auto combined=Measure(group,parent,solver.group[group],Panels(parent,group));
                const double goal=combined.goal;
                const double x=combined.CenterX(goal)+(c.tile.x+dx*.5-parent.x-parent.w*.5)*baseW*goal;
                const double y=combined.CenterY(goal)+(c.tile.y+dy*.5-parent.y-parent.h*.5)*baseH*goal;
                // Repeated easing from the last frame fights follow motion
                // and accelerates at the end. Use a fixed start instead.
                const auto& bounds=solver.group[mask];
                if(layout.mergeAge<=dt) {
                    c.foldX=c.left+c.appliedWidth*.5-bounds.X();
                    c.foldY=c.top+c.appliedHeight*.5-bounds.Y();
                    c.foldZ=c.appliedHeight/f.h;
                }
                const double t=layout.mergeAge/transition,mix=Ease(t);
                cx=(1.-mix)*(bounds.X()+c.foldX)+mix*x;
                cy=(1.-mix)*(bounds.Y()+c.foldY)+mix*y;
                z=(1.-mix)*c.foldZ+mix*goal;
                if(!SameSeam(layout.merging,tile,true)) c.seamX=1.-t;
                if(!SameSeam(layout.merging,tile,false)) c.seamY=1.-t;
            }
        }
        if(!paired) {
            z=(std::max)(z,f.fit);
            auto clearance=f;
            // A new quarter can start closer to its inner divider.
            // Keep space above the head and clear of all HUD edges,
            // then ease the extra walking room back in with the lens.
            if(plan.Count()>=3 && tile.w<1 && tile.h<1 && c.age<transition &&
               !layout.panels && !layout.placing && !layout.bossCount && Members(mask)==1) {
                const double amount=1.-Ease(c.age/transition);
                if(tile.y==0) clearance.bottom-=11.*amount;
                else clearance.top-=4.*amount; // leave 19 above the actor at the new seam
                const double inset=6.*amount/(f.w*z);
                if(tile.x==0) clearance.x1+=inset;
                else clearance.x0-=inset;
            }
            clearance.Clamp(cx,cy,z);
        }
        const double w=f.w*z,h=f.h*z;
        const double left=cx-w*.5,top=cy-h*.5;
        const bool update=change || resize || refresh%120==0 || !c.shown;
        if(update) Port(self,n,px,py,pw,ph);
        if(update || std::abs(w-c.appliedWidth)>.01 || std::abs(h-c.appliedHeight)>.01) {
            CallReal(self,"camera_set_view_size",{c.id,w,h});
            c.appliedWidth=w;c.appliedHeight=h;
        }
        c.left=left;c.top=top;
        CallReal(self,"camera_set_view_pos",{c.id,left,top});
        CallReal(self,"view_set_visible",{n,1});
        c.shown=true;
        layout.l=(std::min)(layout.l,left);layout.r=(std::max)(layout.r,left+c.appliedWidth);
        layout.t=(std::min)(layout.t,top);layout.b=(std::max)(layout.b,top+c.appliedHeight);
    }
    layout.mode=plan.shape==1?2:plan.shape==2?3:1;
    layout.split=plan.Count()>1;
    layout.initialized=true;
    failures=0;unavailable=false;
    if(indoor) envelope={}; else Expand();
    CallReal(self,"view_set_visible",{0,0});
}
#endif
void __cdecl EndWorld(CInstance* self,CInstance* other) {
    layout.checkCull=true;
    original(self,other);
    layout.checkCull=true;
    if(!ready && !layout.active) return;
    const int roomId=int(GetBuiltinReal(self,va::YYVar_room));
#ifdef COUCH_FOUR
    const bool lost=layout.active && (layout.room!=roomId || !Matches(self));
    if(layout.active && layout.adaptive && layout.initialized && layout.room==roomId &&
       Active() && (!ready || lost))
        suspended={layout.displayed,roomId,host,layout.frame.active};
    if(suspended.room!=roomId || !Active()) suspended={};
    if(lost) Restore(self);
#else
    if(layout.active && (layout.room!=roomId || !Matches(self))) Restore(self);
#endif
    // Keep the original camera as the movement tether in dungeons and
    // interiors. Borrow only unused views while a pack covers the actors.
    // No spare pair, no replacement view. Never widen indoor cull bounds.
    const bool indoor=roomId!=kRoomGame;
    if(indoor && (!IsPartyRoom(roomId) || !ready || !Active() ||
#ifdef COUCH_FOUR
        couch_input::SharedMenu() || !AnyPanel() ||
#else
        couch_input::SharedMenu() || !(couch_items::BagOpen(1) || couch_items::BagOpen(2) || home::SettingsOpen()) ||
#endif
        CallReal(self,"view_get_surface_id",{0})>=0)) {
        envelope={};ready=false;Restore(self);return;
    }
    if(!ready) {Restore(self);return;}
    ready=false;
#ifdef COUCH_FOUR
    // The auto tracker must own the entire interaction. Opening a bag
    // must not exchange a P2-left layout for a fixed P1-left layout.
    const bool adaptive=party::Extended() || (party::Joined(2) && !indoor && !home::Config().view);
    if(!adaptive) suspended={};
    if(layout.active && layout.adaptive!=adaptive) Restore(self);
    if(adaptive) {
        if(retryIn>0) {--retryIn;return;}
        SpatialFrame(self,roomId);
        return;
    }
#endif
    CInstance* players[]={FindInstance(host),FindInstance(guest)};
    if(!players[0] || !players[1]) {envelope={};Restore(self); return;}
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
        if(!std::isfinite(x[i]) || !std::isfinite(y[i])) {envelope={};Restore(self);return;}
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
    envelope={true,(std::min)(x[0],x[1])-24,(std::max)(x[0],x[1])+24,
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
    if(indoor && !guiW) {envelope={};Restore(self);return;}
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
    layout.l=envelope.l; layout.t=envelope.t;
    layout.r=envelope.r; layout.b=envelope.b;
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
#ifdef COUCH_FOUR
    const double vx=mode==2?halfW/width:1,vy=mode==3?halfH/height:1;
    party::SetPane(1,1,0,0,vx,vy);
    party::SetPane(2,mode==1?1:2,mode==2?vx:0,mode==3?vy:0,mode==2?1-vx:1,mode==3?1-vy:1);
#endif
    layout.initialized=true;
    if(indoor) envelope={};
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

#ifdef COUCH_FOUR
bool CueHere(int seat) {
    const int view=*At<const int*>(0x01b8e118);
    const int port=party::CueView(seat);
    return party::Joined(seat) && (!view || !port || view==port);
}
#endif
bool HostCueHidden() {
    if(!Active()) return false;
    if(couch_items::BagOpen(1)) return true;
#ifdef COUCH_FOUR
    return layout.active && !CueHere(1);
#else
    return layout.active && layout.mode>1 && *At<const int*>(0x01b8e118)==2;
#endif
}

bool GuestCueAllowed(CInstance* actor) {
    // DrawEnd runs before WorldGui establishes its scoped hint guard.
    if(!actor || !Active() || NativeCover(actor)!=Cover::Clear) return false;
#ifdef COUCH_FOUR
    if(layout.active && !CueHere(party::Seat())) return false;
#else
    if(layout.active && layout.mode!=1) {
        const int view=*At<const int*>(0x01b8e118); // view_current
        if(view==1) return false;
    }
#endif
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
#ifdef COUCH_FOUR
    if(party::Extended()) toggle=false;
#endif
    if(toggle) {
        auto& mode=home::Config().view;
        mode=(mode+1)%4;
        home::SaveSettings();
        unavailable=false;
        failures=retryIn=0;
        const char* names[]={"dynamic view","shared view","vertical split","horizontal split"};
        home::Notify(names[mode]);
    }
#ifdef COUCH_FOUR
    ready=a && (b || party::Extended());
#else
    ready=a && b;
#endif
    if(!ready) return;
    host=int(GetBuiltinReal(a,va::YYVar_id));
    guest=b?int(GetBuiltinReal(b,va::YYVar_id)):-1;
}
bool SplitRequested(){
#ifdef COUCH_FOUR
    if(party::Extended()) return !unavailable;
#endif
    return !unavailable && home::Config().view!=1;
}
#ifdef COUCH_INPUT_TEST
// Geometry only. A passing result says nothing about draw order or occlusion.
std::string LabView() {
    if(!layout.active || !layout.initialized) return envelope.valid?"native party":"native";
    std::string result="view"+std::to_string(layout.mode);
#ifdef COUCH_FOUR
    if(layout.adaptive) {
        const auto& p=layout.displayed;
        result+=" shape"+std::to_string(p.shape);
        for(int i=0;i<4;++i) if(party::Joined(i+1)) {
            for(int j=0;j<p.Count();++j) if(layout.lens[j].port==party::CueView(i+1)) {
                const auto& eye=layout.lens[j];
                const auto& pos=layout.frame.actor[i];
                const double x=pos.x-eye.left,y=pos.y-eye.top;
                result+=" p"+std::to_string(i+1)+"@"+std::to_string(eye.port);
                result+=x>=0 && x<eye.appliedWidth && y>=0 && y<eye.appliedHeight?" in":" out";
            }
        }
        return result;
    }
#endif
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
    if(!SplitRequested()) {
        dx=float((std::max)(80.,baseW*2.2-100));
        dy=float((std::max)(60.,baseH*2.2-112));
    } else {
        dx=dy=1536.f; // full overworld, still reject off-room jumps
    }
    return true;
}
void StopViews(CInstance* self) {
#ifdef COUCH_FOUR
    suspended={};
    edgeHints=0;tethers={};
#endif
    home::ClearGlyphs();
    home::nativeOverlayHidden=false;
    ready=unavailable=false;
    failures=retryIn=0;
    host=guest=-1;
    baseW=baseH=0;
    envelope={};
    Restore(self);
}
}
