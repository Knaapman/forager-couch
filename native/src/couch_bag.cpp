// All seats read the same native inventory. Only Forager owns and saves
// stacks. Companion records can hold old share counts, never extra items.
#include "couch_items.h"
#include "couch_companion.h"
#include "couch_shares.h"
#ifdef COUCH_FOUR
#include "party_rules.h"
#include "couch_belt.h"
#include "puppet.h"
#endif
#include "couch_buffs.h"
#include "couch_hold.h"
#include "couch.h"
#include "couch_loadout.h"
#include "couch_place.h"
#include "couch_craft.h"
#include "couch_trade.h"
#include "couch_build.h"
#include "couch_land.h"
#include "couch_home.h"
#include "couch_party.h"
#include "gui.h"
#include "log.h"
#include "couch_sample.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <cstring>

namespace coop::couch_items {
namespace {
using namespace yyc;
using Counts = std::map<int,int>;
constexpr int kInventory = 0x5A4;  // 4.1.9 objPlayer.inventory: a ds_grid, [slot,0] item [slot,1] count
constexpr double kGrid = 5;
constexpr int kMaxCount = 1000000000;
constexpr int kColumns=4, kPage=kColumns*2;
#ifdef COUCH_FOUR
constexpr int kHelpPages=6;
#else
constexpr int kHelpPages=4;
#endif
constexpr uint32_t kCount = 0x006AB090;  // ItemCount / RemoveItem calls as in chests.cpp
struct TransferHold {
    unsigned direction=0;
    int item=-1;
    unsigned ticks=0,epoch=0;
};
struct StackView {
    int item=-1,total=0,second=0;
    int host=0,target=0;
    unsigned roster=0;
    bool Matches(int id,int count,shares::Pair pair) const {
        return item==id && total==count && second==pair.guest && host==pair.host &&
            target==pair.seat && roster==party::revision;
    }
    void Show(int id,int count,shares::Pair pair) {
        *this={id,count,pair.guest,pair.host,pair.seat,party::revision};
    }
};
struct Detail {
    int item=-1,total=0,second=0,flash=0;
    int summon=0,summonSlot=-1,summonActor=-1;
    bool summonShown=false,waitingVote=false;
    const char* summonBlock=nullptr; // static reason refreshed on each input step
    ConfirmHold summonClock;
    unsigned summonEpoch=0,roster=0;
    bool food=false,split=false;
    MealEffect effect;
    std::string message;
    std::string readiness;
    std::vector<std::string> lines;
};
struct AidRow {
    int seat=0;
    double hp=0,maxHp=0,energy=0,maxEnergy=0,gainHp=0,gainEnergy=0;
    const char* reason="unavailable";
};
struct AidCard {
    int item=-1,total=0,sender=0,slot=-1,actor=-1,room=-1;
    unsigned epoch=0,roster=0;
    MealEffect effect;
    AidRow rows[3]{};
    int count=0,target=0,shownTarget=0;
    ULONGLONG shownAt=0;
    bool armed=false;
};
struct Pack {
    bool open=false;
    int selected=0, axis=0, hold=0;
    Counts totals;
    int tips=0; // 0 closes the controller guide
    int filter=0; // 0 all, 1 mine, 2 partner
    TransferHold repeat;
    Detail detail;
    StackView view;
    AidCard aid;
};
Pack packs[2];
struct SidePack {
    int player=0,item=-1;
    Counts rows;
    StackView view;
};
SidePack side;
couch_loadout::Panel panels[2];
#ifdef COUCH_FOUR
party::GuestBank guestPacks(packs[1],panels[1],side);
#endif
Pack& PackFor(int owner){return packs[owner==1 ? 0 : 1];}

int Amount(const Counts& counts, int item) {
    const auto it = counts.find(item);
    return it == counts.end() ? 0 : it->second;
}

void SetShare(int id, int value) { shares::Set(party::Seat(),id,value); }

// Read the backpack alone. Items already in vaults remain common crafting stock.
bool Snapshot(CInstance* first, Counts& out) {
    RValue inventory{};
    const int id = int(GetBuiltinReal(first,va::YYVar_id));
    const double grid = GetVar(id,kInventory,&inventory) && IsNumber(inventory) ? ToReal(inventory) : -1;
    Free(&inventory);
    if (!(grid>=0) || !CallReal(first,"ds_exists",{grid,kGrid})) return false;
    const double n = CallReal(first,"ds_grid_width",{grid});
    if (!(n>=1 && n<=512 && n==std::floor(n)) || CallReal(first,"ds_grid_height",{grid})!=2) return false;
    // A partial read must never look like the disappearance of a stack.
    // The runner can leave a zero on the last withdrawal before clearing
    // the slot. Neither a negative quantity nor an overflow is an empty slot.
    Counts next;
    for (int i=0; i<n; ++i) {
        const double item=CallReal(first,"ds_grid_get",{grid,double(i),0});
        if (item==kNoOne || item==-1) continue;
        if (!(item>=0 && item<65536 && item==std::floor(item))) return false;
        const double qty=CallReal(first,"ds_grid_get",{grid,double(i),1});
        if (qty==0) continue;
        if (!(qty>=1 && qty<=kMaxCount && qty==std::floor(qty))) return false;
        int& count=next[int(item)];
        if(count>kMaxCount-int(qty)) return false;
        count+=int(qty);
    }
    out=std::move(next);
    return true;
}

void Clamp(const Counts& available) {
    if(!shares::track) return;
    // Stock consumed by a known guest is already reconciled to that
    // guest. For native or shared spending, cap remaining reservations
    // in stable seat order regardless of who happens to be acting.
    for(int seat=2;seat<=shares::last;++seat) {
        auto& share=shares::Member(seat).items;
        for(auto it=share.begin();it!=share.end();) {
            int cap=Amount(available,it->first);
            for(int prior=2;prior<seat;++prior) cap-=shares::Held(prior,it->first);
            if(it->second<=0 || cap<=0) {
                it=share.erase(it);
                shares::Mark(seat);
            } else {
                if(it->second>cap){it->second=cap;shares::Mark(seat);}
                ++it;
            }
        }
    }
}

double CallItem(CInstance* first, uint32_t fn, int item) {
    RValue param = Real(item), result{};
    result.kind=kUndefined; // An unwritten ItemCount is never a verified zero.
    RValue* args[] = {&param};
    At<ScriptFn>(fn)(first,first,&result,1,args);
    // ToReal maps undefined to zero, which would falsely verify a 1 -> 0
    // payment. RemoveItem and GainXP have no return value we depend on.
    const double amount = IsNumber(result)?ToReal(result):-1.;
    Free(&result);
    return amount;
}

// Only consume an item present in the player's bag. Gain nothing unless the
// game's count (including vaults) actually falls by exactly one.
bool Consume(CInstance* first, std::initializer_list<int> ids,int owner=2) {
    Counts bag;
    if (!first || IsDeactivated(first)) return false;
    const int actor=int(GetBuiltinReal(first,va::YYVar_id));
    auto live=[&]{return actor>0 && FindInstance(actor)==first && !IsDeactivated(first);};
    if(!live() || !Snapshot(first,bag)) return false;
    Clamp(bag);
    for (int id : ids) {
        if (Amount(bag,id)<=0) continue;
        const auto pair=shares::Read(owner,id,Amount(bag,id));
        const int share=pair.guest;
        if(shares::Split() && (owner==1?pair.host:share)<=0) continue;
        const double count = CallItem(first,kCount,id);
        if(!live()) return false;
        const int before=Amount(bag,id);
        if (!(count>=before && count<=kMaxCount && count==std::floor(count))) continue;
        CallItem(first,script::RemoveItem,id);
        if(!live()) return false;
        const double after = CallItem(first,kCount,id);
        if(!live()) return false;
        Log("couch: P%d consume item=%d before=%.0f after=%.0f",party::Owner(owner),id,count,after);
        Counts remaining;
        if(!Snapshot(first,remaining)) return false;
        const int inPack=Amount(remaining,id);
        // ItemCount includes vaults. A valid vault debit pays for the
        // action, but it does not transfer a backpack unit to the host.
        const bool packPaid=inPack==before-1;
        const bool vaultPaid=inPack==before && count>before;
        const bool paid=after==count-1 && (packPaid || vaultPaid);
        if(paid && packPaid && owner==2 && share>0 && Amount(home::Data().items,id)==share)
            SetShare(id,share-1);
        // Cap dormant allocations even with split mode off, before a new
        // pickup can make a previously spent share look valid again.
        Clamp(remaining);
        return paid;
    }
    return false;
}
}  // namespace

namespace {
struct Info {
    std::string name,value;
    int sprite=-1;
    double width=0,height=0;
};
std::map<int,Info> metadata;

int Length(CInstance* first, RValue& array) {
    if ((array.kind & kKindMask)!=kArray) return 0;
    RValue len{};
    CallBuiltin("array_length_1d",first,1,&array,&len);
    const auto value=IsNumber(len)?ToReal(len):0;
    const int size=value>=0 && value<=65536 && std::floor(value)==value?int(value):0;
    Free(&len);
    return size;
}

const Info& Describe(CInstance* first,int item) {
    auto entry=metadata.try_emplace(item);
    auto& result=entry.first->second;
    if (!entry.second) return result;
    result.name="item "+std::to_string(item);
    // Verified against Data.items and ItemGet in Steam build 6160665. Use the
    // running game's own localised labels and icons, never export assets.
    const int data=int(CallReal(first,"instance_find",{2,0}));
    if (data<=0 || item<0) return result;
    RValue items{};
    if (GetVar(data,0x5CC,&items) && item<Length(first,items)) {
        auto row=ArrayElement(&items,item);
        const int fields=Length(first,row);
        if (fields>=2) {
            const auto icon=ArrayElement(&row,0);
            const auto label=ToString(ArrayElement(&row,1));
            if (!label.empty()) {
                result.name=label;
                for (auto& ch : result.name) if (ch=='#' || ch=='\n' || ch=='\r') ch=' ';
            }
            if (IsNumber(icon) && ToReal(icon)>=0 && CallReal(first,"sprite_exists",{ToReal(icon)})) {
                result.sprite=int(ToReal(icon));
                result.width=CallReal(first,"sprite_get_width",{ToReal(icon)});
                result.height=CallReal(first,"sprite_get_height",{ToReal(icon)});
            }
        }
        // DrawInventorySlots gets the base coin value from ItemGet(item,3).
        if(fields>=4) {
            auto value=ArrayElement(&row,3);
            const double n=IsNumber(value)?ToReal(value):-1.;
            if(n>=0. && std::isfinite(n)) {
                RValue formatted{};
                if(CallBuiltin("string",first,1,&value,&formatted)) {
                    const auto amount=ToString(formatted);
                    if(!amount.empty()) result.value="value "+amount+" C";
                }
                Free(&formatted);
            }
        }
    }
    Free(&items);
    return result;
}
}  // namespace

std::string Label(CInstance* first, int item) { return Describe(first,item).name; }
std::string ValueLabel(CInstance* first,int item) { return first?Describe(first,item).value:std::string{}; }

bool Backpack(yyc::CInstance* first,std::map<int,int>& counts) { return first && Snapshot(first,counts); }
void ValidateShares(CInstance* first) {
    Counts live;
    if(first && !IsDeactivated(first) && shares::Any() && Snapshot(first,live)) Clamp(live);
}
// Shared materials stay available to both. Charge the initiating player's
// share first, and only for a net decrease seen in the actual backpack.
// A refunded job, vault payment or cancelled preview leaves shares intact.
void ReconcileSpend(CInstance* first,const Counts& before) {
    if(!first || !shares::Split() || before.empty()) return;
    Counts after;
    if(!Snapshot(first,after)) return;
    Clamp(before);
    for(auto [item,total]:before) {
        const int used=total-Amount(after,item);
        const int held=Amount(home::Data().items,item);
        if(used>0 && held>0) SetShare(item,held-used);
    }
    Clamp(after);
}
void DrawIcon(CInstance* world,int item,double x,double y,double size) {
    const Info& info=Describe(world,item);
    if (info.sprite<0 || info.width<=0 || info.height<=0) return;
    const double scale=size/(std::max)(info.width,info.height);
    gui::SpritePart(info.sprite,0,0,0,info.width,info.height,
        x-info.width*scale*.5,y-info.height*scale*.5,scale,scale);
}

// Eggs (60) are the last resort when the ordinary quick foods run out.
static constexpr std::initializer_list<int> quickFoods={54,55,56,64,69,82,83,60};
bool Eat(CInstance* first) { return Consume(first,quickFoods); }
// In this Steam build UseConsume obtains hearts and energy from fields
// 4 and 5 of the installed item table. Its Gluttony award is based on
// the full boosted energy, before capping at the player's maximum.
namespace {
constexpr int kCalciverous=42,kGluttony=45;
constexpr uint32_t kGainXp=0x00730600;
bool Learned(CInstance* first,int skill) {
    auto* global=GlobalVar(slot::skillUnlocked);
    if(!global || (global->kind & kKindMask)!=kArray) return false;
    auto tree=*global;
    const int size=Length(first,tree);
    if(size<64 || size>512) return false;
    const auto value=ArrayElement(&tree,skill);
    return IsNumber(value) && ToReal(value)==2;
}
}
static bool ReadMeal(CInstance* first,int item,MealEffect* effect,bool fairy=false) {
    if(effect) *effect={};
    if(!first || item<1 || (item>83 && item!=88)) return false;
    // The healing potion and four rare foods have direct restoration
    // fields. Never treat a timed buff or automatic fairy as a meal.
    const bool mineral=(item>=1 && item<=4) || item==16 || (item>=31 && item<=34);
    if(fairy) {
        if(item!=63) return false;
    } else if(mineral) {
        if(!Learned(first,kCalciverous)) return false;
    } else if(!((item>=54 && item<=83 && item!=61 && item!=63) || item==88)) return false;
    const auto data=CallReal(first,"instance_find",{2,0});
    if(!(data>0 && data<2147483647 && std::floor(data)==data)) return false;
    RValue items{};
    MealEffect meal;
    if(GetVar(int(data),0x5CC,&items) && item<Length(first,items)) {
        auto row=ArrayElement(&items,item);
        if(Length(first,row)>5) {
            const auto hp=ArrayElement(&row,4),energy=ArrayElement(&row,5);
            if(IsNumber(hp) && IsNumber(energy)) {
                meal.hearts=ToReal(hp);
                meal.energy=ToReal(energy);
            }
        }
    }
    Free(&items);
    if(!(meal.hearts>=0 && meal.hearts<=20 && meal.energy>=0 && meal.energy<=1000 &&
         (meal.hearts>0 || meal.energy>0))) return false;
    if(effect) {
        meal.mineral=mineral;
        meal.rare=item>=78 && item<=81;
        if(!fairy && item!=88 && Learned(first,kGluttony)) {
            meal.energy+=meal.energy*20./100.;
            meal.xp=int(std::ceil(meal.energy/3.));
        }
        *effect=meal;
    }
    return true;
}
bool Food(CInstance* first,int item,MealEffect* effect) { return ReadMeal(first,item,effect); }

// Automatic rescue is intentionally separate from eating. A fairy won't
// appear as selectable food, receive Gluttony or award any extra XP.
bool TryFairy(CInstance* first) {
    static bool busy=false;
    auto& p=home::Data();
    if(!first || busy || p.hp!=0 || !(p.hpMax>0 && p.energyMax>0)) return false;
    const int actor=int(GetBuiltinReal(first,va::YYVar_id));
    if(actor<=0 || FindInstance(actor)!=first || IsDeactivated(first) ||
       GetBuiltinReal(first,va::YYVar_object_index)!=obj::player) return false;
    if(shares::Split() && Amount(p.items,63)<=0) return false;
    struct Unlock { bool& flag; ~Unlock(){flag=false;} } unlock{busy};
    busy=true;
    MealEffect fairy;
    if(!ReadMeal(first,63,&fairy,true) || !(fairy.hearts>=1) || !Consume(first,{63},2)) return false;
    if(p.hp!=0 || !(p.hpMax>0 && p.energyMax>0)) return false;
    p.hp=(std::min)(p.hpMax,float(fairy.hearts));
    p.energy=(std::min)(p.energyMax,p.energy+float(fairy.energy));
    home::Dirty();
    return true;
}
namespace {
void MealXp(CInstance* first,const MealEffect& meal) {
    if(meal.xp>0) CallItem(first,kGainXp,meal.xp); // normal team pace and bonuses
}
// Quick meals use a short list. Never eat a mineral, a gem
// or a prepared meal automatically. Skip food that cannot help right now.
bool PayForMeal(CInstance* first,int owner,int chosen,double missingHp,double missingEnergy,MealEffect& meal) {
    Counts stock;
    if(!first || !Snapshot(first,stock)) return false;
    Clamp(stock);
    auto tryOne=[&](int item) {
        const int count=Amount(stock,item);
        const auto pair=shares::Read(owner,item,count);
        if(count<=0 || (shares::Split() && (owner==1?pair.host:pair.guest)<=0)) return false;
        if(!Food(first,item,&meal)) return false;
        return (meal.hearts>0 && missingHp>0) || (meal.energy>0 && missingEnergy>0);
    };
    auto spend=[&](int item){
        // RemoveItem can enter other scripts. A replacement character must
        // never inherit the effect of an earlier player's selected meal.
        const auto roster=party::revision;
        const int recipient=party::Owner(owner);
        if(!Consume(first,{item},owner)) return false;
        if(roster!=party::revision || recipient!=party::Owner(owner)) return false;
#ifdef COUCH_FOUR
        if(party::Down(recipient)) return false;
#endif
        return true;
    };
    if(chosen>=0) return tryOne(chosen) && spend(chosen);
#ifdef COUCH_FOUR
    // Only an explicit favorite makes a Healing Potion eligible for Down.
    // A drink can never be spent to restore energy alone. The fallback
    // remains ordinary quick food if no chosen stack can help this seat.
    for(int id:belt::Favorites(party::Owner(owner))){
        if(!id) break;
        if(belt::Quick(id) && tryOne(id) && (id!=88 || (missingHp>0 && meal.hearts>0)))
            return spend(id);
    }
#endif
    // At low health, a berry for a fraction of missing energy should
    // not hide a heart-restoring meal in the same player's share.
    if(missingHp>0) {
        for(int id:{82,83,69}) if(tryOne(id) && meal.hearts>0) return spend(id);
    }
    for(int id:quickFoods) if(tryOne(id)) return spend(id);
    return false;
}
}
static const char* EatSelected(CInstance* first,int chosen) {
    auto& p=home::Data();
    if(p.hp<=0) return "down";
    if(p.energy>=p.energyMax && p.hp>=p.hpMax) return "already full";
    MealEffect meal;
    if(!PayForMeal(first,2,chosen,p.hpMax-p.hp,p.energyMax-p.energy,meal)) {
        if(chosen<0 && p.energy>=p.energyMax) return "energy full   need healing food";
        return chosen<0?"try food in supplies":shares::track?"check share or vitals":"check food or vitals";
    }
    // A native payment callback can knock out the guest. Only the
    // dedicated rescue path may restore a player who has fallen.
    if(!(p.hp>0 && p.hpMax>0 && p.energyMax>0)) return "check p2";
    p.energy=(std::min)(p.energyMax,p.energy+float(meal.energy));
    p.hp=(std::min)(p.hpMax,p.hp+float(meal.hearts));
    home::Dirty();
    balance::meter.Meal(party::Seat());
    MealXp(first,meal);
    return "ate food";
}
const char* Meal(CInstance* first) {return EatSelected(first,-1);}
namespace {
// The host remains the only owner of the vanilla player stats. If the
// named YYC helpers are absent, use the same validated energy fields
// as the supported build's ItemCanBeConsumed and UseConsume scripts.
constexpr int kEnergy=0x1DF,kEnergyMax=0x1E2;
struct HostStats {
    int id=-1;
    double hp=0,maxHp=0,energy=0,maxEnergy=0;
    bool hasEnergy=false,direct=false;
};
bool ReadEnergy(CInstance* first,int id,const char* key,double& value) {
    RValue args[]={Real(id),String(key)},r{};
    bool ok=CallBuiltin("variable_instance_exists",first,2,args,&r) && ToReal(r)==1;
    Free(&r);
    if(ok) {
        ok=CallBuiltin("variable_instance_get",first,2,args,&r) && IsNumber(r);
        if(ok) value=ToReal(r);
        Free(&r);
    }
    Free(&args[1]);
    return ok;
}
bool ReadStats(CInstance* first,HostStats& stats) {
    if(!first || couch::P1Down()) return false;
    stats.id=int(GetBuiltinReal(first,va::YYVar_id));
    if(stats.id<=0 || FindInstance(stats.id)!=first) return false;
    RValue hp{},maxHp{};
    const bool ok=GetVar(stats.id,slot::hp,&hp) && IsNumber(hp) &&
                  GetVar(stats.id,0x576,&maxHp) && IsNumber(maxHp);
    if(ok) {stats.hp=ToReal(hp);stats.maxHp=ToReal(maxHp);}
    Free(&hp);Free(&maxHp);
    if(!ok || !(stats.hp>0 && stats.hp<=stats.maxHp && stats.maxHp<=10000)) return false;
    stats.hasEnergy=BuiltinAddress("variable_instance_set") &&
        ReadEnergy(first,stats.id,"energy",stats.energy) &&
        ReadEnergy(first,stats.id,"energyMax",stats.maxEnergy) &&
        stats.energy>=0 && stats.energy<=stats.maxEnergy && stats.maxEnergy>=10 && stats.maxEnergy<=100000;
    if(!stats.hasEnergy) {
        RValue energy{},limit{};
        if(GetVar(stats.id,kEnergy,&energy) && IsNumber(energy) &&
           GetVar(stats.id,kEnergyMax,&limit) && IsNumber(limit)) {
            stats.energy=ToReal(energy);
            stats.maxEnergy=ToReal(limit);
            stats.direct=stats.hasEnergy=stats.energy>=0 && stats.energy<=stats.maxEnergy &&
                stats.maxEnergy>=10 && stats.maxEnergy<=100000;
        }
        Free(&energy);Free(&limit);
    }
    return true;
}
}
std::string HostVitals(CInstance* first) {
    HostStats s;
    if(!ReadStats(first,s)) return "p1 unavailable";
    if(!s.hasEnergy) return "p1 hearts "+std::to_string(int(std::ceil(s.hp)))+" / "+std::to_string(int(s.maxHp));
    return "p1 energy "+std::to_string(int(s.energy))+" / "+std::to_string(int(s.maxEnergy));
}
const char* HostMeal(CInstance* first,int chosen) {
    HostStats s;
    if(!ReadStats(first,s)) return "p1 unavailable";
    if(s.hp>=s.maxHp && !s.hasEnergy) return "full hearts";
    if(s.hp>=s.maxHp && s.energy>=s.maxEnergy) return "already full";
    MealEffect meal;
    if(!PayForMeal(first,1,chosen,s.maxHp-s.hp,s.hasEnergy?s.maxEnergy-s.energy:0.,meal)) {
        if(chosen<0 && s.hasEnergy && s.energy>=s.maxEnergy) return "energy full   need healing food";
        return chosen<0?"try food in supplies":shares::track?"check share or vitals":"check food or vitals";
    }
    // Reread after the native item call. Never write into a replaced actor.
    HostStats now;
    if(FindInstance(s.id)!=first || !ReadStats(first,now)) return "check p1";
    if(meal.hearts>0 && now.hp<now.maxHp) {
        auto value=Real((std::min)(now.maxHp,now.hp+meal.hearts));
        SetVar(now.id,slot::hp,&value);
    }
    if(meal.energy>0 && now.hasEnergy && now.energy<now.maxEnergy) {
        auto value=Real((std::min)(now.maxEnergy,now.energy+meal.energy));
        if(now.direct) SetVar(now.id,kEnergy,&value);
        else {
            RValue args[]={Real(now.id),String("energy"),value},r{};
            CallBuiltin("variable_instance_set",first,3,args,&r);
            Free(&r);Free(&args[1]);
        }
    }
    balance::meter.Meal(1);
    MealXp(first,meal);
    return now.hasEnergy?"ate food":"healed";
}
const char* SupplyAction(CInstance* first,int owner,int item,int total,int second,unsigned action) {
    Counts bag;
    if(!first || (owner!=1 && owner!=2) || total<1 || (item!=84 && !Food(first,item)) ||
       !Snapshot(first,bag) || Amount(bag,item)!=total || !shares::Valid(item,total)) return "stock changed";
    const auto pair=shares::Read(owner,item,total);
    if constexpr(shares::track) {
        if(pair.Second(owner,total)!=second) return "stock changed";
    }
    if(action==couch_input::kLT || action==XINPUT_GAMEPAD_A)
        return item==84?"arrows for the bow":owner==1?HostMeal(first,item):EatSelected(first,item);
    if(!shares::Split()) return "one shared bag";
    if(action==couch_input::kRT) {
        const int pool=pair.Pool();
        shares::Set(pair.seat,item,pool/2+((pool%2) && pair.guest>pool/2));
        return "split evenly";
    }
    if(action!=XINPUT_GAMEPAD_X) return "choose one action";
    if(owner==1?second==total:second==0) return "none to give";
    shares::Set(pair.seat,item,pair.guest+(owner==1?1:-1));
    home::Notify("p"+std::to_string(party::Owner(owner))+" sent "+Label(first,item),owner==1?pair.seat:1);
    return owner==2?"sent to p1":pair.seat==3?"sent to p3":pair.seat==4?"sent to p4":"sent to p2";
}
#ifdef COUCH_FOUR
namespace {
// A selection never reserves a stack. Actions always read the live party
// and real backpack again, including when another panel ran this frame.
bool AidItem(int id) {
    return id==88 || (id>=54 && id<=77 && id!=61 && id!=63) || id==82 || id==83;
}
bool AidEffect(CInstance* first,int item,MealEffect& effect) {
    return AidItem(item) && Food(first,item,&effect) && !effect.ConfirmTwice() &&
        (item!=88 || effect.hearts>0);
}
bool AidAvatar(CInstance* first,int seat) {
    if(seat==1) return true;
    // A seat can be bound before its GameMaker actor has been created.
    auto* avatar=puppet::Instance(net::PeerId(seat-1));
    return avatar && !IsDeactivated(avatar) && avatar!=first &&
        GetBuiltinReal(avatar,va::YYVar_object_index)==obj::player &&
        GetBuiltinReal(avatar,va::YYVar_room)==GetBuiltinReal(first,va::YYVar_room);
}
bool AidWorld(CInstance* first,int sender,bool boss) {
    if(!first || !couch::Active() || IsDeactivated(first) || !party::Joined(sender) ||
       !(party::game.online&party::Bit(sender)) || party::Fighting()!=boss ||
       party::Voting() || party::Fallen() || party::game.failed || home::nativeOverlayHidden ||
       couch::P1Down() || (sender!=1 && !(home::Data(sender).hp>0))) return false;
    const int room=int(GetBuiltinReal(first,va::YYVar_room));
    return couch::IsPartyRoom(room) && AidAvatar(first,sender) &&
        FindInstance(int(GetBuiltinReal(first,va::YYVar_id)))==first &&
        !CallReal(first,"instance_exists",{287.}) && !CallReal(first,"instance_exists",{324.});
}
AidRow Recipient(CInstance* first,int seat,int item,const MealEffect& effect) {
    AidRow r{};
    r.seat=seat;
    if(!party::Joined(seat) || !(party::game.online&party::Bit(seat)) || !AidAvatar(first,seat)) return r;
    if(party::Down(seat)) {r.reason="revive first";return r;}
    if(seat==1) {
        HostStats stats;
        if(!ReadStats(first,stats)) return r;
        r.hp=stats.hp;r.maxHp=stats.maxHp;
        if(stats.hasEnergy) {r.energy=stats.energy;r.maxEnergy=stats.maxEnergy;}
    } else {
        const auto& p=home::Data(seat);
        r.hp=p.hp;r.maxHp=p.hpMax;r.energy=p.energy;r.maxEnergy=p.energyMax;
    }
    if(!(r.hp>0 && r.hp<=r.maxHp && r.maxHp<=10000 &&
         r.energy>=0 && r.energy<=r.maxEnergy && r.maxEnergy<=100000)) return AidRow{seat};
    r.gainHp=(std::min)(effect.hearts,r.maxHp-r.hp);
    r.gainEnergy=(std::min)(effect.energy,r.maxEnergy-r.energy);
    if(item==88 && r.gainHp<=0) {r.reason="full hearts";r.gainEnergy=0;}
    else if(r.gainHp<=0 && r.gainEnergy<=0) r.reason=effect.hearts==0?"energy full":"already full";
    else r.reason=nullptr;
    return r;
}
bool AidUse(CInstance* first,int sender,int target,int item,int total,bool boss) {
    static bool busy=false;
    if(busy || sender==target || !party::Valid(target) || !AidWorld(first,sender,boss)) return false;
    struct Busy {bool& flag; ~Busy(){flag=false;}} guard{busy};
    busy=true;
    party::Scope donor(sender);
    const int lane=party::Lane(sender);
    MealEffect effect;
    if(total<=0){home::Notify(item==88?"no healing potion":"stock changed",lane);return false;}
    if(!AidEffect(first,item,effect)) return false;
    const auto row=Recipient(first,target,item,effect);
    if(row.reason){home::Notify(row.reason,lane);return false;}
    // Work on scalars across the guest scope switch. Panel and picker state
    // are swapped back before any reference to the sender's UI is used.
    const char* result=nullptr;
    {
        party::Scope recipient(target);
        result=SupplyAction(first,party::Lane(target),item,total,0,couch_input::kLT);
    }
    if(!result || (std::strcmp(result,"ate food") && std::strcmp(result,"healed"))){
        home::Notify("check stock or vitals",lane);
        return false;
    }
    Log("couch: assist P%d -> P%d item=%d",sender,target,item);
    const auto helped=row.gainHp>0?"healed":"fed";
    home::Notify(std::string(helped)+" player "+std::to_string(target),lane);
    {
        party::Scope recipient(target);
        home::Notify("player "+std::to_string(sender)+" "+helped+" you",target);
    }
    return true;
}
bool AidStart(CInstance* first,int owner,const couch_input::Pad& pad,Pack& pack) {
    const auto& tools=panels[owner-1];
    if(!pack.open || pack.tips || (tools.open && !tools.supplies.open) ||
       !pad.connected || pad.pressed!=XINPUT_GAMEPAD_X || pad.down!=pad.pressed ||
       std::abs(pad.x)>.35f || std::abs(pad.y)>.35f) return false;
    int item=pack.view.item,total=pack.view.total;
    if(tools.supplies.open) {
        const auto& ui=tools.supplies;
        if(ui.pos<0 || ui.pos>=int(ui.rows.size())) return false;
        item=ui.rows[ui.pos].item;total=ui.rows[ui.pos].total;
    } else if(pack.detail.item>=0) {
        item=pack.detail.item;total=pack.detail.total;
    }
    const int sender=party::Owner(owner);
    if(!AidItem(item) || !AidWorld(first,sender,false) || party::Count()<2) return false;
    auto& a=pack.aid;
    a={};
    if(!AidEffect(first,item,a.effect)) return false;
    a.sender=sender;a.item=item;a.total=total;a.slot=pad.slot;
    a.actor=int(GetBuiltinReal(first,va::YYVar_id));
    a.room=int(GetBuiltinReal(first,va::YYVar_room));
    a.epoch=couch_input::FocusEpoch();a.roster=party::revision;
    pack.repeat={};pack.hold=pack.axis=0;
    return true;
}
void AidStep(CInstance* first,int owner,const couch_input::Pad& pad,Pack& pack) {
    auto& a=pack.aid;
    if(pad.pressed&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_Y)) {a={};return;}
    if(!pad.connected || pad.slot!=a.slot || party::Owner(owner)!=a.sender ||
       a.roster!=party::revision || a.epoch!=couch_input::FocusEpoch() ||
       !AidWorld(first,a.sender,false) || GetBuiltinReal(first,va::YYVar_id)!=a.actor ||
       GetBuiltinReal(first,va::YYVar_room)!=a.room){a={};return;}
    Counts live;
    MealEffect now;
    if(!Snapshot(first,live) || Amount(live,a.item)!=a.total || !AidEffect(first,a.item,now) ||
       a.effect.hearts!=now.hearts || a.effect.energy!=now.energy || a.effect.xp!=now.xp) {
        a={};home::Notify("stock changed",owner);return;
    }
    a.count=0;
    for(int seat=1;seat<=4;++seat) if(seat!=a.sender && party::Joined(seat)) {
        auto& row=a.rows[a.count++];
        row=Recipient(first,seat,a.item,a.effect);
        // Prefer a useful initial selection. Never redirect a later A if
        // this player fills up, disconnects or changes state.
        if(!a.target && !row.reason) a.target=seat;
    }
    if(!a.count){a={};return;}
    if(!a.target) a.target=a.rows[0].seat;
    int pos=0;
    for(int i=1;i<a.count;++i) if(a.rows[i].seat==a.target) pos=i;
    const bool shown=a.shownAt && GetTickCount64()-a.shownAt<=250 && a.shownTarget==a.target;
    a.shownAt=0;
    if(!pad.down && std::abs(pad.y)<.35f && std::abs(pad.x)<.35f) a.armed=true;
    if(!a.armed) return;
    const int stick=pad.y>.6f?1:pad.y<-.6f?-1:0;
    const int move=pad.pressed==XINPUT_GAMEPAD_DPAD_DOWN?1:
        pad.pressed==XINPUT_GAMEPAD_DPAD_UP?-1:!pad.down?stick:0;
    if(move){
        a.target=a.rows[(pos+move+a.count)%a.count].seat;
        a.armed=false;return;
    }
    if(pad.pressed!=XINPUT_GAMEPAD_A || pad.down!=pad.pressed ||
       std::abs(pad.x)>.35f || std::abs(pad.y)>.35f) return;
    a.armed=false;
    if(!shown || a.rows[pos].reason) return;
    const int actor=a.actor;
    AidUse(first,a.sender,a.target,a.item,a.total,false);
    a={};
    if(!pack.open || FindInstance(actor)!=first || IsDeactivated(first)) CloseBag(owner);
}
}
bool BeltAvailable(CInstance* first,int item){
    Counts bag;
    MealEffect effect;
    return first && belt::Quick(item) && Snapshot(first,bag) && Amount(bag,item)>0 &&
           AidEffect(first,item,effect);
}
const char* BeltMeal(CInstance* first,int item){
    const int seat=party::Seat();
    if(belt::Active(seat)!=item || !belt::Quick(item) || !AidWorld(first,seat,party::Fighting()) ||
       couch_input::SharedMenu() || NativeUI(first) || !belt::Pinned(couch_tools::Read(first,true),item) ||
       !BeltAvailable(first,item)) return "item unavailable";
    if(item==88 && home::Data().hp>=home::Data().hpMax) return "full hearts";
    const auto result=EatSelected(first,item);
    return item==88 && !std::strcmp(result,"ate food")?"used healing potion":result;
}
bool GivePotion(CInstance* first,int sender,int target) {
    const bool boss=party::Fighting();
    if(!AidWorld(first,sender,boss) || home::SettingsOpen() ||
       couch_input::SharedMenu() || NativeUI(first)) return false;
    Counts stock;
    if(!Snapshot(first,stock)) return false;
    return AidUse(first,sender,target,88,Amount(stock,88),boss);
}

