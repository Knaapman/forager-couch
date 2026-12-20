#pragma once
#include "yyc.h"
#include "couch_balance.h"
#include "couch_input.h"
#include <map>
#include <string>
#include <utility>
namespace coop::home {
struct Settings {
    int enabled=1, view=0, bags=1, color1=0, color2=1;
    int friendly=0, difficulty=1, progression=1, hud=1, swap=0, rumble=1, dutch=0, backups=1;
    balance::Rules combat{};
    int measure=0;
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
void BeforeJoin();
void Joined();
void Alert(int player);
void Dirty(); // mark partner state changed
void SaveSettings();
int Color(int index); // 0..5
void Notify(const std::string& msg, int player=2);
// A world glyph is painted before the GUI. Leave it clear of player IDs
// for this draw only, including when Forager already drew the same target.
struct WorldGlyph { double x=0,y=0; bool visible=false; };
inline WorldGlyph actionGlyph;
inline void RememberGlyph(double x,double y) { actionGlyph={x,y,true}; }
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
inline PendingDecision decisions[2],previousDecisions[2];
// Only isolated panel tests without a GUI opt out of draw verification.
inline bool requireDecisionDraw=true;
inline void BeginDecisionFrame() {
    for(int i=0;i<2;++i) {
        previousDecisions[i]=std::move(decisions[i]);
        decisions[i]={};
    }
}
inline void CancelDecision(int owner) {
    if(owner!=1 && owner!=2) return;
    decisions[owner-1]={};
    previousDecisions[owner-1]={};
}
// Input precedes Draw GUI. Permit the first sample to publish its warning,
// then require the exact preceding sample to have reached the other seat.
// Never use a receipt from a different action, skipped draw or long stall.
inline bool Decision(int owner,const std::string& action,int held,int limit,int before=0) {
    if(owner!=1 && owner!=2) return false;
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
void Draw(yyc::CInstance* world, int view); // inside GUI Begin/End, view=1 shared, 2 vertical, 3 horizontal
void BeginFrame(yyc::CInstance* p1);
void EndSession();
void ResetPanel();
}
