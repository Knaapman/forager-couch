// Read-only building picker. A requests the game's placement cursor. Neither
// visiting this panel nor selecting a row creates a structure or pays for one.
#include "couch_build.h"
#include "couch_home.h"
#include "couch_items.h"
#include "gui.h"
#include "log.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace coop::couch_build {
namespace {
using namespace yyc;
constexpr int kStructures=0x83E;
constexpr uint32_t kStructureGet=0x0070DD60, kMaxBuild=0x00840EA0;
constexpr int kRows=5;
struct Material {
    int item, quantity;
    std::string name;
};
struct Entry {
    int index, object, sprite;
    std::string name;
    std::vector<Material> cost;
    double width=0, height=0;
    bool ready=false;
};
struct Category {
    std::string name;
    std::vector<Entry> rows;
};
struct Panel {
    std::vector<Category> groups;
    int category=0, row=0, axis=0, hold=0, ticks=0, warning=0;
    Category& group() { return groups[category]; }
    Entry& selected() { return group().rows[row]; }
    int start() { return std::clamp(row-kRows/2,0,(std::max)(0,int(group().rows.size())-kRows)); }
};
Panel panels[2];
struct Goal {
    Entry entry{};
    unsigned ticks=0;
    std::string status;
};
Goal goals[2];
bool Valid(int owner) { return owner==1 || owner==2; }

int Integer(const RValue& v) {
    if (!IsNumber(v)) return -1;
    const double n=ToReal(v);
    return n>=0 && n<=1000000 && n==std::floor(n) ? int(n) : -1;
}
int Length(CInstance* first,RValue& array) {
    if ((array.kind & kKindMask)!=kArray) return -1;
    RValue len{};
    const int n=CallBuiltin("array_length_1d",first,1,&array,&len) ? Integer(len) : -1;
    Free(&len);
    return n;
}
std::string Name(RValue& row) {
    auto label=ToString(ArrayElement(&row,2));
    for (auto& ch:label) if (ch=='#' || ch=='\r' || ch=='\n') ch=' ';
    return label;
}
bool Check(CInstance* first,int index,uint32_t fn) {
    RValue id=Real(index), field=Real(11), out{};
    RValue* args[]={&id,&field};
    At<ScriptFn>(fn)(first,first,&out,fn==kStructureGet?2:1,args);
    const double n=(IsNumber(out) || (out.kind & kKindMask)==kBool) ? ToReal(out) : -1;
    Free(&out);
    return fn==kStructureGet ? n==1 : std::isfinite(n) && n>0;
}
int Table(CInstance* first,RValue& table) {
    const int data=int(CallReal(first,"instance_find",{2,0}));
    if (data<=0 || !GetVar(data,kStructures,&table)) return -1;
    const int count=Length(first,table);
    return count<=1024 ? count : -1;
}
// StructureGet applies the game's current discounts and rounding. Copy the
// numeric fields before freeing its array. Never display raw base prices.
bool Materials(CInstance* first,Entry& entry) {
    RValue id=Real(entry.index), field=Real(5), recipe{};
    RValue* args[]={&id,&field};
    At<ScriptFn>(kStructureGet)(first,first,&recipe,2,args);
    const int n=Length(first,recipe);
    bool ok=n>=2 && n<=64 && n%2==0;
    entry.cost.clear();
    for (int i=0;ok && i<n;i+=2) {
        const int item=Integer(ArrayElement(&recipe,i));
        const int amount=Integer(ArrayElement(&recipe,i+1));
        ok=item>=0 && item<=65535 && amount>0;
        if (ok) entry.cost.push_back({item,amount,couch_items::Label(first,item)});
    }
    Free(&recipe);
    if (!ok) entry.cost.clear();
    return ok;
}
void Populate(CInstance* first,Panel& ui) {
    RValue table{};
    const int count=Table(first,table);
    std::string category;
    for (int i=0;i<count;++i) {
        auto row=ArrayElement(&table,i);
        if (Length(first,row)<15 || ToString(ArrayElement(&row,14))!="Forager") continue;
        const int object=Integer(ArrayElement(&row,1));
        auto recipe=ArrayElement(&row,5);
        const int n=Length(first,recipe);
        auto name=Name(row);
        if (object==0 && n==0) { category=name; continue; }
        if (object<=0 || name.empty() || !Check(first,i,kStructureGet)) continue;
        Entry entry{i,object,Integer(ArrayElement(&row,0)),name,{}};
        if (n<2 || n%2 || n>64) continue;
        if (entry.sprite>=0 && CallReal(first,"sprite_exists",{double(entry.sprite)})) {
            entry.width=CallReal(first,"sprite_get_width",{double(entry.sprite)});
            entry.height=CallReal(first,"sprite_get_height",{double(entry.sprite)});
        }
        if (ui.groups.empty() || ui.groups.back().name!=category)
            ui.groups.push_back({category,{}});
        ui.groups.back().rows.push_back(std::move(entry));
    }
    Free(&table);
}
bool Current(CInstance* first,const Entry& entry) {
    RValue table{};
    bool ok=false;
    if (entry.index<Table(first,table)) {
        auto row=ArrayElement(&table,entry.index);
        ok=Length(first,row)>=15 && Integer(ArrayElement(&row,1))==entry.object &&
           Name(row)==entry.name && ToString(ArrayElement(&row,14))=="Forager";
    }
    Free(&table);
    return ok;
}
void Refresh(CInstance* first,Panel& ui) {
    auto& rows=ui.group().rows;
    const int start=ui.start();
    const int end=(std::min)(start+kRows,int(rows.size()));
    for (int i=start;i<end;++i) {
        auto& row=rows[i];
        row.cost.clear();
        row.ready=Current(first,row) && Check(first,row.index,kStructureGet) &&
                  (i!=ui.row || Materials(first,row)) && Check(first,row.index,kMaxBuild);
    }
}
void Trace(const Panel& ui,int owner) {
    const auto& entry=ui.groups[ui.category].rows[ui.row];
    Log("couch: P%d build preview index=%d name=%s available=%d",owner,entry.index,entry.name.c_str(),int(entry.ready));
    for (const auto& m:entry.cost)
        Log("couch: build needs %d x %s (item %d)",m.quantity,m.name.c_str(),m.item);
}
} // namespace