// The phone supplies an item identity and a reviewed count, never an effect,
// seat transfer or quantity to spend. Keep specials and double-confirmation
// actions on their native paths, even when a client asks for them directly.
int PhoneUseKind(CInstance* first,int item) {
    MealEffect effect;
    return AidEffect(first,item,effect)?(item==88?2:1):0;
}
std::string PhoneUse(CInstance* first,int seat,int item,int expectedCount) {
    if(!party::Valid(seat) || !AidWorld(first,seat,false) || home::SettingsOpen() ||
       couch_input::SharedMenu() || NativeUI(first)) return "Continue on TV.";
    const unsigned roster=party::revision;
    party::Scope scope(seat);
    const int lane=party::Lane(seat);
    if(PackFor(lane).aid.item>=0 || couch_trade::Active(lane) || couch_place::Active(lane))
        return "Finish the current action on TV.";
    MealEffect effect;
    if(!AidEffect(first,item,effect)) return "Use this item on TV.";
    const auto row=Recipient(first,seat,item,effect);
    if(row.reason) return row.reason;
    Counts counts;
    if(expectedCount<1 || !Snapshot(first,counts) || Amount(counts,item)!=expectedCount)
        return "That stack changed. Check the backpack.";
    if(roster!=party::revision || !AidWorld(first,seat,false)) return "Player changed. Check the TV.";
    // Both paths reread current vitals, apply the running game's food effect,
    // and charge one serving through the existing guarded RemoveItem call.
    const char* result=seat==1?HostMeal(first,item):EatSelected(first,item);
    if(result && (!std::strcmp(result,"ate food") || !std::strcmp(result,"healed"))) return {};
    return "Check the backpack and your health on TV.";
}
#endif
bool ConsumeArrow(CInstance* first) { return Consume(first,{84}); }

