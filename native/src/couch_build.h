#pragma once
#include "yyc.h"
namespace couch_input { struct Pad; }
namespace coop::couch_build {
enum class Action { None, Full, Land, Place };
bool Open(yyc::CInstance* first,int owner=2);
bool Active(int owner=2);
void Close(int owner=2);
// The caller owns transitions to native UI. Read Selected before Close.
Action Step(yyc::CInstance* first,const couch_input::Pad& pad,int owner=2);
int Selected(int owner=2);
bool Resume(yyc::CInstance* first,int owner,int index);
void Track(yyc::CInstance* first);
// Same-world pause only. Retain the blueprint identity and refresh on return.
void SuspendTracking();
void ClearTracking();
std::string Progress(int owner,unsigned page=0);
void Draw(yyc::CInstance* world,int owner=2,bool bottom=false);
}
