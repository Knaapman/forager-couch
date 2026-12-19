#pragma once
#include "yyc.h"
namespace couch_input { struct Pad; }
namespace coop::couch_land {
bool Active(int owner);
bool Open(yyc::CInstance* first,int owner);
int Selection(int owner);
bool Resume(yyc::CInstance* first,int owner,int tile);
void Close(int owner);
// True requests the native map. Close keeps the requested tile until FocusSign.
bool Step(yyc::CInstance* first,const couch_input::Pad& pad,int owner);
void Draw(int owner,bool bottom);
void Observe(yyc::CInstance* first);
void Reset();
bool ToggleMarker(int owner,int tile);
int Marker(int owner); // island index or -1. Local to this party and room

void FocusSign(yyc::CInstance* first);
}
