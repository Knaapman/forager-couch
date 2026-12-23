#include "MinHook.h"
#include "log.h"
#include "puppet.h"
#include "local_events.h"
#include "debugport.h"
#include "couch.h"
#include "intro.h"
#include "couch_combat.h"
#include "couch_probe.h"
#ifdef COUCH_GROWTH_STUDY
#include "couch_growth.h"
#endif
#include "couch_place.h"
#include "couch_home.h"
#include "couch_input.h"
#include "couch_meals.h"
#include "gui.h"
#ifdef COUCH_FOUR
#include "couch_strip_hooks.h"
#endif
#include <algorithm>
#include <cmath>
namespace coop {
namespace couch_skills {bool Install();}
namespace {
yyc::EventFn originalMenu,originalMenuDraw;
// Steam build 6160665. The YYC event table pairs objMainMenuControl
// Step_0 with Draw_64 (GUI), immediately before the world-space Draw_0.
constexpr uint32_t menuStep=0x00E95C80,menuGui=0x00E9BAA0;
void __cdecl MenuDraw(yyc::CInstance* self,yyc::CInstance* other){
    using namespace yyc;
    const int id=int(GetBuiltinReal(self,va::YYVar_id));
    originalMenuDraw(self,other);
    if(FindInstance(id)!=self || IsDeactivated(self) || GetBuiltinReal(self,va::YYVar_room)!=7 ||
       GetBuiltinReal(self,va::YYVar_object_index)!=239) return;
    // Keep the native Workshop count and the two game version lines.
    // Don't put the status over input selection, settings or save slots.
    for(int panel:{246,247,221,213,220,248})
        if(CallReal(self,"instance_exists",{double(panel)})) return;
    gui::Begin(self);
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    if(w>=320 && h>=180){
        const auto& c=home::Config();
        const char* status=c.enabled ? (c.dutch?"co-op klaar":"couch co-op ready")
                                     : (c.dutch?"co-op uit":"couch co-op off");
        const double s=(std::min)(w/1280.,h/720.);
        gui::Text(w-16*s,71*s,status,s,c.enabled?gui::Rgb(160,255,170):gui::Rgb(255,215,140),
                  gui::kAlignRight);
    }
    gui::End();
}

// Use only the game window's own GameMaker cursor. Preserve an existing
// hidden/custom cursor and release ownership if the game chooses a new one.
void WindowCursor(yyc::CInstance* self,bool title){
    using namespace yyc;
    static const bool supported=BuiltinAddress("window_get_cursor") && BuiltinAddress("window_set_cursor") &&
        BuiltinAddress("window_mouse_get_x") && BuiltinAddress("window_mouse_get_y");
    if(!supported) return;
    static struct {
        bool owned=false,sampled=false,padMode=false,stick=false,mouseLast=false;
        double x=0,y=0,previous=0;
    } state;
    constexpr double none=-1; // cr_none
    DWORD owner=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&owner);
    const bool focused=owner==GetCurrentProcessId();
    const double x=CallReal(self,"window_mouse_get_x"),y=CallReal(self,"window_mouse_get_y");
    const bool moved=state.sampled && (x!=state.x || y!=state.y);
    state.x=x;state.y=y;state.sampled=focused;
    bool controller=false;
    int slot=-1;
    if(focused){
        const auto* options=GlobalVar(0x6BD);
        const double list=options && IsNumber(*options)?ToReal(*options):-1;
        if(list>=0 && CallReal(self,"ds_exists",{list,kDsTypeList}) &&
           CallReal(self,"ds_list_size",{list})>=6 && CallReal(self,"ds_list_find_value",{list,5})==1){
            const auto* index=GlobalVar(0x52E);
            const double n=index && IsNumber(*index)?ToReal(*index):-1;
            if(n>=0 && n<4 && n==std::floor(n) && CallReal(self,"gamepad_is_connected",{n})){
                slot=int(n);
                controller=true;
            }
        }
    }
    const auto& pad=couch_input::Primary();
    const bool stick=!title && pad.connected && (std::abs(pad.x)>.4 || std::abs(pad.y)>.4 ||
                                               std::abs(pad.rx)>.4 || std::abs(pad.ry)>.4);
    bool request=controller && (!state.padMode || (!title && pad.connected && pad.pressed) ||
                                (stick && !state.stick));
    state.stick=stick;
    state.padMode=controller;
    if(state.owned){
        if(CallReal(self,"window_get_cursor")!=none) state.owned=false;
        else if(!controller || moved || CallReal(self,"mouse_check_button_pressed",{1}) ||
                CallReal(self,"mouse_check_button_pressed",{2})){
            CallReal(self,"window_set_cursor",{state.previous});
            state.owned=false;
            state.mouseLast=controller;
        }
        return;
    }
    if(!controller){state.mouseLast=false;return;}
    if(moved){state.mouseLast=true;return;}
    if(title && state.mouseLast && !request){
        // The title does not Poll(). Only fresh face, Start or D-pad taps
        // should reclaim the pointer after a mouse movement.
        for(int key:{32769,32770,32778,32781,32782,32783,32784})
            if(CallReal(self,"gamepad_button_check_pressed",{double(slot),double(key)})){request=true;break;}
    }
    if(!request) return;
    state.mouseLast=false;
    const double current=CallReal(self,"window_get_cursor");
    if(current!=0 && current!=-2) return; // cr_default or cr_arrow only
    state.previous=current;
    CallReal(self,"window_set_cursor",{none});
    state.owned=CallReal(self,"window_get_cursor")==none;
}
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
#ifdef COUCH_INPUT_TEST
    lab::EndSelection();
#endif
    if (couch::Active()) {
        couch::StopViews(self);
        for(int i=1;i<=3;++i) puppet::Destroy(self,net::PeerId(i));
    }
    couch::Reset(); // also clears any pending return from a solo interior
    home::EndSession();
    couch_input::Title();
    const int id=int(yyc::GetBuiltinReal(self,yyc::va::YYVar_id));
    originalMenu(self,other);
    if(yyc::FindInstance(id)!=self) return;
    ControllerStart(self,true);
    WindowCursor(self,true);
#if defined(COUCH_INPUT_TEST) && !defined(COUCH_LOG_ONLY)
    debugport::Tick(self);
#endif
}
void OnStep(yyc::CInstance* p) {
#ifdef COUCH_INPUT_TEST
    lab::EndSelection();
#endif
    home::BeginFrame(p);
    balance::Frame(p);
    probe::Step(p);
    ControllerStart(p,false);
    WindowCursor(p,false);
#if defined(COUCH_INPUT_TEST) && !defined(COUCH_LOG_ONLY)
    debugport::Tick(p);
#endif
}
}
bool InstallLocal() {
#if defined(COUCH_INPUT_TEST) && !defined(COUCH_LOG_ONLY)
    SetEnvironmentVariableW(L"COOP_DEBUG_PORT",L"1");
    debugport::Start();
#endif
    if(!couch_input::Install() || !couch::InstallViews() || !couch_place::Install() ||
       !couch_skills::Install() || !couch_meals::Install()) return false;
#ifdef COUCH_GROWTH_STUDY
    growth::Install();
#endif
#ifdef COUCH_FOUR
    strip::Install();
#endif
    if(!balance::Install()) {
        Log("couch: required interaction hook unavailable");
        return false;
    }
    if(MH_CreateHook(yyc::At<void*>(menuGui),reinterpret_cast<void*>(&MenuDraw),
                     reinterpret_cast<void**>(&originalMenuDraw))!=MH_OK)
        Log("couch: optional title status unavailable");
    return MH_CreateHook(yyc::At<void*>(menuStep), reinterpret_cast<void*>(&MenuStep),
                         reinterpret_cast<void**>(&originalMenu))==MH_OK &&
        puppet::InstallHooks(&OnStep,nullptr) && InstallLocalEvents();
}
}
