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
    for(int hz:{30,60,120,144}) for(bool combat:{false,true}) {
        Frame f{3};
        f.combat=combat;
        f.seconds=1./hz;
        Tracker t;
        Step(t,f);
        f.actor[1].x=148;
        for(int n=0;n<hz/(combat?16:7);++n) CHECK(Step(t,f).Count()==1);
        f.actor[1].x=140;
        CHECK(Step(t,f).Count()==1);
        f.actor[1].x=148;
        int n=0;
        while(t.current.Count()==1 && ++n<=hz) Step(t,f);
        const double grace=combat?.10:.18;
        CHECK(n*f.seconds+1.e-9>=grace && n*f.seconds<grace+f.seconds+1.e-9);
        f.actor[1].x=0;
        for(int i=0;i<hz;++i) Step(t,f);
        CHECK(t.current.Count()==1);
        f.actor[1].x=165;
        CHECK(Step(t,f).Count()==2);
    }
    puts("PASS 350/650 ms merges, 180 ms shallow detour grace, 100 ms combat response and immediate hard splits");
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

static unsigned Group(const Plan& p,int i) {return p.members[Index(p,i)];}
static bool Overlap(Rect a,Rect b) {
    return a.x<b.x+b.w && b.x<a.x+a.w && a.y<b.y+b.h && b.y<a.y+a.h;
}
static void Hold(Tracker& t,const Frame& f,int n=60) {
    for(int tick=0;tick<n;++tick) Step(t,f);
}
static void Stable(const Plan& before,const Plan& after,int seat,const Frame& f) {
    if(Overlap(Tile(before,seat),Tile(after,seat))) return;
    std::fprintf(stderr,"Seat %d moved when shape %d (%x,%x,%x,%x) became %d (%x,%x,%x,%x) at",
        seat+1,before.shape,before.members[0],before.members[1],before.members[2],before.members[3],
        after.shape,after.members[0],after.members[1],after.members[2],after.members[3]);
    for(auto a:f.actor) std::fprintf(stderr," (%.2f,%.2f)",a.x,a.y);
    std::fprintf(stderr,"\n");
    CHECK(false);
}
// Rotate and mirror a path. Test screen-space symmetry separately from
// membership; a tall or wide pane can be the better fit on different axes.
static Position Axis(int orientation,double x,double y=0) {
    if(orientation&1) x=-x;
    if(orientation&2) y=-y;
    return orientation&4?Position{y,x}:Position{x,y};
}
static void Departures() {
    int runs=0;
    for(unsigned mask=1;mask<16;++mask) if(Size(mask)>1)
        for(int i=0;i<4;++i) if(mask&(1u<<i))
            for(int x=-1;x<=1;++x) for(int y=-1;y<=1;++y) if(x || y)
                for(int width:{240,320,420}) {
                    Frame f{mask};
                    f.width=width;
                    Tracker t;
                    int changes=0;
                    for(int tick=0;tick<=210;++tick) {
                        const double d=4.*(std::max)(0,72-std::abs(72-tick));
                        f.actor[i]={x*d,y*d};
                        const auto prior=t.current;
                        const auto p=Step(t,f);
                        if(tick && !(p==prior)) ++changes;
                        if(tick==72) CHECK(p.Count()==2);
                        if(p.Count()==1) continue;
                        CHECK(p.Count()==2 && Group(p,i)==(1u<<i));
                        const auto r=Tile(p,i);
                        if(p.shape==1) CHECK((x<0 && r.x==0) || (x>0 && r.x>0));
                        if(p.shape==2) CHECK((y<0 && r.y==0) || (y>0 && r.y>0));
                    }
                    CHECK(t.current.Count()==1 && changes==2);
                    ++runs;
                }
    CHECK(runs==672);
    puts("PASS 672 round trips covering every seat, edge, diagonal and sparse multi-seat roster at three widths");
}