void Pickup(CInstance* drop, CInstance* owner, EventFn collect) {
    Counts before,after;
    const int actor=owner?int(GetBuiltinReal(owner,va::YYVar_id)):-1;
    const bool track = shares::Split() && actor>0 && Snapshot(owner,before);
    collect(drop,owner);
    if (!track || FindInstance(actor)!=owner || IsDeactivated(owner) || !Snapshot(owner,after)) return;
    Clamp(before);
    for (const auto& entry : after) {
        const int delta = entry.second - Amount(before,entry.first);
        if (delta<=0) continue;
        SetShare(entry.first,Amount(home::Data().items,entry.first)+delta);
        Log("couch: bag P%d gained item=%d amount=%d",party::Seat(),entry.first,delta);
        home::Notify("+"+std::to_string(delta)+" "+Label(owner,entry.first));
    }
}

bool BagOpen(int owner) { return PackFor(owner).open || couch_craft::Active(owner) || couch_trade::Active(owner) || couch_build::Active(owner) || couch_place::Active(owner); }
#ifdef COUCH_INPUT_TEST
std::string LabPack(int owner) {
    const auto& ui=PackFor(owner);
    if(ui.aid.item>=0) return "aid"+std::to_string(ui.aid.target);
    if(SideOpen(owner)) return "side";
    if(couch_land::Active(owner)) return "land";
    if(couch_place::Active(owner)) return "place";
    if(couch_build::Active(owner)) return "build"+std::to_string(couch_build::Selected(owner));
    if(!ui.open) return "closed";
    if(panels[owner-1].quests.open) return "requests";
    if(panels[owner-1].supplies.open) return "supplies";
    if(panels[owner-1].skills.open) return "skills"+std::to_string(panels[owner-1].skills.skill);
    if(panels[owner-1].feats.open) return "feats"+std::to_string(panels[owner-1].feats.selection);
    if(panels[owner-1].gear.open) return "gear"+std::to_string(panels[owner-1].gear.selection);
    if(panels[owner-1].open) return "tools";
    return std::string(ui.tips?"help":"bag")+std::to_string(ui.selected);
}
#endif
void CloseBag(int owner) {
    couch_craft::Close(owner);
    couch_trade::Close(owner);
    couch_land::Close(owner);
    couch_build::Close(owner);
    couch_place::Close(owner);
    PackFor(owner)={};
    panels[owner-1]={};
    if(!BagOpen(1) && !BagOpen(2)) metadata.clear();
}
namespace {
// Read the installed localization once, never copy game text into the mod.
std::string LocalText() {
    wchar_t exe[4096]{};
    const DWORD n=GetModuleFileNameW(nullptr,exe,4096);
    if(!n || n>=4096) return {};
    const auto path=std::filesystem::path(exe).parent_path()/L"local"/L"english.json";
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    const std::streamoff size=input.tellg();
    if(size<1 || size>1024*1024) return {};
    std::string bytes(size_t(size),'\0');
    input.seekg(0);
    if(!input.read(bytes.data(),std::streamsize(size))) return {};
    return bytes;
}
std::vector<std::string> ItemLines(const std::string& data,int id,bool gear=false) {
    const auto suffix=std::to_string(id);
    auto desc=gear?couch_skills::Field(data,"gearDesc"+suffix):std::string{};
    if(desc.empty()) desc=couch_skills::Field(data,"itemDescription"+suffix);
    std::vector<std::string> lines;
    for(size_t start=0;start<desc.size();) {
        start=desc.find_first_not_of(" *#",start);
        if(start==std::string::npos) break;
        const auto boundary=desc.find_first_of("*#",start);
        size_t end=boundary==std::string::npos?desc.size():boundary;
        if(end-start>30) {
            end=desc.rfind(' ',start+30);
            if(end==std::string::npos || end<=start) end=start+30;
        }
        lines.push_back(desc.substr(start,end-start));
        start=end;
    }
    return lines;
}
constexpr int kSummonSteps=75;
const char* CanSummon(CInstance* first,int owner,int total,int second,bool split) {
    if(!couch::Active() || couch::P1Down()) return "revive your partner";
    if(party::Extended()) {
        for(int seat=2;seat<=shares::last;++seat)
            if(party::Joined(seat) && shares::Member(seat).hp<=0) return "revive your partner";
    } else if(home::Data().hp<=0) return "revive your partner";
    if(GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) return "overworld only";
    if(total<1 || second<0 || second>total) return "stock changed";
    if(split && (owner==1?total-second:second)<1) return "in partner pack";
    // Slime King and Toxic Guardian don't inherit from parBoss.
    for(int obj:{24,27,45})
        if(CallReal(first,"instance_exists",{double(obj)})) return "boss already here";
    if(CallReal(first,"instance_exists",{287.}) || CallReal(first,"instance_exists",{324.}))
        return "wait for travel";
    return nullptr;
}
// Both sigil cards compete for one encounter, even when they use
// different stacks. The native boss may only be observable next frame.
void CancelCompetingSummon(int owner) {
    const int initiator=party::Owner(owner);
    for(int seat=1;seat<=shares::last;++seat) {
        if(seat==initiator || (seat>2 && !party::Joined(seat))) continue;
        party::Scope scope(seat);
        const int other=party::Lane(seat);
        auto& d=PackFor(other).detail;
        if(!d.summon || !BossSigil(d.item)) continue;
        d.summon=0;
        home::CancelDecision(other);
        d.message="summon interrupted";
        d.flash=75;
    }
}
void Summon(CInstance* first,int owner,int item,int total,int second,bool split) {
    // UseItem checks and debits the real inventory, fires the native
    // events and chooses the spawn relative to P1. Call exactly once.
    const int id=int(GetBuiltinReal(first,va::YYVar_id));
    RValue arg=Real(item),out{};
    RValue* args[]={&arg};
#ifdef COUCH_FOUR
    shares::authorizedSigil=item;
#endif
    At<ScriptFn>(0x006B9160)(first,first,&out,1,args);
#ifdef COUCH_FOUR
    shares::authorizedSigil=-1;
#endif
    const bool used=IsNumber(out) && ToReal(out)==1.;
    Free(&out);
    Counts after;
    if(FindInstance(id)!=first || !couch::Active()) return;
    if(!Snapshot(first,after)) {
        CancelCompetingSummon(owner);
        return;
    }
    const int now=Amount(after,item);
    const bool spent=now==total-1;
    if(used || spent) CancelCompetingSummon(owner);
    if(spent && split && owner==2 && Amount(home::Data().items,item)==second)
        SetShare(item,second-1);
    Clamp(after);
    Log("couch: P%d sigil %d count %d -> %d native %d",party::Owner(owner),item,total,now,int(used));
    if(used || spent) CloseBag(owner);
    home::Notify(used && spent?"boss summoned":used || spent?"check sigil stock":"cannot summon here",owner);
}
void DetailStep(CInstance* first,int owner,Pack& pack,const couch_input::Pad& pad) {
    auto& d=pack.detail;
    const bool opening=d.item<0;
    const unsigned press=pad.pressed;
    const int n=int(pack.totals.size());
    pack.repeat={};
    pack.hold=pack.axis=0;
    if(!opening && (press==XINPUT_GAMEPAD_LEFT_SHOULDER || press==XINPUT_GAMEPAD_RIGHT_SHOULDER))
        pack.selected=(pack.selected+n+(press==XINPUT_GAMEPAD_LEFT_SHOULDER?-1:1))%n;
    auto it=std::next(pack.totals.begin(),pack.selected);
    const int item=it->first,total=it->second;
    const int second=shares::Read(owner,item,total).Second(owner,total);
    const bool split=shares::Split();
    const bool browsing=d.item!=item;
    if(browsing) {
        d={};
        d.item=item;
        d.lines=DescriptionLines(item);
    }
    if(d.flash) --d.flash;
    if(BossSigil(item)) {
        const bool changed=d.total!=total || d.second!=second || d.split!=split || d.roster!=party::revision;
        d.total=total;d.second=second;d.split=split;d.roster=party::revision;
        const bool start=press==XINPUT_GAMEPAD_A;
        // The partner warning and the actor's current card are separate
        // draw receipts. Consume the actor's receipt once per input step.
        const bool visible=d.summonShown && !home::nativeOverlayHidden;
        d.summonShown=false;
        const int actor=int(GetBuiltinReal(first,va::YYVar_id));
        const bool valid=actor>0 && FindInstance(actor)==first && !IsDeactivated(first);
#ifdef COUCH_FOUR
        // Use the reader's actual vitals and this same frame's pack
        // snapshot. A potion owned by the party is not a reservation.
        double hp=0,limit=0;
        if(owner==1){
            HostStats host;
            if(valid && ReadStats(first,host)){hp=host.hp;limit=host.maxHp;}
        } else {
            hp=home::Data().hp;
            limit=home::Data().hpMax;
        }
        auto hearts=[](double n){
            const int tenths=int(std::round(n*10));
            return std::to_string(tenths/10)+(tenths%10?"."+std::to_string(tenths%10):"");
        };
        d.readiness=hp>0 && limit>=hp && limit<=10000?
            "hp "+hearts(hp)+"/"+hearts(limit):"hp ?";
        d.readiness+="   healing x"+std::to_string(Amount(pack.totals,88));
#endif
        // Keep the idle card in sync too. A partner can start a fight while
        // this player is reading the card, without touching this controller.
        d.summonBlock=valid?CanSummon(first,owner,total,second,split):"wait for travel";
        const bool moving=(std::max)({std::abs(pad.x),std::abs(pad.y),
                                      std::abs(pad.rx),std::abs(pad.ry)})>.45f;
        if(browsing || !pad.connected || moving || pad.down!=XINPUT_GAMEPAD_A ||
           (press && !start) || (home::requireDecisionDraw && !visible) ||
           !valid ||
           (!start && (d.summonEpoch!=couch_input::FocusEpoch() ||
                       d.summonSlot!=pad.slot || d.summonActor!=actor))) {
            if(d.summon) home::CancelDecision(owner);
            d.summon=0;
            return;
        }
        if(!start && !d.summon) return;
        if(start) {
            d.waitingVote=false;
            d.summonEpoch=couch_input::FocusEpoch();
            d.summonSlot=pad.slot;
            d.summonActor=actor;
        }
        const char* stop=changed?"stock changed":d.summonBlock;
        if(stop) {
            d.summon=0;d.message=stop;d.flash=75;
            return;
        }
        d.flash=0;
        if(start) d.summon=0;
        const int before=d.summon;
        d.summon=d.summonClock.Step(before,kSummonSteps);
#ifdef COUCH_FOUR
        if(d.summon>=kSummonSteps && party::Extended()){
            // A cancellation or expiry ends this hold. Another caller's
            // vote cannot be adopted by a previously held button.
            const int seat=party::Owner(owner);
            if((d.waitingVote && !party::Voting()) ||
               (party::Voting() && (party::Caller()!=seat || party::game.vote.item!=item))){
                home::CancelDecision(owner);
                d.summon=0;
                d.message="summon interrupted";
                d.flash=75;
                return;
            }
            if(!party::Ready(owner,item)){
                d.waitingVote=true;
                d.summon=kSummonSteps-1;
            }
        }
#endif
        if(!home::Decision(owner,"summoning boss",d.summon,kSummonSteps,before)) {
            d.summon=0;
            return;
        }
        if(d.summon>=kSummonSteps) {
            d.summon=0;
            Summon(first,owner,item,total,second,split);
        }
        return;
    }
    MealEffect effect;
    const bool food=Food(first,item,&effect);
#ifdef COUCH_FOUR
    if(!browsing && pad.connected && press==couch_input::kRT && pad.down==press &&
       std::abs(pad.x)<.35f && std::abs(pad.y)<.35f && !home::nativeOverlayHidden &&
       belt::Quick(item) && food && !effect.ConfirmTwice()){
        d.flash=75;
        d.message=pack.view.Matches(item,total,shares::Read(owner,item,total))?
            favorites::Toggle(party::Owner(owner),item):"stock changed";
    }
#endif
    if(!browsing && pad.connected && press==couch_input::kLT && pad.down==couch_input::kLT) {
        // Inspecting a mineral must never bypass the two-step Supplies
        // confirmation. A changed share also invalidates an old preview.
        const auto mine=[owner](int count,int guest){return owner==1?count-guest:guest;};
        const bool partnerAte=shares::MealDelta(d.total,total) && (!split ||
            (mine(total,second)>0 && mine(total,second)==mine(d.total,d.second)));
        d.flash=75;
        if(d.split!=split || (!partnerAte && (d.total!=total || d.second!=second)) ||
           food!=d.food || effect.energy!=d.effect.energy || effect.hearts!=d.effect.hearts ||
           effect.xp!=d.effect.xp || effect.mineral!=d.effect.mineral) d.message="stock changed";
        else if(couch_buffs::TimedPotion(item))
            d.message=owner==1?"use full inventory":split?"give timed potions to p1":"timed potions need p1";
        else if(!food) d.message="not a meal";
        else if(effect.mineral) d.message="use supplies for minerals";
        else if(effect.rare) d.message="use supplies for rare food";
        else {
            const int actor=int(GetBuiltinReal(first,va::YYVar_id));
            const auto* message=SupplyAction(first,owner,item,total,second,couch_input::kLT);
            if(!pack.open || FindInstance(actor)!=first || IsDeactivated(first)) {CloseBag(owner);return;}
            d.message=message;
            if(d.message=="ate food" || d.message=="healed") {
                Counts after;
                if(!Snapshot(first,after)) {CloseBag(owner);return;}
                const int left=Amount(after,item);
                const auto pair=shares::Read(owner,item,left);
                const bool showGuest=(owner==2)==(pack.filter==1);
                if(!left || (pack.filter && !(showGuest?pair.guest:pair.host))) {
                    pack.totals.erase(it);
                    pack.selected=(std::min)(pack.selected,(std::max)(0,n-2));
                    home::Notify(d.message,owner);
                    d={};
                    return;
                }
                it->second=left;
            }
        }
    }
    d.total=it->second;
    d.second=shares::Read(owner,item,d.total).Second(owner,d.total);
    d.split=split;
    d.effect=effect;
    d.food=food;
}
}
std::vector<std::string> DescriptionLines(int item,bool gear) {
    static const auto data=LocalText();
    return ItemLines(data,item,gear);
}
static bool UpdateBag(CInstance* first, const couch_input::Pad& pad, unsigned frames,int owner) {
    auto& [open,selected,bagAxis,bagHold,totals,tips,filter,repeat,detail,view,aid]=PackFor(owner);
    const auto pressed = pad.pressed;
    constexpr unsigned horizontal=XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT;
#ifdef COUCH_FOUR
    auto& pack=PackFor(owner);
    if(aid.item>=0 || AidStart(first,owner,pad,pack)) {
        AidStep(first,owner,pad,pack);
        // Consume the entire edge, even if stock vanished or B closed the
        // picker. Refresh its parent without forwarding A to self-use.
        if(open && aid.item<0) UpdateBag(first,{},frames,owner);
        return true;
    }
#endif
    if(pressed || pad.down!=repeat.direction || tips || !pad.connected) repeat={};
    const bool opening = !open && (pressed & (XINPUT_GAMEPAD_DPAD_UP | (owner==1?XINPUT_GAMEPAD_B:0)));
    if (!opening && !open) {
        if (owner==2 && frames%30==1 && shares::Any() && Snapshot(first,totals)) Clamp(totals);
        return false;
    }
    auto& tools=panels[owner-1];
    if(tools.skills.open && tools.skills.shortcut && (pressed & XINPUT_GAMEPAD_B)) {
        CloseBag(owner);
        return true;
    }
    if(detail.item>=0 && (pressed & (XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_START))) {
        detail={};bagAxis=bagHold=0;repeat={};
        return true;
    }
    const bool child=tools.quests.open || tools.supplies.open || tools.skills.open || tools.gear.open ||
        tools.feats.open
#ifdef COUCH_FOUR
        || tools.favorites.open || tools.preferences.open
#endif
        ;
    if(tools.open && !child && (pressed & (XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_LEFT_THUMB))) {
        tools={};
        bagAxis=bagHold=0;
        return true;
    }
    if (!opening && ((pressed & XINPUT_GAMEPAD_Y) || (!child && (pressed & XINPUT_GAMEPAD_B)))) {
        CloseBag(owner);
        return true;
    }
    // Keep the selected item stable while P1 picks up or spends a different stack.
    int focused=-1;
    if (open && selected>=0 && selected<int(totals.size()))
        focused=std::next(totals.begin(),selected)->first;
    if (!Snapshot(first,totals)) {
        CloseBag(owner);
        home::Notify("pack unavailable",owner);
        return true;
    }
    // Reconcile against the entire inventory before hiding any rows.
    Clamp(totals);
#ifdef COUCH_FOUR
    if(!opening && !tips && !tools.open && detail.item<0 && pad.connected &&
       pressed==couch_input::kLT && pad.down==pressed && !home::nativeOverlayHidden){
        tools.open=true;
        couch_loadout::OpenGear(tools.gear,first);
        tools.gear.shortcut=true;
        return true;
    }
#endif
    const bool showTools=!opening && detail.item<0 && (tools.open || (pressed & XINPUT_GAMEPAD_LEFT_THUMB));
    if(showTools) {
        tips=false;
        auto input=pad;
        // Opening with Left must not also move the cursor, start repeating
        // that direction or prime a purchase while the opener is held.
        if(tools.skills.open && tools.skills.waitLeft) {
            if(!(pad.down & XINPUT_GAMEPAD_DPAD_LEFT)) tools.skills.waitLeft=false;
            else input={};
        }
        // The supply and request submenus use digital edges. Offer the
        // same left-stick movement as the rest of the private inventory.
        if(tools.supplies.open || tools.quests.open) {
            const int axis=pad.y<-.6f?-1:pad.y>.6f?1:0;
            if(axis!=bagAxis) {bagAxis=axis;bagHold=0;}
            if(axis && !(pressed & (XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_DPAD_RIGHT|XINPUT_GAMEPAD_DPAD_LEFT))) {
                const bool move=++bagHold==1 || (bagHold>=21 && (bagHold-21)%6==0);
                input.pressed=move?(axis<0?XINPUT_GAMEPAD_DPAD_UP:XINPUT_GAMEPAD_DPAD_DOWN):0;
            }
        } else bagAxis=bagHold=0;
        couch_loadout::Update(tools,first,owner,input,totals);
    }
    const bool changeFilter=!opening && !tips && !showTools && detail.item<0 &&
        !(pressed & XINPUT_GAMEPAD_START) && shares::Split() &&
        (pressed & couch_input::kLT);
    if (!shares::Split()) filter=0;
    if (changeFilter) filter=(filter+1)%3;
    if (filter) {
        const bool showP2=(owner==2)==(filter==1);
        for(auto it=totals.begin();it!=totals.end();) {
            const auto pair=shares::Read(owner,it->first,it->second);
            if((showP2?pair.guest:pair.host)<=0) it=totals.erase(it);
            else ++it;
        }
    }
    if(changeFilter) {
        selected=bagAxis=bagHold=0;
        auto it=totals.find(focused);
        if(it!=totals.end()) selected=int(std::distance(totals.begin(),it));
        return true;
    }
    const int n=int(totals.size());
    const int rowStep=n>kColumns?kColumns:1;
    // The shared grid can use both D-pad axes. Classic bags reserve
    // left/right for transfers, so up/down must still visit every stack.
    const int vertical=shares::track?1:rowStep;
    if (opening) {
        bagAxis=(pad.down&XINPUT_GAMEPAD_DPAD_UP)?-vertical:0;
        bagHold=1;
        open=true;
        Log("couch: P%d bag opened, %zu stacks",party::Owner(owner),totals.size());
        return true;
    }
    const bool toggleTips=!showTools && detail.item<0 && (pressed & XINPUT_GAMEPAD_RIGHT_THUMB)!=0;
    if (toggleTips) { tips=tips?0:1;bagAxis=bagHold=0; }
    else if(tips && (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER)) tips=tips%kHelpPages+1;
    else if(tips && (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER)) tips=(tips+kHelpPages-2)%kHelpPages+1;
    if (!n) { selected=0; repeat={}; detail={}; return true; }
    if (focused>=0) {
        const auto old=totals.find(focused);
        if (old==totals.end()) { selected=(std::min)(selected,n-1); repeat={}; detail={}; return true; }
        selected=int(std::distance(totals.begin(),old));
    }
    // Never transfer a newly appearing first row on an empty-panel press.
    if (showTools || tips || toggleTips || focused<0) return true;
    if(detail.item>=0 || pressed==XINPUT_GAMEPAD_START) {
        DetailStep(first,owner,PackFor(owner),pad);
        return true;
    }
    if(pressed & XINPUT_GAMEPAD_START) return true;
    int axis=0;
    if(std::abs(pad.x)>.6f && std::abs(pad.x)>=std::abs(pad.y))
        axis=pad.x>0?1:-1;
    else if(std::abs(pad.y)>.6f)
        axis=(pad.y>0?1:-1)*rowStep;
    if constexpr(!shares::track) {
        if(pad.down & horizontal) axis=(pad.down & XINPUT_GAMEPAD_DPAD_RIGHT)?1:-1;
    }
    if (pad.down & XINPUT_GAMEPAD_DPAD_DOWN) axis=vertical;
    if (pad.down & XINPUT_GAMEPAD_DPAD_UP) axis=-vertical;
    if (axis!=bagAxis) {bagAxis=axis;bagHold=0;}
    int delta=0;
    if (axis && (++bagHold==1 || (bagHold>=21 && (bagHold-21)%6==0))) delta=axis;
    if constexpr(!shares::track) {
        if(pressed & horizontal) delta=(pressed & XINPUT_GAMEPAD_DPAD_RIGHT)?1:-1;
    }
    if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) delta=vertical;
    if (pressed & XINPUT_GAMEPAD_DPAD_UP) delta=-vertical;
    if(std::abs(delta)==kColumns) {
        const int rows=(n+kColumns-1)/kColumns;
        const int row=(selected/kColumns+rows+(delta>0?1:-1))%rows;
        selected=(std::min)(n-1,row*kColumns+selected%kColumns);
    } else selected=(selected+n+delta)%n;
    const unsigned pagePress=pressed & (XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER);
    if (n>kPage && pagePress) {
        const int pages=(n+kPage-1)/kPage;
        const int page=(selected/kPage+pages+((pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER)?1:-1))%pages;
        selected=(std::min)(n-1,page*kPage+selected%kPage);
    }
    // A report may move the cursor OR transfer stock. Reject mixed input
    // even on a clipped row, a single-page pack or between stick repeats.
    constexpr unsigned actions=horizontal|XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A|couch_input::kRT;
    const unsigned action=pressed & actions;
