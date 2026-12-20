#pragma once
#include "yyc.h"
#include <cmath>
#include <string>

namespace coop::stations {
// The player or a wall may have moved since the panel opened. The
// station itself can be the first solid. Unknown results fail closed.
inline bool Reachable(yyc::CInstance* actor,int id,double tx,double ty) {
    using namespace yyc;
    if(!actor || IsDeactivated(actor) || GetBuiltinReal(actor,va::YYVar_room)!=kRoomGame) return false;
    const double x=GetBuiltinReal(actor,va::YYVar_x), y=GetBuiltinReal(actor,va::YYVar_y);
    if(!(std::hypot(x-tx,y-ty)<=38.)) return false;
    const double hit=CallReal(actor,"collision_line",{x,y-2,tx,ty,271,1,1});
    return hit==kNoOne || hit==id;
}
// The display name, private recipe whitelist and native dispatch must
// agree. IDs and names refer to the supported 4.1.9 Windows catalogue.
enum class Route { Craft, Trade, Native, Collect, Hold, Talk };
struct Entry { int object; const char* name; const char* label; Route route; };
inline constexpr Entry entries[] = {
    {109,"objFurnace","furnace",Route::Craft},
    {110,"objForge","forge",Route::Craft},
    {111,"objSewingStation","sewing station",Route::Craft},
    {112,"objFishTrap","fish trap",Route::Collect},
    {113,"objCookpot","cookpot",Route::Craft},
    {114,"objVault","vault",Route::Trade},
    {119,"objMiningRod","mining rod",Route::Native},
    {120,"objBallista","ballista",Route::Native},
    {121,"objMill","mill",Route::Craft},
    {122,"objCauldron","cauldron",Route::Craft},
    {123,"objInscriptionTable","inscription table",Route::Craft},
    {124,"objFlowerPress","flower press",Route::Craft},
    {125,"objBank","bank",Route::Collect},
    {126,"objPowerPlant","power plant",Route::Native},
    {127,"objFactory","factory",Route::Craft},
    {128,"objMarket","market",Route::Trade},
    {130,"objOffshoreDrill","offshore drill",Route::Native},
    {131,"objShrine","shrine",Route::Hold},
    {132,"objSlotMachine","slot machine",Route::Hold},
    {134,"objSpiritCrystal","spirit forge",Route::Craft},
    {135,"objSigilMaker","sigil maker",Route::Craft},
    {136,"objCarpentryStation","carpentry",Route::Craft},
    {137,"objMasonryTable","masonry",Route::Craft},
    {139,"objGate","gate",Route::Native},
    {145,"objDisplayCase","display case",Route::Native},
    {167,"objGiantBeet","giant beet",Route::Talk},
    {193,"objElectricCube","push",Route::Native},
    {207,"objDungeonLantern","light",Route::Native}
};
inline const Entry* Lookup(int object) {
    for(const auto& e:entries) if(e.object==object) return &e;
    return nullptr;
}
inline const Entry* Match(int object,const std::string& name) {
    const auto* entry=Lookup(object);
    return entry && name==entry->name?entry:nullptr;
}
}
