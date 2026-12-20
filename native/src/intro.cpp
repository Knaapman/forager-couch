// Derived from melogo5/forager-coop intro.cpp, MIT. See LICENSE.
// Local diagnostic startup only. The player DLL contains no startup hooks.
#ifdef COUCH_INPUT_TEST
// Startup splashes: rmHumbleLogo (objHumbleBundleLogo) and rmHopFrogLogo (objHopFrogLogo). In the lab build,
// each logo's Create sends the game straight on to rmInputSelect - where objHopFrogLogo goes itself on Windows
// once it is done. The logos only draw, play their jingle and prefetch their textures; their Room End / CleanUp
// still run, so the jingle is stopped and the textures flushed as usual.
#include "intro.h"

#include <windows.h>


#include "MinHook.h"
#include "log.h"
#include "yyc.h"

namespace coop {

namespace {

constexpr uint32_t kHumbleLogoCreate = 0x00EBBF90;  // gml_Object_objHumbleBundleLogo_Create_0
constexpr uint32_t kHopFrogLogoCreate = 0x00EB3BB0;  // gml_Object_objHopFrogLogo_Create_0
constexpr int kRoomInputSelect = 5;                  // rmInputSelect, the room after the logos
constexpr uint32_t kInputBeginStep = 0x00EC0CA0; // objInputSelect Step_1, 6160665
constexpr int kInputObject=246;
yyc::EventFn inputBegin=nullptr;

yyc::EventFn g_origHumbleCreate = nullptr;
yyc::EventFn g_origHopFrogCreate = nullptr;

void __cdecl InputFrame(yyc::CInstance* self,yyc::CInstance* other){
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    const bool screen=self && yyc::GetBuiltinReal(self,yyc::va::YYVar_room)==kRoomInputSelect &&
        yyc::GetBuiltinReal(self,yyc::va::YYVar_object_index)==kInputObject;
    if(screen && pid==GetCurrentProcessId()) lab::choice.Next(true);
    else if(lab::choice.frame.load()) lab::EndSelection();
    inputBegin(self,other);
}

void SkipLogo(yyc::CInstance* self, const char* which) {
    yyc::RValue target = yyc::Real(kRoomInputSelect);
    yyc::RValue result{};
    const bool requested=yyc::CallBuiltin("room_goto", self, 1, &target, &result);
    yyc::Free(&result);
    Log("intro: %s logo skip %s", which, requested ? "requested" : "unavailable");
}

void __cdecl HumbleCreateHook(yyc::CInstance* self, yyc::CInstance* other) {
    g_origHumbleCreate(self, other);
    SkipLogo(self, "Humble Bundle");
}

void __cdecl HopFrogCreateHook(yyc::CInstance* self, yyc::CInstance* other) {
    g_origHopFrogCreate(self, other);
    SkipLogo(self, "HopFrog");
}

bool Hook(uint32_t va, void* detour, void* original) {
    const MH_STATUS status = MH_CreateHook(yyc::At<void*>(va), detour, static_cast<void**>(original));
    if (status != MH_OK) Log("intro: hook @ VA %08X failed: %s", va, MH_StatusToString(status));
    return status == MH_OK;
}

}  // namespace

bool IntroInstall() {
    bool ok = Hook(kHumbleLogoCreate, reinterpret_cast<void*>(&HumbleCreateHook), &g_origHumbleCreate);
    ok = Hook(kHopFrogLogoCreate, reinterpret_cast<void*>(&HopFrogCreateHook), &g_origHopFrogCreate) && ok;
    return Hook(kInputBeginStep,reinterpret_cast<void*>(&InputFrame),&inputBegin) && ok;
}

}  // namespace coop
#endif
