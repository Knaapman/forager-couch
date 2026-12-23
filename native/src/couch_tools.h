#pragma once
#include "yyc.h"
#include <algorithm>
#include <array>
#include <vector>
#include <cmath>

namespace coop::couch_tools {
using namespace yyc;
enum Kind { Pick, Sword, Bow, Shovel, Thunder, Ice, Fire, KindCount };
constexpr bool Rod(Kind kind) {return kind==Thunder || kind==Ice || kind==Fire;}
struct Tool { int id; Kind kind; int tier; const char* name; };
// Item numbers only classify gear actually equipped or in the vanilla toolbar.
// https://steamcommunity.com/app/751780/discussions/0/2269195350122838652/
constexpr Tool tools[] = {
    {114, Pick, 1, "pickaxe"}, {115, Pick, 2, "slime pick"}, {116, Pick, 3, "golden pick"},
    {117, Pick, 4, "skull pick"}, {118, Pick, 5, "crystal pick"}, {119, Pick, 6, "demon pick"},
    {281, Pick, 7, "void pick"}, {282, Pick, 8, "cosmic pick"}, {303, Pick, 9, "nuclear pick"},
    {121, Sword, 1, "slime sword"}, {122, Sword, 2, "golden sword"}, {123, Sword, 3, "skull sword"},
    {124, Sword, 4, "crystal sword"}, {125, Sword, 5, "demon sword"}, {283, Sword, 6, "void sword"},
    {284, Sword, 7, "cosmic sword"}, {304, Sword, 8, "nuclear sword"},
    {126, Bow, 1, "slime bow"}, {127, Bow, 2, "golden bow"}, {128, Bow, 3, "skull bow"},
    {129, Bow, 4, "crystal bow"}, {285, Bow, 5, "demon bow"}, {286, Bow, 6, "void bow"},
    {287, Bow, 7, "cosmic bow"}, {305, Bow, 8, "nuclear bow"},
    {120, Shovel, 1, "basic shovel"}, {187, Shovel, 2, "water shovel"},
    {188, Shovel, 3, "nomad's shovel"}, {189, Shovel, 4, "royal shovel"},
    {190, Shovel, 5, "robotic shovel"},
    {181, Thunder, 1, "thunder rod"}, {196, Thunder, 2, "storm rod"},
    {182, Ice, 1, "ice rod"}, {197, Ice, 2, "blizzard rod"},
    {183, Fire, 1, "fire rod"}, {195, Fire, 2, "meteor rod"}
};

constexpr int kToolbar = 0x897, kSelected=0x89C;
struct Owned {
    std::array<Tool,KindCount> best{};
    std::vector<int> bar;
    int selected=-1;
    int gloves=0, boots=0;
    bool fairy=false, quiver=false, wings=false, shield=false, scepter=false;
    // Passives come from gearCurrent only. A quick-bar entry is not
    // evidence of an equipped artifact. Multiple tiers never stack.
    void Passive(double item) {
        if(!(item>=135 && item<=308 && item==std::floor(item))) return;
        const int n=int(item);
        const int hand=n>=139 && n<=142?n-138:n>=290 && n<=292?n-285:n==307?8:0;
        const int foot=n>=135 && n<=138?n-134:n>=293 && n<=295?n-288:n==308?8:0;
        gloves=(std::max)(gloves,hand);
        boots=(std::max)(boots,foot);
        if(n==175) fairy=true;
        if(n==176) quiver=true;
        if(n==177) wings=true;
        if(n==178) shield=true;
        if(n==179) scepter=true;
    }
};
inline int Number(int id,int slot,int fallback=-1) {
    RValue r{};
    int n=fallback;
    if(GetVar(id,slot,&r) && IsNumber(r)) {
        const double v=ToReal(r);
        if(v>=0 && v<=1000000000 && std::floor(v)==v) n=int(v);
    }
    Free(&r);
    return n;
}
inline Owned Read(CInstance* p1,bool includeBar,std::vector<int>* equipment=nullptr) {
    Owned result;
    if(equipment) equipment->clear();
    auto& available=result.best;
    RValue list{};
    const int id = static_cast<int>(GetBuiltinReal(p1, va::YYVar_id));
    auto consider=[&](double value){
        for (auto& t : tools)
            if (value==t.id && t.tier>available[t.kind].tier) available[t.kind]=t;
    };
    // P2's own selected class needn't be pinned to P1's toolbar. Use the
    // owned equipment categories as well as the selected quick items, without
    // ever copying a list handle or mutating P1's active selection.
    RValue gear{},len{};
    if (GetVar(id,0x535,&gear) && (gear.kind & kKindMask)==kArray &&
        CallBuiltin("array_length_1d",p1,1,&gear,&len)) {
        const double size=ToReal(len);
        const int n=IsNumber(len) && size>0 && size<=128 && size==std::floor(size) ? int(size) : 0;
        for (int i=0;i<n;++i) {
            const auto v=ArrayElement(&gear,i);
            if (IsNumber(v)) {
                consider(ToReal(v));
                result.Passive(ToReal(v));
            }
            if(equipment) {
                const double item=IsNumber(v)?ToReal(v):-1;
                equipment->push_back(item>0 && item<65536 && item==std::floor(item)?int(item):-1);
            }
        }
    }
    Free(&len);
    Free(&gear);
    if (GetVar(id, kToolbar, &list) && IsNumber(list)) {
        const double toolbar = ToReal(list);
        if (toolbar>=0 && toolbar<1e9 && CallReal(p1, "ds_exists", {toolbar, kDsTypeList})) {
            const double size=CallReal(p1,"ds_list_size",{toolbar});
            const int n=size>0 && size<=64 && std::floor(size)==size ? int(size) : 0;
            for (int i = 0; i < n; ++i) {
                const double v=CallReal(p1,"ds_list_find_value",{toolbar,double(i)});
                consider(v);
                if (includeBar) result.bar.push_back(v>=0 && v<65536 && std::floor(v)==v ? int(v) : -1);
            }
        }
    }
    Free(&list);

    if (includeBar) result.selected=Number(id,kSelected);
    return result;
}
} // namespace coop::couch_tools
