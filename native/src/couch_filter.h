#pragma once
#include "gui.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace coop::catalogue {
// The title, tabs and first selection never move. Reclaim unused list
// and ingredient rows below them. One page shares a stable footer height
// while moving between recipes of different complexity.
struct Compact {
    int materials=0,footer=0,unusedRows=0,unusedCosts=0;
    double Y(double base) const {
        return base-(base>=materials?unusedRows:0)-(base>=footer?unusedCosts:0);
    }
    double Height() const { return Y(414); }
};

// The catalogue stays in game order. Only the displayed row numbers are
// filtered, so changing stock never silently gives an old row a new cost.
struct Tabs {
    enum Mode { All,Ready,Missing } mode=All;
    int remembered[3]={-1,-1,-1};
    bool tilted=false;
    int position=0;
    std::vector<int> rows;
    int Size() const { return int(rows.size()); }
    bool Empty() const { return rows.empty(); }
    bool Flick(float x,int current) {
        if(std::abs(x)<.35f) tilted=false;
        if(tilted || !(std::abs(x)>.68f)) return false;
        tilted=true;
        if(!Empty()) remembered[mode]=current;
        mode=Mode((int(mode)+(x>0?1:2))%3);
        return true;
    }
    template<class List,class Identity>
    void Restore(const List& items,int& row,Identity id) const {
        for(int i=0;i<int(items.size());++i) if(id(items[i])==remembered[mode]) {
            row=i;
            break;
        }
    }
    // Return true when the active row disappears or reappears. Callers
    // must discard a simultaneous confirm, even when its index is reused.
    template<class IsReady>
    bool Update(int size,int& row,IsReady ready) {
        return Filter(size,row,[&](int i){return mode==All || ready(i)==(mode==Ready);});
    }
    template<class Show>
    bool Filter(int size,int& row,Show show) {
        const bool blank=Empty();
        rows.clear();
        for(int i=0;i<size;++i)
            if(show(i)) rows.push_back(i);
        position=0;
        if(Empty()) return !blank;
        auto at=std::lower_bound(rows.begin(),rows.end(),row);
        if(at==rows.end()) --at;
        position=int(at-rows.begin());
        const bool changed=blank || row!=*at;
        row=*at;
        return changed;
    }
    void Draw(double x,double y,double s,int accent,bool nl,const char* positive=nullptr,const char* negative=nullptr) const {
        const int soft=gui::Rgb(177,197,217);
        const char* labels[]={nl?"alles":"all",positive?positive:(nl?"klaar":"ready"),negative?negative:(nl?"tekort":"missing")};
        gui::Fill({x+10*s,y+46*s,x+422*s,y+75*s},gui::Rgb(31,49,73),.97);
        // The small lateral chevrons distinguish a stick flick from R3.
        gui::Text(x+31*s,y+60*s,"rs",s*.60,soft,gui::kAlignCenter);
        for(int side:{-1,1}) for(int i=0;i<5;++i) {
            const double dx=31+side*(17-i);
            for(int sign:{-1,1}) {
                const double dy=60+sign*i;
                gui::Fill({x+(dx-1)*s,y+(dy-1)*s,x+(dx+1)*s,y+(dy+1)*s},soft,1.);
            }
        }
        for(int i=0;i<3;++i) {
            const double mid=x+(112+i*120)*s;
            if(mode==i) {
                gui::Fill({mid-59*s,y+46*s,mid+59*s,y+75*s},gui::Rgb(37,76,101),1.);
                gui::Fill({mid-56*s,y+72*s,mid+56*s,y+75*s},accent,1.);
            }
            gui::Text(mid,y+59*s,labels[i],s*.71,i==mode?gui::kWhite:soft,gui::kAlignCenter);
        }
    }
};
}