void ClearTracking() { for(auto& goal:goals) goal={}; }
std::string Progress(int owner) { return Valid(owner)?goals[owner-1].status:""; }
void Track(CInstance* first) {
    // Update from native prices and counts, including storage. This never
    // reserves materials. The other player can still spend them at any time.
    for(int i=0;i<2;++i) {
        auto& goal=goals[i];
        auto& entry=goal.entry;
        if(!first || entry.name.empty() || goal.ticks++%30!=0) continue;
        if(!Current(first,entry) || !Check(first,entry.index,kStructureGet) || !Materials(first,entry)) {
            goal={};
            continue;
        }
        const bool ready=Check(first,entry.index,kMaxBuild);
        if(ready && !entry.ready) home::Notify(entry.name+" ready",i+1);
        entry.ready=ready;
        if(ready) {goal.status=entry.name+" ready";continue;}
        std::vector<std::string> missing;
        for(const auto& part:entry.cost) {
            RValue arg=Real(part.item),out{};
            RValue* args[]={&arg};
            At<ScriptFn>(0x006AB090)(first,first,&out,1,args);
            const double n=IsNumber(out)?ToReal(out):-1;
            Free(&out);
            if(n>=0 && n<part.quantity && n==std::floor(n))
                missing.push_back(std::to_string(part.quantity-int(n))+" "+part.name);
        }
        goal.status=entry.name+"   "+(missing.empty()?"check cost":missing[(goal.ticks/120)%missing.size()]);
    }
}
bool Active(int owner) { return Valid(owner) && !panels[owner-1].groups.empty(); }
void Close(int owner) { if (Valid(owner)) panels[owner-1]={}; }
int Selected(int owner) { return Active(owner) ? panels[owner-1].selected().index : -1; }

