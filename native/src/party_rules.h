#pragma once
#include "party_seats.h"
#include <algorithm>
#include <cmath>

namespace coop::party {
// Only a live boss in the current room locks menu entry. Sample the
// native parent plus the two standalone bosses. Hold briefly through
// phase changes, but release immediately on travel or party teardown.
struct Encounter {
    int room=-1,linger=0;
    bool engaged=false;
    void Sample(int where,bool boss){
        if(where!=room) linger=0;
        room=where;
        if(boss) linger=15;
        else if(linger) --linger;
        engaged=linger>0;
    }
};
inline Encounter combat{};
inline bool Fighting(){return combat.engaged;}

// Time base is 60,000 units/s, including when a machine misses frames.
constexpr int window=720000, hold=90000;
struct Fall { int left=0,progress=0,helper=0; };
struct Vote {
    unsigned generation=0,yes=0;
    int caller=0,item=0,left=0;
    bool refreshed=false;
};
struct Rules {
    Fall falls[5]{};
    int target[5]{};
    unsigned armed=0,nearby=0,online=0;
    Vote vote{};
    bool failed=false;
};
inline Rules game{};
inline bool Down(int s){return Valid(s) && game.falls[s].left>0;}
inline int Seconds(int s){return Down(s)?(game.falls[s].left+59999)/60000:0;}
inline int HelpPercent(int s){return Down(s)?game.falls[s].progress*100/hold:0;}
inline bool Voting(){return game.vote.caller!=0;}
inline bool Approved(int s){return (game.vote.yes & Bit(s))!=0;}
inline int Caller(){return game.vote.caller;}
inline bool Gathered(int s){return (game.nearby & Bit(s))!=0;}
inline unsigned Fallen(){
    unsigned bits=0;
    for(int s=1;s<=capacity;++s) if(Down(s)) bits|=Bit(s);
    return bits;
}
inline void Interrupt(){
    game.armed=0;
    for(int s=1;s<=capacity;++s){
        game.falls[s].helper=game.falls[s].progress=game.target[s]=0;
    }
}
// A local relocation invalidates only this helper/target pair. Other
// players may be several seconds from expiry on the opposite island.
inline void InterruptSeat(int seat){
    if(!Valid(seat)) return;
    game.armed&=~Bit(seat);
    for(int s=1;s<=capacity;++s){
        auto& f=game.falls[s];
        if(s!=seat && f.helper!=seat) continue;
        if(f.helper){
            game.armed&=~Bit(f.helper);
            game.target[f.helper]=0;
        }
        f.progress=f.helper=0;
    }
    game.target[seat]=0;
}
inline void Knock(int seat,int seconds=12){
    if(!Joined(seat) || Down(seat)) return;
    game.falls[seat]={seconds==9 || seconds==18?seconds*60000:window};
    game.vote={};
    Interrupt();
}
inline bool Expired(int dt){
    if((Fallen() & Mask())==Mask()) return true;
    for(int s=1;s<=capacity;++s) if(Down(s)){
        if(game.falls[s].left<=dt) return true;
        game.falls[s].left-=dt;
    }
    return false;
}
// The caller chooses one reachable downed teammate. No stacking assists
// and no moving a partly charged hold between two targets.
inline bool Assist(int helper,int target,bool button,bool connected,int dt){
    if(!Valid(helper)) return false;
    int& prev=game.target[helper];
    if(!connected || Down(helper) || !Joined(helper) || !Down(target)) target=0;
    if(prev && (prev!=target || !button)){
        auto& f=game.falls[prev];
        if(f.helper==helper) f.helper=f.progress=0;
        prev=0;
        game.armed &= ~Bit(helper);
    }
    if(!connected || Down(helper)){game.armed &= ~Bit(helper);return false;}
    if(!button){game.armed |= Bit(helper);return false;}
    if(!target){game.armed &= ~Bit(helper);return false;}
    if(!(game.armed & Bit(helper))) return false;
    auto& f=game.falls[target];
    if(f.helper && f.helper!=helper){game.armed &= ~Bit(helper);return false;}
    f.helper=helper;prev=target;
    if((f.progress+=dt)<hold) return false;
    f={};prev=0;game.armed &= ~Bit(helper);return true;
}
// Only the ongoing inventory hold can commit the requested sigil. Every
// participant must still be gathered and on the same roster at commit.
inline bool Ready(int lane,int item){
    const int seat=Owner(lane);
    auto& v=game.vote;
    if(!Joined(seat) || Fallen() || game.failed || item<=0) return false;
    if(!v.caller) v={revision,Bit(seat),seat,item,900000,true};
    if(v.caller!=seat || item!=v.item || revision!=v.generation) return false;
    v.refreshed=true;
    if(v.yes!=Mask() || game.nearby!=Mask() || game.online!=Mask()) return false;
    v={};return true;
}
inline void VoteStep(unsigned nearMask,unsigned connected,unsigned pressed,bool cancelled,int dt){
    game.nearby=nearMask & Mask();game.online=connected & Mask();
    auto& v=game.vote;
    if(!Voting()) return;
    if(cancelled || !v.refreshed || revision!=v.generation || (v.left-=dt)<=0 ||
       Fallen() || game.online!=Mask()){v={};return;}
    v.refreshed=false;
    v.yes=(v.yes | pressed) & game.nearby;
    v.yes|=Bit(v.caller);
}
}
