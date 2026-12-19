#pragma once

#include "net.h"
#include "yyc.h"

namespace coop::couch {
constexpr net::PeerId kPeer = 1; // Only while the network session is inactive.
bool InstallViews();
void SetViews(yyc::CInstance*,yyc::CInstance*,bool toggle);
bool SplitRequested();
bool ViewLimits(float& dx, float& dy);
int SelectedTool();
const char* ToolName();
int PrimaryTint();
void StopViews(yyc::CInstance*);
bool Active();
bool P1Down();
bool NativeDeathActive();
void BeforeP1Step(yyc::CInstance* p1);
void Tick(yyc::CInstance* p1);
void Draw(yyc::CInstance* p2);
void Hurt(int argc, yyc::RValue** args);
void Reset();
} // namespace coop::couch
