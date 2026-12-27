#include "couch_phones.h"
#include "phone_host.h"
#include "couch_home.h"
#include "party_seats.h"
#include "gui.h"
#include <shellapi.h>
#include <cmath>
#pragma comment(lib, "shell32.lib")

namespace coop::phones {
namespace {
Host host;
int choice=2,axis=0;
enum class Overlay { Seats,Access,Invite,Install,Remove,Stop };
enum class Task { None,Pair,Access,Cancel,Remove,Install };
enum class Note { None,Retry,Saved,Removed,Expired,Changed };
Overlay page=Overlay::Seats;
Note note=Note::None;
ULONGLONG noteUntil=0;
bool quickInvite=false;
bool allow=false,editing=false,initialGrant=false;
unsigned generation=0;
struct Pending {
    Task task=Task::None;
    unsigned before=0;
    ULONGLONG until=0;
} pending;

bool Paired() {return host.display.seats[choice-1]!='0';}
bool Invited() {
    const auto& d=host.display;
    return d.invitation==unsigned(choice) && d.until>GetTickCount64() && Bits(d.pair);
}
bool Grant() {return host.display.permissions[choice-1]=='1';}
bool Available(int seat) {return party::Count()>1 && party::Joined(seat);}
void Notice(Note what) {
    note=what;noteUntil=GetTickCount64()+3400;
}
void Launch() {
    wchar_t exe[4096]{};
    const DWORD n=GetModuleFileNameW(nullptr,exe,DWORD(std::size(exe)));
    std::wstring location(exe,n);
    const auto slash=location.find_last_of(L"\\/");
    if(slash!=std::wstring::npos && n<std::size(exe))
        host.Start(location.substr(0,slash)+L"\\ForagerCouch.Phones");
}
void QR(double x,double y,double s,const std::string& qr) {
    if(!Bits(qr)) return;
    // 33 modules plus four white modules on each side. In split-screen,
    // map to whole GUI pixels so neighbouring runs cannot develop white seams.
    const auto* panel=gui::PanelTransform::current;
    const auto pixels=panel?panel->scale:1.;
    if(pixels<=0 || s<=0) return;
    const auto cell=(std::max)(1.,std::floor(9*s*pixels+.08))/pixels;
    x+=(9*s-cell)*20.5;y+=(9*s-cell)*20.5;
    const double edge=1./pixels;
    gui::Fill({x,y,x+41*cell-edge,y+41*cell-edge},gui::kWhite);
    for(int row=0;row<33;++row) for(int col=0;col<33;) {
        if(qr[row*33+col]!='1') {++col;continue;}
        const int from=col;
        while(col<33 && qr[row*33+col]=='1') ++col;
        gui::Fill({x+(from+4)*cell,y+(row+4)*cell,x+(col+4)*cell-edge,y+(row+5)*cell-edge},0);
    }
}
void Request(Task task) {
    const auto seat=std::to_string(choice);
    const auto permission=allow?" 1":" 0";
    const auto command=task==Task::Pair?"PAIR "+seat+permission:
        task==Task::Access?"ACCESS "+seat+permission:task==Task::Cancel?"CANCEL "+seat:
        task==Task::Remove?"REVOKE "+seat:"INSTALL";
    if(!host.Send(command)) {page=Overlay::Seats;Notice(Note::Retry);return;}
    pending={task,task==Task::Install?host.display.installs:host.display.revision,GetTickCount64()+3000};
    note=Note::None;
}
void CheckReply() {
    const auto& d=host.display;
    const auto task=pending.task;
    const bool newer=(task==Task::Install?d.installs:d.revision)!=pending.before;
    const bool ok=newer && (
        (task==Task::Pair && (Invited() || Paired()) && Grant()==allow) ||
        (task==Task::Access && Paired() && Grant()==allow) ||
        (task==Task::Cancel && d.invitation!=unsigned(choice)) ||
        (task==Task::Remove && !Paired()) || task==Task::Install);
    if(!ok && GetTickCount64()<pending.until) return;
    pending={};page=Overlay::Seats;
    if(!ok) {Notice(Note::Retry);return;}
    if(task==Task::Install) page=Overlay::Install;
    if(task==Task::Pair && Invited()) page=Overlay::Invite;
    if(task==Task::Access) Notice(Note::Saved);
    if(task==Task::Remove) Notice(Note::Removed);
}
int Direction(const couch_input::Pad& pad,bool horizontal) {
    return pad.y<-.6?1:pad.y>.6?-1:horizontal && pad.x>.6?1:horizontal && pad.x<-.6?-1:0;
}
int Movement(const couch_input::Pad& pad,bool horizontal=false) {
    const auto press=pad.pressed;
    const int stick=Direction(pad,horizontal);
    const int step=press&XINPUT_GAMEPAD_DPAD_DOWN?1:press&XINPUT_GAMEPAD_DPAD_UP?-1:
        horizontal && (press&XINPUT_GAMEPAD_DPAD_RIGHT)?1:
        horizontal && (press&XINPUT_GAMEPAD_DPAD_LEFT)?-1:stick!=axis?stick:0;
    axis=stick;
    return step;
}
}
void Poll(){
    host.Poll();
    if(!host.Ready()) {
        if(!host.Active()) quickInvite=false;
        pending={};page=Overlay::Seats;return;
    }
    if(quickInvite){
        quickInvite=false;
        if(choice==2 && Available(2) && generation==party::roster[2].generation &&
           !Paired() && !host.display.invitation && pending.task==Task::None){
            editing=allow=false;
            Request(Task::Pair);
        }
    }
    if(pending.task!=Task::None) CheckReply();
    if(pending.task!=Task::None) return;
    if(page==Overlay::Invite && !Invited()) {
        page=Overlay::Seats;
        if(!Paired()) Notice(Note::Expired);
    }
    if((page==Overlay::Access || page==Overlay::Invite || page==Overlay::Remove) &&
       (generation!=party::roster[choice].generation ||
        (page==Overlay::Access && (!Available(choice) || Paired()!=editing ||
         (editing?Grant()!=initialGrant:host.display.invitation!=0))) ||
        (page==Overlay::Remove && !Paired()))) {
        page=Overlay::Seats;Notice(Note::Changed);
    }
}
void Leave(){quickInvite=false;host.Stop();pending={};page=Overlay::Seats;host.Poll();}
void Enter(bool quick){
    quickInvite=false;
    Poll();axis=0;note=Note::None;
    if(pending.task!=Task::None) return;
    choice=2;page=Overlay::Seats;
    if(quick && Available(2)){
        generation=party::roster[2].generation;
        if(!host.Active()) Launch();
        quickInvite=host.Active() && !host.Stopping();
        Poll();
    }
}
bool Running(){return host.Ready();}
bool Handle(const couch_input::Pad& pad) {
    Poll();
    const auto press=pad.pressed;
    if(pending.task!=Task::None) return true;
    if(press&XINPUT_GAMEPAD_B) {
        if(page==Overlay::Seats) {quickInvite=false;return false;}
        if(page==Overlay::Invite) Request(Task::Cancel);
        else page=page==Overlay::Install && Invited()?Overlay::Invite:Overlay::Seats;
        return true;
    }
    if(!host.Active()) {
        if(press==XINPUT_GAMEPAD_A) Launch();
        return true;
    }
    if(!host.Ready()) return true;
    if(page==Overlay::Stop || page==Overlay::Remove) {
        if(press==XINPUT_GAMEPAD_A) {
            if(page==Overlay::Stop) {host.Stop();page=Overlay::Seats;}
            else Request(Task::Remove);
        }
        return true;
    }
    if(page==Overlay::Access) {
        const auto move=Movement(pad,true);
        if(move) allow=move>0;
        else if(press==XINPUT_GAMEPAD_A) {
            if(editing && Grant()==allow) page=Overlay::Seats;
            else Request(editing?Task::Access:Task::Pair);
        }
        return true;
    }
    if(press==XINPUT_GAMEPAD_Y) {
        if(page==Overlay::Install) page=Invited()?Overlay::Invite:Overlay::Seats;
        else Request(Task::Install);
        return true;
    }
    if(page!=Overlay::Seats) return true;
    if(press==XINPUT_GAMEPAD_RIGHT_SHOULDER) page=Overlay::Stop;
    else if(press==XINPUT_GAMEPAD_LEFT_SHOULDER) {
        const auto url=L"http://127.0.0.1:"+std::to_wstring(host.display.port)+L"/host";
        ShellExecuteW(nullptr,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    } else {
        const int move=Movement(pad);
        if(move) {choice=(choice-1+move+4)%4+1;note=Note::None;}
        else if(press==XINPUT_GAMEPAD_X && Paired()) {
            generation=party::roster[choice].generation;page=Overlay::Remove;
        } else if(press==XINPUT_GAMEPAD_X && Invited()) Request(Task::Cancel);
        else if(press==XINPUT_GAMEPAD_A && Available(choice)) {
            generation=party::roster[choice].generation;
            if(Invited()) page=Overlay::Invite;
            else if(Paired() || !host.display.invitation) {
                editing=Paired();initialGrant=editing && Grant();allow=initialGrant;
                // Holding the stick to select a player must not grant item
                // access on the following frame. Require a fresh direction.
                page=Overlay::Access;note=Note::None;axis=Direction(pad,true);
            }
        }
    }
    return true;
}
void Draw(double x,double y,double scale,bool direct) {
    constexpr int white=gui::kWhite,accent=gui::Rgb(113,233,251),gold=gui::Rgb(255,230,123);
    constexpr int dim=gui::Rgb(190,190,211),alert=gui::Rgb(255,166,151),tile=gui::Rgb(37,71,96);
    const auto& d=host.display;
    const auto& cfg=home::Config();
    auto tint=[&](int i){return gui::SeatColor(party::ColorIndex(i,cfg.color1,cfg.color2));};
    auto text=[&](double l,double t,const std::string& msg,double span,int color=gui::kWhite,
                  double size=.92,int align=gui::kAlignLeft) {
        if(!msg.empty()) gui::Text(x+l*scale,y+t*scale,msg,scale*(std::min)(size,span/(15.*msg.size())),color,align);
    };
    auto center=[&](double t,const std::string& msg,int color=gui::kWhite,double size=.92) {
        text(332,t,msg,594,color,size,gui::kAlignCenter);
    };
    auto fill=[&](double l,double t,double w,double h,int color) {
        gui::Fill({x+l*scale,y+t*scale,x+(l+w)*scale,y+(t+h)*scale},color);
    };
    const auto player="p"+std::to_string(choice);
    const auto view="view only";
    const auto use="use and craft";
    const auto now=GetTickCount64();
    const bool waiting=pending.task!=Task::None;
    text(28,37,"phones",295,white,1.14);
    if(!waiting) text(636,37,page==Overlay::Invite?"b   cancel code":
        direct && page==Overlay::Seats?"b   play":"b   back",310,accent,.88,gui::kAlignRight);
    if(!host.Ready()) {
        center(133,"play together",gold,1.23);
        center(193,"see your bag and recipes on your phone");
        center(238,"you can still play with just a controller");
        center(301,"use trusted home wi-fi",accent);
        center(340,"choose phone access for each player",gold);
        if(!d.error.empty()) center(409,d.error,alert);
        center(483,host.Stopping()?"stopping":host.Active()?"starting...":
               "a   start pairing",accent,1.06);
        return;
    }
    if(waiting) {
        center(220,player,tint(choice),1.3);
        center(286,"waiting for the pc...",accent);
        return;
    }
    if(page==Overlay::Stop || page==Overlay::Remove) {
        center(190,page==Overlay::Stop?"disconnect all phones?":
               "unpair   "+player+"?",gold,1.1);
        center(270,"controllers will keep working");
        center(395,"a confirm     b cancel",accent);
        return;
    }
    if(page==Overlay::Access) {
        center(113,player+"   phone access",tint(choice),1.14);
        for(int i=0;i<2;++i) {
            const auto top=157+i*115;
            const bool selected=i==int(allow);
            if(selected) {fill(30,top,604,96,tile);fill(30,top,6,96,tint(choice));}
            text(59,top+30,i?use:view,504,selected?gold:white,1.05);
            text(59,top+68,i?"spends items from the shared bag":
                "browse your bag and recipes",540,dim,.87);
        }
        center(414,"up or down   choose access",accent,.86);
        center(478,editing?"a   save":"a   show code",gold,1.08);
        return;
    }
    const bool install=page==Overlay::Install;
    if(install || page==Overlay::Invite) {
        const auto& matrix=install?d.apk:d.pair;
        if(Bits(matrix)) QR(x+269*scale,y+83*scale,scale,matrix);
        else text(453,256,"check pc",325,alert,1.,gui::kAlignCenter);
        auto left=[&](double top,const std::string& msg,int color=gui::kWhite,double size=.92){
            text(144,top,msg,222,color,size,gui::kAlignCenter);
        };
        if(install) {
            left(140,"android",gold,1.18);
            left(212,"scan for the app");
            left(259,"on your wi-fi",dim);
            left(369,"b   back",accent);
        } else {
            left(119,"pair   "+player,tint(choice),1.2);
            left(164,Grant()?use:view,gold);
            left(219,"scan in app or camera");
            left(256,"on the same wi-fi",dim);
            left(308,"or type this code");
            left(350,d.code.substr(0,3)+" "+d.code.substr(3),gold,1.46);
            left(406,std::to_string(d.until>now?(d.until-now+999)/1000:0)+"s",accent);
        }
        if(!install) text(30,492,"y   android app",204,accent,.80);
        text(632,492,d.address,install?577:373,white,.90,gui::kAlignRight);
        return;
    }
    for(int i=1;i<=4;++i) {
        const int row=122+66*(i-1);
        const bool joined=Available(i),focus=choice==i;
        const auto state=d.seats[i-1];
        const bool invited=d.invitation==unsigned(i);
        if(focus) {fill(24,row-27,298,54,tile);fill(24,row-27,5,54,tint(i));}
        text(42,row,"p"+std::to_string(i),50,joined?tint(i):dim,1.04);
        const auto label=!joined?"join first":
            state=='1'?"paired":state=='2'?"away":
            invited?"code ready":"controller only";
        text(99,row,label,212,state=='1'?gold:focus?white:dim,.84);
    }
    auto right=[&](double top,const std::string& msg,int color=gui::kWhite,double size=.92) {
        text(490,top,msg,290,color,size,gui::kAlignCenter);
    };
    if(!Available(choice)) {
        right(138,player,tint(choice),1.22);
        right(200,"join the game first");
        right(247,"with a controller",accent);
    } else if(Paired()) {
        const bool online=d.seats[choice-1]=='1';
        right(123,player+(online?"   connected":"   away"),tint(choice),1.04);
        right(180,Grant()?use:view,gold);
        right(236,!online?"reopen on phone":direct?"press b to play":"press b twice to play",white,.85);
        right(309,"a   change access",accent);
    } else if(d.invitation && !Invited()) {
        right(144,"p"+std::to_string(d.invitation)+"   code ready",gold);
        right(205,"select that player");
        right(255,"to finish pairing");
    } else {
        right(123,player,tint(choice),1.24);
        right(178,"same wi-fi",white);
        right(226,"scan with the camera",dim,.82);
        right(309,Invited()?"a   show code":"a   pair phone",accent);
    }
    if(note!=Note::None && noteUntil>now) {
        center(377,note==Note::Retry?"no reply   check and try again":
            note==Note::Saved?"access updated":
            note==Note::Removed?"phone unpaired":
            note==Note::Expired?"code expired   try again":
            "player changed   check again",
            note==Note::Retry?alert:gold);
    } else center(377,d.address,dim,.87);
    fill(26,412,612,2,tile);
    text(31,446,"y   android app",270,accent,.82);
    text(31,495,"lb   pc controls",270,accent,.82);
    if(Paired() || Invited()) text(632,446,Paired()?"x   unpair":
        "x   cancel code",300,accent,.82,gui::kAlignRight);
    text(632,495,"rb   stop sharing",300,gold,.82,gui::kAlignRight);
}
} // namespace coop::phones
