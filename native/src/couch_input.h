#pragma once

#include <windows.h>
#include <Xinput.h>

namespace couch_input {

// Coordinates in room orientation (+y down). Button bits are XINPUT_GAMEPAD_*
// plus the two unused bits below, for analog triggers over threshold.
constexpr float kMoveThreshold = .08f;
constexpr unsigned kLT = 0x400, kRT = 0x800;
struct Pad {
    bool connected = false;
    int slot = -1;
    float x = 0, y = 0, rx = 0, ry = 0;
    unsigned down = 0, pressed = 0, released = 0;
};

constexpr unsigned kPhoneButtons=XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_START;
inline bool LeavePressed(const Pad& pad) {
    return pad.down==(XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_B) &&
           (pad.pressed & XINPUT_GAMEPAD_B) && !(pad.released & XINPUT_GAMEPAD_START);
}

bool Install();  // after MH_Initialize and before MH_EnableHook
// Only at the first startup picker. Returns the runner slot, or -1 for manual choice.
int StartupPad();
void Title();    // once per title tick, game thread
// Pass the guest panel/menu state at the beginning of each game tick.
// On exit, its last held gestures stay consumed until released. Pass false
// for guestJoined only when an idle pad may take P2 by pressing Start.
// Include native menus in guestPanelOpen and mark them separately for
// the L3 tap guard. Private Tools still needs L3 on the press edge.
Pad Poll(bool guestPanelOpen=false, bool guestJoined=true, bool nativeMenu=false);
// Once immediately after Poll on the game thread. Pass false when the
// party is busy or unsafe. 0 idle, 1..99 charging, 100 exchanged. Both
// players must hold L3 alone, then both must release before a repeat.
int Exchange(bool allowed);
const Pad& Primary(); // raw player 1 report, refreshed by Poll (including during handoff)
#ifdef COUCH_FOUR
// P3/P4 only, valid until the next Poll. The first report of a new
// assignment contains Start only. Bind or decline it on the same tick.
// Keep the roster entry while awaiting reconnect during rescue.
const Pad& Extra(int seat);
// Prevent runner confirmation during a party vote. Raw Poll/Primary/Extra
// stay available. Held A remains consumed until release on each device.
void BlockConfirm(bool active);
// World gameplay only. Keep the mod's raw pad reports for movement, food,
// rescue, sprint and drop-ins. Disable before native screens or rewards.
// A held menu gesture stays consumed on exit until that button releases.
void CombatLock(bool active);
#endif
unsigned FocusEpoch();
// Call once after Poll. Positive IDs are live objItemGet displays only.
// P2 can acknowledge a reward without taking over P1's controller.
void Reward(int instance);
void GuardGuestExit();
void GuardHostAction();
void Personal(bool available, bool open); // joined gameplay only; false,false on menus/leave
void PanelButtons(Pad& guest,bool left,bool right); // require a fresh hold for the shared screen
int MenuProgress(int seat); // P1/P2 only, 0 idle, 1..99 during a five-second Y hold
void FullMenu(); // P1 Y in personal pack: request vanilla Items while available
void SetSharedMenu(bool active, bool openBag = false);
bool SharedMenu();
void BuildTab(); // one RB tap after the game has opened Items
void Inspect(bool active); // temporarily suppress native actions during the pad test
// Game thread. 1 = host, 2..4 = guest seats. Intensity 0..1, maximum 500 ms.
// A zero argument stops that player's pulse immediately.
void Vibrate(int player, float intensity, int ms);

}  // namespace couch_input