#ifdef COUCH_FOUR
    if(pad.connected && !axis && !delta && !pagePress && pressed==couch_input::kRT &&
       pad.down==pressed && !home::nativeOverlayHidden && std::abs(pad.x)<.35f && std::abs(pad.y)<.35f){
        const auto& row=*std::next(totals.begin(),selected);
        if(belt::Quick(row.first)){
            const bool same=view.Matches(row.first,row.second,shares::Read(owner,row.first,row.second));
            MealEffect effect;
            home::Notify(!same?"stock changed":!AidEffect(first,row.first,effect)?"item unavailable":
                favorites::Toggle(party::Owner(owner),row.first),owner);
        }
        return true;
    }
#endif
    if (!shares::Split() || !pad.connected || axis || delta || pagePress ||
        (action && ((action & (action-1)) || pressed!=action || (pad.down & ~action)))) {
        repeat={}; return true;
    }
    auto row = totals.begin();
    std::advance(row, selected);
    const int id=row->first;
    const auto pair=shares::Read(owner,id,row->second);
    const int old=pair.guest,pool=pair.Pool();
    if(!view.Matches(id,row->second,pair)) {
        repeat={};
        if(action) home::Notify("stock changed",owner);
        return true;
    }
    // Both panels see the same conservation rule, with A always taking
    // the stack for the controller that operated it. Other guests never
    // enter this pair's transferable pool.
    int mine = owner==1 ? pair.host : old;
    // Repeat only on the exact stack where the press began. Stop at
    // either boundary so newly gathered items aren't silently transferred.
    unsigned transfer=pressed & horizontal;
    if(transfer) repeat={transfer,id,0,couch_input::FocusEpoch()};
    else if(repeat.item!=id || repeat.epoch!=couch_input::FocusEpoch()) repeat={};
    else if(repeat.direction && ++repeat.ticks>=22 && (repeat.ticks-22)%5==0)
        transfer=repeat.direction;
    if (transfer & XINPUT_GAMEPAD_DPAD_LEFT) mine = (std::max)(0,mine-1);
    else if (transfer & XINPUT_GAMEPAD_DPAD_RIGHT) mine = (std::min)(pool,mine+1);
    else if (pressed & XINPUT_GAMEPAD_X) mine = 0;
    else if (pressed & XINPUT_GAMEPAD_A) mine = pool;
    else if (pressed & couch_input::kRT) {
        // The larger share keeps an odd extra. Both players get the same
        // result even when confirming simultaneously or on repeated taps.
        mine=pool/2+((pool%2) && mine>pool/2);
    }
    if(transfer && (mine==0 || mine==pool)) repeat={};
    const int amount=owner==1 ? pool-mine : mine;
    if (amount!=old) {
        shares::Set(pair.seat,id,amount);
        Log("couch: bag item=%d p1=%d P%d=%d",id,pool-amount,pair.seat,amount);
    }
    return true;
}

