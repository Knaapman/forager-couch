#pragma once
#include <algorithm>
#include <array>

namespace coop::belt {
// A preference is an ordered list of item types, never a stack or an
// inventory index. The same seat can use it in another world, where only
// items actually present in that world's pack can be selected or spent.
constexpr int quickItems[]={54,55,56,60,64,69,82,83,88};
inline bool Quick(int id){
    for(int item:quickItems) if(item==id) return true;
    return false;
}
using Pins=std::array<int,5>;
using Sheet=std::array<Pins,4>;
inline int Count(const Pins& pins){
    return int(std::find(pins.begin(),pins.end(),0)-pins.begin());
}
inline int Position(const Pins& pins,int item){
    const auto at=std::find(pins.begin(),pins.end(),item);
    return item>0 && at!=pins.end()?int(at-pins.begin()):-1;
}
inline bool Valid(const Pins& pins){
    const int n=Count(pins);
    for(int i=0;i<int(pins.size());++i)
        if(i<n ? !Quick(pins[i]) || Position(pins,pins[i])!=i : pins[i]!=0) return false;
    return true;
}
inline bool Toggle(Pins& pins,int item){
    if(!Quick(item) || !Valid(pins)) return false;
    const int pos=Position(pins,item);
    if(pos>=0){
        std::move(pins.begin()+pos+1,pins.end(),pins.begin()+pos);
        pins.back()=0;
        return true;
    }
    if(pins.back()) return false;
    pins[Count(pins)]=item;
    return true;
}
} // namespace coop::belt
