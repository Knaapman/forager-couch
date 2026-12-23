// This is included by party.inc so every sampled frame goes through the
// same production camera, owner, projection and culling checks as --replay.
// No window, controller, audio device, Steam connection or game file.
struct Display {int w,h,hz,world;};
const Display screens[]={{1024,768,30,180},{1280,720,60,180},{1365,767,60,180},
                         {1920,1080,60,240},{2560,1080,120,180}};
struct Direction {int x,y;};
const Direction ways[]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
int cases=0,steps=0;
auto begin=[&](unsigned mask,const Display& display) {
    ++cases;routeCase=cases;routeTick=0;
    StopViews(&one);
    party::Clear();
    for(int i=1;i<4;++i) if(mask&(1u<<i)) party::Bind(i+1,i);
    for(int i=0;i<4;++i) {
        cameras[i+1].surface=-1;
        browsing[i]=false;
        put(*actors[i],0,0);
    }
    aim=aim3=firstAim=false;
    home::Config().view=0;
    width=cameras[0].pw=display.w;height=cameras[0].ph=display.h;
    cameras[0].h=display.world;
    simulatedSeconds=1./display.hz;
};
const auto maskFor=[&](int i) {
    const auto& d=layout.displayed;
    const int k=Parent(d,1u<<i);
    CHECK(k>=0);
    return d.members[k];
};
const auto sample=[&](int n=1) {
    for(int k=0;k<n;++k) {
        ++routeTick;++steps;
        frame();
        CHECK(layout.active && layout.adaptive);
        unsigned unionMask=0;
        for(int i=0;i<panes();++i) {
            const unsigned mask=layout.displayed.members[i];
            CHECK(mask && !(mask&unionMask));
            unionMask|=mask;
        }
        CHECK(unionMask==party::Mask());
    }
};
const auto bucket=[&](int i) {
    const auto& p=roster[i+1].pane;
    return Direction{p.w>.99?0:p.x>0?1:-1,p.h>.99?0:p.y>0?1:-1};
};
const auto screenPoint=[&](int i) {
    const auto& c=cameras[layout.cuePort[i]?layout.cuePort[i]:roster[i+1].pane.view];
    return spatial::Position{(c.px+(actors[i]->x-c.x)*c.pw/c.w)/width,
                             (c.py+(actors[i]->y-6-c.y)*c.ph/c.h)/height};
};
int depart=0,wrong=0,extra=0,stuck=0,moved=0,ratioOff=0;
double maxSplit=0,maxMerge=0;
for(const auto& screen:screens)
for(unsigned mask=3;mask<16;mask+=2) for(int seat=0;seat<4;++seat) if(mask&(1u<<seat))
for(const auto& d:ways) {
    begin(mask,screen);
    const int hz=screen.hz;
    const unsigned solo=1u<<seat;
    for(int i=0;i<4;++i) if(i!=seat) put(*actors[i],i&1?6:-6,i&2?6:-6);
    sample();
    CHECK(panes()==1);
    int changes=0,splitTicks=0;
    spatial::Plan last=layout.displayed;
    spatial::Position prev[4]{};
    for(int tick=1;tick<=hz*6;++tick) {
        const double t=double(tick)/hz;
        const double radius=124.*(std::min)({2.,t,(std::max)(0.,5.-t)});
        put(*actors[seat],d.x*radius,d.y*radius);
        sample();
        const auto& plan=layout.displayed;
        if(!(plan==last)) ++changes;
        if(t>=1.9 && t<=3.) {
            if(panes()!=2 || maskFor(seat)!=solo) {++wrong;break;}
            const auto v=bucket(seat);
            if(v.x*d.x+v.y*d.y<=0) {++wrong;break;}
            if(mask==15) {
                const auto p=roster[seat+1].pane;
                const bool unequal=v.x?baseW>=300:baseH>=240;
                if(std::abs((v.x?p.w:p.h)-(unequal?.4:.5))>.002) ++ratioOff;
            }
        }
        if(panes()==2) ++splitTicks;
        for(int i=0;i<4;++i) if(mask&(1u<<i)) {
            const auto at=screenPoint(i);
            const double delta=std::hypot(at.x-prev[i].x,at.y-prev[i].y);
            if(tick>1 && plan.Count()!=last.Count()) {
                auto& worst=plan.Count()>last.Count()?maxSplit:maxMerge;
                worst=(std::max)(worst,delta);
            }
            if(t>2.65 && t<3. && i!=seat && delta>.001) ++moved;
            prev[i]=at;
        }
        last=plan;
    }
    if(!splitTicks || panes()!=1) ++stuck;
    if(changes!=2) ++extra;
    ++depart;
}
std::printf("Departures %d routes, incorrect side/group %d, extra changes %d, no reunion %d, base drift %d, ratio errors %d, max split %.4f, final merge %.4f\n",
    depart,wrong,extra,stuck,moved,ratioOff,maxSplit,maxMerge);
