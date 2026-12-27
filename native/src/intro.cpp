// Derived from melogo5/forager-coop intro.cpp, MIT. See LICENSE.
// Keep both native Create events and normal room cleanup. On the first
// input screen let the game's own Destroy event save the choice and open
// the correct next room, including any first-run setup.
#include "intro.h"
#include "couch_input.h"

#include <windows.h>
#include "MinHook.h"
#include "log.h"
#include "yyc.h"

namespace coop {

namespace {

constexpr uint32_t kHumbleLogoCreate = 0x00EBBF90;  // gml_Object_objHumbleBundleLogo_Create_0
constexpr uint32_t kHopFrogLogoCreate = 0x00EB3BB0;  // gml_Object_objHopFrogLogo_Create_0
constexpr int kRoomInputSelect = 5;                  // rmInputSelect, the room after the logos
constexpr int kInputObject=246;
#ifdef COUCH_INPUT_TEST
constexpr uint32_t kInputEvent=0x00EC0CA0; // objInputSelect Step_1, lab only
#else
constexpr uint32_t kInputEvent=0x00EBF070; // objInputSelect Step_0, Steam 6160665
bool startupPending=true; // accessed only on the game thread
#endif
yyc::EventFn inputStep=nullptr;

yyc::EventFn g_origHumbleCreate = nullptr;
yyc::EventFn g_origHopFrogCreate = nullptr;

#ifndef COUCH_INPUT_TEST
bool PickerValue(int id,int slot,double expected){
    yyc::RValue v{};
    const bool match=yyc::GetVar(id,slot,&v) && yyc::IsNumber(v) && yyc::ToReal(v)==expected;
    yyc::Free(&v);
    return match;
}

bool ReadMode(yyc::CInstance* self,double list,double& mode){
    using namespace yyc;
    RValue args[]={Real(list),Real(5)}, result{};
    const bool valid=CallBuiltin("ds_list_find_value",self,2,args,&result) && IsNumber(result);
    if(valid) mode=ToReal(result);
    Free(&result);
    return valid;
}

bool ChooseController(yyc::CInstance* self){
    using namespace yyc;
    if(!self || GetBuiltinReal(self,va::YYVar_room)!=kRoomInputSelect ||
       GetBuiltinReal(self,va::YYVar_object_index)!=kInputObject) return false;
    const int id=int(GetBuiltinReal(self,va::YYVar_id));
    // Begin Step has run. Leave any existing choice or transition alone.
    if(FindInstance(id)!=self || IsDeactivated(self) || !PickerValue(id,0x596,1) ||
       !PickerValue(id,0x790,0) || !PickerValue(id,0x5DB,0)) return false;
    const int slot=couch_input::StartupPad();
    if(slot<0 || slot>=4 || !CallReal(self,"gamepad_is_connected",{double(slot)}) ||
       CallReal(self,"keyboard_check",{1}) || CallReal(self,"keyboard_check_pressed",{1}) ||
       CallReal(self,"mouse_check_button",{-1}) || CallReal(self,"mouse_check_button_pressed",{-1}))
        return false;

    const auto* options=GlobalVar(0x6BD);
    if(!options || !IsNumber(*options)) return false;
    const double list=ToReal(*options);
    if(!(list>=0) || !CallReal(self,"ds_exists",{list,kDsTypeList}) ||
       !(CallReal(self,"ds_list_size",{list})>=6)) return false;
    double oldMode=0;
    if(!ReadMode(self,list,oldMode) || (oldMode!=0 && oldMode!=1 && oldMode!=2 && oldMode!=3))
        return false;
    auto* pad=GlobalVar(0x52E);
    if(!pad || !IsNumber(*pad)) return false;
    const RValue oldPad=*pad;
    // The Windows picker's Controller branch writes 2 to options[5].
    // Use the logical slot seen by GameMaker, never a hidden guest device.
    constexpr double controller=2;
    *pad=Real(slot);
    CallReal(self,"ds_list_set",{list,5,controller});
    RValue result{};
    double mode=0;
    const bool chosen=ReadMode(self,list,mode) && mode==controller &&
                      CallBuiltin("instance_destroy",self,0,nullptr,&result);
    Free(&result);
    if(!chosen){
        CallReal(self,"ds_list_set",{list,5,oldMode});
        pad=GlobalVar(0x52E);
        if(pad && IsNumber(*pad)) *pad=oldPad;
        return false;
    }
    Log("intro: native picker selected Controller on slot %d",slot);
    return true;
}
#endif

void __cdecl InputFrame(yyc::CInstance* self,yyc::CInstance* other){
#ifdef COUCH_INPUT_TEST
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    const bool screen=self && yyc::GetBuiltinReal(self,yyc::va::YYVar_room)==kRoomInputSelect &&
        yyc::GetBuiltinReal(self,yyc::va::YYVar_object_index)==kInputObject;
    if(screen && pid==GetCurrentProcessId()) lab::choice.Next(true);
    else if(lab::choice.frame.load()) lab::EndSelection();
#else
    // Never retry after handing the screen to the player. No synthetic
    // buttons, title navigation or save selection, even on a later visit.
    if(startupPending){
        startupPending=false;
        if(ChooseController(self)) return;
        Log("intro: leaving input choice to player");
    }
#endif
    inputStep(self,other);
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

void EndIntro(){
#ifdef COUCH_INPUT_TEST
    lab::EndSelection();
#else
    startupPending=false;
#endif
}

bool IntroInstall() {
    bool ok = Hook(kHumbleLogoCreate, reinterpret_cast<void*>(&HumbleCreateHook), &g_origHumbleCreate);
    ok = Hook(kHopFrogLogoCreate, reinterpret_cast<void*>(&HopFrogCreateHook), &g_origHopFrogCreate) && ok;
    return Hook(kInputEvent,reinterpret_cast<void*>(&InputFrame),&inputStep) && ok;
}

}  // namespace coop
