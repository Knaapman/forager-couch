#pragma once
#include "gui.h"
#include <algorithm>
#include <cmath>

namespace coop::compass {
struct Projection {
    double x=0,y=0,dx=0,dy=0;
    bool edge=false;
};
// Clip a ray toward the target against an inset viewport. The inset is
// independent of presentation resolution and never extends into an adjacent view.
inline Projection Project(gui::Rect box,double u,double v,double s,int half=0) {
    const double w=box.x2-box.x1,h=box.y2-box.y1;
    const double cx=box.x1+w*.5,cy=box.y1+h*.5;
    const double dx=(u-.5)*w,dy=(v-.5)*h;
    const double radius=std::hypot(dx,dy);
    // At the horizontal divider there is no XP bar above the lower
    // player or toolbar below the upper one. A full HUD inset here used
    // to put the partner's arrow directly on the player's head.
    const bool divider=(half==1 && dy>0) || (half==2 && dy<0);
    const double inset=divider?42.:half==1?91.:dy<0?143.:100.;
    const double rx=(std::max)(1.,w*.5-48*s),ry=(std::max)(1.,h*.5-inset*s);
    const double ratio=(std::max)({1.,std::abs(dx)/rx,std::abs(dy)/ry});
    const double norm=radius>0?radius:1;
    return {cx+dx/ratio,cy+dy/ratio,dx/norm,dy/norm,ratio>1.};
}
inline void ClearPlayer(Projection& p,gui::Rect box,double x,double y,double s) {
    if(!std::isfinite(x) || !std::isfinite(y) || std::abs(p.x-x)>65*s ||
       p.y<y-106*s || p.y>y+42*s) return;
    const double dir=x<(box.x1+box.x2)*.5?1.:-1.;
    if(box.x2-box.x1>=240*s) p.x=std::clamp(x+dir*76*s,box.x1+34*s,box.x2-34*s);
}
inline void Draw(const Projection& p,double s,int color,int number,bool pin,bool rescue) {
    const double x=p.x,y=p.y;
    const auto ink=gui::Rgb(14,26,44);
    const auto accent=rescue ? gui::Rgb(255,132,137) : color;
    auto box=[&](double l,double t,double r,double b,int c) {
        gui::Fill({x+l*s,y+t*s,x+r*s,y+b*s},c,.97);
    };
    if(p.edge) {
        for(int i=0;i<5;++i) {
            const double a=(18+2*i)*p.dx,b=(18+2*i)*p.dy,d=5-i;
            box(a-d-1,b-d-1,a+d+1,b+d+1,ink);
        }
        for(int i=0;i<5;++i) {
            const double a=(18+2*i)*p.dx,b=(18+2*i)*p.dy,d=5-i;
            box(a-d,b-d,a+d,b+d,accent);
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
