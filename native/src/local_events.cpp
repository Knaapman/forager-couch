// Local-only counterparts of the drop collection and XP paths from
// sync.cpp and sync_progress.cpp (melogo5/forager-coop, MIT).
#include "local_events.h"
#include "MinHook.h"
#include "couch.h"
#include "couch_items.h"
#include "familiars.h"
#include "log.h"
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
    if (auto* owner = couch_items::SharedCollector(other)) {
        const auto acting = puppet::PauseActing();
        couch_items::Pickup(drop, owner, collect);
        puppet::ResumeActing(acting);
        return;
    }
    collect(drop, other);
}

// Enemy death and familiar callbacks can award XP outside an active swing.
yyc::RValue* __cdecl GainXpHook(yyc::CInstance* self, yyc::CInstance* other, yyc::RValue* result,
                                 int argc, yyc::RValue** args) {
    if (!couch::Active()) return gainXp(self, other, result, argc, args);
    return puppet::GainSharedXp(gainXp, self, other, result, argc, args);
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
