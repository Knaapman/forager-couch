#pragma once
#include "gui.h"
#include <algorithm>
#include <cmath>

namespace coop::home::vitals {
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
        // Small type in the native font. Avoid covering the P1 bar as
        // permanent upgrades make it longer.
        auto tag=[&](double x,double top,const char* text,int color,int align){
            gui::Text(x+2*s,top+2*s,text,.85*s,0,align);
            gui::Text(x,top,text,.85*s,color,align);
        };
        tag(down1?61*s:46*s,87*s,down1?"p1 down":"p1",down1?gui::Rgb(255,154,131):p1,gui::kAlignCenter);
        tag(w-(hearts<=0?61:46)*s,y+87*s,hearts<=0?"p2 down":"p2",hearts<=0?gui::Rgb(255,154,131):p2,gui::kAlignCenter);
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
