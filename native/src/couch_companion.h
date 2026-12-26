#pragma once
#include "yyc.h"
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace coop::companion {
// Copies only. Neither YYC values nor pointers to station panels may escape a tick.
struct Recipe {
    int item;
    std::string name, station;
    std::vector<std::pair<int,int>> needs;
    int stations[5]{}; // actual seat number, index zero unused
    int sprite=-1;
    double width=0,height=0;
    std::map<int,int> stock; // Usable by this recipe, including accessible vaults. Not backpack totals.
};
struct Work {
    int seat, stationId, quantity, percent;
    std::string name, station;
    bool free;
    bool queued=false;
};
struct Info {
    int seat, item;
    std::string name,description,badge;
};
struct Achievement { int id, percent; bool completed; };
struct Journal {
    std::vector<std::pair<int,std::string>> gear;
    std::vector<std::pair<int,bool>> skills;
    std::vector<Achievement> feats;
    std::vector<Info> requests,vault,market,lands;
};
// Read the same revealed IDs as the TV panels. These calls run on the game thread.
Journal ReadJournal(yyc::CInstance* first);
// Immutable text only. Look up descriptions on the worker.
std::pair<std::string,std::string> SkillText(int id);
std::pair<std::string,std::string> FeatText(int id);
void Tick(yyc::CInstance* first,bool covered,int world,int room,int player,unsigned connected) noexcept;
// Game thread only. Pause keeps the world identity through intermediate rooms.
// Suspend ends a co-op session and rotates the published world identity.
void Pause() noexcept;
void Suspend() noexcept;
}
namespace coop::couch_craft {
std::vector<companion::Recipe> VisibleRecipes(yyc::CInstance* first);
std::vector<companion::Work> PhoneJobs(yyc::CInstance* first);
std::string PhoneCraft(yyc::CInstance* first,int seat,int item,int station,const std::vector<std::pair<int,int>>& needs);
}
namespace coop::couch_items {
int PhoneUseKind(yyc::CInstance* first,int item);
std::string PhoneUse(yyc::CInstance* first,int seat,int item,int expectedCount);
}
namespace coop::couch_trade {void PhoneRows(companion::Journal& out);}
namespace coop::couch_land {void PhoneRows(companion::Journal& out);}
namespace coop::couch_build {
std::vector<companion::Recipe> VisibleBuildings();
}
