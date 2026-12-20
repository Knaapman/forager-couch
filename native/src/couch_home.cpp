#include "couch_home.h"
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
constexpr int colors[] = {gui::Rgb(255,244,206),gui::Rgb(113,233,251),gui::Rgb(255,169,196),
                          gui::Rgb(151,245,156),gui::Rgb(255,202,99),gui::Rgb(206,171,255)};
constexpr int navy=gui::Rgb(18,30,51), blue=gui::Rgb(37,71,96), white=gui::kWhite;
constexpr const char* names[] = {"cream","sky","rose","mint","gold","lilac"};
constexpr const char* views[]={"auto","shared","side by side","top and bottom"};
constexpr const char* levels[]={"easy","normal","hard"};
constexpr const char* outfits[]={"none","crown","halo","sparks"};
constexpr const char* paces[]={"normal","50% more effort","80% more effort"};
constexpr const char* earnings[]={"full team xp   solo unchanged","2/3 team xp   full rod harvest","5/9 team xp   full rod harvest"};
constexpr const char* together[]={"two at solo pace   twice as fast","manual work   33% faster for two","manual work   11% faster for two"};
enum SettingRow {
    Enabled,TeamPace,Camera,Inventory,ColorOne,ColorTwo,Decoration,Friendly,
    Damage,Level,Hud,Controllers,Rumble,Backups,Language,
    Preset,NormalPower,BossPower,Focus,Window,Measure
};
constexpr const char* options[]={"co-op","team xp pace","camera","inventory","p1 colour","p2 colour","p2 decoration",
    "friendly fire","p2 damage taken","p2 level","extra hud","controllers","rumble","auto backups","language",
    "combat preset","vs enemies","vs bosses","when","rescue time","measure play"};
constexpr int count=int(sizeof(options)/sizeof(*options));
constexpr int pages[]={0,Damage,Preset,count};
static_assert(count==Measure+1);
int Page(int row){return row<Preset?(row<Damage?0:1):2;}
const char* power[]={"100%","80%","67%","57%","50%"};
const char* hints[]={"changes melee and rescue only","minimum melee power vs enemies",
    "minimum melee power vs bosses","one shared hit within 3 sec",
    "time to revive either player","local log   no uploads"};
