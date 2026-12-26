#include "party_seats.h"
// Read-only building picker. A requests the game's placement cursor. Neither
// visiting this panel nor selecting a row creates a structure or pays for one.
#include "couch_build.h"
#include "couch_companion.h"
#include "couch_filter.h"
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
constexpr int kStructureCategory=0x839,kStructures=0x83E;
constexpr const char* kCategories[]={"industrial","farming","economic","magical"};
constexpr uint32_t kStructureGet=0x0070DD60, kMaxBuild=0x00840EA0, kItemCount=0x006AB090;
constexpr int kRows=5;
constexpr int kUnknownSprite=761; // sprUnknownItem, used by uiBuild for unlearned blueprints
struct Material {
    int item, quantity;
    std::string name;
    int have=-1;
};
struct Entry {
    int index, object, sprite;
    std::string name;
    std::vector<Material> cost;
    double width=0, height=0;
    bool ready=false;
    bool locked=false;
};
struct Category {
    std::string name;
    std::vector<Entry> rows;
};
struct Panel {
    std::vector<Category> groups;
    catalogue::Tabs tabs;
    int category=0, row=0, axis=0, hold=0, ticks=0, warning=0, catalogTicks=0;
    Category& group() { return groups[category]; }
    Entry& selected() { return group().rows[row]; }
    int start() { return std::clamp(tabs.position-kRows/2,0,(std::max)(0,tabs.Size()-kRows)); }
};
Panel panels[2];
struct Goal {
    Entry entry{};
    unsigned ticks=0;
    std::vector<std::string> lines;
};
Goal goals[2];
#ifdef COUCH_FOUR
party::GuestBank couch_buildgoalsSeats(goals[1],panels[1]);
#endif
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
double Query(CInstance* first,int index,uint32_t fn) {
    RValue id=Real(index), field=Real(11), out{};
    RValue* args[]={&id,&field};
    At<ScriptFn>(fn)(first,first,&out,fn==kStructureGet?2:1,args);
    const double n=(IsNumber(out) || (out.kind & kKindMask)==kBool) ? ToReal(out) : -1;
    Free(&out);
    return std::isfinite(n) ? n : -1;
}
bool Check(CInstance* first,int index,uint32_t fn) {
    const double n=Query(first,index,fn);
    return fn==kStructureGet ? n==1 : n>0;
}
int Data(CInstance* first) {
    const double data=CallReal(first,"instance_find",{2,0});
    return data>0 && data<=2147483647. && data==std::floor(data)?int(data):-1;
}
int Table(CInstance* first,int data,RValue& table) {
    if(data<0 || !GetVar(data,kStructures,&table)) return -1;
    const int count=Length(first,table);
    return count<=1024 ? count : -1;
}
// ItemCount includes shared storage. An unknown count must never look
// like a shortage. MaxBuild remains the game's authority on placement.
int Stock(CInstance* first,int item) {
    RValue arg=Real(item),out{};
    RValue* args[]={&arg};
    At<ScriptFn>(kItemCount)(first,first,&out,1,args);
    const double n=IsNumber(out)?ToReal(out):-1;
    Free(&out);
    return n>=0 && n<=2147483647. && n==std::floor(n)?int(n):-1;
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
bool ReadCatalogue(CInstance* first,RValue& table,int count,RValue& listHandles,Panel& ui) {
    // uiBuild Create_0 copies Data.structureCategory[0..3] in order.
    // Data.structures also contains structures upgraded in the world,
    // such as Nuclear Forge, that have no entry in these native lists.
    constexpr int groups=int(sizeof(kCategories)/sizeof(*kCategories));
    if(count<=0 || Length(first,listHandles)<groups) return false;
    std::vector<bool> seen(count);
    for(int category=0;category<groups;++category) {
        const int list=Integer(ArrayElement(&listHandles,category));
        if(list<0 || CallReal(first,"ds_exists",{double(list),kDsTypeList})!=1.) return false;
        const int size=Integer(Real(CallReal(first,"ds_list_size",{double(list)})));
        if(size<0 || size>count) return false;
        Category group{kCategories[category],{}};
        for(int position=0;position<size;++position) {
            const int index=Integer(Real(CallReal(first,"ds_list_find_value",{double(list),double(position)})));
            if(index<0 || index>=count || seen[index]) return false;
            seen[index]=true;
            auto row=ArrayElement(&table,index);
            if(Length(first,row)<15 || ToString(ArrayElement(&row,14))!="Forager") continue;
            const int object=Integer(ArrayElement(&row,1));
            auto recipe=ArrayElement(&row,5);
            const int n=Length(first,recipe);
            if(object<=0 || n<2 || n%2 || n>64) continue;
            const double known=Query(first,index,kStructureGet);
            if(known!=0 && known!=1) continue;
            // The original list leaves its unlearned blueprints visible
            // with sprUnknownItem and no name or ingredients.
            const bool locked=known==0;
            auto name=locked?std::string("???????"):Name(row);
            if(name.empty()) continue;
            const int sprite=locked?kUnknownSprite:Integer(ArrayElement(&row,0));
            Entry entry{index,object,sprite,std::move(name),{}};
            entry.locked=locked;
            group.rows.push_back(std::move(entry));
        }
        if(!group.rows.empty()) ui.groups.push_back(std::move(group));
    }
    return !ui.groups.empty();
}
bool Populate(CInstance* first,Panel& ui) {
    const int data=Data(first);
    RValue table{},listHandles{};
    const int count=Table(first,data,table);
    const bool valid=count>0 && GetVar(data,kStructureCategory,&listHandles) &&
                     ReadCatalogue(first,table,count,listHandles,ui);
    Free(&listHandles);
    Free(&table);
    if(!valid) ui.groups.clear();
    return valid;
}
// The partner can learn a skill while this menu remains open. Rebuild the
// catalogue without retaining any borrowed GML data. Preserve focus by
// structure identity even when a new category appears ahead of it.
bool Rebuild(CInstance* first,Panel& ui) {
    Panel next;
    if(!Populate(first,next)) return true; // consume any confirmation against an unreadable list
    const auto& focus=ui.selected();
    bool changed=next.groups.size()!=ui.groups.size();
    for(size_t c=0;c<next.groups.size();++c) {
        const auto& group=next.groups[c];
        if(!changed && (ui.groups[c].name!=group.name || ui.groups[c].rows.size()!=group.rows.size()))
            changed=true;
        for(size_t i=0;i<group.rows.size();++i) {
            const auto& row=group.rows[i];
            auto same=[&](const Entry& was){
                return row.index==was.index && row.object==was.object;
            };
            if(!changed) {
                const auto& was=ui.groups[c].rows[i];
                changed=!same(was) || row.name!=was.name || row.sprite!=was.sprite || row.locked!=was.locked;
            }
            if(same(focus)) {next.category=int(c);next.row=int(i);}
        }
    }
    if(!changed) return false;
    next.axis=ui.axis;
    next.tabs=std::move(ui.tabs);
    ui=std::move(next);
    return true;
}
bool Current(CInstance* first,const Entry& entry) {
    RValue table{};
    bool ok=false;
    if (entry.index<Table(first,Data(first),table)) {
        auto row=ArrayElement(&table,entry.index);
        ok=Length(first,row)>=15 && Integer(ArrayElement(&row,1))==entry.object &&
           Name(row)==entry.name && ToString(ArrayElement(&row,14))=="Forager";
    }
    Free(&table);
    return ok;
}
bool Refresh(CInstance* first,Panel& ui) {
    auto& rows=ui.group().rows;
    const bool filtered=ui.tabs.mode!=catalogue::Tabs::All;
    // Keep LB/RB category navigation available even when a category has
    // no matches. Only inspect the active category, never the whole tree.
    const bool changed=ui.tabs.Filter(int(rows.size()),ui.row,[&](int i) {
        if(!filtered) return true;
        auto& row=rows[i];
        if(row.locked) return false;
        row.cost.clear();
        row.ready=Current(first,row) && Check(first,row.index,kStructureGet) &&
                  Materials(first,row) && Check(first,row.index,kMaxBuild);
        return row.ready==(ui.tabs.mode==catalogue::Tabs::Ready);
    });
    const int start=ui.start();
    const int end=(std::min)(start+kRows,ui.tabs.Size());
    for (int j=start;j<end;++j) {
        const int i=ui.tabs.rows[j];
        auto& row=rows[i];
        // Membership checks also scan off-screen categories. Resolve sprite
        // dimensions once, only when a row is actually about to be drawn.
        if(row.sprite>=0 && row.width==0 && CallReal(first,"sprite_exists",{double(row.sprite)})) {
            row.width=CallReal(first,"sprite_get_width",{double(row.sprite)});
            row.height=CallReal(first,"sprite_get_height",{double(row.sprite)});
        }
        if(!filtered) {
            row.cost.clear();
            row.ready=!row.locked && Current(first,row) && Check(first,row.index,kStructureGet) &&
                      (i!=ui.row || Materials(first,row)) && Check(first,row.index,kMaxBuild);
        }
        if(i==ui.row) for(auto& part:row.cost) part.have=Stock(first,part.item);
    }
    if(filtered && changed) ui.warning=ui.ticks=0;
    return filtered && changed;
}
void Trace(const Panel& ui,int owner) {
    const auto& entry=ui.groups[ui.category].rows[ui.row];
    if(entry.locked) return;
    Log("couch: P%d build preview index=%d name=%s available=%d",party::Owner(owner),entry.index,entry.name.c_str(),int(entry.ready));
    for (const auto& m:entry.cost)
        Log("couch: build needs %d x %s (item %d)",m.quantity,m.name.c_str(),m.item);
}
} // namespace

