#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace coop::couch_buffs {
// The measurement probe can reject an unrelated effect. The separate P2
// timer below remains offline-only and never pays for a live potion.
constexpr int kFirstPotion=89, kLastPotion=96, kRowLimit=64;
constexpr bool TimedPotion(int item) { return item>=kFirstPotion && item<=kLastPotion; }
constexpr bool ValidRow(int row) { return row>=0 && row<kRowLimit; }

// Steam 4.1.9 UsePotion selects objNewBuff's index before confirmation.
// Its Destroy event writes the countdown to player.buffs[index,0]. These
// are expected observation rows, not permission to apply a timed effect.
// The last four recipe IDs are in a different order from the native rows.
constexpr int ExpectedPotionRow(int item) {
    constexpr int rows[]={0,1,2,3,6,4,7,5};
    return TimedPotion(item)?rows[item-kFirstPotion]:-1;
}

// Upstream ReadBuffs reads at most 64 rows. HasBuff checks column zero.
// It can contain a decreasing positive number, not just a Boolean.
struct Sample {
    std::array<double,kRowLimit> flag{};
    int rows=0;
};
// Read-only calibration. Compare a clean baseline with the first active
// frame. A native array resize, unreadable row (NaN), changing shrine or
// two simultaneous effects means the observation needs to be repeated.
inline int NewlyActive(const Sample& before,const Sample& after) {
    if(before.rows<=0 || before.rows>kRowLimit || before.rows!=after.rows) return -1;
    int found=-1;
    for(int row=0;row<before.rows;++row) {
        const double a=before.flag[row],b=after.flag[row];
        if(!std::isfinite(a) || !std::isfinite(b) || a<0 || b<0 || (a>0 && b>a)) return -1;
        if((a!=0)==(b!=0)) continue;
        if(found!=-1 || a!=0) return -1;
        found=row;
    }
    return found;
}

// Some native drinks open a confirmation screen before the effect appears.
// Only wait on an entirely empty, stable baseline. A refresh or a pre-existing
// effect could otherwise be mistaken for an unrelated row appearing later.
struct DelayedActivation {
    static constexpr int interval=6, limit=300, pending=-2, ambiguous=-1;
    std::uint64_t generation=0;
    int item=0,rows=0,first=-1,step=0;
    double previous=0;
    static bool Empty(const Sample& s) {
        if(s.rows<=0 || s.rows>kRowLimit) return false;
        for(int i=0;i<s.rows;++i) if(s.flag[i]!=0) return false;
        return true;
    }
    bool Start(int drink,std::uint64_t current,const Sample& before,const Sample& after) {
        *this={};
        if(!TimedPotion(drink) || !current || before.rows!=after.rows ||
           !Empty(before) || !Empty(after)) return false;
        item=drink;generation=current;rows=before.rows;
        return true;
    }
    int Poll(const Sample& s,int elapsed,std::uint64_t current) {
        if(!item || generation!=current || s.rows!=rows || elapsed!=step+interval || elapsed>limit)
            return Finish(ambiguous);
        step=elapsed;
        Sample baseline{};
        baseline.rows=rows;
        const int row=NewlyActive(baseline,s);
        if(first>=0)
            return Finish(row==first && s.flag[row]<=previous ? row : ambiguous);
        if(elapsed==limit || (row<0 && !Empty(s))) return Finish(ambiguous);
        if(row>=0) {first=row;previous=s.flag[row];}
        return pending;
    }
private:
    int Finish(int result) { *this={};return result; }
};

// Enter measured durations in gameplay steps. Spellbind is a separate
// observation so missing data or rounding never causes a guessed lifetime.
struct Effect {
    int item=0, row=-1;
    std::uint32_t normal=0, spellbind=0;
};
struct Selection {
    std::uint64_t session=0;   // Nonzero generation for this loaded world.
    int item=0, total=0, share=0;
    bool split=true;
    bool Valid() const {
        return session && TimedPotion(item) && total>0 &&
               share>=0 && share<=total && (!split || share>0);
    }
    bool Matches(const Selection& now) const {
        return session==now.session && item==now.item && total==now.total &&
               share==now.share && split==now.split;
    }
};
enum class Result { Blocked, AlreadyActive, PaymentFailed, SessionEnded, Applied };

// Owned by the logical P2 character, independent of the physical pad and
// any replacement puppet. Never mirror effects onto P1 or a native array.
class Timers {
    struct Active { int item=0; std::uint32_t left=0; };
    std::array<Active,kRowLimit> effects{};
    std::uint64_t session=0;
    bool charging=false;
public:
    // Use a fresh generation even when reloading the same slot. Zero on
    // unload. Preserve the active transaction guard during a nested unload.
    void Bind(std::uint64_t generation) {
        if(session!=generation) { effects={}; session=generation; }
    }
    std::uint32_t Remaining(int row) const {
        return ValidRow(row)?effects[row].left:0;
    }
    // Advance exactly once per gameplay step. An open personal backpack
    // continues gameplay. A paused world must not spend any steps.
    void Advance(std::uint32_t steps) {
        for(auto& effect:effects) {
            if(!effect.left) continue;
            if(steps>=effect.left) effect={};
            else effect.left-=steps;
        }
    }
    // Call on a fresh, intentional P2 press. The adapter supplies a current
    // stock snapshot, a live controller/actor check and a guarded one-item
    // debit. A rejected or ambiguous debit must never be attempted twice.
    template<class Debit>
    Result Drink(const Effect& effect,const Selection& selected,const Selection& now,
                 bool ready,bool spellbind,Debit&& debitOne) {
        const auto duration=spellbind?effect.spellbind:effect.normal;
        if(charging || !ready || !duration || !ValidRow(effect.row) ||
           session!=now.session || effect.item!=now.item ||
           !now.Valid() || !selected.Matches(now)) return Result::Blocked;
        // Avoid spending a second dose until the native refresh policy has
        // been established. Reusing the same row for another item also fails.
        if(Remaining(effect.row)) return Result::AlreadyActive;
        for(const auto& active:effects)
            if(active.item==effect.item) return Result::AlreadyActive;
        const int row=effect.row,item=effect.item;
        const auto generation=session;
        struct Guard {
            bool& flag;
            explicit Guard(bool& value):flag(value) { flag=true; }
            ~Guard(){ flag=false; }
        } guard(charging);
        if(!debitOne(item)) return Result::PaymentFailed;
        if(session!=generation) return Result::SessionEnded;
        effects[row]={item,duration};
        return Result::Applied;
    }
};
}
