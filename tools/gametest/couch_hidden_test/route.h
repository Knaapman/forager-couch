#pragma once
#include <fstream>
#include <array>

namespace lab {
constexpr int duration=2640;
constexpr int shots[]={45,250,425,500,745,925,1175,1319,1480,1670,1760,2140,2300,2600};
struct Command {int x=0,y=0,buttons=0;};
struct Step {
    bool foreground=true;
    int mask=15;
    Command pads[4]{};
};
static Step controls(int t) {
    Step row;
    auto& p2=row.pads[1];
    auto& p3=row.pads[2];
    auto& p4=row.pads[3];
    constexpr int start=16;
    if(t==10) p2.buttons=p3.buttons=p4.buttons=start;
    // P4 scouts east. P2 follows later. They walk back together.
    if(t>=60 && t<220) p4.x=1;
    if(t>=300 && t<460) p2.x=1;
    if(t>=540 && t<700) p2.x=p4.x=-1;
    // P3 holds north through focus loss and return. It takes a fresh
    // deflection after neutral to walk back the same distance south.
    if(t>=780 && t<970) p3.y=-1;
    if(t>=900 && t<940) row.foreground=false;
    if(t>=990 && t<1110) p3.y=1;
    // P3 drops out, plugs in with Start held, releases, then joins.
    if(t>=1160 && t<1200) row.mask=11;
    if((t>=1200 && t<1222) || t==1240) p3.buttons=start;
    // Two explorers head north, then diverge. P2 heads east. Reverse
    // every leg so all four players can eventually share a view again.
    if(t>=1330 && t<1460) p3.y=p4.y=-1;
    if(t>=1500 && t<1610) {p3.x=-1;p4.x=1;}
    if(t>=1630 && t<1770) p2.x=1;
    if(t>=1790 && t<1930) p2.x=-1;
    if(t>=1810 && t<1920) {p3.x=1;p4.x=-1;}
    if(t>=1950 && t<2080) p3.y=p4.y=1;
    // With P2 absent P3 and P4 keep playing. They leave together, and
    // all three guests rejoin after an interval of solo play.
    if(t>=2200 && t<2460) row.mask=t<2400?13:1;
    if(t>=2200 && t<2290) p3.x=-1;
    if(t>=2290 && t<2380) p3.x=1;
    if(t==2530) p2.buttons=p3.buttons=p4.buttons=start;
    return row;
}
static void script() {
    std::ofstream out("drive.txt");
    for(int t=0;t<duration;++t) {
        const auto row=controls(t);
        out<<row.foreground<<' '<<row.mask;
        for(auto& p:row.pads) out<<' '<<p.x<<' '<<p.y<<' '<<p.buttons;
        out<<'\n';
    }
    out.close();
    REQUIRE(out);
}
}
