#pragma once
#include <chrono>
#include <cstdint>

namespace coop {
// One continuous second to spend shared resources or move the party.
// Keep the existing 60-part meter, even when the game misses frames.
// A focus gap or stall must never complete an unattended purchase.
struct ConfirmHold {
    using Stamp=std::chrono::duration<int64_t,std::ratio<1,60000>>;
    int64_t previous=0;
    int elapsed=0;
    static int64_t Now() {
        return std::chrono::duration_cast<Stamp>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    int Sample(int meter,int64_t now,int limit=60) {
        const auto dt=now-previous;
        previous=now;
        if(!meter) elapsed=0;
        else if(dt<0 || dt>15000) {elapsed=0; return 0;} // require a new edge
        else elapsed+=int(dt>6000?6000:dt);
        if(elapsed>=limit*1000) return limit;
        return elapsed<1000?1:elapsed/1000;
    }
    int Step(int meter,int limit=60) {
#ifdef COUCH_HOLD_FIXTURE
        return meter<limit?meter+1:limit; // fixture counts the initial sample as step one
#else
        return Sample(meter,Now(),limit);
#endif
    }
};

// A tap is measured from the press edge, with the same interruption
// rule as purchases. Releasing B after a sprint cannot open a panel.
struct PackTap {
    int64_t started=0,previous=0;
    int slot=-1;
    unsigned epoch=0;
    bool active=false;
    bool Sample(bool press,bool down,bool release,int device,unsigned focus,int64_t now) {
        if(press && down) {
            started=previous=now;slot=device;epoch=focus;active=true;
            return false;
        }
        if(!active) return false;
        const bool valid=slot==device && epoch==focus && now>=previous &&
                         now-previous<=15000 && now-started<18000;
        previous=now;
        active=valid && down && !release;
        return valid && release && !down;
    }
    bool Step(bool press,bool down,bool release,int device,unsigned focus) {
#ifdef COUCH_HOLD_FIXTURE
        return Sample(press,down,release,device,focus,previous+1000);
#else
        return Sample(press,down,release,device,focus,ConfirmHold::Now());
#endif
    }
};
}
