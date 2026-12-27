#pragma once
// Existing controller-only tests never start a helper. The host protocol
// and actual panel renderer have independent tests in companion/native-tests.
#include "couch_phones.h"
namespace coop::phones {
void Poll() {}
void Leave() {}
void Enter(bool) {}
bool Running(){return false;}
bool Handle(const couch_input::Pad&) {return false;}
void Draw(double,double,double,bool) {}
}
