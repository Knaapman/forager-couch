// Repeat the real WorldControl and GUI paths with simulated room cameras.
#include <limits>
static int routeCase=0,routeTick=0;
#undef CHECK
#define CHECK(e) do { if(!(e)) { std::fprintf(stderr,"FAIL line %d %s route %d tick %d: %s\n",__LINE__,__FILE__,routeCase,routeTick,#e);std::exit(1); } } while(false)
// Shared by the position-driven tests and the routed controller replay.
static void partyFrames(int count=1) {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    yyc::CInstance* actors[]={&one,&two,&three,&four};
    const auto& roster=party::roster;
    while(count-->0) {
        labels.clear();edges.clear();
        SetViews(&one,party::Joined(2)?&two:nullptr,false);
        EndWorld(&one,&one);
        WorldGui(&one,&one);
        if(!layout.active) continue;
        CHECK(!cameras[0].visible);
        double area=0;
        for(int i=1;i<=4;++i) if(cameras[i].visible && cameras[i].surface<0) {
            const auto& c=cameras[i];
            CHECK(c.pw>0 && c.ph>0 && c.px>=0 && c.py>=0);
            CHECK(c.px+c.pw<=cameras[0].pw && c.py+c.ph<=cameras[0].ph);
            for(int j=1;j<i;++j) if(cameras[j].visible && cameras[j].surface<0) {
                const auto& other=cameras[j];
                CHECK(c.px>=other.px+other.pw || c.py>=other.py+other.ph ||
                      c.px+c.pw<=other.px || c.py+c.ph<=other.py);
            }
            area+=c.pw*c.ph;
            if(room==yyc::kRoomGame) {
                CHECK(edges[yyc::slot::cameraLeft].real<=c.x && edges[yyc::slot::cameraRight].real>=c.x+c.w);
                CHECK(edges[yyc::slot::cameraTop].real<=c.y && edges[yyc::slot::cameraBottom].real>=c.y+c.h);
            }
        }
        CHECK(area==cameras[0].pw*cameras[0].ph);
        unsigned glyphs=0;
        for(int s=1;s<=4;++s) if(party::Joined(s)) {
            const auto& pane=roster[s].pane;
            CHECK(pane.view>=1 && pane.view<=4);
            const auto& c=cameras[pane.view];
            CHECK(c.visible && c.surface<0 && c.w>0 && c.h>0);
            CHECK(std::abs(c.px-pane.x*cameras[0].pw)<.001 && std::abs(c.py-pane.y*cameras[0].ph)<.001);
            CHECK(std::abs(c.pw-pane.w*cameras[0].pw)<.001 && std::abs(c.ph-pane.h*cameras[0].ph)<.001);
            auto* a=actors[s-1];
            const bool visible=a->x>=c.x && a->x<=c.x+c.w && a->y-6>=c.y && a->y-6<=c.y+c.h;
            const bool placing=layout.adaptive && (layout.placing&party::Bit(s));
            const int cue=layout.adaptive && layout.cuePort[s-1]?layout.cuePort[s-1]:pane.view;
            if(cue!=pane.view) {
                const auto& to=cameras[cue];
                CHECK(layout.mergeAge>0 && to.visible && a->x>=to.x && a->x<=to.x+to.w &&
                      a->y-6>=to.y && a->y-6<=to.y+to.h);
            }
            CHECK(visible || cue!=pane.view || (placing && pane.view && Parent(layout.displayed,party::Bit(s))>=0));
            if(placing) {
                const auto p=layout.cursor[s-1];
                CHECK(p.x>=c.x && p.x<=c.x+c.w && p.y>=c.y && p.y<=c.y+c.h);
            }
            if(layout.adaptive) {
                const auto* plan=home::vitals::CurrentPanels(s,width,height);
                CHECK(plan && plan->members==layout.displayed.members[Parent(layout.displayed,party::Bit(s))]);
                if(!visible && cue==pane.view) CHECK(plan->members==party::Bit(s));
                const double x=c.px+(a->x-c.x)*c.pw/c.w;
                if(visible) CHECK(x>=plan->free.x1-.001 && x<=plan->free.x2+.001);
            }
            party::Scope scope(s);
            // A shared target gets one A glyph per receiving camera,
            // even as one player crosses the seam before it disappears.
            if(s>1 && layout.mergeAge>0) {
                const unsigned port=1u<<cue;
                CHECK(home::RememberGlyph(20,40,811)==bool(glyphs&port));
                glyphs|=port;
            }
            for(int view=1;view<=4;++view) {
                yyc::viewCurrent=view;
                if(s==1 && !browsing[0]) CHECK(HostCueHidden()==(view!=cue));
                if(s>1) CHECK(GuestCueAllowed(a)==(view==cue));
            }
        }
        if(glyphs) home::ClearGlyphs();
    }
}