bool Open(CInstance* first,int owner) {
    if (!first || !Valid(owner)) return false;
    Close(owner);
    auto& ui=panels[owner-1];
    Populate(first,ui);
    if (!Active(owner)) {
        home::Notify(home::Config().dutch?"bouwen niet beschikbaar":"build unavailable",owner);
        return false;
    }
    Refresh(first,ui);
    Log("couch: P%d build picker groups=%zu first=%d",owner,ui.groups.size(),Selected(owner));
    Trace(ui,owner);
    return true;
}

bool Resume(CInstance* first,int owner,int index) {
    if(index<1 || !Open(first,owner)) return false;
    auto& ui=panels[owner-1];
    for(int c=0;c<int(ui.groups.size());++c) {
        const auto& group=ui.groups[c];
        for(int i=0;i<int(group.rows.size());++i) if(group.rows[i].index==index) {
            ui.category=c;
            ui.row=i;
            Refresh(first,ui);
            return true;
        }
    }
    // This blueprint may have disappeared while the party used another screen.
    Close(owner);
    return false;
}

Action Step(CInstance* first,const couch_input::Pad& pad,int owner) {
    if (!Active(owner)) return Action::None;
    if (!first || (pad.pressed & XINPUT_GAMEPAD_B)) {
        Close(owner);
        return Action::None;
    }
    if (pad.pressed & XINPUT_GAMEPAD_Y) return Action::Full;
    if (pad.pressed & XINPUT_GAMEPAD_X) return Action::Land;
    auto& ui=panels[owner-1];
    const int category=int(bool(pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER))-
                       int(bool(pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER));
    int axis=pad.y<-.6?-1:pad.y>.6?1:0;
    if (pad.down & XINPUT_GAMEPAD_DPAD_UP) axis=-1;
    if (pad.down & XINPUT_GAMEPAD_DPAD_DOWN) axis=1;
    if (ui.axis!=axis || !axis) ui.hold=0;
    int delta=axis!=ui.axis?axis:0;
    ui.axis=axis;
    if (axis && ++ui.hold>=24) { delta=axis; ui.hold=18; }
    if (pad.pressed & XINPUT_GAMEPAD_DPAD_UP) delta=-1;
    if (pad.pressed & XINPUT_GAMEPAD_DPAD_DOWN) delta=1;
    if (category || delta) {
        if (category) {
            const int count=int(ui.groups.size());
            ui.category=(ui.category+category+count)%count;
            ui.row=0;
        } else {
            const int count=int(ui.group().rows.size());
            ui.row=(ui.row+delta+count)%count;
        }
        ui.warning=ui.ticks=0;
        Refresh(first,ui);
        Trace(ui,owner);
        return Action::None;
    }
    if(pad.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) {
        auto& goal=goals[owner-1];
        const bool same=!goal.entry.name.empty() && goal.entry.index==ui.selected().index;
        goal={};
        if(!same) goal.entry=ui.selected();
        return Action::None;
    }
    if (ui.warning) --ui.warning;
    const bool confirm=(pad.pressed & XINPUT_GAMEPAD_A)!=0;
    if (++ui.ticks%15==0 || confirm) Refresh(first,ui);
    if (confirm) {
        Trace(ui,owner);
        if (ui.selected().ready) return Action::Place;
        ui.warning=65;
    }
    return Action::None;
}

