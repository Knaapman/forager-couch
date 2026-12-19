#include "couch_input.h"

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
std::atomic<DWORD> generation{0};
std::atomic<bool> inspecting{false};
std::atomic<unsigned> heldOnSwap{0}, heldOnBorrow{0};
std::atomic<unsigned> bagPulse{0}, tabPulse{0};
enum class Pack { Off, Available, Open };
std::atomic<Pack> pack{Pack::Off};
std::atomic<unsigned> hostRelease{0};
std::atomic<unsigned> hostPulse{0};
Pad previous, first, secondPhysical;
int guestPhysical = -1;
// Game-thread filters for the raw controls (the runner has separate masks).
unsigned hostHeld=0, guestHeld=0;
bool guestInPanel=false, leadSeen=false;

#ifdef COUCH_INPUT_SELFTEST
bool testForeground = true;
#endif
std::atomic<bool> inFront{true};
std::atomic<unsigned> focusEpoch{0};
std::atomic<unsigned> waitNeutral{0}, knownDevices{0};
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
            ++focusEpoch;
            waitNeutral |= knownDevices.load();
            resetEdges = true;
            bagPulse = tabPulse = hostPulse = 0;
        }
        generation += 0x100000u;
    }
    return active;
}

bool Neutral(const XINPUT_GAMEPAD& g) {
    auto idle = [](double x, double y, double radius) { return x*x + y*y <= radius*radius; };
    return !g.wButtons && g.bLeftTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD &&
           g.bRightTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD &&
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

// Muting keeps device identity intact. A held stick, trigger or button
// must be released before its pad may drive gameplay after Alt+Tab.
DWORD ReadState(DWORD index, XINPUT_STATE* out) {
    const DWORD result = RawState(index, out);
    if (index >= XUSER_MAX_COUNT || !out) return result;
    const unsigned bit = 1u << index;
    if (result != ERROR_SUCCESS) {
        if (result == ERROR_DEVICE_NOT_CONNECTED) knownDevices &= ~bit;
        return result;
    }
    knownDevices |= bit;
    if (!Foreground()) waitNeutral |= bit;
    if (waitNeutral.load() & bit) {
        if (inFront.load() && Neutral(out->Gamepad)) {
            waitNeutral &= ~bit;
            ++generation;
        }
        out->Gamepad = {};
    }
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
    if(result==ERROR_DEVICE_NOT_CONNECTED && owner!=base) result=query(base);
    if (result == ERROR_SUCCESS) {
        Reserve(index);
        if (static_cast<int>(index) != primary.load()) return ERROR_DEVICE_NOT_CONNECTED;
    }
    return result;
}

// Only the runner's view is gated. Poll reads raw controls independently
// so the pack and its navigation remain usable without moving the actor.
void HostControls(XINPUT_GAMEPAD& pad) {
    const Pack mode = pack.load();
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
    if (result == ERROR_DEVICE_NOT_CONNECTED && owner != base && out) {
        // The title screen has no gameplay Poll(). Recover there too.
        // Suppress held gestures from the controller assuming the lead.
        device=base;
        result = ReadState(device, out);
        if (result == ERROR_SUCCESS) {
            heldOnSwap = Gestures(out->Gamepad);
            if (swapped.exchange(-1) >= 0) generation += 0x100000u;
        }
    }
    if(result==ERROR_DEVICE_NOT_CONNECTED && primary.load()==int(index)) lostLead=int(device);
    if (result == ERROR_SUCCESS) {
        Reserve(index);
        if (static_cast<int>(index) != primary.load()) return ERROR_DEVICE_NOT_CONNECTED;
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
        }
        if(inspecting.load() || !inFront.load() || (waitNeutral.load() & (1u << device))) out->Gamepad={};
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
        XINPUT_STATE state{};
        if (ReadState(i, &state) != ERROR_SUCCESS) continue;
        Reserve(i);
        if (i == baseDevice.load()) continue;
        return Decode(i, state.Gamepad);
    }
    return pad;
}

