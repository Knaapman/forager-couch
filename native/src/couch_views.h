#pragma once
#ifdef COUCH_FOUR
#include "party_layout.h"
#include "party_seats.h"
#include <chrono>

namespace coop::couch {
// A shared indoor camera can move while a guest is walking the other
// way. Signal a closing gap briefly, then stay quiet beside a fixed wall.
using TetherClock=std::chrono::steady_clock;
struct Tether {
    int room=-1,player=-1;
    unsigned generation=0;
    double margin=100;
    TetherClock::time_point until{};
};
inline std::array<Tether,5> tethers{};
inline unsigned edgeHints=0;
inline void SampleTether(int seat,int room,int host,double hx,double hy,double x,double y,
                         double l,double t,double r,double b,TetherClock::time_point now=TetherClock::now()) {
    if(seat<2 || !party::Joined(seat)) return;
    const unsigned bit=party::Bit(seat);
    edgeHints&=~bit;
    auto& cue=tethers[seat];
    const auto generation=party::roster[seat].generation;
    if(cue.room!=room || cue.player!=host || cue.generation!=generation)
        cue={room,host,generation};
    // Near the same wall as P1 there is no immediate pull to warn about.
    const double gap=(std::min)({hx-x>36?x-l:100.,x-hx>36?r-x:100.,
                                 hy-y>27?y-t:100.,y-hy>27?b-y:100.});
    if(gap<0 || gap>22) cue.until={};
    else if(gap<=18 && gap<cue.margin-.1) cue.until=now+std::chrono::milliseconds(550);
    cue.margin=gap;
    if(now<cue.until) edgeHints|=bit;
}

// A party can opt into dedicated views for this session without changing
// the saved duo camera. Default to the direction-aware layout on restart.
inline bool fixedSeats=false;
inline spatial::Plan AssignedSeats(unsigned seats) {
    // P1/P2 on top and P3/P4 below. Widen a lone sibling into the empty
    // corner of that row, so a disconnect doesn't leave a black quarter.
    spatial::Plan p{};
    int count=0;
    for(unsigned bit=1;bit<=8;bit<<=1) if(seats&bit) p.members[count++]=bit;
    if(count==4) p.shape=7;
    if(count==3) p.shape=(seats&3)==3?3:4;
    if(count==2) p.shape=(seats&3) && (seats&12)?2:1;
    return p;
}
}
#endif
