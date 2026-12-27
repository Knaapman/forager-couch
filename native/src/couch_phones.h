#pragma once
#include "couch_input.h"

namespace coop::phones {
void Poll();
void Leave();
void Enter(bool quick=false);
bool Running();
bool Handle(const couch_input::Pad& pad);
void Draw(double x,double y,double scale,bool direct=false);
}