static void Trios(int a,int b,int c,int dir) {
    Frame f{(1u<<a)|(1u<<b)|(1u<<c)};
    Tracker t;
    f.actor[a]=Axis(dir,-220);
    f.actor[b]=f.actor[c]=Axis(dir,220);
    const auto columns=Step(t,f);
    CHECK(columns.Count()==2 && Group(columns,a)==(1u<<a));
    for(int tick=0;tick<=70;++tick) {
        f.actor[b]=Axis(dir,220,-3.*tick);
        const auto p=Step(t,f);
        Stable(columns,p,a,f);
        Stable(columns,p,c,f);
    }
    const auto tee=t.current;
    CHECK(tee.Count()==3);
    for(int tick=0;tick<=110;++tick) {
        f.actor[b]=Axis(dir,220.-4.*tick,-210.);
        const auto p=Step(t,f);
        CHECK(p==tee);
    }
    for(int tick=0;tick<=70;++tick) {
        f.actor[b]=Axis(dir,-220,-210.+3.*tick);
        const auto p=Step(t,f);
        Stable(tee,p,a,f);Stable(tee,p,c,f);
    }
    Hold(t,f);
    CHECK(t.current.Count()==2 && Group(t.current,a)==Group(t.current,b));
    Stable(columns,t.current,a,f);Stable(columns,t.current,c,f);
    f.actor[c]=f.actor[a];
    Hold(t,f);
    CHECK(t.current.Count()==1);
}

static void Branches() {
    int order[]={0,1,2,3};
    do {
        const int a=order[0],b=order[1],c=order[2],d=order[3];
        for(int dir=0;dir<8;++dir) {
            Trios(a,b,c,dir);
            Frame f{15};
            Tracker t;
            for(int tick=0;tick<=60;++tick) {
                f.actor[a]=f.actor[b]=Axis(dir,-4.*tick);
                f.actor[c]=f.actor[d]=Axis(dir,4.*tick);
                Step(t,f);
            }
            const auto halves=t.current;
            CHECK(halves.Count()==2 && Group(halves,a)==((1u<<a)|(1u<<b)));
            for(int tick=0;tick<=60;++tick) {
                f.actor[a]=Axis(dir,-240,-4.*tick);
                const auto p=Step(t,f);
                CHECK(Group(p,c)==Group(halves,c));
                for(int i=0;i<4;++i) Stable(halves,p,i,f);
            }
            const auto tee=t.current;
            CHECK(tee.Count()==3 && Group(tee,a)==(1u<<a) && Group(tee,b)==(1u<<b));
            for(int tick=0;tick<=60;++tick) {
                f.actor[d]=Axis(dir,240,4.*tick);
                const auto p=Step(t,f);
                for(int i=0;i<4;++i) Stable(tee,p,i,f);
            }
            CHECK(t.current.Count()==4);
            f.actor[b]=f.actor[a];f.actor[c]=f.actor[d];
            Hold(t,f);
            CHECK(t.current==halves);
        }
    } while(std::next_permutation(order,order+4));
    puts("PASS 192 sparse triplet transfers and 192 pair splits through both T axes, four corners and reunions");
}

static void Transfers() {
    int order[]={0,1,2,3};
    do {
        const int solo=order[0],visitor=order[1],a=order[2],b=order[3];
        for(int dir:{0,1,4,5}) {
            Frame f{15};
            Tracker t;
            for(int tick=0;tick<=120;++tick) {
                const double x=180.-3.*tick;
                f.actor[solo]=Axis(dir,x);
                f.actor[visitor]=Axis(dir,-x);
                f.actor[a]=Axis(dir,-x,-6);f.actor[b]=Axis(dir,-x,6);
                const auto prior=t.current;
                const auto p=Step(t,f);
                CHECK(p.Count()==2 && Group(p,solo)==(1u<<solo));
                if(tick) CHECK(p==prior);
            }
            const auto crossed=t.current;
            // The lone player and the two stationary teammates have
            // crossed. A fourth player changes teams via a temporary pane.
            for(int tick=0;tick<160;++tick) {
                f.actor[visitor]=Axis(dir,(std::max)(-180.,180.-4.*tick));
                const auto p=Step(t,f);
                Stable(crossed,p,solo,f);
                Stable(crossed,p,a,f);
                Stable(crossed,p,b,f);
                CHECK(Group(p,a)==Group(p,b));
            }
            CHECK(t.current.Count()==2 && Group(t.current,solo)==((1u<<solo)|(1u<<visitor)));
            f.actor[solo]=f.actor[visitor]=f.actor[a];
            Hold(t,f);
            CHECK(t.current.Count()==1);
        }
    } while(std::next_permutation(order,order+4));
    puts("PASS 96 crossed 3+1 groups, moving partner transfers and complete reunions");
}

