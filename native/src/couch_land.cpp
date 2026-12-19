// Personal island browser. Only the native Buy Land tab handles purchases.
#include "couch_land.h"
#include "couch_home.h"
#include "couch.h"
#include "puppet.h"
#include "gui.h"
#include "log.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace coop::couch_land {
namespace {
using namespace yyc;
constexpr int side=7, span=192, count=side*side;
constexpr int menu=228, sign=229, cost=0x139, coins=0x10c;
constexpr int selectX=0x79a, selectY=0x79b, selected=0x793;
constexpr uint32_t hasIsland=0x008427a0, canBuy=0x0083f650;
struct Panel {
    bool open=false;
    int tile=24, direction=0, repeat=0, warning=0, ticks=0;
    int players[2]={-1,-1};
    double money=-1;
    std::array<bool,count> owned{};
};
struct Price { double value=-1; };
Panel panels[2];
std::array<Price,count> prices{};
int pending=-1;
struct Pin { int tile=-1; ULONGLONG until=0; };
Pin pins[2];
bool Valid(int owner) { return owner==1 || owner==2; }
bool World(CInstance* p) { return p && GetBuiltinReal(p,va::YYVar_room)==kRoomGame; }
double Read(int id,int key) {
    RValue v{};
    const double n=GetVar(id,key,&v) && IsNumber(v) ? ToReal(v) : -1;
    Free(&v);
    return std::isfinite(n)?n:-1;
}
bool Check(CInstance* p,uint32_t fn,int tile=0) {
    RValue x=Real(tile%side),y=Real(tile/side),out{};
    RValue* args[]={&x,&y};
    At<ScriptFn>(fn)(p,p,&out,fn==hasIsland?2:0,args);
    const bool yes=(IsNumber(out) || (out.kind & kKindMask)==kBool) && ToReal(out)==1;
    Free(&out);
    return yes;
}
int Tile(CInstance* obj,bool centered=false) {
    if (!obj) return -1;
    const double x=GetBuiltinReal(obj,va::YYVar_x), y=GetBuiltinReal(obj,va::YYVar_y);
    if (!(x>=0 && y>=0 && x<side*span && y<side*span)) return -1;
    const int col=int(x)/span,row=int(y)/span;
    if (centered && (x!=col*span+span/2 || y!=row*span+span/2)) return -1;
    return row*side+col;
}
bool Adjacent(const Panel& ui,int i) {
    return !ui.owned[i] && ((i%side && ui.owned[i-1]) ||
        (i%side<side-1 && ui.owned[i+1]) || (i>=side && ui.owned[i-side]) ||
        (i<count-side && ui.owned[i+side]));
}
void Refresh(CInstance* p,Panel& ui) {
    ui.players[0]=Tile(p);
    ui.players[1]=Tile(puppet::Instance(couch::kPeer));
    ui.money=Read(int(GetBuiltinReal(p,va::YYVar_id)),coins);
    for (int i=0;i<count;++i) ui.owned[i]=Check(p,hasIsland,i);
}
int Signs(CInstance* p,int target) {
    const double n=CallReal(p,"instance_number",{double(sign)});
    if (!(n>=1 && n<=count)) return -1;
    int match=-1;
    std::array<Price,count> seen{};
    for (int i=0;i<int(n);++i) {
        const int id=int(CallReal(p,"instance_find",{double(sign),double(i)}));
        auto* obj=FindInstance(id);
        if (!obj || GetBuiltinReal(obj,va::YYVar_object_index)!=sign) continue;
        const int t=Tile(obj,true);
        if (t<0) continue;
        seen[t].value=Read(id,cost);
        if (t==target) match=id;
    }
    prices=seen;
    return match;
}
std::string Amount(double n) {
    if (!(n>=0)) return "?";
    if (n>999999999.) return "999m+";
    return std::to_string(int(n));
}
} // namespace

bool Active(int owner) { return Valid(owner) && panels[owner-1].open; }
void Close(int owner) { if (Valid(owner)) panels[owner-1]={}; }
void Reset() { Close(1); Close(2); prices={}; pending=-1; pins[0]=pins[1]={}; }
int Marker(int owner) {
    if(!Valid(owner)) return -1;
    const auto& pin=pins[owner-1];
    return GetTickCount64()<pin.until ? pin.tile : -1;
}
bool ToggleMarker(int owner,int tile) {
    if(!Valid(owner) || tile<0 || tile>=count) return false;
    auto& pin=pins[owner-1];
    if(Marker(owner)==tile) pin={};
    else {
        pin={tile,GetTickCount64()+30000};
        home::Notify(owner==1?"p1 marked an island":"p2 marked an island",3-owner);
    }
    Log("couch: P%d island marker %d",owner,pin.tile);
    return pin.tile>=0;
}
void Observe(CInstance* first) { if (World(first)) Signs(first,-1); }