struct Panel {
    couch_input::Pad second;
    bool testing=false,open=false,help=false,pending=false,waiting=false,connected=false;
    int row=0,swap=0,axis=0,host=-1;
    int guestTransition=0;
    bool skillRoom=false;
    struct Notice {ULONGLONG end=0; std::string text; bool important=false;} toast[2];
    ULONGLONG hintEnd=0,welcomeEnd=0;
    ULONGLONG danger[2]{};
} ui;
std::string Value(int index) {
    const auto& c=Config();
    switch(index){
    case Enabled:return c.enabled?"enabled":"disabled";
    case TeamPace:return paces[c.xpPace];
    case Camera:return views[c.view];
    case Inventory:return c.bags?"p2 share":"shared";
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
    case Focus:return c.combat.together?"team hits":"both alive";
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
    case Camera:cycle(c.view,4);break;
    case Inventory:c.bags^=1;break;
    case ColorOne:cycle(c.color1,6); break;
    case ColorTwo:cycle(c.color2,6); break;
    case Decoration:cycle(Data().cosmetic,4);Dirty();break;
    case Friendly:c.friendly^=1;break;
    case Damage:cycle(c.difficulty,3);break;
    case Level:{
        auto& p=Data();
        if(c.progression){ p.level=p.personalLevel; p.xp=p.personalXP; }
        else { p.personalLevel=p.level; p.personalXP=p.xp; }
        c.progression^=1;Dirty();break;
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
            text(26,r,options[i],sel?colors[1]:white,1.);
            int color=i==ColorOne?colors[Config().color1]:i==ColorTwo?colors[Config().color2]:colors[4];
            text(638,r,Value(i),color,.96,gui::kAlignRight);
        }
        if(ui.row==TeamPace) center(425,earnings[Config().xpPace],colors[1]);
        else center(425,"lb   "+std::to_string(page+1)+" / 3   rb",colors[1]);
    }
    band(455,2,blue);
    if(!ui.help && ui.row==TeamPace) center(485,together[Config().xpPace],colors[4],.82);
    else if(!ui.help && ui.row>=Preset) {
        const auto hint=!balance::ready && ui.row!=Window?"melee, rod xp and logs unavailable":
            (ui.row==Focus && !Config().combat.together)?"while both players are standing":hints[ui.row-Preset];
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
// Shared by play and the settings overlay. A personal panel may yield its
// feedback lane to an active team decision, never to a passive pickup.
void Feedback(int i,double w,double h,bool stacked,bool panel,bool placing,double s,ULONGLONG now) {
    if(couch::P1Down() || Data().hp<=0) return;
    const auto& c=Config();
    const auto& warning=decisions[1-i];
    if(warning.held && couch_items::BagOpen(2-i) && gui::ContextHintsAllowed()){
        const auto lane=vitals::Feedback(w,h,stacked,i+1,panel,true);
        Warn(2-i,lane,Color(i?c.color1:c.color2),s);
        return;
    }
    const auto& note=ui.toast[i];
    if(note.end<=now || note.text.empty() || !gui::ContextHintsAllowed()) return;
    if((panel || placing) && note.text.front()=='+') return;
    // The usual lower lane is occupied by A place / B cancel.
    const auto lane=vitals::Feedback(w,h,stacked,i+1,panel,placing);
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
    if(first && native && c.hud && couch_items::SideOpen(side)) {
        // Leave the native Gear counters unobstructed. Retain the current
        // menu owner above the other player's expanded side inventory.
        using namespace couch::margin;
        gui::Box9(1266,5,{left*s,top*s,right*s,316*s},8,s);
        gui::Text(center*s,267*s,borrowed?"p2":"p1",.84*s,Color(borrowed?c.color2:c.color1),gui::kAlignCenter);
        gui::Text(center*s,293*s,"menu",.78*s,white,gui::kAlignCenter);
        couch_items::DrawSide(first,s,side);
        return;
    }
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
}
int Color(int i){return colors[i>=0 && i<6 ? i : 0];}
void Alert(int player){
    ui.danger[player-1]=GetTickCount64()+1650;
}
void Joined(){
    CancelDecision(1);CancelDecision(2);
    ui.danger[0]=ui.danger[1]=0;
    ui.welcomeEnd=0;
    for(auto& note:ui.toast) if(!note.important) note={};
    couch_input::Vibrate(2,.35f,100);
}
void Notify(const std::string& msg,int player){
    auto& note=ui.toast[player==1?0:1];
    const auto now=GetTickCount64();
    const bool important=msg.find("failed")!=std::string::npos ||
        msg.find("profile")!=std::string::npos || msg.find("check ")!=std::string::npos;
    if(note.end>now && !important && (note.important ||
       (msg.size() && msg[0]=='+' && !note.text.empty() && note.text[0]!='+'))) return;
    note={now+(important?6000u:1850u),msg,important};
}
bool SettingsOpen(){return ui.open;}
bool Testing(){return ui.open && ui.testing;}
void ResetPanel(){
    // Balance, HUD and other options take effect while browsing. Persist
    // them on interruption too, without confirming a pending seat swap.
    if(ui.open) Close(false);
    else couch_input::Inspect(false);
    ui={};actionGlyph={};nativeOverlayHidden=false;
    CancelDecision(1);CancelDecision(2);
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
    const bool left=couch_items::BagOpen(1), right=couch_items::BagOpen(2);
    const bool placing[]={left && couch_place::Active(1),right && couch_place::Active(2)};
    const bool panel[]={left && !placing[0],right && !placing[1]};
    vitals::Draw(w,h,view==3 && !panel[1],partner.hp,partner.hpMax,partner.energy,
                 partner.energyMax,c.hud,Color(c.color1),Color(c.color2),couch::P1Down());
    // P1 can always see the toolbar. Mirror P2's own held item next to
    // their stamina meter using the installed item's sprite.
    if(c.hud && partner.hp>0 && partner.tool>0 && !panel[1] && w>=640 && h>=360) {
        const double unit=(std::min)({1.,w/960.,h/540.});
        const double top=view==3?std::floor(h/2):0.;
        const double center=w-107*unit;
        gui::Fill({center-18*unit,top+44*unit,center+18*unit,top+80*unit},navy,.94);
        gui::Fill({center-18*unit,top+78*unit,center+18*unit,top+81*unit},Color(c.color2));
        couch_items::DrawIcon(world,partner.tool,center,top+61*unit,30*unit);
    }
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
        Label(i?w-12*s:12*s,(i && view==3?h*.5:0)+(i && view==3?107:136)*s,
              status,Color(i?c.color2:c.color1),scale,i?gui::kAlignRight:gui::kAlignLeft);
    }
    if(!couch_input::Primary().connected) Label(w/2,h*.24,"p1 disconnected",colors[2],s,gui::kAlignCenter);
    if(left) couch_items::DrawBag(world,view==3,1);
    if(right) couch_items::DrawBag(world,view==3,2);
    if(c.hud && !travel && gui::ContextHintsAllowed() && !right && Data().hp>0 && !couch::P1Down()) {
        const auto hint=couch_items::Prompt();
        if(hint.find("thaw")!=std::string::npos && now>=ui.toast[1].end)
            Label(w-12*s,(view==3?h*.5:0)+172*s,hint,Color(c.color2),s*.72,gui::kAlignRight);
    }
    // Confirmation marks the offer seen. Only request it when a visible
    // lane exists. Team holds can originate on either controller.
    if(gui::ContextHintsAllowed() && (!right || (travel && !left)) &&
       Data().hp>0 && !couch::P1Down()) {
        auto confirm=couch_items::Confirmation();
        if(!confirm.empty()) {
            const double scale=(std::min)(s*.88,w*.43/(Translate(confirm).size()*16+28));
            // Even a shared camera can have a panel on either side.
            const double x=view==3?w*.5:right?w*.25:(left || (!travel && view==2))?w*.75:w*.5;
            const double y=travel?h*(view==3?(left?.68:.18):.26):h*(view==3?.82:.65);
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
        const double x=w*(view==2?(firstDown?.75:.25):.5);
        const double y=h*(view==3?(firstDown?.88:.38):.78);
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
