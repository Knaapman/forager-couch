#pragma once

#include "net.h"
#include "party_seats.h"
#include "yyc.h"

namespace coop::couch {
inline net::PeerId GuestPeer(){return net::PeerId(party::Seat()-1);}
constexpr net::PeerId kPeer = 1; // Only while the network session is inactive.
// Upstream dungeons.cpp and interiors.cpp use these room ids. The skill
// tree (9) is a menu with a temporary avatar, never a playable party room.
constexpr bool IsDungeon(int room) { return room>=14 && room<=21; }
constexpr bool IsInterior(int room) { return room>=22 && room<=24; }
constexpr bool IsPartyRoom(int room) { return room==yyc::kRoomGame || IsDungeon(room) || IsInterior(room); }
bool InstallViews();
bool DiscoveryCard(yyc::CInstance* world);
bool NativeScreenCovered(yyc::CInstance* world);
void SetViews(yyc::CInstance*,yyc::CInstance*,bool toggle);
bool SplitRequested();
bool ViewLimits(float& dx, float& dy);
int SelectedTool();
const char* ToolName();
int PrimaryTint();
void StopViews(yyc::CInstance*);
bool Active();
bool P1Down();
bool P2Down();
#ifdef COUCH_FOUR
bool GuestFrozen(int seat,int room);
#endif
bool Reviving();
// Runner input can be queried off the gameplay thread. This accessor only
// reads the atomic interaction guard, never a game instance or save.
bool BlockRescueA();
struct RescueMeter {
    bool missing, distant;
    int seconds;
    double timeLeft, assisted;
};
RescueMeter RescueState();
bool NativeDeathActive();
void BeforeP1Step(yyc::CInstance* p1);
void Tick(yyc::CInstance* p1);
void Draw(yyc::CInstance* p2);
void Hurt(int argc, yyc::RValue** args);
void FriendlyHurt();
void IceHit(int steps);
void Reset();
} // namespace coop::couch
