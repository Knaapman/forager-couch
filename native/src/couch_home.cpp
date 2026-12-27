#include "couch_home.h"
#include "couch_phones.h"
#ifdef COUCH_FOUR
#include "party_rules.h"
#include "couch_strip.h"
#include "couch_belt.h"
#include "couch_views.h"
#endif
#include "couch_vitals.h"
#include "couch_sample.h"
#include "couch.h"
#include "couch_party.h"
#include "couch_items.h"
#include "couch_place.h"
#include "couch_build.h"
#include "couch_craft.h"
#include "gui.h"
#include "puppet.h"
#include "log.h"
#include <algorithm>
#include <cmath>

namespace coop::home {
namespace {
constexpr auto& colors=gui::seatColors;
constexpr int navy=gui::Rgb(18,30,51), blue=gui::Rgb(37,71,96), white=gui::kWhite;
constexpr const char* names[] = {"cream","sky","rose","mint","gold","lilac"};
constexpr const char* views[]={"auto","shared","side by side","top and bottom"};
constexpr const char* levels[]={"easy","normal","hard"};
constexpr const char* outfits[]={"none","crown","halo","sparks"};
constexpr const char* paces[]={"normal","50% more effort","80% more effort"};
constexpr const char* earnings[]={"full team xp   solo unchanged","2/3 team xp   full rod harvest","5/9 team xp   full rod harvest"};
constexpr const char* together[]={"two at solo pace   twice as fast","manual work   33% faster for two","manual work   11% faster for two"};
enum SettingRow {
    Enabled,TeamPace,Camera,
#ifndef COUCH_FOUR
    Inventory,
#endif
    ColorOne,ColorTwo,Decoration,Friendly,
    Phones,Damage,Level,Hud,Controllers,Rumble,Backups,
    Preset,NormalPower,BossPower,Focus,Window,Measure
};
constexpr const char* options[]={"co-op","team xp pace","camera",
#ifndef COUCH_FOUR
    "inventory",
#endif
    "p1 colour","p2 colour","p2 decoration",
    "friendly fire","phones","p2 damage taken","p2 level","extra hud","controllers","rumble","auto backups",
    "combat preset","vs enemies","vs bosses","when","rescue time","measure play"};
constexpr int count=int(sizeof(options)/sizeof(*options));
constexpr int pages[]={0,Damage,Preset,count};
static_assert(count==Measure+1);
int Page(int row){return row<Preset?(row<Damage?0:1):2;}
const char* power[]={"100%","80%","67%","57%","50%"};
const char* hints[]={"changes melee and rescue only","minimum melee power vs enemies",
    "minimum melee power vs bosses","one shared hit within 3 sec",
    "time to revive a teammate","local log   no uploads"};
// Arm only on a fresh two-button press. A pause, switch of controller or
// interrupted hold requires both buttons up before another attempt.
struct PairingHold {
    ULONGLONG began=0,last=0;
    int slot=-1;
    unsigned focus=0;
    bool latched=false;
    bool Ready(const couch_input::Pad& pad,bool allowed,ULONGLONG now) {
        const auto buttons=pad.down & couch_input::kPhoneButtons;
        if(!pad.connected || !buttons) { *this={};return false; }
        if(!latched && buttons==couch_input::kPhoneButtons) {
            latched=true;
            if(allowed && (pad.pressed & buttons)) {
                slot=pad.slot;
                began=last=now;
                focus=couch_input::FocusEpoch();
            }
        }
        if(slot<0) return false;
        if(!allowed || pad.slot!=slot || buttons!=couch_input::kPhoneButtons ||
           now-last>500 || focus!=couch_input::FocusEpoch()) {
            slot=-1;
            return false;
        }
        last=now;
        if(now-began<3000) return false;
        slot=-1;
        return true;
    }
};
struct Panel {
    PairingHold pairing;
    bool direct=false;
    couch_input::Pad second;
    bool phonesOpen=false,testing=false,open=false,help=false,pending=false,waiting=false,connected=false;
    int row=0,swap=0,axis=0,host=-1;
    int guestTransition=0;
    bool skillRoom=false;
    struct Notice {ULONGLONG end=0; std::string text; bool important=false;} toast[seats];
    ULONGLONG hintEnd=0,welcomeEnd=0;
    ULONGLONG danger[seats]{};
} ui;
std::string Value(int index) {
    const auto& c=Config();
    switch(index){
    case Enabled:return c.enabled?"enabled":"disabled";
    case TeamPace:return paces[c.xpPace];
    case Camera:
#ifdef COUCH_FOUR
        if(party::Extended()) return couch::fixedSeats?"fixed seats":"auto   party";
#endif
        return views[c.view];
#ifndef COUCH_FOUR
    case Inventory:return c.bags?"p2 share":"shared";
#endif
    case ColorOne:return names[c.color1];
    case ColorTwo:return names[c.color2];
    case Decoration:return outfits[Data().cosmetic];
    case Friendly:return c.friendly?"on":"off";
    case Phones:return phones::Running()?"sharing   a":"a   pair";
    case Damage:return levels[c.difficulty];
    case Level:return c.progression?"shared":"personal";
    case Hud:return c.hud?"on":"off";
    case Controllers:return ui.swap?"swapped":"normal";
    case Rumble:return c.rumble?"on":"off";
    case Backups:return c.backups?"on":"off";
    case Preset:return balance::names[balance::Preset(c.combat)];
    case NormalPower:return power[c.combat.normal/25];
    case BossPower:return power[c.combat.boss/25];
    case Focus:return c.combat.together?"team hits":"two alive";
    case Window:return std::to_string(c.combat.rescue)+" sec";
    case Measure:return c.measure?"on":"off";
    default:return {};
    }
}
void Change(int d) {
    auto& c=Config();
    auto cycle=[&](int& n,int m){ n=(n+m+d)%m; };
    switch(ui.row){
    case Enabled:c.enabled^=1;break;
    case TeamPace:cycle(c.xpPace,3);break;
    case Camera:
#ifdef COUCH_FOUR
        if(party::Extended()) {couch::fixedSeats=!couch::fixedSeats;break;}
#endif
        cycle(c.view,4);break;
#ifndef COUCH_FOUR
    case Inventory:c.bags^=1;break;
#endif
    case ColorOne:cycle(c.color1,6); break;
    case ColorTwo:cycle(c.color2,6); break;
    case Decoration:cycle(Data().cosmetic,4);Dirty();break;
    case Friendly:c.friendly^=1;break;
    case Phones:if(d>0){phones::Enter();ui.phonesOpen=true;}break;
    case Damage:cycle(c.difficulty,3);break;
    case Level:{
        auto switchTrack=[&](Partner& p){
            if(c.progression){p.level=p.personalLevel;p.xp=p.personalXP;}
            else {p.personalLevel=p.level;p.personalXP=p.xp;}
        };
#ifdef COUCH_FOUR
        for(int seat=2;seat<=4;++seat) {
            switchTrack(Data(seat));
            if(seat==2 || party::Joined(seat)) Dirty(seat);
        }
#else
        switchTrack(Data());Dirty();
#endif
        c.progression^=1;break;
    }
    case Hud:c.hud^=1;break;
    case Controllers:ui.swap^=1;break;
    case Rumble:c.rumble^=1;if(c.rumble)couch_input::Vibrate(2,.5f,160);break;
    case Backups:c.backups^=1;break;
    case Preset:{
        int i=balance::Preset(c.combat);
        if(i==4) i=d>0?0:3; else cycle(i,4);
        c.combat=balance::presets[i];break;
    }
    case NormalPower:case BossPower:{
        int& extra=ui.row==BossPower?c.combat.boss:c.combat.normal;
        extra=(extra+125-d*25)%125;break;
    }
    case Focus:c.combat.together^=1;break;
    case Window:{
        constexpr int seconds[]={9,12,18};
        int i=c.combat.rescue==9?0:c.combat.rescue==12?1:2;
        cycle(i,3);c.combat.rescue=seconds[i];break;
    }
    case Measure:c.measure^=1;break;
    }
}
void Close(bool commit=true) {
    couch_input::Inspect(false);
    ui.testing=false;
    ui.phonesOpen=ui.direct=false;
    ui.open=false;
    ui.help=false;
    if(commit) Config().swap=ui.swap;
    if(!Config().enabled) Config().swap=0;
    SaveSettings();
    ui.waiting=true;
}
void SettingsPanel(double w,double h,double left=0,double top=0,bool docked=false) {
    const double s=docked?(std::min)({w/664.,h/544.,1.45}):(std::min)({w/750.,h/600.,1.45});
    const double x=left+w/2-332*s,y=top+h/2-272*s;
    auto band=[&](double v,double height,int c,double a=1.){gui::Fill({x+10*s,y+v*s,x+654*s,y+(v+height)*s},c,a);};
    auto text=[&](double dx,double dy,std::string str,int col,double size=.9,int a=gui::kAlignLeft){
        gui::Text(x+dx*s,y+dy*s,str,size*s,col,a);
    };
    auto center=[&](double v,std::string str,int color,double scale=.84){
        text(332,v,str,color,scale,gui::kAlignCenter);
    };
    gui::PersonalPanel({x,y,x+664*s,y+544*s},s);band(70,2,blue);
    if(ui.phonesOpen) { phones::Draw(x,y,s,ui.direct);return; }
    text(24,37,ui.testing?"controller test":ui.help?"player 2 controls":"couch co-op",white,1.14);
    if(ui.testing){
        text(640,37,"p2   b back",colors[1],.86,gui::kAlignRight);
#ifdef COUCH_FOUR
        if(party::Extended()) {
            for(int seat=1;seat<=4;++seat) {
                const auto& pad=seat==1?couch_input::Primary():seat==2?ui.second:couch_input::Extra(seat);
                const auto& cfg=Config();
                const auto tint=Color(party::ColorIndex(seat,cfg.color1,cfg.color2));
                const double ry=112+82*(seat-1);
                text(26,ry,"p"+std::to_string(seat),tint,.94);
                if(!pad.connected) { text(106,ry,"missing",colors[2],.79);continue; }
                for(int j=0;j<2;++j) {
                    const double cx=112+80*j;
                    const double ax=cx+(j?pad.rx:pad.x)*23,ay=ry+(j?pad.ry:pad.y)*23;
                    gui::Fill({x+(cx-28)*s,y+(ry-28)*s,x+(cx+28)*s,y+(ry+28)*s},blue);
                    gui::Fill({x+(ax-5)*s,y+(ay-5)*s,x+(ax+5)*s,y+(ay+5)*s},tint);
                }
                constexpr const char* labels[]={"up","dn","l","r","go","vw","l3","r3","lb","rb","lt","rt","a","b","x","y"};
                for(int b=0;b<16;++b)
                    text(265+49*(b%8),ry-16+32*(b/8),labels[b],(pad.down&(1u<<b))?tint:gui::Rgb(97,117,138),.78,gui::kAlignCenter);
            }
            band(411,2,blue);
            center(454,"move both sticks and press buttons",white);
            center(501,"world stays live",colors[2]);
            return;
        }
#endif
        const auto& c=Config();
        for(int i=0;i<2;++i){
            const auto& p=i?ui.second:couch_input::Primary();
            double cx=169+i*326;
            int color=Color(i?c.color2:c.color1);
            text(cx,105,i?"p2":"p1",color,1.25,gui::kAlignCenter);
            text(cx,143,p.connected?"connected":"missing",p.connected?colors[3]:colors[2],.85,gui::kAlignCenter);
            for(int j=0;j<2;++j){
                auto box=[&](double dx,double dy,double a,double b,int fill){
                    gui::Fill({x+(cx+(j?70:-70)+dx-a)*s,y+(230+dy-b)*s,
                               x+(cx+(j?70:-70)+dx+a)*s,y+(230+dy+b)*s},fill);
                };
                box(0,0,58,58,blue);box(0,0,50,1,navy);box(0,0,1,50,navy);
                box((j?p.rx:p.x)*49,(j?p.ry:p.y)*49,7,7,color);
            }
            constexpr const char* labels[]={"up","dn","l","r","go","vw","l3","r3","lb","rb","lt","rt","a","b","x","y"};
            for(int b=0;b<16;++b){
                const double bx=cx-115.5+(b%8)*33., by=330.+b/8*38;
                const bool on=(p.down&(1u<<b))!=0;
                gui::Fill({x+(bx-15)*s,y+(by-15)*s,x+(bx+15)*s,y+(by+15)*s},on?color:blue);
                text(bx,by,labels[b],on?navy:white,.69,gui::kAlignCenter);
            }
        }
        band(411,2,blue);
        center(448,"move both sticks and press buttons",white);
        center(485,c.rumble?"a tests vibration per pad":"vibration is off",colors[4]);
        center(518,"world stays live",colors[2],.79);
        return;
    }
    text(640,37,ui.help?"y settings":"y help   x test",colors[1],.74,gui::kAlignRight);
    if(ui.help){
        const char* keys[]={"start","sticks","x or rt","lb or rb","a","lt and a","b","lt+x","y","l3 or r3","lt and b","select and start","select and b"};
        const char* docs[]={"join","move and aim","swing or shoot","change tool",
            "use or hold 1.5s to revive",
            "quick crafting","tap for pack   hold to run",
            "dodge","hold 5s in pack for menu","take control or camera","regroup or hold for help","hold 3s for phones","leave"};
        for(int i=0;i<13;i++){
            text(24,90+i*28,keys[i],white,.84);
            text(640,90+i*28,docs[i],colors[1],.84,gui::kAlignRight);
        }
    } else {
        const int page=Page(ui.row);
        const int offset=pages[page],end=pages[page+1];
        const double spacing=offset?46.:(end-offset>8?36.:40.);
        for(int i=offset;i<end;++i){
            const double r=101+(i-offset)*spacing;
            bool sel=i==ui.row;
            if(sel) band(r-spacing/2+2,spacing-4,blue);
            const char* label=options[i];
#ifdef COUCH_FOUR
            if(i==Damage) label="guest damage taken";
            if(i==Level) label="guest levels";
#endif
            text(26,r,label,sel?colors[1]:white,1.);
            int color=i==ColorOne?colors[Config().color1]:i==ColorTwo?colors[Config().color2]:colors[4];
            text(638,r,Value(i),color,.96,gui::kAlignRight);
        }
        if(ui.row==TeamPace) center(425,earnings[Config().xpPace],colors[1]);
        else center(425,"lb   "+std::to_string(page+1)+" / 3   rb",colors[1]);
    }
    band(455,2,blue);
#ifdef COUCH_FOUR
    if(!ui.help && ui.row==Phones) center(485,"a   pair   or hold select + start 3s",colors[4],.82);
    else if(!ui.help && ui.row==Camera && party::Extended())
        center(485,couch::fixedSeats?"one view each   this session":"party view follows each group",colors[4],.82);
    else if(!ui.help && ui.row==Level) center(485,Config().progression?
         "shared levels and skills":"personal levels   skills stay shared",colors[4],.8);
    else
#endif
    if(!ui.help && ui.row==TeamPace) center(485,together[Config().xpPace],colors[4],.82);
    else if(!ui.help && ui.row>=Preset) {
        const auto hint=!balance::ready && ui.row!=Window?"melee, rod xp and logs unavailable":
            (ui.row==Focus && !Config().combat.together)?"while two or more are standing":hints[ui.row-Preset];
        center(485,hint,colors[4],.8);
    }
    else if(!ui.help && ui.row==Level) center(485,Config().progression?
        "team xp   one skill tree":"p2 earns extra levels   skills stay shared",colors[4],.73);
    else center(485,ui.help?"left skills   right build   up pack   down eat":"up down select   left right change",white,.75);
    if(couch::Active() && GetTickCount64()<ui.danger[1]) {
        band(502,32,gui::Rgb(163,37,56));
        center(519,"p2 hit   b to return",white,.85);
    } else center(519,ui.row==Phones?"b to save and close":"a or b to save and close",colors[1],.85);
}
void Label(double x,double y,std::string msg,int color,double s,int a){
    const double width=(std::min)(s*(Translate(msg).size()*14+28),gui::GuiWidth()*.98);
    const double l=x-(a==gui::kAlignLeft?0:a==gui::kAlignRight?width:width/2);
    gui::Fill({l,y-15*s,l+width,y+15*s},navy,.91);
    gui::Text(l+width/2,y,msg,.86*s,color,gui::kAlignCenter);
}
void Danger(int i,bool open,double w,double h,int view,double s,ULONGLONG now) {
    if(!open) { ui.danger[i]=0; return; }
    if(now>=ui.danger[i]) return;
    const double x=w*(view==3?.5:i?.75:.25);
    const double y=h*(view==3?(i?.87:.37):.68);
    gui::Fill({x-198*s,y-22*s,x+198*s,y+22*s},gui::Rgb(163,37,56),.98);
    gui::Text(x,y,std::string(i?"p2":"p1")+" hit   b to return",s*.86,white,gui::kAlignCenter);
}
void Warn(int owner,const vitals::Lane& lane,int color,double s) {
    auto& warning=decisions[owner-1];
    if(!(lane.width>0 && s>0 && warning.held>0 && warning.held<warning.limit)) return;
    vitals::DecisionMeter(lane,Translate(warning.action),owner,warning.held,warning.limit,color,s);
    warning.shownAt=GetTickCount64();
}
// A dynamic split may place either actor on the right or bottom. Keep
// identity, prompts and world alerts attached to the actor through a swap.
int DuoLane(int index) {
#ifdef COUCH_FOUR
    const auto& host=party::roster[1].pane;
    if(!party::Extended() && host.view && (host.x>0 || host.y>0)) return 1-index;
#endif
    return index;
}
// Shared by play and the settings overlay. A personal panel may yield its
// feedback lane to an active team decision, never to a passive pickup.
void Feedback(int i,double w,double h,bool stacked,bool panel,bool placing,double s,ULONGLONG now) {
    if(couch::P1Down() || Data().hp<=0) return;
    const auto& c=Config();
    const auto& warning=decisions[1-i];
    if(warning.held && couch_items::BagOpen(2-i) && gui::ContextHintsAllowed()){
        const auto lane=vitals::Feedback(w,h,stacked,DuoLane(i)+1,panel,true);
        Warn(2-i,lane,Color(i?c.color1:c.color2),s);
        return;
    }
    const auto& note=ui.toast[i];
    if(note.end<=now || note.text.empty() || !gui::ContextHintsAllowed()) return;
    if((panel || placing) && note.text.front()=='+') return;
    // The usual lower lane is occupied by A place / B cancel.
    const auto lane=vitals::Feedback(w,h,stacked,DuoLane(i)+1,panel,placing);
    const double scale=(std::min)(s,lane.width/(Translate(note.text).size()*16+28));
    Label(lane.x,lane.y,note.text,note.important?colors[4]:Color(i?c.color2:c.color1),scale,gui::kAlignCenter);
}
std::string Direction(double dx,double dy){
    if(std::hypot(dx,dy)<52) return "";
    const char* dir[]={"e","se","s","sw","w","nw","n","ne"};
    return std::string(" ")+dir[(int(std::round(std::atan2(dy,dx)*4./3.14159265))+8)%8];
}
void DuoBag(yyc::CInstance* world,bool bottom,int owner) {
#ifdef COUCH_FOUR
    // Manual duo cameras predate the adaptive panel pipeline. Retain the
    // original dock centre and leave build cursors in world coordinates.
    if(Config().personal[owner-1].compact && !couch_place::Active(owner)) {
        const double w=gui::GuiWidth(),h=gui::GuiHeight();
        const double s=(std::min)({w/1000.,h/(bottom?878.:660.),1.4});
        const double x=owner==1?(bottom && w>1.55*h?.109*w:24*s):w-456*s;
        const double cy=h*(bottom?(owner==1?.25:.75):.5);
        const double size=.8*s;
        const gui::PanelTransform map(x+216*s-(owner==1?240:760)*size,
                                      cy-330*size,size,size,owner);
        couch_items::DrawBag(world,false,owner);
        return;
    }
#endif
    couch_items::DrawBag(world,bottom,owner);
}

#ifdef COUCH_FOUR
// Keep the full menu's grid and toolbar free. Read P1's own current stats,
// including during guest control. A missing host must not inherit P2's HP.
struct Condition { double hp=0,cap=0,energy=0,limit=0; };
Condition ReadCondition(int seat) {
    Condition stats;
    auto& [hp,cap,energy,limit]=stats;
    if(seat==1) {
        if(ui.host<=0 || !yyc::FindInstance(ui.host)) return {};
        const auto stat=[](int key) {
            yyc::RValue v{};
            const double n=yyc::GetVar(ui.host,key,&v) && yyc::IsNumber(v)?yyc::ToReal(v):0.;
            yyc::Free(&v);
            return std::isfinite(n)?n:0.;
        };
        hp=stat(yyc::slot::hp);cap=stat(0x576);
        energy=stat(0x1df);limit=stat(0x1e2);
    } else {
        const auto& guest=Data(seat);
        hp=guest.hp;cap=guest.hpMax;
        energy=guest.energy;limit=guest.energyMax;
    }
    return stats;
}
void MenuVitals(int seat,double top,double s,int accent) {
    const auto [hp,cap,energy,limit]=ReadCondition(seat);
    const bool fallen=party::Down(seat);
    vitals::Hearts({14*s,top*s,78*s,(top+21)*s},fallen?0:hp,cap);
    if(!(limit>0 && std::isfinite(energy) && std::isfinite(limit))) return;
    gui::Fill({14*s,(top+24)*s,78*s,(top+31)*s},0);
    const double ratio=fallen?0:std::clamp(energy/limit,0.,1.);
    if(ratio>0) gui::Fill({15*s,(top+25)*s,(15+62*ratio)*s,(top+30)*s},accent);
}
#endif
// Vanilla owns the whole screen during placement, land purchases and
// full menus. Keep both players visible in the margin below the hearts
// without drawing a second world sprite over the selection or cursor.
void MenuPlayers(yyc::CInstance* first,double s,bool borrowed,bool native) {
    const auto& c=Config();
    const auto& p=Data();
    const int side=borrowed?1:2;
#ifndef COUCH_FOUR
    if(first && native && c.hud &&
       couch_items::SideOpen(side)) {
        // Leave the native Gear counters unobstructed. Retain the current
        // menu owner above the other player's expanded side inventory.
        using namespace couch::margin;
        gui::Box9(1266,5,{left*s,top*s,right*s,316*s},8,s);
        gui::Text(center*s,267*s,borrowed?"p2":"p1",.84*s,Color(borrowed?c.color2:c.color1),gui::kAlignCenter);
        gui::Text(center*s,293*s,"menu",.78*s,white,gui::kAlignCenter);
        couch_items::DrawSide(first,s,side);
        return;
    }
#else
    if(party::Extended()) {
        // Keep the native menu grid clear. Never invent P2 in a sparse party.
        if(!c.hud) return;
        using namespace couch::margin;
        int line=0;
        for(int seat=1;seat<=4;++seat) if(party::Joined(seat)) {
            const double y=top+compactStep*line++;
            const bool owner=seat==(borrowed?2:1);
            const auto ink=Color(party::ColorIndex(seat,c.color1,c.color2));
            gui::Fill({left*s,y*s,right*s,(y+66)*s},owner?blue:navy,.96);
            gui::Fill({left*s,y*s,(left+4)*s,(y+66)*s},ink);
            gui::Text(25*s,(y+15)*s,"p"+std::to_string(seat),.74*s,ink,gui::kAlignCenter);
            const char* status=party::Down(seat)?"down":owner?"menu":"wait";
            const double size=(std::min)(.64,2.52/Translate(status).size());
            gui::Text(59*s,(y+15)*s,status,size*s,white,gui::kAlignCenter);
            MenuVitals(seat,y+27,s,ink);
        }
        if(first && native && party::Joined(2) && !party::Fallen() && couch_items::FullScreenMenu(first))
            couch_items::DrawSide(first,s,side);
        return;
    }
#endif
    const bool driving=borrowed && !native && !couch_items::BorrowedMenu();
    using namespace couch::margin;
    const double x=left*s, width=(right-left)*s;
    auto chip=[&](int player,const std::string& caption,bool owner) {
        const double y=(top+(player-1)*step)*s;
        const int tint=Color(player==1 ? c.color1 : c.color2);
        gui::Fill({x,y,x+width,y+height*s},owner?blue:navy,.94);
        gui::Fill({x,y,x+4*s,y+height*s},tint);
        gui::Text((c.hud?29.:center)*s,y+18*s,player==1?"p1":"p2",s*.86,tint,gui::kAlignCenter);
        const double scale=(std::min)(.79,4.4/Translate(caption).size());
        gui::Text(center*s,y+(c.hud?42:50)*s,caption,scale*s,white,gui::kAlignCenter);
    };
    const char* wait="wait";
    const char* down="down";
    chip(1,couch::P1Down()?down:driving?("by p2"):borrowed?wait:"menu",!borrowed);
    std::string status=p.hp<=0?down:borrowed&&!driving?"menu":wait;
    if(first && (!borrowed || driving))
        status+=Direction(p.x-yyc::GetBuiltinReal(first,yyc::va::YYVar_x),
                          p.y-yyc::GetBuiltinReal(first,yyc::va::YYVar_y));
    chip(2,status,borrowed);
    const double base=(top+step+height)*s;
#ifdef COUCH_FOUR
    if(c.hud) {
        MenuVitals(1,top+76,s,Color(c.color1));
        MenuVitals(2,top+step+76,s,Color(c.color2));
    }
#else
    const double health=std::clamp(double(p.hp)/(std::max)(1.,double(p.hpMax)),0.,1.);
    gui::Fill({x,base,x+width,base+4*s},blue);
    if(health>0) gui::Fill({x,base,x+width*health,base+4*s},Color(c.color2));
#endif
    if(borrowed) {
        gui::Fill({x,base+8*s,x+width,base+50*s},navy,.94);
        gui::Text(center*s,base+21*s,"l3",.78*s,Color(c.color2),gui::kAlignCenter);
        gui::Text(center*s,base+42*s,"return",.71*s,white,gui::kAlignCenter);
    }
    if(c.hud) couch::MenuPortraits(first,s);
    if(first && native && c.hud && p.hp>0 && !couch::P1Down() && couch_items::FullScreenMenu(first))
        couch_items::DrawSide(first,s,borrowed?1:2);
}
// P1 can always see the toolbar. Keep P2's own tool beside that
// controller's stamina meter, even while the other player browses.
void PartnerTool(yyc::CInstance* world,const Partner& partner,double w,double h,bool lower,int accent) {
    if(partner.hp<=0 || partner.tool<=0 || w<640 || h<360) return;
    const double unit=(std::min)({1.,w/960.,h/540.});
    const double top=lower?std::floor(h/2):0.;
    const double center=w-107*unit;
    gui::Fill({center-18*unit,top+44*unit,center+18*unit,top+80*unit},navy,.94);
    gui::Fill({center-18*unit,top+78*unit,center+18*unit,top+81*unit},accent);
    couch_items::DrawIcon(world,partner.tool,center,top+61*unit,30*unit);
}
#ifdef COUCH_FOUR
int Tint(int seat) {
    const auto& c=Config();
    return Color(party::ColorIndex(seat,c.color1,c.color2));
}
// Keep each belt in its assigned camera. Read native gear once per frame.
void DrawCards(yyc::CInstance* world,double w,double h) {
    auto* player=yyc::FindInstance(ui.host);
    if(!player) return;
    const auto gear=couch_tools::Read(player,true);
    const double s=strip::row.unit;
    const auto corners=vitals::CardCorners();
    // Read counts only for a belt with a stackable entry. A cached label
    // must never be used to approve a purchase or consume an item.
    static std::map<int,int> counts;
    static int host=-1;
    static ULONGLONG sample=0;
    const auto now=GetTickCount64();
    const auto stacked=[](int item) {
        for(const auto& tool:couch_tools::tools) if(item==tool.id) return false;
        return item>=0;
    };
    if(host!=ui.host || sample+180<=now) {
        sample=now;host=ui.host;counts.clear();
        if(belt::CustomPins() || std::any_of(gear.bar.begin(),gear.bar.end(),stacked))
            couch_items::Backpack(player,counts);
    }
    for(int seat=1;seat<=4;++seat) if(party::Joined(seat)) {
        const int corner=corners[seat];
        const double x=corner%2?6*s:w-166*s,y=corner<=2?5*s:h-76*s;
        const int accent=Tint(seat);
        auto band=[&](double l,double t,double r,double b,int c,double opacity=1.) {
            gui::Fill({x+l*s,y+t*s,x+r*s,y+b*s},c,opacity);
        };
        auto text=[&](double cx,double cy,const std::string& str,double scale,int ink){
            gui::Text(x+cx*s,y+cy*s,str,scale*s,ink,gui::kAlignCenter);
        };
        band(0,0,160,70,navy,.95);
        band(0,0,4,70,accent);
        const bool personal=seat>1 && !Config().progression;
        text(24,personal?10:16,"p"+std::to_string(seat),.9,accent);
        if(personal) text(24,23,"lv"+std::to_string(Data(seat).level),.48,white);
        const bool extended=party::Extended();
        if(extended?party::Down(seat):seat==1?couch::P1Down():couch::P2Down()) {
            const auto aid=extended?couch::RescueMeter{}:couch::RescueState();
            const int seconds=extended?party::Seconds(seat):aid.seconds;
            text(99,16,"down "+std::to_string(seconds)+"s",.80,colors[2]);
            text(82,40,"hold a nearby",.66,white);
            band(10,56,154,63,blue);
            const int help=extended?party::HelpPercent(seat):int(100*std::clamp(aid.assisted,0.,1.));
            if(help>0) band(10,56,10+1.44*help,63,colors[3]);
            continue;
        }
        const auto [hp,cap,energy,limit]=ReadCondition(seat);
        vitals::Hearts({x+43*s,y+2*s,x+153*s,y+27*s},hp,cap);
        const double fill=limit>0 && std::isfinite(limit) && std::isfinite(energy)?
            std::clamp(energy/limit,0.,1.):0.;
        band(10,29,154,39,white);band(11,30,153,38,0);
        if(fill>0) {
            band(13,31,13+138*fill,34,accent);
            band(13,34,13+138*fill,37,accent-((accent&0xfcfcfc)>>2));
        }
        const auto belt=belt::Select(gear,seat,seat==1?0:Data(seat).tool,&counts);
        for(int i=0;i<belt.count;++i) {
            const double mid=82+29*(i-(belt.count-1)*.5);
            const bool focus=i==belt.current;
            if(focus) band(mid-13,42,mid+13,68,accent);
            band(mid-11,44,mid+11,66,focus?blue:0,focus?1.:.48);
            couch_items::DrawIcon(world,belt.item[i],x+mid*s,y+55*s,(focus?21:18)*s);
            if(!stacked(belt.item[i])) continue;
            const auto amount=counts.find(belt.item[i]);
            if(amount==counts.end()) continue;
            const auto label=amount->second>99?std::string("99+"):std::to_string(amount->second);
            const double size=label.size()>2?.44:.56;
            gui::Text(x+(mid+11)*s,y+61*s,label,size*s,white,gui::kAlignRight);
        }
    }
}
// Keep each player's vitals in a stable corner when cameras move or
// a neighbouring controller leaves. The entire centre is Forager's XP bar.
void GuestMeter(yyc::CInstance* world,int seat,double width,double height,double unit) {
    const auto& p=Data(seat);
    const auto accent=Tint(seat);
    const auto corner=vitals::GuestCorner(seat,width,height);
    const double x=corner.x1,s=unit,y=corner.y1-5*s;
    auto band=[&](double l,double t,double r,double b,int c,double alpha=1.) {
        gui::Fill({x+l*s,y+t*s,x+r*s,y+b*s},c,alpha);
    };
    band(0,5,136,54,navy,.9);
    band(0,5,3,54,accent);
    const auto id="p"+std::to_string(seat);
    gui::Text(x+20*s,y+16*s,id,.82*s,accent,gui::kAlignCenter);
    if(party::Down(seat)) {
        const auto text="down "+std::to_string(party::Seconds(seat))+"s";
        gui::Text(x+84*s,y+16*s,text,.77*s,colors[2],gui::kAlignCenter);
        gui::Text(x+69*s,y+35*s,"hold a nearby",.61*s,white,gui::kAlignCenter);
        band(8,46,131,51,blue);
        const int percent=party::HelpPercent(seat);
        if(percent>0) band(8,46,8+1.23*percent,51,colors[3]);
        return;
    }
    vitals::Hearts({x+38*s,y+6*s,x+130*s,y+27*s},p.hp,p.hpMax);
    if(p.tool>0) couch_items::DrawIcon(world,p.tool,x+20*s,y+38*s,23*s);
    const auto fill=std::isfinite(p.energy) && p.energyMax>0?std::clamp(p.energy/p.energyMax,0.f,1.f):0.f;
    band(37,28,130,38,white);band(38,29,129,37,0);
    if(fill>0) {
        // Respect the original duo energy colours. For extra seats darken
        // each channel independently to keep the bar's two-tone shading.
        const int shade=accent-((accent&0xfcfcfc)>>2);
        band(40,30,40+87*fill,33,seat>2?accent:gui::Rgb(196,223,157));
        band(40,33,40+87*fill,36,seat>2?shade:gui::Rgb(126,196,118));
    }
    const char* tool=couch::ToolName();
    const auto text=Config().progression?std::string(tool?tool:""):
        "lv "+std::to_string(p.level)+"  "+std::to_string(p.xp)+"/"+std::to_string(p.level*10);
    if(!text.empty()) gui::Text(x+84*s,y+46*s,text,(std::min)(.59,90./(Translate(text).size()*16))*s,
                                accent,gui::kAlignCenter);
}
bool DrawMenuHold(unsigned visible,vitals::Lane lane,double scale) {
    if(!gui::ContextHintsAllowed()) return false;
    const int first=(visible&1)?couch_input::MenuProgress(1):0;
    const int second=(visible&2)?couch_input::MenuProgress(2):0;
    const int held=(std::max)(first,second);
    if(!held) return false;
    const int owner=second>first?2:1;
    const auto label="opening menu "+std::to_string((119-held)/20)+"s";
    vitals::DecisionMeter(lane,label,owner,held,100,Tint(owner),scale);
    return true;
}
vitals::Lane LegacyMenuHoldLane(double w,double h,int view,bool hostPanel,double scale) {
    if(view==3 && hostPanel) return vitals::Feedback(w,h,true,1,true,true);
    return {w*.5,35+19*scale,w*.62};
}
void PartyDraw(yyc::CInstance* world,double w,double h,ULONGLONG now) {
    if(!(w>=320 && h>=180)) return;
    const auto& config=Config();
    const bool showHints=gui::ContextHintsAllowed();
    const double u=(std::min)({w/1120.,h/650.,1.45});
    const double meter=(std::min)({w/1260.,h/620.,1.12});
    int warnings=0;
    for(int seat=1;seat<=4;++seat) if(party::Joined(seat) && decisions[seat-1].held) ++warnings;
    const bool down=party::Fallen()!=0,vote=party::Voting();
    const bool warn=showHints && !down && !vote && warnings>0;
    const int travel=showHints && !warn && !down && !vote?couch_items::TravelProgress():0;
    const bool duo=!party::Extended();
    const bool cards=strip::Compact();
    const double row=cards?35+19*u:vitals::WarningRow(w,h);
    const double badge=(std::min)({1.,w/960.,h/540.});
    // Native stamina and the active buff occupy the upper-left corner.
    // The guest meters end above this strip. Only the duo's mirrored
    // tags also reach the strip from the right.
    const double leftGuard=cards?173*meter:(std::max)(166*badge,(std::min)(114.,w*.19)+46*badge);
    const double rightGuard=cards || duo?leftGuard:6*u;
    const double strip=w-leftGuard-rightGuard;
    const double teamX=leftGuard+strip*.5;
    unsigned panels=0,painted=0;
    for(int s=1;s<=4;++s) if(party::Joined(s)) party::As(s,[&]{
        const int lane=party::Lane(s);
        if(!couch_place::Active(lane) && (couch_items::BagOpen(lane) || (s==2 && ui.open)))
            panels|=party::Bit(s);
    });
    const auto& firstPane=party::roster[1].pane;
    if(cards) DrawCards(world,w,h);
    else if(duo) {
        const auto& p=Data(2);
        // Keep the native P1 hearts and P2's mirrored meter clear of
        // either dock, even if P2 is the upper or left-hand camera.
        vitals::Draw(w,h,false,p.hp,p.hpMax,p.energy,p.energyMax,
                     config.hud,Tint(1),Tint(2),couch::P1Down());
        if(config.hud && !(panels&2u)) PartnerTool(world,p,w,h,false,Tint(2));
    } else if(config.hud) {
        if(party::Down(1)) gui::SpritePart(1269,1,0,0,36,36,6*meter,6*meter,meter,meter);
        vitals::Badge(139*meter,54*meter,"p1",meter,Tint(1));
    }
    for(int seat=1;seat<=4;++seat) {
        if(!party::Joined(seat)) continue;
        party::Scope scope(seat);
        const int lane=party::Lane(seat);
        const auto& pane=party::roster[seat].pane;
        const auto* plan=vitals::CurrentPanels(seat,w,h);
        vitals::PanelPlan fallback;
        // A resize or a missing camera can leave the HUD without an
        // assignment. Rebuild geometry only for the actual shared pane.
        if(!plan || (panels&plan->members)!=plan->panels) {
            unsigned members=0;
            for(int i=1;i<=4;++i) if(party::Joined(i) && pane.view==party::roster[i].pane.view)
                members|=party::Bit(i);
            fallback=vitals::PlanPanels({pane.x,pane.y,pane.w,pane.h},w,h,members,panels);
            plan=&fallback;
        }
        vitals::PanelPlan reading;
        if(cards && plan->panels) {
            reading=vitals::ReadingPlan(*plan,{pane.x,pane.y,pane.w,pane.h});
            plan=&reading;
        }
        const auto area=vitals::FeedbackArea(*plan,seat);
        const auto& panel=plan->panel[seat];
        const double width=area.x2-area.x1,height=area.y2-area.y1;
        const bool placing=couch_place::Active(lane),settings=seat==2 && ui.open;
        const bool open=!placing && (settings || couch_items::BagOpen(lane));
        const int color=Tint(seat);
        const auto name="p"+std::to_string(seat);
        if(!cards && !duo && seat>1 && config.hud) GuestMeter(world,seat,w,h,meter);
        if(!open) ui.danger[seat-1]=0;
        const bool hit=open && now<ui.danger[seat-1];
        const double top=area.y1;
        const double edge=area.y2;
        const double center=(area.x1+area.x2)*.5;
        auto message=[&](const std::string& text,int tint,double y) {
            const double s=(std::min)({u*.83,(width-8*u)/(Translate(text).size()*16+28),height/70.});
            if(s>0) Label(center,y,text,tint,s,gui::kAlignCenter);
        };
        if(placing) couch_place::Draw(seat,false);
        else if(open && panel.scale>0) {
            const auto& b=panel.box;
            if(settings) {
                // Use the entire assigned dock, with square font pixels.
                // Keep both stick diagnostics circular in the test screen.
                const double cols=(b.x2-b.x1)/664.,rows=(b.y2-b.y1)/544.;
                const double across=(ui.testing || ui.phonesOpen)?(std::min)(cols,rows):(std::min)(cols,rows*1.35);
                const double tall=(ui.testing || ui.phonesOpen)?across:(std::min)(rows,across*1.22);
                const gui::PanelTransform map((b.x1+b.x2)*.5-332*across,
                    (b.y1+b.y2)*.5-272*tall,tall,across,seat);
                SettingsPanel(664,544,0,0,true);
            }
            else {
                // Shrink around this dock's centre, keeping the camera,
                // other docks and the full-card visibility check stable.
                const double size=config.personal[seat-1].compact?.8:1.;
                const double x=panel.x+(1.-size)*((b.x1+b.x2)*.5-panel.x);
                const double y=panel.y+(1.-size)*((b.y1+b.y2)*.5-panel.y);
                const gui::PanelTransform map(x,y,panel.scale*size,panel.columns*size,seat);
                couch_items::DrawBag(world,false,lane);
                // The opening animation can render a card outside the
                // viewport. Keep drawing it, but never renew a shared
                // spend or summon until the whole choice is visible.
                if(b.x1>=pane.x*w-.01 && b.x2<=(pane.x+pane.w)*w+.01 &&
                   b.y1>=pane.y*h-.01 && b.y2<=(pane.y+pane.h)*h+.01)
                    painted|=party::Bit(seat);
            }
            if(hit && !settings) message(name+" hit",colors[2],edge-15*u);
        }
        // Player cards carry the identifiers. Only the fallback HUD needs
        // extra labels in the field when the party splits.
        if(showHints && config.hud && !open && !placing && !(duo && warn) &&
           !cards &&
           (firstPane.w<1 || firstPane.h<1 || pane.w<1 || pane.h<1) &&
           top+35*u<edge && width>=52*u)
            vitals::Badge(area.x1+26*u,top+14*u,name.c_str(),u,color);
        if(!showHints || down || vote || party::Down(seat) || placing) continue;
        // Travel has a single party-wide lane above every panel. P1 can
        // still hold at a shrine while a companion browses their backpack.
        if(travel && seat>1 && (!duo || !open || !(panels&1))) {
            const auto confirm=couch_items::Confirmation();
            if(!confirm.empty()) {
                const double size=(std::min)(u,strip/(16*Translate(confirm).size()+28));
                Label(teamX,row,confirm,colors[4],size,gui::kAlignCenter);
                const double radius=92*size;
                gui::Fill({teamX-radius,row+16*size,teamX-radius+2*radius*travel/60.,row+20*size},colors[4]);
            }
            continue;
        }
        // Acknowledge only a confirmation for which a visible lane exists.
        if(!open && seat>1 && !warnings && width>8*u && height>=40*u) {
            const auto confirm=couch_items::Confirmation();
            if(!confirm.empty()) {
                message(gui::SeatText(confirm,seat),colors[4],edge-18*u);
                continue;
            }
        }
        const auto& note=ui.toast[seat-1];
        if(!hit && note.end>now && !note.text.empty() && (!open || note.text.front()!='+')) {
            message(note.text,note.important?colors[4]:color,edge-19*u);
            continue;
        }
        if(!config.hud || open) continue;
        const unsigned turn=unsigned(now/3000);
        auto status=couch_build::Progress(lane,turn);
        const auto recipe=couch_craft::Progress(lane,turn);
        if(status.empty()) status=recipe;
        else if(!recipe.empty()) status=turn%2?couch_craft::Progress(lane,turn/2):couch_build::Progress(lane,turn/2);
        if(seat>1) {
            const auto hint=couch_items::Prompt();
            if(hint.find("thaw")!=std::string::npos) status=hint;
        }
        if(!status.empty()) message(gui::SeatText(status,seat),color,edge-19*u);
    }
    if(!showHints) return;
    // The full menu pauses everybody. Keep the countdown in the reserved
    // team strip, out of the selected card and below the XP meter.
    if(!warn && !vote && !down && !travel && DrawMenuHold(painted,{teamX,row,strip-10*u},u)) return;
    if(warn) {
        int position=0;
        const double slot=strip/warnings;
        for(int seat=1;seat<=4;++seat) if(party::Joined(seat) && decisions[seat-1].held) {
            if(painted&party::Bit(seat)) {
                vitals::Lane lane{leftGuard+slot*(position+.5),row,slot-12*u};
                if(duo && !cards) {
                    // In a duo the partner sees the spend warning. Keep
                    // that lane on their side through camera crossings.
                    const int observer=3-seat;
                    const auto& p=party::roster[observer].pane;
                    if(p.y>.25) {
                        const auto* plan=vitals::CurrentPanels(observer,w,h);
                        if(!plan) continue;
                        const auto& a=plan->free;
                        lane={(a.x1+a.x2)*.5,a.y1+17*u,a.x2-a.x1-10*u};
                    } else {
                        const bool half=p.w<.99 || p.h>.99;
                        const double x=half?(p.w<.99?p.x:(observer-1)*.5):0.;
                        const double l=(std::max)(w*x+5*u,leftGuard),r=(std::min)(w*(x+(half?.5:1.))-5*u,w-rightGuard);
                        lane={(l+r)*.5,row,r-l};
                    }
                }
                Warn(seat,lane,Tint(seat),u);
            }
            ++position;
        }
        return;
    }
    std::string text;
    if(down) {
        for(int seat=1;seat<=4;++seat) if(party::Down(seat)) {
            text+="p"+std::to_string(seat)+" down "+std::to_string(party::Seconds(seat))+"s";
            const int help=party::HelpPercent(seat);
            if(help) text+=" "+std::to_string(help)+"%";
            text+="   ";
        }
        text+="hold a nearby to revive";
    } else if(vote) {
        const int caller=party::Caller();
        text="boss   p"+std::to_string(caller)+" hold a";
        if(!party::Gathered(caller)) text+=" near p1";
        text+="   ";
        for(int seat=1;seat<=4;++seat) if(seat!=caller && party::Joined(seat))
            text+="p"+std::to_string(seat)+(!party::Gathered(seat)?" near p1":party::Approved(seat)?" ok":" tap a")+"   ";
        text+="b cancel";
    } else if(!couch_input::Primary().connected) text="p1 disconnected";
    if(!text.empty()) Label(teamX,row,text,colors[4],
                           (std::min)(u,strip/(16*Translate(text).size()+28)),gui::kAlignCenter);
    // The full-party vote replaces the initial warning for the final
    // held step. Only that caller's still-visible boss card may renew it.
    if(vote && !down && party::Joined(party::Caller())) {
        const int caller=party::Caller();
        party::Scope scope(caller);
        auto& d=decisions[caller-1];
        if(d.action=="summoning boss" && d.held==d.limit-1 && (painted&party::Bit(caller)))
            d.shownAt=GetTickCount64();
    }
}
#endif
}
int Color(int i){
#ifdef COUCH_FOUR
    if(const auto* local=gui::PanelTransform::current) {
        if(local->seat>2 && i==Config().color2)
            i=party::ColorIndex(local->seat,Config().color1,Config().color2);
    }
#endif
    return gui::SeatColor(i);
}
void Alert(int player){
    const auto seat=OwnerSeat(player);
    if(seat>=1 && seat<=seats) ui.danger[seat-1]=GetTickCount64()+1650;
}
void Joined(){
    CancelDecision(1);CancelDecision(2);
    const auto seat=OwnerSeat(2);
    ui.danger[0]=ui.danger[seat-1]=0;
    ui.welcomeEnd=0;
    for(int i:{0,seat-1}) if(!ui.toast[i].important) ui.toast[i]={};
    couch_input::Vibrate(seat,.35f,100);
}
void Notify(const std::string& msg,int player){
    const int seat=OwnerSeat(player);
    if(seat<1 || seat>seats) return;
    auto& note=ui.toast[seat-1];
    const auto now=GetTickCount64();
    const bool important=msg.find("failed")!=std::string::npos ||
        msg.find("profile")!=std::string::npos || msg.find("check ")!=std::string::npos;
    if(note.end>now && !important && (note.important ||
       (msg.size() && msg[0]=='+' && !note.text.empty() && note.text[0]!='+'))) return;
#ifdef COUCH_FOUR
    note={now+(important?6000u:1850u),gui::SeatText(msg,seat),important};
#else
    note={now+(important?6000u:1850u),msg,important};
#endif
}
bool SettingsOpen(){return ui.open;}
bool Testing(){return ui.open && ui.testing;}
void ResetPanel(){
    // Balance, HUD and other options take effect while browsing. Persist
    // them on interruption too, without confirming a pending seat swap.
    if(ui.open) Close(false);
    else couch_input::Inspect(false);
    ui={};ClearGlyphs();nativeOverlayHidden=false;
    for(auto& d:decisions) d={};
    for(auto& d:previousDecisions) d={};
}
bool Handle(yyc::CInstance* first,const couch_input::Pad& pad) {
    // Both panel steps publish their live decisions after Handle. Renew
    // each warning from the actual hold, never a timer or pickup toast.
    BeginDecisionFrame();
    if(ui.open || (pad.pressed & XINPUT_GAMEPAD_BACK)) couch_items::CancelOffer();
    ui.host=int(yyc::GetBuiltinReal(first,yyc::va::YYVar_id));
    if(pad.connected && !ui.connected) ui.hintEnd=GetTickCount64()+6500;
    ui.connected=pad.connected;
    ui.second=pad;
    if(!pad.connected){
        ui.pairing={};
        if(ui.open) Close(false);
        ui.pending=ui.waiting=false;
        return false;
    }
    if(ui.open && couch_items::NativeUI(first)) Close(false);
    const bool eligible=(pad.down & couch_input::kPhoneButtons)==couch_input::kPhoneButtons &&
        !ui.open && !ui.waiting && Config().enabled && couch::Active() &&
        !couch_input::SharedMenu() && !couch_items::NativeUI(first);
    const bool release=ui.pairing.latched;
    if(ui.pairing.Ready(pad,eligible,GetTickCount64())) {
        couch_items::CloseBag();
        ui.swap=Config().swap;ui.open=true;ui.axis=0;
        ui.phonesOpen=ui.direct=true;
        phones::Enter(true);
        couch_input::Vibrate(2,.35f,100);
    }
    if(release || ui.pairing.latched) {
        ui.pending=false;
        return true;
    }
    if(ui.waiting){ui.waiting=pad.down || std::hypot(pad.x,pad.y)>.45;return ui.waiting;}
    if(pad.pressed&XINPUT_GAMEPAD_BACK) ui.pending=true;
    if(((pad.down|pad.pressed)&XINPUT_GAMEPAD_START) || couch_input::LeavePressed(pad)) ui.pending=false;
    const bool recoveryStart=!ui.open && !Config().enabled &&
        (pad.pressed&XINPUT_GAMEPAD_START) && pad.down==XINPUT_GAMEPAD_START;
    if((pad.released&XINPUT_GAMEPAD_BACK && ui.pending) || recoveryStart){
        ui.pending=false;
        if(ui.open) Close();
        else if(!couch_input::SharedMenu() && !couch_items::NativeUI(first)) {
            couch_items::CloseBag();
            ui.swap=Config().swap;ui.open=true;ui.axis=0;
            if(recoveryStart) ui.row=Enabled;
            Log("couch: settings opened");
        }
        return true;
    }
    if(!ui.open) return false;
    if(ui.phonesOpen) {
        ui.phonesOpen=phones::Handle(pad);
        if(!ui.phonesOpen) {
            ui.axis=0;
            if(ui.direct) Close();
        }
        return true;
    }
    if(!ui.testing && !ui.help && ui.row==Phones && pad.pressed==XINPUT_GAMEPAD_A) {
        phones::Enter();ui.phonesOpen=true;return true;
    }
    if(ui.testing) {
        if(pad.pressed & XINPUT_GAMEPAD_B){ ui.testing=false; couch_input::Inspect(false); return true; }
        if(pad.pressed & XINPUT_GAMEPAD_A) couch_input::Vibrate(2,.55f,230);
        if(couch_input::Primary().pressed & XINPUT_GAMEPAD_A) couch_input::Vibrate(1,.55f,230);
#ifdef COUCH_FOUR
        for(int s=3;s<=4;++s) if(party::Joined(s) && (couch_input::Extra(s).pressed&XINPUT_GAMEPAD_A))
            couch_input::Vibrate(s,.55f,230);
#endif
        return true;
    }
    if(pad.pressed & XINPUT_GAMEPAD_X){ui.testing=true; couch_input::Inspect(true);return true;}
    if(pad.pressed&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B)){Close();return true;}
    if(pad.pressed&XINPUT_GAMEPAD_Y) ui.help=!ui.help;
    if(ui.help) return true;
    unsigned press=pad.pressed;
    const int axis=pad.y<-.6?1:pad.y>.6?2:pad.x<-.6?4:pad.x>.6?8:0;
    if(axis!=ui.axis) press|=axis;
    ui.axis=axis;
    if(press&(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER)) {
        const int from=Page(ui.row),to=(from+((press&XINPUT_GAMEPAD_RIGHT_SHOULDER)?1:2))%3;
        ui.row=(std::min)(pages[to+1]-1,pages[to]+ui.row-pages[from]);
    }
    if(press&XINPUT_GAMEPAD_DPAD_UP) ui.row=(ui.row+count-1)%count;
    if(press&XINPUT_GAMEPAD_DPAD_DOWN) ui.row=(ui.row+1)%count;
    if(press&XINPUT_GAMEPAD_DPAD_LEFT) Change(-1);
    if(press&XINPUT_GAMEPAD_DPAD_RIGHT) Change(1);
    return true;
}
void Draw(yyc::CInstance* world,int view,int player) {
    // A knockdown closes the settings panel and clears its cached ID.
    // The camera still has P1 while rescue, combat or a vote owns input.
    if(player>0 && couch::Active()) ui.host=player;
    for(auto& d:decisions) d.shownAt=0;
    if(couch::NativeDeathActive()) return;
    if(!couch::Active() && !ui.connected && !ui.open && GetTickCount64()>=ui.toast[1].end) return;
    const double w=gui::GuiWidth(),h=gui::GuiHeight();
    if(!(w>=1 && h>=1 && std::isfinite(w) && std::isfinite(h))) return;
    const auto& c=Config();
    // The skill room suspends objPlayer.Step. WorldControl still draws.
    // Release private backpack bindings here or B cannot exit the tree.
    // Keep ownership across the fade between Gear and the grid.
    const int room=int(yyc::GetBuiltinReal(world,yyc::va::YYVar_room));
    if(room==9) {
        if(couch::Active()) {
            couch_input::Personal(false,false);
            if(!ui.skillRoom) {
                ui.skillRoom=true;
                const bool guest=ui.guestTransition>0;
                couch_input::SetSharedMenu(guest);
                Log("couch: special room %d controls P%d",room,couch_input::SharedMenu()?2:1);
            }
            if(c.hud) {
                const bool guest=couch_input::SharedMenu();
                gui::Text(28,30,guest?"p2":"p1",.9,Color(guest?c.color2:c.color1),gui::kAlignCenter);
            }
        }
        return;
    }
    if(ui.skillRoom) {
        if(couch_input::SharedMenu()) couch_input::SetSharedMenu(false);
        ui.skillRoom=false;
        ui.guestTransition=0;
    }
    const double s=(std::min)({w/1120.,h/650.,1.45});
    const auto now=GetTickCount64();
    if(ui.pairing.slot>=0 && now-ui.pairing.last<=100 && now-ui.pairing.began<3000) {
        const int seconds=3-int((now-ui.pairing.began)/1000);
        Label(w/2,h*.75,"p2   hold for phones   "+std::to_string(seconds),Color(c.color2),s,gui::kAlignCenter);
    }
#ifdef COUCH_FOUR
    const bool privateDuo=!party::Extended() && party::Joined(2) &&
        vitals::CurrentPanels(1,w,h) && vitals::CurrentPanels(2,w,h) &&
        (ui.open || couch_items::BagOpen(1) || couch_items::BagOpen(2)) &&
        !couch::P1Down() && Data().hp>0;
    const bool partyHud=couch::Active() && (party::Extended() || privateDuo);
    if(ui.open && partyHud) {
        PartyDraw(world,w,h,now);
        return;
    }
#endif
    if(ui.open) {
        if(!couch::Active() || ui.testing) SettingsPanel(w,h);
        else {
            const auto& p=Data();
#ifdef COUCH_FOUR
            if(strip::Compact()) DrawCards(world,w,h);
            else
#endif
            vitals::Draw(w,h,view==3,p.hp,p.hpMax,p.energy,p.energyMax,
                         c.hud,Color(c.color1),Color(c.color2),false);
            const bool left=couch_items::BagOpen(1),placing=left && couch_place::Active(1);
            if(left) DuoBag(world,view==3,1);
            Feedback(0,w,h,view==3,left && !placing,placing,s,now);
            Danger(0,left,w,h,view,s,now);
            const double x=view==3?0:w/2, y=view==3?h/2:0;
            const auto& warning=decisions[0];
            // P1 can continue browsing, learning and spending while P2
            // adjusts settings. Reserve the strip above P2's panel, clear
            // of their hearts. Leave the settings rows stationary on hold.
            // The native XP bar spans the center of the top edge.
            // Keep the entire warning below it, even at 4:3.
            const double safeTop=view==3?y:y+64*s;
            const double strip=40*s;
            SettingsPanel(w-x,h-safeTop-strip,x,safeTop+strip);
            if(left && warning.held && gui::ContextHintsAllowed() && !couch::P1Down() && p.hp>0) {
                const double available=w-x-12*s-190*(std::min)({1.,w/960.,h/540.});
                const vitals::Lane lane{x+12*s+available/2,safeTop+strip/2,available};
                Warn(1,lane,Color(c.color1),s);
            }
#ifdef COUCH_FOUR
            else if(left && !placing && !couch::P1Down() && p.hp>0)
                DrawMenuHold(1,LegacyMenuHoldLane(w,h,view,true,s),s);
#endif
        }
        return;
    }
    if(!couch::Active()) {
        auto first=yyc::FindInstance(ui.host);
        if(ui.toast[1].end>now) Label(w/2,h*.75,ui.toast[1].text,Color(c.color2),s,gui::kAlignCenter);
        else if(ui.connected && ui.hintEnd>now && first && !couch_items::NativeUI(first))
            Label(w/2,h*.75,c.enabled?"p2   start to join":"p2   start opens co-op settings",Color(c.color2),s,gui::kAlignCenter);
        return;
    }
    const bool borrowed=couch_input::SharedMenu();
    auto* host=yyc::FindInstance(ui.host);
    // objPurchaseLand signs exist only on the Buy Land tab (land.cpp).
    const bool native=(host && couch_items::NativeUI(host)) ||
        (yyc::GetBuiltinReal(world,yyc::va::YYVar_room)==yyc::kRoomGame &&
         yyc::CallReal(world,"instance_exists",{229.})!=0);
    const auto& partner=Data();
    if(ui.guestTransition>0) --ui.guestTransition;
    if(borrowed && native) ui.guestTransition=150;
    else if(native) ui.guestTransition=0;
    if(borrowed || native) {
        MenuPlayers(host,(std::min)({w/1280.,h/720.,1.45}),borrowed,native);
        // A meal is paid by the player who controls Items. Leave the
        // native buttons and inventory grid clear, even on a narrow TV.
        const auto& note=ui.toast[borrowed?1:0];
        if(native && note.end>now && !note.text.empty()) {
            using namespace couch::margin;
            const double scale=(std::min)({w/1280.,h/720.,1.45});
            const int tint=note.important?colors[4]:Color(borrowed?c.color2:c.color1);
            std::string words=Translate(note.text);
            // Up to four lines in the empty strip above the owner badge.
            if(words.size()<=29) {
                gui::Fill({left*scale,131*scale,right*scale,235*scale},navy,.94);
                for(int line=0;line<4 && !words.empty();++line) {
                    auto end=words.size()>7 && line<3 ? words.rfind(' ',7):std::string::npos;
                    if(end==std::string::npos && line<3) end=words.find(' ',7);
                    const auto row=words.substr(0,end);
                    gui::Text(center*scale,(148+line*23)*scale,row,
                         scale*(std::min)(.72,4.4/(std::max)(1.,double(row.size()))),tint,gui::kAlignCenter);
                    if(end==std::string::npos) break;
                    words.erase(0,end+1);
                }
            }
        }
        return;
    }
#ifdef COUCH_FOUR
    if(partyHud) {
        PartyDraw(world,w,h,now);
        return;
    }
#endif
    const bool left=couch_items::BagOpen(1), right=couch_items::BagOpen(2);
    const bool placing[]={left && couch_place::Active(1),right && couch_place::Active(2)};
    const bool panel[]={left && !placing[0],right && !placing[1]};
    const bool reversed=view>1 && DuoLane(0)==1;
    const bool lowerGuest=view==3 && !reversed;
#ifdef COUCH_FOUR
    const bool lowerMeter=lowerGuest && !vitals::CurrentPanels(2,w,h);
    const bool cards=strip::Compact();
    if(cards) DrawCards(world,w,h);
#else
    const bool lowerMeter=lowerGuest;
    constexpr bool cards=false;
#endif
    if(!cards) vitals::Draw(w,h,lowerMeter && !panel[1],partner.hp,partner.hpMax,partner.energy,
                 partner.energyMax,c.hud,Color(c.color1),Color(c.color2),couch::P1Down());
    if(reversed && c.hud && gui::ContextHintsAllowed() && !couch::P1Down() && partner.hp>0) {
        // The native hearts stay at the top left. Mark each scene at its
        // inside edge so a controller changing sides stays easy to find.
        if(view==2) {
            vitals::Badge(w*.5-29*s,h*.19,"p2",s,Color(c.color2));
            vitals::Badge(w*.5+29*s,h*.19,"p1",s,Color(c.color1));
        } else {
            vitals::Badge(29*s,h*.5-20*s,"p2",s,Color(c.color2));
            vitals::Badge(29*s,h*.5+20*s,"p1",s,Color(c.color1));
        }
    }
    if(!cards && c.hud && !panel[1]) PartnerTool(world,partner,w,h,lowerMeter,Color(c.color2));
    const int travel=couch_items::TravelProgress();
    if(c.hud && !travel && !couch::P1Down() && partner.hp>0 && !(view==3 && panel[0]) &&
       yyc::GetBuiltinReal(world,yyc::va::YYVar_room)==yyc::kRoomGame) {
        yyc::RValue points{};
        const bool unspent=!host || !yyc::GetVar(ui.host,0x7BD,&points) ||
            !yyc::IsNumber(points) || yyc::ToReal(points)!=0;
        yyc::Free(&points);
        vitals::Progress(w,h,!c.progression,partner.level,partner.xp,Color(c.color1),Color(c.color2),unspent);
    }
    if(c.hud && !travel && gui::ContextHintsAllowed() && !couch::P1Down() && Data().hp>0) for(int i=0;i<2;++i) {
        if((i?right:left) || decisions[1-i].held) continue;
        // Advance each list exactly once per visible turn. Independent
        // clocks can skip a deficit permanently when two goals rotate.
        const auto turn=unsigned(now/3000);
        auto status=couch_build::Progress(i+1,turn);
        auto recipe=couch_craft::Progress(i+1,turn);
        if(status.empty()) status=recipe;
        else if(!recipe.empty()) status=turn%2 ? couch_craft::Progress(i+1,turn/2)
                                             : couch_build::Progress(i+1,turn/2);
        if(status.empty()) continue;
        const double scale=(std::min)(s*.84,w*.43/(Translate(status).size()*16+28));
        const int lane=DuoLane(i);
        Label(lane?w-12*s:12*s,(lane && view==3?h*.5:0)+(lane && view==3?107:136)*s,
              status,Color(i?c.color2:c.color1),scale,lane?gui::kAlignRight:gui::kAlignLeft);
    }
    if(!couch_input::Primary().connected) Label(w/2,h*.24,"p1 disconnected",colors[2],s,gui::kAlignCenter);
    if(left) DuoBag(world,view==3,1);
    if(right) DuoBag(world,view==3,2);
#ifdef COUCH_FOUR
    // Forced camera layouts and missing spare cameras use the legacy
    // docks. Show the same warning even without the adaptive layout.
    if(!travel && !decisions[0].held && !decisions[1].held && !couch::P1Down() && Data().hp>0)
        DrawMenuHold((panel[0]?1u:0u)|(panel[1]?2u:0u),LegacyMenuHoldLane(w,h,view,panel[0],s),s);
#endif
    if(c.hud && !travel && gui::ContextHintsAllowed() && !right && Data().hp>0 && !couch::P1Down()) {
        const auto hint=couch_items::Prompt();
        if(hint.find("thaw")!=std::string::npos && now>=ui.toast[1].end)
            Label(reversed?12*s:w-12*s,(lowerGuest?h*.5:0)+172*s,hint,Color(c.color2),s*.72,
                  reversed?gui::kAlignLeft:gui::kAlignRight);
    }
    // Confirmation marks the offer seen. Only request it when a visible
    // lane exists. Team holds can originate on either controller.
    if(gui::ContextHintsAllowed() && (!right || (travel && !left)) &&
       Data().hp>0 && !couch::P1Down()) {
        auto confirm=couch_items::Confirmation();
        if(!confirm.empty()) {
            const double scale=(std::min)(s*.88,w*.43/(Translate(confirm).size()*16+28));
            // Even a shared camera can have a panel on either side.
            const double x=view==3?w*.5:(right || (!travel && reversed))?w*.25:
                          (left || (!travel && view==2))?w*.75:w*.5;
            const double y=travel?h*(view==3?(left?.68:.18):.26):h*(view==3?(reversed?.32:.82):.65);
            Label(x,y,confirm,colors[4],scale,gui::kAlignCenter);
            if(travel) {
                gui::Fill({x-94*scale,y+17*scale,x+94*scale,y+21*scale},navy);
                gui::Fill({x-94*scale,y+17*scale,x+(-94+188.*travel/60)*scale,y+21*scale},colors[4]);
            }
        }
    }
    // An active shared decision gets the partner's feedback lane, independent
    // of ordinary toasts and pickup messages. Never cover native menus.
    for(int i=0;i<2;++i) Feedback(i,w,h,view==3,panel[i],placing[i],s,now);
    if(couch::P1Down() || Data().hp<=0) {
        const bool firstDown=couch::P1Down();
        const int helper=DuoLane(firstDown?1:0);
        const double x=w*(view==2?(helper?.75:.25):.5);
        const double y=h*(view==3?(helper?.88:.38):.78);
        const auto m=couch::RescueState();
        std::string cue=firstDown?"p1 down   ":"p2 down   ";
        if(m.missing) cue+="reconnect pad";
        else if(m.distant) cue+=firstDown?
            ("p2 approach or hold lt+b"):
            ("p1 approach or p2 hold lt+b");
        else cue+=firstDown?"p2 hold a":"p1 hold a";
        cue+="   "+std::to_string(m.seconds)+"s";
        const double scale=(std::min)(s,(view==2?.46:.94)*w/(Translate(cue).size()*16+28));
        Label(x,y,cue,colors[4],scale,gui::kAlignCenter);
        const double radius=118*scale;
        auto bar=[&](int dy,double fraction,int tint) {
            const double top=y+dy*scale;
            gui::Fill({x-radius,top,x+radius,top+4*scale},navy);
            if(fraction>0) gui::Fill({x-radius,top,x-radius+2*radius*fraction,top+4*scale},tint);
        };
        bar(17,m.timeLeft,gui::Rgb(243,101,72));
        if(m.distant && m.assisted>0) bar(25,m.assisted,colors[4]);
        else if(m.assisted>0) {
            // A segmented ring fills clockwise while the survivor holds A.
            const double mid=y-36*scale;
            for(int i=0;i<24;++i) {
                const double angle=i*6.28318530718/24.;
                const double u=x+std::round(14*std::sin(angle))*scale;
                const double v=mid-std::round(14*std::cos(angle))*scale;
                gui::Fill({u-2*scale,v-2*scale,u+2*scale,v+2*scale},
                          i<24*m.assisted?gui::Rgb(136,243,216):navy);
            }
            gui::Text(x,mid,"a",.78*scale,white,gui::kAlignCenter);
        }
    }
    for(int i=0;i<2;++i) Danger(i,i?right:left,w,h,view,s,now);
}
}
