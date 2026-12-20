// Offline trajectories for the real, platform-independent camera solver.
#include "party_layout.h"
#include <cstdio>
#include <cstdlib>

using namespace coop::spatial;
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#test); std::exit(1); } } while(false)

static int Size(unsigned m) {
    int n=0;
    for(;m;m&=m-1) ++n;
    return n;
}
static Plan Step(Tracker& t,const Frame& f,int capacity=4) {
    Solver s(f,capacity);
    const Plan p=t.Update(s);
    unsigned mask=0;
    CHECK(p.Count()<=capacity);
    double area=0;
    for(int i=0;i<p.Count();++i) {
        const auto m=p.members[i];
        CHECK(m && !(mask&m));
        mask|=m;
        const auto a=p.Tile(i);
        CHECK(a.x>=0 && a.y>=0 && a.w>0 && a.h>0 && a.x+a.w<=1 && a.y+a.h<=1);
        for(int j=0;j<i;++j) {
            const auto b=p.Tile(j);
            CHECK(a.x+a.w<=b.x || b.x+b.w<=a.x || a.y+a.h<=b.y || b.y+b.h<=a.y);
        }
        area+=a.w*a.h;
    }
    CHECK(mask==f.active && std::abs(area-1.)<1.e-9);
    if(p.first!=5) CHECK(p.Count()==2 && mask==15 && Size(p.members[0])==(p.first==4?1:3));
    return p;
}
static int Index(const Plan& p,int i) {
    for(int j=0;j<p.Count();++j) if(p.members[j]&(1u<<i)) return j;
    CHECK(false);
    return 0;
}
static Rect Tile(const Plan& p,int i) {return p.Tile(Index(p,i));}

static void Rosters() {
    int order[]={0,1,2,3};
    do {
        for(unsigned mask=1;mask<16;++mask) {
            Frame f{mask};
            for(int i=0;i<4;++i)
                f.actor[i]={order[i]&1?240.:-240.,order[i]&2?180.:-180.};
            Tracker t;
            for(int k:{1,2,3,4,3,2,1}) {
                const auto p=Step(t,f,k);
                if(k>=Size(mask)) CHECK(p.Count()==Size(mask));
                else CHECK(p.Count()==k || k==3);
            }
        }
    } while(std::next_permutation(order,order+4));
    for(unsigned mask=1;mask<16;++mask) for(unsigned solo=0;solo<16;++solo) {
        Tracker t;
        CHECK(Step(t,Frame{mask,solo}).Count()==Size(mask&solo)+int((mask&~solo)!=0));
    }
    puts("PASS all sparse rosters, camera loss and recovery, corner permutations and legacy private panels");
}

static void Crossings() {
    for(int hz:{30,60,120,144}) for(bool vertical:{false,true})
        for(int a=0;a<4;++a) for(int b=a+1;b<4;++b) {
            Frame f{(1u<<a)|(1u<<b)};
            f.seconds=1./hz;
            Tracker t;
            for(int n=0;n<=2*hz;++n) {
                const double x=(std::min)(120.,-120.+180.*n/hz);
                f.actor[a]=vertical?Position{0,x}:Position{x,0};
                f.actor[b]=vertical?Position{0,-x}:Position{-x,0};
                const auto p=Step(t,f);
                CHECK(p.shape==(vertical?2:1) && p.members[0]==(1u<<a));
            }
            f.actor[a]=f.actor[b]={};
            for(int n=0;n<hz;++n) Step(t,f);
            CHECK(t.current.Count()==1);
            f.actor[a]=vertical?Position{0,180}:Position{180,0};
            CHECK(Step(t,f).members[0]==(1u<<b));
        }
    puts("PASS every pair crosses quickly on both axes at 30-144 Hz without a false reunion or side swap");
}