bool Open(CInstance* first,int owner) {
    pending=-1;
    if (!Valid(owner) || !World(first)) return false;
    Close(owner);
    if (!Check(first,canBuy)) {
        home::Notify(home::Config().dutch?"land niet beschikbaar":"land unavailable",owner);
        return false;
    }
    auto& ui=panels[owner-1];
    Refresh(first,ui);
    if (!ui.owned[24]) return false;
    ui.open=true;
    if (ui.players[owner-1]>=0) ui.tile=ui.players[owner-1];
    Log("couch: P%d land preview at %d,%d",owner,ui.tile%side,ui.tile/side);
    return true;
}

int Selection(int owner) { return Active(owner)?panels[owner-1].tile:-1; }
bool Resume(CInstance* first,int owner,int tile) {
    if(tile<0 || tile>=count || !Open(first,owner)) return false;
    panels[owner-1].tile=tile;
    return true;
}

bool Step(CInstance* first,const couch_input::Pad& pad,int owner) {
    if (!Active(owner)) return false;
    if (!World(first) || !pad.connected || (pad.pressed & XINPUT_GAMEPAD_B)) {
        Close(owner);
        return false;
    }
    auto& ui=panels[owner-1];
    if (pad.pressed & XINPUT_GAMEPAD_RIGHT_THUMB) {
        ToggleMarker(owner,ui.tile);
        return false;
    }
    if (pad.pressed & XINPUT_GAMEPAD_Y) {
        pending=-1;
        return Check(first,canBuy);
    }
    const bool a=(pad.pressed & XINPUT_GAMEPAD_A)!=0;
    if (++ui.ticks%30==0 || a) Refresh(first,ui);
    if (ui.warning) --ui.warning;
    const unsigned d=pad.down | pad.pressed;
    int dir=0;
    if (d & XINPUT_GAMEPAD_DPAD_LEFT) dir=-1;
    else if (d & XINPUT_GAMEPAD_DPAD_RIGHT) dir=1;
    else if (d & XINPUT_GAMEPAD_DPAD_UP) dir=-side;
    else if (d & XINPUT_GAMEPAD_DPAD_DOWN) dir=side;
    else if (std::abs(pad.x)>std::abs(pad.y)) dir=pad.x<-.6?-1:pad.x>.6?1:0;
    else dir=pad.y<-.6?-side:pad.y>.6?side:0;
    if (dir!=ui.direction) { ui.direction=dir; ui.repeat=0; }
    if (dir && !ui.repeat) {
        const int t=ui.tile+dir;
        if (t>=0 && t<count && (std::abs(dir)==side || t/side==ui.tile/side)) ui.tile=t;
        ui.repeat=20;
        ui.warning=0;
        return false;
    }
    if (ui.repeat) --ui.repeat;
    if (!a) return false;
    if (!Adjacent(ui,ui.tile) || !Check(first,canBuy)) { ui.warning=75; return false; }
    pending=ui.tile;
    Log("couch: P%d requested land map at %d,%d",owner,pending%side,pending/side);
    return true;
}

void FocusSign(CInstance* first) {
    const int t=pending;
    pending=-1;
    if (!World(first)) return;
    const int id=Signs(first,t);
    if (t<0 || id<0 || CallReal(first,"instance_number",{double(menu)})!=1) return;
    const int mid=int(CallReal(first,"instance_find",{double(menu),0}));
    auto* m=FindInstance(mid);
    if (!m || GetBuiltinReal(m,va::YYVar_object_index)!=menu ||
        !Check(first,canBuy) || Check(first,hasIsland,t)) return;
    // The game's initial cursor is over the central island. Its selectedLand
    // can still be noone. Never generate a confirmation button or call SpawnLand.
    const auto valid=[](double n) {
        return n>=span/2 && n<span*side && std::fmod(n-span/2,span)==0;
    };
    if (!valid(Read(mid,selectX)) || !valid(Read(mid,selectY))) return;
    RValue x=Real(span/2+span*(t%side)),y=Real(span/2+span*(t/side)),s=Real(id);
    SetVar(mid,selectX,&x);
    SetVar(mid,selectY,&y);
    SetVar(mid,selected,&s);
    Log("couch: focused land sign %d at %d,%d",id,t%side,t/side);
}