static void Staggered() {
    const Position goals[]={{-247,-214},{209,-179},{-173,221},{239,185}};
    int order[]={0,1,2,3};
    do {
        for(int dir=0;dir<8;++dir) {
            Tracker t;
            Frame f{15};
            for(int stage=0;stage<4;++stage) {
                const int seat=order[stage];
                const auto target=goals[seat];
                for(int n=0;n<=76;++n) {
                    const double u=n/76.;
                    f.actor[seat]=Axis(dir,u*target.x,u*target.y);
                    const auto prior=t.current;
                    const auto p=Step(t,f);
                    for(int j=0;j<stage;++j) {
                        const int parked=order[j];
                        CHECK(Group(p,parked)==(1u<<parked));
                        Stable(prior,p,parked,f);
                    }
                }
                CHECK(t.current.Count()==(std::min)(4,stage+2));
            }
            const auto settled=t.current;
            Hold(t,f,30);
            CHECK(t.current==settled);
        }
    } while(std::next_permutation(order,order+4));
    puts("PASS 192 asymmetric four-corner departure orders keep parked solo panes anchored");
}

static void Joins() {
    int order[]={0,1,2,3};
    do {
        const int a=order[0],b=order[1],c=order[2],d=order[3];
        for(int dir=0;dir<8;++dir) {
            Tracker t;
            Frame f{(1u<<a)|(1u<<b)};
            f.actor[a]=Axis(dir,-200,-45);
            f.actor[b]=Axis(dir,200,45);
            const auto first=Step(t,f);
            std::swap(f.actor[a],f.actor[b]);
            CHECK(Step(t,f)==first);
            f.actor[c]=f.actor[a];
            f.active|=1u<<c;
            auto p=Step(t,f);
            CHECK(p.Count()==2 && Group(p,a)==Group(p,c));
            Stable(first,p,a,f);Stable(first,p,b,f);
            f.actor[d]=f.actor[b];
            f.active=15;
            p=Step(t,f);
            CHECK(p.Count()==2 && Group(p,a)==Group(p,c) && Group(p,b)==Group(p,d));
            Stable(first,p,a,f);Stable(first,p,b,f);
            // The original controllers leave in sequence. New seats
            // should keep the same panes when playing alone.
            f.active^=1u<<a;
            p=Step(t,f);
            CHECK(p.Count()==2);
            Stable(first,p,b,f);
            CHECK(Overlap(Tile(first,a),Tile(p,c)));
            f.active^=1u<<b;
            const auto remaining=Step(t,f);
            CHECK(remaining.Count()==2);
            Stable(p,remaining,c,f);Stable(p,remaining,d,f);
            f.active=15;
            CHECK(Step(t,f).Count()==2);
            Stable(remaining,t.current,c,f);Stable(remaining,t.current,d,f);
        }
    } while(std::next_permutation(order,order+4));
    puts("PASS 192 crossed hot joins, replacement of original seats and simultaneous returns");
}

static void Shuffled() {
    const Position goals[]={{-234,-214},{209,-179},{-193,219},{237,181}};
    int order[]={0,1,2,3};
    do {
        for(int dir=0;dir<8;++dir) {
            const int a=order[0],b=order[1],c=order[2],d=order[3];
            Frame f{15};
            Tracker t;
            for(int i=0;i<4;++i) f.actor[i]=Axis(dir,goals[i].x,goals[i].y);
            const auto grid=Step(t,f);
            CHECK(grid.Count()==4);
            f.actor[b]=f.actor[a];
            Hold(t,f);
            CHECK(t.current.Count()==3 && Group(t.current,a)==Group(t.current,b));
            Stable(grid,t.current,c,f);Stable(grid,t.current,d,f);
            const auto tee=t.current;
            f.actor[d]=f.actor[c];
            Hold(t,f);
            CHECK(t.current.Count()==2 && Group(t.current,a)==Group(t.current,b) && Group(t.current,c)==Group(t.current,d));
            Stable(tee,t.current,a,f);Stable(tee,t.current,c,f);
            f.actor[b]=f.actor[c];
            Hold(t,f);
            CHECK(t.current.Count()==2 && Group(t.current,a)==(1u<<a));
            f.actor[a]=f.actor[c];
            Hold(t,f);
            CHECK(t.current.Count()==1);
        }
    } while(std::next_permutation(order,order+4));
    puts("PASS 192 asymmetric adjacent and diagonal pairings followed by triple and full regrouping");
}

static void Scarcity() {
    Frame f{3,0,{{-200,0},{200,0}}};
    double angle=1;
    f.context=&angle;
    f.pressure=[](unsigned mask,Rect tile,void* context) {
        if(mask==3) return 2.;
        if(mask==2) return 0.;
        const double a=*static_cast<double*>(context);
        return a==0?(tile.w==1.?0.:1.02):1.02+(tile.w==1.?a:-a)*.0004;
    };
    Tracker t;
    const auto columns=Step(t,f);
    CHECK(columns.shape==1);
    for(int tick=0;tick<120;++tick) {
        angle=tick%2?1.:-1.;
        CHECK(Step(t,f)==columns);
    }
    angle=0;
    CHECK(Step(t,f).shape==2);
    puts("PASS distant builder cursor jitter does not rotate equally overloaded panes, a safe pane wins immediately");
}

