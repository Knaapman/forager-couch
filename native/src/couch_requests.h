#pragma once
#include "couch_land.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include <algorithm>
#include <cmath>
#include <vector>

// The same NPC requirement fields as quests.cpp. Never wake NPCs, call
// their events, spend an item or claim a reward while browsing.
namespace coop::couch_requests {
struct Request {
    int id, item, need, tile;
    bool operator==(const Request& b) const {
        return id==b.id && item==b.item && need==b.need && tile==b.tile;
    }
};
struct Page {
    std::vector<Request> entries;
    int pos=0,refresh=0,have=0;
    bool open=false;
};
inline std::vector<Request> Nearby(yyc::CInstance* first) {
    using namespace yyc;
    std::vector<Request> out;
    if(GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) return out;
    const auto count=CallReal(first,"instance_number",{47});
    if(!(count>=1 && count<=256 && count==std::floor(count))) return out;
    for(int i=0;i<int(count);++i) {
        const double raw=CallReal(first,"instance_find",{47,double(i)});
        if(!(raw>0 && raw<2147483647 && std::floor(raw)==raw)) continue;
        const int id=int(raw);
        auto* character=FindInstance(id);
        if(!character || IsDeactivated(character)) continue;
        const double x=GetBuiltinReal(character,va::YYVar_x), y=GetBuiltinReal(character,va::YYVar_y);
        if(!(x>=0 && y>=0 && x<1344 && y<1344)) continue;
        RValue spoken{},row{},length{};
        bool known=GetVar(id,0x55A,&spoken) && (IsNumber(spoken) ||
                   (spoken.kind&kKindMask)==kBool) && ToReal(spoken)>0;
        Free(&spoken);
        if(!known) continue;
        if(GetVar(id,0x5CB,&row) && (row.kind&kKindMask)==kArray &&
           CallBuiltin("array_length_1d",character,1,&row,&length) &&
           IsNumber(length) && ToReal(length)==2) {
            const auto a=ArrayElement(&row,0),b=ArrayElement(&row,1);
            const double item=IsNumber(a)?ToReal(a):-1,qty=IsNumber(b)?ToReal(b):-1;
            if(item>=0 && item<65536 && item==std::floor(item) && qty>=1 &&
               qty<=1000000 && qty==std::floor(qty))
                out.push_back({id,int(item),int(qty),int(x)/192+7*(int(y)/192)});
        }
        Free(&length);Free(&row);
    }
    std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.id<b.id;});
    return out;
}
inline void Step(Page& page,yyc::CInstance* first,int owner,unsigned press) {
    const bool pin=(press&XINPUT_GAMEPAD_A)!=0;
    if(pin || --page.refresh<=0) {
        const Request selected=page.entries.empty()?Request{}:page.entries[page.pos];
        page.entries=Nearby(first);
        page.refresh=30;
        const auto it=std::find(page.entries.begin(),page.entries.end(),selected);
        page.pos=it==page.entries.end()?0:int(it-page.entries.begin());
        if(it==page.entries.end()) return;
    }
    const int n=int(page.entries.size());
    if(!n) return;
    if(press & (XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_RIGHT_SHOULDER)) page.pos=(page.pos+1)%n;
    else if(press & (XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_LEFT_SHOULDER)) page.pos=(page.pos+n-1)%n;
    else if(pin) couch_land::ToggleMarker(owner,page.entries[page.pos].tile);
}
template<class Bar,class Text>
void Draw(const Page& page,yyc::CInstance* world,int owner,double x,double y,double s,
          int tint,Bar bar,Text text) {
    const int gold=gui::Rgb(255,230,151),white=gui::kWhite;
    text(18,27,owner==1?"p1 requests":"p2 requests",.92,tint);
    text(408,27,"b tools",.76,white,gui::kAlignRight);
    bar(48,2,gui::Rgb(46,66,92));
    if(page.entries.empty()) {
        text(18,122,"no nearby requests",.83,white);
        text(18,173,"talk to a nearby npc",.74,tint);
    } else {
        const auto& row=page.entries[page.pos];
        text(18,78,"lb rb   browse",.7,tint);
        text(408,78,std::to_string(page.pos+1)+" / "+std::to_string(page.entries.size()),.75,white,gui::kAlignRight);
        const auto name=couch_items::Label(world,row.item);
        couch_items::DrawIcon(world,row.item,x+45*s,y+143*s,42*s);
        text(85,143,name,(std::min)(.93,17./(std::max)(1.,double(name.size()))),white);
        text(18,203,"in backpack",.76,white);
        const auto have=page.have;
        text(408,203,std::to_string(have)+" / "+std::to_string(row.need),.73,have>=row.need?tint:gold,gui::kAlignRight);
        bar(232,9,gui::Rgb(46,66,92));
        const auto fill=std::clamp(double(have)/row.need,0.,1.);
        if(fill>0) gui::Fill({x,y+232*s,x+428*s*fill,y+241*s},tint);
        text(18,278,"island "+std::string(1,char('a'+row.tile%7))+std::to_string(1+row.tile/7),.76,white);
        text(408,278,couch_land::Marker(owner)==row.tile?"a clear":"a mark",.78,tint,gui::kAlignRight);
    }
    text(18,351,"loaded islands only",.71,gold);
    text(18,385,"p2   aim and tap a twice",.71,white);
}
} // namespace coop::couch_requests