void ClearTracking() { for(auto& goal:goals) goal={}; }
void SuspendTracking() {
    for(int owner:{1,2}) {
        Close(owner);
        auto& goal=goals[owner-1];
        const auto& e=goal.entry;
        // The current price, sprite, stock and readiness belong to the old
        // scene. Only keep the catalog key needed by Current on return.
        if(!e.name.empty()) {
            Entry key{e.index,e.object,-1,e.name,{}};
            goal={};
            goal.entry=std::move(key);
        }
    }
}
std::string Progress(int owner,unsigned page) {
    if(owner!=1 && owner!=2) return {};
#ifdef COUCH_FOUR
    if(!home::Config().personal[party::Owner(owner)-1].goals) return {};
#endif
    const auto& lines=goals[owner-1].lines;
    return lines.empty()?std::string{}:lines[page%lines.size()];
}
void Track(CInstance* first) {
    // Update from native prices and counts, including storage. This never
    // reserves materials. The other player can still spend them at any time.
    if(!first || GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) {
        SuspendTracking();
        return;
    }
    if(goals[0].entry.name.empty() && goals[1].entry.name.empty()) return;
    const double id=GetBuiltinReal(first,va::YYVar_id);
    if(!(id>0 && id<=2147483647. && id==std::floor(id)) || FindInstance(int(id))!=first ||
       IsDeactivated(first)) { SuspendTracking();return; }
    // Called once per guest. Poll the host only from the first guest,
    // including the case where P3 or P4 is the first connected seat.
    const int lead=party::Joined(2)?2:party::Joined(3)?3:party::Joined(4)?4:2;
    for(int i=party::Seat()==lead?0:1;i<2;++i) {
        auto& goal=goals[i];
        auto& entry=goal.entry;
        if(entry.name.empty() || goal.ticks++%30!=0) continue;
        if(!Current(first,entry) || !Check(first,entry.index,kStructureGet) || !Materials(first,entry)) {
            goal={};
            continue;
        }
        const bool ready=Check(first,entry.index,kMaxBuild);
        if(ready && !entry.ready) home::Notify(entry.name+" ready",i+1);
        entry.ready=ready;
        goal.lines.clear();
        if(ready) {goal.lines.push_back(entry.name+" ready");continue;}
        for(const auto& part:entry.cost) {
            const int have=Stock(first,part.item);
            if(have>=0 && have<part.quantity)
                goal.lines.push_back(entry.name+"   "+std::to_string(part.quantity-have)+" "+part.name);
        }
        if(goal.lines.empty()) goal.lines.push_back(entry.name+"   check cost");
    }
}
bool Active(int owner) { return Valid(owner) && !panels[owner-1].groups.empty(); }
void Close(int owner) { if (Valid(owner)) panels[owner-1]={}; }
int Selected(int owner) { return Active(owner) && !panels[owner-1].tabs.Empty() ? panels[owner-1].selected().index : -1; }

