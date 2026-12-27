#include "couch_input.h"
#include "intro.h"

#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <intrin.h>

#include "MinHook.h"
#include "log.h"
#include "couch_home.h"
#ifdef COUCH_FOUR
#include "party_rules.h"
#endif
#if !defined(COUCH_INPUT_SELFTEST) || defined(COUCH_MENU_INTEGRATION)
#include "couch_craft.h"
#include "couch_place.h"
#endif
#ifndef COUCH_INPUT_SELFTEST
#include "couch.h"
#endif
#pragma comment(lib, "user32.lib")

namespace couch_input {
namespace {

using Read = decltype(&XInputGetState);
using Caps = decltype(&XInputGetCapabilities);
Read readPad = nullptr;
Caps capabilities = nullptr;
decltype(&XInputSetState) writePad = nullptr;
uintptr_t exeStart = 0, exeEnd = 0;
std::atomic<int> primary{-1}, shared{-1};
std::atomic<int> baseDevice{-1};  // currently assigned device behind the runner's primary slot
std::atomic<int> swapped{-1};  // map the runner's primary index to this physical pad
std::atomic<int> lostLead{-1}; // runner may read a returning pad before the game tick
// If the lead pad goes away mid-game the runner must keep seeing a valid
// controller. This stores a possible witness, never an input source.
std::atomic<int> standby{-1};
std::atomic<DWORD> generation{0};
std::atomic<bool> inspecting{false};
std::atomic<unsigned> heldOnSwap{0}, heldOnBorrow{0};
std::atomic<unsigned> bagPulse{0}, tabPulse{0};
enum class Pack { Off, Available, Open };
std::atomic<Pack> pack{Pack::Off};
std::atomic<unsigned> hostRelease{0};
std::atomic<unsigned> hostPulse{0};
std::atomic<bool> rewardPulse{false};
struct RewardInput {
    int id=0,slot=-1;
    unsigned epoch=0;
    bool ready=false;
} reward;
Pad previous, first, secondPhysical;
unsigned menuFrame=0; // A skipped panel tick invalidates a hold, even through a short fade.
int guestPhysical = -1;
#ifdef COUCH_FOUR
// Only the runner-facing masks are shared across threads. The roster,
// seat reports and spare device samples belong to the game thread.
std::atomic<bool> blockConfirm{false}, lockPair{false};
std::atomic<unsigned> confirmHeld{0};
constexpr unsigned menuKeys=XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_START |
    XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_DPAD_UP |
    XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_DOWN;
std::atomic<bool> combatLocked{false};
// Poll and the runner need independent release masks. Neither consumer
// can rearm a button held on a different physical controller.
std::atomic<unsigned> combatNative[XUSER_MAX_COUNT]{};
unsigned combatRaw[XUSER_MAX_COUNT]{};
void CombatReport(int slot,Pad& pad,bool transition=false) {
    if(slot<0 || slot>=XUSER_MAX_COUNT || !pad.connected) return;
    auto& held=combatRaw[slot];
    if(combatLocked.load()) {
        held=pad.down & menuKeys;
        combatNative[slot]=held;
    } else {
        // An unlock can run between a newer runner read and the next
        // Poll. Never rearm it from a stale cached idle game report.
        if(transition) held|=combatNative[slot].load();
        const auto mask=held;
        if(!transition) {
            combatNative[slot]&=pad.down;
            held&=pad.down;
        }
        pad.down&=~mask;
        pad.pressed&=~mask;
        pad.released&=~mask;
    }
}
void CombatNative(DWORD device,XINPUT_GAMEPAD& pad) {
    auto& held=combatNative[device];
    if(combatLocked.load()) {
        held=pad.wButtons & menuKeys;
        // Let the rescue guard see the physical A to disallow attacks
        // during assistance. GetState removes A after that guard runs.
        pad.wButtons &= ~WORD(menuKeys & ~unsigned(XINPUT_GAMEPAD_A));
    } else if(held.load()) {
        const auto mask=held.fetch_and(pad.wButtons);
        pad.wButtons &= ~WORD(mask);
    }
}
struct GuestSeat {
    Pad pad;
    int device=-1;
    unsigned held=0;
    bool guard=false;
};
// A newly active controller can be renumbered while Start is down. Resolve
// that before ClaimGuest and Extras allocate seats. Only unassigned pads
// participate. Joined players and their menu controls stay immediate.
struct JoinStarts {
    unsigned armed=0, pending=0, accepted=0;
    ULONGLONG since[XUSER_MAX_COUNT]{}, last=0;
    unsigned Sample(unsigned down,unsigned idle,bool allowed,ULONGLONG now) {
        const unsigned fresh=down & armed;
        const unsigned released=pending & idle;
        armed=idle;
        if(!allowed || (last && now-last>250)) {
            pending=accepted=0;
            last=now;
            return 0;
        }
        last=now;
        accepted&=down;
        pending=(pending & down) | fresh;
        // A short tap is valid on release. If a different unconfirmed slot
        // still reports Start, follow the continuing press instead. Multiple
        // held controllers each qualify on their own clock.
        const unsigned taps=pending?0:released;
        if(released && pending)
            coop::Log("couch: guest Start moved from mask %x to %x",released,pending);
        for(int i=0;i<XUSER_MAX_COUNT;++i) {
            const unsigned bit=1u<<i;
            if(fresh & bit) since[i]=now;
            if((pending & bit) && now-since[i]>=50) {
                pending&=~bit;
                accepted|=bit;
            }
        }
        return accepted | taps;
    }
};
struct FourInputs {
    JoinStarts joins;
    GuestSeat extra[2];
    unsigned ready=0;
    ULONGLONG scan=0;
    int pair=-1, swappedLead=-1;
    Pad spare[XUSER_MAX_COUNT];
    bool rearm=false;
} four;
bool ExtraDevice(int slot) {
    return slot>=0 && (four.extra[0].device==slot || four.extra[1].device==slot);
}
#endif
// Game-thread filters for the raw controls (the runner has separate masks).
unsigned hostHeld=0, guestHeld=0;
bool guestInPanel=false, leadSeen=false;
bool atTitle=false;
// This is an inversion of the saved controller preference, never a
// settings change. Keep the two physical seats separate from the stable
// logical slot that the world uses to identify the invited player.
struct Seats {
    int lead=-1, other=-1, preference=-1;
    bool inverted=false;
} seats;
constexpr unsigned kStickClick=XINPUT_GAMEPAD_LEFT_THUMB;
struct Consent {
    ULONGLONG sample=0, start=0;
    unsigned epoch=0;
    bool pending=false, valid=false, locked=true, accepted=false;
    bool any=false, both=false, charging=false;
    void Cancel() {locked=true;charging=false;}
} consent;
// P2 can borrow a P1-owned full menu even when a two-player exchange
// is forbidden. Track the short tap separately from a joint hold.
struct BorrowTap {
    bool active=false, native=false;
    ULONGLONG start=0;
} borrowTap;

#ifdef COUCH_INPUT_SELFTEST
bool testForeground = true;
bool testRescue = false;
ULONGLONG consentClock=0;
#endif
std::atomic<bool> inFront{true};
std::atomic<unsigned> focusEpoch{0};
std::atomic<unsigned> waitNeutral{0}, knownDevices{0};
std::atomic<unsigned> focusSticks[XUSER_MAX_COUNT]{};
std::atomic<bool> resetEdges{false};

bool Foreground() {
#ifdef COUCH_INPUT_SELFTEST
    const bool active = testForeground;
#else
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    const bool active = pid == GetCurrentProcessId();
#endif
    if (inFront.exchange(active) != active) {
        if (!active) {
#ifdef COUCH_INPUT_TEST
            if(coop::lab::choice.frame.load()) coop::lab::EndSelection();
#endif
            ++focusEpoch;
            waitNeutral |= knownDevices.load();
            resetEdges = true;
            bagPulse = tabPulse = hostPulse = 0;
            rewardPulse=false;
        }
        generation += 0x100000u;
    }
    return active;
}

bool Released(const XINPUT_GAMEPAD& g) {
    // Undocumented Guide/Share flags can persist after closing an overlay.
    // Only the ordinary controls participate in our focus and title guards.
    return !(g.wButtons & ~(kLT|kRT)) && g.bLeftTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD &&
           g.bRightTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
}
bool Neutral(const XINPUT_GAMEPAD& g) {
    auto idle = [](double x, double y, double radius) { return x*x + y*y <= radius*radius; };
    return Released(g) &&
           idle(g.sThumbLX, g.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) &&
           idle(g.sThumbRX, g.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
}

// One lane per button, trigger and stick. A held stick must cross its dead
// zone, but it doesn't prevent a fresh press on another control.
constexpr unsigned moveLane = 1u<<16, aimLane = 1u<<17;
Pad Decode(int i, const XINPUT_GAMEPAD& g);
unsigned Gestures(const Pad& p) {
    return p.down | (p.x || p.y ? moveLane : 0u) | (p.rx || p.ry ? aimLane : 0u);
}
unsigned Gestures(const XINPUT_GAMEPAD& g) { return Gestures(Decode(-1,g)); }
void Gate(std::atomic<unsigned>& held, XINPUT_GAMEPAD& g) {
    if (!held.load()) return;
    const unsigned mask=held.fetch_and(Gestures(g));
    g.wButtons &= static_cast<WORD>(~mask);
    if(mask & kLT) g.bLeftTrigger=0;
    if(mask & kRT) g.bRightTrigger=0;
    if(mask & moveLane) g.sThumbLX=g.sThumbLY=0;
    if(mask & aimLane) g.sThumbRX=g.sThumbRY=0;
}
void Gate(unsigned& held, Pad& p) {
    held &= Gestures(p);
    p.down &= ~held;
    if(held & moveLane) p.x=p.y=0;
    if(held & aimLane) p.rx=p.ry=0;
}

struct Pulse {
    UINT_PTR timer = 0;
    ULONGLONG until = 0;
};
Pulse pulses[XUSER_MAX_COUNT];

// Both WM_TIMER and Poll run on the game thread. The former still runs
// after leaving a world, the latter handles a delayed message queue.
void StopPulse(int slot) {
    auto& p = pulses[slot];
    if (!p.timer) return;
    KillTimer(nullptr, p.timer);
    p = {};
    XINPUT_VIBRATION zero{};
    if (writePad) writePad(slot, &zero);
}

void CALLBACK Expire(HWND, UINT, UINT_PTR id, DWORD) {
    for (int i = 0; i < XUSER_MAX_COUNT; ++i)
        if (pulses[i].timer == id && GetTickCount64() >= pulses[i].until) StopPulse(i);
}

#ifdef COUCH_INPUT_TEST
bool Simulated(DWORD index, XINPUT_STATE& state, bool& connected);
#endif

DWORD RawState(DWORD index, XINPUT_STATE* out) {
#ifdef COUCH_INPUT_TEST
    bool connected = false;
    if (out && Simulated(index, *out, connected))
        return connected ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
#endif
    return readPad(index, out);
}

// Muting keeps device identity intact. After focus returns, require all
// buttons and triggers to be released together. A stick must return to
// centre before *that stick* can act. Drift mustn't lock both menus.
DWORD ReadState(DWORD index, XINPUT_STATE* out) {
    const DWORD result = RawState(index, out);
    if (index >= XUSER_MAX_COUNT || !out) return result;
    const unsigned bit = 1u << index;
    if (result != ERROR_SUCCESS) {
        if (result == ERROR_DEVICE_NOT_CONNECTED) {
            knownDevices &= ~bit;
            focusSticks[index] = 0;
        }
        return result;
    }
    knownDevices |= bit;
    if (!Foreground()) waitNeutral |= bit;
    if (waitNeutral.load() & bit) {
        if (inFront.load() && Released(out->Gamepad)) {
            focusSticks[index] = Gestures(out->Gamepad) & (moveLane | aimLane);
            waitNeutral &= ~bit;
            ++generation;
        }
        out->Gamepad = {};
    } else Gate(focusSticks[index],out->Gamepad);
    return result;
}

// Only filter requests originating in Forager.exe. Calls by Steam, the mod
// and other libraries in this process must still see the actual devices.
bool Runner(void* address) {
    auto p = reinterpret_cast<uintptr_t>(address);
    return p >= exeStart && p < exeEnd;
}

void Reserve(int index) {
    int unset = -1;
    if (primary.compare_exchange_strong(unset, index)) baseDevice = index;
}

DWORD Base(DWORD index) {
    const int device = baseDevice.load();
    return device < 0 ? index : static_cast<DWORD>(device);
}

void LeadLost(DWORD device) {
    if(lostLead.exchange(int(device))!=int(device)) generation += 0x100000u;
}

DWORD WINAPI GetCaps(DWORD index, DWORD flags, XINPUT_CAPABILITIES* out) {
    if (!Runner(_ReturnAddress()) || index >= XUSER_MAX_COUNT) return capabilities(index, flags, out);
    if (primary >= 0 && static_cast<int>(index) != primary.load()) return ERROR_DEVICE_NOT_CONNECTED;
    const int replacement = swapped.load();
    const DWORD base = Base(index);
    const DWORD owner = replacement >= 0 ? static_cast<DWORD>(replacement) : base;
    auto query=[&](DWORD device)->DWORD {
#ifdef COUCH_INPUT_TEST
        bool connected = false;
        XINPUT_STATE state{};
        if (out && Simulated(device, state, connected)) {
            if (!connected) return ERROR_DEVICE_NOT_CONNECTED;
            *out = {};
            out->Type = XINPUT_DEVTYPE_GAMEPAD;
            out->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
            out->Gamepad = {0xf3ff, 255, 255, 32767, 32767, 32767, 32767};
            return ERROR_SUCCESS;
        }
#endif
        return capabilities(device, flags, out);
    };
    DWORD result=query(owner);
    if(result==ERROR_DEVICE_NOT_CONNECTED && owner!=base
#ifdef COUCH_FOUR
       && !lockPair.load()
#endif
    ) result=query(base);
    if(result==ERROR_DEVICE_NOT_CONNECTED && primary.load()==int(index)) {
        LeadLost(owner);
        const int partner=standby.load();
        if(partner>=0 && partner!=int(owner)) result=query(DWORD(partner));
    }
    if (result == ERROR_SUCCESS) {
        Reserve(index);
        if (static_cast<int>(index) != primary.load()) return ERROR_DEVICE_NOT_CONNECTED;
    }
    return result;
}

// Only the runner's view is gated. Poll reads raw controls independently
// so the pack and its navigation remain usable without moving the actor.
void HostControls(XINPUT_GAMEPAD& pad) {
#ifdef COUCH_INPUT_SELFTEST
    const bool rescue=testRescue;
#else
    const bool rescue=coop::couch::BlockRescueA();
#endif
    if(rescue) {
        // Poll still sees the raw A hold. Native gameplay must not talk,
        // buy, enter a door or swing at the fallen partner. A report that
        // stays held over the final frame remains consumed until release.
        unsigned mask=XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_DPAD_DOWN;
        if(pad.wButtons & XINPUT_GAMEPAD_A) mask|=XINPUT_GAMEPAD_X|kRT;
        hostRelease|=Gestures(pad)&mask;
        Gate(hostRelease,pad);
        return;
    }
#ifdef COUCH_FOUR
    // A native shortcut and a fighting action can share a report. Suppress
    // only the shortcuts. Triggers, aim and weapon buttons stay live.
    if(combatLocked.load()) {
        Gate(hostRelease,pad);
        return;
    }
#endif
    const Pack mode = pack.load();
    // Both sticks have a co-op meaning while walking. Never send the
    // gesture to native gameplay, or mask any ordinary solo/menu button.
    if(mode==Pack::Available)
        pad.wButtons &= ~WORD(kStickClick | XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_DOWN);
    const bool opener = mode != Pack::Off &&
        ((pad.wButtons & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_RIGHT)) ||
         ((pad.wButtons & XINPUT_GAMEPAD_A) && pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD));
    if (opener || mode == Pack::Open || hostPulse.load()) {
        hostRelease=Gestures(pad);
        pad = {};
        if (hostPulse.load() && mode != Pack::Off) pad.wButtons = XINPUT_GAMEPAD_B;
    } else {
        // Keep suppressing held A after LT releases, but allow a fresh
        // movement, aim or button without requiring a fully neutral pad.
        Gate(hostRelease,pad);
    }
}

// The Input Method screen can run before either Title or Poll. Some PCs
// have an idle virtual pad in the first slot. Let one deliberate edge pick
// a physical device while keeping the runner's logical XInput slot intact.
std::atomic<bool> picking{true};
std::atomic_flag scanning=ATOMIC_FLAG_INIT;
struct InitialPads {
    ULONGLONG nextScan=0;
    unsigned neutral=0,epoch=0;
} initial;
DWORD PickInitial(DWORD owner,XINPUT_STATE& result) {
    if(scanning.test_and_set()) return owner;
    struct Unlock { ~Unlock(){scanning.clear();} } unlock;
    const unsigned epoch=focusEpoch.load();
    if(initial.epoch!=epoch) initial={0,0,epoch};
    if(!picking.load() || !inFront.load() || (waitNeutral.load() & (1u<<owner)) ||
       focusSticks[owner].load() || baseDevice.load()!=int(owner)) return owner;
    if(!Neutral(result.Gamepad)) {
        picking=false;
        return owner;
    }
    const auto now=GetTickCount64();
    const bool discover=now>=initial.nextScan;
    if(discover) initial.nextScan=now+500;
    const unsigned known=knownDevices.load();
    unsigned neutral=0,active=0;
    int choice=-1;
    XINPUT_STATE selected{};
    for(DWORD i=0;i<XUSER_MAX_COUNT;++i) {
        const unsigned bit=1u<<i;
        if(i==owner || (!discover && !(known & bit))) continue;
        XINPUT_STATE state{};
        if(ReadState(i,&state)!=ERROR_SUCCESS || (waitNeutral.load() & bit) || focusSticks[i].load()) continue;
        if(Neutral(state.Gamepad)) { neutral|=bit; continue; }
        ++active;
        const unsigned controls=Gestures(state.Gamepad);
        if((initial.neutral & bit) &&
           (controls==XINPUT_GAMEPAD_DPAD_RIGHT || controls==XINPUT_GAMEPAD_START)) {
            choice=int(i);
            selected=state;
        }
    }
    // Chords, simultaneous requests and newly connected held buttons
    // all need a neutral sample before that controller can try again.
    initial.neutral=neutral;
    if(choice<0 || active!=1 || !inFront.load() || focusEpoch.load()!=epoch ||
       !picking.exchange(false)) return owner;
    baseDevice=choice;
    generation+=0x100000u;
    result=selected; // deliver this exact edge even for a one-poll tap
    coop::Log("couch: input method selected physical slot %lu -> %d",owner,choice);
    return DWORD(choice);
}

DWORD WINAPI GetState(DWORD index, XINPUT_STATE* out) {
    if (!Runner(_ReturnAddress()) || index >= XUSER_MAX_COUNT) return readPad(index, out);
    if (primary >= 0 && static_cast<int>(index) != primary.load()) return ERROR_DEVICE_NOT_CONNECTED;
    int guest = shared.load();
    const int replacement = swapped.load();
    const DWORD base = Base(index);
    const DWORD owner = replacement >= 0 ? static_cast<DWORD>(replacement) : base;
    DWORD device=guest >= 0 ? static_cast<DWORD>(guest) : owner;
    DWORD result = ReadState(device, out);
    // Forager forgets its primary controller after even one disconnected
    // report. Immediately fall back if the borrowed pad was unplugged.
    if (guest >= 0 && result == ERROR_DEVICE_NOT_CONNECTED) {
        guest = -1;
        if (shared.exchange(-1) >= 0) generation += 0x100000u;
        // A pending guest tab press must never reach P1 after fallback.
        tabPulse=bagPulse=0;
        device=owner;
        result = ReadState(device, out);
        if (result == ERROR_SUCCESS && out) heldOnSwap = Gestures(out->Gamepad);
    }
    if (result == ERROR_DEVICE_NOT_CONNECTED && owner != base && out
#ifdef COUCH_FOUR
        && !lockPair.load()
#endif
    ) {
        // The title screen has no gameplay Poll(). Recover there too.
        // Suppress held gestures from the controller assuming the lead.
        device=base;
        result = ReadState(device, out);
        if (result == ERROR_SUCCESS) {
            heldOnSwap = Gestures(out->Gamepad);
            if (swapped.exchange(-1) >= 0) generation += 0x100000u;
        }
    }
    if(result==ERROR_DEVICE_NOT_CONNECTED && primary.load()==int(index)) {
        LeadLost(device);
        const int partner=standby.load();
        // A single unplug report can switch Forager to mouse mode. Keep
        // one neutral logical pad only while a joined second pad is really
        // online. Poll still reports the missing owner and can recover a
        // new USB slot. Never feed P2's A or aim into P1's current menu.
        XINPUT_STATE witness{};
        if(out && partner>=0 && int(device)!=partner &&
           RawState(DWORD(partner),&witness)==ERROR_SUCCESS) {
            *out={};
            out->dwPacketNumber=generation.load();
            return ERROR_SUCCESS;
        }
    }
    if (result == ERROR_SUCCESS) {
        Reserve(index);
        if (static_cast<int>(index) != primary.load()) return ERROR_DEVICE_NOT_CONNECTED;
        if(picking.load() && guest<0 && replacement<0 && out) device=PickInitial(device,*out);
#ifdef COUCH_FOUR
        CombatNative(device,out->Gamepad);
        // Track the physical button before any menu or pack filter can
        // hide it. A vote cannot turn into a second A as control returns.
        const unsigned bit=1u<<device;
        if(!(out->Gamepad.wButtons & XINPUT_GAMEPAD_A)) confirmHeld&=~bit;
        else if(blockConfirm.load()) confirmHeld|=bit;
#endif
        if (guest >= 0) {
            out->Gamepad.wButtons &= ~(XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK);
            Gate(heldOnBorrow,out->Gamepad);
            if (bagPulse.load()) out->Gamepad.wButtons |= XINPUT_GAMEPAD_B;
            if (tabPulse.load()) out->Gamepad.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
        } else {
            if(lostLead.exchange(-1)==int(device)) {
                heldOnSwap=Gestures(out->Gamepad);
                generation+=0x100000u;
            }
            Gate(heldOnSwap,out->Gamepad);
            if (!inspecting.load()) HostControls(out->Gamepad);
            if (tabPulse.load()) out->Gamepad.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
            if (rewardPulse.load()) out->Gamepad.wButtons |= XINPUT_GAMEPAD_A;
        }
#ifdef COUCH_FOUR
        if(combatLocked.load() || blockConfirm.load() || (confirmHeld.load() & bit))
            out->Gamepad.wButtons &= ~WORD(XINPUT_GAMEPAD_A);
#endif
        if(inspecting.load() || !inFront.load() || (waitNeutral.load() & (1u << device))) out->Gamepad={};
#ifdef COUCH_INPUT_TEST
        // Do this only for the runner, after all ordinary release/focus
        // gates. An absent, blocked or non-neutral lab pad cannot confirm.
        if(!device && coop::lab::choice.phase!=coop::lab::ControllerChoice::Done){
            const auto sent=coop::lab::choice.Runner(device,
                !inspecting.load() && inFront.load() && !(waitNeutral.load() & 1u) &&
                !focusSticks[0].load() && guest<0 && replacement<0 && Neutral(out->Gamepad),
                out->Gamepad.wButtons,out->dwPacketNumber);
            if(sent==XINPUT_GAMEPAD_A) coop::Log("lab: confirmed controller after Right and release");
        }
#endif
        // A handoff is an input change even if both pads have equal packet numbers.
        out->dwPacketNumber += generation.load();
    }
    return result;
}

void Stick(SHORT sx, SHORT sy, int dead, float& x, float& y) {
    const float h = sx, v = -static_cast<float>(sy);
    const float mag = std::sqrt(h * h + v * v);
    if (mag <= dead) return;
    const float scale = (mag >= 32767 ? 1.f : (mag - dead) / (32767 - dead)) / mag;
    x = h * scale;
    y = v * scale;
}

Pad Decode(int i, const XINPUT_GAMEPAD& g) {
    Pad pad;
    pad.connected = true;
    pad.slot = i;
    // The trigger bits belong only to our decoded reports. Some drivers
    // expose extra system buttons in those reserved XInput positions.
    pad.down = g.wButtons & ~(kLT|kRT);
    if (g.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) pad.down |= kLT;
    if (g.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) pad.down |= kRT;
    Stick(g.sThumbLX, g.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE, pad.x, pad.y);
    Stick(g.sThumbRX, g.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE, pad.rx, pad.ry);
    return pad;
}

#ifdef COUCH_FOUR
// Freeze the assignment, including an earlier deliberate P1/P2 swap,
// while another guest is present. Losing a pad must never select the
// next connected controller as an automatic replacement.
void PairLock() {
    const bool extended=coop::party::Extended();
    if(extended && !lockPair.load()) {
        four.pair=secondPhysical.slot;
        four.swappedLead=swapped.load();
    } else if(!extended) {
        four.pair=four.swappedLead=-1;
        four.rearm=false;
    }
    lockPair=extended;
}

// Sample each spare once. Both P2 claim and P3/P4 join consume this same
// report. A quick tap must not be assigned to two different seats.
void Spares() {
    const auto now=GetTickCount64();
    const bool discover=now>=four.scan;
    if(discover) four.scan=now+250;
    const unsigned known=knownDevices.load();
    for(int i=0;i<XUSER_MAX_COUNT;++i) {
        four.spare[i]={};
        if(i==baseDevice.load() || i==secondPhysical.slot || i==four.pair) continue;
        if(!discover && !(known & (1u<<i)) && !ExtraDevice(i)) continue;
        XINPUT_STATE state{};
        if(readPad && ReadState(i,&state)==ERROR_SUCCESS) four.spare[i]=Decode(i,state.Gamepad);
    }
}

void ResolveJoins(bool joined,bool allowed,bool enabled) {
    constexpr unsigned start=XINPUT_GAMEPAD_START, back=XINPUT_GAMEPAD_BACK;
    Pad* candidates[XUSER_MAX_COUNT]{};
    unsigned down=0,idle=0;
    for(int i=0;i<XUSER_MAX_COUNT;++i) {
        if(i==baseDevice.load() || i==four.pair) continue;
        const bool second=i==secondPhysical.slot;
        Pad& pad=second?secondPhysical:four.spare[i];
        if(!pad.connected || (pad.down & back)) continue;
        // A released device can become spare later in this very poll.
        if(!(pad.down & start)) idle|=1u<<i;
        if((second && joined) || ExtraDevice(i)) continue;
        candidates[i]=&pad;
        if(pad.down & start) down|=1u<<i;
    }
#ifdef COUCH_INPUT_SELFTEST
    const auto now=consentClock;
#else
    const auto now=GetTickCount64();
#endif
    const unsigned confirmed=four.joins.Sample(down,idle,allowed && enabled,now);
    if(!enabled) return;
    for(int i=0;i<XUSER_MAX_COUNT;++i) if(auto* pad=candidates[i]) {
        if(confirmed & (1u<<i)) pad->down|=start;
        else pad->down&=~start;
    }
}

void Extras(bool eligible, bool guard, bool quiet) {
    constexpr unsigned start=XINPUT_GAMEPAD_START, system=start|XINPUT_GAMEPAD_BACK;
    unsigned reserved=0;
    for(int seat=3;seat<=4;++seat) {
        auto& e=four.extra[seat-3];
        if(e.device<0) continue;
        const int slot=e.device;
        const unsigned bit=1u<<slot;
        const Pad sample=four.spare[slot];
        // An unplugged actor may be awaiting a rescue. Keep its assigned
        // device while the roster retains it, and gate all held input on
        // return. Leave and declined join both release ownership.
        if(!coop::party::Joined(seat) || slot==secondPhysical.slot || slot==baseDevice.load()) {
            StopPulse(slot);
            e={};
            continue;
        }
        reserved|=bit;
        if(!sample.connected) {
            StopPulse(slot);
            e.pad={};
            continue;
        }
        if(!e.pad.connected || quiet) e.held=Gestures(sample);
        if(e.guard && !guard) e.held|=Gestures(e.pad);
        e.guard=guard;
        Pad next=sample;
        const unsigned prior=e.pad.down;
        const unsigned consumed=e.held;
        Gate(e.held,next);
        if(!quiet) {
            next.pressed=next.down & ~prior;
            next.released=prior & ~next.down & ~consumed;
        }
        CombatReport(slot,next);
        e.pad=next;
    }
    const unsigned armed=four.ready;
    four.ready=0;
    for(int slot=0;slot<XUSER_MAX_COUNT;++slot) {
        const unsigned bit=1u<<slot;
        const Pad& sample=four.spare[slot];
        if(!sample.connected || slot==secondPhysical.slot || slot==baseDevice.load() || (reserved&bit)) continue;
        // Never allow held Start from the title, a menu, a focus transfer,
        // an unplug, or a previous pairing attempt to double as a join.
        if(!quiet && !(sample.down & system)) four.ready|=bit;
        if(quiet || !eligible || guard || !(armed&bit) || (sample.down & system)!=start) continue;
        for(int seat=3;seat<=4;++seat) {
            auto& e=four.extra[seat-3];
            if(e.device>=0 || coop::party::Joined(seat)) continue;
            e.device=slot;
            e.pad={true,slot};
            e.pad.down=e.pad.pressed=start;
            e.held=Gestures(sample)&~start;
            coop::Log("couch: Start selected P%d slot %d",seat,slot);
            break;
        }
    }
}
#endif

Pad Physical() {
    Pad pad;
    if (!readPad) return pad;
    // Avoid probing empty XInput ports every frame. Once P2 is assigned,
    // keep the same device until it disconnects, even if a lower slot appears.
    static DWORD lastScan = GetTickCount() - 500;
    const DWORD now = GetTickCount();
    const bool bound = secondPhysical.connected;
    if (!bound && now - lastScan < 250) return pad;
    if (!bound) lastScan = now;
    for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (i == baseDevice.load() || (bound && i != secondPhysical.slot)) continue;
#ifdef COUCH_FOUR
        if(ExtraDevice(i) || (four.pair>=0 && i!=four.pair)) continue;
#endif
        XINPUT_STATE state{};
        if (ReadState(i, &state) != ERROR_SUCCESS) continue;
        Reserve(i);
        if (i == baseDevice.load()) continue;
        return Decode(i, state.Gamepad);
    }
    return pad;
}

// Some systems expose extra XInput pads (including idle virtual devices).
// Before joining, let Start or View choose the controller that actually
// wants to play. Either button can reach settings while co-op is disabled.
// Never remap a joined player, manual swap, menu or the primary device.
bool ClaimGuest(bool allowed,bool enabled) {
#ifndef COUCH_FOUR
    static DWORD scan=GetTickCount()-500;
#endif
    static unsigned held=0;
    const unsigned known=knownDevices.load();
    if(!allowed || !secondPhysical.connected) {
        // A button held through a menu or a previous session is not a join.
        held=known;
        return false;
    }
#ifndef COUCH_FOUR
    const DWORD now=GetTickCount();
    const bool discover=now-scan>=500;
    if(discover) scan=now;
#endif
    int choice=-1;
    Pad selected;
    const unsigned systemButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK;
    for(int i=0;i<XUSER_MAX_COUNT;++i) {
        const unsigned bit=1u<<i;
        if(i==baseDevice.load()) continue;
        if(i==secondPhysical.slot) {
            if(secondPhysical.down & systemButtons) held|=bit;
            else held&=~bit;
            continue;
        }
        // Disconnected slots can be slow to query. Check known pads every
        // frame for short taps, throttle empty-slot discovery to twice a second.
#ifdef COUCH_FOUR
        const Pad& sample=four.spare[i];
        if(!sample.connected) {held|=bit;continue;}
        const unsigned buttons=sample.down & systemButtons;
#else
        if(!discover && !(known & bit)) continue;
        XINPUT_STATE state{};
        if(ReadState(i,&state)!=ERROR_SUCCESS) { held&=~bit; continue; }
        const unsigned buttons=state.Gamepad.wButtons & systemButtons;
        const Pad sample=Decode(i,state.Gamepad);
#endif
        if(!buttons) { held&=~bit; continue; }
#ifdef COUCH_FOUR
        if(ExtraDevice(i)) {held|=bit;continue;}
#endif
        const bool start=buttons==XINPUT_GAMEPAD_START && (enabled || sample.down==buttons);
        const bool settings=sample.down==XINPUT_GAMEPAD_BACK;
        if(choice<0 && !(held & bit) && (start || settings)) {
            choice=i;
            selected=sample;
        }
        held|=bit;
    }
    // A simultaneous request on the current controller wins.
    if(choice<0 || (secondPhysical.down & systemButtons)) return false;
    coop::Log("couch: %s selected P2 slot %d instead of idle slot %d",
        selected.down & XINPUT_GAMEPAD_START ? "Start" : "View",choice,secondPhysical.slot);
    secondPhysical=selected;
    return true;
}

// A USB reconnection can receive a different XInput number. Retain the
// logical slot the game already knows and never claim the other pad.
Pad ReadBase() {
    const int old = baseDevice.load();
    if (!readPad || old < 0) return {};
    XINPUT_STATE state{};
    if (ReadState(old, &state) == ERROR_SUCCESS) return Decode(old, state.Gamepad);
#ifdef COUCH_FOUR
    if(lockPair.load()) return {};
#endif
    static DWORD scanned = GetTickCount() - 500;
    if (GetTickCount() - scanned < 250) return {};
    scanned = GetTickCount();
    for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (i == old || i == secondPhysical.slot) continue;
#ifdef COUCH_FOUR
        if(ExtraDevice(i)) continue;
#endif
        const bool existing=(knownDevices.load() & (1u<<i))!=0;
        if (ReadState(i, &state) != ERROR_SUCCESS) continue;
        // A pad already present while P1 was connected isn't a replug.
        // Wait for the original pad, a new port or an explicit takeover.
        if(existing && (state.Gamepad.wButtons & (XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK))
                         !=XINPUT_GAMEPAD_START) continue;
        heldOnSwap = Gestures(state.Gamepad);
        baseDevice = i;
        generation += 0x100000u;
        coop::Log("couch: recovered physical slot %d -> %d", old, i);
        return Decode(i, state.Gamepad);
    }
    return {};
}

