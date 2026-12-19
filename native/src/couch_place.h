#pragma once
#include "yyc.h"
namespace couch_input { struct Pad; }
namespace coop::couch_place {
// A confirmed personal skill choice is routed to this one native Step.
inline thread_local yyc::CInstance* skillChoice=nullptr;
bool Install();
int TimerOwner(yyc::CInstance* self);
void AdvanceTimer(yyc::CInstance* guest);
bool Active(int owner);
void Begin(yyc::CInstance* first,int id,int structure,int owner);
void Close(int owner);
void Step(const couch_input::Pad& pad,int owner);
void Draw(int owner,bool bottom);
yyc::CInstance* Focus(int owner);
}