bool Open(CInstance* first,int owner) {
    if (!first || !Valid(owner)) return false;
    Close(owner);
    auto& ui=panels[owner-1];
    ui.tabs.tilted=true; // an aim held through the shortcut is not a flick
    if (!Populate(first,ui)) {
        home::Notify("build unavailable",owner);
        return false;
    }
    const auto& rows=ui.group().rows;
    const auto firstKnown=std::find_if(rows.begin(),rows.end(),[](const Entry& entry){return !entry.locked;});
    if(firstKnown!=rows.end()) ui.row=int(firstKnown-rows.begin());
    Refresh(first,ui);
    Log("couch: P%d build picker groups=%zu first=%d",party::Owner(owner),ui.groups.size(),Selected(owner));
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
    if (pad.pressed & XINPUT_GAMEPAD_Y) {
        if(party::Owner(owner)<=2) return Action::Full;
        home::Notify("p1/p2 full menu",owner);
        return Action::None;
    }
    if (pad.pressed & XINPUT_GAMEPAD_X) return Action::Land;
    auto& ui=panels[owner-1];
    const bool confirm=(pad.pressed & XINPUT_GAMEPAD_A)!=0;
    // Reconcile unlocks and identity before A can place a blueprint. A
    // slot that just became unlocked must be seen before a fresh press.
    if(++ui.catalogTicks>=30 || confirm) {
        ui.catalogTicks=0;
        if(Rebuild(first,ui)) {
            Refresh(first,ui);
            return Action::None;
        }
    }
    if(ui.tabs.Flick(pad.rx,ui.selected().index)) {
        ui.tabs.Restore(ui.group().rows,ui.row,[](const Entry& entry){return entry.index;});
        ui.warning=ui.ticks=0;
        Refresh(first,ui);
        return Action::None;
    }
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
    if (category || (delta && !ui.tabs.Empty())) {
        if (category) {
            const int count=int(ui.groups.size());
            ui.category=(ui.category+category+count)%count;
            ui.row=0;
        } else {
            const int count=ui.tabs.Size();
            ui.row=ui.tabs.rows[(ui.tabs.position+delta+count)%count];
        }
        ui.warning=ui.ticks=0;
        Refresh(first,ui);
        Trace(ui,owner);
        return Action::None;
    }
    if (ui.warning) --ui.warning;
    if ((++ui.ticks%15==0 || confirm) && Refresh(first,ui)) return Action::None;
    if (ui.tabs.Empty()) return Action::None;
    if(pad.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) {
        if(ui.selected().locked) return Action::None;
        auto& goal=goals[owner-1];
        const bool same=!goal.entry.name.empty() && goal.entry.index==ui.selected().index;
        goal={};
        if(!same) goal.entry=ui.selected();
        return Action::None;
    }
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
    const char* full=party::Owner(owner)>2?"p1/p2 full menu":party::Extended()?"hold y pauses all":"hold y pauses both";
    const double w=gui::GuiWidth(), h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s, y=h*(bottom?(owner==1?.25:.75):.5)-207*s;
    const int accent=home::Color(owner==1?config.color1:config.color2);
    const int gold=gui::Rgb(255,230,151), white=gui::kWhite;
    const int soft=gui::Rgb(177,197,217), red=gui::Rgb(255,154,151);
    catalogue::Compact panelSize{237,355};
    if(ui.tabs.Empty()) panelSize.unusedCosts=96;
    else {
        const int visible=(std::min)(kRows,ui.tabs.Size());
        panelSize.unusedRows=(kRows-visible)*26;
        int costs=1;
        for(int i:ui.tabs.rows) costs=(std::max)(costs,int(group.rows[i].cost.size()));
        panelSize.unusedCosts=(4-(std::min)(4,costs))*22;
    }
    auto text=[&](double dx,double dy,const std::string& str,double scale,int colour,int align=gui::kAlignLeft){
        gui::Text(x+dx*s,y+panelSize.Y(dy)*s,str,scale*s,colour,align);
    };
    auto band=[&](double dy,double height,int colour) {
        dy=panelSize.Y(dy);
        gui::Fill({x+10*s,y+dy*s,x+422*s,y+(dy+height)*s},colour,.97);
    };
    auto fit=[](const std::string& label,double cap,double width) {
        return (std::min)(cap,width/(std::max)(size_t(1),label.size()));
    };
    gui::PersonalPanel({x,y,x+432*s,y+panelSize.Height()*s},s);
    text(18,27,std::string(owner==1?"p1 ":"p2 ")+"build",1.03,accent);
    text(414,27,"b close",.80,white,gui::kAlignRight);
    ui.tabs.Draw(x,y,s,accent);
    text(18,91,"lb rb",.70,soft);
    text(216,91,group.name,fit(group.name,.79,12.),gold,gui::kAlignCenter);
    text(414,91,std::to_string(ui.tabs.Empty()?0:ui.tabs.position+1)+"/"+std::to_string(ui.tabs.Size()),.71,soft,gui::kAlignRight);
    if(ui.tabs.Empty()) {
        text(216,174,ui.tabs.mode==catalogue::Tabs::Ready?"nothing ready":"no known shortages",.89,white,gui::kAlignCenter);
        text(216,216,"move right stick to switch",.72,accent,gui::kAlignCenter);
        text(216,254,"lb rb   change category",.72,gold,gui::kAlignCenter);
        text(18,386,"x land map",.72,white);
        text(414,386,full,.7,soft,gui::kAlignRight);
        return;
    }
    const int start=ui.start();
    for (int j=start;j<start+kRows && j<ui.tabs.Size();++j) {
        const int i=ui.tabs.rows[j];
        const auto& entry=group.rows[i];
        const int cy=116+(j-start)*26;
        if (i==ui.row) band(cy-12,25,gui::Rgb(34,81,104));
        if (entry.width>0 && entry.height>0) {
            const double scale=22*s/(std::max)(entry.width,entry.height);
            gui::SpritePart(entry.sprite,0,0,0,entry.width,entry.height,
                x+27*s-entry.width*scale*.5,y+cy*s-entry.height*scale*.5,scale,scale);
        }
        text(51,cy,entry.name,fit(entry.name,.81,15.),i==ui.row?white:soft);
        text(414,cy,entry.ready?"ready":"-",.74,entry.ready?accent:soft,gui::kAlignRight);
    }
    band(237,2,gui::Rgb(46,66,92));
    const int count=int(selected.cost.size());
    const int pages=(std::max)(1,(count+3)/4);
    const int page=(ui.ticks/135)%pages;
    const bool missing=std::any_of(selected.cost.begin(),selected.cost.end(),[](const Material& m){
        return m.have>=0 && m.have<m.quantity;
    });
    if(count) {
        std::string heading="material";
        if(pages>1) heading+=" "+std::to_string(page+1)+"/"+std::to_string(pages);
        text(18,252,heading,.70,gold);
        text(313,252,"have / need",.70,soft,gui::kAlignRight);
        text(414,252,"short",.70,missing?red:soft,gui::kAlignRight);
    } else if(!selected.locked) text(18,252,"cost unavailable",.75,soft);
    for (int i=0;i<4 && page*4+i<count;++i) {
        const auto& material=selected.cost[page*4+i];
        const int cy=274+22*i;
        const bool known=material.have>=0;
        const int deficit=known?(std::max)(0,material.quantity-material.have):0;
        const auto counts=(known?std::to_string(material.have):"?")+" / "+std::to_string(material.quantity);
        const auto shortage=known?std::to_string(deficit):"?";
        couch_items::DrawIcon(world,material.item,x+27*s,y+panelSize.Y(cy)*s,20*s);
        text(44,cy,material.name,fit(material.name,.74,8.3),white);
        text(313,cy,counts,fit(counts,.74,7.9),deficit?red:white,gui::kAlignRight);
        text(414,cy,shortage,fit(shortage,.74,5.3),deficit?red:soft,gui::kAlignRight);
    }
    band(355,49,gui::Rgb(26,42,63));
    const char* action=selected.locked?"locked":selected.ready?"a place":
        missing?"need materials":"unavailable";
    text(18,368,action,.80,selected.ready?accent:ui.warning?red:soft);
    text(414,368,"x land map",.8,white,gui::kAlignRight);
    const auto& goal=goals[owner-1];
    const bool tracked=!goal.entry.name.empty() && goal.entry.index==selected.index;
    if(!selected.locked) text(18,392,tracked?"r3 untrack":"r3 track",.72,tracked?accent:soft);
    text(414,392,full,.7,soft,gui::kAlignRight);
}
std::vector<companion::Recipe> VisibleBuildings() {
    std::vector<companion::Recipe> result;
    for(int seat=1;seat<=4;++seat) {
        if(!party::Joined(seat)) continue;
#ifdef COUCH_FOUR
        const int current=party::Seat();
        const auto& ui=seat==1?panels[0]:seat==current?panels[1]:
            std::get<Panel>(couch_buildgoalsSeats.stored[(seat==2?current:seat)-3]);
#else
        if(seat>2) continue;
        const auto& ui=panels[seat-1];
#endif
        if(ui.category<0 || ui.category>=int(ui.groups.size())) continue;
        const auto& category=ui.groups[ui.category];
        for(int index:ui.tabs.rows) {
            if(index<0 || index>=int(category.rows.size())) continue;
            const auto& row=category.rows[index];
            // Unfiltered Build may only have a current price for its selected row.
            if((ui.tabs.mode==catalogue::Tabs::All && index!=ui.row) || row.locked || row.cost.empty()) continue;
            if(std::any_of(result.begin(),result.end(),[&](const auto& r){return r.item==row.object;})) continue;
            companion::Recipe entry{row.object,row.name,category.name,{}};
            entry.sprite=row.sprite;entry.width=row.width;entry.height=row.height;
            for(const auto& part:row.cost) entry.needs.emplace_back(part.item,part.quantity);
            result.push_back(std::move(entry));
            if(result.size()>=128) return result;
        }
    }
    return result;
}
} // namespace coop::couch_build