#ifdef COUCH_INPUT_TEST
struct TestDevice {
    bool active = false;
    bool connected = false;
    XINPUT_STATE state{};
};

void Refresh(DWORD index, TestDevice& device) {
    wchar_t file[MAX_PATH]{};
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", file, MAX_PATH);
    if (!len || len >= MAX_PATH - 24) return;
    constexpr const wchar_t* names[]={L"\\ForagerCouchInput1.txt", L"\\ForagerCouchInput.txt",
                                     L"\\ForagerCouchInput3.txt", L"\\ForagerCouchInput4.txt"};
    wcscat_s(file, names[index]);
    HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    char data[160]{};
    DWORD bytes = 0;
    const BOOL ok = ReadFile(f, data, sizeof(data) - 1, &bytes, nullptr);
    CloseHandle(f);
    int connected = 0;
    Pad candidate;
    if (ok && sscanf_s(data, "%d %f %f %f %f %u", &connected, &candidate.x, &candidate.y,
                       &candidate.rx, &candidate.ry, &candidate.down) == 6 &&
        std::abs(candidate.x) <= 1 && std::abs(candidate.y) <= 1 &&
        std::abs(candidate.rx) <= 1 && std::abs(candidate.ry) <= 1 && candidate.down <= 65535) {
        if (connected != 0 && connected != 1) return;
        XINPUT_GAMEPAD g{};
        g.wButtons = static_cast<WORD>(candidate.down & ~(kLT | kRT));
        if (candidate.down & kLT) g.bLeftTrigger = 255;
        if (candidate.down & kRT) g.bRightTrigger = 255;
        g.sThumbLX = static_cast<SHORT>(candidate.x * 32767);
        g.sThumbLY = static_cast<SHORT>(-candidate.y * 32767);
        g.sThumbRX = static_cast<SHORT>(candidate.rx * 32767);
        g.sThumbRY = static_cast<SHORT>(-candidate.ry * 32767);
        if (!device.active || device.connected != (connected == 1) ||
            std::memcmp(&device.state.Gamepad, &g, sizeof(g)) != 0) {
            ++device.state.dwPacketNumber;
            device.state.Gamepad = g;
            device.connected = connected == 1;
            device.active = true;
        }
    }
}

