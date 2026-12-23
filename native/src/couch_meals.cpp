#include "couch_meals.h"
#include "couch_probe.h"
#include "couch.h"
#include "couch_home.h"
#include "couch_items.h"
#include "couch_shares.h"
#include "puppet.h"
#include "log.h"
#include "MinHook.h"
#include <cmath>
#include <cstring>
#include <intrin.h>

namespace coop::couch_meals {
namespace {
using namespace yyc;
constexpr uint32_t useItem=0x006B9160;
// In the supported Steam build uiInventory.Other_13 passes itemSelected
// as the sole argument, compares the result to 1, then reads ItemCount.
// The toolbar and automatic fairy have different callers. Do not change
// UseConsume: UseItem would remove a second item on a successful return.
constexpr uint32_t inventoryReturn=0x00D5ED6C;
ScriptFn original=nullptr;
thread_local bool processing=false;
enum class Outcome { Native, Blocked, Eaten };

bool Supply(int id) {
    // Food, drink, edible minerals and potions. Leave all equipment,
    // scrolls, seeds, quest actions and permanent world upgrades alone.
    return (id>=1 && id<=4) || id==16 || (id>=31 && id<=34) ||
           (id>=53 && id<=83) || (id>=88 && id<=96);
}
Outcome Deny(int who,const std::string& reason) {
    home::Notify(reason,who);
    return Outcome::Blocked;
}
Outcome Meal(int item,bool second) {
    const int who=second?2:1;
    // The full-screen Use button has no partner warning or second LT
    // confirmation. Route high-value actions through the guarded cards.
    if(couch_items::BossSigil(item)) return Deny(who,"hold a in your pack");
    // Keep the guard independent of a successful nutrition lookup. Even a
    // missing item row must never turn a protected selection into one Use.
    if((item>=78 && item<=81) || (item>=1 && item<=4) || item==16 || (item>=31 && item<=34))
        return Deny(who,"lt twice in supplies");
    if(!second && !shares::Split()) return Outcome::Native;
    auto* guest=puppet::Instance(couch::GuestPeer());
    auto* first=guest?couch_items::SharedCollector(guest):nullptr;
    if(!first || IsDeactivated(first) || IsDeactivated(guest) || couch::P1Down())
        return Deny(who,"meal unavailable");
    // Read the live stock and share when confirming, never a highlighted
    // row's old count. A stale allocation must not permit a second debit.
    std::map<int,int> bag;
    if(!couch_items::Backpack(first,bag)) return Deny(who,"bag unavailable");
    auto amount=[item](const auto& map){
        const auto it=map.find(item);
        return it==map.end()?0:it->second;
    };
    const int total=amount(bag),share=shares::Held(2,item);
    if(total<1 || !shares::Valid(item,total)) return Deny(who,"stock changed");
    if(!second) {
        if(!shares::Read(1,item,total).host)
            return Deny(1,share==total?"in p2 backpack":"in guest backpacks");
        return Outcome::Native;
    }
    if(home::Data().hp<=0) return Deny(2,"revive p2 first");
    if(shares::Split() && !share)
        return Deny(2,shares::Read(2,item,total).host?"in p1 backpack":"in another pack");
    if(couch_buffs::TimedPotion(item))
        return Deny(2,shares::Split()?"give timed potions to p1":"timed potions need p1");
    if(!couch_items::Food(first,item))
        return Deny(2,item==63?"fairy saves you on defeat":"p2 cannot use this item");
    // SupplyAction revalidates the share, checks cost against exactly one
    // RemoveItem, updates only P2 and awards the ordinary shared XP.
    const auto* status=couch_items::SupplyAction(first,2,item,total,share,couch_input::kLT);
    if(!status || std::strcmp(status,"ate food")!=0)
        return Deny(2,status?status:"meal unavailable");
    home::Notify("p2 ate food",2);
    return Outcome::Eaten;
}

Outcome Attempt(int item,bool second) {
    if(processing) return Outcome::Blocked;
    Outcome outcome=Outcome::Blocked;
    processing=true;
    __try { outcome=Meal(item,second); }
    __finally { processing=false; }
    return outcome;
}
RValue* Dispatch(void* caller,CInstance* self,CInstance* other,RValue* result,int argc,RValue** args) {
    if(!couch::Active()) return original(self,other,result,argc,args);
    if(caller!=At<void*>(inventoryReturn)) {
#ifdef COUCH_FOUR
        if(party::Extended() && argc==1 && args && args[0] && IsNumber(*args[0])) {
            const double n=ToReal(*args[0]);
            if(n>=0 && n<=65535 && n==std::floor(n) && couch_items::BossSigil(int(n))) {
                if(shares::authorizedSigil!=int(n)){
                    home::Notify("hold a in your pack",1);
                    if(result){Free(result);*result=Real(0);}
                    return result;
                }
                shares::authorizedSigil=-1;
            }
        }
#endif
        return original(self,other,result,argc,args);
    }
    // Only P2 can borrow the native full-screen inventory. Even a nested
    // callback entered in P3's acting scope must debit the actual owner.
    // This call site is exclusive to Use on a selected item. Fail closed
    // for malformed selections without changing the caller's argument.
    const bool second=couch_input::SharedMenu();
    party::Scope nativeSeat(second?2:shares::Target(1));
    const double value=argc==1 && args && args[0] && IsNumber(*args[0])?ToReal(*args[0]):-1.;
    const int item=value>=0 && value<65536 && value==std::floor(value)?int(value):-1;
    const auto outcome=item<0?Outcome::Blocked:(!Supply(item) && !couch_items::BossSigil(item))?Outcome::Native:Attempt(item,second);
    if(outcome==Outcome::Native) {
        const bool reconcile=!second && Supply(item) && !shares::Split() &&
                             shares::Any();
        const bool observe=!second && balance::meter.running && balance::meter.joined &&
                           couch_buffs::TimedPotion(item);
        if(!reconcile && !observe) return original(self,other,result,argc,args);
        auto* partner=reconcile?puppet::Instance(couch::GuestPeer()):nullptr;
        auto* collector=partner?couch_items::SharedCollector(partner):nullptr;
        const int actor=collector?int(GetBuiltinReal(collector,va::YYVar_id)):-1;
        const int id=balance::hostId;
        auto* first=observe && id>0?FindInstance(id):nullptr;
        couch_buffs::Sample before;
        const bool sampled=observe && probe::Read(id,first,before);
        const auto generation=balance::generation;
        auto* ret=original(self,other,result,argc,args);
        if(actor>0 && couch::Active() && FindInstance(actor)==collector)
            couch_items::ValidateShares(collector);
        if(observe && generation==balance::generation && ret && IsNumber(*ret) && ToReal(*ret)==1) {
            probe::watch={};
            if(sampled) probe::Observe(id,first,item,before);
            else Log("couch: potion P1 item=%d unavailable",item);
        }
        return ret;
    }
#ifdef COUCH_INPUT_TEST
    Log("couch: native inventory P%d item %d %s",second?2:1,item,outcome==Outcome::Eaten?"eaten":"blocked");
#endif
    if(result) {
        Free(result);
        *result=Real(outcome==Outcome::Eaten?1.:0.);
    }
    return result;
}
RValue* __cdecl Use(CInstance* self,CInstance* other,RValue* result,int argc,RValue** args) {
    return Dispatch(_ReturnAddress(),self,other,result,argc,args);
}
}
bool Install() {
    return MH_CreateHook(At<void*>(useItem),reinterpret_cast<void*>(&Use),
                         reinterpret_cast<void**>(&original))==MH_OK;
}
}
