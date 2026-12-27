#pragma once
#include "yyc.h"
#include "couch_balance.h"
#include "couch_input.h"
#ifdef COUCH_FOUR
#include "party_seats.h"
#include "couch_pins.h"
#endif
#include <map>
#include <string>
#include <utility>
namespace coop::home {
#ifdef COUCH_FOUR
struct Personal {
    int vibration=2;
    bool compact=false, goals=true, production=true;
    bool operator==(const Personal& other) const {
        return vibration==other.vibration && compact==other.compact &&
               goals==other.goals && production==other.production;
    }
};
using Preferences=std::array<Personal,4>;
bool StorePersonal(int seat,const Personal& options);
#endif
struct Settings {
    int enabled=1, view=0;
#ifdef COUCH_FOUR
    int bags=0; // Kept for the legacy controls file.
#else
    int bags=1;
#endif
    int color1=0, color2=1;
    int friendly=0, difficulty=1, progression=1, hud=1, swap=0, rumble=1, backups=1;
    balance::Rules combat{};
#ifdef COUCH_FOUR
    int measure=1; // Experimental party branch uses its own local opt-out.
    belt::Sheet pins{};
    Preferences personal{};
#else
    int measure=0;
#endif
    int xpPace=2; // Team XP while joined. 0 full, 1 two thirds, 2 five ninths.
};
struct Partner {
    float hp=3, hpMax=3, energy=100, energyMax=100, x=0, y=0;
    int tool=0, level=1, xp=0, cosmetic=0, personalLevel=1, personalXP=0;
    std::map<int,int> items;
};
Settings& Config(); // view 0 dynamic, 1 shared, 2 vertical, 3 horizontal. difficulty 0 easy/1 normal/2 hard
Partner& Data(); // main thread. Mod-owned share of the authoritative vanilla bag
std::string Translate(const std::string& msg);
bool BeforeJoin(); // false while an existing save may still be read after a transient lock
void Joined();
void Alert(int player);
void Dirty(); // mark current guest state changed
#ifdef COUCH_FOUR
bool StorePins(int seat,const belt::Pins& next);
Partner& Data(int seat); // P2..P4, independent of the current acting scope
void Dirty(int seat); // for transfers or changes outside the acting scope
#endif
void SaveSettings();
int Color(int index); // 0..5
void Notify(const std::string& msg, int player=2);
// A world glyph is painted before the GUI. Leave it clear of player IDs
// for this draw only, including when Forager already drew the same target.
struct WorldGlyph { double x=0,y=0; bool visible=false; int target=-1; };
inline WorldGlyph actionGlyph;
#ifdef COUCH_FOUR
inline std::array<WorldGlyph,5> actionGlyphs{};
#endif
inline void ClearGlyphs() {
    actionGlyph={};
#ifdef COUCH_FOUR
    actionGlyphs={};
#endif
}
inline bool RememberGlyph(double x,double y,int target=-1) {
    actionGlyph={x,y,true,target};
#ifdef COUCH_FOUR
    // Multiple guests may share a camera and face the same chicken.
    // Keep a receipt for each player, paint one glyph per object and pane.
    const int seat=party::Seat();
    actionGlyphs[seat]=actionGlyph;
    for(int s=2;s<=4;++s) if(s!=seat && party::Joined(s) &&
        party::CueView(s)==party::CueView(seat) &&
        target>0 && actionGlyphs[s].visible && actionGlyphs[s].target==target) return true;
#endif
    return false;
}
// Draw GUI owns this flag. The following input step cannot transfer
// inventory from a side panel which was covered by a native card.
inline bool nativeOverlayHidden=false;
// A shared spend is visible on the partner's half for every step of its
// hold. The actor's own panel already shows their selection and progress.
struct PendingDecision {
    std::string action;
    int held=0,limit=0;
    ULONGLONG shownAt=0;
};
#ifdef COUCH_FOUR
constexpr int seats=4;
inline int OwnerSeat(int lane){return party::Owner(lane);}
#else
constexpr int seats=2;
inline int OwnerSeat(int lane){return lane;}
#endif
inline PendingDecision decisions[seats],previousDecisions[seats];
// Only isolated panel tests without a GUI opt out of draw verification.
inline bool requireDecisionDraw=true;
inline void BeginDecisionFrame() {
#ifdef COUCH_FOUR
    static auto last=party::revision;
    if(last!=party::revision) {
        for(auto& d:decisions) d={};
        last=party::revision;
    }
#endif
    for(int i=0;i<seats;++i) {
        previousDecisions[i]=std::move(decisions[i]);
        decisions[i]={};
    }
}
inline void CancelDecision(int owner) {
    owner=OwnerSeat(owner);
    if(owner<1 || owner>seats) return;
    decisions[owner-1]={};
    previousDecisions[owner-1]={};
}
// Input precedes Draw GUI. Permit the first sample to publish its warning,
// then require the exact preceding sample to have reached the other seat.
// Never use a receipt from a different action, skipped draw or long stall.
inline bool Decision(int owner,const std::string& action,int held,int limit,int before=0) {
    owner=OwnerSeat(owner);
    if(owner<1 || owner>seats) return false;
    const auto& prior=previousDecisions[owner-1];
    const bool seen=prior.shownAt && GetTickCount64()-prior.shownAt<=250 &&
        prior.held==before && prior.action==action && prior.limit==limit;
    if(action.empty() || held<=0 || limit<=1 || held>limit || (!before && held==limit) ||
       (requireDecisionDraw && (nativeOverlayHidden || (before && !seen)))) {
        CancelDecision(owner);
        return false;
    }
    if(held==limit) CancelDecision(owner);
    else decisions[owner-1]={action,held,limit};
    return true;
}
bool SettingsOpen();
bool Testing();
bool Handle(yyc::CInstance* p1, const couch_input::Pad& pad); // true if settings consumed P2 tick
void Draw(yyc::CInstance* world, int view, int player=-1); // inside GUI Begin/End, view=1 shared, 2 vertical, 3 horizontal
void BeginFrame(yyc::CInstance* p1);
void EndSession();
void ResetPanel();
}