// Cache the selected stack for the next report. Drawing refreshes the
// displayed allocation if the other controller acted later in this frame.
static void PreviewStack(Pack& pack,int owner) {
    pack.view={};
    if(!pack.open || pack.selected<0 || pack.selected>=int(pack.totals.size())) return;
    const auto& row=*std::next(pack.totals.begin(),pack.selected);
    pack.view.Show(row.first,row.second,shares::Read(owner,row.first,row.second));
}
bool BagStep(CInstance* first, const couch_input::Pad& pad, unsigned frames,int owner) {
    const bool handled=UpdateBag(first,pad,frames,owner);
    if(handled) PreviewStack(PackFor(owner),owner);
    return handled;
}

PackMark BookmarkBag(int owner) {
    const auto& pack=PackFor(owner);
    const auto& ui=panels[owner-1];
    PackMark mark;
    mark.filter=pack.filter;
    mark.help=pack.tips;
    mark.tools=ui.open;
    mark.requests=ui.quests.open;
    mark.supplies=ui.supplies.open;
    if(ui.gear.open) mark.gearSlot=ui.gear.selection;
    if(ui.feats.open) mark.feat=ui.feats.selection;
#ifdef COUCH_FOUR
    mark.quickGear=ui.gear.shortcut;
    if(ui.favorites.open) mark.favorite=ui.favorites.row;
    if(ui.preferences.open) mark.options=ui.preferences.row;
#endif
    if(ui.skills.open) {
        mark.skill=ui.skills.skill;
        mark.quickSkills=ui.skills.shortcut;
    }
    if(mark.supplies && !ui.supplies.rows.empty()) mark.supply=ui.supplies.rows[ui.supplies.pos].item;
    if(pack.selected>=0 && pack.selected<int(pack.totals.size()))
        mark.item=std::next(pack.totals.begin(),pack.selected)->first;
    if(mark.tools && !ui.rows.empty()) mark.tool=ui.rows[ui.pos].item;
    if(mark.requests && !ui.quests.entries.empty()) mark.request=ui.quests.entries[ui.quests.pos].id;
    return mark;
}

