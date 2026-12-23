    {
        auto setup=[&](int object) {
            fake::piece=0;fake::changing=fake::chestKind=fake::requestCount=fake::reqLength=0;
            fake::area=8;fake::guestY=0;fake::usable=true;fake::grounded=true;fake::delayed=false;
            fake::animalDelay=0;fake::animalGap=10;fake::animalAlpha=1;fake::animalDroid=false;
            fake::blocker=fake::barrier=fake::door=-4;fake::wallet=100;fake::charge=11;fake::cooldown=0;
            begin();fake::stationX=149;fake::piece=object;yyc::puzzle.x=second.x+9;
            fake::notice.clear();
        };
        auto draw=[&](){fake::glyphs=0;coop::home::actionGlyph={};coop::couch_items::Draw(&second);return fake::glyphs;};
        auto aim=[&](float x,unsigned b=0) {
            auto h=report(b);h.rx=x;fake::primary=report(0);HostStep(&first);Tick(&first,&second,h);
        };
        for(int owner:{1,2}) for(int hidden:{0,1,3,59}) {
            setup(132);yyc::puzzle.x=owner==1?first.x:second.x;
            const int count=fake::specials;
            frame(owner==1?confirm:0,owner==2?confirm:0);
            if(owner==1) CHECK(HostStation(&yyc::puzzle));
            auto h=report(confirm);h.pressed=0;
            for(int i=1;i<=59;++i) {
                if(i<=59-hidden) CHECK(!Confirmation().empty());
                fake::primary=owner==1?h:report(0);HostStep(&first);Tick(&first,&second,owner==2?h:report(0));
            }
            CHECK(fake::specials-count==(hidden?0:1) && int(fake::wallet)==(hidden?100:89));
            std::printf("P01 P%d slots last %d warnings omitted, native invocations=%d coins=%d\n",owner,hidden,fake::specials-count,int(fake::wallet));
        }
        for(int age:{1,4,5}) {
            setup(71);yyc::npc.x=second.x-12;fake::requestCount=1;
            for(int i=0;i<5;++i) aim(1);
            CHECK(draw()==1);
            for(int i=0;i<age;++i) aim(-1);
            const int glyph=draw();const int shown=int(coop::home::actionGlyph.x-second.x);
            const int count=fake::animalCalls;aim(-1,confirm);
            CHECK(glyph==1 && shown==-12 && fake::animalCalls==count && Confirmation()=="a again to talk");
            std::printf("P02 aimed left %d ticks, glyphs=%d shown x offset=%d chicken events=%d offer=%s\n",age,glyph,shown,fake::animalCalls-count,Confirmation().c_str());
        }
        for(int busy:{0,1}) {
            setup(71);yyc::npc.x=second.x+6;fake::requestCount=busy;fake::reqLength=4;
            for(int i=0;i<5;++i) frame(0,0);
            const int glyph=draw(),count=fake::animalCalls;
            frame(0,confirm);
            CHECK(glyph==1 && fake::animalCalls==count+1);
            std::printf("P03 unsupported NPC present=%d glyphs=%d chicken events=%d notice=%s\n",busy,glyph,fake::animalCalls-count,fake::notice.c_str());
        }
        setup(165);fake::guestY=20;yyc::puzzle.x=second.x;
        for(int i=0;i<5;++i) {
            fake::primary={};HostStep(&first);Tick(&first,&second,report(0));
        }
        CHECK(draw()==0);
        fake::primary={};HostStep(&first);Tick(&first,&second,report(confirm));
        CHECK(!TravelProgress() && Confirmation().empty());
        puts("PASS no travel prompt or hold with a disconnected partner");
        for(int busy:{0,1,2}) {
            setup(busy==2?0:165);fake::guestY=20;yyc::puzzle.x=second.x;yyc::npc.x=second.x+8;fake::requestCount=1;
            frame(busy?up:0,0);for(int i=0;i<4;++i) frame(0,0);
            const int glyph=draw();frame(0,confirm);
            CHECK(glyph==1 && TravelProgress()==(busy?0:1));
            if(busy) CHECK(Confirmation()=="a again to talk");
            std::printf("P04 door + NPC (0 alone, 1 P1 pack, 2 pack without door) mode=%d, glyphs=%d travel=%d offer=%s notice=%s\n",busy,glyph,TravelProgress(),Confirmation().c_str(),fake::notice.c_str());
        }
        for(int busy:{0,1}) {
            setup(131);frame(busy?up:0,0);
            for(int i=0;i<4;++i) frame(0,0);
            const int glyph=draw();frame(busy?confirm:0,confirm);
            CHECK(glyph==1 && TravelProgress()==1);
            std::printf("P05 P1 takes stack=%d P2 shrine glyphs=%d progress=%d notice=%s\n",busy,glyph,TravelProgress(),fake::notice.c_str());
        }
        for(int hidden:{0,1}) {
            setup(0);fake::chestKind=150;yyc::chest.x=second.x+11;fake::chestSprite=1001;
            const int count=fake::opened;frame(0,confirm);CHECK(!Confirmation().empty());
            frame(0,0);if(!hidden) CHECK(!Confirmation().empty());frame(0,confirm);
            CHECK(fake::opened-count==(hidden?0:1));
            std::printf("P06 second tap key chest after missing warning frame=%d, native opens=%d\n",hidden,fake::opened-count);
        }

        for(int dist:{44,45}) {
            setup(172);fake::area=24;fake::guestY=197;fake::displayY=240;fake::wave=-4;
            fake::bundle=1;yyc::puzzle.x=second.x;
            for(int i=0;i<5;++i) frame(0,0);
            fake::guestY=240-dist;frame(0,0);
            const int glyph=draw();frame(0,confirm);
            CHECK(glyph==(dist==44) && Confirmation().empty()==(dist!=44));
            std::printf("P07 museum bundle actual distance %d, glyphs=%d offer=%s\n",dist,glyph,Confirmation().c_str());
        }
        for(int exit:{-4,999}) {
            setup(186);fake::area=22;for(int i=0;i<5;++i) frame(0,0);
            fake::door=exit;frame(0,0);
            const int glyph=draw();frame(0,confirm);
            CHECK(glyph==(exit<0) && Confirmation().empty()==(exit>0));
            std::printf("P08 bookcase exit crossing=%d glyphs=%d offer=%s\n",exit>0,glyph,Confirmation().c_str());
        }
        for(int wait:{1,5}) {
            setup(75);fake::area=16;fake::keyOwner=-4;fake::keyFreeze=60;
            for(int i=0;i<5;++i) frame(0,0);
            fake::keyFreeze=0;
            for(int i=0;i<wait;++i) frame(0,0);
            auto text=Prompt();const int glyph=draw();frame(0,confirm);
            CHECK(text.empty() && glyph==1 && Confirmation()=="a again   key follows p1");
            std::printf("P09 %d tick(s) after thaw, old prompt=%s glyphs=%d offer=%s\n",wait,text.c_str(),glyph,Confirmation().c_str());
        }
        for(int extra:{0,int(XINPUT_GAMEPAD_X)}) {
            setup(191);fake::area=14;
            const int count=fake::uses;
            frame(0,confirm|extra);
            CHECK(fake::uses-count==(extra?0:1));
            std::printf("P10 P2 A%s bell event=%d\n",extra?"+X":"",fake::uses-count);
        }
        for(int object:{131,132,165}) {
            setup(object);fake::guestY=(object==165?20:0);
            const int count=fake::specials+fake::trips;
            frame(0,confirm);CHECK(!Confirmation().empty());
            holdTravel(12);AgeTrip();holdTravel(10);
            const int resume=TravelProgress();
            auto renewed=Confirmation();
            holdTravel(59);
            CHECK(!resume && renewed.empty() && fake::specials+fake::trips==count);
            std::printf("P11 object=%d expired warning, held progress=%d renewed=%s event without new press=%d\n",object,resume,renewed.c_str(),fake::specials+fake::trips-count);
        }
        // Change target and press on the very same report. No action
        // should transfer to the object that has not been drawn yet.
        setup(71);yyc::npc.x=second.x-12;fake::requestCount=1;
        aim(-1);CHECK(draw()==1 && coop::home::actionGlyph.x==yyc::npc.x);
        const int animals=fake::animalCalls;
        aim(1,confirm);CHECK(fake::animalCalls==animals);
        CHECK(draw()==1 && coop::home::actionGlyph.x==yyc::puzzle.x);
        aim(1);aim(1,confirm);CHECK(fake::animalCalls==animals+1);
        puts("P02 same-report direction reversal waits for new target, fresh A works");

        for(int owner:{1,2}) {
            setup(132);yyc::puzzle.x=owner==1?first.x:second.x;
            const int count=fake::specials;
            frame(owner==1?confirm:0,owner==2?confirm:0);
            if(owner==1) CHECK(HostStation(&yyc::puzzle));
            auto h=report(confirm);h.pressed=0;
            for(int i=1;i<=59;++i) {
                CHECK(!Confirmation().empty());
                if(i==59) h.slot=3;
                fake::primary=owner==1?h:report(0);HostStep(&first);
                Tick(&first,&second,owner==2?h:report(0));
            }
            CHECK(!TravelProgress() && fake::specials==count && fake::wallet==100);
        }
        puts("P01 a controller replacement on the final tick cancels either slot-machine hold");

        setup(132);yyc::puzzle.x=first.x;
        fake::primary=report(confirm);
        CHECK(HostStation(&yyc::puzzle));
        HostStep(&first);Tick(&first,&second,report(0));
        CHECK(TravelProgress()==1 && !Confirmation().empty());
        auto hostHold=report(confirm);hostHold.pressed=0;
        for(int i=1;i<=59;++i) {
            fake::primary=hostHold;HostStep(&first);Tick(&first,&second,report(0));
            if(i<59) CHECK(!Confirmation().empty());
        }
        CHECK(fake::wallet==89 && !TravelProgress());
        puts("P01 P1 native edge before Tick can publish its first sample before charging");
        for(int variant:{0,1,2,3,4,5,6,7}) {
            setup(132);yyc::puzzle.x=first.x;
            auto heldConfirm=report(confirm);heldConfirm.pressed=0;
            if(variant==7)DelayDoor(); // A travel cooldown only applies to doors.
            fake::primary=variant==0?report(0):variant==2?heldConfirm:report(confirm);
            BeginInteractionFrame();
            CHECK(HostStation(&yyc::puzzle));
            if(variant==3)BeginInteractionFrame();
            if(variant==4)fake::charge=15;
            fake::primary=variant==0?report(confirm):heldConfirm;
            if(variant==5)fake::primary.slot=3;
            HostStep(&first);Tick(&first,&second,report(0));
            if(variant>=2 && variant<=5) {CHECK(!TravelProgress());continue;}
            CHECK(TravelProgress()==1);
            for(int i=1;i<=59;++i) {
                if(variant!=6) CHECK(!Confirmation().empty());
                BeginInteractionFrame();
                fake::primary=heldConfirm;HostStep(&first);Tick(&first,&second,report(0));
            }
            CHECK(fake::wallet==(variant==6?100:89) && !TravelProgress());
        }
        puts("P01 pre-poll host events match exact A edges, frame, price, device and visible warning");
        return 0;
    }