CHECK(wrong==0 && extra==0 && stuck==0 && moved==0 && ratioOff==0);
puts("PASS every player departs and returns across eight directions, seven rosters and five displays");

int swaps=0,stalls=0,joinJump=0,firsts=0;
double worstParked=0;
for(const auto& screen:screens)
for(bool interrupt:{false,true})
for(int solo=0;solo<4;++solo) for(int visitor=0;visitor<4;++visitor) if(solo!=visitor)
for(int dir=0;dir<4;++dir) {
    begin(15,screen);
    const auto d=ways[dir];
    const int base=solo!=0 && visitor!=0?0:solo!=1 && visitor!=1?1:2;
    const auto move=[&](int i,double x) {put(*actors[i],d.x*x,d.y*x);};
    for(int i=0;i<4;++i) move(i,i==solo?180:-180);
    sample();
    const auto& anchor=roster[solo+1];
    const auto start=bucket(solo);
    CHECK(panes()==2 && start.x*d.x+start.y*d.y==1);
    const int initial=anchor.pane.view;
    // The groups trade world positions at speed and stop. A single
    // teammate then crosses from the trio to the explorer at walking pace.
    const int hz=screen.hz;
    for(int k=1;k<=hz*2;++k) {
        const double x=180.-180.*k/hz;
        for(int i=0;i<4;++i) move(i,i==solo?x:-x);
        sample();
        CHECK(panes()==2 && maskFor(solo)==(1u<<solo) && anchor.pane.view==initial);
    }
    sample(hz/2);
    auto prev=screenPoint(solo);
    int flips=0,transfers=0;
    auto last=layout.displayed;
    for(int k=0;k<4*hz;++k) {
        if(interrupt && k==hz*3/2) {
            CHECK(panes()==3);
            SetViews(nullptr,nullptr,false);EndWorld(&one,&one);
            CHECK(!layout.active && cameras[0].visible);
        }
        move(visitor,(std::max)(-180.,180.-120.*k/hz));
        sample();
        if(!(last==layout.displayed)) {++transfers;last=layout.displayed;}
        const auto v=bucket(solo),other=bucket(base);
        if(v.x*start.x+v.y*start.y<1 || other.x*start.x+other.y*start.y>-1) ++flips;
        const auto at=screenPoint(solo);
        worstParked=(std::max)(worstParked,std::hypot(at.x-prev.x,at.y-prev.y));
        prev=at;
    }
    if(flips) ++swaps;
    if(transfers!=2) ++stalls;
    if(panes()!=2 || maskFor(solo)!=((1u<<solo)|(1u<<visitor))) ++joinJump;
    ++firsts;
}
std::printf("Crossed visitor transfers %d, lost side %d, excess changes %d, wrong pair %d, worst parked %.4f\n",
    firsts,swaps,stalls,joinJump,worstParked);

CHECK(!swaps && !stalls && !joinJump && worstParked<.07);
puts("PASS a teammate joins the distant player after both groups cross without displacing either anchor");

