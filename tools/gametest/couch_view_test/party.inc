// Repeat the real WorldControl and GUI paths with simulated room cameras.
int main() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    cameras[0].visible=true;
    original=[](yyc::CInstance*,yyc::CInstance*){};
    originalGui=[](yyc::CInstance*,yyc::CInstance*){++originalPasses;};
    yyc::CInstance* actors[]={&one,&two,&three,&four};
    const auto& roster=party::roster;
    auto frame=[&](int count=1) {
        while(count-->0) {
            labels.clear();edges.clear();
            SetViews(&one,party::Joined(2)?&two:nullptr,false);
            EndWorld(&one,&one);
            WorldGui(&one,&one);
            if(!layout.active) continue;
            CHECK(!cameras[0].visible);
            double area=0;
            for(int i=1;i<=4;++i) if(cameras[i].visible) {
                const auto& c=cameras[i];
                CHECK(c.pw>0 && c.ph>0 && c.px>=0 && c.py>=0);
                CHECK(c.px+c.pw<=cameras[0].pw && c.py+c.ph<=cameras[0].ph);
                for(int j=1;j<i;++j) if(cameras[j].visible) {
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
            for(int s=1;s<=4;++s) if(party::Joined(s)) {
                const auto& pane=roster[s].pane;
                CHECK(pane.view>=1 && pane.view<=4);
                const auto& c=cameras[pane.view];
                CHECK(c.visible && c.w>0 && c.h>0);
                CHECK(std::abs(c.px-pane.x*cameras[0].pw)<.001 && std::abs(c.py-pane.y*cameras[0].ph)<.001);
                CHECK(std::abs(c.pw-pane.w*cameras[0].pw)<.001 && std::abs(c.ph-pane.h*cameras[0].ph)<.001);
                auto* a=actors[s-1];
                CHECK(a->x>=c.x && a->x<=c.x+c.w && a->y-6>=c.y && a->y-6<=c.y+c.h);
                party::Scope scope(s);
                for(int view=1;view<=4;++view) {
                    yyc::viewCurrent=view;
                    if(s==1 && !browsing[0]) CHECK(HostCueHidden()==(view!=pane.view));
                    if(s>1) CHECK(GuestCueAllowed(a)==(view==pane.view));
                }
            }
        }
    };
    auto panes=[](){return layout.tracker.current.Count();};
    auto put=[](yyc::CInstance& a,double x,double y){a.x=672+x;a.y=672+y;};
    party::Bind(2,1);party::Bind(3,2);party::Bind(4,3);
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
    for(int s=2;s<=4;++s) party::As(s,[]{CHECK(!home::RememberGlyph(20,40,811));});
    put(one,0,0);put(three,0,-230);frame(6);
    CHECK(roster[1].pane.y==0);
    frame(180);
    CHECK(roster[1].pane.y==0 && roster[3].pane.y==.5);
    put(two,0,-230);frame(8);CHECK(panes()==4);
    frame(20);CHECK(panes()==3);
    put(four,0,0);frame(20);CHECK(panes()==2);
    put(two,0,0);put(three,0,0);frame(20);CHECK(panes()==1);
    puts("PASS adaptive shared -> north -> northeast + southern pair -> quadrants, locked crossing and staged reunions");
    put(one,0,-230);frame();
    CHECK(roster[1].pane.y==0 && roster[2].pane.y==.5);
    put(one,0,230);frame(240);
    CHECK(roster[1].pane.y==0 && roster[2].pane.y==.5);
    put(one,0,0);frame(24);CHECK(panes()==1);
    put(one,0,230);frame();
    CHECK(roster[1].pane.y==.5 && roster[2].pane.y==0);
    put(one,0,0);frame(24);CHECK(panes()==1);
    puts("PASS north remains top for a four-second crossing and receives bottom after reunion and south departure");
    for(int s=0;s<4;++s) {
        browsing[s]=true;frame(4);
        CHECK(panes()==2);
        const auto& c=cameras[roster[s+1].pane.view];
        const double u=(actors[s]->x-c.x)/c.w;
        CHECK(s%2?u<.5:u>.5);
        browsing[s]=false;frame(20);
        CHECK(panes()==1);
    }
    aim3=true;frame();
    CHECK(panes()==2);
    const auto& lens=cameras[roster[3].pane.view];
    CHECK(preview.x>=lens.x && preview.x<=lens.x+lens.w && preview.y>=lens.y && preview.y<=lens.y+lens.h);
    aim3=false;frame(20);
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
    put(two,0,0);frame(20);CHECK(panes()==1);
    put(two,0,-200);frame();
    CHECK(roster[2].pane.y==0 && roster[1].pane.y==.5);
    put(two,0,-82);frame(28);CHECK(panes()==2);
    put(two,0,-52);frame(19);CHECK(panes()==1);
    for(int m:{1,2,3}) {
        home::Config().view=m;
        frame(20);CHECK(mode==m && !layout.adaptive);
    }
    StopViews(&one);
    CHECK(!layout.active && cameras[0].visible && !roster[1].pane.view);
    puts("PASS automatic duo spatial orientation, reunion hysteresis and manual legacy camera modes");
}
