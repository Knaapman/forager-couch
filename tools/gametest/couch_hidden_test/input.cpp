// File-only controller replay. Use the same fake XInput transports as the
// input suite, but let drive.txt supply each frame instead of running tests.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef COUCH_INPUT_SELFTEST
#define COUCH_INPUT_SELFTEST
#endif
#ifndef COUCH_FOUR
#define COUCH_FOUR
#endif
#if defined(COUCH_INPUT_TEST) || defined(COUCH_MENU_INTEGRATION)
#error The offline driver requires the in-memory input self-test only
#endif
#include <fstream>
#include <iomanip>
#include <sstream>
#include "couch_input.h"

// Poll throttles discovery of disconnected devices. Give the driver a
// deterministic 60 Hz clock, with a single scan interval on each replug.
static ULONGLONG replayClock=1000;
#define GetTickCount64() replayClock
#define GetTickCount() static_cast<DWORD>(replayClock)
#define COUCH_HIDDEN_TEST
#include "couch_input.cpp"
#undef GetTickCount
#undef GetTickCount64

static bool ReadFrame(const std::string& line) {
    std::istringstream row(line);
    int foreground=0,mask=0;
    if(!(row>>foreground>>mask) || foreground<0 || foreground>1 || mask<0 || mask>15) return false;
    couch_input::testForeground=foreground!=0;
    for(int i=0;i<4;++i) {
        int x=0,y=0,buttons=0;
        if(!(row>>x>>y>>buttons) || x < -1 || x>1 || y < -1 || y>1 ||
           buttons<0 || buttons>65535) return false;
        plugged[i]=(mask&(1<<i))!=0;
        auto& g=reports[i];
        g={};
        g.sThumbLX=static_cast<SHORT>(x*32767);
        g.sThumbLY=static_cast<SHORT>(-y*32767);
        const auto bits=static_cast<unsigned>(buttons);
        g.wButtons=static_cast<WORD>(bits&~(couch_input::kLT|couch_input::kRT));
        if(bits&couch_input::kLT) g.bLeftTrigger=255;
        if(bits&couch_input::kRT) g.bRightTrigger=255;
    }
    row>>std::ws;
    return row.eof();
}

static void RouteFrame(std::ostream& out) {
    using namespace couch_input;
    namespace party=coop::party;
    consentClock=replayClock;
    const auto p2=Poll(false,party::Joined(2) || party::Extended(),false);
    const Pad seatsNow[]={Primary(),p2,Extra(3),Extra(4)};
    Exchange(false);
    out<<int(testForeground);
    for(int i=0;i<4;++i) {
        const auto& p=seatsNow[i];
        // Mirror healthy overworld seats. A real unplug releases the seat
        // and requires a fresh Start after rediscovery. Focus alone never
        // disconnects it. Rescue and native menus are outside this fixture.
        const bool start=(p.pressed&XINPUT_GAMEPAD_START)!=0;
        const bool leave=start && (p.down&XINPUT_GAMEPAD_BACK);
        if(!i) party::Bind(1,p.slot);
        else if(party::Joined(i+1)) {
            if(!p.connected || leave || party::roster[i+1].device!=p.slot)
                party::Leave(i+1);
        } else if(p.connected && start && !leave) party::Bind(i+1,p.slot);
        out<<' '<<int(p.connected)<<' '<<p.slot<<' '<<p.x<<' '<<p.y
           <<' '<<p.down<<' '<<p.pressed<<' '<<p.released;
    }
    out<<'\n';
}

int main() {
    FILE* log=nullptr;
    if(freopen_s(&log,"input.log","w",stderr)) return 5;
    using namespace couch_input;
    std::ifstream drive("drive.txt");
    if(!drive) return 1;
    std::ofstream out("pads.txt",std::ios::trunc);
    if(!out) return 2;
    out<<std::dec<<std::setprecision(9);
    readPad=FakeRead;
    capabilities=FakeCaps;
    writePad=FakeWrite;
    auto& config=coop::home::Config();
    config.enabled=1;
    config.swap=config.rumble=0;
    coop::party::Clear();
    Reserve(0);
    Personal(true,false);
    std::string line;
    ULONGLONG frame=0;
    while(std::getline(drive,line)) {
        if(!ReadFrame(line)) {
            std::fprintf(stderr,"Invalid drive.txt row %llu\n",frame+1);
            return 3;
        }
        replayClock=1000+frame*1000/60;
        RouteFrame(out);
        ++frame;
    }
    out.close();
    if(drive.bad() || !out || !frame) return 4;
    return 0;
}
