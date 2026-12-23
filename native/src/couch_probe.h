#pragma once
#include "couch_buffs.h"
#include "couch_sample.h"
#include "yyc.h"

// Observe one P1 timed potion at a time. Never set a buff, spend an item,
// call UseItem or attribute an unrelated active row to the last drink.
namespace coop::probe {
using namespace yyc;
constexpr int buffSlot=0xD2;
inline int Length(CInstance* first,const char* fn,int n,RValue* args,int limit) {
    RValue out{};
    const double v=CallBuiltin(fn,first,n,args,&out) && IsNumber(out)?ToReal(out):-1.;
    Free(&out);
    return v>=0 && v<=limit && v==std::floor(v)?int(v):-1;
}
inline bool Read(int id,CInstance* first,couch_buffs::Sample& s,int only=-1) {
    if(!first || id<=0 || FindInstance(id)!=first || IsDeactivated(first)) return false;
    RValue array{};
    bool good=GetVar(id,buffSlot,&array) && (array.kind&kKindMask)==kArray;
    s.rows=good?Length(first,"array_height_2d",1,&array,couch_buffs::kRowLimit):0;
    good=s.rows>0 && only<s.rows;
    for(int row=0;good && row<s.rows;++row) {
        if(only>=0 && row!=only) continue;
        RValue args[]={array,Real(row)};
        const int width=Length(first,"array_length_2d",2,args,kArray2dStride);
        // Array access beyond a row's end would grow that row.
        if(width<0 || (only>=0 && !width)) {good=false;break;}
        if(!width) {s.flag[row]=0;continue;}
        RValue v{};
        good=GetVarAt(id,buffSlot,row*kArray2dStride,&v) &&
             (IsNumber(v) || (v.kind&kKindMask)==kBool) && std::isfinite(ToReal(v));
        if(good) s.flag[row]=ToReal(v);
        Free(&v);
    }
    Free(&array);
    return good;
}
struct Watch {
    int id=0,item=0,row=-1,steps=0,rows=0;
    uint64_t generation=0;
    CInstance* first=nullptr;
    double previous=0;
};
inline Watch watch;
// The inventory handler resets watch before reporting another successful
// drink. Keep pending attribution separately to catch overlapping drinks.
inline couch_buffs::DelayedActivation delayed;
inline void Ambiguous(int item) {
    Log("couch: potion P1 item=%d ambiguous",item);
    delayed={};watch={};
}
inline void Candidate(int row,double remaining) {
    if(!couch_buffs::ValidRow(row) || row!=couch_buffs::ExpectedPotionRow(watch.item))
        return Ambiguous(watch.item);
    watch.row=row;
    watch.previous=remaining;
    Log("couch: potion P1 item=%d candidate=%d",watch.item,row);
    Log("couch: potion sample P1 item=%d row=%d step=%d value=%.2f",watch.item,row,watch.steps,remaining);
}
inline void Observe(int id,CInstance* first,int item,const couch_buffs::Sample& before) {
    watch={};
    if(delayed.item && delayed.generation==balance::generation) {
        Ambiguous(delayed.item);
        Ambiguous(item);
        return;
    }
    delayed={};
    couch_buffs::Sample after;
    const int expected=couch_buffs::ExpectedPotionRow(item);
    if(expected<0 || !Read(id,first,after) || expected>=after.rows) return Ambiguous(item);
    const int row=couch_buffs::NewlyActive(before,after);
    if(row<0 && !delayed.Start(item,balance::generation,before,after)) return Ambiguous(item);
    watch={id,item,row,0,after.rows,balance::generation,first};
    if(row<0) return;
    Candidate(row,after.flag[row]);
}
inline void Step(CInstance* first) {
    if(!watch.item) {
        if(delayed.item) Ambiguous(delayed.item);
        return;
    }
    if(!balance::meter.running || !balance::meter.joined || balance::hostId!=watch.id ||
       balance::generation!=watch.generation || watch.first!=first) {
        if(watch.row<0) return Ambiguous(watch.item);
        Log("couch: potion P1 item=%d interrupted",watch.item);
        watch={};return;
    }
    ++watch.steps;
    if(watch.row<0) {
        using Delay=couch_buffs::DelayedActivation;
        if(watch.steps%Delay::interval) return;
        couch_buffs::Sample now;
        if(!Read(watch.id,first,now)) return Ambiguous(watch.item);
        const int row=delayed.Poll(now,watch.steps,balance::generation);
        if(row==Delay::pending) return;
        if(row<0) return Ambiguous(watch.item);
        Candidate(row,now.flag[row]);
        return;
    }
    if(watch.steps%30) return;
    couch_buffs::Sample s;
    if(!Read(watch.id,first,s,watch.row) || watch.rows!=s.rows || watch.steps>=216000) {
        Log("couch: potion P1 item=%d interrupted",watch.item);
        watch={};
    } else if(s.flag[watch.row]<0 || s.flag[watch.row]>watch.previous) {
        Ambiguous(watch.item);
    } else if(s.flag[watch.row]==0) {
        Log("couch: potion P1 item=%d row=%d inactive by step=%d",watch.item,watch.row,watch.steps);
        watch={};
    } else watch.previous=s.flag[watch.row];
}
} // namespace coop::probe
