#pragma once
#include "gui.h"
#include <algorithm>
#include <cmath>

namespace coop::compass {
struct Projection {
    double x=0,y=0,dx=0,dy=0;
    bool edge=false,side=false;
};
// The pointer aims from the camera centre, even when a HUD strip leaves
// much less space above it than below. Remember which wall the ray hit.
inline Projection Clip(gui::Rect box,double u,double v,gui::Rect limits) {
    const double w=box.x2-box.x1,h=box.y2-box.y1;
    const double cx=box.x1+w*.5,cy=box.y1+h*.5;
    const double dx=(u-.5)*w,dy=(v-.5)*h;
    const double radius=std::hypot(dx,dy);
    const double ax=std::abs(dx)/(std::max)(1.,dx<0?cx-limits.x1:limits.x2-cx);
    const double ay=std::abs(dy)/(std::max)(1.,dy<0?cy-limits.y1:limits.y2-cy);
    const double ratio=(std::max)({1.,ax,ay});
    const double norm=radius>0?radius:1;
    return {cx+dx/ratio,cy+dy/ratio,dx/norm,dy/norm,ratio>1.,ax>ay};
}
inline Projection Project(gui::Rect box,double u,double v,double s,int half=0) {
    // At the horizontal divider there is no XP bar above the lower
    // player or toolbar below the upper one. A full HUD inset here used
    // to put the partner's arrow directly on the player's head.
    const bool divider=(half==1 && v>.5) || (half==2 && v<.5);
    const double inset=divider?42.:half==1?91.:v<.5?143.:100.;
    return Clip(box,u,v,{box.x1+48*s,box.y1+inset*s,box.x2-48*s,box.y2-inset*s});
}
inline void ClearPlayer(Projection& p,gui::Rect box,double x,double y,double s) {
    if(!std::isfinite(x) || !std::isfinite(y) || std::abs(p.x-x)>65*s ||
       p.y<y-106*s || p.y>y+42*s) return;
    const double dir=x<(box.x1+box.x2)*.5?1.:-1.;
    if(box.x2-box.x1>=240*s) p.x=std::clamp(x+dir*76*s,box.x1+34*s,box.x2-34*s);
}
// Keep each arrow or labelled objective inside its own pane. Diagonal pointers
// occupy less space along either axis than a straight arrow.
inline gui::Rect Bounds(const Projection& p,double s,bool compact) {
    if(compact) return {p.x-8*s,p.y-8*s,p.x+8*s,p.y+8*s};
    const double w=16.,h=13.;
    const auto extent=[&](double body,double direction) {
        if(!p.edge) return body;
        const double base=18*direction+6;
        const double tip=26*direction+2;
        return (std::max)({body,base,tip});
    };
    return {p.x-s*extent(w,-p.dx),p.y-s*extent(h,-p.dy),
            p.x+s*extent(w,p.dx),p.y+s*extent(h,p.dy)};
}
#ifdef COUCH_FOUR
struct CueMap {
    gui::Rect area;
    double s;
    gui::Rect taken[32]; // 4 each of badges, notices, actors, prompts, names, arrows, pins + boss
    int count=0;
    void Block(gui::Rect r) {
        if(count<32) taken[count++]=r;
    }
    bool Claim(gui::Rect r) {
        const double g=3*s;
        if(count>=32 || r.x1<area.x1 || r.y1<area.y1 || r.x2>area.x2 || r.y2>area.y2) return false;
        for(int i=0;i<count;++i) {
            const auto& a=taken[i];
            if(r.x1<a.x2+g && r.x2>a.x1-g && r.y1<a.y2+g && r.y2>a.y1-g) return false;
        }
        Block(r);
        return true;
    }
    // Anchor a direction at the player. Fan out parallel arrows along
    // the tangent, keeping the true bearing even when the centre is busy.
    bool Near(double x,double y,double dx,double dy,double radius,Projection& p) {
        const double length=std::hypot(dx,dy);
        if(!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(length) ||
           !std::isfinite(radius) || !(length>0 && radius>0 && s>0)) return false;
        dx/=length;dy/=length;
        for(int ring=0;ring<2;++ring) for(int i:{0,-1,1,-2,2}) {
            const double tangent=i*20*s,r=radius+ring*21*s;
            p={x+r*dx-tangent*dy,y+r*dy+tangent*dx,dx,dy,true,std::abs(dx)>std::abs(dy)};
            if(Claim(Bounds(p,s,true))) return true;
        }
        return false;
    }
    bool Place(gui::Rect pane,double u,double v,bool compact,Projection& p) {
        if(!std::isfinite(u) || !std::isfinite(v)) return false;
        const double d=(compact?9.:29.)*s;
        const gui::Rect limits{area.x1+d,area.y1+d,area.x2-d,area.y2-d};
        if(limits.x2<limits.x1 || limits.y2<limits.y1) return false;
        p=Clip(pane,u,v,limits);
        const double x=std::clamp(p.x,limits.x1,limits.x2);
        const double y=std::clamp(p.y,limits.y1,limits.y2);
        // Slide along the wall that was actually hit, preserving aim.
        // Avoid pushing a visible island pin far from its world location.
        for(int i=0;i<=(p.edge?24:6);++i) {
            const double shift=(i%2?-1:1)*((i+1)/2)*12*s;
            p.x=x+(p.side?0:shift);
            p.y=y+(p.side?shift:0);
            if(Claim(Bounds(p,s,compact))) return true;
        }
        return false;
    }
};
#endif
inline void Draw(const Projection& p,double s,int color,int number,bool pin,bool rescue,bool compact=false) {
    const double x=p.x,y=p.y;
    const auto ink=gui::Rgb(14,26,44);
    const auto accent=rescue ? gui::Rgb(255,132,137) : color;
    auto box=[&](double l,double t,double r,double b,int c) {
        gui::Fill({x+l*s,y+t*s,x+r*s,y+b*s},c,.97);
    };
    if(compact) {
        // A filled pixel triangle with eight distinct bearings. Each
        // strip has its own dark border, then the interior is filled in.
        const bool horizontal=std::abs(p.dx)>=std::abs(p.dy);
        const bool diagonal=(std::min)(std::abs(p.dx),std::abs(p.dy))>.38268343;
        for(int edge:{1,0}) for(int i=0;i<5;++i) {
            double l=-5+2*i,r=l+2,t=diagonal?3-2*i:i-5,b=diagonal?5:5-i;
            if(!diagonal && !horizontal) {std::swap(l,t);std::swap(r,b);}
            if(p.dx<0) {std::swap(l,r);l=-l;r=-r;}
            if(p.dy<0) {std::swap(t,b);t=-t;b=-b;}
            box(l-edge,t-edge,r+edge,b+edge,edge?ink:accent);
        }
        return;
    }
    if(p.edge) {
        for(int outline:{1,0}) for(int i=0;i<5;++i) {
            const double a=(18+2*i)*p.dx,b=(18+2*i)*p.dy,d=5-i+outline;
            box(a-d,b-d,a+d,b+d,outline?ink:accent);
        }
    }
    box(-16,-13,16,13,ink);
    box(-16,10,16,13,accent);
    if(pin) {
        box(-11,-7,-9,7,accent);
        box(-9,-7,-3,-1,accent);
        gui::Text(x+6*s,y-1*s,std::to_string(number),s*.61,accent,gui::kAlignCenter);
    } else gui::Text(x,y-1*s,number?"p"+std::to_string(number):"!",s*.66,accent,gui::kAlignCenter);
}
} // namespace coop::compass
