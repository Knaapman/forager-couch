#pragma once
#include "yyc.h"
#include <cstdint>
#include <cstring>

namespace coop::mining {
inline int World(yyc::CInstance* actor) {
    if(!actor || yyc::GetBuiltinReal(actor,yyc::va::YYVar_room)!=yyc::kRoomGame) return -1;
    auto* v=yyc::GlobalVar(yyc::slot::saveFile);
    if(!v || !yyc::IsNumber(*v)) return -1;
    const auto n=yyc::ToReal(*v);
    return n>=0 && n<=99 && int(n)==n?int(n):-1;
}
// In 4.1.9 a rod reports lethal damage before the resource Step dispatches
// Destroy. Retain identity for that gap only. Cached pointers are never read.
struct Tags {
    struct Tag { const yyc::CInstance* target=nullptr; int id=0,kind=0,world=-1; uint64_t step=0; };
    Tag marks[64]{};
    uint64_t step=0,last=0;
    int pace=0;
    bool enabled=false;
    unsigned next=0;
    void Clear() { *this={}; }
    void Begin(int rate,bool measure=false) {
        // Only a reduced pace needs tags for gameplay. At normal pace the
        // meter may observe the same events, including during solo play.
        const bool track=rate!=0 || measure;
        if(pace!=rate || (enabled && !track)) Clear();
        if(!track) return;
        enabled=true;
        pace=rate;
        ++step;
    }
    void Mark(yyc::CInstance* target,int id,int kind) {
        if(!enabled || id<=0 || !target || kind<=0) return;
        const int world=World(target);
        if(world<0) return;
        marks[next++%64]={target,id,kind,world,step};
        last=step;
    }
    bool Consume(yyc::CInstance* self,int rate) {
        if(!self || !last || step-last>1 || !enabled || rate!=pace) return false;
        const auto* top=yyc::TopFrame();
        if(!top || !top->name ||
           (std::strcmp(top->name,"gml_Object_parObject_Destroy_0") &&
            std::strcmp(top->name,"gml_Object_parHerb_Destroy_0"))) return false;
        bool matched=false;
        for(auto& m:marks) {
            if(m.target!=self || step-m.step>1) continue;
            if(yyc::GetBuiltinReal(self,yyc::va::YYVar_id)==m.id &&
               yyc::GetBuiltinReal(self,yyc::va::YYVar_object_index)==m.kind &&
               World(self)==m.world) matched=true;
            m={};
        }
        return matched;
    }
};
inline Tags tags;
} // namespace coop::mining
