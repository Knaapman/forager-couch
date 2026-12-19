#pragma once
#include <algorithm>
#include <cmath>

namespace coop::couch_perks {
// Only the capacities and permanent upgrades are shared. Each current
// value belongs to the player. Keep a missing field from granting the
// same capacity a second time on the next successful read.
struct Abilities {
    int boots=0;
    bool evasion=false,shield=false,fairy=false;
    double nativeSpeed=0;
    float Speed() const {
        // Full deflection moves a fresh P1 about two pixels per game step.
        // maxSpd has a small 0.005 offset on this build. Apply the saved
        // value once and use equipment only if the stat is unavailable.
        if(nativeSpeed>=.5 && nativeSpeed<=3.) return 2.f*float(nativeSpeed-.005);
        return 2.f*(1.f+.1f*std::clamp(boots,0,8));
    }
    int Dodge() const {
        return 5*std::clamp(boots,0,8)+(evasion?15:0)+(shield?15:0);
    }
    bool Avoid(double roll) const {return roll>=0 && roll<Dodge();}
};
inline float Capacity(double live,float last,float fallback,float minimum,float maximum) {
    if(live>=minimum && live<=maximum && std::floor(live)==live) return float(live);
    if(last>=minimum && last<=maximum && std::isfinite(last)) return last;
    return fallback;
}
inline float Current(float value,float old,float capacity,bool switched) {
    if(!(value>0 && old>0 && capacity>0) || !std::isfinite(value) || !std::isfinite(old)) return 0;
    if(switched) return capacity*std::clamp(value/old,0.f,1.f);
    if(value>=old) return capacity;
    return (std::min)(capacity,value+(std::max)(0.f,capacity-old));
}
// Charge the distance actually walked. Menus and pushing against a wall
// don't cause hunger. A short movement costs the same across frame rates.
inline float WalkCost(float distance,bool sprint) {
    return distance>0 && std::isfinite(distance) ? distance*(sprint?.00625f:.0025f):0.f;
}
}
