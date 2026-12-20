#include "couch_home.h"
#ifdef COUCH_FOUR
#include "party_rules.h"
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
    Damage,Level,Hud,Controllers,Rumble,Backups,Language,
    Preset,NormalPower,BossPower,Focus,Window,Measure
};
constexpr const char* options[]={"co-op","team xp pace","camera",
#ifndef COUCH_FOUR
    "inventory",
#endif
    "p1 colour","p2 colour","p2 decoration",
    "friendly fire","p2 damage taken","p2 level","extra hud","controllers","rumble","auto backups","language",
    "combat preset","vs enemies","vs bosses","when","rescue time","measure play"};
constexpr int count=int(sizeof(options)/sizeof(*options));
constexpr int pages[]={0,Damage,Preset,count};
static_assert(count==Measure+1);
int Page(int row){return row<Preset?(row<Damage?0:1):2;}
const char* power[]={"100%","80%","67%","57%","50%"};
const char* hints[]={"changes melee and rescue only","minimum melee power vs enemies",
    "minimum melee power vs bosses","one shared hit within 3 sec",
    "time to revive a teammate","local log   no uploads"};
struct Panel {
    couch_input::Pad second;
    bool testing=false,open=false,help=false,pending=false,waiting=false,connected=false;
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
        if(party::Extended()) return "auto   party";
#endif
        return views[c.view];
#ifndef COUCH_FOUR
    case Inventory:return c.bags?"p2 share":"shared";
#endif
    case ColorOne:return names[c.color1];
    case ColorTwo:return names[c.color2];
    case Decoration:return outfits[Data().cosmetic];
    case Friendly:return c.friendly?"on":"off";
    case Damage:return levels[c.difficulty];
    case Level:return c.progression?"shared":"personal";
    case Hud:return c.hud?"on":"off";
    case Controllers:return ui.swap?"swapped":"normal";
    case Rumble:return c.rumble?"on":"off";
    case Backups:return c.backups?"on":"off";
    case Language:return c.dutch?"nederlands":"english";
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
        if(party::Extended()) break;
#endif
        cycle(c.view,4);break;
#ifndef COUCH_FOUR
    case Inventory:c.bags^=1;break;
#endif
    case ColorOne:cycle(c.color1,6); break;
    case ColorTwo:cycle(c.color2,6); break;
    case Decoration:cycle(Data().cosmetic,4);Dirty();break;
    case Friendly:c.friendly^=1;break;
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
    case Language:c.dutch^=1;break;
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
    ui.open=false;
    ui.help=false;
    if(commit) Config().swap=ui.swap;
    if(!Config().enabled) Config().swap=0;
    SaveSettings();
    ui.waiting=true;
}
void SettingsPanel(double w,double h,double left=0,double top=0) {
    const double s=(std::min)({w/750.,h/600.,1.45});
    const double x=left+w/2-332*s,y=top+h/2-272*s;
    auto band=[&](double v,double height,int c,double a=1.){gui::Fill({x+10*s,y+v*s,x+654*s,y+(v+height)*s},c,a);};
    auto text=[&](double dx,double dy,std::string str,int col,double size=.9,int a=gui::kAlignLeft){
        gui::Text(x+dx*s,y+dy*s,str,size*s,col,a);
    };
    auto center=[&](double v,std::string str,int color,double scale=.84){
        text(332,v,str,color,scale,gui::kAlignCenter);
    };
    gui::PersonalPanel({x,y,x+664*s,y+544*s},s);band(70,2,blue);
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
    text(640,37,ui.help?"y settings":"y controls    x test",colors[1],.84,gui::kAlignRight);
    if(ui.help){
        const char* keys[]={"start","sticks","x or rt","lb or rb","a","lt and a","b","lt+x","y","l3 or r3","lt and b","view and start"};
        const char* docs[]={"join","move and aim","swing or shoot","change tool",
            Config().dutch?"actie of 1.5s voor hulp":"use or hold 1.5s to revive",
            "quick crafting",Config().dutch?"tik voor tas   houd vast om te rennen":"tap for pack   hold to run",
            Config().dutch?"rollen":"dodge","pack then hold y for menu","take control or camera","regroup or hold for help","leave"};
        for(int i=0;i<12;i++){
            text(24,97+i*30,keys[i],white,.84);
            text(640,97+i*30,docs[i],colors[1],.84,gui::kAlignRight);
        }
    } else {
        const int page=Page(ui.row);
        const int offset=pages[page],end=pages[page+1];
        const double spacing=offset?46.:40.;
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
    if(!ui.help && ui.row==Camera && party::Extended()) center(485,"party view follows each group",colors[4],.82);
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
    } else center(519,"a or b to save and close",colors[1],.85);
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
    const char* nl[]={"o","zo","z","zw","w","nw","n","no"};
    return std::string(" ")+(Config().dutch?nl:dir)[(int(std::round(std::atan2(dy,dx)*4./3.14159265))+8)%8];
}

