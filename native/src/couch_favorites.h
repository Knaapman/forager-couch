#pragma once
#include "couch_belt.h"
#include "couch_items.h"
#include "gui.h"

namespace coop::favorites {
struct Page {
    bool open=false;
    int row=0,axis=0,hold=0,flash=0;
    std::array<int,5> amount{};
};
inline bool Save(int seat,const belt::Pins& pins){
    if(!party::Joined(seat) || !home::StorePins(seat,pins)) return false;
    // Drop a no-longer-selected quick item immediately. The guest's last
    // weapon is separate and remains ready after closing the backpack.
    if(belt::Position(pins,belt::Active(seat))<0) belt::Clear(seat);
    return true;
}
inline const char* Toggle(int seat,int item){
    auto pins=belt::Favorites(seat);
    if(!belt::Quick(item)) return "not a quick item";
    if(!belt::Toggle(pins,item)) return "5 favorites   unpin one";
    if(!Save(seat,pins)) return "favorites not saved";
    return belt::Position(pins,item)<0?"favorite removed":
           item==88?"down can use potion":"favorite added";
}
inline void Step(Page& page,int owner,const couch_input::Pad& pad,const std::map<int,int>& counts){
    const int seat=party::Owner(owner);
    const unsigned press=pad.pressed;
    if(press&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_RIGHT_THUMB)){page={};return;}
    if(page.flash) --page.flash;
    const auto& pins=belt::Favorites(seat);
    const int n=belt::Count(pins);
    page.row=std::clamp(page.row,0,(std::max)(0,n-1));
    if(!n) return;
    const int axis=(pad.down&XINPUT_GAMEPAD_DPAD_UP)?-1:(pad.down&XINPUT_GAMEPAD_DPAD_DOWN)?1:
        pad.y<-.6f?-1:pad.y>.6f?1:0;
    if(axis!=page.axis || (press&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN))){
        page.axis=axis;page.hold=0;
    }
    if(axis && (++page.hold==1 || (page.hold>=21 && (page.hold-21)%6==0)))
        page.row=(page.row+axis+n)%n;
    if(!axis && pad.connected && press && press==pad.down &&
       std::abs(pad.x)<.35f && std::abs(pad.y)<.35f && !home::nativeOverlayHidden){
        const int delta=press==XINPUT_GAMEPAD_LEFT_SHOULDER?-1:press==XINPUT_GAMEPAD_RIGHT_SHOULDER?1:0;
        const int dest=page.row+delta;
        auto updated=pins;
        if(press==couch_input::kRT){
            if(!belt::Toggle(updated,pins[page.row]) || !Save(seat,updated)) page.flash=90;
            page.row=(std::min)(page.row,(std::max)(0,belt::Count(pins)-1));
        } else if(delta && dest>=0 && dest<n){
            std::swap(updated[page.row],updated[dest]);
            if(Save(seat,updated)) page.row=dest;
            else page.flash=90;
        }
    }
    for(size_t i=0;i<pins.size();++i){
        auto at=counts.find(pins[i]);
        page.amount[i]=at==counts.end()?0:at->second;
    }
}
template<class Bar,class Text>
void Draw(const Page& page,yyc::CInstance* world,int owner,double x,double y,double s,
          int tint,Bar bar,Text text){
    const auto& pins=belt::Favorites(party::Owner(owner));
    const int gold=gui::Rgb(255,230,151),white=gui::kWhite,muted=gui::Rgb(171,190,205);
    text(18,27,owner==1?"p1 favorites":"p2 favorites",.89,tint);
    text(408,27,"b tools",.74,white,gui::kAlignRight);
    bar(48,2,gui::Rgb(46,66,92));
    text(18,73,"down   try in order",.75,white);
    text(408,73,std::to_string(belt::Count(pins))+" / 5",.72,gold,gui::kAlignRight);
    if(!pins[0]){
        text(214,157,"no favorites",.9,white,gui::kAlignCenter);
        text(214,199,"select food or a healing",.76,muted,gui::kAlignCenter);
        text(214,229,"potion in your backpack",.76,muted,gui::kAlignCenter);
        text(214,259,"rt   add favorite",.76,gold,gui::kAlignCenter);
    }
    for(int i=0;i<belt::Count(pins);++i){
        const double cy=113+i*41;
        if(page.row==i) bar(cy-19,38,gui::Rgb(34,81,104));
        text(20,cy,std::to_string(i+1),.7,tint);
        couch_items::DrawIcon(world,pins[i],x+56*s,y+cy*s,30*s);
        const auto label=couch_items::Label(world,pins[i]);
        text(82,cy,label,(std::min)(.79,11./(std::max)(size_t(1),label.size())),page.amount[i]?white:muted);
        const auto stock=page.amount[i]?"x "+std::to_string(page.amount[i]):"empty";
        text(408,cy,stock,(std::min)(.69,5./stock.size()),page.amount[i]?gold:muted,gui::kAlignRight);
    }
    bar(305,2,gui::Rgb(46,66,92));
    text(18,329,page.flash?"favorites not saved":"then normal quick food",.71,white);
    text(18,357,owner==1?"lb rb in play   game toolbar":"lb rb in play   tools + food",.66,tint);
    if(pins[0]) text(18,387,"lb rb   move      rt   remove",.67,gold);
}
} // namespace coop::favorites
