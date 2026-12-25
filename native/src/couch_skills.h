#pragma once
#include "couch_input.h"
#include "couch_hold.h"
#include "couch_home.h"
#include "couch_tools.h"
#include "party_seats.h"
#include "gui.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace coop::couch_skills {
// objSkillGridControl's 8x8 arrangement (upstream docs/coop/SKILLS.md).
// The first skill of each quadrant touches the middle of the tree.
constexpr int SkillAt(int x,int y) {
    if(x<0 || y<0 || x>=8 || y>=8) return -1;
    return (x<4 ? 3-x : 16+x-4) + (y<4 ? 4*(3-y) : 32+4*(y-4));
}
constexpr int Column(int skill) { return skill&16 ? 4+skill%4 : 3-skill%4; }
constexpr int Row(int skill) { return skill&32 ? 4+skill%16/4 : 3-skill%16/4; }
constexpr int kHold=60;
inline std::string DisplayName(int skill);
struct Tree {
    std::array<int,64> states{};
    int points=-1;
    bool valid=false;
    bool Revealed(int skill) const {
        return valid && skill>=0 && skill<int(states.size()) && (states[skill]==1 || states[skill]==2);
    }
};
// Keep a remembered position when it is still known. If a different
// save has less progress, start at the nearest node the game exposes.
inline int RevealedSelection(const Tree& tree,int requested) {
    if(!tree.valid || tree.Revealed(requested)) return requested;
    int nearest=requested;
    int distance=15; // across an 8x8 grid, the largest distance is 14
    for(int skill=0;skill<int(tree.states.size());++skill) {
        if(!tree.Revealed(skill)) continue;
        const int steps=std::abs(Column(skill)-Column(requested))+std::abs(Row(skill)-Row(requested));
        if(steps>=distance) continue;
        nearest=skill;
        distance=steps;
    }
    return nearest;
}
// Read the save owner's tree, even when P2 has personal XP. As in upstream
// skills.cpp the array is borrowed. Never free or keep it between steps.
inline Tree Read(yyc::CInstance* first) {
    using namespace yyc;
    Tree tree;
    if(!first) return tree;
    auto* global=GlobalVar(slot::skillUnlocked);
    if(!global || (global->kind & kKindMask)!=kArray) return tree;
    auto skills=*global;
    RValue len{};
    const bool ok=CallBuiltin("array_length_1d",first,1,&skills,&len) && IsNumber(len);
    const double n=ok?ToReal(len):0;
    Free(&len);
    if(!(n>=64 && n<=512 && n==std::floor(n))) return tree;
    for(int i=0;i<64;++i) {
        const auto item=ArrayElement(&skills,i);
        if(!IsNumber(item)) return tree;
        const auto value=ToReal(item);
        if(value!=-1 && value!=0 && value!=1 && value!=2) return tree;
        tree.states[i]=int(value);
    }
    tree.points=couch_tools::Number(int(GetBuiltinReal(first,va::YYVar_id)),0x7BD);
    tree.valid=tree.points>=0;
    return tree;
}
bool Purchase(yyc::CInstance* first,int skill,int owner);

