#pragma once
#include "couch_input.h"
#include "gui.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace coop::couch_feats {
constexpr int kCount=103,kColumns=8,kPageSize=24,kPages=(kCount+kPageSize-1)/kPageSize;
constexpr int kUnlockedSprite=1264,kLockedSprite=1265,kRewardSprite=463;

struct Entry {
    bool unlocked=false;
    double progress=0.;
};
struct State {
    std::array<Entry,kCount> entries{};
    bool valid=false;
};
struct Page {
    State state;
    std::string name;
    std::vector<std::string> requirement;
    int selection=0,axis=0,repeat=0,refresh=0;
    bool open=false;
};

inline double ProgressFraction(double percent) {
    return std::isfinite(percent)?std::clamp(percent/100.,0.,1.):0.;
}
inline std::string Name(const Entry& entry,const std::string& revealed) {
    return entry.unlocked && !revealed.empty()?revealed:"????";
}
constexpr int Sprite(const Entry& entry) {
    return entry.unlocked?kUnlockedSprite:kLockedSprite;
}
constexpr bool ShowReward(const Entry& entry) {return entry.unlocked;}

constexpr int Selection(int index) {return std::clamp(index,0,kCount-1);}
constexpr int PageSelection(int index,int direction) {
    const int page=(index/kPageSize+direction+kPages)%kPages;
    return Selection(page*kPageSize+index%kPageSize);
}
inline std::vector<std::string> WrapRequirement(const std::string& requirement) {
    constexpr size_t width=41;
    std::vector<std::string> lines;
    std::string line;
    for(size_t start=0;start<requirement.size();) {
        const char separator=requirement[start];
        if(separator=='*' || separator=='\n') {
            if(!line.empty()) lines.push_back(std::move(line));
            line.clear();
            ++start;
            continue;
        }
        if(separator==' ' || separator=='\r' || separator=='\t') {++start;continue;}
        const auto end=requirement.find_first_of("* \n\t\r",start);
        const auto word=requirement.substr(start,end-start);
        if(!line.empty() && line.size()+word.size()+1>width) {
            lines.push_back(std::move(line));
            line.clear();
        }
        if(!line.empty()) line+=' ';
        line+=word;
        start=end;
    }
    if(!line.empty()) lines.push_back(std::move(line));
    return lines;
}

inline bool HasEntries(yyc::CInstance* first,yyc::RValue* array) {
    using namespace yyc;
    if(!array || (array->kind&kKindMask)!=kArray) return false;
    auto borrowed=*array;
    RValue len{};
    const bool ok=CallBuiltin("array_length_1d",first,1,&borrowed,&len) && IsNumber(len) &&
        ToReal(len)>=kCount;
    Free(&len);
    return ok;
}
inline State Read(yyc::CInstance* first) {
    using namespace yyc;
    if(!first) return {};
    // Steam 4.1.9 objFeatsControl Draw_64 reads global.featUnlocked and
    // global.featProgress. The latter is a percentage before drawing.
    auto* unlocked=GlobalVar(0x41a);
    auto* progress=GlobalVar(0x415);
    if(!HasEntries(first,unlocked) || !HasEntries(first,progress)) return {};
    State state;
    for(int id=0;id<kCount;++id) {
        const auto flag=ArrayElement(unlocked,id);
        const auto amount=ArrayElement(progress,id);
        if(!IsNumber(flag) && (flag.kind&kKindMask)!=kBool) return {};
        const double value=ToReal(flag);
        if(value!=0. && value!=1.) return {};
        state.entries[id]={value==1.,IsNumber(amount)?ProgressFraction(ToReal(amount)):0.};
    }
    state.valid=true;
    return state;
}
inline std::string Copy(yyc::CInstance* first,int id,int field) {
    using namespace yyc;
    // The native Feats controller uses GetFeatData(index,0) for featName
    // and GetFeatData(index,1) for featDesc in the current game language.
    constexpr uint32_t getFeatData=0x008396d0;
    auto feat=Real(id),key=Real(field);
    RValue result{};
    RValue* args[]={&feat,&key};
    At<ScriptFn>(getFeatData)(first,first,&result,2,args);
    auto value=ToString(result);
    Free(&result);
    return value;
}
inline void Inspect(Page& page,yyc::CInstance* first) {
    page.name.clear();
    page.requirement.clear();
    if(!page.state.valid || !first) return;
    const int id=page.selection;
    if(page.state.entries[id].unlocked) page.name=Copy(first,id,0);
    page.requirement=WrapRequirement(Copy(first,id,1));
}
inline void Open(Page& page,yyc::CInstance* first,int selection=0) {
    page={};
    page.open=true;
    page.selection=Selection(selection);
    page.state=Read(first);
    page.refresh=30;
    Inspect(page,first);
}
inline int Direction(const couch_input::Pad& pad) {
    const auto buttons=pad.down|pad.pressed;
    if(buttons&XINPUT_GAMEPAD_DPAD_LEFT) return -1;
    if(buttons&XINPUT_GAMEPAD_DPAD_RIGHT) return 1;
    if(buttons&XINPUT_GAMEPAD_DPAD_UP) return -kColumns;
    if(buttons&XINPUT_GAMEPAD_DPAD_DOWN) return kColumns;
    if(std::abs(pad.x)>.6f && std::abs(pad.x)>=std::abs(pad.y)) return pad.x<0?-1:1;
    if(std::abs(pad.y)>.6f) return pad.y<0?-kColumns:kColumns;
    return 0;
}
inline void Step(Page& page,yyc::CInstance* first,const couch_input::Pad& pad) {
    if(!page.open) return;
    if(pad.pressed&XINPUT_GAMEPAD_B) {
        page={};
        return;
    }
    const auto previous=page.selection;
    const bool wasValid=page.state.valid;
    const bool wasUnlocked=page.state.entries[previous].unlocked;
    const int direction=Direction(pad);
    constexpr unsigned directions=XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT|
        XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN;
    if(direction!=page.axis || (pad.pressed&directions)) {
        page.axis=direction;
        page.repeat=0;
    }
    if(pad.pressed&(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER)) {
        page.selection=PageSelection(previous,(pad.pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER)?1:-1);
    } else if(direction && (++page.repeat==1 || (page.repeat>=21 && (page.repeat-21)%7==0))) {
        page.selection=Selection(previous+direction);
    }
    if(--page.refresh<=0 || page.selection!=previous) {
        page.state=Read(first);
        page.refresh=30;
    }
    if(page.selection!=previous || page.state.valid!=wasValid ||
       page.state.entries[page.selection].unlocked!=wasUnlocked) Inspect(page,first);
}