bool Simulated(DWORD index, XINPUT_STATE& state, bool& connected) {
    if (index >= XUSER_MAX_COUNT) return false;
    // Keep the last complete report while a writer replaces or truncates
    // its file. Write an explicit zero report for a disconnect.
    static SRWLOCK lock = SRWLOCK_INIT;
    static TestDevice devices[XUSER_MAX_COUNT];
    AcquireSRWLockExclusive(&lock);
    TestDevice& d = devices[index];
    Refresh(index, d);
    const bool active = d.active;
    if (active) {
        Reserve(0);
        state = d.state;
        connected = d.connected;
        coop::lab::choice.Observe(index,connected && !state.Gamepad.wButtons &&
            !state.Gamepad.bLeftTrigger && !state.Gamepad.bRightTrigger &&
            !state.Gamepad.sThumbLX && !state.Gamepad.sThumbLY &&
            !state.Gamepad.sThumbRX && !state.Gamepad.sThumbRY);
    }
    ReleaseSRWLockExclusive(&lock);
    return active;
}
#endif

}  // namespace

#ifndef COUCH_INPUT_SELFTEST
bool Install() {
    exeStart = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(exeStart);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(exeStart + dos->e_lfanew);
    exeEnd = exeStart + nt->OptionalHeader.SizeOfImage;
    // This runner dynamically loads XInput 1.3. Never load a replacement DLL
    // from the working directory.
    HMODULE dll = LoadLibraryExW(L"xinput1_3.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) {
        coop::Log("couch: system xinput1_3 unavailable");
        return false;
    }
    void* state = reinterpret_cast<void*>(GetProcAddress(dll, "XInputGetState"));
    void* caps = reinterpret_cast<void*>(GetProcAddress(dll, "XInputGetCapabilities"));
#ifndef COUCH_INPUT_TEST
    // Keep the game and Steam's native vibration paths untouched. Only
    // send short mod pulses to the actual physical owner of the actor.
    writePad = reinterpret_cast<decltype(writePad)>(GetProcAddress(dll, "XInputSetState"));
#endif
    if (!state || !caps) return false;
    MH_STATUS status = MH_CreateHook(state, reinterpret_cast<void*>(&GetState), reinterpret_cast<void**>(&readPad));
    if (status == MH_OK) {
        status = MH_CreateHook(caps, reinterpret_cast<void*>(&GetCaps), reinterpret_cast<void**>(&capabilities));
        if (status != MH_OK) {
            MH_RemoveHook(state);
            readPad = nullptr;
        }
    }
    coop::Log("couch: xinput routing %s", MH_StatusToString(status));
    return status == MH_OK;
}
#endif

int StartupPad() {
    // Don't infer readiness from capabilities. Require the runner's reserved
    // slot and an actual neutral report. Respect manual input on ANY pad,
    // including the unexposed ones behind an idle first controller.
    const int slot=primary.load(), device=baseDevice.load();
    if(!readPad || slot<0 || slot>=XUSER_MAX_COUNT || device<0 || device>=XUSER_MAX_COUNT ||
       !picking.load() || swapped>=0 || shared>=0 || inspecting.load() || !Foreground()) return -1;
    const auto epoch=focusEpoch.load();
    for(DWORD i=0;i<XUSER_MAX_COUNT;++i) {
        XINPUT_STATE state{};
        const DWORD status=RawState(i,&state);
        if(status==ERROR_DEVICE_NOT_CONNECTED && int(i)!=device) continue;
        if(status!=ERROR_SUCCESS || !Neutral(state.Gamepad) ||
           (waitNeutral.load() & (1u<<i)) || focusSticks[i].load()) return -1;
    }
    return picking.load() && primary==slot && baseDevice==device &&
           inFront.load() && focusEpoch.load()==epoch ? slot : -1;
}

void Inspect(bool active) {
#ifdef COUCH_FOUR
    if(active && combatLocked.load()) return;
#endif
    if (active) hostPulse = 0;
    if(inspecting.exchange(active)!=active) {
        if(!active) {
            hostHeld |= Gestures(first);
            heldOnSwap=hostHeld;
        }
        generation+=0x100000u;
    }
}