static void Clocks() {
    for(int hz:{30,60,120,144}) for(bool tandem:{false,true}) {
        Frame f{3};
        f.seconds=1./hz;
        Tracker t;
        f.actor[0]={-200,0};
        f.actor[1]={200,0};
        CHECK(Step(t,f).Count()==2);
        int n=0;
        while(t.current.Count()==2 && ++n<=hz) {
            f.actor[0]={150.*n/hz,0};
            f.actor[1]={80.+(tandem?150.:100.)*n/hz,0};
            Step(t,f);
        }
        const double seconds=n*f.seconds, target=tandem?.35:.65;
        CHECK(seconds+1.e-9>=target && seconds<target+f.seconds+1.e-9);
    }
    for(int hz:{30,60,120,144}) {
        Frame f{3};
        f.seconds=1./hz;
        Tracker t;
        Step(t,f);
        f.actor[1].x=150;
        for(int n=0;n<hz/16;++n) CHECK(Step(t,f).Count()==1);
        f.actor[1].x=140;
        CHECK(Step(t,f).Count()==1);
        f.actor[1].x=150;
        int n=0;
        while(t.current.Count()==1 && ++n<=hz) Step(t,f);
        CHECK(n*f.seconds+1.e-9>=.10 && n*f.seconds<.10+f.seconds+1.e-9);
        f.actor[1].x=0;
        for(int i=0;i<hz;++i) Step(t,f);
        CHECK(t.current.Count()==1);
        f.actor[1].x=165;
        CHECK(Step(t,f).Count()==2);
    }
    puts("PASS 350 ms tandem and 650 ms normal merge, 100 ms detour grace with immediate hard splits");
}

static void Families() {
    Tracker t;
    Frame f{15};
    for(int n=0;n<=180;++n) {
        const double angle=n*3.141592653589793/180.;
        const double x=200*std::cos(angle),y=200*std::sin(angle);
        f.actor[0]=f.actor[1]={-x,y};
        f.actor[2]=f.actor[3]={x,-y};
        const auto p=Step(t,f);
        CHECK(p.shape==1 && p.members[0]==3 && p.members[1]==12);
    }
    for(int i=0;i<4;++i) f.actor[i].y=i&1?120.:-120.;
    CHECK(Step(t,f).Count()==4);
    for(int i=0;i<4;++i) CHECK(Tile(t.current,i).x==(i<2?0.:.5));
    const auto quadrants=t.current;
    for(int i=0;i<4;++i) {
        t.Resume(quadrants,15);
        f.active=15u^(1u<<i);
        CHECK(Step(t,f).Count()==3);
        for(int j=0;j<4;++j) if(i!=j) {
            const auto prior=Tile(quadrants,j),a=Tile(t.current,j);
            CHECK(a.x<=prior.x && a.y<=prior.y && a.x+a.w>=prior.x+prior.w && a.y+a.h>=prior.y+prior.h);
        }
        const auto sparse=t.current;
        f.active=15;
        CHECK(Step(t,f).Count()==4);
        for(int j=0;j<4;++j) if(i!=j) {
            const auto prior=Tile(sparse,j),a=Tile(t.current,j);
            CHECK(prior.x<=a.x && prior.y<=a.y && prior.x+prior.w>=a.x+a.w && prior.y+prior.h>=a.y+a.h);
        }
    }
    Tracker u;
    Frame g{15};
    CHECK(Step(u,g).Count()==1);
    g.actor[0]={0,-230};
    CHECK(Step(u,g).shape==2);
    g.actor[1]={240,-230};
    const auto tee=Step(u,g);
    CHECK(tee.shape==3 && tee.members[0]==1 && tee.members[1]==2 && tee.members[2]==12);
    puts("PASS pairs orbit, subdivide on their existing sides and stay anchored across each departure and return");
}