struct Page {
    Tree tree;
    ConfirmHold hold;
    unsigned epoch=0;
    int device=-1;
    int skill=0,charge=0,axis=0,repeat=0,refresh=0,notice=0;
    bool open=false,release=false,fallback=false;
    bool shortcut=false,waitLeft=false;
    mutable bool drawn=false; // consumed on the next step of the hold
};
inline void Open(Page& page,yyc::CInstance* first,int skill=0) {
    page={};
    page.open=true;
    page.tree=Read(first);
    page.skill=RevealedSelection(page.tree,std::clamp(skill,0,63));
}
inline int Direction(const couch_input::Pad& pad) {
    auto mask=pad.down|pad.pressed;
    if(mask&XINPUT_GAMEPAD_DPAD_LEFT) return -1;
    if(mask&XINPUT_GAMEPAD_DPAD_RIGHT) return 1;
    if(mask&XINPUT_GAMEPAD_DPAD_UP) return -8;
    if(mask&XINPUT_GAMEPAD_DPAD_DOWN) return 8;
    if(std::abs(pad.x)>.6f && std::abs(pad.x)>=std::abs(pad.y)) return pad.x<0?-1:1;
    if(std::abs(pad.y)>.6f) return pad.y<0?-8:8;
    return 0;
}
inline void Step(Page& page,yyc::CInstance* first,int owner,const couch_input::Pad& pad) {
    constexpr unsigned confirm=XINPUT_GAMEPAD_A;
    if(page.notice) --page.notice;
    const auto axis=Direction(pad);
    if(axis!=page.axis || (pad.pressed & (XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT|
                                          XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN))) {
        page.axis=axis;
        page.repeat=0;
    }
    const bool navigate=axis && (++page.repeat==1 || (page.repeat>=21 && (page.repeat-21)%7==0));
    const bool interrupted=page.charge && (page.epoch!=couch_input::FocusEpoch() || page.device!=pad.slot ||
                                              (home::requireDecisionDraw && !page.drawn));
    page.drawn=false;
    const bool moving=(std::max)({std::abs(pad.x),std::abs(pad.y),std::abs(pad.rx),std::abs(pad.ry)})>.45f;
    if(!pad.connected || axis || moving || pad.down!=confirm || (pad.pressed & ~confirm) || interrupted) {
        page.charge=0;
        page.release=(pad.down&confirm)!=0;
    }
    // Both players can be reading the same shared tree. A hold is only
    // valid for the displayed selection, point count and unlock states.
    const int nextCharge=page.hold.Step(page.charge);
    if(--page.refresh<=0 || navigate || (pad.pressed&confirm) || nextCharge>=kHold) {
        const auto next=Read(first);
        if((page.charge || (pad.pressed&confirm)) &&
           (next.states!=page.tree.states || next.points!=page.tree.points || next.valid!=page.tree.valid)) {
            page.charge=0;
            page.release=true;
            page.notice=90;
        }
        page.tree=next;
        page.skill=RevealedSelection(page.tree,page.skill);
        page.refresh=12;
    }
    if(navigate) {
        const int next=SkillAt(Column(page.skill)+axis%8,Row(page.skill)+axis/8);
        if(page.tree.Revealed(next)) {
            page.skill=next;
            page.fallback=false;
            page.notice=0;
        }
    }
    if(!pad.connected || axis || pad.down!=confirm || page.release ||
       (!page.charge && !(pad.pressed&confirm))) return;
    if(!page.tree.valid || page.tree.points<1 || page.tree.states[page.skill]!=1) {
        page.release=true;
        page.charge=0;
        return;
    }
    page.notice=0;
    page.fallback=false;
    if(!page.charge) {
        page.epoch=couch_input::FocusEpoch();
        page.device=pad.slot;
    }
    if(!home::Decision(owner,"learn "+DisplayName(page.skill),nextCharge,kHold,page.charge)) {
        page.charge=0;
        page.release=true;
        return;
    }
    page.charge=nextCharge;
    if(page.charge<kHold) return;
    page.charge=0;
    page.release=true;
    const int id=int(yyc::GetBuiltinReal(first,yyc::va::YYVar_id));
    const int skill=page.skill;
    const bool learned=Purchase(first,skill,owner);
    if(!page.open || page.skill!=skill || yyc::FindInstance(id)!=first) return;
    page.fallback=!learned;
    page.tree=Read(first);
}

// Forager's English skill entries are short, plain ASCII text. Read only
// those fields from the installation beside the running game. Missing or
// unfamiliar strings fall back to the skill number and native menu hint.
struct Copy {
    std::string name;
    std::vector<std::string> lines;
};
inline std::string Field(const std::string& data,const std::string& key) {
    const auto at=data.find("\""+key+"\"");
    if(at==std::string::npos) return {};
    auto pos=data.find_first_not_of(" \t\r\n",at+key.size()+2);
    if(pos==std::string::npos || data[pos]!=':') return {};
    pos=data.find_first_not_of(" \t\r\n",pos+1);
    if(pos==std::string::npos || data[pos]!='"') return {};
    auto end=data.find('"',++pos);
    if(end==std::string::npos || end-pos>512) return {};
    for(auto i=pos;i<end;++i)
        if(data[i]<' ' || data[i]>'~' || data[i]=='\\') return {};
    return data.substr(pos,end-pos);
}
inline std::vector<std::string> Wrap(const std::string& desc) {
    std::vector<std::string> rows;
    std::string row;
    // A single star is a native line break and "U " marks a new benefit.
    // Let long four-benefit entries use the full width of the panel.
    const size_t width=std::count(desc.begin(),desc.end(),'U')>=4?42:35;
    for(size_t start=0;start<desc.size();) {
        start=desc.find_first_not_of("* ",start);
        if(start==std::string::npos) break;
        const auto end=desc.find_first_of("* ",start);
        auto word=desc.substr(start,end-start);
        const bool bullet=word=="U";
        if(bullet) word="-";
        if(!row.empty() && (bullet || row.size()+word.size()+1>width)) {
            rows.push_back(row);
            row.clear();
        }
        if(!row.empty()) row+=" ";
        row+=word;
        start=end;
    }
    if(!row.empty()) rows.push_back(row);
    return rows;
}
inline std::array<Copy,64> Labels() {
    std::array<Copy,64> entries;
    wchar_t exe[4096]{};
    const DWORD length=GetModuleFileNameW(nullptr,exe,4096);
    if(!length || length>=4096) return entries;
    const auto path=std::filesystem::path(exe).parent_path()/L"local"/L"english.json";
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    const std::streamoff size=input.tellg();
    if(size<1 || size>1024*1024) return entries;
    std::string bytes(size_t(size),'\0');
    input.seekg(0);
    if(!input.read(bytes.data(),std::streamsize(size))) return entries;
    for(int i=0;i<64;++i) {
        entries[i].name=Field(bytes,"skillName"+std::to_string(i));
        entries[i].lines=Wrap(Field(bytes,"skillDesc"+std::to_string(i)));
    }
    return entries;
}