// Some systems expose extra XInput pads (including idle virtual devices).
// Before joining, let an intentional Start press choose P2. Never remap a
// joined player, manual controller swap, active menu or the primary device.
bool ClaimGuest(bool allowed) {
    static DWORD scan=GetTickCount()-500;
    static unsigned starts=0;
    const unsigned known=knownDevices.load();
    if(!allowed || !secondPhysical.connected) {
        // A button held through a menu or a previous session is not a join.
        starts=known;
        return false;
    }
    const DWORD now=GetTickCount();
    const bool discover=now-scan>=500;
    if(discover) scan=now;
    int choice=-1;
    Pad selected;
    const unsigned systemButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK;
    for(int i=0;i<XUSER_MAX_COUNT;++i) {
        const unsigned bit=1u<<i;
        if(i==baseDevice.load()) continue;
        if(i==secondPhysical.slot) {
            if(secondPhysical.down & XINPUT_GAMEPAD_START) starts|=bit;
            else starts&=~bit;
            continue;
        }
        // Disconnected slots can be slow to query. Check known pads every
        // frame for short taps, throttle empty-slot discovery to twice a second.
        if(!discover && !(known & bit)) continue;
        XINPUT_STATE state{};
        if(ReadState(i,&state)!=ERROR_SUCCESS) { starts&=~bit; continue; }
        if(!(state.Gamepad.wButtons & XINPUT_GAMEPAD_START)) { starts&=~bit; continue; }
        if(choice<0 && !(starts & bit) && !(state.Gamepad.wButtons & XINPUT_GAMEPAD_BACK)) {
            choice=i;
            selected=Decode(i,state.Gamepad);
        }
        starts|=bit;
    }
    // A simultaneous request on the current controller wins.
    if(choice<0 || (secondPhysical.down & systemButtons)) return false;
    coop::Log("couch: Start selected P2 slot %d instead of idle slot %d",choice,secondPhysical.slot);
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
    static DWORD scanned = GetTickCount() - 500;
    if (GetTickCount() - scanned < 250) return {};
    scanned = GetTickCount();
    for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (i == old || i == secondPhysical.slot) continue;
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
    wcscat_s(file, index ? L"\\ForagerCouchInput.txt" : L"\\ForagerCouchInput1.txt");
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
    if (index >= 2) return false;
    // Keep the last complete report while a writer replaces or truncates
    // its file. Write an explicit zero report for a disconnect.
    static SRWLOCK lock = SRWLOCK_INIT;
    static TestDevice devices[2];
    AcquireSRWLockExclusive(&lock);
    TestDevice& d = devices[index];
    Refresh(index, d);
    const bool active = d.active;
    if (active) {
        Reserve(0);
        state = d.state;
        connected = d.connected;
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

void Inspect(bool active) {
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
    Personal(false,false);
    // Controller exchange belongs to the joined party only. Menus and
    // solo gameplay always use the controller that started the world.
    if(swapped.exchange(-1)>=0) {
        heldOnSwap=Gestures(previous);
        hostRelease=0;
        generation+=0x100000u;
    }
    // Poll() isn't called at the title screen. Remember pre-existing pads
    // so a replug on a new XInput slot doesn't steal a teammate's device.
    static unsigned others = 0;
    static DWORD scanned = GetTickCount() - 300;
    if (!Foreground() || !readPad || baseDevice < 0 || swapped >= 0) return;
    const DWORD now = GetTickCount();
    if (now - scanned < 250) return;
    scanned = now;
    const int old = baseDevice.load();
    XINPUT_STATE state{};
    const DWORD status = ReadState(old, &state);
    if (status != ERROR_SUCCESS && status != ERROR_DEVICE_NOT_CONNECTED) return;
    unsigned connected = 0;
    int replacement = -1;
    for (int i=0; i<XUSER_MAX_COUNT; ++i) {
        if (i == old || ReadState(i, &state) != ERROR_SUCCESS) continue;
        const unsigned bit = 1u << i;
        connected |= bit;
        if (i == secondPhysical.slot || (others & bit)) continue;
        if (replacement < 0 && Neutral(state.Gamepad) && !(waitNeutral.load() & bit)) replacement = i;
    }
    if (status == ERROR_SUCCESS) {
        others = connected;
        return;
    }
    others &= connected;
    if (replacement < 0) return;
    // Recheck the old owner before committing an assignment.
    if (ReadState(old, &state) != ERROR_DEVICE_NOT_CONNECTED) return;
    baseDevice = replacement;
    others = connected & ~(1u << replacement);
    heldOnSwap = 0;
    generation += 0x100000u;
    coop::Log("couch: title recovered physical slot %d -> %d", old, replacement);
}

Pad Poll(bool guestPanelOpen,bool guestJoined) {
    const bool active = Foreground();
    auto tick = [](std::atomic<unsigned>& value) {
        unsigned old = value.load();
        if (old && value.compare_exchange_strong(old, old-1) && old == 1) ++generation;
    };
    tick(bagPulse);
    tick(tabPulse);
    tick(hostPulse);
    Pad base = ReadBase();
    // When the primary is missing, let ReadBase own discovery. Don't
    // silently turn its replacement into a second player on the next tick.
    if (base.connected || secondPhysical.connected || primary < 0) secondPhysical = Physical();
    const int index = baseDevice.load();
    auto& config = coop::home::Config();
    const bool claimed=ClaimGuest(!guestJoined && !guestPanelOpen && !SharedMenu() &&
        !inspecting.load() && active && base.connected && config.enabled && swapped.load()<0);
    const int replacement = guestJoined && config.enabled && config.swap && secondPhysical.connected ? secondPhysical.slot : -1;
    const bool changed = swapped.exchange(replacement) != replacement;
    const auto now = GetTickCount64();
    for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (pulses[i].timer && (!active || now >= pulses[i].until || changed || !config.rumble ||
            !config.enabled || (base.slot != i && secondPhysical.slot != i))) StopPulse(i);
    }
    if (changed) {
        generation += 0x100000u;
        coop::Log("couch: primary mapped to physical slot %d", replacement >= 0 ? replacement : index);
    }
    Pad next = replacement >= 0 ? secondPhysical : base;
    Pad current = replacement >= 0 ? base : secondPhysical;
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
    const unsigned consumed=guestHeld;
    Gate(guestHeld,current);
    guestPhysical = current.slot;
    // Expose a stable logical P2 id so exchanging the two controllers
    // doesn't trigger a leave or discard the current character.
    if (current.connected) current.slot = secondPhysical.slot;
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
    if (resetEdges.exchange(false) || !active) {
        first.pressed = first.released = current.pressed = current.released = 0;
    }
    previous = current;
    return current;
}

const Pad& Primary() { return first; }
#ifdef COUCH_INPUT_TEST
bool LabFocused() { return inFront.load() && !waitNeutral.load(); }
#endif

unsigned FocusEpoch() {return focusEpoch.load();}
void GuardGuestExit() {guestInPanel=true;}
void Personal(bool available, bool open) {
    const Pack target = !available ? Pack::Off : open ? Pack::Open : Pack::Available;
    if (!available && hostPulse.exchange(0)) ++generation;
    const Pack old = pack.exchange(target);
    if (old == target) return;
    if (old == Pack::Open) hostRelease |= Gestures(first);
    ++generation;
}

void FullMenu() {
    if (pack.load() == Pack::Off || SharedMenu() || inspecting.load() || !Foreground() || !first.connected) return;
    hostRelease |= Gestures(first);
    hostPulse = 4;
    ++generation;
}

void SetSharedMenu(bool active, bool openBag) {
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
    if (!bagPulse.load() && !hostPulse.load() && !inspecting.load() && Foreground()) {
        tabPulse = 4;
        ++generation;
    }
}

void Vibrate(int player, float intensity, int ms) {
    const int slot = player == 1 ? first.slot : player == 2 ? guestPhysical : -1;
    if (slot < 0 || slot >= XUSER_MAX_COUNT) return;
    const auto& config = coop::home::Config();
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
XINPUT_VIBRATION motors[4]{};
DWORD WINAPI FakeRead(DWORD device, XINPUT_STATE* out) {
    if (device >= 4 || !plugged[device]) return ERROR_DEVICE_NOT_CONNECTED;
    *out = {1, reports[device]};
    return ERROR_SUCCESS;
}
DWORD WINAPI FakeWrite(DWORD device, XINPUT_VIBRATION* out) {
    assert(device < 4);
    motors[device] = *out;
    return ERROR_SUCCESS;
}
}
int main() {
    using namespace couch_input;
    exeEnd = UINTPTR_MAX;
    readPad = FakeRead;
    writePad = FakeWrite;
    Reserve(0);
    reports[1].wButtons = XINPUT_GAMEPAD_START;
    assert(Poll().pressed == XINPUT_GAMEPAD_START);
    assert(Poll().pressed == 0);
    XINPUT_STATE out{};
    assert(GetState(1,&out) == ERROR_DEVICE_NOT_CONNECTED);
    assert(GetState(0,&out) == ERROR_SUCCESS && !out.Gamepad.wButtons);
    auto native = [&]() {
        assert(GetState(0,&out) == ERROR_SUCCESS);
        return out.Gamepad;
    };
    // Solo B and ordinary co-op attacks pass through. Both openers and the
    // quick-furnace chord must disappear before native Step consumes them.
    reports[0].wButtons = XINPUT_GAMEPAD_B;
    assert(native().wButtons == XINPUT_GAMEPAD_B);
    Personal(true,false);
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
    assert(Poll(false,false).slot==1); // no takeover by leave chord
    reports[0]={};
    Poll(false,false);
    reports[0].wButtons=reports[1].wButtons=XINPUT_GAMEPAD_START;
    auto concurrent=Poll(false,false);
    assert(concurrent.slot==1 && concurrent.pressed==XINPUT_GAMEPAD_START);
    reports[0]=reports[1]={};
    Poll(false,false);
    reports[0].wButtons=XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_X;
    reports[0].bRightTrigger=200;
    auto joined=Poll(false,false);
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
    assert(Poll(false,false).slot==1);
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
}
#endif