int changesBehind=0,readers=0;
for(const auto& screen:screens)
for(int explorer=0;explorer<4;++explorer)
for(int dir=0;dir<4;++dir) {
    const auto d=ways[dir];
    const unsigned solo=1u<<explorer;
    begin(15,screen);
    put(*actors[explorer],d.x*295.,d.y*295.);
    sample(screen.hz);
    const auto first=layout.displayed;
    CHECK(maskFor(explorer)==solo && panes()==2);
    // Gray code makes exactly one player open or close on each transition.
    // Includes two, three or four overlapping readers as well as a solo.
    for(int j=1;j<=16;++j) {
        const int flags=(j&15)^((j&15)>>1);
        for(int i=0;i<4;++i) browsing[i]=!!(flags&(1<<i));
        sample(screen.hz/3);
        if(!(first==layout.displayed)) ++changesBehind;
        for(int i=0;i<4;++i) {
            const auto* panels=home::vitals::CurrentPanels(i+1,width,height);
            CHECK(panels && panels->panels==(unsigned(flags)&maskFor(i)));
            const auto point=screenPoint(i);
            CHECK(point.y*height>=panels->free.y1 && point.y*height<=panels->free.y2);
            if(!browsing[i]) continue;
            const auto& b=panels->panel[i+1].box;
            const auto& pane=roster[i+1].pane;
            CHECK(b.x1>=pane.x*width && b.x2<=(pane.x+pane.w)*width+.01);
            CHECK(b.y1>=pane.y*height && b.y2<=(pane.y+pane.h)*height+.01);
        }
        ++readers;
    }
}
std::printf("Wandering with stacked panels %d combinations, reshuffles %d\n",readers,changesBehind);
CHECK(changesBehind==0);
puts("PASS every backpack combination keeps a compact trio and a distant player on their own sides");

// Place each participant at any of the four corners, including arbitrary
// pairs or trios at the same corner. Use every distinct assignment and
// every roster with a host, then drop a guest and restore their position.
int assignments=0,dropouts=0,missed=0;
for(unsigned mask=3;mask<16;mask+=2) for(int code=0;code<256;++code) {
    auto corner=[&](int i){return (code>>(i*2))&3;};
    bool duplicate=false;
    for(int i=1;i<4;++i) if(!(mask&(1u<<i)) && corner(i)) duplicate=true;
    if(duplicate) continue;
    begin(mask,screens[assignments%5]);
    for(int i=0;i<4;++i) put(*actors[i],corner(i)&1?236:-236,corner(i)&2?204:-204);
    const auto correct=[&]() {
        for(int i=0;i<4;++i) if(party::Joined(i+1)) {
            unsigned group=0;
            for(int j=0;j<4;++j) if(corner(i)==corner(j) && party::Joined(j+1)) group|=1u<<j;
            if(maskFor(i)!=group) return false;
        }
        return true;
    };
    sample(2);
    if(!correct()) ++missed;
    if(party::Count()>=3) for(int i=1;i<4;++i) if(mask&(1u<<i)) {
        party::Leave(i+1);sample(4);
        if(!correct()) ++missed;
        party::Bind(i+1,i);sample(5);
        if(!correct()) ++missed;
        ++dropouts;
    }
    for(int i=0;i<4;++i) put(*actors[i],0,0);
    sample(int(1.25/simulatedSeconds));
    if(panes()!=1) ++missed;
    ++assignments;
}
std::printf("Assignments %d, hot reconnects %d, failures %d\n",assignments,dropouts,missed);
CHECK(assignments==496 && dropouts==1152 && !missed);
puts("PASS every corner assignment with arbitrary pairs, trios, sparse roster, hot reconnect and full regroup");

// Pull cameras out from under active views. Simulate an interrupted
// return while two guests keep moving in other parts of the world.
int outages=0,restoreFailures=0;
for(const auto& screen:screens)
for(int startPort=1;startPort<=4;++startPort)
for(int lost=1;lost<=4;++lost) {
    begin(15,screen);
    for(int i=0;i<4;++i) put(*actors[i],i&1?300:-300,i&2?250:-250);
    sample(25);CHECK(panes()==4);
    Cam reserved[5]{};
    for(int k=0;k<lost;++k) {
        const int i=1+(startPort-1+k)%4;
        cameras[i].surface=53;
        reserved[i]=cameras[i];
    }
    if(lost==4) {
        frame(30);steps+=30;
        CHECK(!layout.active && cameras[0].visible);
    } else {
        sample(20);
        CHECK(panes()<=4-lost);
        for(int i=0;i<4;++i) CHECK(cameras[roster[i+1].pane.view].surface<0);
    }
    for(int i=1;i<=4;++i) if(reserved[i].surface==53) {
        auto& c=cameras[i];
        const auto& r=reserved[i];
        CHECK(c.visible==r.visible && c.surface==r.surface && c.px==r.px && c.py==r.py &&
              c.pw==r.pw && c.ph==r.ph && c.x==r.x && c.y==r.y && c.w==r.w && c.h==r.h);
        // The native surface owner releases the view and hides its port.
        c.surface=-1;c.visible=false;
    }
    frame(90);steps+=90;
    if(!layout.active || panes()!=4) ++restoreFailures;
    ++outages;
}
std::printf("Camera shortages %d, recovery failures %d\n",outages,restoreFailures);
CHECK(!restoreFailures);
puts("PASS lost, reserved and restored cameras recover four independent views without a roster change");

