#pragma once
#include "yyc.h"

namespace couch_input { struct Pad; }

namespace coop::couch_trade {
// Per-controller stock previews. No private purchase, sale or transfer.
// Pass the controller through couch_input::PanelButtons before Step.
bool Supports(yyc::CInstance* target);
bool Inspect(yyc::CInstance* first,yyc::CInstance* target,int owner);
// Restore the partner's panel after the shared menu closes, using fresh stock.
int Bookmark(int owner);
bool Resume(yyc::CInstance* first,yyc::CInstance* actor,int owner,int id);
bool Active(int owner);
void Close(int owner);
void Reset(); // discard both previews and all interrupted selections
// True only when this controller requested and invoked the native menu.
bool Step(yyc::CInstance* first,yyc::CInstance* second,const couch_input::Pad& pad,int owner);
void Draw(yyc::CInstance* world,bool bottom,int owner);
}
