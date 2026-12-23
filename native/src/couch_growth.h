#pragma once
#include "couch_sample.h"
#include "yyc.h"
#include "MinHook.h"
#include <cstring>

// Study build only. Observe the outer native function once. It is not safe
// to equate a successful script call with a natural resource spawn.
namespace coop::growth {
using namespace yyc;
constexpr uint32_t spawn=0x00749E80, single=0x00750710;
inline ScriptFn originals[2]{};
inline bool installed=false;
inline thread_local bool inside=false;
inline uint64_t epoch=0;
inline int budget=0;

inline void Name(char (&label)[73],const StackFrame* frame) {
    strcpy_s(label,"unknown");
    if(!frame || !frame->name || std::strncmp(frame->name,"gml_",4)) return;
    for(int i=0;i<72;++i) {
        const auto c=frame->name[i];
        if(!c) {label[i]=0;return;}
        if(!((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_')) {
            strcpy_s(label,"unknown");return;
        }
        label[i]=c;
    }
    label[72]=0;
}
template<int Index>
RValue* __cdecl Survey(CInstance* first,CInstance* other,RValue* result,int argc,RValue** args) {
    const auto original=originals[Index];
    if(!installed || inside || !balance::meter.running || balance::fight.room!=kRoomGame)
        return original(first,other,result,argc,args);
    if(epoch!=balance::generation) {epoch=balance::generation;budget=256;}
    if(!budget) return original(first,other,result,argc,args);
    char label[73]{};
    Name(label,TopFrame());
    RValue* ret=nullptr;
    inside=true;
    __try {ret=original(first,other,result,argc,args);}
    __finally {inside=false;}
    if(!balance::meter.running || !budget || epoch!=balance::generation) return ret;
    const auto raw=ret && IsNumber(*ret)?ToReal(*ret):0.;
    const auto* outcome=raw==kNoOne?"none":"unknown";
    int object=-1;
    if(raw>=100000. && raw<2147483647. && raw==std::floor(raw)) {
        auto* instance=FindInstance(int(raw));
        if(instance && !IsDeactivated(instance)) {
            const auto num=GetBuiltinReal(instance,va::YYVar_object_index);
            if(num>=0 && num<65536 && num==std::floor(num)) {
                object=int(num);outcome="live";
            }
        }
    }
    Log("couch: growth mode=%s script=%s source=%s result=%s object=%d",
        balance::meter.joined?"coop":"solo",Index?"single":"spawn",label,outcome,object);
    if(!--budget) Log("couch: growth sample capped");
    return ret;
}
inline void Install() {
    installed=MH_CreateHook(At<void*>(spawn),reinterpret_cast<void*>(&Survey<0>),
                reinterpret_cast<void**>(&originals[0]))==MH_OK &&
        MH_CreateHook(At<void*>(single),reinterpret_cast<void*>(&Survey<1>),
                reinterpret_cast<void**>(&originals[1]))==MH_OK;
    Log("couch: growth study %s",installed?"ready":"unavailable");
}
} // namespace coop::growth