template<class Bar,class Text>
void Draw(const Page& page,int owner,double x,double y,double s,int tint,Bar bar,Text text) {
    constexpr int white=gui::kWhite,muted=gui::Rgb(46,66,92),gold=gui::Rgb(255,230,151);
    constexpr int dark=gui::Rgb(19,31,54);
    // Both Feats sprite sheets and the cosmetic reward sheet are 64x64
    // with 103 frames, indexed by the same native feat ID.
    constexpr int spritePixels=64;
    auto icon=[&](int sprite,int id,double cx,double cy,double size) {
        gui::SpritePart(sprite,id,0,0,spritePixels,spritePixels,
            x+(cx-size*.5)*s,y+(cy-size*.5)*s,size*s/spritePixels,size*s/spritePixels);
    };
    text(18,27,"p"+std::to_string(owner)+" team feats",.92,tint);
    text(408,27,"b gear",.76,white,gui::kAlignRight);
    bar(48,2,muted);
    if(!page.state.valid) {
        text(18,126,"feats unavailable",.80,white);
        return;
    }
    const auto achieved=std::count_if(page.state.entries.begin(),page.state.entries.end(),
        [](const Entry& entry){return entry.unlocked;});
    const int group=page.selection/kPageSize;
    const int start=group*kPageSize,end=(std::min)(start+kPageSize,kCount);
    text(18,69,std::to_string(achieved)+"/"+std::to_string(kCount)+" achieved",.74,white);
    text(408,69,"lb rb   "+std::to_string(group+1)+"/"+std::to_string(kPages),.72,gold,gui::kAlignRight);

    for(int id=start;id<end;++id) {
        const int offset=id-start;
        const int cx=39+50*(offset%kColumns),cy=109+43*(offset/kColumns);
        gui::Fill({x+(cx-20)*s,y+(cy-20)*s,x+(cx+20)*s,y+(cy+20)*s},
                  id==page.selection?tint:muted);
        gui::Fill({x+(cx-18)*s,y+(cy-18)*s,x+(cx+18)*s,y+(cy+18)*s},dark);
        icon(Sprite(page.state.entries[id]),id,cx,cy,34);
    }
    bar(219,2,muted);
    const auto& entry=page.state.entries[page.selection];
    const auto name=Name(entry,page.name);
    text(18,244,name,(std::min)(.93,24./name.size()),white);
    const auto& lines=page.requirement;
    const auto spacing=lines.size()>3?47./(lines.size()-1):19.;
    for(size_t i=0;i<lines.size();++i)
        text(18,268+i*spacing,lines[i],(std::min)({.75,24./lines[i].size(),.75*spacing/19.}),white);
    bar(328,6,muted);
    if(entry.progress>0.)
        gui::Fill({x+10*s,y+328*s,x+(10+408*entry.progress)*s,y+334*s},tint);
    if(ShowReward(entry)) {
        text(18,356,"reward",.72,gold);
        icon(kRewardSprite,page.selection,117,356,35);
    }
    bar(372,2,muted);
    text(18,389,"ls / dpad   browse feats",.72,gold);
}
} // namespace coop::couch_feats
