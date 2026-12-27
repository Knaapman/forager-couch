// Standalone x86 fixture. No game, actual controller or browser is opened.
#include "../../native/src/phone_host.h"
#include "../../native/src/couch_phones.h"
#include "../../native/src/couch_home.h"
#include "../../native/src/gui.h"
#include <shellapi.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
static void check(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}
static unsigned testPort;
static fs::path directory;
static std::wstring browser;
static HINSTANCE RecordLink(HWND,LPCWSTR,LPCWSTR url,LPCWSTR,LPCWSTR,int) {
    browser=url;
    return nullptr;
}

namespace coop::phones {
// Preserve Launch's actual path lookup and the native process/pipe code.
// The only allowed bind is the test driver's ephemeral loopback port.
struct LoopbackHost : Host {
    bool Start(const std::wstring& path) {
        check(testPort>0 && testPort<=65535 && fs::equivalent(path,directory),"unexpected host path");
        return Host::Start(path,testPort);
    }
};
}
#define Host LoopbackHost
#define ShellExecuteW RecordLink
#include "../../native/src/couch_phones.cpp"
#undef ShellExecuteW
#undef Host
namespace coop::home {
Settings& Config() {static Settings cfg;return cfg;}
}

// Recover every QR module from actual in-game rectangle draws. Require an
// unbroken four-module white border and no overlapping black rectangles.
static std::string pixels;
static std::vector<std::string> labels;
static int p2color=-1;
namespace coop::gui {
void Text(double x,double y,const std::string& value,double size,int color,int) {
    check(size>0,"invalid text size");
    check(x>0 && x<664 && y>0 && y<544,"label outside assigned dock");
    if(value=="p2") p2color=color;
    labels.push_back(value);
}
void Fill(const Rect& r,int color,double) {
    if(color==kWhite) {
        check(pixels.empty() && r.x2-r.x1+1==41*9 && r.y2-r.y1+1==41*9,"invalid QR background");
        pixels.assign(33*33,'0');
        return;
    }
    if(color!=0) return;
    const auto left=int(r.x1)-269-4*9, top=int(r.y1)-83-4*9;
    const int width=int(r.x2-r.x1)+1;
    check(!pixels.empty() && left>=0 && top>=0 && left%9==0 && top%9==0 &&
          width>0 && width%9==0 && left+width<=33*9 && top<33*9 && r.y2-r.y1==8,
          "QR row outside quiet zone");
    for(int x=left;x<left+width;x+=9) {
        auto& bit=pixels[top/9*33+x/9];
        check(bit=='0',"overlapping QR modules");
        bit='1';
    }
}
}

