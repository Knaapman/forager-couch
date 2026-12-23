#pragma once
#include "couch_home.h"
#include "party_seats.h"
#include <algorithm>
#include <cmath>

// The grid is the only inventory. The party alpha ignores old reservations
// completely and leaves the original counts intact for rollback. Classic
// builds still reconcile dormant shares when their split setting is off.
namespace coop::shares {
#ifdef COUCH_FOUR
constexpr int last=4;
constexpr bool track=false;
inline bool Split(){return false;}
// Allow one known UseItem call after all joined players agreed. Refuse
// any nested or alternative sigil activation that did not pass the card.
inline thread_local int authorizedSigil=-1;
inline home::Partner& Member(int seat){ return home::Data(seat); }
inline void Mark(int seat){home::Dirty(seat);}
#else
constexpr int last=2;
constexpr bool track=true;
inline bool Split(){return home::Config().bags!=0;}
inline home::Partner& Member(int){return home::Data();}
inline void Mark(int){home::Dirty();}
#endif
inline int Held(int seat,int item){
    if(!track) return 0;
    const auto& items=Member(seat).items;
    const auto it=items.find(item);
    return it==items.end()?0:it->second;
}
inline bool Any(){
    if(!track) return false;
    for(int seat=2;seat<=last;++seat) if(!Member(seat).items.empty()) return true;
    return false;
}
inline void Set(int seat,int item,int value){
    if(!track) return;
    auto& items=Member(seat).items;
    if(value<=0) {
        if(items.erase(item)) Mark(seat);
    } else if(Held(seat,item)!=value) {
        items[item]=value;
        Mark(seat);
    }
}
// A native P1 action may arrive inside another guest's callback. Use
// the first live partner for the owner lookup if the second seat left.
inline int Target(int owner){
    if(owner!=1) return party::Seat();
    for(int i=2;i<=last;++i) if(party::Joined(i)) return i;
    return 2;
}
// Controllers are dispatched sequentially. Up to three other seats can
// each eat a portion before this panel sees the same simulation step.
inline bool MealDelta(int before,int after){
    const int limit=track?1:(std::max)(1,party::Count()-1);
    return after>0 && before>after && before-after<=limit;
}
struct Pair {
    int seat,guest,host;
    // The existing UI stores a count named second. For P1 that count
    // sums all guest allocations. For a guest it tracks only their own.
    int Second(int owner,int total) const {return owner==1?total-host:guest;}
    int Pool() const {return host+guest;}
};
inline Pair Read(int owner,int item,int total){
    const int seat=Target(owner);
    if(!track) return {seat,0,(std::max)(0,total)};
    int left=(std::max)(0,total),held=0;
    for(int i=2;i<=last;++i) {
        const int n=std::clamp(Held(i,item),0,left);
        if(i==seat) held=n;
        left-=n;
    }
    return {seat,held,left};
}
inline bool Valid(int item,int total) {
    if(total<0) return false;
    if(!track) return true;
    for(int i=2;i<=last;++i) {
        const int n=Held(i,item);
        if(n<0 || n>total) return false;
        total-=n;
    }
    return true;
}
} // namespace coop::shares
