#pragma once
#include "yyc.h"
namespace couch_input { struct Pad; }
namespace coop::couch_craft {
// Recognized supplies and verified batches can be crafted without a global menu.
// Call Observe on the gameplay thread and Reset on world/partner teardown.
bool Supports(yyc::CInstance* station);
void Observe(yyc::CInstance* first,yyc::CInstance* second,bool menu);
void Reset();
// Both panels run on the game thread. The first player holds the shared materials.
bool Open(yyc::CInstance* first, yyc::CInstance* station, int owner=2);
// Inspect includes a read-only panel for running jobs. Resume re-resolves
// the station after a shared menu. It never restores an old price or batch.
bool Inspect(yyc::CInstance* first, yyc::CInstance* station, int owner=2);
int Bookmark(int owner);
bool Resume(yyc::CInstance* first, yyc::CInstance* actor, int owner, int id);
bool Active(int owner=2);
void Close(int owner=2);
// True only when this controller requested the native menu with Y.
bool Step(yyc::CInstance* first, yyc::CInstance* second, const couch_input::Pad& pad, int owner=2);
void Draw(yyc::CInstance* world,bool bottom=false,int owner=2);
}