#ifndef COUCH_HIDDEN_TEST
int main(int argc,char** argv) {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    cameras[0].visible=true;
    original=[](yyc::CInstance*,yyc::CInstance*){};
    originalGui=[](yyc::CInstance*,yyc::CInstance*){++originalPasses;};
    yyc::CInstance* actors[]={&one,&two,&three,&four};
    const auto& roster=party::roster;
    const auto frame=[](int count=1) {partyFrames(count);};
    auto panes=[](){return layout.displayed.Count();};
    auto put=[](yyc::CInstance& a,double x,double y){a.x=672+x;a.y=672+y;};
    if(argc==2 && std::string(argv[1])=="--routes") {
#include "routes.inc"
    }
    party::Bind(2,1);party::Bind(3,2);party::Bind(4,3);
    for(int author:{1,2,3,4}) {
        party::Scope scope(author);
        const int lane=author==1?1:2;
        home::markerReaders=0;
        CHECK(couch_land::ToggleMarker(lane,12));
        CHECK(home::markerAuthor=="player "+std::to_string(author)+" marked an island");
        CHECK(home::markerReaders==(15u^(1u<<(author-1))));
        CHECK(!couch_land::ToggleMarker(lane,12));
    }
    puts("PASS island markers identify their real author to every other seat");
    const auto record=[&]() {
        std::printf("[[");
        for(int i=0;i<4;++i)
            std::printf("%s%.2f,%.2f",i?",":"",actors[i]->x,actors[i]->y-6);
        std::printf("],[");
        for(int i=0;i<panes();++i) {
            const auto& eye=layout.lens[i];
            const auto& c=cameras[eye.port];
            std::printf("%s[%u,%.0f,%.0f,%.0f,%.0f,%.2f,%.2f,%.2f,%.2f,%.3f,%.3f]",
                i?",":"",layout.displayed.members[i],c.px,c.py,c.pw,c.ph,
                c.x,c.y,c.w,c.h,Ease(eye.seamX),Ease(eye.seamY));
        }
        std::printf("],[");
        if(browsing[2]) {
            const auto box=home::vitals::CurrentPanels(3,width,height)->panel[3].box;
            std::printf("%.1f,%.1f,%.1f,%.1f",box.x1,box.y1,box.x2,box.y2);
        }
        std::puts("]]");
    };
    // A group of three stays behind, checks supplies and sends one
    // teammate after the explorer. Both pairs then walk home together.
    if(argc==1 || std::string(argv[1])=="--wander") {
        const bool exporting=argc==2;
        home::Config().view=0;
        const unsigned expected[][4]={{15},{7,8},{5,2,8},{5,10},{15}};
        int previous=0,stage=0;
        double px[4]{},py[4]{};
        for(int tick=0;tick<960;++tick) {
            const double t=tick/60.;
            const auto leg=[&](double start,double stop){return std::clamp((t-start)/(stop-start),0.,1.);};
            const double homeward=leg(11.25,14.4);
            const double scout=350.*(leg(.6,3.8)-homeward);
            const double helper=350.*(leg(6.,9.2)-homeward);
            put(one,-21,-16);put(two,21+helper,-16);
            put(three,-21,16);put(four,21+scout,16);
            browsing[2]=t>=4.2 && t<5.4;
            frame();
            if(previous!=panes()) {
                previous=panes();
                CHECK(stage<5 && std::equal(expected[stage],expected[stage]+4,layout.displayed.members));
                if(stage==1) CHECK(roster[1].pane.w==.6 && roster[4].pane.x==.6);
                ++stage;
            }
            for(int i=0;i<4;++i) {
                const auto& c=cameras[roster[i+1].pane.view];
                const double x=c.px+(actors[i]->x-c.x)*c.pw/c.w;
                const double y=c.py+(actors[i]->y-6-c.y)*c.ph/c.h;
                // A helper joining the explorer should already be on the
                // receiving side before the temporary third pane closes.
                if(tick) {
                    const double step=std::hypot(x-px[i],y-py[i]),limit=t>9. && t<10.?40.:85.;
                    if(step>=limit) std::fprintf(stderr,"wander tick %d P%d %.3f,%.3f -> %.3f,%.3f step %.3f panes %d view %d\n",
                        tick,i+1,px[i],py[i],x,y,step,panes(),roster[i+1].pane.view);
                    CHECK(step<limit);
                }
                px[i]=x;py[i]=y;
            }
            if(exporting) record();
        }
        CHECK(stage==5);
        if(exporting) return 0;
        StopViews(&one);
        put(one,0,0);put(two,18,0);put(three,1,0);put(four,2,0);
        puts("PASS lone explorer, camp backpack, one helper catches up and both pairs return");
    }
    // A repeatable family route, also available for frame-by-frame
    // inspection. Export only simulated positions and actual camera crops.
    {
        const bool exportFrames=argc==2 && std::string(argv[1])=="--replay";
        const int expected[]={1,2,3,4,3,2,1};
        int changes=0,last=0;
        double previousX[4]{},previousY[4]{};
        home::Config().view=0;
        for(int tick=0;tick<960;++tick) {
            const double t=tick/60.;
            const auto leg=[&](double start,double stop){return std::clamp((t-start)/(stop-start),0.,1.);};
            const double y=174*(leg(.6,2.4)-leg(12.,14.1));
            const double x=173*(leg(3.,4.7)-leg(9.,10.8));
            const double east=173*(leg(5.,6.7)-leg(8.,9.7));
            put(one,-21,-16-y);put(two,21+x,-16-y);
            put(three,-21,16);put(four,21+east,16);
            browsing[2]=t>=6.8 && t<7.9;
            frame();
            if(panes()!=last) {
                CHECK(changes<7 && panes()==expected[changes]);
                ++changes;last=panes();
            }
            for(int i=0;i<4;++i) {
                const auto& c=cameras[roster[i+1].pane.view];
                const double xPos=c.px+(actors[i]->x-c.x)*c.pw/c.w;
                const double yPos=c.py+(actors[i]->y-6-c.y)*c.ph/c.h;
                if(tick) {
                    const double step=std::hypot(xPos-previousX[i],yPos-previousY[i]);
                    CHECK(step<22.);
                    if(i==2 && t>6.75 && t<8.25) CHECK(step<20.);
                    if(i!=2 && t>=7 && t<7.9) CHECK(step<.1);
                }
                previousX[i]=xPos;previousY[i]=yPos;
            }
            if(!exportFrames) continue;
            record();
        }
        CHECK(changes==7);
        if(exportFrames) return 0;
        StopViews(&one);
        put(one,0,0);put(two,18,0);put(three,1,0);put(four,2,0);
        puts("PASS 960-frame four-player route, staged splits and reunions, isolated backpack and bounded camera steps");
    }
    {
        home::Config().view=3;fixedSeats=true;
        for(int tick=0;tick<150;++tick) {
            for(int i=0;i<4;++i) {
                const double dir=i%2?-1.:1.;
                put(*actors[i],dir*(tick-75)*3.,dir*(tick-75)*2.);
                browsing[i]=tick>=40 && tick<110;
            }
            frame();
            CHECK(panes()==4 && layout.mergeAge==0 && home::Config().view==3);
            for(int i=0;i<4;++i) {
                const auto p=roster[i+1].pane;
                CHECK(p.x==.5*(i%2) && p.y==.5*(i/2));
            }
        }
        for(int seat:{2,3,4}) {
            party::Leave(seat);frame();
            CHECK(panes()==3);
            for(int i=0;i<4;++i) if(party::Joined(i+1)) {
                const auto p=roster[i+1].pane;
                CHECK(p.y==.5*(i/2) && (p.w==1 || p.x==.5*(i%2)));
            }
            party::Bind(seat,seat-1);frame();
            CHECK(panes()==4);
        }
        StopViews(&one);
        cameras[4].surface=31;
        frame();CHECK(panes()<=3 && !cameras[4].visible);
        cameras[4].surface=-1;frame(62);CHECK(panes()==4);
        for(auto* actor:actors) put(*actor,0,0);
        frame(70);
        CHECK(panes()==4);
        fixedSeats=false;frame(70);
        CHECK(panes()==1 && home::Config().view==3);
        puts("PASS fixed seats hold through crossings, four panels, all trio departures and camera loss without changing duo settings");
        party::ChangeSignalRoom(room);
        CHECK(party::Mark(3,room,three.x,three.y));
        signalFills=0;frame();CHECK(signalFills==6);
        fixedSeats=true;
        put(four,400,0);frame(25);
        signalFills=0;frame();CHECK(signalFills==24);
        browsing[2]=true;signalFills=0;frame();CHECK(signalFills==18);
        browsing[2]=false;home::Config().hud=0;
        signalFills=0;frame();CHECK(signalFills==0);
        home::Config().hud=1;party::ChangeSignalRoom(-1);
        frame();CHECK(signalFills==0);
        fixedSeats=false;
        StopViews(&one);
        put(one,0,0);put(two,18,0);put(three,1,0);put(four,2,0);
        puts("PASS P3 signal above a crowded group and on a distant edge, quiet while reading, HUD disabled or outside room");
    }
    {
        const auto origin=cameras[0];
        cameras[0].x=cameras[0].y=0;cameras[0].w=320;cameras[0].h=180;
        const auto now=TetherClock::now();
        const auto sample=[&](int seat,int ms=0) {
            const auto& p=*actors[seat-1];
            SampleTether(seat,room,one.id,one.x,one.y,p.x,p.y,14,36,306,162,now+std::chrono::milliseconds(ms));
        };
        const auto arrowsDrawn=[&] {
            const int before=frames;
            WorldGui(&one,&one);
            CHECK(!edgeHints && cameras[0].visible && !layout.active && (frames-before)%10==0);
            return (frames-before)/10;
        };
        for(room=14;room<=24;++room) for(int seat=2;seat<=4;++seat) {
            for(const auto point:{spatial::Position{19,90},{301,90},{160,41},{160,157}}) {
                for(auto* p:actors) {p->x=160;p->y=90;}
                sample(seat);CHECK(arrowsDrawn()==0);
                actors[seat-1]->x=point.x;actors[seat-1]->y=point.y;
                sample(seat,50);CHECK(arrowsDrawn()==1);
                CHECK(arrowsDrawn()==0);
                sample(seat,700);CHECK(arrowsDrawn()==0);
            }
        }
        room=14;
        const auto blocked=[&] {
            three.x=160;three.y=90;sample(3);
            three.x=18;sample(3,10);
            CHECK(edgeHints && arrowsDrawn()==0);
        };
        menu=true;blocked();menu=false;
        shared=true;blocked();shared=false;
        browsing[1]=true;blocked();browsing[1]=false;
        covering=289;blocked();covering=-1;
        home::Config().hud=0;blocked();home::Config().hud=1;
        party::combat.engaged=true;blocked();party::combat.engaged=false;
        party::Knock(2);blocked();party::game={};
        party::As(3,[]{home::RememberGlyph(18,70);});blocked();
        cameras[0].surface=11;blocked();cameras[0].surface=-1;
        three.x=160;sample(3);three.x=18;sample(3,10);
        party::Leave(3);party::Bind(3,2);CHECK(arrowsDrawn()==0);
        room=yyc::kRoomGame;
        cameras[0]=origin;StopViews(&one);
        put(one,0,0);put(two,18,0);put(three,1,0);put(four,2,0);
        puts("PASS 132 indoor edge warnings fade at rest and yield to native overlays, bags, prompts, rescues, combat and reconnects");
    }
    home::Config().view=1;
    frame();
    CHECK(panes()==1 && SplitRequested() && roster[4].pane.view==1);
    party::As(2,[]{CHECK(!home::RememberGlyph(20,40,811));});
    party::As(3,[]{CHECK(home::RememberGlyph(20,40,811));});
    party::As(4,[]{CHECK(!home::RememberGlyph(20,40,812));});
    put(one,0,-230);
    frame();
    CHECK(panes()==2 && roster[1].pane.y==0 && roster[1].pane.w==1 && roster[2].pane.y==.5);
    put(two,240,-230);
    frame();
    CHECK(panes()==3 && roster[2].pane.x==.5 && roster[2].pane.y==0);
    CHECK(roster[1].pane.x==0 && roster[1].pane.y==0 && roster[3].pane.y==.5 && roster[3].pane.w==1);
    CHECK(roster[4].pane.view==roster[3].pane.view);
    put(four,240,0);
    frame();
    CHECK(panes()==4 && roster[4].pane.x==.5 && roster[4].pane.y==.5);
    {
        // Isolate the twelve permanent directions from the brief join
        // markers. Four rectangles form the seams of the quadrant grid.
        CHECK(labels.empty());
        double timers[4]{};
        for(int i=0;i<4;++i) {timers[i]=layout.labels[i];layout.labels[i]=0;}
        const int before=sim::frames;
        SpatialGui(width,height,{});
        for(int i=0;i<4;++i) layout.labels[i]=timers[i];
        const int drawn=sim::frames-before-4;
        const int sample=sim::frames;
        compass::Draw({80,80,1,0,true},1,0,1,false,false,true);
        CHECK(labels.empty() && sim::frames>sample && drawn==12*(sim::frames-sample));
    }
    // Three players west of P2 used to cover its pane badge with a full
    // "P3" label. Include the arrow outline, stacked targets and corners.
    for(auto bounds: {std::pair<int,int>{1152,648},{1024,768},{1365,767},{2560,1080},{3840,2160}}) {
        const double w=bounds.first,h=bounds.second,u=(std::min)({w/1120.,h/650.,1.45});
        for(int q=0;q<4;++q) {
            const spatial::Rect tile{(q%2)*.5,(q/2)*.5,.5,.5};
            const auto plan=home::vitals::PlanPanels(tile,w,h,party::Bit(q+1),0);
            const gui::Rect pane{tile.x*w,tile.y*h,(tile.x+.5)*w,(tile.y+.5)*h};
            const gui::Rect badge{pane.x1+7*u,plan.free.y1+4*u,pane.x1+45*u,plan.free.y1+25*u};
            auto clear=[](const gui::Rect& a,const gui::Rect& b) {
                return a.x2<=b.x1 || a.x1>=b.x2 || a.y2<=b.y1 || a.y1>=b.y2;
            };
            for(int direction=0;direction<=32;++direction) {
                const double angle=direction*3.14159265/16;
                const double x=direction?.5+2*std::cos(angle):-.55;
                const double y=direction?.5+2*std::sin(angle):.36;
                compass::CueMap cues{{},u,{}};
                ReserveHud(cues,plan,true);
                gui::Rect drawn[3]{};
                for(int n=0;n<3;++n) {
                    compass::Projection p;
                    CHECK(cues.Place(pane,x,y,true,p) && p.edge);
                    CHECK(p.dx*(x-.5)+p.dy*(y-.5)>0);
                    const auto r=drawn[n]=compass::Bounds(p,u,true);
                    CHECK(clear(badge,r) && r.y1>=plan.free.y1 && r.y2<=plan.free.y2-33*u);
                    CHECK(r.x1>=pane.x1+5*u && r.x2<=pane.x2-5*u);
                    for(int j=0;j<n;++j) CHECK(clear(drawn[j],r));
                }
            }
            compass::CueMap cues{{},u,{}};
            ReserveHud(cues,plan,true);
            compass::Projection rescue,bossCue,pin;
            CHECK(cues.Place(pane,-.55,.36,false,rescue));
            CHECK(cues.Place(pane,-.55,.36,false,bossCue));
            CHECK(cues.Place(pane,-.55,.36,false,pin));
            const auto r=compass::Bounds(rescue,u,false),b=compass::Bounds(bossCue,u,false);
            const auto m=compass::Bounds(pin,u,false);
            CHECK(clear(badge,r) && clear(badge,b) && clear(badge,m));
            CHECK(clear(r,b) && clear(r,m) && clear(b,m));
        }
    }
    puts("PASS 12 compact compass pointers and 660 stacked directions clear pane badges, rescue, boss and pin cues");
    // Near-player arrows use display coordinates. Moving a cue around
    // a blocked actor must not rotate the arrow away from the destination.
    for(double scale:{.55,1.,1.45}) {
        const gui::Rect area{51*scale,73*scale,681*scale,431*scale};
        const double ox=246*scale,oy=229*scale,radius=76*scale;
        const auto place=[&](compass::CueMap& cues,double x,double y,double dx,double dy) {
            const int prior=cues.count;
            compass::Projection p;
            CHECK(cues.Near(x,y,dx,dy,radius,p));
            const double length=std::hypot(dx,dy);
            CHECK(p.edge && std::abs(p.dx-dx/length)<.00001 && std::abs(p.dy-dy/length)<.00001);
            const auto r=compass::Bounds(p,scale,true);
            CHECK(area.Contains(r.x1,r.y1) && area.Contains(r.x2,r.y2));
            CHECK(cues.count==prior+1);
            const auto& claim=cues.taken[prior];
            CHECK(r.x1==claim.x1 && r.y1==claim.y1 && r.x2==claim.x2 && r.y2==claim.y2);
            for(int i=0;i<prior;++i) {
                const auto& a=cues.taken[i];
                CHECK(r.x1>=a.x2 || r.x2<=a.x1 || r.y1>=a.y2 || r.y2<=a.y1);
            }
            return p;
        };
        for(int sx:{-1,1}) for(int sy:{-1,1}) {
            compass::CueMap cues{area,scale,{}};
            cues.Block({ox-16*scale,oy-28*scale,ox+16*scale,oy+14*scale});
            const auto direct=place(cues,ox,oy,3*sx,4*sy);
            CHECK(std::abs(direct.x-ox-.6*sx*radius)<.001 && std::abs(direct.y-oy-.8*sy*radius)<.001);
            place(cues,ox,oy,30*sx,40*sy);
            place(cues,ox,oy,300*sx,400*sy);
            compass::CueMap corner{area,scale,{}};
            const double x=(sx>0?area.x1:area.x2)+sx*15*scale;
            const double y=(sy>0?area.y1:area.y2)+sy*15*scale;
            place(corner,x,y,sx,sy);
            // A second target is beyond both adjacent walls. Its cue
            // must fit entirely inside, or leave the first one alone.
            compass::Projection outward;
            if(corner.Near(x,y,-sx,-sy,radius,outward)) {
                CHECK(outward.edge && sx*outward.dx<0 && sy*outward.dy<0);
                const auto r=compass::Bounds(outward,scale,true);
                CHECK(area.Contains(r.x1,r.y1) && area.Contains(r.x2,r.y2));
                CHECK(corner.count==2);
            } else CHECK(corner.count==1);
        }
        compass::CueMap occupied{area,scale,{}};
        occupied.Block({ox+radius-15*scale,oy-25*scale,ox+radius+15*scale,oy+10*scale});
        place(occupied,ox,oy,250,0);
        compass::Projection p;
        compass::CueMap blocked{area,scale,{}};
        blocked.Block(area);
        CHECK(!blocked.Near(ox,oy,0,-1,radius,p) && blocked.count==1);
        compass::CueMap full{area,scale,{}};
        CHECK(!full.Near(ox,oy,0,0,radius,p));
        for(double bad:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
            CHECK(!full.Near(ox,oy,bad,1,radius,p) && !full.Near(ox,oy,1,bad,radius,p));
            CHECK(!full.Near(bad,oy,1,1,radius,p) && !full.Near(ox,bad,1,1,radius,p));
            CHECK(!full.Near(ox,oy,1,1,bad,p));
        }
        CHECK(full.count==0);
        const int capacity=int(std::size(full.taken));
        for(int i=1;i<capacity;++i) full.Block({area.x1,area.y1,area.x1+1,area.y1+1});
        place(full,ox,oy,0,-12);
        CHECK(!full.Near(ox,oy,0,12,radius,p) && full.count==capacity);
    }
    puts("PASS local teammate arrows retain direction through stacks, corners, blocked actors and exhausted cue space");
    for(int s=2;s<=4;++s) party::As(s,[]{CHECK(!home::RememberGlyph(20,40,811));});
    put(one,0,0);put(three,0,-230);frame(6);
    CHECK(roster[1].pane.y==0);
    frame(180);
    CHECK(roster[1].pane.y==0 && roster[3].pane.y==.5);
    put(two,0,-230);frame(8);CHECK(panes()==4);
    frame(70);CHECK(panes()==3);
    put(four,0,0);frame(70);CHECK(panes()==2);
    put(two,0,0);put(three,0,0);frame(70);CHECK(panes()==1);
    puts("PASS adaptive shared -> north -> northeast + southern pair -> quadrants, locked crossing and staged reunions");
    put(one,0,-230);frame();
    CHECK(roster[1].pane.y==0 && roster[2].pane.y==.5);
    put(one,0,230);frame(240);
    CHECK(roster[1].pane.y==0 && roster[2].pane.y==.5);
    put(one,0,0);frame(70);CHECK(panes()==1);
    put(one,0,230);frame();
    CHECK(roster[1].pane.y==.5 && roster[2].pane.y==0);
    put(one,0,0);frame(70);CHECK(panes()==1);
    puts("PASS north remains top for a four-second crossing and receives bottom after reunion and south departure");
    for(int s=0;s<4;++s) {
        browsing[s]=true;frame(4);
        CHECK(panes()==1);
        const auto& c=cameras[roster[s+1].pane.view];
        const double u=(actors[s]->x-c.x)/c.w;
        CHECK(s%2?u<.5:u>.5);
        browsing[s]=false;frame(20);
        CHECK(panes()==1);
    }
    aim3=true;frame();
    CHECK(panes()==2);
    const auto& lens=cameras[roster[3].pane.view];
    CHECK(lens.h<=baseH*roster[3].pane.h/.75+.01);
    CHECK(preview.x>=lens.x && preview.x<=lens.x+lens.w && preview.y>=lens.y && preview.y<=lens.y+lens.h);
    aim3=false;frame(70);
    party::Leave(2);put(three,0,-220);frame(4);
    CHECK(panes()==2 && roster[3].pane.y==0 && roster[1].pane.y==.5);
    party::Leave(3);put(four,-310,0);frame();
    CHECK(panes()==2 && roster[4].pane.x==0 && roster[1].pane.x==.5);
    party::Bind(2,1);party::Bind(3,2);
    puts("PASS four private panel directions, P3 building, sparse roster and second-controller leave");
    for(auto bounds: {std::pair<int,int>{1365,767},{1280,720},{1024,768},{2560,1080}}) {
        width=cameras[0].pw=bounds.first; height=cameras[0].ph=bounds.second;
        for(int tick=0;tick<330;++tick) {
            for(int i=0;i<4;++i)
                put(*actors[i],200*std::sin((tick+i*23)*.034),140*std::cos((tick-i*17)*.055));
            frame();
        }
    }
    puts("PASS 1320 moving camera layouts, odd/wide/4:3 ports, cue routing, cull coverage and pixel-perfect tiling");
    width=cameras[0].pw=1280;height=cameras[0].ph=720;
    StopViews(&one);
    put(one,-220,-220);put(two,220,-220);put(three,-220,220);put(four,220,220);
    cameras[1].surface=11;cameras[3].surface=12;
    frame(2);CHECK(panes()==2 && !cameras[1].visible && !cameras[3].visible);
    cameras[2].surface=13;cameras[2].visible=false;
    frame();CHECK(panes()==1 && cameras[4].visible && roster[1].pane.view==4);
    cameras[1].surface=cameras[2].surface=cameras[3].surface=-1;
    frame(62);CHECK(panes()==4);
    SetViews(nullptr,nullptr,false);EndWorld(&one,&one);
    CHECK(!layout.active && cameras[0].visible && !roster[3].pane.view);
    ids[3]=ids[4];frame();CHECK(panes()==2 && !cameras[3].visible && !cameras[4].visible);
    ids[3]=103;
    StopViews(&one);
    for(int i=1;i<=4;++i) cameras[i].surface=31;
    frame();CHECK(!layout.active && cameras[0].visible && !SplitRequested());
    for(int i=1;i<=4;++i) cameras[i].surface=-1;
    frame(61);CHECK(panes()==4);
    room=9;frame();CHECK(!layout.active && cameras[0].visible);
    room=yyc::kRoomGame;
    puts("PASS occupied, lost, duplicated, unavailable and recovered cameras, menu/room release");
    party::Leave(3);party::Leave(4);
    home::Config().view=0;
    put(one,0,0);put(two,-200,0);frame();
    CHECK(panes()==2 && roster[2].pane.x==0 && roster[1].pane.x==.5);
    put(two,0,-200);frame(60);
    CHECK(roster[2].pane.x==0 && roster[1].pane.x==.5);
    put(two,0,0);frame(70);CHECK(panes()==1);
    put(two,0,-200);frame();
    CHECK(roster[2].pane.y==0 && roster[1].pane.y==.5);
    put(two,0,-82);frame(28);CHECK(panes()==2);
    put(two,0,-52);frame(70);CHECK(panes()==1);
    StopViews(&one);put(one,0,0);put(two,-210,0);frame(70);
    const int west=roster[2].pane.view,east=roster[1].pane.view;
    CHECK(west!=east && roster[2].pane.x==0);
    for(int s=0;s<2;++s) {
        const auto other=cameras[s?east:west];
        browsing[s]=true;frame(16);
        const auto& after=cameras[s?east:west];
        CHECK(panes()==2 && roster[2].pane.view==west && roster[1].pane.view==east);
        CHECK(std::abs(after.x-other.x)<.01 && std::abs(after.y-other.y)<.01);
        const auto* panels=home::vitals::CurrentPanels(s+1,width,height);
        CHECK(panels && panels->panels==party::Bit(s+1));
        CHECK(s?panels->left>0:panels->right>0);
        browsing[s]=false;frame(65);
    }
    aim=true;firstAim=true;
    put(preview,-232,15);put(firstPreview,-22,15);
    frame(30);
    CHECK(roster[2].pane.view==west && roster[1].pane.view==east && layout.placing==3);
    aim=firstAim=false;frame(30);
    puts("PASS reversed duo keeps controls, menu docks, building cursors and partner camera on the same side");
    SetViews(nullptr,nullptr,false);EndWorld(&one,&one);
    CHECK(!layout.active && cameras[0].visible && !home::vitals::CurrentPanels(2,width,height));
    put(one,-210,0);put(two,0,0);frame(6);
    CHECK(panes()==2 && roster[2].pane.x==0 && roster[1].pane.x==.5);
    missing=true;frame();CHECK(!layout.active);
    missing=false;frame(5);CHECK(panes()==2 && roster[2].pane.x==0);
    put(one,0,0);frame(26);
    CHECK(panes()==2 && layout.mergeAge>0);
    put(two,240,0);frame();
    CHECK(panes()==2 && layout.mergeAge==0 && roster[2].pane.x==0);
    put(two,0,0);frame(26);
    CHECK(layout.mergeAge>0);
    browsing[0]=true;frame();CHECK(panes()==2 && layout.mergeAge==0 && roster[2].pane.x==0);
    browsing[0]=false;frame(70);CHECK(panes()==1);
    puts("PASS overlay and actor loss preserve sides, separating or opening a panel cancels an unfinished reunion");
    // P2 reads in the upper half while P1 returns, crosses the seam and
    // walks away again. Merging or reorienting used to move the same menu.
    StopViews(&one);
    put(one,0,180);put(two,0,0);frame(60);
    CHECK(panes()==2 && roster[2].pane.y==0);
    browsing[1]=true;frame(16);
    const auto reader=*home::vitals::CurrentPanels(2,width,height);
    const auto dock=reader.panel[2];
    for(int pass=0;pass<4;++pass) {
        put(one,0,pass%2?175.:0.);frame(95);
        const auto* plan=home::vitals::CurrentPanels(2,width,height);
        CHECK(panes()==2 && plan && roster[2].pane.y==0);
        const auto& box=plan->panel[2];
        CHECK(box.x==dock.x && box.y==dock.y && box.scale==dock.scale && box.columns==dock.columns);
    }
    browsing[1]=false;put(one,0,0);frame(90);
    CHECK(panes()==1);
    // Only the reader's half stays put. Two other views may merge to
    // free their own divider while the first player keeps reading.
    party::Bind(3,2);party::Bind(4,3);
    StopViews(&one);
    put(one,-220,-220);put(two,220,-220);put(three,-220,220);put(four,220,220);
    frame(60);CHECK(panes()==4);
    browsing[0]=true;frame(18);
    const auto fixedPane=roster[1].pane;
    const auto fixedDock=home::vitals::CurrentPanels(1,width,height)->panel[1];
    put(two,220,204);frame(95);
    CHECK(panes()==3 && roster[2].pane.view==roster[4].pane.view);
    const auto& panel=home::vitals::CurrentPanels(1,width,height)->panel[1];
    CHECK(roster[1].pane.x==fixedPane.x && roster[1].pane.y==fixedPane.y &&
          panel.x==fixedDock.x && panel.y==fixedDock.y && panel.scale==fixedDock.scale);
    browsing[0]=false;
    party::Leave(3);party::Leave(4);
    put(one,0,0);put(two,0,0);frame(90);
    CHECK(panes()==1);
    puts("PASS reading holds the menu through repeated reunions while other panes can join");
    {
        // A grouped dock may change sides even if the rectangle is the
        // same. Include membership in the reader's continuity check.
        // At 128 units the old views fit together but are outside the
        // normal reunion threshold. A dropout must not collapse them.
        for(int hz:{30,60,120}) {
            spatial::Frame f{};
            f.seconds=1./hz;
            f.active=7;
            f.actor[2]={128,0};
            spatial::Tracker t;
            t.Resume(spatial::Plan{1,{3,12}},15);
            auto step=[&](){spatial::Solver s(f,4);return t.Update(s);};
            const auto sparse=step();
            CHECK(sparse.Count()==2 && sparse.members[0]==3 && sparse.members[1]==4);
            f.actor[3]={128,0};
            f.active=15;
            CHECK(step().Count()==2);
            f.actor[2]=f.actor[3]={60,0};
            for(int i=0;i<hz;++i) step();
            CHECK(t.current.Count()==1 && t.current.members[0]==15);
        }
        puts("PASS drop and rejoin near a split preserve panes until a real reunion at 30/60/120 Hz");
        const spatial::Plan paired{2,{9,6}};
        const spatial::Plan crossed{2,{13,2}};
        auto readers=layout.frame;
        readers.readers=2u;
        spatial::Solver solver(readers,4);
        solver.anchors=&paired;
        CHECK(!solver.ShiftedReaders(paired) && solver.ShiftedReaders(crossed)==1);
        puts("PASS unchanged tiles with different members count as moving a reader's dock");
    }
    StopViews(&one);frame(30);
    const auto still=cameras[roster[1].pane.view];
    for(int i=0;i<180;++i) {
        put(two,(i%3-1)*3.,(i%5-2)*1.5);frame();
        const auto& c=cameras[roster[1].pane.view];
        CHECK(panes()==1 && std::abs(still.x-c.x)<.01 && std::abs(still.y-c.y)<.01);
    }
    put(two,0,0);
    party::combat.engaged=bossHere=true;
    put(boss,84,-10);frame(40);
    CHECK(cameras[roster[1].pane.view].x>still.x+12);
    put(boss,930,-150);frame(50);
    CHECK(layout.bossCount==1 && panes()==1 && std::abs(cameras[roster[1].pane.view].h-still.h)<.01);
    CHECK(std::find(labels.begin(),labels.end(),"!")!=labels.end());
    bossHere=party::combat.engaged=false;frame();
    CHECK(std::find(labels.begin(),labels.end(),"!")==labels.end());
    puts("PASS mining jitter stays still, nearby boss draws focus, distant boss cue never changes scale");
    {
        layout.bossCount=2;
        layout.bosses[0]={-65,0};layout.bossIds[0]=91;
        layout.bosses[1]={64,0};layout.bossIds[1]=92;
        CHECK(NearestBoss(0,0,0)==1 && NearestBoss(0,0,91)==0);
        std::swap(layout.bossIds[0],layout.bossIds[1]);
        std::swap(layout.bosses[0],layout.bosses[1]);
        CHECK(NearestBoss(0,0,91)==1 && NearestBoss(25,0,91)==0);
        layout.bossCount=0;
        const auto closeLead=BossLead(100,-16,100,60);
        const auto fading=BossLead(130,-16,100,60);
        const auto farLead=BossLead(151,-16,100,60);
        CHECK(closeLead.x>fading.x && closeLead.y<fading.y && fading.x>0 && fading.y<0 && farLead.x==0 && farLead.y==0);
        CHECK(NearestBoss(0,0,91)==-1);
        puts("PASS boss tracking keeps an equally close target by ID and eases off both axes outside useful view");
    }
    for(int hz:{30,60,120}) {
        simulatedSeconds=1./hz;
        StopViews(&one);
        put(one,0,0);put(two,0,0);frame(hz);
        int changes=0,splitTick=-1;
        double maxStep=0;
        for(int tick=1;tick<=hz*7;++tick) {
            const double time=tick*simulatedSeconds;
            const double radius=(std::min)({110.,40.*time,(std::max)(0.,40.*(6.-time))});
            put(two,-radius,0);put(one,radius,0);
            const int count=panes();
            const auto priorCam=cameras[roster[2].pane.view];
            frame();
            const auto& c=cameras[roster[2].pane.view];
            const double prev=(two.x-priorCam.x)*priorCam.pw/priorCam.w+priorCam.px;
            const double now=(two.x-c.x)*c.pw/c.w+c.px;
            maxStep=(std::max)(maxStep,std::abs(now-prev));
            if(count!=panes()) {
                ++changes;
                if(panes()==2) {
                    splitTick=tick;
                    CHECK(roster[2].pane.x==0 && std::abs(c.x-priorCam.x)<.01);
                    CHECK(std::abs(c.w*2-priorCam.w)<.01 && layout.lens[1].seamX<.12);
                }
            }
            if(panes()==2 && tick-splitTick==int(std::ceil(.31*hz))) CHECK(layout.lens[1].seamX>=.999);
        }
        CHECK(changes==2 && panes()==1 && splitTick>0 && maxStep*hz<950.);
        std::printf("Camera %d Hz, worst horizontal projection step %.2f GUI px\n",hz,maxStep);
    }
    simulatedSeconds=1./60.;
    puts("PASS 30/60/120 Hz walk apart and return with one split, a matching first crop and one reunion");
    for(bool vertical:{false,true}) {
        StopViews(&one);
        const auto place=[&](double d) {
            put(one,vertical?0:d,vertical?d:0);
            put(two,vertical?0:-d,vertical?-d:0);
        };
        place(-155);frame(25);
        const int from=roster[1].pane.view;
        place(vertical?30:50);
        int handed=0;
        double jump=0;
        for(int tick=0;tick<75;++tick) {
            const int count=panes();
            const auto priorCam=cameras[layout.cuePort[0]?layout.cuePort[0]:roster[1].pane.view];
            frame();
            if(layout.cuePort[0]) {++handed;CHECK(roster[1].pane.view==from);}
            if(count==2 && panes()==1) {
                const auto& c=cameras[roster[1].pane.view];
                auto projected=[&](const Cam& eye) {
                    return vertical?eye.py+(one.y-6-eye.y)*eye.ph/eye.h:eye.px+(one.x-eye.x)*eye.pw/eye.w;
                };
                jump=std::abs(projected(c)-projected(priorCam));
            }
        }
        CHECK(handed && panes()==1 && jump<6.);
    }
    puts("PASS crossed duos rejoin across either seam with visible actors, one prompt per player and under 6 px final step");
    StopViews(&one);
    put(one,-210,0);put(two,210,0);
    frame(20);
    const int borrowed=roster[1].pane.view;
    const auto held=cameras[borrowed];
    ids[3]=ids[borrowed];frame();
    CHECK(roster[1].pane.view!=borrowed && roster[2].pane.view!=borrowed);
    CHECK(cameras[borrowed].x==held.x && cameras[borrowed].w==held.w && !cameras[borrowed].visible);
    ids[3]=103;
    cameras[0].surface=29;frame();
    CHECK(!layout.active && cameras[0].visible);
    cameras[0].surface=-1;frame(62);CHECK(panes()==2);
    puts("PASS live aliasing and main-surface takeover relinquish camera control without writing the other lens");
    StopViews(&one);frame(40);
    put(one,5,0);put(two,-5,0);frame(26);
    CHECK(layout.mergeAge>0);
    party::Bind(3,2);put(three,0,-240);frame();
    CHECK(!layout.mergeAge && panes()==2 && roster[3].pane.y==0);
    put(three,0,0);frame(26);CHECK(layout.mergeAge>0);
    party::Leave(3);frame();CHECK(!layout.mergeAge && panes()==1);
    puts("PASS joining and leaving during a fold invalidates the old group immediately");
    StopViews(&one);put(one,-200,0);put(two,200,0);frame(30);
    aim=true;
    const int shape=layout.displayed.shape;
    for(int tick=0;tick<150;++tick) {
        put(preview,200+510+(tick%2?40:-40),260);
        frame();
        CHECK(layout.displayed.shape==shape);
        CHECK(cameras[roster[2].pane.view].h<=baseH*roster[2].pane.h/.75+.01);
    }
    aim=false;
    puts("PASS distant builder keeps a readable lens and a stable divider while changing aim");
    for(int m:{1,2,3}) {
        home::Config().view=m;
        frame(20);CHECK(mode==m && !layout.adaptive);
    }
    StopViews(&one);
    CHECK(!layout.active && cameras[0].visible && !roster[1].pane.view);
    puts("PASS automatic duo spatial orientation, reunion hysteresis and manual legacy camera modes");
}
#endif
