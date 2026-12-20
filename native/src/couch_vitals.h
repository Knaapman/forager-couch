#pragma once
#include "gui.h"
#ifdef COUCH_FOUR
#include "party_seats.h"
#include "party_layout.h"
#endif
#include <algorithm>
#include <cmath>

namespace coop::home::vitals {
#ifdef COUCH_FOUR
// Keep each card in its own camera whenever that is possible. Only the
// assigned pane matters (not character movement or which bags are open).
// One wanderer takes precedence when three friends share just two corners.
inline std::array<int,5> CardCorners() {
    std::array<int,5> order={0,1,2,3,4},best=order;
    const bool extended=party::Extended();
    const int limit=extended?4:2;
    int optimum=1000;
    do {
        int cost=0;
        for(int seat=1;seat<=limit;++seat) if(party::Joined(seat)) {
            const auto& pane=party::roster[seat].pane;
            const int corner=order[seat];
            const double x=corner%2?.02:.98,y=corner<3?.02:.98;
            const bool offX=x<pane.x || x>pane.x+pane.w;
            const bool offY=extended && (y<pane.y || y>pane.y+pane.h);
            if(offX || offY) {
                int group=0;
                for(int s=1;s<=4;++s) if(party::Joined(s) && party::roster[s].pane.view==pane.view) ++group;
                cost+=(group==1?80:30)+int(offX)+int(offY);
            }
            if(corner!=seat) ++cost;
        }
        if(cost<optimum) {optimum=cost;best=order;}
        if(!cost) break;
    } while(std::next_permutation(order.begin()+1,order.begin()+limit+1));
    return best;
}
struct PanelArea {
    double x,y,scale,columns;
    gui::Rect box;
};
// All dimensions except tile, left and right are global GUI pixels.
// Keep the decision lane reserved throughout a hold so a new warning
// never moves the row the player is reading.
inline double WarningRow(double w,double h) {
    return 70*(std::min)({w/1260.,h/620.,1.12})+20*(std::min)({w/1120.,h/650.,1.45});
}
inline double PanelTop(double w,double h) {
    // The mirrored duo badge can extend below the warning strip at
    // smaller resolutions. Reserve a few pixels under its lower edge.
    const double badge=101*(std::min)({1.,w/960.,h/540.});
    return (std::max)(badge,WarningRow(w,h)+23*(std::min)({w/1120.,h/650.,1.45}));
}
// Match the two outside gutters. In a split the extra space below the
// lower docks holds P3/P4 above the coin counter and native menu button.
// Keep the original bottom inset in a duo or solo session.
inline double PanelBottom(double w,double h) {
    const double u=(std::min)({w/1120.,h/650.,1.45});
    return party::Extended()?PanelTop(w,h):64*u;
}
inline gui::Rect GuestCorner(int seat,double w,double h) {
    const double s=(std::min)({w/1260.,h/620.,1.12});
    const double x=seat==3?6*s:w-142*s;
    const double y=seat==2?0.:h-PanelBottom(w,h);
    return {x,y+5*s,x+136*s,y+54*s};
}
struct PanelPlan {
    double left=0,right=0;
    bool readable=true;
    unsigned members=0,panels=0;
    unsigned fixed=0; // adjacent docks must not slide across each other
    PanelArea panel[5]{};
    gui::Rect free{};
    double width=0,height=0;
};
// Pure geometry. A dock depends only on the pane and its members, never
// on who opened a pack first. Two people in one tall pane can stack at
// the outer edge instead of squeezing the play field between two menus.
inline PanelPlan PlanPanels(spatial::Rect tile,double w,double h,unsigned members,unsigned panels) {
    PanelPlan out;
    out.width=w;out.height=h;
    out.members=members&15;out.panels=panels&out.members;
    const double pw=w*tile.w,ph=h*tile.h,l=w*tile.x,t=h*tile.y;
    if(!(pw>0 && ph>0 && std::isfinite(pw) && std::isfinite(ph))) {
        out.readable=false;
        return out;
    }
    const double u=(std::min)({w/1120.,h/650.,1.45});
    const double gutter=5*u;
    const double top=t+(t<1?PanelTop(w,h):6*u);
    const double bottom=t+ph-(t+ph>h-1?PanelBottom(w,h):6*u);
    out.free={l,top,l+pw,bottom};
    if(!out.panels) return out;
    int count=0;
    for(int s=1;s<=4;++s) if(out.members&party::Bit(s)) ++count;
    // On a narrow full-height side (notably 4:3), opposite docks
    // would each fit fewer than a legible line. Stack a compact trio
    // down the outside edge if that makes their smallest card larger.
    const double twoAcross=(pw*.365-2*gutter)/436.;
    const double threeHigh=((bottom-top-2*gutter)/3.)/420.;
    const bool tall=count==3 && tile.h>.99 && twoAcross<.55*u && threeHigh*1.22>twoAcross;
    const bool outer=tile.w<.99 && (count==1 || (count==2 && tile.h>.99) || tall);
    int dock[5]{},rows[2]{},rank=0;
    for(int s=1;s<=4;++s) if(out.members&party::Bit(s)) {
        const int edge=outer?int(tile.x>.25):count==1?int(s%2==0):rank%2;
        ++rank;
        dock[s]=edge;
        if(out.panels&party::Bit(s)) ++rows[edge];
    }
    // Leave at least a quarter of the pane for the actors. Limit the
    // panel to a familiar width even when a wide lens has a single user.
    // A short, wide pane has the inverse problem. Put the two readers
    // on one edge shoulder to shoulder, leaving the other edge for the
    // third reader. The inner card never crosses the middle of the pane.
    const double twoHigh=(bottom-top-gutter)/840.;
    const bool across=count==3 && tile.w>.99 && tile.h<.99 &&
        (rows[0]>1 || rows[1]>1) && twoHigh*1.22<.55*u;
    const double cap=across?.73/3.:(rows[0] && rows[1]?.365:.72);
    const double dockWidth=std::abs(pw-w*.5)<=.51?(std::min)(pw,std::floor(w*.5)):pw;
    const double span=(std::max)(0.,(std::min)(.365*w,dockWidth*cap)-2*gutter);
    int ordinal[2]{};
    for(int s=1;s<=4;++s) if(out.panels&party::Bit(s)) {
        const int side=dock[s];
        const int index=ordinal[side]++;
        const double cell=(bottom-top+gutter)/(across?1:rows[side]);
        if(across && rows[side]>1) out.fixed|=party::Bit(s);
        // Match both halves to the smaller usable height even when the
        // physical centre line rounds to a different pixel on an odd display.
        const bool half=std::abs(ph-h*.5)<=.51;
        const double halfRoom=std::floor(h*.5)-(std::max)(PanelTop(w,h),PanelBottom(w,h))-6*u;
        const double room=cell-gutter;
        const double avail=half?(std::min)(room,(halfRoom+gutter)/(across?1:rows[side])-gutter):room;
        const double scale=(std::max)(0.,(std::min)({span/436.,avail/420.,1.4}));
        const double columns=(std::min)({span/436.,scale*1.22,1.4});
        // A short row on an ultrawide display can be height-limited.
        // Keep adjacent cards together instead of reserving unused space.
        const double shift=across?index*(432*columns+2*gutter):0.;
        const double x=side?l+pw-gutter-432*columns-shift:l+gutter+shift;
        const double y=top+(across?0.:cell*index)+(room-414*scale)*.5;
        out.panel[s]={x-columns*(s==1?24.:544.),y-123*scale,scale,columns,
                      {x,y,x+432*columns,y+414*scale}};
        auto& inset=side?out.right:out.left;
        inset=(std::max)(inset,shift/pw+(std::min)(cap,(2*gutter+432*columns)/pw));
        if(columns<.55*u || scale<.45*u) out.readable=false;
    }
    out.free.x1+=pw*out.left;
    out.free.x2-=pw*out.right;
    return out;
}
// A dedicated reader can cover their own scene. This is a draw-only
// expansion of an already accepted camera plan: opening a bag must never
// zoom out the host or push a friend into a different camera. A shared
// pane only joins in once every one of its members is browsing.
inline double ReadingTop(double w,double h) {
    const double m=(std::min)({w/1260.,h/620.,1.12});
    const double u=(std::min)({w/1120.,h/650.,1.45});
    return (std::max)(81*m,35+42*u);
}
inline PanelPlan ReadingPlan(const PanelPlan& base,spatial::Rect tile) {
    if(!base.panels || base.panels!=base.members || base.fixed) return base;
    const double w=base.width,h=base.height;
    const double pw=w*tile.w,ph=h*tile.h,l=w*tile.x,t=h*tile.y;
    if(!(w>=640 && h>=360 && pw>0 && ph>0)) return base;
    const double u=(std::min)({w/1120.,h/650.,1.45}),gap=5*u;
    const double top=t+(t<1?ReadingTop(w,h):gap);
    const double bottom=t+ph-(t+ph>=h-1?ReadingTop(w,h):gap);
    bool side[5]{};
    int rows[2]{};
    for(int s=1;s<=4;++s) if(base.panels&party::Bit(s)) {
        const auto& b=base.panel[s].box;
        // An entering dock must finish its slide before enlarging.
        if(b.x1<l-.01 || b.x2>l+pw+.01) return base;
        side[s]=b.x1>=base.free.x2-.01;
        ++rows[side[s]];
    }
    const double span=std::abs(pw-w*.5)<=.51?(std::min)(pw,std::floor(w*.5)):pw;
    const double usable=bottom-top;
    const double halfHeight=std::floor(h*.5)-ReadingTop(w,h)-gap;
    const double vertical=std::abs(ph-h*.5)<=.51?(std::min)(usable,halfHeight):usable;
    // Keep a small uncovered strip for live damage warnings or a rescue.
    const double room=(span-(std::min)(span*.2,110*u))/(rows[0] && rows[1]?2:1)-2*gap;
    if(!(room>0 && vertical>0)) return base;
    PanelPlan out=base;
    out.left=out.right=0;
    for(int s=1;s<=4;++s) if(base.panels&party::Bit(s)) {
        const bool right=side[s];
        const int count=rows[right];
        int rank=0;
        for(int j=1;j<=4;++j) if((base.panels&party::Bit(j)) && side[j]==right &&
            base.panel[j].box.y1<base.panel[s].box.y1) ++rank;
        const double cell=(vertical+gap)/count;
        const double size=(std::min)({room/436.,(cell-gap)/420.,1.65});
        const double cols=(std::min)({room/436.,size*1.52,1.8});
        if(size<base.panel[s].scale-.001 || cols<base.panel[s].columns-.001) return base;
        const double x=right?l+pw-gap-432*cols:l+gap;
        const double y=top+(usable-vertical)*.5+rank*cell+(cell-gap-414*size)*.5;
        out.panel[s]={x-cols*(s==1?24.:544.),y-123*size,size,cols,
                      {x,y,x+432*cols,y+414*size}};
        auto& inset=right?out.right:out.left;
        inset=(std::max)(inset,(2*gap+432*cols)/pw);
    }
    out.free={l+out.left*pw,top,l+pw-out.right*pw,bottom};
    return out;
}
// Only the camera's final assignment is published. Trial layouts cannot
// mutate a later GUI pass. Resolution and membership are rechecked on use.
inline PanelPlan published[5]{};
inline unsigned publishedRevision=0;
inline void ClearPanels(){for(auto& p:published) p={};}
inline void PublishPanels(const PanelPlan& plan) {
    publishedRevision=party::revision;
    for(int s=1;s<=4;++s) if(plan.members&party::Bit(s)) published[s]=plan;
}
inline const PanelPlan* CurrentPanels(int seat,double w,double h) {
    const auto& p=published[seat];
    if(!p.members || publishedRevision!=party::revision ||
       std::abs(w-p.width)>.5 || std::abs(h-p.height)>.5) return nullptr;
    return &p;
}
// Feedback belongs in the exposed field, including when another person
// shares this pane. Split that field into disjoint lanes for local notices.
inline gui::Rect FeedbackArea(const PanelPlan& plan,int seat) {
    auto area=plan.free;
    int index=0,count=0;
    for(int s=1;s<=4;++s) if(plan.members&party::Bit(s)) {
        if(s<seat) ++index;
        ++count;
    }
    if(count<2) return area;
    const double pw=area.x2-area.x1,ph=area.y2-area.y1;
    const int cols=pw>=ph*.9?2:1,rows=(count+cols-1)/cols;
    const double dx=pw/cols,dy=ph/rows;
    const double x=area.x1+(index%cols)*dx,y=area.y1+(index/cols)*dy;
    return {x,y,x+(cols==2 && count==3 && index==2?pw:dx),y+dy};
}
#endif
// A single drawing rule for fractional damage, empty hearts and late-game
// capacity. A second row keeps twenty hearts inside even the roster gutter.
inline void Hearts(gui::Rect box,double value,double capacity) {
    if(!std::isfinite(capacity) || capacity<1) return;
    const int count=int(std::ceil((std::min)(20.,capacity)));
    const int rows=count>10?2:1,cols=(count+rows-1)/rows;
    const double step=(std::min)((box.x2-box.x1)/cols,(box.y2-box.y1)/rows);
    if(!(step>0)) return;
    const double unit=step*.95/36.;
    const double top=(box.y1+box.y2-rows*step)*.5;
    for(int i=0;i<count;++i) {
        const int row=i/cols,n=(std::min)(cols,count-row*cols);
        const double x=(box.x1+box.x2-n*step)*.5+(i%cols+.025)*step;
        const double y=top+(row+.025)*step;
        const double f=std::isfinite(value)?std::clamp(value-i,0.,1.):0.;
        gui::SpritePart(1269,f<1.?1:0,0,0,36,36,x,y,unit,unit);
        if(f>0 && f<1) gui::SpritePart(1269,0,0,0,36*f,36,x,y,unit,unit);
    }
}
constexpr int badgeInk=gui::Rgb(15,24,42);
// Keep player IDs readable over torches, power plants and white effects,
// even if the two players choose identical colours.
inline void Badge(double x,double y,const char* text,double s,int color,bool down=false){
    const double r=(down?52.:19.)*s;
    gui::Fill({x-r,y-10*s,x+r,y+10*s},badgeInk,.96);
    gui::Fill({x-r,y+9*s,x+r,y+11*s},color);
    gui::Text(x,y,text,.8*s,color,gui::kAlignCenter);
}
struct Lane { double x,y,width; };
// Horizontal split panels can extend almost to the divider. Put feedback
// beside the player's panel in that mode, above it in the other two.
inline Lane Feedback(double w,double h,bool stacked,int player,bool panel,bool warning){
    const double s=(std::min)({w/1120.,h/650.,1.45});
    const bool second=player==2;
    if(stacked && panel) {
        const double ps=(std::min)({w/1000.,h/878.,1.4});
        const double edge=second?w-456*ps:(w>1.55*h?.109*w:24*ps)+432*ps;
        const double lo=second?16*s:edge+16*s,hi=second?edge-16*s:w-16*s;
        return {(lo+hi)*.5,h*(second?.58:warning?.34:.16),hi-lo};
    }
    if(stacked) return {w*.5,h*(warning?(second?.66:.34):(second?.88:.38)),w*.92};
    if(panel || warning) {
        // Leave the native achievement banner between the two warnings.
        // On wide screens the corner badges stop scaling at 1x.
        const double start=warning?(std::min)(182*s,166.):182*s;
        const double end=w*(warning?.35:.49);
        const double x=(start+end)*.5;
        const double ps=(std::min)({w/1000.,h/660.,1.4});
        return {second?w-x:x,(std::min)(h*.15,h*.5-207*ps-22*s),end-start};
    }
    return {w*(second?.75:.25),h*.78,w*.46};
}
inline void DecisionMeter(const Lane& lane,const std::string& action,int owner,int held,int limit,
                          int color,double scale){
    if(held<=0 || held>=limit || !(scale>0 && lane.width>0)) return;
    const auto text="p"+std::to_string(owner)+"  "+action;
    const double units=16.*text.size()+28;
    const double s=(std::min)(scale,lane.width/units);
    const double x=lane.x,y=lane.y,r=units*s*.5;
    gui::Fill({x-r,y-15*s,x+r,y+18*s},badgeInk,.98);
    gui::Fill({x-r,y+14*s,x+r,y+18*s},gui::Rgb(67,82,106));
    gui::Fill({x-r,y+14*s,x-r+2*r*held/limit,y+18*s},color);
    gui::Text(x,y,text,.89*s,gui::Rgb(255,230,151),gui::kAlignCenter);
}
// Forager draws P1 in GUI pixels. Mirror its corner in the same coordinate
// system, even when the game draws the room using two different cameras.
inline void Draw(double w,double h,bool stacked, double hp,double cap,
                 double energy,double maximum, bool tags,int p1,int p2,bool down1) {
    if(!(w>=320 && h>=180 && std::isfinite(w) && std::isfinite(h))) return;
    const double s=(std::min)({1.,w/960.,h/540.});
    const double y=stacked ? std::floor(h/2) : 0.;
    const int count=std::isfinite(cap) ? int(std::ceil(std::clamp(cap,1.,20.))) : 3;
    const double hearts=std::isfinite(hp)?std::clamp(hp,0.,double(count)):0.;
    const double perRow=(std::min)(count,10);
    const int rows=count>10?2:1;
    const double step=(std::min)({38.*s, (w*.182-7*s)/perRow,38.*s/rows});
    const double unit=step/38.;
    // sprHeart's full and empty frames stay in the installed game. The
    // left-to-right fill retains fractional damage on the easy setting.
    for(int i=0;i<count;++i) {
        const double x=std::round(w-6*s-step*(perRow-i%10));
        const double top=std::round(y+6*s+(38*s-step*rows)*.5+(i/10)*step);
        const double f=std::clamp(hearts-i,0.,1.);
        gui::SpritePart(1269,f<1.?1:0,0,0,36,36,x,top,unit,unit);
        if(f>0 && f<1) gui::SpritePart(1269,0,0,0,36*f,36,x,top,unit,unit);
    }
    const double fill=(std::isfinite(energy) && std::isfinite(maximum) && maximum>0)?
        std::clamp(energy/maximum,0.,1.):0.;
    const double left=w-83*s;
    auto band=[&](double l,double t,double r,double b,int c){
        if((r-l)*s>=1) gui::Fill({left+l*s,y+t*s,left+r*s-1,y+b*s-1},c);
    };
    band(0,47,74,73,gui::kWhite);
    band(1,48,73,72,0);
    const double end=5+std::round(fill*64);
    band(5,52,end,60,gui::Rgb(196,223,157));
    band(5,60,end,68,gui::Rgb(126,196,118));
    // While P2 is helping, the engine keeps one temporary heart for
    // autosaving. Do not promise that heart to the fallen player.
    if(down1) gui::SpritePart(1269,1,0,0,36,36,6*s,6*s,s,s);
    if(tags) {
        // Forager's buff icon and timer occupy the first 112 GUI pixels
        // under P1's stamina. Leave that space to the native timer.
        const double x=(std::min)(114.,w*.19)+(down1?56.:24.)*s;
        Badge(x,87*s,down1?"p1 down":"p1",s,down1?gui::Rgb(255,154,131):p1,down1);
        Badge(w-(hearts<=0?64:46)*s,y+87*s,hearts<=0?"p2 down":"p2",s,
              hearts<=0?gui::Rgb(255,154,131):p2,hearts<=0);
    }
}

// The gold bar belongs to Forager. Keep its fill, animation, exact XP
// goal and level-up effects. The partner track is optional, never a copy
// of that bar and never a second source of spendable skill points.
inline void Progress(double w,double h,bool personal,int level,int xp,int first,int second,bool skillNotice=false) {
    if(!(w>=640 && h>=360 && std::isfinite(w) && std::isfinite(h))) return;
    const double mid=std::floor(w/2);
    const double s=(std::min)({1.,w/960.,h/540.});
    const double top=35;
    auto band=[&](double l,double t,double r,double b,int c){
        if((r-l)*s>=1) gui::Fill({mid+l*s,top+t*s,mid+r*s-1,top+b*s-1},c);
    };
    // Forager prints unspent skill points immediately below the gold
    // meter. Always leave that text unobstructed when a point is ready.
    if(!skillNotice) {
        band(-63,0,63,17,0);
        band(-60,17,60,20,0);
        band(-55,4,-47,12,first);
        band(47,4,55,12,second);
        gui::Text(mid,top+8*s,"team xp",.74*s,gui::Rgb(255,232,144),gui::kAlignCenter);
    }
    if(!personal) return;
    const int rank=std::clamp(level,1,100), cap=rank*10;
    const int value=std::clamp(xp,0,cap);
    const double end=rank==100?175.:-175.+std::round(350.*value/cap);
    const double v=skillNotice?41:23;
    band(-179,v,179,v+28,0);
    band(-175,v+4,end,v+14,gui::Rgb(116,234,255));
    band(-175,v+14,end,v+24,gui::Rgb(48,167,218));
    std::string label="p2 level "+std::to_string(rank);
    label+=rank==100?"  max":"  ["+std::to_string(value)+"/"+std::to_string(cap)+"]";
    gui::Text(mid,top+(v+14)*s,label,.92*s,gui::kWhite,gui::kAlignCenter);
}
}