namespace coop::phones {
template<class Test> void waitFor(Test ready,const char* why) {
    const auto deadline=GetTickCount64()+9000;
    do {Poll();if(ready()) return;Sleep(15);} while(GetTickCount64()<deadline);
    throw std::runtime_error(why);
}
bool press(unsigned bits,float y=0) {
    couch_input::Pad pad{};
    pad.pressed=bits;pad.y=y;pad.connected=true;
    return Handle(pad);
}
void draw(bool direct=false) {
    pixels.clear();labels.clear();
    if(direct) Draw(0,0,1,true);
    else Draw(0,0,1);
}
bool contains(const std::string& text) {
    for(const auto& label:labels) if(label.find(text)!=std::string::npos) return true;
    return false;
}
void handshake(const std::string& message) {
    // The test driver consumes these lines on a private anonymous pipe.
    std::cout<<message<<std::endl;
    std::string ack;
    check(std::getline(std::cin,ack) && ack=="ok","driver stopped");
}
void runTest() {
    Display bad;
    for(auto line:{"READY http://127.0.0.1:99999","READY http://127.0.0.1:123/extra",
                   "STATUS 0000 5 123456 90 -","STATUS 0000 1 123456 90 101",
                   "STATUS 0030 0 000000 0 -","INSTALL 01010","PERMS 0000","PERMS 1112"})
        check(!bad.Update(line),"invalid protocol accepted");
    check(bad.Update("STATUS 0100 0 000000 0 -") && bad.seats=="0000" &&
          bad.Update("PERMS 0100") && bad.seats=="0100" && bad.permissions=="0100","non-atomic status");
    check(bad.Update("STATUS 0000 0 000000 0 -") && !bad.Update("PERMS 0002") && bad.seats=="0100",
          "accepted malformed grant");
    check(bad.Update("ERROR Another live host owns the export.") && bad.error.find("five seconds")!=std::string::npos,
          "heartbeat contention labelled as port conflict");
    check(bad.Update("ERROR Companion port already in use.") && bad.error.find("port in use")!=std::string::npos,
          "port conflict missing");
    party::Bind(1,0);party::Bind(2,1);party::Bind(4,3);
    home::Config().color2=4;
    Enter();
    draw();check(contains("controller") && !Running() && !host.Active(),"offline controller prompt");
    draw(true);check(contains("phones") && contains("b   play"),"shortcut return hint missing");
    check(!press(XINPUT_GAMEPAD_B) && !host.Active(),"back must not launch host");
    Enter(true);
    waitFor([]{return Running() || !host.Active();},"host launch timeout");
    const auto& d=host.display;
    check(Running() && d.port==testPort && d.address=="127.0.0.1:"+std::to_string(testPort),
          "child did not report requested loopback endpoint");
    waitFor([]{return page==Overlay::Invite && Invited();},"shortcut invitation missing");
    check(choice==2 && !Grant() && !allow,"shortcut granted write access");
    press(XINPUT_GAMEPAD_B);
    waitFor([]{return !Invited() && pending.task==Task::None;},"quick cancellation failed");
    check(!host.Start(directory.wstring()),"second child launched");
    press(XINPUT_GAMEPAD_LEFT_SHOULDER);
    check(browser==L"http://127.0.0.1:"+std::to_wstring(testPort)+L"/host","unexpected PC link");
    draw();check(choice==2 && contains("join first") && p2color==gui::SeatColor(4),"default choice, roster and colors");
    press(XINPUT_GAMEPAD_DPAD_UP);
    press(0,-1);press(XINPUT_GAMEPAD_A,-1);press(0,-1);
    check(choice==2 && page==Overlay::Access && !allow,"held stick granted shared inventory");
    press(0);press(XINPUT_GAMEPAD_B);
    press(XINPUT_GAMEPAD_DPAD_DOWN);press(XINPUT_GAMEPAD_A);
    check(choice==3 && page==Overlay::Seats,"invited player without controller");
    press(XINPUT_GAMEPAD_DPAD_UP);press(XINPUT_GAMEPAD_A);
    party::Bind(2,2);Poll();
    check(page==Overlay::Seats && !d.invitation,"controller swap kept stale access prompt");
    press(XINPUT_GAMEPAD_A);
    draw();check(!allow && contains("view only") && contains("shared bag"),"missing access options");
    press(XINPUT_GAMEPAD_A);
    draw();check(contains("waiting"),"command issued without progress feedback");
    waitFor([&]{return page==Overlay::Invite && d.invitation==2 && !Grant();},"missing view-only QR");
    draw(true);check(pixels==d.pair && contains("view only") && contains("cancel code"),
                     "shortcut access label or QR mismatch");
    const auto oldCode=d.code;
    handshake("readonly "+oldCode+" "+pixels);
    press(XINPUT_GAMEPAD_B);
    waitFor([&]{return !d.invitation && page==Overlay::Seats;},"cancel failed");
    handshake("canceled "+oldCode);
    press(XINPUT_GAMEPAD_DPAD_UP);press(XINPUT_GAMEPAD_DPAD_UP);
    check(choice==4,"seat wrap");
    press(0,-1);press(0,-1);
    check(choice==1,"held stick repeated");
    press(0);press(XINPUT_GAMEPAD_DPAD_UP);
    press(XINPUT_GAMEPAD_A);
    press(XINPUT_GAMEPAD_DPAD_DOWN);press(XINPUT_GAMEPAD_A);
    waitFor([&]{return d.invitation==4 && Grant() && Bits(d.pair);},"missing pairing QR");
    draw();
    check(d.until>GetTickCount64() && pixels==d.pair &&
          contains(d.code.substr(0,3)+" "+d.code.substr(3)),"pair UI mismatch");
    press(XINPUT_GAMEPAD_DPAD_UP);draw();
    check(choice==4 && pixels==d.pair,"wrong seat displayed pairing QR");
    handshake("pair "+d.code+" "+d.pair);
    waitFor([&]{return d.seats=="0001" && !d.invitation;},"P4 phone not paired");
    draw();check(pixels.empty() && contains("connected") && contains("twice"),"pair not reflected on TV");
    draw(true);check(contains("press b to play") && !contains("twice"),"shortcut requires only one B");
    check(!press(XINPUT_GAMEPAD_B) && Running() && Paired(),"B should return without stopping sharing");
    Enter();
    check(choice==2,"shortcut did not reopen on P2");
    press(XINPUT_GAMEPAD_DPAD_UP);press(XINPUT_GAMEPAD_DPAD_UP);
    check(choice==4 && Paired(),"paired player missing after returning");
    for(bool enabled:{false,true}) {
        press(XINPUT_GAMEPAD_A);
        press(enabled?XINPUT_GAMEPAD_DPAD_DOWN:XINPUT_GAMEPAD_DPAD_UP);
        press(XINPUT_GAMEPAD_A);
        waitFor([&]{return Grant()==enabled && page==Overlay::Seats;},"access change ignored");
        handshake(enabled?"access 1":"access 0");
    }
    press(XINPUT_GAMEPAD_Y);
    waitFor([&]{return Bits(d.apk);},"missing APK QR");
    draw(true);check(pixels==d.apk,"APK UI mismatch");
    handshake("install "+d.apk);
    check(press(XINPUT_GAMEPAD_B),"B failed to dismiss install");
    press(XINPUT_GAMEPAD_X);draw();
    check(contains("p4?"),"wrong revoke confirmation");
    press(XINPUT_GAMEPAD_B);
    check(d.seats=="0001","cancel revoked player");
    press(XINPUT_GAMEPAD_X);press(XINPUT_GAMEPAD_A);
    waitFor([&]{return d.seats=="0000";},"revoke not acknowledged");
    handshake("revoked");
    press(XINPUT_GAMEPAD_RIGHT_SHOULDER);draw();
    check(contains("disconnect all"),"missing stop confirmation");
    press(XINPUT_GAMEPAD_B);check(Running(),"cancel stopped sharing");
    press(XINPUT_GAMEPAD_RIGHT_SHOULDER);press(XINPUT_GAMEPAD_A);
    check(!Running() && d.pair.empty() && d.apk.empty(),"stop retained QR");
    waitFor([]{return !host.Active();},"child did not exit after pipe EOF");
    handshake("stopped");
    Enter(true);
    waitFor([]{return Running();},"host did not restart");
    check(d.seats=="0000" && d.pair.empty() && d.apk.empty(),"restart retained pairings");
    Leave();
    waitFor([]{return !host.Active();},"child did not exit after Leave");
}
}
int wmain(int argc,wchar_t** argv) {
    try {
        check(argc==2,"use phone-host.ps1");
        testPort=unsigned(std::stoul(argv[1]));
        directory=fs::current_path()/L"ForagerCouch.Phones";
        wchar_t local[4096]{};
        const auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,DWORD(std::size(local)));
        check(n && n<std::size(local) && fs::equivalent(local,fs::current_path()/L"temp-profile") &&
            !fs::exists(fs::path(local)/L"ForagerCouch"/L"Companion"/L"enabled.flag"),"profile not isolated");
        coop::phones::runTest();
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"Host fixture: "<<e.what()<<std::endl;
        coop::phones::Leave();
        return 1;
    }
}
