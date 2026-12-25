#pragma once
#include "couch_tools.h"
#include "party_seats.h"
#include "couch_pins.h"
#include "couch_home.h"

namespace coop::belt {
struct Row {
    int item[5]={-1,-1,-1,-1,-1};
    int count=0,current=-1,total=0;
};

inline const Pins& Favorites(int seat){
    static constexpr Pins empty{};
#ifdef COUCH_FOUR
    if(party::Valid(seat)) return home::Config().pins[seat-1];
#else
    (void)seat;
#endif
    return empty;
}
inline bool CustomPins(){
    for(int i=2;i<=party::capacity;++i) if(party::Joined(i) && Favorites(i)[0]) return true;
    return false;
}
struct Choice { int item=-1;unsigned generation=0; };
inline Choice choices[party::capacity+1];
inline void Clear(int seat){if(party::Valid(seat)) choices[seat]={};}
inline void Choose(int seat,int item){
    if(seat>1 && party::Joined(seat) && Quick(item))
        choices[seat]={item,party::roster[seat].generation};
}
inline int Active(int seat){
    if(seat<=1 || !party::Joined(seat)) return -1;
    const auto& c=choices[seat];
    return c.generation==party::roster[seat].generation?c.item:-1;
}
inline int Displayed(int seat,int tool){
    const int item=Active(seat);
    return item>=0?item:tool;
}
inline bool Pinned(const couch_tools::Owned& gear,int id,int seat=party::Seat()){
    const auto& pins=Favorites(seat);
    if(seat>1 && pins[0]) return Quick(id) && Position(pins,id)>=0;
    return Quick(id) && std::find(gear.bar.begin(),gear.bar.end(),id)!=gear.bar.end();
}
// Display and controller navigation use the same order. Only P1 uses
// the exact native indices, including holes and duplicate item IDs.
template<class Emit> inline void Visit(const couch_tools::Owned& gear,int seat,int tool,Emit emit,
                                      const std::map<int,int>* stock=nullptr){
    if(seat==1){
        for(int i=0;i<int(gear.bar.size());++i){
            const int id=gear.bar[i];
            if(id>=0 && id<65536) emit(id,i==gear.selected);
        }
        return;
    }
    const int quick=Active(seat);
    const auto& pins=Favorites(seat);
    auto stocked=[&](int item){
        if(!stock || !pins[0]) return true;
        const auto it=stock->find(item);
        return it!=stock->end() && it->second>0;
    };
    const int active=Pinned(gear,quick,seat) && stocked(quick)?quick:tool;
    for(const auto& t:gear.best)
        if(t.tier>0 && t.id>0) emit(t.id,t.id==active);
    if(pins[0]){
        for(int item:pins) if(Quick(item) && stocked(item)) emit(item,item==active);
        return;
    }
    for(auto at=gear.bar.begin();at!=gear.bar.end();++at)
        if(Quick(*at) && std::find(gear.bar.begin(),at,*at)==at) emit(*at,*at==active);
}
template<class Available> inline int Next(const couch_tools::Owned& gear,int seat,int tool,int direction,Available available){
    if(seat<2 || !party::Joined(seat) || !direction) return -1;
    int ids[couch_tools::KindCount+sizeof(quickItems)/sizeof(quickItems[0])];
    int count=0,current=-1;
    Visit(gear,seat,tool,[&](int item,bool selected){
        if(selected) current=count;
        ids[count++]=item;
    });
    if(current<0) return -1;
    for(int i=0;i<count;++i){
        current=(current+(direction<0?count-1:1))%count;
        if(!Quick(ids[current]) || available(ids[current])) return ids[current];
    }
    return -1;
}
inline Row Select(const couch_tools::Owned& gear,int seat,int tool,const std::map<int,int>* stock=nullptr) {
    Row row;
    if(seat<1 || seat>4) return row;
    int selected=-1;
    Visit(gear,seat,tool,[&](int,bool active) {
        if(active) selected=row.total;
        ++row.total;
    },stock);
    if(!row.total) return row;
    constexpr int width=sizeof(row.item)/sizeof(row.item[0]);
    row.count=(std::min)(row.total,width);
    // A short row stays still. A longer one shows the two previous
    // and two next choices, wrapping around either end of the belt.
    const int first=row.total>width && selected>=0 ? (selected+row.total-width/2)%row.total : 0;
    int index=0;
    Visit(gear,seat,tool,[&](int id,bool active) {
        const int slot=(index++ + row.total-first)%row.total;
        if(slot<row.count) row.item[slot]=id;
        if(active) row.current=slot;
    },stock);
    return row;
}
} // namespace coop::belt
