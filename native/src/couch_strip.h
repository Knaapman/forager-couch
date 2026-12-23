#pragma once
#include "couch.h"
#include "couch_home.h"
#include <algorithm>
#include <cmath>

namespace coop::strip {
// Set only after the complete group of drawing hooks has registered.
// Without them Forager keeps its own toolbar, hearts and gauges.
inline bool installed=false;
inline bool Cards() { return installed && couch::Active() && home::Config().hud; }
struct Layout {
    double mid=0,factor=1,coin=0,unit=1;
    double X(double x) const {return mid+(x-mid)*factor;}
};
inline Layout Fit(double w,double h) {
    const double u=(std::min)({w/1260.,h/620.,1.});
    const double mid=std::floor(w*.5);
    const double ratio=(std::min)(.57,(mid-350*u)/400.);
    return {mid,ratio,mid+400*ratio+25*u,u};
}
inline Layout row;
inline bool prepared=false;
inline bool Compact() { return prepared && Cards(); }
// Only the verified 4.1.9 WorldControl Draw GUI callers. A heart in an
// item description or a toolbar icon used elsewhere stays untouched.
inline bool Sprite(uintptr_t caller,int sprite,float& x,float& y,float& sx,float& sy) {
    switch(caller) {
    case 0x92b3fb:case 0x92b71a:case 0x92bba5: return sprite==1269 && Compact();
    case 0x92889e:
        if(sprite==1275 && Compact()) sx*=float(row.factor);
        break;
    case 0x92ccfb:
        if(sprite==762 && Compact()) {
            x=float(row.coin); y=20; sx=sy=float(1.7*row.unit);
        }
        break;
    }
    return false;
}
}