void Draw(int owner,bool bottom) {
    if (!Active(owner)) return;
    const auto& ui=panels[owner-1];
    const auto& cfg=home::Config();
    const bool nl=cfg.dutch!=0;
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
    const double x=owner==1 ? (bottom && w>1.55*h ? .109*w : 24*s) : w-456*s,y=h*(bottom?(owner==1?.25:.75):.5)-207*s;
    const int accent=home::Color(owner==1?cfg.color1:cfg.color2);
    const int gold=gui::Rgb(255,230,151),white=gui::kWhite;
    const int soft=gui::Rgb(177,197,217),red=gui::Rgb(255,154,151);
    const int land=gui::Rgb(60,147,123),edge=gui::Rgb(178,132,62),sea=gui::Rgb(36,65,95);
    auto box=[&](int dx,int dy,int width,int height,int colour) {
        gui::Fill({x+dx*s,y+dy*s,x+(dx+width)*s,y+(dy+height)*s},colour,.98);
    };
    auto text=[&](int dx,int dy,const std::string& str,double scale,int colour,int align=gui::kAlignLeft) {
        gui::Text(x+dx*s,y+dy*s,str,scale*s,colour,align);
    };
    gui::Box9(1266,5,{x,y,x+432*s,y+414*s},8,1.5*s);
    text(18,27,std::string(owner==1?"p1 ":"p2 ")+(nl?"land kopen":"buy land"),1.,accent);
    text(414,27,nl?"b terug":"b back",.8,white,gui::kAlignRight);
    box(10,49,412,36,gui::Rgb(37,34,48));
    text(18,67,nl?"munten":"coins",.8,soft);
    text(414,67,Amount(ui.money),.9,gold,gui::kAlignRight);
    for (int i=0;i<count;++i) {
        const int left=20+34*(i%side),top=102+34*(i/side);
        const int colour=ui.owned[i]?land:Adjacent(ui,i)?edge:sea;
        box(left,top,30,30,colour);
        if(i==ui.tile) {
            box(left-2,top-2,34,34,white);
            box(left+2,top+2,26,26,gui::Rgb(7,15,28));
            box(left+6,top+6,18,18,colour);
        }
        for(int n=0;n<2;++n) if(Marker(n+1)==i) {
            box(left+1+14*n,top+22,14,7,gui::Rgb(7,15,28));
            box(left+3+14*n,top+23,10,5,home::Color(n?cfg.color2:cfg.color1));
        }
        for (int n=0;n<2;++n) if (ui.players[n]==i) {
            const int pos=left+3+13*n;
            box(pos,top+9,11,12,gui::Rgb(9,24,43));
            box(pos+2,top+11,7,8,home::Color(n?cfg.color2:cfg.color1));
        }
    }
    auto key=[&](int cy,int colour,const char* label) {
        box(271,cy-7,14,14,colour);
        text(294,cy,label,.72,soft);
    };
    key(116,land,nl?"in bezit":"owned");
    key(149,edge,nl?"grens":"adjacent");
    key(182,sea,nl?"te ver":"distant");
    text(271,219,"p1",.85,home::Color(cfg.color1));
    text(344,219,"p2",.85,home::Color(cfg.color2));
    box(271,241,140,2,gui::Rgb(46,66,92));
    const bool offer=Adjacent(ui,ui.tile);
    const double price=prices[ui.tile].value;
    if (offer && price>=0) {
        text(271,270,nl?"laatste prijs":"last price",.69,soft);
        text(271,305,Amount(price),.84,ui.money>=0 && ui.money<price?red:gold);
    } else if (offer) {
        text(271,270,nl?"prijs op":"price on",.77,gold);
        text(271,301,nl?"de kaart":"full map",.77,gold);
    } else {
        const bool mine=ui.owned[ui.tile];
        text(271,287,mine?(nl?"in bezit":"owned"):(nl?"te ver":"distant"),.76,ui.warning?red:soft);
    }
    box(0,355,432,59,gui::Rgb(26,42,63));
    text(18,372,nl?"a bekijk":"a review",.82,offer?accent:ui.warning?red:soft);
    text(414,372,nl?"y hele kaart":"y full map",.8,white,gui::kAlignRight);
    text(18,398,Marker(owner)==ui.tile?"r3 clear":"r3 mark",.72,accent);
    text(414,398,nl?"kaart pauzeert beiden":"full map pauses both",.67,soft,gui::kAlignRight);
}
} // namespace coop::couch_land
