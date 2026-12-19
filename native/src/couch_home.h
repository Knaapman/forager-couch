#pragma once
#include "yyc.h"
#include "couch_balance.h"
#include "couch_input.h"
#include <map>
#include <string>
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
bool SettingsOpen();
bool Testing();
bool Handle(yyc::CInstance* p1, const couch_input::Pad& pad); // true if settings consumed P2 tick
void Draw(yyc::CInstance* world, int view); // inside GUI Begin/End, view=1 shared, 2 vertical, 3 horizontal
void BeginFrame(yyc::CInstance* p1);
void EndSession();
void ResetPanel();
}