// Vanilla owns the whole screen during placement, land purchases and
// full menus. Keep both players visible in the margin below the hearts
// without drawing a second world sprite over the selection or cursor.
void MenuPlayers(yyc::CInstance* first,double s,bool borrowed,bool native) {
    const auto& c=Config();
    const auto& p=Data();
    const bool nl=c.dutch;
    const int side=borrowed?1:2;
    if(first && native && c.hud &&
#ifdef COUCH_FOUR
       party::Joined(2) &&
#endif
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
#ifdef COUCH_FOUR
    if(party::Extended()) {
        // Keep the native menu grid clear. Never invent P2 in a sparse party.
        if(!c.hud) return;
        using namespace couch::margin;
        int line=0;
        for(int seat=1;seat<=4;++seat) if(party::Joined(seat)) {
            const double y=top+66*line++;
            const bool owner=seat==(borrowed?2:1);
            const auto ink=Color(party::ColorIndex(seat,c.color1,c.color2));
            gui::Fill({left*s,y*s,right*s,(y+62)*s},owner?blue:navy,.94);
            gui::Fill({left*s,y*s,(left+4)*s,(y+62)*s},ink);
            gui::Text(center*s,(y+17)*s,"p"+std::to_string(seat),.82*s,ink,gui::kAlignCenter);
            gui::Text(center*s,(y+43)*s,party::Down(seat)?"down":owner?"menu":"wait",.71*s,white,gui::kAlignCenter);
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
    const char* wait=nl?"wacht":"wait";
    const char* down=nl?"neer":"down";
    chip(1,couch::P1Down()?down:driving?(nl?"door p2":"by p2"):borrowed?wait:"menu",!borrowed);
    std::string status=p.hp<=0?down:borrowed&&!driving?"menu":wait;
    if(first && (!borrowed || driving))
        status+=Direction(p.x-yyc::GetBuiltinReal(first,yyc::va::YYVar_x),
                          p.y-yyc::GetBuiltinReal(first,yyc::va::YYVar_y));
    chip(2,status,borrowed);
    const double health=std::clamp(double(p.hp)/(std::max)(1.,double(p.hpMax)),0.,1.);
    const double base=(top+step+height)*s;
    gui::Fill({x,base,x+width,base+4*s},blue);
    if(health>0) gui::Fill({x,base,x+width*health,base+4*s},Color(c.color2));
    if(borrowed) {
        gui::Fill({x,base+8*s,x+width,base+55*s},navy,.94);
        gui::Text(center*s,base+21*s,"l3",.78*s,Color(c.color2),gui::kAlignCenter);
        gui::Text(center*s,base+42*s,nl?"terug":"return",.71*s,white,gui::kAlignCenter);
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
// Preserve Forager's P1 meter and central gold bar. The other three
// meters share the right edge, so neither the HUD nor XP switches sides
// when a group leaves or crosses another group.
void GuestMeter(yyc::CInstance* world,int seat,int column,double width,double unit) {
    const auto& p=Data(seat);
    const auto accent=Tint(seat);
    const double x=width-unit*(6+column*141+136),s=unit;
    auto band=[&](double l,double t,double r,double b,int c,double alpha=1.) {
        gui::Fill({x+l*s,t*s,x+r*s,b*s},c,alpha);
    };
    band(0,5,136,68,navy,.9);
    band(0,5,3,68,accent);
    const auto id="p"+std::to_string(seat);
    gui::Text(x+20*s,20*s,id,.82*s,accent,gui::kAlignCenter);
    if(party::Down(seat)) {
        const auto text="down "+std::to_string(party::Seconds(seat))+"s";
        gui::Text(x+84*s,21*s,text,.77*s,colors[2],gui::kAlignCenter);
        gui::Text(x+69*s,46*s,"hold a nearby",.61*s,white,gui::kAlignCenter);
        band(8,59,131,64,blue);
        const int percent=party::HelpPercent(seat);
        if(percent>0) band(8,59,8+1.23*percent,64,colors[3]);
        return;
    }
    const int hearts=std::isfinite(p.hpMax)?int(std::ceil(std::clamp(p.hpMax,1.f,20.f))):3;
    const double hp=std::isfinite(p.hp)?std::clamp(double(p.hp),0.,double(hearts)):0.;
    const int rows=hearts>10?2:1,cols=(hearts+rows-1)/rows;
    const double step=(std::min)(92./cols,27./rows);
    for(int i=0;i<hearts;++i) {
        const double left=x+(38+step*(i%cols))*s,top=(7+step*(i/cols))*s,r=(step-1)*s/36.;
        const double f=std::clamp(hp-i,0.,1.);
        gui::SpritePart(1269,f<1.?1:0,0,0,36,36,left,top,r,r);
        if(f>0 && f<1) gui::SpritePart(1269,0,0,0,36*f,36,left,top,r,r);
    }
    if(p.tool>0) couch_items::DrawIcon(world,p.tool,x+20*s,49*s,25*s);
    const auto fill=std::isfinite(p.energy) && p.energyMax>0?std::clamp(p.energy/p.energyMax,0.f,1.f):0.f;
    band(37,36,130,48,white);band(38,37,129,47,0);
    if(fill>0) {
        band(40,39,40+87*fill,42,gui::Rgb(196,223,157));
        band(40,42,40+87*fill,45,gui::Rgb(126,196,118));
    }
    const char* tool=couch::ToolName();
    const auto text=Config().progression?std::string(tool?tool:""):
        "lv "+std::to_string(p.level)+"  "+std::to_string(p.xp)+"/"+std::to_string(p.level*10);
    if(!text.empty()) gui::Text(x+84*s,58*s,text,(std::min)(.59,90./(Translate(text).size()*16))*s,
                                accent,gui::kAlignCenter);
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
    const double row=vitals::WarningRow(w,h);
    const double badge=(std::min)({1.,w/960.,h/540.});
    // Native stamina and the active buff occupy the upper-left corner.
    // The guest meters end above this strip. Only the duo's mirrored
    // tags also reach the strip from the right.
    const double leftGuard=(std::max)(166*badge,(std::min)(114.,w*.19)+46*badge);
    const double rightGuard=duo?leftGuard:6*u;
    const double strip=w-leftGuard-rightGuard;
    const double teamX=leftGuard+strip*.5;
    unsigned panels=0,painted=0;
    for(int s=1;s<=4;++s) if(party::Joined(s)) party::As(s,[&]{
        const int lane=party::Lane(s);
        if(!couch_place::Active(lane) && (couch_items::BagOpen(lane) || (s==2 && ui.open)))
            panels|=party::Bit(s);
    });
    const auto& firstPane=party::roster[1].pane;
    if(duo) {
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
    int column=party::Count()-2;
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
        const auto area=vitals::FeedbackArea(*plan,seat);
        const auto& panel=plan->panel[seat];
        const double width=area.x2-area.x1,height=area.y2-area.y1;
        const bool placing=couch_place::Active(lane),settings=seat==2 && ui.open;
        const bool open=!placing && (settings || couch_items::BagOpen(lane));
        const int color=Tint(seat);
        const auto name="p"+std::to_string(seat);
        if(!duo && seat>1 && config.hud) GuestMeter(world,seat,column--,w,meter);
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
            if(settings) SettingsPanel(b.x2-b.x1,b.y2-b.y1,b.x1,b.y1);
            else {
                const gui::PanelTransform map(panel.x,panel.y,panel.scale,panel.columns,seat);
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
        // The global meters stay still. Pane badges identify who is in
        // a particular camera without flashing on every shared-screen move.
        if(showHints && config.hud && !open && !placing && !(duo && warn) &&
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
    if(warn) {
        int position=0;
        const double slot=strip/warnings;
        for(int seat=1;seat<=4;++seat) if(party::Joined(seat) && decisions[seat-1].held) {
            if(painted&party::Bit(seat)) {
                vitals::Lane lane{leftGuard+slot*(position+.5),row,slot-12*u};
                if(duo) {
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
        text="boss   p"+std::to_string(party::Caller())+" hold a   ";
        for(int seat=1;seat<=4;++seat) if(party::Joined(seat))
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
    return colors[i>=0 && i<6 ? i : 0];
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
    if(!pad.connected || ((pad.down & (XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_START))==(XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_START))){
        if(ui.open) Close(false);
        ui.pending=ui.waiting=false;
        return false;
    }
    if(ui.open && couch_items::NativeUI(first)) Close(false);
    if(ui.waiting){ui.waiting=pad.down || std::hypot(pad.x,pad.y)>.45;return ui.waiting;}
    if(pad.pressed&XINPUT_GAMEPAD_BACK) ui.pending=true;
    if((pad.down|pad.pressed)&XINPUT_GAMEPAD_START) ui.pending=false;
    if(pad.released&XINPUT_GAMEPAD_BACK && ui.pending){
        ui.pending=false;
        if(ui.open) Close();
        else if(!couch_input::SharedMenu() && !couch_items::NativeUI(first)) {
            couch_items::CloseBag();
            ui.swap=Config().swap;ui.open=true;ui.axis=0;
            Log("couch: settings opened");
        }
        return true;
    }
    if(!ui.open) return false;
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
void Draw(yyc::CInstance* world,int view) {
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
            vitals::Draw(w,h,view==3,p.hp,p.hpMax,p.energy,p.energyMax,
                         c.hud,Color(c.color1),Color(c.color2),false);
            const bool left=couch_items::BagOpen(1),placing=left && couch_place::Active(1);
            if(left) couch_items::DrawBag(world,view==3,1);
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
        }
        return;
    }
    if(!couch::Active()) {
        auto first=yyc::FindInstance(ui.host);
        if(ui.toast[1].end>now) Label(w/2,h*.75,ui.toast[1].text,Color(c.color2),s,gui::kAlignCenter);
        else if(ui.connected && ui.hintEnd>now && first && !couch_items::NativeUI(first))
            Label(w/2,h*.75,c.enabled?"p2   start to join":"p2   view to enable co-op",Color(c.color2),s,gui::kAlignCenter);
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
#else
    const bool lowerMeter=lowerGuest;
#endif
    vitals::Draw(w,h,lowerMeter && !panel[1],partner.hp,partner.hpMax,partner.energy,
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
    if(c.hud && !panel[1]) PartnerTool(world,partner,w,h,lowerMeter,Color(c.color2));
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
    if(left) couch_items::DrawBag(world,view==3,1);
    if(right) couch_items::DrawBag(world,view==3,2);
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
            (Config().dutch?"p2 kom dichterbij of houd lt+b":"p2 approach or hold lt+b"):
            (Config().dutch?"p1 dichterbij of p2 houd lt+b":"p1 approach or p2 hold lt+b");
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
