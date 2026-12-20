#pragma once
#include "yyc.h"
#include <initializer_list>
namespace couch_input { struct Pad; }
namespace coop::couch_place {
// A confirmed personal skill choice is routed to this one native Step.
inline thread_local yyc::CInstance* skillChoice=nullptr;
bool Install();
int TimerOwner(yyc::CInstance* self);
void AdvanceTimer(yyc::CInstance* guest);
bool Active(int owner);
void Begin(yyc::CInstance* first,int id,int structure,int owner);
void Close(int owner);
void Step(const couch_input::Pad& pad,int owner);
// Coordinates are fractions of the owning viewport. The HUD can have
// a different pixel resolution from the actual game camera.
struct PreviewArea {
    double cursor=0,builder=0,height=0;
    bool Covers(double center,double half) const {
        return height>0 && center+half>cursor-34./height && center-half<cursor+14./height;
    }
    bool Obstructs(double center,double half) const {
        return Covers(center,half) ||
               (height>0 && center+half>builder-20./height && center-half<builder+12./height);
    }
    double HintY(double half,bool stacked) const {
        if(!(height>0)) return .79;
        for(double center:{.79,.34,.57,.67,.26,.48}) {
            // In a horizontal split the partner's warning and placement
            // notifications use the middle of the screen at 32% of this half.
            if(stacked && center-half<.39 && center+half>.25) continue;
            if(Obstructs(center,half)) continue;
            return center;
        }
        // Hide the optional hint when neither subject is clear.
        return -1;
    }
};
#ifdef COUCH_FOUR
constexpr int cursorCount=4;
// Total live co-op previews, independent of the currently selected guest.
int Count();
#else
constexpr int cursorCount=2;
#endif
inline PreviewArea previews[cursorCount];
void Draw(int owner,bool bottom);
yyc::CInstance* Focus(int owner);
}
