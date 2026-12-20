#pragma once
#include <cmath>
namespace coop::couch_xp {
// A single saved progression track. Never rewrite XP already earned or the
// saved level threshold when one player joins or leaves.
inline double Award(double value,int pace) {
    if(!std::isfinite(value) || value<=0) return value;
    return pace==2?value*(5./9.):pace==1?value*(2./3.):value;
}
// GainXp enforces a minimum of one. Keep the fraction on the game thread
// so nine single-point events count exactly like one nine-point award.
struct Bank {
    double carry=0;
    int last=0;
    void Pace(int pace) {if(pace!=last) {last=pace;carry=0;}}
    double Take(double amount,int pace) {
        Pace(pace);
        if(!std::isfinite(amount) || amount<=0 || (pace!=1 && pace!=2)) return amount;
        const double due=Award(amount,pace)+carry;
        const double paid=std::floor(due+.5);
        carry=due-paid;
        return paid;
    }
};
inline Bank team;
inline void Reset(){team={};}
}