// Re-read native inventory and tool data. A bookmark holds no references to
// the old player, inventory, or menus. Never replay a press or held transfer.
bool ResumeBag(CInstance* first,int owner,const PackMark& mark) {
    if(!first || BagOpen(owner)) return false;
    auto& pack=PackFor(owner);
    pack={};
    pack.open=true;
    pack.filter=mark.filter;
    pack.tips=mark.help;
    couch_input::Pad neutral{};
    neutral.connected=true;
    auto& ui=panels[owner-1];
    ui={};
    // Populate the tools list before its child page, so B can return
    // directly to the bookmarked tool even if the player changed gear.
    ui.open=mark.tools;
    BagStep(first,neutral,0,owner);
    if(!pack.open) return false;
    auto item=pack.totals.find(mark.item);
    if(item!=pack.totals.end()) pack.selected=int(std::distance(pack.totals.begin(),item));
    for(int i=0;i<int(ui.rows.size());++i) if(ui.rows[i].item==mark.tool) ui.pos=i;
    if(mark.tools && mark.gearSlot>=0) {
        couch_loadout::OpenGear(ui.gear,first,mark.gearSlot);
        ui.gear.shortcut=mark.quickGear;
        if(mark.feat>=0) couch_feats::Open(ui.feats,first,mark.feat);
#ifdef COUCH_FOUR
    } else if(mark.tools && mark.feat>=0){
        couch_feats::Open(ui.feats,first,mark.feat);
    } else if(mark.tools && mark.favorite>=0){
        ui.favorites.open=true;
        ui.favorites.row=mark.favorite;
        favorites::Step(ui.favorites,owner,neutral,pack.totals);
    } else if(mark.tools && mark.options>=0){
        ui.preferences.open=true;
        ui.preferences.row=std::clamp(mark.options,0,owner==1?3:4);
#endif
    } else if(mark.tools && !mark.requests && !mark.supplies && mark.skill>=0 && mark.skill<64) {
        couch_skills::Open(ui.skills,first,mark.skill);
        ui.skills.shortcut=ui.skills.waitLeft=mark.quickSkills;
    }
    if(mark.requests || mark.supplies) {
        ui.quests.open=mark.requests;
        ui.supplies.open=mark.supplies;
        BagStep(first,neutral,0,owner);
        if(!pack.open) return false;
    }
    for(int i=0;i<int(ui.quests.entries.size());++i)
        if(ui.quests.entries[i].id==mark.request) ui.quests.pos=i;
    if(mark.requests) BagStep(first,neutral,0,owner);
    for(int i=0;i<int(ui.supplies.rows.size());++i)
        if(ui.supplies.rows[i].item==mark.supply) ui.supplies.pos=i;
    ui.flash=0;
    PreviewStack(pack,owner);
    return pack.open;
}

