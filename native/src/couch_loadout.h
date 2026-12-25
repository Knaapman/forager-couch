#pragma once
#include "couch_tools.h"
#include "couch_belt.h"
#include "couch_shares.h"
#include "couch_requests.h"
#include "couch_supplies.h"
#include "couch_skills.h"
#include "couch_feats.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#ifdef COUCH_FOUR
#include "couch_favorites.h"
#include "couch_preferences.h"
#endif

namespace coop::couch_loadout {
struct Entry {
    int item, index;
    bool operator==(const Entry& b) const {return item==b.item && index==b.index;}
};
constexpr int kGearPageSize=8;
struct GearSection { int first,last; const char* title; };
// In the Steam Gear tab the 41 native gearCurrent entries are shown
// in this order. A shorter or unfamiliar array keeps its original order.
inline constexpr GearSection gearSections[]={
    {0,11,"tools and weapons"},{11,17,"accessories"},{17,26,"seals"},{26,41,"artifacts"}
};
inline int GearSectionIndex(int count,int selection) {
    if(count==41) {
        for(int i=0;i<4;++i) if(selection<gearSections[i].last) return i;
    }
    return selection/kGearPageSize;
}
inline GearSection GearRange(int count,int section) {
    if(count==41) return gearSections[section];
    return {section*kGearPageSize,(std::min)(count,(section+1)*kGearPageSize),"discovered"};
}
struct GearPage {
    std::vector<int> slots;
    int selection=0,refresh=0,axis=0,hold=0;
    int treasures=-1,lands=-1;
    bool open=false,shortcut=false;
};
inline void RefreshGear(GearPage& page,yyc::CInstance* first) {
    using namespace yyc;
    couch_tools::Read(first,false,&page.slots);
    page.selection=std::clamp(page.selection,0,(std::max)(0,int(page.slots.size())-1));
    // The game's Gear tab shows both world totals beside equipment.
    const auto count=[](const RValue* value,int limit) {
        const double n=value && IsNumber(*value)?ToReal(*value):-1.;
        return n>=0. && n<=limit && n==std::floor(n)?int(n):-1;
    };
    page.treasures=count(GlobalVar(0x8ba),46);
    RValue lands{};
    constexpr uint32_t getLandsOwned=0x004ef1c0;
    if(first) At<ScriptFn>(getLandsOwned)(first,first,&lands,0,nullptr);
    page.lands=first?count(&lands,49):-1;
    Free(&lands);
    page.refresh=20;
}
inline void OpenGear(GearPage& page,yyc::CInstance* first,int selection=0) {
    page={};
    page.open=true;
    page.selection=selection;
    RefreshGear(page,first);
}
inline void GearStep(GearPage& page,yyc::CInstance* first,const couch_input::Pad& pad) {
    const unsigned press=pad.pressed;
    if(press & (XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_START)) {
        page={};
        return;
    }
    if(--page.refresh<=0 || press) RefreshGear(page,first);
    const int count=int(page.slots.size());
    if(!count) return;
    const int current=page.selection;
    const int section=GearSectionIndex(count,current);
    const auto range=GearRange(count,section);
    if(press & (XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER)) {
        const int pages=count==41?4:(count+kGearPageSize-1)/kGearPageSize;
        const int direction=(press & XINPUT_GAMEPAD_RIGHT_SHOULDER)?1:-1;
        const auto next=GearRange(count,(section+direction+pages)%pages);
        page.selection=(std::min)(next.last-1,next.first+current-range.first);
        return;
    }
    const int axis=couch_skills::Direction(pad);
    constexpr unsigned directions=XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT|
        XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN;
    if(axis!=page.axis || (press&directions)) {page.axis=axis;page.hold=0;}
    if(axis && (++page.hold==1 || (page.hold>=21 && (page.hold-21)%6==0))) {
        const int columns=range.last-range.first>8?5:4;
        const int delta=std::abs(axis)==8?axis/8*columns:axis;
        page.selection=std::clamp(current+delta,range.first,range.last-1);
    }
}
struct Panel {
    std::vector<Entry> rows;
    GearPage gear;
    couch_feats::Page feats;
#ifdef COUCH_FOUR
    favorites::Page favorites;
    preferences::Page preferences;
#endif
    couch_requests::Page quests;
    couch_supplies::Page supplies;
    couch_skills::Page skills;
    int pos=0, axis=0, hold=0, worn=-1, arrows=0, level=0, points=-1;
    unsigned refresh=0, flash=0;
    std::string message;
    bool open=false,quiver=false;
    void Note(const std::string& msg) {message=msg; flash=90;}
};
// P1 selects an existing toolbar position. P2 selects the strongest owned
// tool in a supported class. Do not write to the vanilla equipment array.
inline void Update(Panel& ui,yyc::CInstance* first,int owner,const couch_input::Pad& pad,
                   const std::map<int,int>& counts) {
    using namespace couch_tools;
    const bool opening=!ui.open;
    ui.open=true;
    if(ui.flash) --ui.flash;
    const unsigned press=opening?0:pad.pressed;
    if(ui.feats.open) {
        couch_feats::Step(ui.feats,first,pad);
        return;
    }
    if(ui.gear.open) {
        if(press==XINPUT_GAMEPAD_X) couch_feats::Open(ui.feats,first);
        else {
            const bool shortcut=ui.gear.shortcut;
            GearStep(ui.gear,first,pad);
            if(shortcut && !ui.gear.open) ui={};
        }
        return;
    }
    if(ui.skills.open) {
        if(press & XINPUT_GAMEPAD_B) {
            ui.skills={};ui.refresh=0;ui.axis=ui.hold=0;
        } else couch_skills::Step(ui.skills,first,owner,pad);
        return;
    }
#ifdef COUCH_FOUR
    if(ui.favorites.open || (!ui.preferences.open && !ui.quests.open && !ui.supplies.open && press==XINPUT_GAMEPAD_RIGHT_THUMB)){
        const bool start=!ui.favorites.open;
        ui.favorites.open=true;
        favorites::Step(ui.favorites,owner,start?couch_input::Pad{}:pad,counts);
        ui.axis=ui.hold=0;
        return;
    }
    if(ui.preferences.open || (!ui.quests.open && !ui.supplies.open && press==couch_input::kLT)){
        const bool start=!ui.preferences.open;
        ui.preferences.open=true;
        preferences::Step(ui.preferences,owner,start?couch_input::Pad{}:pad);
        ui.axis=ui.hold=0;
        return;
    }
#endif
    if(!ui.quests.open && !ui.supplies.open && press==XINPUT_GAMEPAD_START) {
        OpenGear(ui.gear,first);
        return;
    }
    if(!ui.quests.open && !ui.supplies.open && (press & couch_input::kRT)) {
        couch_skills::Open(ui.skills,first);
        ui.skills.release=(pad.down&XINPUT_GAMEPAD_A)!=0;
        return;
    }
    if(!ui.quests.open && !ui.supplies.open && (press & XINPUT_GAMEPAD_DPAD_LEFT)) {
        ui.supplies={};ui.supplies.open=true;
        couch_supplies::Update(ui.supplies,first,owner,{},counts);
        return;
    }
    if(ui.supplies.open) {
        if(press & (XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_DPAD_RIGHT)) {
            ui.supplies={};ui.refresh=0;ui.axis=ui.hold=0;
            return;
        }
        couch_supplies::Update(ui.supplies,first,owner,pad,counts);
        return;
    }
    if(!ui.quests.open && (press & XINPUT_GAMEPAD_DPAD_RIGHT)) {
        ui.quests={};ui.quests.open=true;
    }
    if(ui.quests.open) {
        auto& q=ui.quests;
        if(press & (XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_DPAD_LEFT)) {
            q={};ui.refresh=0;ui.axis=ui.hold=0;
            return;
        }
        const bool action=(press&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_RIGHT_THUMB))!=0;
        const bool safe=pad.connected && pad.down==press && !home::nativeOverlayHidden;
        couch_requests::Step(q,first,owner,action && !safe?0:press);
        if(!q.entries.empty()) {
            auto it=counts.find(q.entries[q.pos].item);
            q.have=it==counts.end()?0:it->second;
        }
        return;
    }
    const bool confirm=(press & XINPUT_GAMEPAD_A)!=0;
    if(press & XINPUT_GAMEPAD_X) {
        if(pad.connected && press==XINPUT_GAMEPAD_X && pad.down==press)
            ui.Note(owner==1?couch_items::HostMeal(first):couch_items::Meal(first));
        return;
    }
    const auto actor=int(GetBuiltinReal(first,va::YYVar_id));
    auto arrows=counts.find(84);
    ui.arrows=arrows==counts.end()?0:arrows->second;
    if(shares::Split()) {
        const auto pair=shares::Read(owner,84,ui.arrows);
        ui.arrows=owner==1?pair.host:pair.guest;
    }
    if(opening || confirm || !ui.refresh) {
        ui.refresh=20;
        const auto owned=Read(first,owner==1);
        ui.quiver=owned.quiver;
        std::vector<Entry> fresh;
        ui.worn=owner==1?-1:home::Data().tool;
        if(owner==1) {
            for(int i=0;i<int(owned.bar.size());++i) if(owned.bar[i]>=0) {
                fresh.push_back({owned.bar[i],i});
                if(owned.selected==i) ui.worn=owned.bar[i];
            }
        } else {
            for(const auto& t:owned.best) if(t.tier) fresh.push_back({t.id,int(t.kind)});
        }
        ui.level=owner==1?Number(actor,0x603,0):home::Data().level;
        ui.points=Number(actor,0x7BD);
        const bool changed=ui.rows!=fresh;
        if(changed) {
            int target=ui.rows.empty()?ui.worn:ui.rows.at(ui.pos).item;
            ui.rows=std::move(fresh);
            ui.pos=0;
            for(int i=0;i<int(ui.rows.size());++i) if(ui.rows[i].item==target) {ui.pos=i;break;}
            if(!opening) ui.Note("tools changed");
            return;
        }
        if(confirm && !ui.rows.empty()) {
            const auto& e=ui.rows[ui.pos];
            if(owner==1) {
                if(owned.selected<0 || owned.selected>=int(owned.bar.size())) {
                    ui.Note("check toolbar");return;
                }
                auto v=Real(e.index);
                SetVar(actor,kSelected,&v);
                if(Number(actor,kSelected)!=e.index) {ui.Note("check toolbar");return;}
            } else if(home::Data().tool!=e.item) {
                home::Data().tool=e.item;
                home::Dirty();
            }
            if(owner==2) belt::Clear(party::Seat());
            ui.worn=e.item;
            ui.Note("equipped");
            return;
        }
    } else --ui.refresh;
    if(ui.rows.empty()) return;
    const int n=int(ui.rows.size());
    const int axis=(pad.down & XINPUT_GAMEPAD_DPAD_UP)?-1:(pad.down & XINPUT_GAMEPAD_DPAD_DOWN)?1:
                   pad.y<-.6f?-1:pad.y>.6f?1:0;
    if(axis!=ui.axis || (press & (XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN))){ui.axis=axis;ui.hold=0;}
    const bool move=axis && (++ui.hold==1 || (ui.hold>=21 && (ui.hold-21)%6==0));
    if(move) ui.pos=(ui.pos+axis+n)%n;
    if(n>6 && (press & (XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER))) {
        const int pages=(n+5)/6;
        const int page=(ui.pos/6+pages+((press&XINPUT_GAMEPAD_RIGHT_SHOULDER)?1:-1))%pages;
        ui.pos=(std::min)(n-1,page*6+ui.pos%6);
    }
}
template<class Bar,class Text>
void DrawGear(const GearPage& page,yyc::CInstance* world,int owner,double x,double y,double s,int tint,
              Bar bar,Text text) {
    constexpr int white=gui::kWhite,gold=gui::Rgb(255,230,151),muted=gui::Rgb(46,66,92);
    const int count=int(page.slots.size());
    text(18,27,owner==1?"p1 team gear":"p2 team gear",.92,tint);
    text(408,27,page.shortcut?"b backpack":"b tools",.76,white,gui::kAlignRight);
    bar(48,2,muted);
    if(!count) {
        text(18,124,"gear unavailable",.80,white);
        text(408,389,"x feats",.72,gold,gui::kAlignRight);
        return;
    }
    const int pages=count==41?4:(count+kGearPageSize-1)/kGearPageSize;
    const int group=GearSectionIndex(count,page.selection);
    const auto range=GearRange(count,group);
    const auto first=page.slots.begin()+(count==41?range.first:0);
    const auto last=page.slots.begin()+(count==41?range.last:count);
    const int owned=int(std::count_if(first,last,[](int item){return item>=0;}));
    const auto summary=std::string(range.title)+" "+std::to_string(owned)+"/"+std::to_string(last-first);
    text(18,69,summary,(std::min)(.72,15./summary.size()),white);
    text(408,69,"lb rb   "+std::to_string(group+1)+"/"+std::to_string(pages),.72,gold,gui::kAlignRight);
    const int columns=range.last-range.first>8?5:4;
    const double pitch=400./columns;
    for(int i=range.first;i<range.last;++i) {
        const int cell=i-range.first;
        const double cx=16+pitch*(cell%columns+.5),cy=109+51*(cell/columns);
        const int item=page.slots[i];
        gui::Fill({x+(cx-34)*s,y+(cy-22)*s,x+(cx+34)*s,y+(cy+22)*s},i==page.selection?tint:muted);
        gui::Fill({x+(cx-31)*s,y+(cy-19)*s,x+(cx+31)*s,y+(cy+19)*s},gui::Rgb(19,31,54));
        if(item>=0) couch_items::DrawIcon(world,item,x+cx*s,y+cy*s,34*s);
        else text(cx,cy,"?",.85,gold,gui::kAlignCenter);
    }
    bar(239,2,muted);
    const int item=page.slots[page.selection];
    if(item<0) {
        text(18,264,"undiscovered gear",.84,white);
    } else {
        const auto label=couch_items::Label(world,item);
        if(!label.empty()) text(18,264,label,(std::min)(.92,21./label.size()),white);
        const auto lines=couch_items::DescriptionLines(item,true);
        const double height=lines.size()>3?51./(lines.size()-1):22.;
        for(size_t i=0;i<lines.size();++i)
            text(18,292+i*height,lines[i],.73*height/22.,white);
    }
    if(page.treasures>=0) text(18,364,"treasures "+std::to_string(page.treasures)+"/46",.66,white);
    if(page.lands>=0) text(408,364,"lands "+std::to_string(page.lands)+"/49",.66,white,gui::kAlignRight);
    text(18,389,"ls / dpad   browse gear",.72,gold);
    text(408,389,"x feats",.72,gold,gui::kAlignRight);
}
template<class Bar,class Text>
void Draw(Panel& ui,yyc::CInstance* world,int owner,double x,double y,double s,
          int tint,Bar bar,Text text) {
#ifdef COUCH_FOUR
    if(ui.favorites.open){
        favorites::Draw(ui.favorites,world,owner,x,y,s,tint,bar,text);
        return;
    }
    if(ui.preferences.open){
        preferences::Draw(ui.preferences,world,owner,x,y,s,tint,bar,text);
        return;
    }
#endif
    if(ui.feats.open) {
        couch_feats::Draw(ui.feats,owner,x,y,s,tint,bar,text);
        return;
    }
    if(ui.gear.open) {
        DrawGear(ui.gear,world,owner,x,y,s,tint,bar,text);
        return;
    }
    if(ui.skills.open) {
        couch_skills::Draw(ui.skills,owner,x,y,s,tint,bar,text);
        return;
    }
    if(ui.supplies.open) {
        couch_supplies::Draw(ui.supplies,world,owner,x,y,s,tint,bar,text);
        return;
    }
    if(ui.quests.open) {
        couch_requests::Draw(ui.quests,world,owner,x,y,s,tint,bar,text);
        return;
    }
    const auto white=gui::kWhite,gold=gui::Rgb(255,230,151);
    text(18,27,owner==1?"p1 tools":"p2 tools",.95,tint);
    if(owner==2 && ui.rows.size()>6) {
        const auto page=std::to_string(ui.pos/6+1)+" / "+std::to_string((ui.rows.size()+5)/6);
        text(408,27,"lb rb  "+page+"    b backpack",.66,white,gui::kAlignRight);
    } else text(408,27,"b backpack",.76,white,gui::kAlignRight);
    bar(48,2,gui::Rgb(46,66,92));
    text(18,69,"level "+std::to_string(ui.level),.73,white);
    if(ui.points>=0) text(408,69,"shared points "+std::to_string(ui.points),.72,gold,gui::kAlignRight);
    const int start=ui.pos/6*6;
    for(int i=start;i<int(ui.rows.size()) && i<start+6;++i) {
        const auto& e=ui.rows[i];
        const double row=107+(i-start)*32;
        if(i==ui.pos) bar(row-15,30,gui::Rgb(34,81,104));
        if(e.item==ui.worn) text(410,row,"held",.69,tint,gui::kAlignRight);
        const auto name=couch_items::Label(world,e.item);
        couch_items::DrawIcon(world,e.item,x+27*s,y+row*s,25*s);
        text(51,row,name,(std::min)(.82,15./(std::max)(1.,double(name.size()))),white);
    }
    if(ui.rows.empty()) text(18,115,"no tools available",.8,white);
    bar(287,2,gui::Rgb(46,66,92));
    if(owner==2 && !ui.rows.empty() && couch_tools::Rod(couch_tools::Kind(ui.rows[ui.pos].index)))
        text(18,311,"aim rs   x or rt cast",.68,white);
    else text(18,311,ui.quiver?"quiver   unlimited":std::string(shares::Split()?"arrow share ":"arrows ")+std::to_string(ui.arrows),.68,white);
    if(owner==2) {
        auto& p=home::Data();
        text(408,311,"energy "+std::to_string(int(p.energy)),.75,tint,gui::kAlignRight);
    } else if(ui.rows.size()>6) {
        text(408,311,"lb rb  "+std::to_string(ui.pos/6+1)+" / "+std::to_string((ui.rows.size()+5)/6),.74,tint,gui::kAlignRight);
    }
#ifdef COUCH_FOUR
    text(18,339,ui.flash?ui.message:"a equip   r3 favorites",.72,tint);
    text(18,364,"rt skills  lt options  start gear",.62,white);
    text(18,389,"left supplies   right requests",.66,gold);
#else
    text(18,347,ui.flash?ui.message:"a equip   rt skills   start gear",.70,tint);
    text(18,386,"left supplies   right requests",.67,gold);
#endif
}
} // namespace coop::couch_loadout
