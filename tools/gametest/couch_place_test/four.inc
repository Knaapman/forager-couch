{
    for(int who=1;who<=4;++who) {
        party::Bind(who,who-1);
        party::SetPane(who,5-who,((who-1)%2)*.5,((who-1)/2)*.5,.5,.5);
        party::As(who,[&]{ begin(party::Lane(who)); });
    }
    CHECK(Count()==4 && Focus(1)==&p1 && Focus(2)==&p2 && Focus(3)==&p3 && Focus(4)==&p4);
    party::As(3,[&]{
        CHECK(Focus(2)==&p3 && Focus(4)==&p4 && Count()==4);
        pad(2,XINPUT_GAMEPAD_DPAD_RIGHT);
    });
    party::As(4,[&]{ CHECK(Focus(2)==&p4);pad(2,XINPUT_GAMEPAD_DPAD_UP); });
    nested=true;
    hooks.step(&p3,&first);
    nested=false;
    CHECK(party::Seat()==2 && !depth && p3.x==516 && p4.y==704);
    CHECK(timerOwner[2]==third.id && timerOwner[3]==fourth.id && !TimerOwner(&p3));
    moreTimers[0]=4;moreTimers[1]=7;
    AdvanceTimer(&third);
    CHECK(moreTimers[0]==3 && moreTimers[1]==7);
    AdvanceTimer(&fourth);
    CHECK(moreTimers[0]==3 && moreTimers[1]==6);
    puts("PASS four placement cursors, nested native events, builder scopes and separate cooldown owners");
    home::Data(2).items.clear();
    const auto p2Before=home::Data(2).items;
    for(int who:{3,4}) party::As(who,[&]{
        home::Data().items={{wood,3},{stone,who==4?2:1}};
        pad(2);pad(2,a);
    });
    woodCount=6;stoneCount=3;
    hooks.step(&p4,&first);
    hooks.step(&p3,&first);
    CHECK(placed[3]==1 && !placed[2] && woodCount==3 && stoneCount==1);
    CHECK(home::Data(4).items.at(wood)==3 && home::Data(4).items.at(stone)==2 && home::Data(3).items.at(wood)==3 && home::Data(2).items==p2Before);
    puts("PASS P4 spends the final materials once, P3 sees a shortage and all legacy counts stay untouched");
    for(int who=1;who<=4;++who) {
        auto* cur=Focus(who);
        drawn[cur->id-31]=0;
        for(view=1;view<=4;++view) hooks.draw(cur,&first);
        CHECK(drawn[cur->id-31]==1);
        view=5-who;
        hooks.draw(cur,&first);
        CHECK(drawn[cur->id-31]==2);
        for(int w:{800,1280,1920,3840}) {
            width=w;height=w*9./16;
            rect={};
            text.clear();
            party::As(who,[&]{ Draw(party::Lane(who),false); });
            const auto& pane=party::roster[who].pane;
            CHECK(rect.x1>=pane.x*width && rect.x2<=(pane.x+pane.w)*width);
            CHECK(rect.y1>=pane.y*height && rect.y2<=(pane.y+pane.h)*height);
            CHECK(text.find("p"+std::to_string(who))==0);
            CHECK((text.find("need materials")!=std::string::npos)==(who==3));
        }
    }
    drawingCompass=true;
    for(int who=1;who<=4;++who) {
        compass::Draw({60,60},1,0,who,false,false);
        CHECK(text=="p"+std::to_string(who));
        compass::Draw({60,60},1,0,who,true,false);
        CHECK(text==std::to_string(who));
    }
    drawingCompass=false;
    puts("PASS compass shows the actual seat number for player arrows and land markers");
    party::SetPane(3,1,.5,.5,.5,.5);
    view=1;
    hooks.draw(&p3,&first);
    hooks.draw(&p4,&first);
    CHECK(drawn[3]==3 && drawn[4]==3);
    puts("PASS pane membership, grouped views and seat-specific hints stay within four quadrants at 800 to 3840 pixels");
    width=1280;height=720;
    for(int i=1;i<=4;++i) {
        party::SetPane(i,3,0,0,1,1);
        previews[i-1]={.40,.45,400.};
    }
    home::vitals::PublishPanels(home::vitals::PlanPanels({},width,height,15,0));
    // The last cursor occupies the preferred lane for all four builders.
    // Even the first player's hint must avoid it before that guest draws.
    previews[3].cursor=.79;
    double edge=0;
    for(int who=1;who<=4;++who) {
        text.clear();rect={};
        party::As(who,[&]{Draw(party::Lane(who),false);});
        CHECK(text.find("p"+std::to_string(who))==0 && rect.x1>edge);
        edge=rect.x2;
        for(const auto& target:previews)
            CHECK(!target.Obstructs((rect.y1+rect.y2)*.5/height,(rect.y2-rect.y1)*.5/height));
    }
    party::As(3,[&]{ pad(2,b); });
    CHECK(Count()==3 && !Active(3) && Active(4) && Active(2));
    Close(1);Close(2);
    caller=At<void*>(0x009a31ff);
    CHECK(Count()==1 && !hooks.exists(&first,&first,282));
    // P4 is the sole builder with a teammate browsing. Their hint must
    // stay off the dock and away from the three non-building players.
    previews[0]={-1000.,.79,400.};
    previews[1]=previews[2]={-1000.,.45,400.};
    previews[3]={.40,.45,400.};
    const auto plan=home::vitals::PlanPanels({},width,height,15,1);
    home::vitals::PublishPanels(plan);
    rect={};text.clear();Draw(4,false);
    CHECK(text.find("p4")==0 && rect.x1>=plan.free.x1 && rect.x2<=plan.free.x2);
    CHECK(!previews[0].Obstructs((rect.y1+rect.y2)*.5/height,(rect.y2-rect.y1)*.5/height));
    for(auto& p:previews) p={.5,.5,20.};
    rect={};text.clear();Draw(4,false);CHECK(text.empty() && rect.x2==0);
    home::vitals::ClearPanels();
    puts("PASS shared placement hints avoid all builders, other previews, non-building players and private menus");
    party::As(4,[&]{ pad(2,0,0,0,false); });
    CHECK(Count()==0 && hooks.exists(&first,&first,282));
    puts("PASS controller loss and cancellation destroy only their own previews, host can move while P4 builds");
}
