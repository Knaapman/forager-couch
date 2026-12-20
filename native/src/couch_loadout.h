#pragma once
#include "couch_tools.h"
#include "couch_requests.h"
#include "couch_supplies.h"
#include "couch_skills.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"

namespace coop::couch_loadout {
struct Entry {
    int item, index;
    bool operator==(const Entry& b) const {return item==b.item && index==b.index;}
};
struct Panel {
    std::vector<Entry> rows;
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
    if(ui.skills.open) {
        if(press & XINPUT_GAMEPAD_B) {
            ui.skills={};ui.refresh=0;ui.axis=ui.hold=0;
        } else couch_skills::Step(ui.skills,first,owner,pad);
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
        couch_requests::Step(q,first,owner,press);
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
    if(home::Config().bags) {
        const auto& shares=home::Data().items;
        const auto it=shares.find(84);
        const int guest=it==shares.end()?0:std::clamp(it->second,0,ui.arrows);
        ui.arrows=owner==1?ui.arrows-guest:guest;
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
void Draw(Panel& ui,yyc::CInstance* world,int owner,double x,double y,double s,
          int tint,Bar bar,Text text) {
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
    else text(18,311,ui.quiver?"quiver   unlimited":std::string(home::Config().bags?"arrow share ":"arrows ")+std::to_string(ui.arrows),.68,white);
    if(owner==2) {
        auto& p=home::Data();
        text(408,311,"energy "+std::to_string(int(p.energy)),.75,tint,gui::kAlignRight);
    } else if(ui.rows.size()>6) {
        text(408,311,"lb rb  "+std::to_string(ui.pos/6+1)+" / "+std::to_string((ui.rows.size()+5)/6),.74,tint,gui::kAlignRight);
    }
    text(18,347,ui.flash?ui.message:"a equip    x eat    rt skills",.73,tint);
    text(18,386,"left supplies   right requests",.67,gold);
}
} // namespace coop::couch_loadout
