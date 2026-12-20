// Local-only counterparts of the drop collection and XP paths from
// sync.cpp and sync_progress.cpp (melogo5/forager-coop, MIT).
#include "local_events.h"
#include "MinHook.h"
#include "couch.h"
#include "couch_items.h"
#include "couch_home.h"
#include "couch_xp.h"
#include "familiars.h"
#include "log.h"
#include "couch_sample.h"
#include "puppet.h"
#include "session.h"

namespace coop {

// Compatibility with the upstream puppet and couch interfaces. There is
// no LAN or Steam session transport in this build.
session::Role session::CurrentRole() { return session::Role::kNone; }

// Draw a droid only when it has a valid appearance in this game's grid.
bool familiars::HasDroidLook(yyc::CInstance* self, int droidId) {
    constexpr int kSlotDroidNames = 0x1B8;
    constexpr double kLookColumn = 1, kDsTypeGrid = 5;
    const auto* value = yyc::GlobalVar(kSlotDroidNames);
    if (!value || !yyc::IsNumber(*value) || droidId < 0) return false;
    const double grid = yyc::ToReal(*value);
    return grid >= 0 && yyc::CallReal(self, "ds_exists", {grid, kDsTypeGrid}) != 0 &&
           droidId < yyc::CallReal(self, "ds_grid_height", {grid}) &&
           yyc::CallReal(self, "ds_grid_get", {grid, kLookColumn, double(droidId)}) >= 0;
}

namespace {
constexpr uint32_t kResourceCollect = 0x00FF5580;
constexpr uint32_t kScriptGainXp = 0x00730600;
yyc::EventFn collect = nullptr;
yyc::ScriptFn gainXp = nullptr;

void __cdecl CollectHook(yyc::CInstance* drop, yyc::CInstance* other) {
#ifdef COUCH_FOUR
    // Automatic collision events can arrive outside a guest's input step.
    // Use the actual collector for inventory credit as well as measurement.
    int seat=party::Seat();
    if(other && party::Extended()) {
        for(int i=2;i<=4;++i) {
            if(party::Joined(i) && puppet::Instance(net::PeerId(i-1))==other){seat=i;break;}
        }
    }
    party::Scope collector(seat);
#endif
    if (auto* owner = couch_items::SharedCollector(other)) {
        balance::meter.Pickup(party::Seat());
        const auto acting = puppet::PauseActing();
        couch_items::Pickup(drop, owner, collect);
        puppet::ResumeActing(acting);
        return;
    }
    if(balance::meter.running)
        balance::meter.Pickup(other && balance::hostId>0 && yyc::FindInstance(balance::hostId)==other?1:0);
    collect(drop, other);
}

// Enemy death and familiar callbacks can award XP outside an active swing.
yyc::RValue* __cdecl GainXpHook(yyc::CInstance* self, yyc::CInstance* other, yyc::RValue* result,
                                 int argc, yyc::RValue** args) {
    if (!couch::Active()) {
        couch_xp::Reset();
        if(balance::meter.running && !balance::meter.joined && args && argc>0 && args[0] && yyc::IsNumber(*args[0])) {
            const double n=yyc::ToReal(*args[0]);
            const bool mined=n>0 && std::isfinite(n) && mining::tags.Consume(self,0);
            balance::meter.XP(n,n,mined);
        }
        return gainXp(self, other, result, argc, args);
    }
    if(!args || argc<1 || !args[0] || !yyc::IsNumber(*args[0]))
        return puppet::GainSharedXp(gainXp,self,other,result,argc,args);
    const auto amount=yyc::ToReal(*args[0]);
    const int pace=home::Config().xpPace;
    const bool mined=amount>0 && std::isfinite(amount) && mining::tags.Consume(self,pace);
    // Keep both the native bonus path and the separate manual rounding carry.
    const auto scaled=mined && pace?amount:couch_xp::team.Take(amount,pace);
    if(balance::meter.joined) balance::meter.XP(amount,scaled,mined);
    if(amount>0 && scaled==0) return result;
    if(amount==scaled || !std::isfinite(scaled))
        return puppet::GainSharedXp(gainXp,self,other,result,argc,args);
    auto award=yyc::Real(scaled);
    auto* saved=args[0];
    yyc::RValue* value=nullptr;
    args[0]=&award;
    __try {value=puppet::GainSharedXp(gainXp,self,other,result,argc,args);}
    __finally {args[0]=saved;}
#ifdef COUCH_INPUT_TEST
    Log("couch: team XP %.3f -> %.3f",amount,scaled);
#endif
    return value;
}
}

bool InstallLocalEvents() {
    auto status = MH_CreateHook(yyc::At<void*>(kScriptGainXp), reinterpret_cast<void*>(&GainXpHook),
                                reinterpret_cast<void**>(&gainXp));
    if (status == MH_OK) {
        status = MH_CreateHook(yyc::At<void*>(kResourceCollect), reinterpret_cast<void*>(&CollectHook),
                               reinterpret_cast<void**>(&collect));
    }
    if (status != MH_OK) Log("couch: local event hook failed: %s", MH_StatusToString(status));
    return status == MH_OK;
}
}  // namespace coop
