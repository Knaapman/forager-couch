#pragma once
#include "couch_input.h"
#include "yyc.h"

namespace coop::actor {
void Reset();
void Equip(yyc::CInstance* p1, int direction);
void Aim(yyc::CInstance* p2, float x, float y, float ax, float ay, bool enabled, bool explicitAim=true);
void EnableGroundLayer(bool herb,bool enabled);
bool Marked(yyc::CInstance* target,int seat);
void DrawResourceAim(yyc::CInstance* target,bool herb);
void DrawGroundAim(yyc::CInstance* p2);
void DrawShot();
void FriendlySwing(yyc::CInstance* p1, float dx, float dy);
void EnemyContact(yyc::CInstance* attacker, yyc::CInstance* partner, int argc, yyc::RValue** args);
// True consumes an already-confirmed native beam hit on P2 alone.
bool ToxicBeam(yyc::CInstance* laser,int argc,yyc::RValue** args);
bool AttackReady(yyc::CInstance* p1);
int Period();
float ToolSwing(float facing,float recoil);
float AttackEnergy();
void Strike(yyc::CInstance* p1, yyc::CInstance* p2, float x, float y, float ax, float ay);
void Step();
} // namespace coop::actor
