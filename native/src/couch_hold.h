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
    int Sample(int meter,int64_t now) {
        const auto dt=now-previous;
        previous=now;
        if(!meter || dt<0 || dt>15000) elapsed=0;
        else elapsed+=int(dt>6000?6000:dt);
        if(elapsed>=60000) return 60;
        return elapsed<1000?1:elapsed/1000;
    }
    int Step(int meter) {
#ifdef COUCH_HOLD_FIXTURE
        return meter+1;
#else
        return Sample(meter,std::chrono::duration_cast<Stamp>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
    }
};
}
