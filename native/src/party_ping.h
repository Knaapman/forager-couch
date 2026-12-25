#pragma once
#include "party_seats.h"
#include <chrono>
#include <cmath>

namespace coop::party {
// A signal belongs to a place, not to the moving player. Positions never
// survive a room transition, world reset or reassignment of a controller.
using SignalClock=std::chrono::steady_clock;
struct Signal {
    int room=-1;
    unsigned generation=0;
    double x=0,y=0;
    SignalClock::time_point sent{};
};
inline std::array<Signal,capacity+1> signals{};
inline int signalRoom=-1;
inline void ChangeSignalRoom(int room) {
    if(room!=signalRoom || room<0) signals={};
    signalRoom=room;
}
inline bool Mark(int seat,int room,double x,double y,SignalClock::time_point now=SignalClock::now()) {
    if(room<0 || signalRoom!=room || !Joined(seat) || Count()<2 ||
       !std::isfinite(x) || !std::isfinite(y)) return false;
    auto& p=signals[seat];
    if(p.room==room && p.generation==roster[seat].generation &&
       now-p.sent<std::chrono::milliseconds(500)) return false;
    p={room,roster[seat].generation,x,y,now};
    return true;
}
inline bool Ping(int seat,int room,double& x,double& y,SignalClock::time_point now=SignalClock::now()) {
    if(room<0 || signalRoom!=room || !Joined(seat) || Count()<2) return false;
    const auto& p=signals[seat];
    if(p.room!=room || p.generation!=roster[seat].generation ||
       now-p.sent>=std::chrono::seconds(5)) return false;
    x=p.x;y=p.y;
    return true;
}
}