// Mix independently moving actors with personal overlays, building,
// different camera scales, a momentarily unavailable actor and a reward.
// Reproduce any failure with the same route number and tick.
int mixed=0,allBuilders=0,allReaders=0,barriers=0,unstable=0;
yyc::CInstance ghosts[]={{11,0,0},{12,0,0},{13,0,0},{14,0,0}};
for(const auto& screen:screens)
for(unsigned mask=3;mask<16;mask+=2)
for(unsigned run=0;run<8;++run) {
    begin(mask,screen);
    unsigned seed=mask*293+run*461+screen.w;
    const auto next=[&](){seed=1664525u*seed+1013904223u;return seed>>8;};
    const int hz=screen.hz;
    int modeFor[4]{},stepX[4]{},stepY[4]{};
    for(int tick=0;tick<12*hz;++tick) {
        simulatedSeconds=(tick%83==46?2.:tick%83==47?.6:1.)/hz;
        const double t=double(tick)/hz;
        if(tick%(hz/2)==0) {
            for(int i=0;i<4;++i) {
                modeFor[i]=t<1?0:t<1.6?1:t<2.6?2:t>=10?0:int(next()%4);
                stepX[i]=int(next()%3)-1;
                stepY[i]=int(next()%3)-1;
            }
        }
        for(int i=0;i<4;++i) {
            const double a=i*1.57079632679+run*.78;
            const double spread=t<2?42.:t>9?15.:244.;
            const double x=spread*std::cos(a+t*(.56+.04*i));
            const double y=spread*.83*std::sin(a+t*(.85-.05*i));
            put(*actors[i],x,y);
            browsing[i]=modeFor[i]==1;
            ghostFor[i]=modeFor[i]==2?&ghosts[i]:nullptr;
            const double reach=run%2?54.:175.;
            put(ghosts[i],x+stepX[i]*reach,y+stepY[i]*reach);
        }
        if(tick==hz*4+7 || tick==hz*8-1) {
            SetViews(nullptr,nullptr,false);EndWorld(&one,&one);
            CHECK(!layout.active && cameras[0].visible);
            CHECK(!home::vitals::CurrentPanels(1,width,height));
            ++barriers;
        }
        if((mask&2) && tick==hz*6) {
            missing=true;frame();missing=false;++steps;
            CHECK(!layout.active && cameras[0].visible);
        }
        if(tick==hz*5 || tick==hz*7) {
            const auto& d=tick==hz*5?screens[(run+1)%5]:screen;
            width=cameras[0].pw=d.w;height=cameras[0].ph=d.h;
            cameras[0].h=d.world;
        }
        sample();
        if(layout.panels==15) ++allReaders;
        if(layout.placing==15) ++allBuilders;
        for(int i=0;i<4;++i) if(party::Joined(i+1)) {
            const auto* ui=home::vitals::CurrentPanels(i+1,width,height);
            CHECK(ui && ui->free.x2>ui->free.x1);
            if(!ghostFor[i]) continue;
            const auto& c=cameras[roster[i+1].pane.view];
            const double x=c.px+(ghosts[i].x-c.x)*c.pw/c.w;
            const double y=c.py+(ghosts[i].y-6-c.y)*c.ph/c.h;
            CHECK(x>ui->free.x1 && x<ui->free.x2 && y>ui->free.y1 && y<ui->free.y2);
        }
    }
    CHECK(panes()==1 && !layout.panels && !layout.placing);
    // A settled camera should eventually stop changing. Exercise busy
    // mixed layouts as well as standing still without a menu.
    for(int i=0;i<4;++i) {
        put(*actors[i],(int(next()%5)-2)*66.,(int(next()%5)-2)*43.);
        browsing[i]=!!(next()&1);
        if(!browsing[i] && next()%3==0) {
            ghostFor[i]=&ghosts[i];
            ghosts[i].x=actors[i]->x+100;ghosts[i].y=actors[i]->y;
        }
    }
    sample(2*hz);
    const auto settled=layout.displayed;
    for(int tick=0;tick<hz;++tick) {sample();if(!(settled==layout.displayed)) ++unstable;}
    for(int i=0;i<4;++i) ghostFor[i]=nullptr;
    ++mixed;
}
std::printf("Mixed paths %d, interruptions %d, simultaneous building/reading frames %d/%d, unstable at rest %d\n",
    mixed,barriers,allBuilders,allReaders,unstable);
