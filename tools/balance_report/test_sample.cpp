// Exercise the real writer without a game, user data or a logfile.
#include "couch_sample.h"
#include <cstdarg>

void coop::Log(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::vprintf(fmt, args);
    va_end(args);
    std::puts("");
}

int main() {
    coop::balance::Meter m;
    m.Step(true,true,2,{});  // Legacy two-player row.
    m.Meal(1);m.Meal(2);
    m.Step(true,false,0,{},1);
    m.Hit(1,27,45.,39.,false);
    m.Step(true,true,2,{},3);
    m.Hit(2,27,12.,2.,true);
    m.Step(true,true,2,{},15);
    m.Hit(3,27,12.25,2.,true);
    m.Hit(4,36,6.,-5.,false);
    m.Fall(3);m.Revive(4);m.Meal(2);m.Meal(1);
    m.Pickup(0);m.Pickup(3);
    m.Step(true,true,2,{},13);  // P2 left.
    m.Hit(2,27,99.,1.,true);m.Meal(2);m.Revive(2);
    m.Step(true,true,2,{},7);   // Still three players, but different seats.
    m.Meal(3);
    m.Step(true,true,2,{},1);   // Inconsistent interim roster.
    m.Step(true,true,2,{},17);
    m.Step(false,true,2,{},7);
}