void Title() {
#ifdef COUCH_FOUR
    CombatLock(false);
    BlockConfirm(false);
    lockPair=false;
    for(const auto& e:four.extra) if(e.device>=0) StopPulse(e.device);
    four={};
#endif
    if(picking.load()) picking=false;
    Reward(0);
    Personal(false,false);
    standby=-1;
    seats={};
    consent={};
    borrowTap={};
    // Controller exchange belongs to the joined party only. Menus and
    // solo gameplay always use the controller that started the world.
    if(swapped.exchange(-1)>=0) {
        heldOnSwap=Gestures(previous);
        hostRelease=0;
        generation+=0x100000u;
    }
    // Poll() isn't called at the title screen. Remember pre-existing pads
    // so a replug on a new XInput slot doesn't steal a teammate's device.
    static unsigned others = 0, starts = 0;
    static DWORD scanned = GetTickCount() - 300;
    if (!Foreground() || !readPad || baseDevice < 0 || swapped >= 0) {
        atTitle=false;
        return;
    }
    const DWORD now = GetTickCount();
    // The first XInput slot may be an idle virtual controller. At the
    // title a clean Start edge on another pad can deliberately claim P1.
    // Poll connected pads every frame for taps, empty slots infrequently.
    const bool arriving=!atTitle, discover=arriving || now-scanned>=250;
    if(discover) scanned = now;
    const int old = baseDevice.load();
    XINPUT_STATE state{};
    const DWORD status = ReadState(old, &state);
    if (status != ERROR_SUCCESS && status != ERROR_DEVICE_NOT_CONNECTED) return;
    const bool idle=status==ERROR_DEVICE_NOT_CONNECTED ||
                    (Neutral(state.Gamepad) && !(waitNeutral.load() & (1u<<old)));
    if(arriving) {
        starts=0;
        others=knownDevices.load() & ~(1u<<old);
        atTitle=true;
    }
    unsigned connected = 0, down = 0;
    int replacement = -1, request = -1, requests=0;
    for (int i=0; i<XUSER_MAX_COUNT; ++i) {
        const unsigned bit = 1u << i;
        if (i == old || (!discover && !(knownDevices.load() & bit)) ||
            ReadState(i, &state) != ERROR_SUCCESS) continue;
        connected |= bit;
        const auto controls=Gestures(state.Gamepad);
        if(controls & XINPUT_GAMEPAD_START) down|=bit;
        if(!arriving && !(starts & bit) && controls==XINPUT_GAMEPAD_START) {
            request=i;
            ++requests;
        }
        if (i == secondPhysical.slot || (others & bit)) continue;
        if (replacement < 0 && Neutral(state.Gamepad) && !(waitNeutral.load() & bit)) replacement = i;
    }
    starts=down;
    if(requests==1 && idle) {
        // Keep the runner's logical slot. The next runner poll sees
        // Start on that same slot, including for the input-mode picker.
        replacement=request;
        if(status==ERROR_SUCCESS) connected|=1u<<old;
    } else {
        if (status == ERROR_SUCCESS) {
            others = connected;
            return;
        }
        others &= connected;
        if (replacement < 0) return;
        // Recheck the old owner before committing an assignment.
        if (ReadState(old, &state) != ERROR_DEVICE_NOT_CONNECTED) return;
    }
    baseDevice = replacement;
    others = connected & ~(1u << replacement);
    lostLead=-1;
    heldOnSwap=hostRelease=hostHeld=0;
    if(secondPhysical.slot==replacement) secondPhysical={};
    generation += 0x100000u;
    coop::Log("couch: title selected physical slot %d -> %d", old, replacement);
}

Pad Poll(bool guestPanelOpen,bool guestJoined,bool nativeMenu) {
    ++menuFrame;
    if(picking.load()) picking=false;
    atTitle=false;
    if(rewardPulse.exchange(false)) ++generation;
    const bool active = Foreground();
    auto tick = [](std::atomic<unsigned>& value) {
        unsigned old = value.load();
        if (old && value.compare_exchange_strong(old, old-1) && old == 1) ++generation;
    };
    tick(bagPulse);
    tick(tabPulse);
    tick(hostPulse);
#ifdef COUCH_FOUR
    PairLock();
#endif
    Pad base = ReadBase();
    // When the primary is missing, let ReadBase own discovery. Don't
    // silently turn its replacement into a second player on the next tick.
    if (base.connected || secondPhysical.connected || primary < 0) secondPhysical = Physical();
    const int index = baseDevice.load();
    auto& config = coop::home::Config();
#ifdef COUCH_FOUR
    Spares();
    ResolveJoins(guestJoined,active && base.connected && !guestPanelOpen && !nativeMenu &&
        !SharedMenu() && !inspecting.load() && !resetEdges.load() && !blockConfirm.load(),config.enabled!=0);
#endif
    const bool claimed=ClaimGuest(
#ifdef COUCH_FOUR
        !lockPair.load() &&
#endif
        !guestJoined && !guestPanelOpen && !SharedMenu() &&
        !inspecting.load() && active && base.connected && swapped.load()<0,config.enabled!=0);
    const bool joined=guestJoined && config.enabled && base.connected && secondPhysical.connected;
    const bool stable=joined && seats.lead==base.slot && seats.other==secondPhysical.slot &&
                      seats.preference==config.swap;
    if(!stable) {
        seats={};
        consent={};
        borrowTap={};
        if(joined) seats={base.slot,secondPhysical.slot,config.swap,false};
    }
    // With swapped roles the physical base is P2. Dropping out when
    // that pad is unplugged must not also strand the still-connected
    // lead. Return solo control to the base as soon as it is back.
    const bool waitingForBase=!base.connected && secondPhysical.connected &&
                              swapped.load()==secondPhysical.slot;
    const bool exchange=guestJoined && ((config.swap!=0)!=seats.inverted);
    const int replacement =
#ifdef COUCH_FOUR
                            lockPair.load() ? four.swappedLead :
#endif
                            (exchange || waitingForBase) && config.enabled &&
                            secondPhysical.connected ? secondPhysical.slot : -1;
    const bool changed = swapped.exchange(replacement) != replacement;
    // Both pads receive the same acknowledgement on a completed hold.
    // The following tick flips assignments but must not cut both pulses
    // short. Any other handoff still stops feedback on the old pad.
    const bool paired=stable && consent.accepted && pulses[base.slot].timer &&
                      pulses[secondPhysical.slot].timer;
    consent.accepted=false;
    const auto now = GetTickCount64();
    for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
        bool displaced=(changed && !paired) || (base.slot!=i && secondPhysical.slot!=i);
#ifdef COUCH_FOUR
        if(ExtraDevice(i)) displaced=false;
#endif
        if (pulses[i].timer && (!active || now >= pulses[i].until || displaced ||
            !config.rumble || !config.enabled)) StopPulse(i);
    }
    if (changed) {
        generation += 0x100000u;
        coop::Log("couch: primary mapped to physical slot %d", replacement >= 0 ? replacement : index);
    }
    Pad next = replacement >= 0 ? secondPhysical : base;
    Pad current = replacement >= 0 ? base : secondPhysical;
    int partner=guestJoined && config.enabled && current.connected ? current.slot : -1;
#ifdef COUCH_FOUR
    if(partner<0 && config.enabled) {
        for(int seat=3;seat<=4;++seat) {
            const int slot=four.extra[seat-3].device;
            if(coop::party::Joined(seat) && slot>=0 && four.spare[slot].connected) {
                partner=slot;
                break;
            }
        }
    }
#endif
    standby=partner;
    const bool newLead=changed || (leadSeen && next.connected && next.slot!=first.slot);
    if(next.connected) leadSeen=true;
    if(newLead) heldOnSwap=hostHeld=Gestures(next);
    Gate(hostHeld,next);
    const bool guestChanged=changed || current.slot!=guestPhysical;
    // A reconnected P2 can join immediately with Start. On an in-place
    // swap, neither pad may act on a gesture belonging to its previous role.
    constexpr unsigned systemButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK;
    if(guestChanged) {
        guestHeld=Gestures(current) & (previous.connected && !claimed ? ~0u : ~systemButtons);
    } else if(guestInPanel && !guestPanelOpen && !SharedMenu() && !inspecting.load()) {
        guestHeld |= Gestures(previous) & ~systemButtons;
    }
    guestInPanel=guestPanelOpen || SharedMenu() || inspecting.load();
#ifdef COUCH_FOUR
    if(lockPair.load()) {
        if(!current.connected) four.rearm=true;
        else if(four.rearm) {
            guestHeld|=Gestures(current);
            four.rearm=false;
        }
    }
#endif
    const unsigned consumed=guestHeld;
    Gate(guestHeld,current);
    guestPhysical = current.slot;
    // Expose a stable logical P2 id so exchanging the two controllers
    // doesn't trigger a leave or discard the current character.
    if (current.connected) current.slot =
#ifdef COUCH_FOUR
        lockPair.load() ? four.pair :
#endif
        secondPhysical.slot;
    const unsigned priorFirst = newLead ? next.down : first.down;
    next.pressed = next.down & ~priorFirst;
    next.released = priorFirst & ~next.down;
    first = next;
    if (changed || current.slot != previous.slot) {
        SetSharedMenu(false);
        coop::Log("couch: primary slot %d, second slot %d (-1 absent)", primary.load(), current.slot);
    }
    const unsigned prior = changed && previous.connected ? current.down :
                           current.slot == previous.slot ? previous.down : 0;
    current.pressed = current.down & ~prior;
    current.released = prior & ~current.down & ~consumed;
    const bool quiet=resetEdges.exchange(false) || !active;
    if (quiet) {
        first.pressed = first.released = current.pressed = current.released = 0;
    }
#ifdef COUCH_FOUR
    CombatReport(first.slot,first);
    CombatReport(guestPhysical,current);
#endif
    // Sample both controls on the same tick, including any physical
    // gestures still suppressed by a menu exit or assignment change.
    // Never count an unchecked tick, a focus transfer or a long stall.
#ifdef COUCH_INPUT_SELFTEST
    const auto clock=consentClock;
#else
    const auto clock=now;
#endif
    const auto epoch=FocusEpoch();
    const unsigned lead=Gestures(first)|hostHeld;
    const unsigned follower=Gestures(current)|guestHeld;
    const bool playing=stable && !changed && !guestInPanel && !nativeMenu && active &&
        pack.load()==Pack::Available && !hostPulse && !bagPulse && !tabPulse;
    const bool interrupted=epoch!=consent.epoch || clock-consent.sample>250;
    if(!playing || consent.pending || interrupted)
        consent.Cancel();
    consent.sample=clock;
    consent.epoch=epoch;
    consent.pending=true;
    consent.any=((lead|follower)&kStickClick)!=0;
    consent.both=(lead&follower&kStickClick)!=0;
    consent.valid=playing && !hostHeld && !guestHeld && !((lead|follower)&~kStickClick);
    // A native close can leave Pack::Off for another tick. A joint L3
    // beginning during that fade must never fall through to a single
    // handoff. Only a short P2 tap released in the same context borrows.
    // Keep Tools, the tester and returning already-borrowed controls
    // immediate. Suppress the press even if consent isn't armed yet.
    const bool reserve=
#ifdef COUCH_FOUR
        !combatLocked.load() &&
#endif
        joined && !SharedMenu() && !inspecting.load() &&
                       (!guestPanelOpen || nativeMenu);
    const bool clear=reserve && stable && !changed && active && !guestHeld &&
                     !(lead&kStickClick) && !(follower&~kStickClick);
    if(reserve && (current.pressed & kStickClick)) {
        current.pressed&=~kStickClick;
        borrowTap={clear,nativeMenu,clock};
    } else if(borrowTap.active) {
        if(!clear || interrupted || clock-borrowTap.start>=700 || borrowTap.native!=nativeMenu) {
            borrowTap={};
        } else if(current.released & kStickClick) {
            current.pressed|=kStickClick;
            current.released&=~kStickClick;
            borrowTap={};
        }
    }
#ifdef COUCH_FOUR
    const bool entering=(current.pressed & XINPUT_GAMEPAD_START) && !(current.down & XINPUT_GAMEPAD_BACK);
    const bool open=config.enabled && first.connected && current.connected &&
                    (coop::party::Joined(2) || entering) && !guestPanelOpen && !blockConfirm.load();
    Extras(open,nativeMenu || SharedMenu() || inspecting.load(),quiet);
    if(blockConfirm.load()) {
        if(first.connected && (first.down&XINPUT_GAMEPAD_A)) confirmHeld|=1u<<first.slot;
        if(current.connected && (current.down&XINPUT_GAMEPAD_A)) confirmHeld|=1u<<guestPhysical;
    }
#endif
    previous = current;
    return current;
}

int Exchange(bool allowed) {
#ifdef COUCH_FOUR
    if(combatLocked.load() || lockPair.load() || four.extra[0].device>=0 || four.extra[1].device>=0) allowed=false;
#endif
    if(!consent.pending) return 0;
    consent.pending=false;
    if(!allowed || !consent.valid || !inFront.load() || FocusEpoch()!=consent.epoch ||
       SharedMenu() || inspecting.load() || pack.load()!=Pack::Available) {
        consent.Cancel();
        return 0;
    }
    if(!consent.any) {
        consent.locked=consent.charging=false;
        return 0;
    }
    if(consent.locked) return 0;
    if(!consent.both) {
        if(consent.charging) consent.Cancel();
        return 0;
    }
    if(!consent.charging) {
        consent.charging=true;
        consent.start=consent.sample;
    }
    const auto elapsed=consent.sample-consent.start;
    if(elapsed<1200) return (std::max)(1,int(elapsed/12));
    consent.Cancel();
    seats.inverted=!seats.inverted;
    consent.accepted=true;
    coop::Log("couch: both pads agreed to exchange controls, temporary inversion=%d",int(seats.inverted));
    return 100;
}

const Pad& Primary() { return first; }
#ifdef COUCH_FOUR
const Pad& Extra(int seat) {
    static const Pad absent{};
    return seat==3 || seat==4 ? four.extra[seat-3].pad : absent;
}
void BlockConfirm(bool active) {
    if(blockConfirm.exchange(active)!=active) ++generation;
}
void CombatLock(bool active) {
    if(combatLocked.exchange(active)==active) return;
    if(active) {
        // A pending B/RB pulse or borrowed controller cannot reach a
        // fight. Revoke the lend without gating movement on the host.
        shared=-1;
        heldOnBorrow=0;
        if(pack.exchange(Pack::Off)==Pack::Open || hostPulse.load()) hostRelease=0;
        inspecting=false;
        hostPulse=bagPulse=tabPulse=0;
        rewardPulse=false;
        consent.Cancel();
        borrowTap={};
    }
    // A lock can begin or end after Poll. Consume the matching sample on
    // both boundaries, including an A+B frame on the last boss hit.
    CombatReport(first.slot,first,true);
    CombatReport(guestPhysical,previous,true);
    for(auto& e:four.extra) CombatReport(e.device,e.pad,true);
    generation+=0x100000u;
}
#endif
#ifdef COUCH_INPUT_TEST
bool LabFocused() { return inFront.load() && !waitNeutral.load(); }
#endif