static void Partners() {
    Frame f{7,0,{{-102,0},{-1,0},{102,0}}};
    Tracker t;
    const auto first=Step(t,f);
    CHECK(first.shape==1 && first.members[0]==3);
    for(int i=0;i<180;++i) {
        f.actor[1].x=i&1?-1.:1.;
        CHECK(Step(t,f)==first);
    }
    f.actor[1].x=60;
    const auto handoff=Step(t,f);
    CHECK(handoff.shape==1 && handoff.members[0]==1 && handoff.members[1]==6);
    f.actor[1].x=-60;
    CHECK(Step(t,f)==first);
    Frame g{15,0,{{-240,0},{-145,0},{200,-150},{200,150}}};
    Tracker u;
    CHECK(Step(u,g).Count()==3 && u.current.members[Index(u.current,0)]==3);
    g.actor[2].y=g.actor[3].y=0;
    for(int n=0;n<40;++n) Step(u,g);
    CHECK(u.current.Count()==2 && u.current.members[0]==3 && u.current.members[1]==12);
    puts("PASS jitter resistance, deliberate partner changes and reunion independent of an unchanged borderline pair");
}

static void Ratio() {
    for(int i=0;i<4;++i) for(bool vertical:{false,true}) for(int direction:{-1,1})
        for(bool large:{false,true}) {
            Frame f{15};
            f.width=large?320.:260.;
            f.height=large?240.:180.;
            f.actor[i]=vertical?Position{0,200.*direction}:Position{200.*direction,0};
            Tracker t;
            const auto p=Step(t,f);
            CHECK(p.shape==(vertical?2:1));
            const auto a=Tile(p,i);
            CHECK(std::abs((vertical?a.h:a.w)-(large?.4:.5))<1.e-9);
            f.width=220;f.height=150;
            CHECK(Step(t,f).first==5);
            f.width=320;f.height=240;
            CHECK(Step(t,f).first!=5);
        }
    puts("PASS 3+1 allocates 60/40 on either side only with viable base dimensions");
}

struct Measure {
    unsigned privateSeat=0;
    bool wideOnly=false;
    int calls=0;
    static double Check(unsigned m,Rect a,void* context) {
        auto& self=*static_cast<Measure*>(context);
        ++self.calls;
        if((m&self.privateSeat) && Size(m)>1) return 1.01;
        if(self.wideOnly && a.w<.45) return 1.4;
        return .90;
    }
};
static void Panels() {
    Measure measure;
    Frame f{15};
    f.pressure=Measure::Check;f.context=&measure;
    Tracker t;
    CHECK(Step(t,f).Count()==1);
    measure.privateSeat=4;
    CHECK(Step(t,f).Count()==2 && t.current.members[Index(t.current,2)]==4);
    measure.privateSeat=0;
    for(int n=0;n<22;++n) Step(t,f);
    CHECK(t.current.Count()==1);
    f.actor[2].x=200;
    CHECK(Step(t,f).first==6);
    measure.wideOnly=true;
    CHECK(Step(t,f).first==5);
    measure.wideOnly=false;
    CHECK(Step(t,f).first==5);
    measure.privateSeat=15;
    CHECK(Step(t,f,1).Count()==1 && Step(t,f).Count()==4);
    measure.calls=0;
    Solver s(f,4);
    s.Solve(1.);
    const int count=measure.calls;
    s.Solve(.76);
    CHECK(count>0 && count<=17*15 && measure.calls==count);
    puts("PASS immediate GUI safety splits, equal fallback, unavailable ports and cached per-pane measurements");
}

static void Resume() {
    Frame f{3,0,{{-180,0},{180,0}}};
    Tracker t;
    const auto p=Step(t,f);
    f.actor[0]=f.actor[1]={};
    for(int i=0;i<20;++i) CHECK(Step(t,f)==p);
    t.Resume(p,3);
    for(int i=0;i<20;++i) CHECK(Step(t,f)==p);
    CHECK(Step(t,f).Count()==1);
    t.Resume(p,3);
    f.actor[0].x=180;
    CHECK(Step(t,f)==p);
    t.Resume(Plan{0,{3}},3);
    f.actor[0].x=148;
    CHECK(Step(t,f).Count()==2);
    t.Resume(p,3);
    f.active=5;
    CHECK(Step(t,f).Count()==2);
    puts("PASS overlay resume keeps feasible topology, drops stale dwell and checks changed positions and seats");
}

int main() {
    Rosters();Crossings();Clocks();Families();Partners();Ratio();Panels();Resume();
}
