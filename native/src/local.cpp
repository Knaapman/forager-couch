#include "MinHook.h"
#include "log.h"
#include "puppet.h"
#include "local_events.h"
#include "debugport.h"
#include "couch.h"
#include "couch_combat.h"
#include "couch_probe.h"
#ifdef COUCH_GROWTH_STUDY
#include "couch_growth.h"
#endif
#include "couch_place.h"
#include "couch_home.h"
#include "couch_input.h"
#include "couch_meals.h"
namespace coop {
namespace couch_skills {bool Install();}
namespace {
yyc::EventFn originalMenu;
// Some starts skip the input picker when switching focus. A deliberate Start
// on the title screen should let a couch player recover without a mouse.
int preferred=-1, loading=0;
void ControllerStart(yyc::CInstance* self,bool title) {
    using namespace yyc;
    if(title && GetBuiltinReal(self,va::YYVar_room)!=7) return;
    if(!title && (couch_input::SharedMenu() || home::SettingsOpen())) return;
    // Loading a world can reload the mouse preference from disk. Carry only
    // an explicit Start selection across that transition, once and briefly.
    int selected=-1;
    const bool carry=!title && loading>0;
    if(carry) --loading;
    if(!title && !carry && !(couch_input::Primary().pressed & XINPUT_GAMEPAD_START)) return;
    DWORD owner=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&owner);
    if(owner!=GetCurrentProcessId()) return;
    auto* options=GlobalVar(0x6BD);
    auto* index=GlobalVar(0x52E);
    if(!options || !index || !IsNumber(*options) || !IsNumber(*index)) return;
    const auto list=ToReal(*options);
    if(list<0 || !CallReal(self,"ds_exists",{list,kDsTypeList}) ||
        CallReal(self,"ds_list_size",{list})<6 || CallReal(self,"ds_list_find_value",{list,5})!=0) return;
    for(int i=0;i<4;i++){
        if(!CallReal(self,"gamepad_is_connected",{double(i)})) continue;
        if((carry && preferred==i) || (!title && (couch_input::Primary().pressed & XINPUT_GAMEPAD_START)) ||
           (title && CallReal(self,"gamepad_button_check_pressed",{double(i),32778}))) {
            selected=i;
            break;
        }
    }
    if(selected<0) return;
    index=GlobalVar(0x52E);
    if(!index || !IsNumber(*index)) return;
    *index=Real(selected);
    CallReal(self,"ds_list_set",{list,5,1});
    preferred=selected;
    loading=title ? 150 : 0;
    Log("couch: %s selected controller %d",title ? "menu start" : carry ? "world load" : "world start",selected);
}
void __cdecl MenuStep(yyc::CInstance* self, yyc::CInstance* other) {
    if (couch::Active()) {
        couch::StopViews(self);
        puppet::Destroy(self, couch::kPeer);
    }
    couch::Reset(); // also clears any pending return from a solo interior
    home::EndSession();
    couch_input::Title();
    originalMenu(self,other);
    ControllerStart(self,true);
#ifdef COUCH_INPUT_TEST
    debugport::Tick(self);
#endif
}
void OnStep(yyc::CInstance* p) {
    home::BeginFrame(p);
    balance::Frame(p);
    probe::Step(p);
    ControllerStart(p,false);
#ifdef COUCH_INPUT_TEST
    debugport::Tick(p);
#endif
}
}
bool InstallLocal() {
#ifdef COUCH_INPUT_TEST
    SetEnvironmentVariableW(L"COOP_DEBUG_PORT",L"1");
    debugport::Start();
#endif
    if(!couch_input::Install() || !couch::InstallViews() || !couch_place::Install() ||
       !couch_skills::Install() || !couch_meals::Install()) return false;
#ifdef COUCH_GROWTH_STUDY
    growth::Install();
#endif
    if(!balance::Install()) Log("couch: optional melee and sampling features unavailable");
    return MH_CreateHook(yyc::At<void*>(0x00E95C80), reinterpret_cast<void*>(&MenuStep),
                         reinterpret_cast<void**>(&originalMenu))==MH_OK &&
        puppet::InstallHooks(&OnStep,nullptr) && InstallLocalEvents();
}
}