unsigned FocusEpoch() {return focusEpoch.load();}
void Reward(int instance) {
    if(instance<=0) {
        if(reward.id) {
            hostRelease|=first.down & XINPUT_GAMEPAD_A;
            hostHeld|=first.down & XINPUT_GAMEPAD_A;
            // Poll has already sampled P1 for this tick. Drop the closing
            // press and its release before the personal panel reads Primary.
            first.down&=~unsigned(XINPUT_GAMEPAD_A);
            first.pressed&=~unsigned(XINPUT_GAMEPAD_A);
            first.released&=~unsigned(XINPUT_GAMEPAD_A);
            reward={};
        }
        if(rewardPulse.exchange(false)) ++generation;
        return;
    }
    // P1's native report remains authoritative. Never transfer either
    // controller, or repeat a press held from the chest or a prior award.
    const unsigned epoch=FocusEpoch();
    const bool clear=previous.connected && first.connected && !inspecting.load() &&
                     !SharedMenu() && !guestHeld && inFront.load() && guestPhysical>=0 &&
                     !(waitNeutral.load() & (1u<<guestPhysical));
    const bool same=instance==reward.id && guestPhysical==reward.slot && epoch==reward.epoch;
    const unsigned input=Gestures(previous);
    const bool hostA=(first.down & XINPUT_GAMEPAD_A)!=0;
    if(clear && same && reward.ready && !hostA && previous.pressed==XINPUT_GAMEPAD_A &&
       input==XINPUT_GAMEPAD_A) {
        // All reads during this single game tick see one ordinary A.
        // Let the native animation decide when the reward can advance.
        rewardPulse=true;
        ++generation;
        coop::Log("couch: P2 confirmed item reward %d",instance);
    }
    reward={instance,guestPhysical,epoch,clear && !input && !hostA};
}
void GuardHostAction() {
    // An A held over entry to a native screen must not choose the first option.
    hostRelease|=first.down & XINPUT_GAMEPAD_A;
    ++generation;
}
void GuardGuestExit() {
#ifdef COUCH_FOUR
    const int seat=coop::party::Seat();
    if(seat==3 || seat==4) {
        four.extra[seat-3].guard=true;
        return;
    }
#endif
    guestInPanel=true;
}
void Personal(bool available, bool open) {
#ifdef COUCH_FOUR
    if(combatLocked.load()) return;
#endif
    const Pack target = !available ? Pack::Off : open ? Pack::Open : Pack::Available;
    if (!available && hostPulse.exchange(0)) ++generation;
    const Pack old = pack.exchange(target);
    if (old == target) return;
    if (old == Pack::Open) hostRelease |= Gestures(first);
    ++generation;
}

// Inspect press edges only after Poll has tracked the physical reports.
// A Y held from opening P2's own pack must never initiate a shared menu.
namespace {
constexpr ULONGLONG menuDuration=5000;
constexpr ULONGLONG menuSampleLimit=250;
struct MenuHold {
    ULONGLONG elapsed=0,sample=0;
    int slot=-1;
    unsigned epoch=0;
    int Progress() const {
        return slot<0?0:(std::max)(1,int(elapsed*100/menuDuration));
    }
    void Step(Pad& p,bool open,unsigned focus,ULONGLONG time,bool allowed=true) {
        if(!open || !p.connected) { *this={};return; }
        constexpr unsigned key=XINPUT_GAMEPAD_Y;
        const bool begin=p.pressed==key;
        const bool alone=p.down==key;
        if((p.down|p.pressed|p.released)&key) {
            // A concurrent confirm must never leak to a purchase underneath Y.
            constexpr unsigned keep=XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_START;
            p.pressed &= keep;
            p.down &= keep|key;
        }
        if(!alone || !allowed) { *this={};return; }
        if(begin) {elapsed=0;sample=time;slot=p.slot;epoch=focus;return;}
        if(slot<0 || p.slot!=slot || epoch!=focus) {*this={};return;}
        const auto gap=time-sample;
        sample=time;
        // A hitch can happen while the pad and panel stay active. Pause
        // the countdown until fresh samples arrive. Never count the hitch
        // itself as held time or require a release to recover from it.
        if(gap<=menuSampleLimit) elapsed+=gap;
        if(elapsed>=menuDuration) {
            p.pressed|=key;
            *this={};
        }
    }
};
MenuHold menuHolds[2];
unsigned menuSample=0;
#ifdef COUCH_FOUR
unsigned menuRoster=0;
#endif
bool PanelAllowsMenu(int seat){
#if defined(COUCH_INPUT_SELFTEST) && !defined(COUCH_MENU_INTEGRATION)
    (void)seat; // The standalone input fixture has no world or panels.
    return true;
#else
    return !coop::couch_place::Active(seat) && !coop::couch_craft::BlocksFullMenu(seat);
#endif
}
bool MenuAllowed(){
#ifdef COUCH_FOUR
    if(combatLocked.load() || blockConfirm.load() || coop::party::Fallen() ||
       coop::party::Voting() || coop::party::Fighting()) return false;
#endif
    return inFront.load() && !inspecting.load() && !SharedMenu();
}
} // namespace

int MenuProgress(int seat){
    if((seat!=1 && seat!=2) || menuFrame!=menuSample || !MenuAllowed()) return 0;
#ifdef COUCH_FOUR
    if(menuRoster!=coop::party::revision) return 0;
#endif
    const auto& hold=menuHolds[seat-1];
    return hold.slot>=0 && hold.epoch==FocusEpoch() && PanelAllowsMenu(seat)?hold.Progress():0;
}
void PanelButtons(Pad& guest,bool left,bool right) {
    bool interrupted=menuFrame-menuSample!=1;
    menuSample=menuFrame;
#ifdef COUCH_FOUR
    interrupted|=menuRoster!=coop::party::revision;
    menuRoster=coop::party::revision;
#endif
    if(interrupted) menuHolds[0]=menuHolds[1]={};
#ifdef COUCH_INPUT_SELFTEST
    const auto now=consentClock;
#else
    const auto now=GetTickCount64();
#endif
    const auto focus=FocusEpoch();
    // Only one warning may claim the screen. Keep the first caller
    // through completion, with P1 breaking a same-tick tie. The other
    // pad can still use its own panel or cancel the local action.
    const bool allowed=!interrupted && MenuAllowed();
    const bool guestFirst=menuHolds[1].Progress()!=0;
    bool taken=false;
    auto step=[&](int i,Pad& pad,bool open){
        // Unsupported panels still consume Y chords. They cannot start
        // a countdown, block the other caller or carry a hold to Browse.
        menuHolds[i].Step(pad,open,focus,now,open && allowed && !taken && PanelAllowsMenu(i+1));
        if(open && (menuHolds[i].Progress() || (pad.pressed & XINPUT_GAMEPAD_Y))) taken=true;
    };
    if(guestFirst) step(1,guest,right);
    step(0,first,left);
    if(!guestFirst) step(1,guest,right);
}

void FullMenu() {
#ifdef COUCH_FOUR
    if(combatLocked.load()) return;
#endif
    if (pack.load() == Pack::Off || SharedMenu() || inspecting.load() || !Foreground() || !first.connected) return;
    hostRelease |= Gestures(first);
    hostPulse = 4;
    ++generation;
}

void SetSharedMenu(bool active, bool openBag) {
#ifdef COUCH_FOUR
    if(combatLocked.load()) active=openBag=false;
#endif
    if (active) hostPulse = 0;
    bagPulse = openBag ? 4u : 0u;
    tabPulse = 0;
    const int target = active && previous.connected ? guestPhysical : -1;
    // The full-map shortcut must never treat its opener as confirmation.
    // A manual borrow may use B immediately, as before.
    heldOnBorrow = target < 0 ? 0u : (Gestures(previous) | guestHeld) &
        (openBag ? ~0u : ~unsigned(XINPUT_GAMEPAD_B));
    if (shared.exchange(target) != target) {
        if (target < 0) heldOnSwap = Gestures(first) | hostHeld;
        generation += 0x100000u;
        coop::Log("couch: native controls assigned to p%d", target >= 0 ? 2 : 1);
    }
}

bool SharedMenu() { return shared.load() >= 0; }
void BuildTab() {
#ifdef COUCH_FOUR
    if(combatLocked.load()) return;
#endif
    if (!bagPulse.load() && !hostPulse.load() && !inspecting.load() && Foreground()) {
        tabPulse = 4;
        ++generation;
    }
}

void Vibrate(int player, float intensity, int ms) {
    const int slot = player == 1 ? first.slot : player == 2 ? guestPhysical :
#ifdef COUCH_FOUR
        Extra(player).slot;
#else
        -1;
#endif
    if (slot < 0 || slot >= XUSER_MAX_COUNT) return;
    const auto& config = coop::home::Config();
#ifdef COUCH_FOUR
    if(coop::party::Valid(player)) intensity*=config.personal[player-1].vibration*.5f;
#endif
    if (!Foreground() || !config.enabled || !config.rumble || !std::isfinite(intensity) || intensity <= 0 || ms <= 0) {
        StopPulse(slot);
        return;
    }
    intensity = (std::min)(1.f, intensity);
    ms = (std::min)(500, ms);
#ifdef COUCH_INPUT_TEST
    coop::Log("couch: simulated pulse p%d slot=%d strength=%.2f ms=%d", player, slot, intensity, ms);
#endif
    if (!writePad) return;
    auto& pulse = pulses[slot];
    if (!pulse.timer) pulse.timer = SetTimer(nullptr, 0, 15, Expire);
    if (!pulse.timer) return;  // never start a motor without a stop timer
    pulse.until = GetTickCount64() + ms;
    XINPUT_VIBRATION vibration{static_cast<WORD>(intensity * 50000.f),
                                static_cast<WORD>(intensity * 65535.f)};
    if (writePad(slot, &vibration) != ERROR_SUCCESS) StopPulse(slot);
}

}  // namespace couch_input

