{
    namespace build=coop::couch_build;
    namespace party=coop::party;
    using Tabs=coop::catalogue::Tabs;
    constexpr unsigned confirm=XINPUT_GAMEPAD_A, down=XINPUT_GAMEPAD_DPAD_DOWN;
    auto stick=[](int owner,float rx,unsigned button=0) {
        couch_input::Pad key{};
        key.connected=true;
        key.rx=rx;
        key.down=key.pressed=button;
        CHECK(!Step(&p1,&p2,key,owner));
    };
    auto prepare=[]() {
        Reset();
        Ready();
        station.kind=other.kind=kFurnace;rowSize=13;
        cost={};
        prices[4]={0,2};
        prices[23]={1,2,4,1};
        prices[24]={2,2,4,1};
        prices[25]={3,2,4,1};
        bag[2]=8;bag[3]=1;
        bag[1]=0;
        CHECK(Inspect(&p1,&station,1) && Inspect(&p1,&other,2));
    };
    for(int owner:{1,2}) {
        prepare();
        auto& ui=ForOwner(owner);
        CHECK(ui.recipes.size()==4 && ui.tabs.Size()==4);
        stick(owner,1.f);
        CHECK(ui.tabs.mode==Tabs::All); // aim held through station entry
        stick(owner,0);
        Frame(owner);
        CHECK(Shows("all") && Shows("ready") && Shows("missing"));
        const double headingY=originY,allHeight=panelHeight;
        Press(owner,down);
        CHECK(ui.recipes[ui.row].item==23);
        stick(owner,1.f,confirm);
        CHECK(!debits && ui.tabs.mode==Tabs::Ready && ui.tabs.Size()==2 && ui.recipes[ui.row].item==24);
        stick(owner,-1.f);
        CHECK(ui.tabs.mode==Tabs::Ready && ForOwner(3-owner).tabs.mode==Tabs::All);
        stick(owner,0);
        Press(owner,down);
        CHECK(ui.recipes[ui.row].item==4);
        stick(owner,1.f);
        CHECK(ui.tabs.mode==Tabs::Missing && ui.tabs.Size()==2 && ui.recipes[ui.row].item==23);
        Frame(owner);
        CHECK(Shows("0 / 2") && Shows("-2") && Shows("need materials"));
        CHECK(originY==headingY && allHeight-panelHeight>57 && panelHeight<330);
        const double missingHeight=panelHeight;
        Press(owner,down);
        CHECK(ui.recipes[ui.row].item==25);
        Frame(owner);
        CHECK(Shows("1 / 2") && Shows("-1"));
        CHECK(originY==headingY && panelHeight==missingHeight);
        Press(owner,confirm);
        CHECK(!debits);
        for(int item:{23,4,25}) {
            stick(owner,0);
            stick(owner,1.f);
            CHECK(ui.recipes[ui.row].item==item);
        }
        // Both formerly missing offers move to Ready on the A frame.
        // On Missing the empty state must not spend the hidden selection.
        bag[1]=20;bag[3]=2;
        Press(owner,confirm);
        CHECK(ui.tabs.Empty() && !debits);
        Frame(owner);
        CHECK(Shows("all recipes ready") && !Shows("a craft x1"));
        Press(owner,confirm);
        CHECK(!debits);
        stick(owner,0);
        stick(owner,-1.f);
        CHECK(ui.tabs.mode==Tabs::Ready && ui.recipes[ui.row].item==4);
        bag[0]=0;
        Press(owner,confirm);
        CHECK(!debits && ui.recipes[ui.row].item==23);
        Frame(owner);
        Press(owner,confirm);
        CHECK(debits==2 && (owner==1?station:other).item==23);
    }
    puts("PASS station All, Ready and Missing retain distinct rows, shortfalls, stick centering and private filters");
    puts("PASS changing stock on A never orders a replacement, empty results stay reversible and never spend");
    for(int owner:{1,2}) {
        prepare();
        auto& ui=ForOwner(owner);
        bag.clear();
        stick(owner,0);
        stick(owner,1.f);
        CHECK(ui.tabs.Empty());
        Frame(owner);
        CHECK(Shows("nothing ready") && !Shows("a craft x1"));
        bag[0]=2;
        Press(owner,confirm);
        CHECK(!debits && ui.tabs.Size()==1 && ui.recipes[ui.row].item==4);
        bag[2]=3;bag[4]=1;
        for(int tick=0;tick<13;++tick) Press(owner,0);
        CHECK(ui.tabs.Size()==2 && ui.recipes[ui.row].item==4);
        Press(owner,down);
        CHECK(ui.recipes[ui.row].item==24);
        lockedItems.insert(24);
        Press(owner,confirm);
        CHECK(ui.recipes[ui.row].item==4 && !debits);
        Press(owner,XINPUT_GAMEPAD_START);
        CHECK(ui.book.open);
        Press(owner,XINPUT_GAMEPAD_B);
        CHECK(!ui.book.open && ui.tabs.mode==Tabs::Ready && !debits);
    }
    puts("PASS catalogue unlocks, removed selections, empty Ready and book return preserve identity for both controllers");
    // Forge output IDs come from the same structure query as the game's
    // own menu. Coin must be there even before either seat crafts one.
    for(int owner:{1,2}) {
        Reset();Ready();
        exposeCatalog=true;structureType=110;rowSize=13;
        stationOutputs={111,110,112,113};
        stationOffers={111,110,112,183,111};
        prices={{111,{25,1}},{110,{24,1,25,1}},{112,{30,1,20,1}},
                {113,{24,1}},{183,{24,1}}};
        labels={{111,"Coin"},{110,"Key"},{112,"Bottle"},
                {113,"Omitted Future Item"},{183,"Crystal Bow"}};
        lockedItems={112,113};
        auto& ui=ForOwner(owner);
        auto& here=owner==1?station:other;
        CHECK(Inspect(&p1,&here,owner));
        CHECK(ui.nativeCatalog && ui.recipes.size()==4 && ui.recipes[0].item==111 &&
              ui.recipes[1].item==110 && ui.recipes[2].item==112 && ui.recipes[2].concealed &&
              ui.recipes[2].cost.empty() && ui.recipes[3].item==183 && ui.recipes[3].batchLimit==1);
        Frame(owner);
        CHECK(Shows("coin") && Shows("need materials") && Shows("???????") && !Shows("bottle") &&
              std::find(drawnIcons.begin(),drawnIcons.end(),112)==drawnIcons.end());
        Press(owner,down);Press(owner,down);Frame(owner);
        CHECK(Shows("locked recipe") && !Shows("a craft"));
        Press(owner,confirm);
        CHECK(!debits && ui.recipes[ui.row].concealed);
        Press(owner,XINPUT_GAMEPAD_START);
        CHECK(ui.book.entries.size()==4 && ui.book.selection.recipe.concealed);
        Frame(owner);
        CHECK(Shows("locked recipe") && !Shows("bottle") && !Shows("omitted future item") &&
              drawnIcons.empty() && !Shows("r3 pin") && !Shows("rt open"));
        Press(owner,XINPUT_GAMEPAD_B);
        temporarilyUnreadable=true;
        Press(owner,XINPUT_GAMEPAD_START);Frame(owner);
        CHECK(Shows("locked recipe") && !Shows("bottle") && drawnIcons.empty());
        Press(owner,XINPUT_GAMEPAD_B);
        temporarilyUnreadable=false;
        Press(owner,XINPUT_GAMEPAD_DPAD_UP);Press(owner,XINPUT_GAMEPAD_DPAD_UP);

        stick(owner,0); stick(owner,-1);
        CHECK(ui.tabs.mode==Tabs::Missing && ui.recipes[ui.row].item==111);
        Frame(owner);CHECK(!Shows("???????") && !Shows("locked"));
        bag[25]=9;
        Press(owner,confirm);
        CHECK(!debits && ui.recipes[ui.row].item!=111); // disappears only from Missing
        stick(owner,0); stick(owner,1);
        CHECK(ui.tabs.mode==Tabs::All && ui.recipes[ui.row].item==111);
        temporarilyUnreadable=true;
        for(int frame=0;frame<31;++frame) Press(owner,0);
        Press(owner,confirm);
        CHECK(!debits && ui.recipes[ui.row].item==111 && ui.recipes.size()==4);
        temporarilyUnreadable=false;
        Press(owner,confirm);
        CHECK(here.item==111 && here.runs==1 && bag[25]==8 && debits==1);
    }
    puts("PASS Forge Coin appears without learning, and only the native list supplies locked placeholders");

    Reset();Ready();
    exposeCatalog=true;structureType=110;rowSize=13;
    stationOutputs={111,110};stationOffers={111,110,183};
    prices={{111,{25,1}},{110,{25,1}},{183,{1,2}}};
    bag[25]=5;
    CHECK(Inspect(&p1,&station,1));
    Press(1,down);Press(1,down);
    CHECK(ForOwner(1).recipes[ForOwner(1).row].item==183);
    removedOfferOnPayment=true;
    Press(1,confirm);
    CHECK(debits==1 && gains==1 && station.item==yyc::kNoOne && bag[1]==20);
    removedOfferOnPayment=false;

    // A verified, empty native result must stay empty. A stale structure
    // index can never give another station access to any of these outputs.
    CHECK(Inspect(&p1,&station,1));
    CHECK(ForOwner(1).recipes.empty() && ForOwner(1).nativeCatalog);
    Frame(1);
    CHECK(Shows("no unlocked recipes") && !Shows("repeat a recipe"));
    incompatibleStructure=true;
    CHECK(Inspect(&p1,&other,2));
    CHECK(ForOwner(2).recipes.empty() && !ForOwner(2).nativeCatalog);
    puts("PASS gear uses the native single order and rechecks after payment, empty and mismatched catalogues do not grant recipes");
    Reset();Ready();
    exposeCatalog=true;structureType=110;rowSize=13;
    stationOutputs={200};stationOffers={200,311,312,313,314};
    labels[200]="fixture";
    for(int id=0;id<12;++id) {
        prices[200].push_back(id);
        prices[200].push_back(id+101);
        bag[id]=id+101;
    }
    prices[311]={311,1}; // self-referencing costs
    prices[312]={25,2,25,2}; // duplicate inputs
    prices[313]={25,0}; // can neither be offered nor debited
    prices[314]={25,10001};
    CHECK(Inspect(&p1,&station,1));
    CHECK(ForOwner(1).recipes.size()==1 && ForOwner(1).recipes[0].cost.size()==12);
    Frame(1);
    CHECK(Shows("112 / 112"));
    Press(1,XINPUT_GAMEPAD_START);Frame(1);
    CHECK(Shows("112 / 112") && Shows("materials ready"));
    Press(1,XINPUT_GAMEPAD_B);
    Press(1,confirm);
    CHECK(station.item==200 && station.runs==1 && debits==12 && bag.empty());
    puts("PASS expanded native costs stay inside the station panel and book, invalid native prices remain absent");

    for(int owner:{1,2}) {
        Reset();
        Ready();
        stonePrice=13;
        extraStructure=forgeUnlocked=true;
        CHECK(build::Open(&p1,owner));
        auto& ui=build::panels[owner-1];
        auto key=[&](float x,unsigned b=0) {
            couch_input::Pad p{};
            p.connected=true;
            p.rx=x;
            p.down=p.pressed=b;
            return build::Step(&p1,p,owner);
        };
        CHECK(key(-1)==build::Action::None && ui.tabs.mode==Tabs::All);
        CHECK(key(0,down)==build::Action::None && build::Selected(owner)==1);
        CHECK(key(1,confirm)==build::Action::None && ui.tabs.mode==Tabs::Ready);
        CHECK(key(1)==build::Action::None && ui.tabs.mode==Tabs::Ready);
        bag[1]=4;
        CHECK(key(0,confirm)==build::Action::None && build::Selected(owner)==-1);
        text.clear();build::Draw(&p1,owner,true);
        CHECK(Shows("nothing ready"));
        CHECK(key(1)==build::Action::None && ui.tabs.mode==Tabs::Missing);
        text.clear();build::Draw(&p1,owner,true);
        CHECK(Shows("4 / 13") && Shows("9"));
        CHECK(key(0,confirm)==build::Action::None);
        CHECK(key(1)==build::Action::None && build::Selected(owner)==1);
        CHECK(key(0)==build::Action::None);
        bag[1]=20;
        CHECK(key(1)==build::Action::None && ui.tabs.mode==Tabs::Ready);
        CHECK(key(0,confirm)==build::Action::Place && build::Selected(owner)==1);
        build::Close(owner);
    }
    puts("PASS building filter retains selected structure and category, shows exact shortages and blocks empty placement");
#ifdef COUCH_FOUR
    prepare();
    for(int who=2;who<=4;++who) party::Bind(who,who-1);
    party::As(3,[&]{
        CHECK(Inspect(&p1,&other,2));
        stick(2,0);
        stick(2,1);
        CHECK(panel.tabs.mode==Tabs::Ready && panel.tabs.Size()==2);
    });
    party::As(4,[&]{
        CHECK(Inspect(&p1,&other,2));
        stick(2,0);
        stick(2,-1);
        CHECK(panel.tabs.mode==Tabs::Missing && panel.tabs.Size()==2);
    });
    CHECK(panel.tabs.mode==Tabs::All && panel.tabs.Size()==4);
    party::As(3,[&]{CHECK(panel.tabs.mode==Tabs::Ready && panel.tabs.Size()==2);});
    party::As(4,[&]{CHECK(panel.tabs.mode==Tabs::Missing && panel.tabs.Size()==2);});
    puts("PASS P2, P3 and P4 keep independent station tabs across guest dispatch");
    party::As(3,[&]{
        Frame(2);
        CHECK(Shows("p1/p2 full menu"));
        Press(2,XINPUT_GAMEPAD_Y);
        CHECK(!menu && Active(2));
        CHECK(build::Open(&p1,2));
        couch_input::Pad key{};
        key.connected=true;
        key.down=key.pressed=XINPUT_GAMEPAD_Y;
        CHECK(build::Step(&p1,key,2)==build::Action::None && build::Active(2));
        build::Close(2);
        Busy(other,2);
        Press(2,confirm);
        Press(2,confirm);
        CHECK(panel.phase==Phase::Waiting && !debits && !PartnerQueued(2,other.id));
        party::game.online=party::Mask();
        Press(2,XINPUT_GAMEPAD_B);
        CHECK(!Active(2) && Pending(2).background);
    });
    party::As(4,[&]{
        CHECK(PartnerQueued(2,other.id) && !PartnerQueued(2,station.id));
        CHECK(Inspect(&p1,&other,2));
        Press(2,confirm);
        CHECK(panel.phase==Phase::Status && !debits);
    });
    CHECK(PartnerQueued(1,other.id) && PartnerQueued(2,other.id));
    Observe(&p1,&p2,true);
    CHECK(!PartnerQueued(2,other.id));
    party::As(3,[&]{ CHECK(!Active(2) && !Pending(2).background); });
    puts("PASS no guest Y takeover, four-seat detached queue reservation and cancellation on native menu");
    prepare();
    for(int who=1;who<=4;++who) party::As(who,[&]{
        const int lane=party::Lane(who);
        CHECK(Inspect(&p1,who==1?&station:&other,lane));
        Press(lane,XINPUT_GAMEPAD_START);
        CHECK(ForOwner(lane).book.open);
        Press(lane,XINPUT_GAMEPAD_RIGHT_THUMB);
        CHECK(GoalFor(who).recipe.item==4);
        combined[lane-1]=true;
    });
    stockQueries.clear();
    bag[0]=6;
    UpdateGoals(&p1);
    CHECK(stockQueries.size()==1 && stockQueries.at(0)==1);
    for(int who=1;who<=4;++who) party::As(who,[&]{
        const auto& list=List(party::Lane(who));
        CHECK(list.rows.size()==1 && list.rows.front().have==6 && list.rows.front().required==8);
    });
    party::Leave(2);
    party::As(4,[&]{
        UpdateGoals(&p1);
        CHECK(List(2).rows.front().required==6);
        Press(2,XINPUT_GAMEPAD_LEFT_THUMB);
        Frame(2);
        CHECK(Shows("team list") && Shows("6 / 6"));
    });
    build::ClearTracking();
    CHECK(build::Open(&p1,1));
    couch_input::Pad track{};
    track.connected=true;
    track.down=track.pressed=XINPUT_GAMEPAD_RIGHT_THUMB;
    build::Step(&p1,track,1);
    CHECK(!build::goals[0].entry.name.empty());
    for(int who:{3,4}) party::As(who,[&]{build::Track(&p1);});
    CHECK(build::goals[0].ticks==1);
    party::Bind(2,1);
    for(int who:{2,3,4}) party::As(who,[&]{build::Track(&p1);});
    CHECK(build::goals[0].ticks==2);
    build::Close(1);
    build::ClearTracking();
    party::Clear();
    puts("PASS four private pins share one inventory sample and count each participant only once, including P2 absent");
#endif
}