// A compact second menu inside Forager's single native UI. The idle pad can
// organise shares while the native owner shops or spends materials. No
// vanilla inventory writes here. Use fresh totals for every share change.
bool SideOpen(int owner) { return owner!=0 && side.player==owner; }
static void UpdateSide(CInstance* first,const couch_input::Pad& pad,int owner) {
    if(side.player!=owner || !first || !pad.connected || (pad.pressed & XINPUT_GAMEPAD_B))
        side={};
    if(!first || !owner || !pad.connected || (pad.pressed & XINPUT_GAMEPAD_B)) return;
    const unsigned press=pad.pressed;
    if(!side.player && !(press & XINPUT_GAMEPAD_DPAD_UP)) return;
    const bool opening=!side.player;
    side.player=owner;
    if(!Snapshot(first,side.rows)) {side={};return;}
    Clamp(side.rows);
    if(side.rows.empty()) {side.item=-1;return;}
    auto it=side.rows.find(side.item);
    if(it==side.rows.end() || opening) {side.item=side.rows.begin()->first;return;}
    const bool next=(press & (XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_RIGHT_SHOULDER))!=0;
    const bool prev=(press & (XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_LEFT_SHOULDER))!=0;
    if(next || prev) {
        if(next) {if(++it==side.rows.end()) it=side.rows.begin();}
        else {if(it==side.rows.begin()) it=side.rows.end();--it;}
        side.item=it->first;
        return;
    }
    const unsigned action=press & (XINPUT_GAMEPAD_X|couch_input::kRT|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT);
    const auto pair=shares::Read(owner,it->first,it->second);
    const int old=pair.guest,pool=pair.Pool();
    if(!shares::Split() || !side.view.Matches(it->first,it->second,pair) ||
       press!=action || (pad.down & ~action)) return;
    if(action==XINPUT_GAMEPAD_X) shares::Set(pair.seat,it->first,owner==1?pool:0);
    else if(action==couch_input::kRT) shares::Set(pair.seat,it->first,pool/2+((pool%2) && old>pool/2));
    else if(action==XINPUT_GAMEPAD_DPAD_LEFT || action==XINPUT_GAMEPAD_DPAD_RIGHT) {
        const bool give=action==XINPUT_GAMEPAD_DPAD_LEFT;
        shares::Set(pair.seat,it->first,std::clamp(old+(give==(owner==1)?1:-1),0,pool));
    }
}
void SideStep(CInstance* first,const couch_input::Pad& pad,int owner) {
    UpdateSide(first,pad,owner);
    const int total=Amount(side.rows,side.item);
    side.view.Show(side.item,total,shares::Read(owner,side.item,total));
}
void DrawSide(CInstance* first,double s,int owner) {
    if(!first || owner<1 || owner>2) return;
    using namespace couch::margin;
    const auto& c=home::Config();
    const int tint=home::Color(owner==1?c.color1:c.color2);
#ifdef COUCH_FOUR
    const double y=sideTop*s;
#else
    const double y=(side.player==owner?320.:472.)*s;
#endif
    const int background=gui::Rgb(18,30,51);
    const int gold=gui::Rgb(255,230,151);
    auto label=[&](double v,const std::string& msg,double font,int ink) {
        if(msg.empty()) return;
        gui::Text(center*s,y+v*s,msg,s*(std::min)(font,4.4/msg.size()),ink,gui::kAlignCenter);
    };
    const std::string who=owner==1?"p1":"p2";
    const bool open=side.player==owner;
    const auto it=side.rows.find(side.item);
    const bool empty=it==side.rows.end();
#ifdef COUCH_FOUR
    // A shared bag needs only the current stack, not transfer controls.
    // The full four-player roster stays in place above the open shelf.
    if(open && !empty) {
        gui::Fill({left*s,y,right*s,y+124*s},background,.97);
        label(13,who+"  "+std::to_string(1+std::distance(side.rows.begin(),it))+"/"+std::to_string(side.rows.size()),.72,tint);
        DrawIcon(first,it->first,center*s,y+41*s,32*s);
        auto name=Label(first,it->first);
        const auto cut=name.find(' ');
        if(cut!=std::string::npos && name.size()>6) {
            label(64,name.substr(0,cut),.66,gui::kWhite);
            label(78,name.substr(cut+1),.66,gui::kWhite);
        } else label(71,name,.7,gui::kWhite);
        label(94,"x "+std::to_string(it->second),.72,gold);
        label(112,"b back",.65,gui::kWhite);
        return;
    }
#endif
    gui::Fill({left*s,y,right*s,y+(open?(empty?78:324):52)*s},background,.95);
    if(!open) {
        label(15,who+" up",.78,tint);
        label(37,"pack",.76,gui::kWhite);
        return;
    }
    label(15,who+" pack",.76,tint);
    label(empty?62:307,"b back",.71,gui::kWhite);
    if(empty) {label(39,"empty",.74,gui::kWhite);return;}
    label(41,"up/down",.7,tint);
    label(61,std::to_string(1+std::distance(side.rows.begin(),it))+"/"+std::to_string(side.rows.size()),.75,gui::kWhite);
    DrawIcon(first,it->first,center*s,y+94*s,36*s);
    const auto name=Label(first,it->first);
    // Break long labels at spaces, without splitting a multibyte character.
    size_t cut=name.find(' ');
    for(size_t n=cut;n!=std::string::npos;n=name.find(' ',n+1)) {
        if((std::max)(n,name.size()-n)<(std::max)(cut,name.size()-cut)) cut=n;
    }
    const double font=.77;
    if(cut!=std::string::npos && name.size()>6) {
        label(128,name.substr(0,cut),font,gui::kWhite);
        label(148,name.substr(cut+1),font,gui::kWhite);
    } else label(138,name,font,gui::kWhite);
    const auto pair=shares::Read(owner,it->first,it->second);
    side.view.Show(it->first,it->second,pair);
    if(shares::Split()) {
        label(169,"p1",.72,home::Color(c.color1));
        label(187,std::to_string(pair.host),.78,gui::kWhite);
        label(205,"p"+std::to_string(pair.seat),.72,home::Color(party::ColorIndex(pair.seat,c.color1,c.color2)));
        label(223,std::to_string(pair.guest),.78,gui::kWhite);
        label(243,"l/r one",.7,gold);
        label(262,"x give",.72,gold);
        label(282,"rt split",.7,gold);
    } else {
        label(185,"total",.76,tint);
        label(213,std::to_string(it->second),.8,gui::kWhite);
    }
}