CHECK(allBuilders>0 && allReaders>0 && !unstable);
puts("PASS moving groups, mixed menus and placement, four simultaneous cursors, resize, overlay recovery and late frames");

// The stationary group is already browsing when someone leaves. Take
// each path with only the first reader, then everyone else browsing.
int camp=0,torn=0,behind=0,shuffle=0;
for(const auto& screen:screens)
for(int explorer=0;explorer<4;++explorer)
for(const auto& d:ways) for(int readersAtCamp:{1,3}) {
    begin(15,screen);
    for(int r=0;r<readersAtCamp;++r) browsing[(explorer+r+1)%4]=true;
    sample(screen.hz);
    CHECK(panes()==1);
    int changes=0;
    auto last=layout.displayed;
    const auto watch=[&]() {
        sample();
        if(!(layout.displayed==last)){++changes;last=layout.displayed;}
    };
    for(int k=1;k<=screen.hz*2;++k) {
        const double r=125.*k/screen.hz;
        put(*actors[explorer],r*d.x,r*d.y);
        watch();
    }
    const auto v=bucket(explorer);
    if(panes()!=2 || maskFor(explorer)!=(1u<<explorer)) ++torn;
    if(v.x*d.x+v.y*d.y<=0) ++behind;
    for(int k=0;k<screen.hz;++k) watch();
    if(changes!=1) ++shuffle;
    put(*actors[explorer],0,0);
    sample(screen.hz*2);
    CHECK(panes()==2 && last==layout.displayed);
    // The party is close enough to merge. The readers keep their dock
    // until they finish, then the original reunion rule takes over.
    for(auto& open:browsing) open=false;
    sample(screen.hz*2);
    CHECK(panes()==1);
    ++camp;
}
std::printf("Already browsing at camp %d, party split %d, wrong side %d, extra changes %d\n",camp,torn,behind,shuffle);
CHECK(!torn && !behind && !shuffle);
puts("PASS a scout can leave and return while camp keeps its menus in place until closed");