inline const auto& SkillLabels() {
    static const auto list=Labels();
    return list;
}
inline std::string DisplayName(int skill) {
    const auto& name=SkillLabels()[skill].name;
    return name.empty()?"skill":name;
}
template<class Bar,class Text>
void Draw(const Page& page,int owner,double x,double y,double s,int tint,Bar bar,Text text,
          const std::array<Copy,64>& entries=SkillLabels()) {
    constexpr int hues[]={gui::Rgb(255,154,121),gui::Rgb(255,225,129),
                          gui::Rgb(140,238,156),gui::Rgb(209,158,255)};
    constexpr auto dark=gui::Rgb(25,41,61),muted=gui::Rgb(59,79,103),white=gui::kWhite;
    // Steam 4.1.9 objSkill Draw_0 uses the skill index as the subimage
    // of sprSkills, the 64-frame 32x32 sheet.
    constexpr int skillIcons=1261,iconPixels=32;
    constexpr double iconSize=14.;
    const auto& tree=page.tree;
    const bool revealed=tree.Revealed(page.skill);
    page.drawn=s>0 && revealed;
    const int state=revealed?tree.states[page.skill]:-1;
    const int accent=revealed?hues[page.skill/16]:muted;
    auto square=[&](int cx,int cy,int r,int color) {
        gui::Fill({x+(cx-r)*s,y+(cy-r)*s,x+(cx+r)*s,y+(cy+r)*s},color);
    };
    text(18,27,owner==1?"team skills  p1":"team skills  p2",.86,tint);
    text(408,27,page.shortcut?"b close":"b tools",.76,white,gui::kAlignRight);
    bar(48,2,muted);
    for(int i=0;i<64;++i) {
        if(!tree.Revealed(i)) continue;
        const int cx=30+20*Column(i)+(i&16?4:0),cy=72+20*Row(i)+(i&32?4:0);
        if(i==page.skill) square(cx,cy,10,white);
        square(cx,cy,8,hues[i/16]);
        if(tree.states[i]==1) square(cx,cy,7,dark);
        const double iconScale=iconSize*s/iconPixels;
        gui::SpritePart(skillIcons,i,0,0,iconPixels,iconPixels,
            x+(cx-iconSize*.5)*s,y+(cy-iconSize*.5)*s,iconScale,iconScale);
    }
    if(revealed) {
        const auto& entry=entries[page.skill];
        const auto name=entry.name.empty()?"skill "+std::to_string(page.skill):entry.name;
        text(204,77,name,(std::min)(.93,11./name.size()),white);
        const int root=page.skill/16*16;
        std::string branch=tree.Revealed(root)?entries[root].name:"branch";
        auto start=tree.states.begin()+root;
        branch+="  "+std::to_string(std::count(start,start+16,2))+" / 16";
        text(204,106,branch,(std::min)(.69,11./branch.size()),accent);
        text(204,136,state==2?(party::Extended()?"team learned":"both learned"):"available",.72,accent);
    } else {
        text(204,136,tree.valid?"no revealed skill":"unavailable",.72,muted);
    }
    if(tree.valid) {
        text(204,175,"shared points "+std::to_string(tree.points),.64,white);
        text(204,204,std::to_string(std::count(tree.states.begin(),tree.states.end(),2))+" / 64 learned",.64,tint);
    }
    bar(236,2,muted);
    if(revealed) {
        const auto& lines=entries[page.skill].lines;
        const int gaps=(std::max)(0,int(lines.size())-1);
        const double spacing=(std::min)(18.,86./(std::max)(1,gaps));
        const double top=290-spacing*gaps*.5;
        for(int i=0;i<int(lines.size());++i) {
            const auto& line=lines[i];
            text(18,top+spacing*i,line,(std::min)(.73*spacing/18.,22./line.size()),white);
        }
        if(lines.empty()) text(18,291,"see gear > skills",.74,white);
    }
    bar(343,2,muted);
    const bool nativeMenu=party::Owner(owner)<=2;
    if(page.fallback || !tree.valid) {
        text(18,362,nativeMenu?"hold y for full tree":"ask p1 or p2 to open the full tree",.77,tint);
        if(nativeMenu) text(18,389,"use gear > skills",.7,white);
    } else if(page.charge) {
        text(18,364,party::Extended()?"learn for all":"learn for both",.78,tint);
        text(408,364,"1 point",.74,white,gui::kAlignRight);
        bar(385,8,muted);
        gui::Fill({x+10*s,y+385*s,x+(10+408.*page.charge/kHold)*s,y+393*s},tint);
    } else {
        const char* hint=page.notice?"skills changed   release a":
            page.release && state==1 && tree.points?"release a first":state==1?
            (tree.points?(party::Extended()?"hold a   learn for all":"hold a   learn for both"):"need 1 shared point"):"move with stick or d-pad";
        text(18,363,hint,.72,tint);
        if(nativeMenu) text(18,389,"hold y   gear > skills",.64,white);
    }
}
} // namespace coop::couch_skills