void DrawBag(CInstance* world,bool bottom,int owner) {
    if (couch_land::Active(owner)) { couch_land::Draw(owner,bottom); return; }
    if (couch_place::Active(owner)) { couch_place::Draw(owner,bottom); return; }
    if (couch_build::Active(owner)) { couch_build::Draw(world,owner,bottom); return; }
    if (couch_trade::Active(owner)) { couch_trade::Draw(world,bottom,owner); return; }
    if (couch_craft::Active(owner)) { couch_craft::Draw(world,bottom,owner); return; }
    auto& [open,selected,axis,hold,totals,tips,filter,repeat,detail,view,aid]=PackFor(owner);
    if (!open) return;
    const bool bags = shares::Split();
    const bool extended=party::Extended(),extra=party::Owner(owner)>2;
    const char* fullMenu=extra?"p1/p2 full menu":extended?"hold y   pauses all":"hold y   pauses both";
    const double w=gui::GuiWidth(), h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=(owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s)+2*s, y=h*(bottom?(owner==1?.25:.75):.5)-207*s;
    const int aqua=home::Color(owner==1?home::Config().color1:home::Config().color2);
    const int gold=gui::Rgb(255,230,151), white=gui::kWhite;
    auto text=[&](double dx,double dy,const std::string& str,double scale,int colour,int align=gui::kAlignLeft){
        gui::Text(x+dx*s,y+dy*s,str,scale*s,colour,align);
    };
    auto bar=[&](double dy,double height,int colour) {
        gui::Fill({x+10*s,y+dy*s,x+418*s,y+(dy+height)*s},colour,.96);
    };
    gui::PersonalPanel({x-2*s,y,x+430*s,y+414*s},s);
#ifdef COUCH_FOUR
    if(aid.item>=0) {
        const auto& config=home::Config();
        const int slate=gui::Rgb(46,66,92);
        const int soft=gui::Rgb(171,190,205);
        text(18,27,"use on teammate",.89,aqua);
        text(408,27,"b back",.76,white,gui::kAlignRight);
        bar(49,2,slate);
        DrawIcon(world,aid.item,x+44*s,y+85*s,46*s);
        auto label=Label(world,aid.item);
        text(83,85,label,(std::min)(.84,14./(std::max)(size_t(1),label.size())),white);
        text(408,85,"x "+std::to_string(aid.total),.7,gold,gui::kAlignRight);
        auto number=[](double value) {
            const int n=int(std::round(value*10));
            return std::to_string(n/10)+(n%10?"."+std::to_string(n%10):"");
        };
        auto stat=[&](double l,double r,double dy,double value,double maximum,double gain,int c) {
            auto band=[&](double start,double end,int shade){
                if(end>start) gui::Fill({x+start*s,y+(dy+10)*s,x+end*s,y+(dy+16)*s},shade);
            };
            band(l,r,slate);
            if(!(maximum>0)) return;
            const double scale=(r-l)/maximum;
            band(l,l+value*scale,c);
            band(l+value*scale,l+(value+gain)*scale,gold);
            const auto digits=number(value)+" / "+number(maximum);
            text((l+r)*.5,dy-5,digits,(std::min)(.68,7./digits.size()),white,gui::kAlignCenter);
        };
        text(199,131,"hearts",.68,soft,gui::kAlignCenter);
        text(339,131,"energy",.68,soft,gui::kAlignCenter);
        std::string action;
        bool enabled=false;
        for(int i=0;i<aid.count;++i) {
            const auto& row=aid.rows[i];
            const bool focus=row.seat==aid.target;
            const int tint=gui::SeatColor(party::ColorIndex(row.seat,config.color1,config.color2));
            const double dy=170+i*55;
            if(focus){
                bar(dy-24,48,gui::Rgb(34,81,104));
                gui::Fill({x+10*s,y+(dy-24)*s,x+15*s,y+(dy+24)*s},gold);
                if(row.reason) action=row.reason;
                else {
                    enabled=true;
                    action="a use";
                    if(row.gainHp>0) action+="  +"+number(row.gainHp)+" hp";
                    if(row.gainEnergy>0) action+="  +"+number(row.gainEnergy)+" energy";
                }
            }
            // Use explicit player numbers here. The guest-panel translator
            // otherwise rewrites "p2" to the viewer's seat.
            text(23,dy,"player "+std::to_string(row.seat),.68,tint);
            if(!row.maxHp || !row.hp) text(264,dy,row.reason?row.reason:"unavailable",.67,soft,gui::kAlignCenter);
            else {
                stat(144,254,dy,row.hp,row.maxHp,row.gainHp,gui::Rgb(244,106,122));
                stat(281,397,dy,row.energy,row.maxEnergy,row.gainEnergy,gui::Rgb(126,196,118));
            }
        }
        bar(321,2,slate);
        text(18,350,action,(std::min)(.8,21./(std::max)(size_t(1),action.size())),enabled?gold:soft);
        text(18,387,aid.count>1?"up down   choose player":"one shared bag",.72,white);
        if(enabled && world && s>0 && !home::nativeOverlayHidden){
            aid.shownAt=GetTickCount64();aid.shownTarget=aid.target;
        }
        return;
    }
#endif
    if(panels[owner-1].open) {
        couch_loadout::Draw(panels[owner-1],world,owner,x,y,s,aqua,bar,text);
        return;
    }
    if(detail.item>=0) {
        const auto& d=detail;
        const int slate=gui::Rgb(46,66,92);
        text(18,27,owner==1?"p1 details":"p2 details",.95,aqua);
        text(408,27,"b pack",.76,white,gui::kAlignRight);
        bar(49,2,slate);
        DrawIcon(world,d.item,x+56*s,y+99*s,64*s);
        const auto name=Label(world,d.item);
        text(106,85,name,(std::min)(1.,18./(std::max)(size_t(1),name.size())),white);
        text(106,117,"total "+std::to_string(d.total),.77,gold);
        const auto value=ValueLabel(world,d.item);
        if(!value.empty()) text(408,117,value,(std::min)(.72,10./value.size()),gold,gui::kAlignRight);
        if(d.lines.empty()) text(18,174,extra?"p1/p2 full items menu":"hold y for full items menu",.74,white);
        const double spacing=d.lines.size()>4?75./(d.lines.size()-1):25.;
        for(size_t i=0;i<d.lines.size();++i)
            text(18,158+spacing*i,d.lines[i],.74*spacing/25.,white);
        bar(255,2,slate);
        if(d.split) {
            const auto pair=shares::Read(owner,d.item,d.total);
            const auto& c=home::Config();
            text(18,277,"p1 "+std::to_string(pair.host),.8,home::Color(c.color1));
            text(408,277,"p"+std::to_string(pair.seat)+" "+std::to_string(pair.guest),.8,
                 home::Color(party::ColorIndex(pair.seat,c.color1,c.color2)),gui::kAlignRight);
        }
#ifdef COUCH_FOUR
        else if(BossSigil(d.item))
            text(18,277,d.readiness,(std::min)(.75,20./(std::max)(size_t(1),d.readiness.size())),white);
        else if(d.food && AidItem(d.item)){
            text(18,277,"x teammate",.77,aqua);
            if(belt::Quick(d.item))
                text(408,277,belt::Position(belt::Favorites(party::Owner(owner)),d.item)>=0?
                   "rt unpin":"rt pin",.76,gold,gui::kAlignRight);
        }
#endif
        else text(18,277,"one shared bag",.79,white);
        if(BossSigil(d.item)) {
            text(18,310,"summons a boss near p1",.74,gold);
        } else if(couch_buffs::TimedPotion(d.item)) {
            text(18,310,owner==1?"use in full inventory":d.split?"give timed potions to p1":"timed potions need p1",.74,gold);
        } else if(d.food) {
            auto number=[](double n) {
                int t=int(n*10+.5);
                return std::to_string(t/10)+(t%10?"."+std::to_string(t%10):"");
            };
            std::string info;
            if(d.effect.hearts>0) info="hp +"+number(d.effect.hearts)+"  ";
            if(d.effect.energy>0) info+="energy +"+number(d.effect.energy);
            if(d.effect.xp>0) info+="  xp";
            text(18,310,info,.74,white);
        }
        bar(333,2,slate);
        const bool mine=!d.split || (owner==1?d.total>d.second:d.second>0);
        text(18,352,d.flash?d.message:d.summonBlock?d.summonBlock:BossSigil(d.item)?
            (mine?(d.summon?"calling boss "+std::to_string(d.summon*100/kSummonSteps)+"%":
             "hold a to summon"):"in partner pack"):!d.food?fullMenu:d.effect.mineral?
            "use supplies for minerals":d.effect.rare?"use supplies for rare food":
            mine?(d.item==88?"lt drink one":"lt eat one"):"in partner pack",.74,aqua);
        text(18,388,"lb rb   browse",.76,gold);
        text(408,388,std::to_string(1+selected)+" / "+std::to_string(totals.size()),.75,white,gui::kAlignRight);
        detail.summonShown=BossSigil(d.item) && world && s>0 && !home::nativeOverlayHidden;
        return;
    }
    text(18,27,tips?(owner==1?"p1 help":"p2 help"):(owner==1?"p1 backpack":"p2 backpack"),.95,aqua);
    const char* help=tips?"r3 pack  b close":"r3 help  b close";
    text(408,27,help,.66,white,gui::kAlignRight);
    if(tips) {
        const char* quick1[]={"b or up   personal pack","x tool   a interact","down eat   right build","left skills   lt+a craft","hold a 1.5s   revive p2","hold y in pack   full menu","rb to flag   save and exit"};
        const char* quick2[]={"b or up   personal pack","x or rt tool   left skills","hold a 1.5s   revive p1","lt+x dodge   lt+b regroup","down eat   right build","a use   twice talk or chest","view   co-op settings"};
        const char* packHelp[]={"l3   tools   start in tools   gear","rt in tools   skills","right in tools   requests","left in tools   supplies",
            bags?"lt   filter stacks":"x use on teammate",bags?"rt   split evenly":"x in tools   eat",
            bags?"x give all   a take all":fullMenu};
#ifdef COUCH_FOUR
        packHelp[0]="l3 tools   lt gear   x feats";
        packHelp[1]="tools   rt skills   lt options";
        packHelp[5]="rt pin   down uses favorites";
        packHelp[6]="r3 in tools   edit favorites";
#endif
        const char* buildHelp[]={"right   open build","lb rb   change category","a   aim   a to place","x in build   land map",
            "r3   pin for the team","a   review current price","hold a 1s   buy land"};
        const char* craftHelp[]={"lt+a   quick crafting","up down   recipe","lb rb   page","left right   quantity",
            "x   max or one   a craft","start   recipe book","in book   lb rb recipes"};
        if(extended){
            quick1[4]=quick2[2]="hold a nearby   revive";
            if(extra) quick2[6]="select + b   leave";
        }
        const char** rows=tips==4?craftHelp:tips==3?buildHelp:tips==2?packHelp:owner==1?quick1:quick2;
#ifdef COUCH_FOUR
        const char* tradeHelp[]={"lt+a   vault or market","lb rb   pack or station","up down   item","lt rt   pack pages",
            "left right   quantity","x   find or max","hold a   confirm"};
        const char* teamHelp[]={"lt+r3   ping your spot","l3 at station   jobs","x in jobs   ping machine","r3 in book   pin recipe",
            "l3 in book   materials","x in list   team or mine","a in list   show storage"};
        if(tips==5) rows=tradeHelp;
        if(tips==6) rows=teamHelp;
#endif
        bar(49,2,gui::Rgb(46,66,92));
        for(int i=0;i<7;++i) {
            if(i%2==0) bar(60+36*i,34,gui::Rgb(28,48,70));
            text(18,77+i*36,rows[i],.76,white);
        }
        text(18,335,"lb   "+std::to_string(tips)+" / "+std::to_string(kHelpPages)+"   rb",.81,aqua);
        if(tips==5 || tips==6) {
            text(18,364,tips==5?"rs   change filter":"requests   r3 team goal",.73,aqua);
            text(18,391,tips==5?"sale coins drop near p1":"requests   x ping npc",.74,gold);
            return;
        }
        text(18,364,tips>=3?"rs   all / ready / missing":
             tips==2 && bags?"hold left give   right take":
             tips==2 && !shares::track?"heal a nearby ally":
             tips==1 && !extended?"in play hold both l3 to swap":"personal menus stay live",.73,aqua);
        text(18,391,tips==1?(extended?"start   join on a free pad":"repeat to swap back"):
             tips==2 && !shares::track?"lt then hold down   potion":
             tips==2?"lt in supplies   eat":
             extended?"full menus pause all":"full menus pause both",.74,gold);
        return;
    }
    // Keep the transfer axis independent of navigation. The grid follows
    // the same shelf order as Up / Down, with one full shelf pair per page.
    const int n=int(totals.size()), start=selected/kPage*kPage;
    text(18,62,!bags?"shared":filter==1?"lt  mine":filter==2?"lt  partner":"lt  all",.77,white);
    text(408,62,shares::track?"ls select":"ls / dpad select",.71,white,gui::kAlignRight);
    auto box=[&](double l,double t,double r,double b,int c) {
        gui::Fill({std::round(x+l*s),std::round(y+t*s),std::round(x+r*s),std::round(y+b*s)},c,1.);
    };
    const int ink=gui::Rgb(8,5,12),sun=gui::Rgb(255,244,137),amber=gui::Rgb(255,186,55),rust=gui::Rgb(186,65,21);
    auto item=std::next(totals.begin(),(std::min)(n,start));
    for(int cell=0;cell<kPage;++cell) {
        const double l=28+(cell%kColumns)*96,t=86+(cell/kColumns)*96;
        const bool focus=item!=totals.end() && selected==start+cell;
        box(l,t,l+84,t+84,ink);
        box(l+4,t+4,l+80,t+80,focus?sun:amber);
        box(l+4,t+4,l+80,t+8,sun);
        box(l+4,t+76,l+80,t+80,rust);
        box(l+8,t+8,l+76,t+76,ink);
        box(l+11,t+11,l+73,t+73,focus?gui::Rgb(215,114,30):gui::Rgb(40,39,50));
        if(item==totals.end()) continue;
        const auto [id,total]=*item++;
        const auto pair=shares::Read(owner,id,total);
        const int shown=!filter?total:(owner==2)==(filter==1)?pair.guest:pair.host;
        const auto digits=std::to_string(shown);
        DrawIcon(world,id,x+(l+39)*s,y+(t+35)*s,50*s);
#ifdef COUCH_FOUR
        const int favorite=belt::Position(belt::Favorites(party::Owner(owner)),id);
        if(favorite>=0){
            box(l+11,t+11,l+30,t+31,ink);
            text(l+21,t+21,std::to_string(favorite+1),.64,gold,gui::kAlignCenter);
        }
#endif
        // Keep the bottom of the count and its drop shadow above the
        // gold rim, including in the widest four-player columns.
        text(l+70,t+62,digits,(std::min)(.79,3.8/digits.size()),white,gui::kAlignRight);
        if(!focus) continue;
        if(!view.Matches(id,total,pair)) repeat={};
        view.Show(id,total,pair);
        // Paint the four white corner ticks directly instead of importing
        // the cursor or slot graphics from another inventory.
        for(int dx:{-1,1}) for(int dy:{-1,1}) {
            double cx=l+42+dx*47,cy=t+42+dy*47;
            auto corner=[&](int a,int b,int c,int d,int color) {
                double x1=cx-dx*a,x2=cx-dx*c,y1=cy-dy*b,y2=cy-dy*d;
                box((std::min)(x1,x2),(std::min)(y1,y2),(std::max)(x1,x2),(std::max)(y1,y2),color);
            };
            corner(-2,-2,15,7,ink);corner(-2,-2,7,15,ink);
            corner(0,0,13,5,white);corner(0,0,5,13,white);
        }
        const auto& name=Describe(world,id).name;
        text(18,290,name,(std::min)(.82,11.5/(std::max)(size_t(1),name.size())),white);
        auto count=[&](double right,const char* who,int number,int tint) {
            const auto msg=who+std::to_string(number);
            text(right,290,msg,(std::min)(.77,5.9/msg.size()),tint,gui::kAlignRight);
        };
        if(bags) {
            const auto& c=home::Config();
            count(303,"p1 ",pair.host,home::Color(c.color1));
            count(408,pair.seat==4?"p4 ":pair.seat==3?"p3 ":"p2 ",pair.guest,
                  home::Color(party::ColorIndex(pair.seat,c.color1,c.color2)));
        } else count(408,"x ",total,gold);
    }
    if (!n) text(214,290,filter?"no items   lt to switch":"your pack is empty",.77,white,gui::kAlignCenter);
    box(18,306,410,308,rust);
    text(18,328,n>kPage?"lb rb page   start info":n?"start info":"gather with x or rt",.72,white);
    if(n) {
        const int current=n>kPage?selected/kPage+1:selected+1;
        const int total=n>kPage?(n+kPage-1)/kPage:n;
        text(408,328,std::to_string(current)+" / "+std::to_string(total),.75,white,gui::kAlignRight);
    }
#ifdef COUCH_FOUR
    if(n && AidItem(view.item)){
        text(18,359,"x teammate",.75,aqua);
        if(belt::Quick(view.item)){
            const bool pinned=belt::Position(belt::Favorites(party::Owner(owner)),view.item)>=0;
            text(408,359,pinned?"rt unpin":"rt favorite",.72,gold,gui::kAlignRight);
        }
    }
    else
#endif
    text(18,359,bags?"dpad l/r  x give  a take  rt split":"one shared bag",.64,aqua);
#ifdef COUCH_FOUR
    text(18,388,extra?"l3 tools   lt gear":"l3 tools   lt gear   hold y menu",.63,gold);
#else
    text(18,388,extra?"l3 tools   p1/p2 full menu":extended?"l3 tools  hold y pauses all":"l3 tools  hold y pauses both",.68,gold);
#endif
}
}  // namespace coop::couch_items

namespace coop::companion {
Journal ReadJournal(yyc::CInstance* first) {
    Journal result;
    for(const auto& req:couch_requests::Nearby(first)) {
        const auto place=couch_requests::Island(req.tile);
        result.requests.push_back({0,req.item,couch_items::Label(first,req.item),
            "island "+place+"   need "+std::to_string(req.need),std::to_string(req.need)});
    }
    std::vector<int> slots;
    couch_tools::Read(first,false,&slots);
    for(int item:slots) if(item>=0) result.gear.emplace_back(item,couch_items::Label(first,item));
    const auto tree=couch_skills::Read(first);
    for(int id=0;id<64;++id) if(tree.Revealed(id)) result.skills.emplace_back(id,tree.states[id]==2);
    const auto progress=couch_feats::Read(first);
    if(progress.valid) for(int id=0;id<couch_feats::kCount;++id) {
        const auto& entry=progress.entries[id];
        result.feats.push_back({id,entry.unlocked?100:int(entry.progress*100.),entry.unlocked});
    }
    return result;
}
std::pair<std::string,std::string> SkillText(int id) {
    const auto& text=couch_skills::SkillLabels().at(id);
    std::string description;
    for(const auto& line:text.lines) {
        if(!description.empty()) description+=' ';
        description+=line;
    }
    return {text.name,description};
}
std::pair<std::string,std::string> FeatText(int id) {
    // Localized file parsing only. Never invoke the engine's GetFeatData off-thread.
    static const auto labels=[] {
        const auto data=couch_items::LocalText();
        std::array<std::pair<std::string,std::string>,couch_feats::kCount> table;
        for(int i=0;i<couch_feats::kCount;++i) {
            const auto key=std::to_string(i);
            table[i]={couch_skills::Field(data,"featName"+key),couch_skills::Field(data,"featDesc"+key)};
        }
        return table;
    }();
    return labels.at(id);
}
}
