#pragma once
#include "yyc.h"
#include <string>
namespace couch_input { struct Pad; }
namespace coop::couch_craft {
// Recognized supplies and verified batches can be crafted without a global menu.
// Call Observe on the gameplay thread. Use SuspendTracking for a same-world
// transition or disconnect, and Reset when leaving the world session.
bool Supports(yyc::CInstance* station);
void Observe(yyc::CInstance* first,yyc::CInstance* second,bool menu);
void CancelDeferred();
void StepDeferred(yyc::CInstance* first,yyc::CInstance* actor,const couch_input::Pad& pad,int owner);
void SuspendTracking();
void Reset();
// Each pad has one recipe pin, an independent personal/team display
// preference and one optional job watch. The HUD cycles cached lines.
// The book and its ingredient pages never submit a crafting order.
std::string Progress(int owner,unsigned page=0);
// Both panels run on the game thread. The first player holds the shared materials.
bool Open(yyc::CInstance* first, yyc::CInstance* station, int owner=2);
// Inspect includes progress and private selection of a follow-up batch.
// A connected controller can close the panel and keep its order pending.
// Resume re-resolves the station and never restores an old price or order.
bool Inspect(yyc::CInstance* first, yyc::CInstance* station, int owner=2);
int Bookmark(int owner);
bool Resume(yyc::CInstance* first, yyc::CInstance* actor, int owner, int id);
bool Active(int owner=2);
// True while this private station screen has no native Y action.
bool BlocksFullMenu(int owner);
void Close(int owner=2);
// True only when this controller requested the native menu with Y.
bool Step(yyc::CInstance* first, yyc::CInstance* second, const couch_input::Pad& pad, int owner=2);
void Draw(yyc::CInstance* world,bool bottom=false,int owner=2);
}
