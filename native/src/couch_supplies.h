#pragma once
#include "couch_items.h"
#include "couch_shares.h"
#include "couch_input.h"
#include "couch_home.h"
#include "gui.h"
#include <algorithm>
#include <vector>

// Private supply panels always read the live backpack.
// Neither opening this page nor switching a row reserves or consumes anything.
namespace coop::couch_supplies {
struct Row {
    int item, total, second;
    couch_items::MealEffect effect{};
    int recipient=0,held=0,host=0;
    unsigned roster=0;
};
struct Page {
    bool open=false;
    int pos=0, flash=0;
    std::string message;
    std::string vitals;
    int refresh=0;
    int confirm=-1,wait=0,controller=-1,owner=0,actor=-1;
    unsigned epoch=0;
    ULONGLONG shownAt=0;
    bool split=false;
    std::vector<Row> rows;
};
inline void Refresh(Page& page,yyc::CInstance* first,const std::map<int,int>& counts,int previous,int owner=2) {
    page.rows.clear();
    page.pos=0;
    for(const auto& [id,count]:counts) {
        couch_items::MealEffect effect;
        if(id!=84 && !couch_items::Food(first,id,&effect)) continue;
        const auto pair=shares::Read(owner,id,count);
        if(id==previous) page.pos=int(page.rows.size());
        page.rows.push_back({id,count,pair.Second(owner,count),effect,pair.seat,pair.guest,pair.host,party::revision});
    }
}
inline void Update(Page& page,yyc::CInstance* first,int owner,const couch_input::Pad& pad,
                   const std::map<int,int>& counts) {
    const unsigned press=pad.pressed;
    const bool split=shares::Split();
    const unsigned epoch=couch_input::FocusEpoch();
    const int actor=int(yyc::GetBuiltinReal(first,yyc::va::YYVar_id));
    const bool changedMode=page.split!=split;
    // The operator must see the previous frame's second-press prompt.
    // A covered card or skipped Draw cannot authorize the next LT.
    const bool shown=page.shownAt && GetTickCount64()-page.shownAt<=250 && !home::nativeOverlayHidden;
    page.shownAt=0;
    if(page.confirm>=0 && ((home::requireDecisionDraw && !shown) ||
       !pad.connected || epoch!=page.epoch || owner!=page.owner ||
       pad.slot!=page.controller || actor!=page.actor || changedMode || (pad.down & ~couch_input::kLT))) {
        page.confirm=-1;
        page.flash=0;
    }
    page.split=split;
    if(owner==1 && --page.refresh<=0) {
        page.vitals=couch_items::HostVitals(first);
        page.refresh=12;
    }
    const Row old=page.rows.empty()?Row{-1,0,0}:page.rows[page.pos];
    Refresh(page,first,counts,old.item,owner);
    if(page.flash) --page.flash;
    if(page.wait && !--page.wait) page.confirm=-1;
    if(page.rows.empty()) {
        if(page.confirm>=0) page.flash=0;
        page.confirm=-1;return;
    }
    const int n=int(page.rows.size());
    const auto current=page.rows[page.pos];
    const bool effectChanged=current.effect.hearts!=old.effect.hearts ||
        current.effect.energy!=old.effect.energy || current.effect.xp!=old.effect.xp ||
        current.effect.mineral!=old.effect.mineral;
    const bool rerouted=old.recipient!=current.recipient || old.roster!=current.roster;
    const bool changed=current.total!=old.total || current.second!=old.second || effectChanged ||
        rerouted || current.host!=old.host || current.held!=old.held;
    if(page.confirm>=0 && (changed || current.item!=old.item || (press && press!=couch_input::kLT))) {
        page.confirm=-1;
        page.flash=0;
    }
    if(current.item!=old.item) return;
    if(press & (XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_RIGHT_SHOULDER)) {
        page.pos=(page.pos+1)%n;page.flash=0;return;
    }
    if(press & (XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_LEFT_SHOULDER)) {
        page.pos=(page.pos+n-1)%n;page.flash=0;return;
    }
    const unsigned action=press & (XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X|couch_input::kRT|couch_input::kLT);
    if(!action || (!shares::track && (action==XINPUT_GAMEPAD_X || action==couch_input::kRT))) return;
    if(!pad.connected || (action & (action-1)) || press!=action || pad.down!=action) {
        page.confirm=-1;
        page.flash=0;
        return;
    }
    page.flash=75;
    // Other seats may have eaten on this same frame. Permit an unchanged
    // ordinary food with another real serving, never a protected item.
    // SupplyAction checks the refreshed counts against live stock again.
    const auto mine=[owner](const Row& row) {return owner==1?row.total-row.second:row.second;};
    const bool meal=action==couch_input::kLT || action==XINPUT_GAMEPAD_A;
    const bool otherAte=meal && !rerouted && !effectChanged && !current.effect.ConfirmTwice() && current.item!=84 &&
        shares::MealDelta(old.total,current.total) &&
        (!shares::Split() || (mine(current)>0 && mine(current)==mine(old)));
    if(changedMode || (changed && !otherAte)) {
        page.message="stock changed";
        return;
    }
    if(current.effect.ConfirmTwice() && meal) {
        // Gems can be expensive. Require two deliberate LT presses on an
        // unchanged row. Never spend one with a casual A or quick meal.
        if(press!=couch_input::kLT) {page.message="lt twice to eat";return;}
        if(split && mine(current)<=0) {
            page.confirm=-1;
            page.message="in partner pack";
            return;
        }
        if(page.confirm!=current.item) {
            page.owner=owner;
            page.actor=actor;
            page.controller=pad.slot;
            page.epoch=epoch;
            page.confirm=current.item;
            page.wait=page.flash=100;
            page.message="lt again to eat one";
            return;
        }
    }
    page.confirm=-1;
    const auto* message=couch_items::SupplyAction(first,owner,current.item,current.total,current.second,action);
    // Native scripts can replace the host or close this panel. Never
    // refresh the backpack through a pointer from the previous room.
    if(!page.open || yyc::FindInstance(actor)!=first || yyc::IsDeactivated(first)) {
        page={};
        return;
    }
    page.message=message;
    page.refresh=0;
    std::map<int,int> after;
    if(couch_items::Backpack(first,after)) Refresh(page,first,after,current.item,owner);
    else page.rows.clear();
}
template<class Bar,class Text>
void Draw(Page& ui,yyc::CInstance* world,int owner,double x,double y,double s,
          int tint,Bar bar,Text text) {
    const bool split=shares::Split();
    const int white=gui::kWhite,gold=gui::Rgb(255,230,151);
    text(18,27,owner==1?"p1 supplies":"p2 supplies",.93,tint);
    text(408,27,"b tools",.76,white,gui::kAlignRight);
    bar(48,2,gui::Rgb(46,66,92));
    std::string benefit="food and arrows";
    if(!ui.rows.empty()) {
        const auto& row=ui.rows[ui.pos];
        const auto& effect=row.effect;
        if(row.item==84) benefit="bow ammunition";
        else {
            benefit="";
            if(effect.hearts>0) benefit+="hp +"+std::to_string(int(effect.hearts))+"  ";
            if(effect.energy>0) {
                const int tenths=int(effect.energy*10+.5);
                benefit+="energy +"+std::to_string(tenths/10);
                if(tenths%10) benefit+="."+std::to_string(tenths%10);
            }
            if(effect.xp>0) benefit+="  xp";
        }
    }
    text(18,68,benefit,(std::min)(.75,14./(std::max)(1.,double(benefit.size()))),white);
    text(405,68,split?"mine / total":"total",.71,gold,gui::kAlignRight);
    const int n=int(ui.rows.size()),start=ui.pos/6*6;
    for(int i=start;i<n && i<start+6;++i) {
        const auto row=ui.rows[i];
        const double dy=102+(i-start)*31;
        if(i==ui.pos) bar(dy-14,29,gui::Rgb(34,81,104));
        auto name=couch_items::Label(world,row.item);
        const auto qty=(split?std::to_string(owner==1?row.total-row.second:row.second)+" / ":"")+std::to_string(row.total);
        couch_items::DrawIcon(world,row.item,x+25*s,y+dy*s,24*s);
        text(48,dy,name,(std::min)(.79,11./(std::max)(1.,double(name.size()))),white);
        text(406,dy,qty,(std::min)(.76,6.6/qty.size()),tint,gui::kAlignRight);
    }
    if(!n) text(18,130,"no supplies in pack",.79,white);
    bar(282,2,gui::Rgb(46,66,92));
    const auto& p=home::Data();
    text(18,305,owner==1?ui.vitals:"p2 energy "+std::to_string(int(p.energy))+" / "+std::to_string(int(p.energyMax)),.68,tint);
    if(n) text(406,305,std::to_string(ui.pos+1)+" / "+std::to_string(n),.7,white,gui::kAlignRight);
    const bool food=n && ui.rows[ui.pos].item!=84;
    const char* action=food && ui.rows[ui.pos].effect.ConfirmTwice()?"lt twice to eat":
                      food?(ui.rows[ui.pos].item==88?"a or lt drink":"a or lt eat"):"up down select";
    text(18,346,ui.flash?ui.message:action,.78,white);
    if(ui.flash && food && ui.owner==owner && ui.confirm==ui.rows[ui.pos].item &&
       world && s>0 && !home::nativeOverlayHidden)
        ui.shownAt=GetTickCount64();
#ifdef COUCH_FOUR
    if(food && !ui.rows[ui.pos].effect.ConfirmTwice()) text(18,385,"x use on teammate",.73,gold);
    else
#endif
    text(18,385,split?"x give one   rt split":"one shared bag",.73,gold);
}
}
