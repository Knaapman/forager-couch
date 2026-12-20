#pragma once
#include "gui.h"
#ifdef COUCH_FOUR
#include "party_seats.h"
#endif
#include <algorithm>
#include <cmath>

namespace coop::home::vitals {
#ifdef COUCH_FOUR
// A solitary player gets the entire pane. If cameras are scarce, give
// people sharing one lens disjoint panel space, ordered by seat number.
inline gui::Rect SeatArea(int seat,double w,double h) {
    const auto& a=party::roster[seat].pane;
    int index=0,count=0;
    for(int s=1;s<=4;++s) if(party::Joined(s) && party::roster[s].pane.view==a.view) {
        if(s<seat) ++index;
        ++count;
    }
    const double pw=w*a.w,ph=h*a.h;
    const int cols=count>2 || (count==2 && pw>ph*1.3)?2:1,rows=count>cols?2:1;
    const double dx=pw/cols,dy=ph/rows;
    const double x=w*a.x+(index%cols)*dx,y=h*a.y+(index/cols)*dy;
    return {x,y,x+(count==3 && index==2?pw:dx),y+dy};
}
struct PanelArea {
    double x,y,scale,columns;
    gui::Rect box;
};
inline PanelArea PanelFor(int seat,const gui::Rect& area,double w,double h,double reserve) {
    const auto unit=(std::min)({w/1120.,h/650.,1.45});
    const double l=area.x1+5*unit,r=area.x2-5*unit;
    const double top=area.y1+(area.y1<1?reserve:6*unit);
    const double bottom=area.y2-(area.y2>h-1?64*unit:6*unit);
    const double available=(std::min)(.375*w,r-l);
    const double scale=(std::min)({available/436.,(bottom-top)/420.,1.4});
    // Use spare horizontal room to increase type by up to 22%. The
    // underlying lists reserve 22-30 units per line, including leading.
    const double columns=(std::min)({available/436.,scale*1.22,1.4});
    const double x=seat%2?l:r-432*columns,y=(top+bottom-414*scale)*.5;
    return {x-columns*(seat==1?24.:544.),y-123*scale,scale,columns,{x,y,x+432*columns,y+414*scale}};
}
#endif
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
