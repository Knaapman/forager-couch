#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// Offline shadow policy. Nothing in this header creates entities, calls a
// game script, advances the game's RNG or stores a game object reference.
namespace coop::couch_spawn {

// These are classification labels, never game object IDs. A hit on a parent
// class alone is insufficient to identify any of them.
enum class Kind { Tree, Rock, Berry, Herb, Animal, Enemy, Unknown };
enum class Source { Unknown, Natural, Load, Generation, Scripted, Nested, Bonus };
enum class Result { Ignore, Count, AtCapacity, Throttled, WouldRequest };
constexpr auto kKinds = static_cast<std::size_t>(Kind::Unknown);

struct Plan {
    std::array<int,kKinds> extraPercent{};
    int minimumGapSteps = 0; // Across all kinds. Zero disables the plan.
};

struct Sample {
    std::uint64_t epoch = 0;   // New token on world / party / settings changes.
    std::uint64_t serial = 0;  // Positive increasing outer-call number in epoch.
    std::uint64_t step = 0;    // Monotonic simulation step, never wall time.
    bool partyReady = false;   // Both players active in stable Classic overworld.
    Source source = Source::Unknown;
    Kind kind = Kind::Unknown;
    bool created = false;      // One confirmed successful ordinary creation.
    int population = -1;       // Same budget scope, after the native creation.
    int limit = -1;            // Strictest known cap, including native limits.
};

class Scheduler {
    Plan plan_{};
    std::array<int,kKinds> credit_{};
    std::uint64_t epoch_ = 0, serial_ = 0, step_ = 0, last_ = 0;
    bool requested_ = false;
public:
    void Stop() { *this = Scheduler{}; }

    // This prototype only evaluates the proposed 0..50% extra range.
    // Reject a bad configuration in full, even if an old plan was armed.
    bool Start(std::uint64_t epoch,const Plan& plan) {
        Stop();
        if(!epoch || plan.minimumGapSteps<=0) return false;
        bool enabled=false;
        for(int p:plan.extraPercent) {
            if(p<0 || p>50) return false;
            enabled |= p>0;
        }
        if(!enabled) return false;
        epoch_=epoch;
        plan_=plan;
        return true;
    }

    Result Observe(const Sample& s) {
        if(!epoch_ || epoch_!=s.epoch) return Result::Ignore;
        if(!s.partyReady) {
            Stop();
            return Result::Ignore;
        }
        // A nested call finishes first and may share its parent's serial.
        // Never allow it to consume the top-level event.
        if(s.source==Source::Nested || s.serial<=serial_) return Result::Ignore;
        serial_=s.serial;
        if(s.step<step_) return Result::Ignore;
        step_=s.step;
        const auto i=static_cast<std::size_t>(s.kind);
        if(s.source!=Source::Natural || !s.created || i>=kKinds || !plan_.extraPercent[i])
            return Result::Ignore;
        // With a successful original there is at least one member. Missing
        // bounds or a full population must never accrue deferred spawns.
        if(s.population<=0 || s.limit<=s.population) {
            credit_[i]=0;
            return Result::AtCapacity;
        }
        credit_[i]+=plan_.extraPercent[i];
        if(credit_[i]<100) return Result::Count;
        credit_[i]-=100;
        // Spend a blocked opportunity too. Don't burst on a quieter frame.
        if(requested_ && s.step-last_<static_cast<std::uint64_t>(plan_.minimumGapSteps))
            return Result::Throttled;
        last_=s.step;
        requested_=true;
        return Result::WouldRequest;
    }
};
} // namespace coop::couch_spawn
