#pragma once
#include "couch_home.h"
#include "gui.h"
#include <algorithm>

namespace coop::couch {
// The full-screen options panel starts at x=91 in a 1280x720 GUI. Keep
// the whole overlay in the remaining strip, even when a side pack is open.
namespace margin {
constexpr double left=6, right=84, center=(left+right)*.5;
#ifdef COUCH_FOUR
constexpr double top=248, step=114, height=110;
constexpr double compactStep=70, sideTop=top+4*compactStep;
static_assert(sideTop+124<=655 && top+2*step+50<=sideTop);
#else
constexpr double top=248, step=84, height=80;
#endif
}
// Attach to home::MenuPlayers. The native map can pan across the entire
// world, so drawing another world-space sprite would still lose the party.
// Resolve sprPlayerIdle (menu.cpp) from the running game, never from a file.
inline void MenuPortraits(yyc::CInstance* first,double s) {
    using namespace yyc;
    if(!first || GetBuiltinReal(first,va::YYVar_room)!=kRoomGame || !(s>0)) return;
    const auto& c=home::Config();
    const auto& p=home::Data();
    const double w=CallReal(first,"sprite_get_width",{0.});
    const double h=CallReal(first,"sprite_get_height",{0.});
    const bool sprite=w>=1 && h>=1 && w<=256 && h<=256;
    for(int i=0;i<2;++i) {
        const double x=i?p.x:GetBuiltinReal(first,va::YYVar_x);
        const double y=i?p.y:GetBuiltinReal(first,va::YYVar_y);
        if(!(x>=0 && x<1344 && y>=0 && y<1344)) continue;
        const int tint=home::Color(i?c.color2:c.color1);
        const double top=margin::top+margin::step*i;
        if(sprite) {
            const double factor=30./(std::max)(w,h);
            gui::SpritePart(0,0,0,0,w,h,(64.-w*factor*.5)*s,(top+18.-h*factor*.5)*s,
                            s*factor,s*factor,tint);
        }
        std::string island(1,char('a'+int(x)/192));
        island+=char('1'+int(y)/192);
        gui::Text(margin::center*s,(top+64)*s,island,s*.82,tint,gui::kAlignCenter);
    }
}
}
