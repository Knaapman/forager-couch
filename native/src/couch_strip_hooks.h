#pragma once
#include "couch_strip.h"
#include "MinHook.h"
#include "log.h"
#include <intrin.h>

// Steam 6160665. Keep WorldControl in charge of XP, coin formatting,
// animations, buff timers, and gameplay. Only change draw coordinates.
// A narrow call-site filter also leaves co-op's own draws unmodified.
namespace coop::strip {
using namespace yyc;
using PartFn=void(__cdecl*)(CInstance*,int,int,float,float,float,float,float,float);
using BuiltinFn=void(__cdecl*)(CInstance*,CInstance*,RValue*,int,int,RValue**);
using RectFn=void(__cdecl*)(float,float,float,float,bool);
inline RectFn rect=nullptr;
inline PartFn part=nullptr;
inline BuiltinFn builtin=nullptr;
inline EventFn controls=nullptr,node=nullptr;

inline void __cdecl Controls(CInstance* s,CInstance* o) {
    prepared=false;
    if(Cards() && couch::IsPartyRoom(int(GetBuiltinReal(s,va::YYVar_room)))) {
        const double w=CallReal(s,"display_get_gui_width",{}),h=CallReal(s,"display_get_gui_height",{});
        if(w>=640 && h>=360 && std::isfinite(w) && std::isfinite(h)) {
            row=Fit(w,h);
            prepared=true;
        }
    }
    controls(s,o);
}
inline void __cdecl StaminaFrame(float l,float t,float r,float b,bool outline) {
    if(_ReturnAddress()==At<void*>(0x009252b2) && !outline && Compact()) return;
    rect(l,t,r,b,outline);
}
inline void __cdecl Part(CInstance* s,int sprite,int frame,float l,float t,float w,float h,float x,float y) {
    if(sprite==1271 && Compact()) {
        switch(reinterpret_cast<uintptr_t>(_ReturnAddress())-g_imageDelta) {
        case 0x9254c1: case 0x926e53: case 0x927038: case 0x92721d: return;
        }
    }
    part(s,sprite,frame,l,t,w,h,x,y);
}
inline void __cdecl Builtin(CInstance* s,CInstance* other,RValue* r,int n,int index,RValue** args) {
    const auto site=reinterpret_cast<uintptr_t>(_ReturnAddress())-g_imageDelta;
    if(site>=0x926c69 && site<=0x92d1e6 && args && Compact()) {
        // Substitute a local argument list. The runner owns every original
        // value including strings and must still release them normally.
        if(n==12 && (site==0x928cc0 || site==0x9290a9) &&
           IsNumber(*args[0]) && ToReal(*args[0])==1275 && IsNumber(*args[6]) && IsNumber(*args[8])) {
            RValue* a[12];std::copy_n(args,12,a);
            auto x=Real(row.X(ToReal(*a[6]))),sx=Real(row.factor*ToReal(*a[8]));
            a[6]=&x;a[8]=&sx;
            return builtin(s,other,r,n,index,a);
        }
        if(site==0x926c69 && n==12 && IsNumber(*args[0]) && ToReal(*args[0])==1271) return;
        if(site==0x92d1e6 && n==6) {
            const double scale=.86*row.unit;
            auto x=Real(row.coin+25*row.unit),y=Real(20+9*scale),sz=Real(scale);
            RValue* a[]={&x,&y,args[2],&sz,&sz,args[5]};
            return builtin(s,other,r,n,index,a);
        }
        if(site==0x92a0ff && n==6 && row.factor<.49 && IsNumber(*args[3]) && IsNumber(*args[4])) {
            const double scale=row.factor/.49;
            auto y=Real(20+9*scale),sx=Real(scale*ToReal(*args[3])),sy=Real(scale*ToReal(*args[4]));
            RValue* a[]={args[0],&y,args[2],&sx,&sy,args[5]};
            return builtin(s,other,r,n,index,a);
        }
    }
    builtin(s,other,r,n,index,args);
}
inline bool ToolbarNode(CInstance* self) {
    if(!self || GetBuiltinReal(self,va::YYVar_object_index)!=226) return false;
    const int id=int(GetBuiltinReal(self,va::YYVar_id));
    if(id<=0 || FindInstance(id)!=self) return false;
    RValue owner{};
    const double key=GetVar(id,0x1e,&owner) && IsNumber(owner)?ToReal(owner):-1.;
    Free(&owner);
    if(!(key>0 && key<2147483647 && std::floor(key)==key)) return false;
    auto* manager=FindInstance(int(key));
    if(!manager || GetBuiltinReal(manager,va::YYVar_object_index)!=223) return false;
    // The toolbar manager also owns its settings checklist. Keep the
    // checklist visible when opened with mouse controls.
    RValue panel{};
    const double config=GetVar(int(key),0x12d,&panel) && IsNumber(panel)?ToReal(panel):-1;
    Free(&panel);
    if(config>0 && config<2147483647 && std::floor(config)==config && FindInstance(int(config))) {
        RValue enabled{};
        const bool open=GetVar(int(config),0x1d3,&enabled) && IsNumber(enabled) && ToReal(enabled)>0;
        Free(&enabled);
        if(open) return false;
    }
    return true;
}
inline void __cdecl Node(CInstance* self,CInstance* other) {
    if(Compact() && ToolbarNode(self)) {
        // The native zero-opacity path calculates the layout then skips
        // painting. Keep the toolbar's input, selection and step events.
        RValue r{};
        At<ScriptFn>(0x0080d000)(self,other,&r,0,nullptr);
        Free(&r);
        return;
    }
    node(self,other);
}
inline void Install() {
    auto hook=[](uint32_t va,auto fn,auto* saved) {
        return MH_CreateHook(At<void*>(va),reinterpret_cast<void*>(fn),
                             reinterpret_cast<void**>(saved))==MH_OK;
    };
    installed=hook(0x00922da0,&Controls,&controls) && hook(0x016e6700,&Part,&part) &&
              hook(0x016ff3d0,&StaminaFrame,&rect) &&
              hook(va::YYGML_CallBuiltin,&Builtin,&builtin) && hook(0x00dd4160,&Node,&node);
    Log("couch: player cards %s",installed?"ready":"unavailable, using original HUD");
}
}