void Draw(CInstance* world,int owner,bool bottom) {
    if (!world || !Active(owner)) return;
    auto& ui=panels[owner-1];
    const auto& group=ui.group();
    const auto& selected=ui.selected();
    const auto& config=home::Config();
    const bool nl=config.dutch!=0;
    const double w=gui::GuiWidth(), h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s, y=h*(bottom?(owner==1?.25:.75):.5)-207*s;
    const int accent=home::Color(owner==1?config.color1:config.color2);
    const int gold=gui::Rgb(255,230,151), white=gui::kWhite;
    const int soft=gui::Rgb(177,197,217), red=gui::Rgb(255,154,151);
    auto text=[&](double dx,double dy,const std::string& str,double scale,int colour,int align=gui::kAlignLeft){
        gui::Text(x+dx*s,y+dy*s,str,scale*s,colour,align);
    };
    auto band=[&](double dy,double height,int colour) {
        gui::Fill({x+10*s,y+dy*s,x+422*s,y+(dy+height)*s},colour,.97);
    };
    auto fit=[](const std::string& label,double cap,double width) {
        return (std::min)(cap,width/(std::max)(size_t(1),label.size()));
    };
    gui::Box9(1266,5,{x,y,x+432*s,y+414*s},8,1.5*s);
    text(18,27,std::string(owner==1?"p1 ":"p2 ")+(nl?"bouwen":"build"),1.03,accent);
    text(414,27,"b close",.80,white,gui::kAlignRight);
    band(49,36,gui::Rgb(31,49,73));
    text(18,67,"lb rb",.75,soft);
    text(216,67,group.name,fit(group.name,.87,12.),gold,gui::kAlignCenter);
    text(414,67,std::to_string(ui.row+1)+"/"+std::to_string(group.rows.size()),.75,soft,gui::kAlignRight);
    const int start=ui.start();
    for (int i=start;i<start+kRows && i<int(group.rows.size());++i) {
        const auto& entry=group.rows[i];
        const int cy=105+(i-start)*34;
        if (i==ui.row) band(cy-16,32,gui::Rgb(34,81,104));
        if (entry.width>0 && entry.height>0) {
            const double scale=28*s/(std::max)(entry.width,entry.height);
            gui::SpritePart(entry.sprite,0,0,0,entry.width,entry.height,
                x+27*s-entry.width*scale*.5,y+cy*s-entry.height*scale*.5,scale,scale);
        }
        text(51,cy,entry.name,fit(entry.name,.88,15.),i==ui.row?white:soft);
        text(414,cy,entry.ready?(nl?"klaar":"ready"):"-",.74,entry.ready?accent:soft,gui::kAlignRight);
    }
    band(261,2,gui::Rgb(46,66,92));
    text(18,280,nl?"materiaal":"materials",.75,gold);
    if (!selected.ready)
        text(414,280,"need materials",.74,ui.warning?red:soft,gui::kAlignRight);
    const int count=int(selected.cost.size());
    const int pages=(std::max)(1,(count+3)/4);
    const int page=(ui.ticks/135)%pages;
    if (pages>1) text(179,280,std::to_string(page+1)+"/"+std::to_string(pages),.67,soft);
    for (int i=0;i<4 && page*4+i<count;++i) {
        const auto& material=selected.cost[page*4+i];
        const double left=27+204*(i%2), cy=308+28*(i/2);
        couch_items::DrawIcon(world,material.item,x+left*s,y+cy*s,23*s);
        const auto label=std::to_string(material.quantity)+" "+material.name;
        text(left+17,cy,label,fit(label,.75,9.5),white);
    }
    band(355,59,gui::Rgb(26,42,63));
    text(18,372,nl?"a plaatsen":"a place",.85,selected.ready?accent:ui.warning?red:soft);
    text(414,372,nl?"x land kopen":"x land map",.8,white,gui::kAlignRight);
    const auto& goal=goals[owner-1];
    const bool tracked=!goal.entry.name.empty() && goal.entry.index==selected.index;
    text(18,398,tracked?"r3 untrack":"r3 track",.72,tracked?accent:soft);
    text(414,398,"hold y pauses both",.7,soft,gui::kAlignRight);
}
} // namespace coop::couch_build