// Standalone x86 regression test, no game or physical XInput calls.
// cl /std:c++17 /EHsc /Gy /DCOUCH_INPUT_SELFTEST /I..\third_party\minhook\include
//    ..\src\couch_input.cpp /link /OPT:REF
#if defined(COUCH_INPUT_SELFTEST) && !defined(COUCH_MENU_INTEGRATION)
#ifdef COUCH_FOUR
#include "couch_filter.h"
#endif
#include <cassert>
#include <cstdlib>
// Keep a failing build non-interactive when running in the background.
#undef assert
#define assert(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while(false)
namespace coop {
void Log(const char*, ...) {}
home::Settings& home::Config() { static home::Settings c; return c; }
}
namespace {
XINPUT_GAMEPAD reports[4]{};
bool plugged[4] = {true,true,false,false};
unsigned reads[4]{};
XINPUT_VIBRATION motors[4]{};
DWORD WINAPI FakeRead(DWORD device, XINPUT_STATE* out) {
    if(device<4) ++reads[device];
    if (device >= 4 || !plugged[device]) return ERROR_DEVICE_NOT_CONNECTED;
    *out = {1, reports[device]};
    return ERROR_SUCCESS;
}
DWORD WINAPI FakeCaps(DWORD device, DWORD, XINPUT_CAPABILITIES* out) {
    if (device >= 4 || !plugged[device]) return ERROR_DEVICE_NOT_CONNECTED;
    *out={};
    out->Type=XINPUT_DEVTYPE_GAMEPAD;
    out->SubType=XINPUT_DEVSUBTYPE_GAMEPAD;
    return ERROR_SUCCESS;
}
DWORD WINAPI FakeWrite(DWORD device, XINPUT_VIBRATION* out) {
    assert(device < 4);
    motors[device] = *out;
    return ERROR_SUCCESS;
}
}
#ifndef COUCH_HIDDEN_TEST
int main() {
    using namespace couch_input;
    exeEnd = UINTPTR_MAX;
    readPad = FakeRead;
    capabilities = FakeCaps;
    writePad = FakeWrite;
    {
        assert(StartupPad()==-1); // no runner slot
        Reserve(2);
        assert(StartupPad()==-1); // device absent
        plugged[2]=true;
        assert(StartupPad()==2);
        reports[1].wButtons=XINPUT_GAMEPAD_START;
        assert(StartupPad()==-1);
        reports[1]={};
        reports[2].bLeftTrigger=180;
        assert(StartupPad()==-1);
        reports[2]={};
        reports[2].sThumbRX=26000;
        assert(StartupPad()==-1);
        reports[2]={};
        reports[2].sThumbLX=400; // harmless stick drift
        assert(StartupPad()==2);
        reports[2]={};
        waitNeutral=4;
        assert(StartupPad()==-1);
        waitNeutral=0;
        testForeground=false;
        assert(StartupPad()==-1);
        testForeground=true;
        assert(Foreground());
        picking=false;
        assert(StartupPad()==-1);
        picking=true;
        XINPUT_STATE report{};
        assert(GetState(2,&report)==ERROR_SUCCESS && Neutral(report.Gamepad));
        assert(StartupPad()==2 && GetState(2,&report)==ERROR_SUCCESS && Neutral(report.Gamepad));
        primary=baseDevice=-1;
        plugged[2]=false;
        initial={};knownDevices=0;focusEpoch=0;resetEdges=false;generation=0;
        for(auto& count:reads) count=0;
        puts("PASS startup requires a foreground neutral controller, respects other pads and sends no buttons");
    }
    Reserve(0);
    {
        constexpr WORD right=XINPUT_GAMEPAD_DPAD_RIGHT,start=XINPUT_GAMEPAD_START;
        const auto read=[]() {
            XINPUT_STATE state{};
            assert(GetState(0,&state)==ERROR_SUCCESS);
            return state;
        };
        auto idle=[&]() {assert(Neutral(read().Gamepad) && baseDevice==0);};
        auto restart=[]() {
            for(auto& report:reports) report={};
            initial={};picking=true;baseDevice=0;knownDevices=0;
        };
        plugged[2]=plugged[3]=true;
        reports[2].wButtons=right;idle();idle(); // already held on first scan
        reports[2]={};idle();
        reports[2].wButtons=XINPUT_GAMEPAD_A;idle();
        reports[2].wButtons=right|start;idle();
        reports[2].wButtons=start;idle(); // releasing one button isn't a fresh request
        reports[2]={};idle();
        reports[2].sThumbRX=26000;idle();
        reports[2].wButtons=right;idle();
        reports[2]={};idle();
        reports[2].wButtons=start;reports[2].bLeftTrigger=200;idle();
        reports[2]={};idle();
        reports[2].wButtons=right;reports[3].wButtons=start;idle();
        reports[3]={};idle();reports[2]={};idle();
        const auto packet=read().dwPacketNumber;
        reports[2].wButtons=right;
        const auto picked=read();
        assert(picked.Gamepad.wButtons==right && picked.dwPacketNumber!=packet);
        assert(!picking && baseDevice==2 && primary==0);
        XINPUT_STATE hidden{};
        assert(GetState(2,&hidden)==ERROR_DEVICE_NOT_CONNECTED);
        reports[2]={};reports[0].wButtons=start;
        assert(Neutral(read().Gamepad) && baseDevice==2);
        reports[2].wButtons=XINPUT_GAMEPAD_A;
        assert(read().Gamepad.wButtons==XINPUT_GAMEPAD_A);
        puts("PASS input picker accepts one fresh Right from slot 2 on logical 0, ignoring held, mixed and competing input");

        restart();plugged[3]=false;idle();
        const unsigned scans=reads[3];
        initial.nextScan=~0ull;
        idle();idle();assert(reads[3]==scans);
        plugged[3]=true;reports[3].wButtons=start;initial.nextScan=0;idle();
        reports[3]={};idle();
        testForeground=false;reports[3].wButtons=start;idle();
        testForeground=true;idle();
        reports[3]={};idle();
        reports[3].wButtons=start;
        assert(read().Gamepad.wButtons==start && baseDevice==3 && primary==0 && !picking);
        puts("PASS empty ports are throttled, replug and focus require release, then Start reaches the input picker");

        restart();idle();
        reports[0].wButtons=XINPUT_GAMEPAD_A;reports[2].wButtons=right;
        assert(read().Gamepad.wButtons==XINPUT_GAMEPAD_A && !picking);
        reports[0]=reports[2]={};idle();reports[2].wButtons=right;idle();
        restart();idle();Title();assert(!picking);
        reports[2].wButtons=right;idle();
        restart();resetEdges=false;plugged[2]=plugged[3]=false;
        puts("PASS primary input and Title each permanently close the initial picker");
    }
    reports[1].wButtons = XINPUT_GAMEPAD_START;
    assert(Poll().pressed == XINPUT_GAMEPAD_START);
    assert(!picking && baseDevice==0);
    assert(Poll().pressed == 0);
    XINPUT_STATE out{};
    assert(GetState(1,&out) == ERROR_DEVICE_NOT_CONNECTED);
    assert(GetState(0,&out) == ERROR_SUCCESS && !out.Gamepad.wButtons);
    auto native = [&]() {
        assert(GetState(0,&out) == ERROR_SUCCESS);
        return out.Gamepad;
    };
    {
        constexpr WORD ok=XINPUT_GAMEPAD_A;
        auto prize=[&](int instance,WORD buttons) {
            reports[1].wButtons=buttons;
            auto pad=Poll(instance>0,true,instance>0);
            Reward(instance);
            return pad;
        };
        prize(1001,ok);assert(Neutral(native()));
        prize(1001,0);prize(1001,ok);
        assert(native().wButtons==ok && native().wButtons==ok);
        prize(1001,ok);assert(Neutral(native()));
        prize(1002,ok);assert(Neutral(native()));
        prize(1002,0);prize(1002,ok|XINPUT_GAMEPAD_X);assert(Neutral(native()));
        prize(1002,0);reports[0].wButtons=ok;prize(1002,ok);
        assert(!rewardPulse.load() && native().wButtons==ok);
        reports[0]={};prize(1002,0);
        testForeground=false;prize(1002,ok);assert(Neutral(native()));
        testForeground=true;prize(1002,ok);assert(Neutral(native()));
        prize(1002,0);prize(1002,ok);assert(native().wButtons==ok);
        auto back=prize(0,ok);
        assert(Neutral(native()) && !back.down && !back.pressed && !back.released);
        back=prize(0,0);assert(!back.released);
        assert(prize(0,ok).pressed==ok && Neutral(native()));
        prize(0,0);
        prize(1003,0);
        reports[0].wButtons=ok;prize(1003,0);assert(native().wButtons==ok);
        prize(0,0);assert(Neutral(native()) && !Primary().down && !Primary().pressed);
        prize(0,0);assert(Neutral(native()) && !Primary().released);
        reports[0]={};prize(0,0);assert(Neutral(native()) && !Primary().released);
        reports[0].wButtons=ok;prize(0,0);assert(native().wButtons==ok && Primary().pressed==ok);
        reports[0]={};prize(0,0);
        puts("PASS native reward confirmation accepts one fresh A and gates focus, hold, exit and chords");
    }
    {
        MenuHold gate;
        Pad p{};p.slot=0;p.connected=true;
        const unsigned key=XINPUT_GAMEPAD_Y;
        p.down=p.pressed=key;
        gate.Step(p,false,0,1);assert(p.pressed==key);
        p.pressed=0;gate.Step(p,true,0,700);assert(!p.pressed);
        p.pressed=key;gate.Step(p,true,0,800);assert(!p.pressed);
        gate.Step(p,true,0,1050);assert(!p.pressed);
        gate.Step(p,true,0,1249);assert(!p.pressed);
        for(int t=1250;t<5800;t+=250){
            gate.Step(p,true,0,t);
            assert(!p.pressed && gate.Progress()==(t-800)/50);
        }
        gate.Step(p,true,0,5799);assert(!p.pressed && gate.Progress()==99);
        gate.Step(p,true,0,5800);assert(p.pressed==key && !gate.Progress());
        p.pressed=0;gate.Step(p,true,0,5900);assert(!p.pressed && !gate.Progress());
        for(int cancel=0;cancel<5;++cancel) {
            p.pressed=p.down=key;p.slot=0;p.connected=true;
            gate.Step(p,true,1,2000);
            if(cancel==0) p.down|=XINPUT_GAMEPAD_A;
            if(cancel==1) p.slot=2;
            if(cancel==2) p.connected=false;
            gate.Step(p,cancel!=3,cancel==4?2:1,2100);
            p.down=key;p.slot=0;p.connected=true;
            gate.Step(p,true,1,2300);assert(!p.pressed);
            gate.Step(p,true,1,2450);assert(!p.pressed);
        }
        p.down=p.pressed=key|XINPUT_GAMEPAD_A;
        gate.Step(p,true,1,3000);assert(!p.pressed && p.down==key);
        p.released=key;p.down=p.pressed=XINPUT_GAMEPAD_A;
        gate.Step(p,true,1,3010);assert(!p.pressed && !p.down);
        puts("PASS shared menu needs one fresh Y hold scoped to a connected pad, focus and panel");
    }
    {
        constexpr unsigned key=XINPUT_GAMEPAD_Y;
        MenuHold gate;
        for(int device:{0,2}) {
            Pad p{};p.slot=device;p.connected=true;
            p.down=p.pressed=key;
            gate.Step(p,true,1,100);assert(!p.pressed);
            gate.Step(p,true,1,350);assert(!p.pressed && gate.Progress()==5);
            gate.Step(p,true,1,601);assert(!p.pressed && gate.Progress()==5);
            gate.Step(p,true,1,6001);assert(!p.pressed && gate.Progress()==5);
            for(int t=6251;t<10751;t+=250){
                gate.Step(p,true,1,t);
                assert(!p.pressed);
            }
            gate.Step(p,true,1,10750);assert(!p.pressed && gate.Progress()==99);
            gate.Step(p,true,1,10751);assert(p.pressed==key);
            p.down=p.pressed=0;
            gate.Step(p,true,1,10800);assert(!gate.Progress());
        }
        puts("PASS stalled Y holds pause without resetting or counting missing input on either controller");
    }
    {
        const auto old=consentClock;
        constexpr WORD y=XINPUT_GAMEPAD_Y;
        auto frame=[&](WORD p1,WORD p2,int ms=100,bool sample=true) {
            consentClock+=ms;
            reports[0].wButtons=p1;reports[1].wButtons=p2;
            auto p=Poll(true);
            if(sample) PanelButtons(p,true,true);
            return int(bool(Primary().pressed&y))+2*int(bool(p.pressed&y));
        };
        frame(0,0);
        for(int caller:{1,2}) {
            for(int t=0;t<5000;t+=100){
                assert(!frame(t || caller==1?y:0,y));
                assert(MenuProgress(caller)==(std::max)(1,t/50));
                assert(!MenuProgress(3-caller) && !MenuProgress(3) && !MenuProgress(4));
            }
            assert(!frame(y,y,99) && MenuProgress(caller)==99);
            assert(frame(y,y,1)==caller && !MenuProgress(caller));
            for(int i=0;i<55;++i) assert(!frame(y,y));
            frame(0,0);
        }
        assert(!frame(0,y) && MenuProgress(2));
        frame(0,y,16,false);assert(!MenuProgress(2));
        for(int i=0;i<55;++i) assert(!frame(0,y) && !MenuProgress(2));
        frame(0,0);
#ifdef COUCH_FOUR
        for(int event=0;event<4;++event){
            assert(!frame(y,0) && MenuProgress(1));
            if(event==0) ++coop::party::revision;
            if(event==1) coop::party::game.vote.caller=1;
            if(event==2) coop::party::game.falls[2].left=1;
            if(event==3) coop::party::combat.engaged=true;
            assert(!frame(y,y) && !MenuProgress(1) && !MenuProgress(2));
            coop::party::game={};coop::party::combat={};
            for(int i=0;i<55;++i) assert(!frame(y,y));
            frame(0,0);
        }
#endif
        consentClock=old;
        puts("PASS one five-second menu warning, first caller wins, no repeats, stale and interrupted holds cancel");
    }
    {
        reports[0]={};Poll();
        testRescue=true;
        reports[0].wButtons=XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X;
        reports[0].sThumbLX=27000;
        reports[0].bRightTrigger=200;
        Poll();
        const auto masked=native();
        assert(!masked.wButtons && !masked.bRightTrigger && masked.sThumbLX==27000);
        assert(Primary().down==(kRT|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X));
        reports[0].wButtons|=XINPUT_GAMEPAD_DPAD_DOWN;
        Poll();assert(!native().wButtons && Primary().pressed==XINPUT_GAMEPAD_DPAD_DOWN);
        testRescue=false;
        assert(!native().wButtons && !native().bRightTrigger);
        reports[0]={};Poll();assert(Neutral(native()));
        reports[0].wButtons=XINPUT_GAMEPAD_A;
        assert(native().wButtons==XINPUT_GAMEPAD_A);
        reports[0]={};Poll();
        puts("PASS rescue reads P1 A separately while native interactions and held attacks stay blocked until release");
    }
    {
        reports[0].wButtons=XINPUT_GAMEPAD_A;
        Poll();GuardHostAction();
        assert(!native().wButtons && Primary().down==XINPUT_GAMEPAD_A);
        Poll();assert(!native().wButtons);
        reports[0]={};Poll();assert(Neutral(native()));
        reports[0].wButtons=XINPUT_GAMEPAD_A;
        Poll();assert(native().wButtons==XINPUT_GAMEPAD_A);
        reports[0]={};Poll();
        puts("PASS held P1 confirmation cannot select a native menu option until released and pressed again");
    }
    // Solo B and ordinary co-op attacks pass through. Both openers and the
    // quick-furnace chord must disappear before native Step consumes them.
    reports[0].wButtons = XINPUT_GAMEPAD_B;
    assert(native().wButtons == XINPUT_GAMEPAD_B);
    Personal(true,false);
    for(WORD shortcut:{WORD(XINPUT_GAMEPAD_DPAD_LEFT), WORD(XINPUT_GAMEPAD_DPAD_DOWN)}) {
        reports[0]={};
        Poll();
        reports[0].wButtons=shortcut;
        reports[0].sThumbLX=28000;
        auto walking=native();
        assert(!walking.wButtons && walking.sThumbLX==28000);
        Poll();
        assert(Primary().pressed==shortcut && Primary().x>.5f);
        Poll();
        assert(!Primary().pressed);
        Personal(false,false);
        assert(native().wButtons==shortcut);
        Personal(true,false);
    }
    for (WORD opener : {WORD(XINPUT_GAMEPAD_B), WORD(XINPUT_GAMEPAD_DPAD_UP)}) {
        reports[0] = {};
        Poll();
        assert(Neutral(native()));
        reports[0].wButtons = opener;
        reports[0].sThumbLX = 28000;
        assert(Neutral(native()));
        Poll();
        assert(Primary().pressed == opener && Primary().x > .5f);
    }
    reports[0] = {};
    assert(Neutral(native()));
    reports[0].wButtons = XINPUT_GAMEPAD_A;
    assert(native().wButtons == XINPUT_GAMEPAD_A);
    reports[0].bLeftTrigger = 255;
    assert(Neutral(native()));
    Poll();
    assert(Primary().down == (kLT | XINPUT_GAMEPAD_A));
    reports[0].bLeftTrigger = 0;
    assert(Neutral(native()));
    reports[0].sThumbRX=27000;
    auto afterQuick=native();
    assert(!afterQuick.wButtons && afterQuick.sThumbRX==27000);
    reports[0].sThumbRX=0;
    reports[0] = {};
    assert(Neutral(native()));
    reports[0].wButtons = XINPUT_GAMEPAD_X;
    assert(native().wButtons == XINPUT_GAMEPAD_X);
    Personal(true,true);
    reports[0].sThumbLY = 30000;
    reports[0].bRightTrigger = 200;
    reports[1].wButtons = XINPUT_GAMEPAD_A;
    assert(Poll().pressed == XINPUT_GAMEPAD_A);
    assert(Primary().y < -.5 && (Primary().down & kRT) && Neutral(native()));
    // P2's borrowed native controller must bypass the personal mask.
    reports[1].wButtons = XINPUT_GAMEPAD_B;
    Poll();
    SetSharedMenu(true);
    assert(native().wButtons == XINPUT_GAMEPAD_B);
    SetSharedMenu(false);
    assert(Neutral(native()));
    reports[0].wButtons = XINPUT_GAMEPAD_Y;
    Poll();
    FullMenu();
    Personal(true,false);
    for(int k=0;k<4;++k) {
        auto g = native();
        assert(g.wButtons == XINPUT_GAMEPAD_B && !g.sThumbLY && !g.bRightTrigger);
        Poll();
    }
    assert(Neutral(native()) && (Primary().down & XINPUT_GAMEPAD_Y));
    Personal(false,false);
    assert(Neutral(native()));
    reports[0].wButtons = 0;
    assert(Neutral(native())); // trigger and stick still held
    reports[0]={};
    assert(Neutral(native()));
    reports[0].wButtons=XINPUT_GAMEPAD_B;
    assert(native().wButtons == XINPUT_GAMEPAD_B);
    reports[0]={};
    Poll();
    Personal(true,true);
    FullMenu();
    Personal(false,false); // leave/reset must cancel any queued native tap
    assert(Neutral(native()));
    reports[1]={};
    Poll();
    // Both triggers still have normal press edges inside a pack. Its last
    // held inputs must not become attacks, running or movement on exit.
    reports[1].bLeftTrigger=reports[1].bRightTrigger=200;
    reports[1].wButtons=XINPUT_GAMEPAD_X;
    reports[1].sThumbLX=30000;
    reports[1].sThumbRY=-30000;
    assert(Poll(true).pressed==(kLT|kRT|XINPUT_GAMEPAD_X));
    reports[1].wButtons|=XINPUT_GAMEPAD_B;
    assert(Poll(true).pressed==XINPUT_GAMEPAD_B);
    auto closed=Poll();
    assert(!closed.down && !closed.released && closed.x==0 && closed.ry==0);
    reports[1].wButtons=XINPUT_GAMEPAD_A;
    reports[1].sThumbLX=0;
    assert(Poll().pressed==XINPUT_GAMEPAD_A);
    reports[1].sThumbLX=30000;
    closed=Poll();
    assert(closed.x>.8f && closed.ry==0 && closed.down==XINPUT_GAMEPAD_A);
    reports[1]={};
    assert(Poll().released==XINPUT_GAMEPAD_A);
    reports[1].bRightTrigger=255;
    assert(Poll().pressed==kRT);
    reports[1]={};
    Poll();
    // Exiting the controller tester cannot leak a trigger or stick to P1.
    Inspect(true);
    reports[0].sThumbLY=30000;
    reports[0].bLeftTrigger=reports[0].bRightTrigger=255;
    Poll();
    Inspect(false);
    Poll();
    assert(!Primary().down && !Primary().y && Neutral(native()));
    reports[0]={};
    Poll();
    assert(Neutral(native()));
    reports[0].bRightTrigger=200;
    Poll();
    assert(Primary().pressed==kRT && native().bRightTrigger==200);
    reports[0]={};
    Poll();
    reports[1].sThumbLX = 4000;
    reports[1].sThumbLY = 4000;
    assert(Poll().x == 0);
    reports[1].sThumbLX = 32767;
    reports[1].sThumbLY = -32768;
    auto diagonal = Poll();
    assert(diagonal.y > 0 && std::abs(std::hypot(diagonal.x,diagonal.y)-1) < .001);
    reports[1].wButtons = XINPUT_GAMEPAD_DPAD_RIGHT|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X;
    reports[1].bRightTrigger=255;
    Poll();
    SetSharedMenu(true,true);
    assert(GetState(0,&out)==ERROR_SUCCESS && out.Gamepad.wButtons==XINPUT_GAMEPAD_B);
    assert(!out.Gamepad.bRightTrigger && !out.Gamepad.sThumbLX && !out.Gamepad.sThumbLY);
    for(int k=0;k<5;++k) Poll();
    BuildTab();
    assert(GetState(0,&out)==ERROR_SUCCESS && out.Gamepad.wButtons==XINPUT_GAMEPAD_RIGHT_SHOULDER);
    for(int k=0;k<5;++k) Poll();
    assert(Neutral(native())); // held A still cannot confirm a land purchase
    reports[1]={};
    Poll();
    assert(Neutral(native()));
    reports[1].wButtons=XINPUT_GAMEPAD_A;
    Poll();
    assert(native().wButtons==XINPUT_GAMEPAD_A);
    SetSharedMenu(false);
    reports[1]={};
    Poll();
    reports[1].wButtons = XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_Y;
    Poll();
    SetSharedMenu(true);
    assert(GetState(0,&out) == ERROR_SUCCESS && !out.Gamepad.wButtons);
    reports[1].wButtons = 0;
    GetState(0,&out);
    reports[1].wButtons = XINPUT_GAMEPAD_A;
    assert(GetState(0,&out) == ERROR_SUCCESS && out.Gamepad.wButtons == XINPUT_GAMEPAD_A);
    BuildTab();
    reports[0].bRightTrigger=255;
    reports[0].sThumbLX=32000;
    plugged[1] = false;
    assert(Neutral(native()) && !SharedMenu() && !tabPulse.load());
    assert(!Poll().connected);
    reports[0]={};
    assert(Neutral(native()));
    plugged[1] = true;
    reports[1].wButtons = XINPUT_GAMEPAD_START;
    reports[1].bRightTrigger=255;
    Sleep(270);
    assert(Poll().pressed == XINPUT_GAMEPAD_START);
    reports[0].bLeftTrigger=255;
    reports[0].sThumbLY=-30000;
    reports[1].sThumbRX=32000;
    coop::home::Config().swap = 1;
    Poll(false,false);
    assert(Primary().slot==0 && swapped.load()<0);
    auto exchanged=Poll();
    assert(exchanged.slot==1 && Primary().slot==1);
    assert(!exchanged.down && !exchanged.y && !Primary().down && !Primary().rx && Neutral(native()));
    reports[0]=reports[1]={};
    Poll();
    assert(Neutral(native()));
    reports[0].bLeftTrigger=reports[1].bRightTrigger=255;
    assert(Poll().pressed==kLT && Primary().pressed==kRT && native().bRightTrigger==255);
    reports[0]=reports[1]={};
    Poll();
    assert(Neutral(native()));
    Vibrate(2, 2.f, 5000);
    assert(motors[0].wRightMotorSpeed == 65535 && !motors[1].wRightMotorSpeed);
    assert(pulses[0].until <= GetTickCount64() + 500);
    Vibrate(1,.5f,30);
    assert(motors[1].wLeftMotorSpeed);
    const auto deadline = GetTickCount64() + 300;
    while (motors[1].wLeftMotorSpeed && GetTickCount64() < deadline) {
        MSG msg{};
        if (PeekMessageW(&msg,nullptr,WM_TIMER,WM_TIMER,PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(5);
    }
    assert(!motors[1].wLeftMotorSpeed);
    coop::home::Config().rumble = 0;
    Poll();
    Vibrate(1,.4f,100);
    assert(!motors[0].wRightMotorSpeed && !motors[1].wRightMotorSpeed);
    Poll(false,false);
    assert(Primary().slot==0 && swapped.load()<0);
    Poll();
    assert(Primary().slot==1);
    Title();
    assert(swapped.load()<0);
    coop::home::Config().swap = 0;
    Poll();
    plugged[0] = false;
    plugged[2] = true;
    reports[2].sThumbLX = -32767;
    reports[2].bRightTrigger=255;
    reports[2].wButtons=XINPUT_GAMEPAD_DPAD_RIGHT;
    assert(Poll().slot == 1 && Primary().slot == 2);
    assert(Neutral(native()) && !Primary().x && !Primary().down);
    reports[2]={};
    Poll();
    assert(Neutral(native()));
    reports[2].sThumbLX = -32767;
    assert(GetState(0,&out) == ERROR_SUCCESS && out.Gamepad.sThumbLX == -32767);
    reports[1] = {};
    reports[1].wButtons = XINPUT_GAMEPAD_BACK;
    reports[2].wButtons = XINPUT_GAMEPAD_A;
    assert(Poll().pressed == XINPUT_GAMEPAD_BACK);
    coop::home::Config().rumble = 1;
    Vibrate(2,.5f,450);
    assert(motors[1].wLeftMotorSpeed);
    testForeground = false;
    auto muted = Poll();
    assert(muted.connected && muted.slot==1 && !muted.down && !muted.pressed && !muted.released);
    assert(!Primary().down && !Primary().released && !motors[1].wLeftMotorSpeed);
    assert(GetState(0,&out)==ERROR_SUCCESS && !out.Gamepad.wButtons && !out.Gamepad.sThumbLX);
    reports[1].wButtons = XINPUT_GAMEPAD_START;
    reports[1].bRightTrigger = 255;
    testForeground = true;
    muted = Poll();
    assert(!muted.down && !muted.pressed && !muted.released);
    reports[1].wButtons = 0;
    assert(!Poll().down); // trigger still held
    reports[1] = {};
    reports[2] = {};
    assert(!Poll().released && !Primary().released);
    reports[1].wButtons = XINPUT_GAMEPAD_START;
    assert(Poll().pressed == XINPUT_GAMEPAD_START);
    reports[1] = {};
    Title();
    assert(baseDevice==2); // do not claim idle P2
    plugged[2] = false;
    plugged[3] = true;
    reports[3].wButtons = XINPUT_GAMEPAD_A;
    Sleep(270);
    Title();
    assert(baseDevice==2); // replacement must be neutral
    reports[3] = {};
    Sleep(270);
    Title();
    assert(baseDevice==3);
    plugged[3]=false;
    assert(GetState(0,&out)==ERROR_DEVICE_NOT_CONNECTED);
    plugged[3]=true;
    reports[3].wButtons=XINPUT_GAMEPAD_A;
    reports[3].bLeftTrigger=255;
    assert(Neutral(native()));
    reports[3]={};
    assert(Neutral(native()));
    reports[3].wButtons = XINPUT_GAMEPAD_A;
    assert(GetState(0,&out)==ERROR_SUCCESS && out.Gamepad.wButtons==XINPUT_GAMEPAD_A);
    // P1 is on physical 3, P2 is bound to an idle pad on 1. A third
    // controller should be able to join from physical slot 0.
    reports[3]={};
    plugged[0]=true;
    reports[0]=reports[1]={};
    assert(Poll(false,false).slot==1);
    reports[0].wButtons=XINPUT_GAMEPAD_START;
    assert(Poll(true,false).slot==1);
    assert(Poll(false,false).slot==1); // held through a menu
    reports[0]={};
    Poll(false,false);
    reports[0].wButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK;
    assert(Poll(false,false).slot==1); // no takeover by pairing chord
    reports[0]={};
    Poll(false,false);
    reports[0].wButtons=reports[1].wButtons=XINPUT_GAMEPAD_START;
    auto guestStart=[](bool alreadyJoined=false) {
#ifdef COUCH_FOUR
        const auto initial=Poll(false,alreadyJoined);
        assert(!(initial.pressed & XINPUT_GAMEPAD_START) && !Extra(3).pressed && !Extra(4).pressed);
        consentClock+=64;
#endif
        return Poll(false,alreadyJoined);
    };
    auto concurrent=guestStart();
    assert(concurrent.slot==1 && concurrent.pressed==XINPUT_GAMEPAD_START);
    reports[0]=reports[1]={};
    Poll(false,false);
    reports[0].wButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_X;
    reports[0].bRightTrigger=200;
    auto joined=guestStart();
    assert(joined.slot==0 && joined.pressed==XINPUT_GAMEPAD_START && joined.down==XINPUT_GAMEPAD_START);
    assert(Primary().slot==3 && Neutral(native()));
    assert(!Poll(false,false).pressed);
    reports[0]={};
    reports[1].wButtons=XINPUT_GAMEPAD_START;
    assert(Poll(false,true).slot==0); // no takeover during play
    assert(Poll(false,false).slot==0); // require release after play
    reports[1]={};
    Poll(false,false);
    reports[1].wButtons=XINPUT_GAMEPAD_START;
    assert(guestStart().slot==1);
    reports[1]={};
    reports[1].wButtons=WORD(kLT|kRT);
    assert(!Poll().down); // reserved system bits are not trigger presses
    reports[1]={};
    plugged[3]=false;
    Sleep(270);
    assert(Poll().slot==1 && !Primary().connected && baseDevice==3);
    plugged[3]=true;
    reports[3].bRightTrigger=200;
    assert(Poll().slot==1 && Primary().slot==3 && !Primary().down && Neutral(native()));
    reports[3]={};
    Poll();
    assert(Neutral(native()));
    plugged[3]=false;
    reports[0].wButtons=XINPUT_GAMEPAD_START;
    Sleep(270);
    assert(Poll().slot==1 && Primary().slot==0 && !Primary().down && Neutral(native()));
    puts("PASS: filtering, edges, personal-panel exits, controller tester, sticks, land confirmation, Build tab, handoff, unplug, rejoin, swap, pulse routing/timer/disable, slot recovery, focus guard, title recovery, extra pad selection");

    // A held Start from before the title, a pairing chord, an additional
    // action or a moving lead never assigns the wrong player.
    reports[0]=reports[1]={};
    reports[1].wButtons=XINPUT_GAMEPAD_START;
    Title();Title();
    assert(baseDevice==0);
    reports[1]={};Title();
    reports[1].wButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK;
    Title();
    reports[1].wButtons=XINPUT_GAMEPAD_START;
    Title();
    assert(baseDevice==0);
    reports[1]={};Title();
    reports[0].sThumbRX=27000;
    reports[1].wButtons=XINPUT_GAMEPAD_START;
    Title();
    reports[0]={};Title();
    assert(baseDevice==0);
    reports[1]={};Title();
    reports[1].wButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_A;
    Title();
    assert(baseDevice==0);
    reports[1]={};Title();
    reports[1].wButtons=XINPUT_GAMEPAD_START;
    Title();
    assert(baseDevice==1 && primary==0 && native().wButtons==XINPUT_GAMEPAD_START);
    assert(GetState(1,&out)==ERROR_DEVICE_NOT_CONNECTED);
    reports[1]={};
    Sleep(270);
    auto other=Poll(false,false);
    assert(other.connected && other.slot==0 && Primary().slot==1);
    reports[0].wButtons=XINPUT_GAMEPAD_START;
    assert(guestStart().pressed==XINPUT_GAMEPAD_START && baseDevice==1);
    reports[0]={};
    Poll();
    puts("PASS title Start selects P1 past an idle slot and leaves the other pad free to join");

    XINPUT_CAPABILITIES caps{};
    plugged[1]=false;
    reports[0].wButtons=XINPUT_GAMEPAD_A;
    reports[0].sThumbLY=32000;
    assert(GetCaps(0,0,&caps)==ERROR_SUCCESS && caps.Type==XINPUT_DEVTYPE_GAMEPAD);
    assert(GetCaps(1,0,&caps)==ERROR_DEVICE_NOT_CONNECTED);
    assert(Neutral(native()));
    assert(Poll().pressed==XINPUT_GAMEPAD_A && !Primary().connected && Neutral(native()));
    plugged[1]=true;
    reports[1].wButtons=XINPUT_GAMEPAD_A;
    assert(Neutral(native()));
    Poll();
    assert(!Primary().pressed && !Primary().down && Neutral(native()));
    reports[1]={};
    Poll();
    assert(Neutral(native()));
    reports[1].wButtons=XINPUT_GAMEPAD_A;
    assert(native().wButtons==XINPUT_GAMEPAD_A);
    plugged[0]=plugged[1]=false;
    assert(GetCaps(0,0,&caps)==ERROR_DEVICE_NOT_CONNECTED);
    assert(GetState(0,&out)==ERROR_DEVICE_NOT_CONNECTED);
    plugged[0]=plugged[1]=true;
    reports[0]=reports[1]={};
    Poll(false,false);
    assert(Neutral(native()));
    plugged[1]=false;
    assert(GetState(0,&out)==ERROR_DEVICE_NOT_CONNECTED);
    plugged[1]=true;
    Poll();
    assert(Neutral(native()));
    puts("PASS unplugged P1 keeps a neutral runner without consuming P2 actions, solo and both absent stay native");

    testForeground=false;
    Poll();
    reports[1].sThumbLX=9800;
    reports[1].wButtons=WORD(kLT|kRT);
    reports[0].sThumbRY=10000;
    reports[0].wButtons=XINPUT_GAMEPAD_A;
    testForeground=true;
    assert(!Poll().down && !Primary().x);
    reports[0].wButtons=0;
    assert(!Poll().released && !Primary().x);
    reports[1].wButtons=XINPUT_GAMEPAD_B;
    reports[0].wButtons=XINPUT_GAMEPAD_Y;
    other=Poll();
    assert(other.pressed==XINPUT_GAMEPAD_Y && !other.ry);
    assert(Primary().pressed==XINPUT_GAMEPAD_B && !Primary().x);
    assert(native().wButtons==XINPUT_GAMEPAD_B && !out.Gamepad.sThumbLX);
    reports[0]=reports[1]={};
    Poll();
    reports[0].sThumbRY=reports[1].sThumbLX=32000;
    assert(Poll().ry<-.8f && Primary().x>.8f && native().sThumbLX==32000);
    puts("PASS focus return with stick drift or Guide flags, held confirm muted and independent fresh gestures restored");

    reports[0]=reports[1]={};
    plugged[2]=true;
    reports[2]={};
    coop::home::Config().enabled=0;
    Sleep(510);
    assert(Poll(false,false).slot==0);
    reports[2].wButtons=XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_START;
    assert(Poll(false,false).slot==0);
    reports[2].wButtons=XINPUT_GAMEPAD_START;
    assert(Poll(false,false).slot==0);
    reports[2].wButtons=XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_START;
    assert(Poll(false,false).slot==0);
    reports[2].wButtons=XINPUT_GAMEPAD_BACK;
    assert(Poll(false,false).slot==0);
    reports[2]={};
    Poll(false,false);
    reports[2].wButtons=XINPUT_GAMEPAD_BACK;
    reports[2].sThumbRX=12000; // Off-centre stick cannot hide View.
    auto settings=Poll(false,false);
    assert(settings.slot==2 && settings.pressed==XINPUT_GAMEPAD_BACK);
    reports[2]={};
    assert(Poll(false,false).released==XINPUT_GAMEPAD_BACK && Primary().slot==1);
    reports[0].wButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_A;
    assert(Poll(false,false).slot==2);
    reports[0]={};
    Poll(false,false);
    reports[0].wButtons=XINPUT_GAMEPAD_START;
    auto recovery=Poll(false,false);
    assert(recovery.slot==0 && recovery.pressed==XINPUT_GAMEPAD_START && Neutral(native()));
    assert(!Poll(false,false).pressed);
    reports[0]={};
    Poll(false,false);
    coop::home::Config().enabled=1;
    reports[2].wButtons=XINPUT_GAMEPAD_START;
    assert(guestStart().pressed==XINPUT_GAMEPAD_START);
    puts("PASS View or Start on a spare can reach settings while co-op is disabled, without a chord takeover");

    reports[2]={};
    coop::home::Config().swap=1;
    assert(Poll().connected && Primary().slot==2);
    plugged[1]=false;
    assert(!Poll().connected && Primary().slot==2);
    reports[2].wButtons=XINPUT_GAMEPAD_X;
    assert(!Poll(false,false).connected && Primary().slot==2 && native().wButtons==XINPUT_GAMEPAD_X);
    reports[2]={};
    plugged[1]=true;
    reports[1].wButtons=XINPUT_GAMEPAD_A;
    assert(Poll(false,false).slot==2 && Primary().slot==1 && Neutral(native()));
    reports[1]={};
    Poll(false,false);
    assert(Neutral(native()));
    reports[2].wButtons=XINPUT_GAMEPAD_START;
    assert(guestStart().pressed==XINPUT_GAMEPAD_START);
    assert(Poll().connected && Primary().slot==2 && Neutral(native()));
    puts("PASS swapped lead stays playable when original controller unplugged, normal solo and rejoin after reconnect");

    // Deterministic game-thread samples. Reports are always written to
    // the same physical pair even after their logical roles exchange.
    plugged[0]=false;
    reports[1]=reports[2]={};
    auto& config=coop::home::Config();
    config.swap=0;
    Personal(true,false);
    Pad guest{};
    auto sample=[&](DWORD ms=20,bool safe=true,bool panel=false,bool party=true,bool full=false){
        consentClock+=ms;
        guest=Poll(panel,party,full);
        auto value=Exchange(safe);
        assert(!Exchange(true)); // one sample cannot be consumed twice
        return value;
    };
    auto release=[&](){
        reports[1]=reports[2]={};
        assert(!sample() && !sample());
    };
    auto hold=[&](){
        reports[1].wButtons=reports[2].wButtons=WORD(kStickClick);
    };
    auto finish=[&](){
        hold();
        assert(sample()==1);
        for(int i=1;i<=5;++i) {
            assert(sample(200)==i*200/12);
            assert(!(guest.pressed & kStickClick));
        }
        assert(sample(199)==99);
        assert(sample(1)==100);
        Vibrate(1,.4f,300);
        Vibrate(2,.4f,300);
        assert(!sample());
        assert(motors[1].wLeftMotorSpeed && motors[2].wLeftMotorSpeed);
        Vibrate(1,0,0);
        Vibrate(2,0,0);
        assert(!motors[1].wLeftMotorSpeed && !motors[2].wLeftMotorSpeed);
    };
    release();
    reports[2].wButtons=WORD(kStickClick);
    assert(!sample() && !guest.pressed);
    reports[2]={};
    assert(!sample() && guest.pressed==kStickClick && !guest.released);
    assert(!sample() && !guest.pressed);
    reports[2].wButtons=WORD(kStickClick);
    assert(!sample(20,true,true) && guest.pressed==kStickClick);
    release();
    SetSharedMenu(true);
    reports[2].wButtons=WORD(kStickClick);
    assert(!sample() && guest.pressed==kStickClick);
    SetSharedMenu(false);
    release();
    reports[2].wButtons=WORD(kStickClick);
    assert(!sample() && !guest.pressed);
    for(int i=0;i<10;++i) assert(!sample(200));
    reports[2]={};
    assert(!sample() && !guest.pressed);
    puts("PASS isolated P2 tap borrows on release, long hold stays idle, private Tools and borrowed return stay immediate");

    // P1 has the full inventory. Closing the final detail pane can
    // remove the native flag before HostStep restores private bindings.
    auto full=[&](){assert(!sample(20,false,true,true,true));};
    Personal(false,false);
    full();
    reports[2].wButtons=WORD(kStickClick);
    full();
    assert(!guest.pressed);
    reports[2]={};
    full();
    assert(guest.pressed==kStickClick && !guest.released); // deliberate P2 takeover
    full();
    for(int phase=0;phase<4;++phase) {
        Personal(false,false);
        full();
        reports[2].wButtons=WORD(kStickClick);
        if(phase==0) hold(); // both during native close
        if(phase==1 || phase==0) full();
        else assert(!sample()); // post-close tick still has Pack::Off
        assert(!guest.pressed);
        if(phase==3) reports[2]={}; // short tap across context change
        else hold();
        if(phase==3) full();
        else assert(!sample());
        assert(!(guest.pressed & kStickClick));
        Personal(true,false);
        for(int i=0;i<8;++i) {
            assert(!sample(200));
            assert(!(guest.pressed & kStickClick));
        }
        release();
        assert(Primary().slot==1 && !SharedMenu());
    }
    // Simultaneous L3 in private panels must still open both Tools.
    Personal(true,true);
    hold();
    assert(!sample(20,false,true) && Primary().pressed==kStickClick && guest.pressed==kStickClick);
    Personal(true,false);
    release();
    puts("PASS no single handoff during joint L3 on native close, Pack::Off fade or cross-menu tap, separate private Tools intact");

    reports[2].wButtons=WORD(kStickClick);
    assert(!sample() && !guest.pressed);
    assert(!sample(100));
    finish();
    assert(Primary().slot==2 && guest.slot==2 && guestPhysical==1 && config.swap==0);
    assert(!guest.down && !Primary().down && Neutral(native()));
    for(int i=0;i<12;++i) assert(!sample(200));
    reports[2]={};
    assert(!sample());
    hold();
    for(int i=0;i<10;++i) assert(!sample(200) && !guest.pressed);
    assert(Primary().slot==2 && config.swap==0);
    release();
    reports[2].wButtons=XINPUT_GAMEPAD_X;
    reports[1].wButtons=XINPUT_GAMEPAD_A;
    assert(!sample() && guest.pressed==XINPUT_GAMEPAD_A && Primary().pressed==XINPUT_GAMEPAD_X);
    assert(native().wButtons==XINPUT_GAMEPAD_X);
    release();
    reports[2].wButtons=WORD(kStickClick);
    assert(!sample() && !guest.pressed);
    finish();
    assert(Primary().slot==1 && guestPhysical==2 && config.swap==0);
    puts("PASS staggered L3 consent in either order, 1200 ms threshold, no repeat until both release and second hold restores");

    for(int cancel=0;cancel<10;++cancel) {
        release();
        hold();
        assert(sample()==1 && sample(120)==10);
        switch(cancel) {
            case 0:assert(!sample(20,false));break; // unsafe world (e.g. downed)
            case 1:assert(!sample(20,true,true));break;
            case 2:reports[1].sThumbRX=32000;assert(!sample());reports[1].sThumbRX=0;break;
            case 3:reports[2].bLeftTrigger=200;assert(!sample());reports[2].bLeftTrigger=0;break;
            case 4:reports[2].wButtons|=XINPUT_GAMEPAD_A;assert(!sample());hold();break;
            case 5:reports[1]={};assert(!sample());hold();break;
            case 6:testForeground=false;assert(!sample());testForeground=true;break;
            case 7:assert(!sample(251));break;
            case 8:Poll(false,true);break; // caller skipped Exchange()
            case 9:Inspect(true);assert(!sample());Inspect(false);break;
        }
        for(int k=0;k<8;++k) assert(!sample(200));
        assert(Primary().slot==1 && !SharedMenu());
    }
    puts("PASS exchange cancelled by downed state, menus, sticks, triggers, other buttons, one release, focus, stalls, skipped checks and tester");

    release();
    finish();
    release();
    assert(!sample(20,false,false,false) && Primary().slot==1 && !seats.inverted);
    release();
    finish();
    release();
    plugged[2]=false;
    assert(!sample() && !guest.connected && !seats.inverted && Primary().slot==1);
    plugged[2]=true;
    Sleep(270);
    release();
    assert(guest.connected && Primary().slot==1);
    config.swap=1;
    release();
    assert(Primary().slot==2);
    finish();
    assert(Primary().slot==1 && config.swap==1 && seats.inverted);
    release();
    config.swap=0;
    assert(!sample() && !seats.inverted && Primary().slot==1);
    release();
    finish();
    Title();
    assert(!seats.inverted && swapped.load()<0 && config.swap==0);
    puts("PASS temporary exchange ends on solo, unplug, explicit controller preference change and title, preserving saved settings");
#ifdef COUCH_FOUR
#include <four.inc>
#endif
}
#endif
#endif