static void ExtendedReunions() {
    // At 320x180, these separations fit the full dimension for a
    // reunion, but do not fit the equivalent half-width/height pane.
    int order[]={0,1,2,3};
    do {
        const int a=order[0],b=order[1],c=order[2],d=order[3];
        for(int dir:{0,1,4,5}) for(bool triple:{false,true}) {
            Frame f{15};
            Tracker t;
            const bool tall=(dir&4)!=0;
            const double radius=tall?30.:50.;
            f.actor[a]=Axis(dir,-220,-180);f.actor[b]=Axis(dir,-220,180);
            f.actor[c]=Axis(dir,220,-180);f.actor[d]=Axis(dir,220,180);
            CHECK(Step(t,f).Count()==4);
            f.actor[a]=Axis(dir,-220-radius);f.actor[b]=Axis(dir,-220+radius);
            Hold(t,f);
            CHECK(t.current.Count()==3 && Group(t.current,a)==Group(t.current,b));
            CHECK((tall?Tile(t.current,a).h:Tile(t.current,a).w)==1.);
            f.actor[c]=Axis(dir,triple?-220:220-radius);
            f.actor[d]=Axis(dir,triple?220:220+radius);
            Hold(t,f);
            const auto halves=t.current;
            CHECK(halves.shape==(tall?1:2));
            CHECK(Group(halves,a)==Group(halves,b) && Group(halves,a)!=Group(halves,d));
            CHECK(Group(halves,c)==Group(halves,triple?a:d));
            Hold(t,f);
            CHECK(t.current==halves);
            f.actor[d]=Axis(dir,-220+radius*.5);
            f.actor[c]=Axis(dir,-220-radius*.5);
            Hold(t,f);
            CHECK(t.current.Count()==1);
        }
    } while(std::next_permutation(order,order+4));
    puts("PASS 192 extended reunions needing the long arm of a T, then full-width or full-height pair and trio panes");
}

static void IslandCorners() {
    // All seats wait at separate corners, then follow a dogleg around
    // a building. Direction changes and running into a wall must not
    // trade panes or leave a stale reunion timer behind.
    int order[]={0,1,2,3};
    do {
        for(int hz:{30,60,120}) {
            Measure meter;
            Frame f{15};
            f.seconds=1./hz;
            f.pressure=Measure::Check;f.context=&meter;
            Tracker t;
            for(int k=0;k<4;++k)
                f.actor[order[k]]={k&1?200.:-200.,k&2?175.:-175.};
            const auto grid=Step(t,f);
            CHECK(grid.Count()==4);
            for(int k=0;k<hz;++k) {
                f.actor[order[1]].x=200.+(k%2?1.:-1.);
                meter.calls=0;
                CHECK(Step(t,f)==grid && meter.calls==4);
            }
            auto& scout=f.actor[order[1]];
            // Briefly beside a teammate at a tree, then diverted around it.
            scout={-155.,-175.};
            for(int k=0;k<hz/4;++k) CHECK(Step(t,f)==grid);
            scout.y=-55.;
            CHECK(Step(t,f)==grid && t.age==0.);
            scout={-155.,-175.};
            for(int k=0;k<hz/4;++k) CHECK(Step(t,f)==grid);
            for(int k=0;k<hz;++k) Step(t,f);
            CHECK(t.current.Count()==3 && Group(t.current,order[0])==Group(t.current,order[1]));
            for(int k=0;k<4;++k) f.actor[k]={20.*(k%2),22.*(k/2)};
            for(int k=0;k<hz;++k) Step(t,f);
            CHECK(t.current.Count()==1);
            // On a tiny island, repeated bumps near the split threshold
            // remain a single view. A genuine departure still splits.
            for(int k=0;k<hz;++k) {
                scout.x=k%2?147.:144.;
                CHECK(Step(t,f).Count()==1);
            }
            scout.x=210.;
            CHECK(Step(t,f).Count()==2);
        }
    } while(std::next_permutation(order,order+4));
    puts("PASS 72 island detours, stopped approaches and distant four-pane measurement bounds");
}

int main() {
    IslandCorners();
    Rosters();Crossings();Clocks();Families();Partners();Ratio();Panels();Resume();
    Departures();Branches();Transfers();Staggered();Joins();Shuffled();Scarcity();ExtendedReunions();
}
