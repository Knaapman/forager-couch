#include "couch_buffs.h"
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace coop::couch_buffs;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while(false)

int main() {
    // Synthetic numbers. These rows and timings must never become game data.
    constexpr Effect a{89,4,10,15}, b{96,5,20,30};
    constexpr Selection selected{123,89,3,2,true}, other{123,96,1,1,true};
    Timers p1,p2;
    p1.Bind(123);
    p2.Bind(123);
    int spends=0;
    auto pay=[&](int item){CHECK(item==89 || item==96);++spends;return true;};
    auto drink=[&](Effect effect,Selection now) {
        return p2.Drink(effect,selected,now,true,false,pay);
    };

    Sample before{},after{};
    before.rows=after.rows=64;
    before.flag[10]=after.flag[10]=1;
    CHECK(NewlyActive(before,after)==-1);
    after.flag[0]=1;
    CHECK(NewlyActive(before,after)==0);
    CHECK(NewlyActive(after,before)==-1);
    after.flag[63]=1;
    CHECK(NewlyActive(before,after)==-1);
    after.flag[0]=0;
    CHECK(NewlyActive(before,after)==63);
    after.flag[10]=0;
    CHECK(NewlyActive(before,after)==-1);
    std::puts("PASS a single newly active row is distinct from a shrine or multiple transitions");

    after.flag[10]=std::numeric_limits<double>::quiet_NaN();
    CHECK(NewlyActive(before,after)==-1);
    after.flag[10]=1;
    after.rows=63;
    CHECK(NewlyActive(before,after)==-1);
    for(int count:{0,-1,65}) {
        before.rows=after.rows=count;
        CHECK(NewlyActive(before,after)==-1);
    }
    std::puts("PASS missing, resized and invalid buff tables fail closed");

    for(int item:{-1,0,63,88,97,237}) {
        auto wrong=selected;
        wrong.item=item;
        CHECK(p2.Drink({item,0,5,7},wrong,wrong,true,false,pay)==Result::Blocked);
    }
    for(int item=89;item<=96;++item) CHECK(TimedPotion(item));
    CHECK(drink({},selected)==Result::Blocked);
    CHECK(drink({89,-1,10,15},selected)==Result::Blocked);
    CHECK(drink({89,64,10,15},selected)==Result::Blocked);
    CHECK(drink({89,4,0,15},selected)==Result::Blocked);
    CHECK(p2.Drink({89,4,10,0},selected,selected,true,true,pay)==Result::Blocked);
    CHECK(!spends);
    std::puts("PASS healing potion, fairy, unknown row and missing durations never charge");

    for(const Selection stale: {Selection{123,89,2,2},Selection{123,89,3,1},
              Selection{123,89,3,2,false},Selection{124,89,3,2},other})
        CHECK(drink(a,stale)==Result::Blocked);
    CHECK(drink(b,selected)==Result::Blocked);
    CHECK(p2.Drink(a,selected,selected,false,false,pay)==Result::Blocked);
    CHECK(!spends);
    std::puts("PASS stale item, quantity, allocation, world, mode and actor rejected before debit");

    for(const Selection bad:{Selection{0,89,3,1},Selection{123,89,3,0},
              Selection{123,89,3,-1,false},Selection{123,89,3,4,false},Selection{123,89,0,0,false}})
        CHECK(p2.Drink(a,bad,bad,true,false,pay)==Result::Blocked);
    CHECK(!spends && !p2.Remaining(4));
    std::puts("PASS split inventory respects P1 ownership and malformed shares are rejected");

    CHECK(p2.Drink(a,selected,selected,true,false,[&](int id){
        CHECK(id==89);
        ++spends;
        CHECK(drink(a,selected)==Result::Blocked);
        return false;
    })==Result::PaymentFailed);
    CHECK(spends==1 && !p2.Remaining(4));
    std::puts("PASS failed and reentrant spend grants no effect and never retries");

    CHECK(drink(a,selected)==Result::Applied);
    CHECK(spends==2 && !p1.Remaining(4) && p2.Remaining(4)==10);
    CHECK(drink(a,selected)==Result::AlreadyActive);
    CHECK(drink({89,5,10,15},selected)==Result::AlreadyActive);
    CHECK(p2.Drink({96,4,20,30},other,other,true,false,pay)==Result::AlreadyActive);
    CHECK(spends==2 && p2.Remaining(4)==10);
    std::puts("PASS applying one dose affects only P2 and duplicate item or row cannot spend again");

    CHECK(p2.Drink(b,other,other,true,true,pay)==Result::Applied);
    p2.Advance(0);
    p2.Bind(123);
    CHECK(p2.Remaining(4)==10 && p2.Remaining(5)==30);
    p2.Advance(9);
    CHECK(p2.Remaining(4)==1 && p2.Remaining(5)==21);
    p2.Advance(1);
    CHECK(!p2.Remaining(4) && p2.Remaining(5)==20 && !p1.Remaining(5));
    std::puts("PASS independent expiry, paused time, same world rebind and supplied Spellbind duration");

    constexpr Selection shared{123,89,1,0,false};
    CHECK(p2.Drink(a,shared,shared,true,true,pay)==Result::Applied);
    CHECK(p2.Remaining(4)==15);
    p2.Advance((std::numeric_limits<std::uint32_t>::max)());
    CHECK(!p2.Remaining(4) && !p2.Remaining(5) && !p2.Remaining(-1) && !p2.Remaining(64));
    std::puts("PASS shared bag use, fresh dose after expiry and large step counts without wrap");

    CHECK(drink(a,selected)==Result::Applied);
    CHECK(p2.Drink(b,other,other,true,false,[&](int){
        p2.Bind(124);
        return true;
    })==Result::SessionEnded);
    CHECK(!p2.Remaining(4) && !p2.Remaining(5));
    CHECK(drink(a,selected)==Result::Blocked);
    p2.Bind(0);
    CHECK(drink(a,selected)==Result::Blocked);
    std::puts("PASS world replacement during payment and unload never transfer buffs between saves");
}