// Start with two distant pairs. Cut either half or both halves in two,
// then reunite just the adjacent quarters of a T or grid. Mirror/rotate
// the whole route and put each controller on both sides of a closing seam.
int partial=0,aborts=0,cueFrames[3]{};
double lastJump[3]{},parkedDrift=0;
const int beforePartial=steps;
for(const auto& screen:screens)
for(int dir=0;dir<4;++dir) for(int role=0;role<4;++role)
for(int route=0;route<3;++route) for(bool cross:{false,true}) {
    const auto d=ways[dir];
    const int a=role,b=(a+1)%4,c=(a+2)%4,e=(a+3)%4;
    const unsigned pair=(1u<<a)|(1u<<b),opposite=15u^pair;
    const bool grid=route!=0,both=route==2;
    const int from=grid?4:3,to=route==1?3:2;
    begin(15,screen);
    const auto spread=[&](double first,double second) {
        const auto place=[&](int i,double along,double across) {
            put(*actors[i],d.x*along-d.y*across,d.y*along+d.x*across);
        };
        place(a,220,-first);place(b,220,first);
        place(c,-220,-second);place(e,-220,second);
    };
    spread(3,3);
    sample(2);
    CHECK(panes()==2 && maskFor(a)==pair && maskFor(c)==opposite);
    spread(147,grid?147:3);
    sample(screen.hz/2);
    CHECK(panes()==from && maskFor(a)==(1u<<a) && maskFor(b)==(1u<<b));
    CHECK(maskFor(c)==(grid?1u<<c:opposite));
    const auto split=layout.displayed;
    const auto anchors=roster;
    spatial::Position parked[4]{};
    for(int i=0;i<4;++i) parked[i]=screenPoint(i);
    const auto checkSplit=[&]() {
        CHECK(layout.displayed==split);
        for(int i=0;i<4;++i) CHECK(roster[i+1].pane.view==anchors[i+1].pane.view);
    };
    const auto watch=[&]() {
        // sample() verifies culling, tiling, camera ownership, actor
        // visibility and the one eligible prompt view for every seat.
        sample();
        for(int i=0;i<4;++i) {
            const bool joining=(pair&(1u<<i))!=0;
            const auto v=bucket(i);
            CHECK(v.x*d.x+v.y*d.y==(joining?1:-1));
            const auto& homePane=roster[i+1].pane;
            const auto cue=layout.cuePort[i];
            if(cue) {
                const int sibling=i==a?b:i==b?a:i==c?e:c;
                CHECK((joining || both) && cue==roster[sibling+1].pane.view);
                ++cueFrames[route];
            }
            if(!joining && !both) {
                const auto& old=anchors[i+1].pane;
                CHECK(homePane.view==old.view && homePane.x==old.x && homePane.y==old.y &&
                      homePane.w==old.w && homePane.h==old.h);
                const auto point=screenPoint(i);
                parkedDrift=(std::max)(parkedDrift,std::hypot(point.x-parked[i].x,point.y-parked[i].y));
            }
        }
    };
    const auto approach=[&]() {
        const double gap=cross?-16.:16.;
        spread(gap,both?gap:grid?147:3);
    };
    if(cross) {
        // Pull the players back apart in the middle of an actual fold.
        // No ownership or cue may survive in the neighbour's crop.
        approach();
        bool interrupted=false;
        for(int k=0;k<screen.hz*3/2;++k) {
            if(!interrupted && layout.mergeAge>0 &&
               (layout.cuePort[a] || layout.cuePort[b] || layout.mergeAge>=.20)) {
                spread(147,grid?147:3);
                interrupted=true;
            }
            watch();checkSplit();
            if(interrupted) {
                CHECK(!layout.mergeAge);
                for(int port:layout.cuePort) CHECK(!port);
            }
        }
        CHECK(interrupted);
        ++aborts;
    }
    approach();
    bool folding=false,joined=false;
    for(int k=0;k<screen.hz*3/2;++k) {
        spatial::Position prev[4]{};
        for(int i=0;i<4;++i) prev[i]=screenPoint(i);
        watch();
        if(panes()==from) {
            CHECK(!joined);
            checkSplit();
            if(layout.mergeAge>0) folding=true;
            continue;
        }
        CHECK(folding && panes()==to && maskFor(a)==pair);
        CHECK(maskFor(c)==(to==3?1u<<c:opposite));
        if(!joined) {
            for(int i=0;i<4;++i) {
                const auto point=screenPoint(i);
                const double jump=std::hypot(point.x-prev[i].x,point.y-prev[i].y);
                lastJump[route]=(std::max)(lastJump[route],jump);
            }
            joined=true;
        }
    }
    CHECK(joined);
    ++partial;
}
std::printf("Partial folds %d routes, %d frames, %d interrupts, %d transferred cue seat-frames, parked drift %.5f, max final jump 3->2 %.5f, 4->3 %.5f, 4->2 %.5f\n",
    partial,steps-beforePartial,aborts,cueFrames[0]+cueFrames[1]+cueFrames[2],parkedDrift,lastJump[0],lastJump[1],lastJump[2]);
CHECK(partial==480 && aborts==240);
// Bound the visual result in normalized screen coordinates, independent
// of the transition duration and the exact samples of the easing curve.
CHECK(parkedDrift<.005);
for(int i=0;i<3;++i) CHECK(cueFrames[i]>0 && lastJump[i]<.03);
puts("PASS mirrored T and grid folds preserve unrelated cameras, cancel safely and transfer prompts within each pair");

std::printf("Isolated camera scenarios: %d routes, %d simulated frames\n",cases,steps);
return 0;
