// Replay reports already routed by the XInput fixture. No Windows UI,
// controller polling, game installation, world data or launch required.
#include <fstream>
#include <iomanip>
#include <sstream>
#define COUCH_FOUR
#include "../couch_actor_test/test.cpp"

namespace {
bool ReadPad(std::istream& row,couch_input::Pad& pad){
    int connected=0;
    pad={};
    if(!(row>>connected>>pad.slot>>pad.x>>pad.y>>pad.down>>pad.pressed>>pad.released))
        return false;
    pad.connected=connected==1;
    return (connected==0 || connected==1) && pad.slot>=-1 && pad.slot<4 &&
           std::abs(pad.x)<=1.0001f && std::abs(pad.y)<=1.0001f &&
           ((pad.down|pad.pressed|pad.released)&~0xffffu)==0;
}
int Invalid(const char* reason){
    std::fprintf(stderr,"actors frame %lld: %s\n",static_cast<long long>(sim::sampleFrame),reason);
    return 1;
}
}

int main(){
    FILE* log=nullptr;
    if(freopen_s(&log,"actors.log","w",stderr)) return 5;
    using namespace sim;
    std::ifstream input("pads.txt");
    if(!input) return Invalid("cannot open pads.txt");
    std::ofstream output("actors.txt");
    if(!output) return Invalid("cannot create actors.txt");
    output<<std::setprecision(12);
    bool front=true;
    std::string line;
    while(std::getline(input,line)){
        std::istringstream row(line);
        int active=-1;
        if(!(row>>active) || (active!=0 && active!=1)) return Invalid("invalid foreground flag");
        if(front && !active) ++focusEpoch;
        front=active!=0;
        // The input stage owns focus muting and stick rearming. Never
        // repair a leaked gesture or regenerate a button edge here.
        for(auto* pad:{&primary,&report,&guestPad[3],&guestPad[4]}){
            if(!ReadPad(row,*pad)) return Invalid("invalid routed pad");
            if(!front && (pad->x!=0 || pad->y!=0 || pad->down || pad->pressed || pad->released))
                return Invalid("background report was not neutral");
        }
        row>>std::ws;
        if(!row.eof()) return Invalid("extra pad fields");

        // A fixed P1 isolates guest motion. Native host movement belongs
        // to Forager. Advancing one 60 Hz tick preserves the fixture clock.
        coop::couch::offlineClock+=unit;
        ++sampleFrame;
        coop::couch::BeforeP1Step(&one);
        coop::couch::Tick(&one);

        output<<coop::party::Mask();
        for(int seat=1;seat<=4;++seat){
            if(!coop::party::Joined(seat)){output<<" 0 0";continue;}
            const auto* actor=seat==1?&one:coop::puppet::Instance(coop::net::PeerId(seat-1));
            if(!actor || !std::isfinite(actor->x) || !std::isfinite(actor->y))
                return Invalid("missing or invalid joined actor");
            output<<' '<<actor->x<<' '<<actor->y;
        }
        output<<'\n';
    }
    output.close();
    if(!input.eof() || !sampleFrame || !output) return Invalid("empty input or stream error");
    return 0;
}
