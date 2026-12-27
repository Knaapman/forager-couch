// Exercise the real frame dispatcher, simulated native calls only.
#define COUCH_FOUR
#include "../couch_actor_test/test.cpp"
#define COUCH_INPUT_TEST
#include "intro.h"
#undef COUCH_INPUT_TEST

// Exercise actual co-op movement and rescue steps. The native host,
// inventory panels, XInput reports and world objects remain simulated.
static void WanderTests(){
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    constexpr unsigned start=XINPUT_GAMEPAD_START,revive=XINPUT_GAMEPAD_A;
    constexpr unsigned recall=couch_input::kLT|XINPUT_GAMEPAD_B;
    auto fresh=[&](int count){
        Reset();home::Config()={};
        camera=lostViews=trackHeld=false;slot=3;room=yyc::kRoomGame;
        one={1,660,640,3};privateSeat=activeBoss=0;
        resource=target=live=hostBag=bag=menu=false;
        fps=60;barrier=0;
        for(int i=2;i<=4;++i){
            home::Data(i)={};created[i]=false;guestPad[i]={};held[i]=0;
        }
        trackHeld=true;step();
        for(int i=3;i<=count;++i) guestPad[i]={true,i-1,0,0,0,0,start};
        step(1,start);
        for(int i=3;i<=count;++i) guestPad[i]={true,i-1};
        step(2);
        CHECK(live && party::Count()==count && party::game.online==party::Mask());
    };
    auto drive=[](int seat,int n,float x=0,float y=0,unsigned key=0,bool connected=true){
        if(seat==2) step(n,key,x,y,connected);
        else {
            guestPad[seat]={connected,seat-1,x,y,0,0,key};
            step(n);
            guestPad[seat]={connected,seat-1};
        }
    };
    {
        fresh(4);
        party::game.vote={party::revision,party::Bit(1),1,237,900000,true};
        couch_input::BlockConfirm(true);
        offlineClock+=kSecond;
        guestPad[3].down=revive;guestPad[4].down=XINPUT_GAMEPAD_B;
        const int before=hostSteps;
        step(1,revive,0,0,true,0,0,revive);
        CHECK(!party::Voting() && !protectedA && hostSteps==before);
        for(int s=2;s<=4;++s) CHECK(!(guestPressed[s] & (revive|XINPUT_GAMEPAD_B)));
        guestPad[3].down=guestPad[4].down=0;step();
        puts("PASS a vote cancelled after a missed step consumes fresh A and B instead of routing them into play");
    }
    {
        fresh(4);
        auto spread=[&](int s,float dx){
            party::As(s,[&]{g.x=home::Data().x=float(one.x)+dx;});
        };
        spread(2,180);spread(3,-180);spread(4,240);step();
        CHECK(two.x==one.x+180 && third.x==one.x-180 && fourth.x==one.x+240);
        home::Config().hud=1;hostBag=bag=settings=true;
        const int before=hostSteps,oldHits=hits,oldStops=stopped;
        party::game.vote={party::revision,party::Mask(),1,237,900000,true};
        coverKind=287;step();
        CHECK(!party::Voting() && !hostBag && !bag && hostSteps==before);
        room=16;one.x+=90;one.y-=60;coverKind=324;step();
        CHECK(stopped>oldStops && !live && !created[3] && !created[4]);
        coverKind=0;
        constexpr unsigned chord=revive|couch_input::kRT;
        guestPad[3].down=guestPad[4].down=chord;
        const auto energy=home::Data(3).energy;
        step(1,chord,1,0,true,0,0,chord);
        CHECK(party::Mask()==15 && live && created[3] && created[4]);
        CHECK(!hostBag && !bag && !settings && hostSteps==before && hits==oldHits);
        CHECK(home::Data(3).energy==energy && !protectedA);
        for(int s=2;s<=4;++s) {
            auto* p=actorAt(s);
            CHECK(std::hypot(p->x-one.x,p->y-one.y)<=26);
            for(int j=2;j<s;++j) CHECK(std::hypot(p->x-actorAt(j)->x,p->y-actorAt(j)->y)>=14);
        }
        guestPad[3].down=guestPad[4].down=0;step();
        room=yyc::kRoomGame;one.x-=160;step();
        guestPad[4].connected=false;step();CHECK(party::Mask()==7 && !created[4]);
        guestPad[4]={true,3,0,0,0,0,start};step();guestPad[4].down=0;
        CHECK(party::Mask()==15 && created[4] && std::hypot(fourth.x-one.x,fourth.y-one.y)<=26);
        puts("PASS a spread four-seat party clears old room panels, input and positions on dungeon entry, returns and rejoins");
    }
    {
        fresh(4);room=16;activeBoss=24;step();
        for(int s=2;s<=4;++s) party::As(s,[&]{
            home::Data().tool=121;actor::Equip(&one,0);
        });
        target=true;mobKind=36;mob.x=one.x+5;mob.y=one.y;mob.hp=1;rewardOnVictory=true;
        extras[0]={5,one.x-13,one.y,20};extraCount=1;
        const auto swing=actor::MeleeTargets(&two,float(two.x),float(two.y),-1.f,0.f);
        CHECK(swing.count==2 && swing.list[0].id==mob.id);
        const int before=hits,oldHarvest=harvested,p3Turns=steps[3],p4Turns=steps[4];
        guestPad[3].down=guestPad[4].down=couch_input::kRT;
        step(1,couch_input::kRT,0,0,true,-1,0);
        CHECK(mob.hp<=0 && extras[0].hp==20 && hits==before+1 && harvested==oldHarvest+1);
        CHECK(rewardSeen==100900 && steps[3]==p3Turns && steps[4]==p4Turns);
        step(20,couch_input::kRT,0,0,true,-1,0);
        CHECK(rewardSeen==100900 && hits==before+1 && harvested==oldHarvest+1);
        rewardOnVictory=false;rewardId=0;target=false;extraCount=0;
        guestPad[3].down=guestPad[4].down=0;step();
        CHECK(!rewardSeen && !combatLock && party::Mask()==15);
        puts("PASS a dungeon victory ends the swing, stops later guest turns and publishes one native reward");

        activeBoss=24;step();
        const int beforeWipe=stopped;
        one.hp=0;for(int s=2;s<=4;++s) home::Data(s).hp=0;
        step();CHECK(party::game.failed && one.hp==0 && stopped==beforeWipe+1);
        step(8);CHECK(party::game.failed && stopped==beforeWipe+1);
        one.hp=1;activeBoss=0;step(2);
        CHECK(!party::game.failed && party::Mask()==15 && one.hp==1);
        for(int s=2;s<=4;++s) CHECK(home::Data(s).hp==1);
        puts("PASS simultaneous dungeon defeat hands off once, waits for the native host and restores all guest seats");
    }
    {
        constexpr unsigned lb=XINPUT_GAMEPAD_LEFT_SHOULDER,rb=XINPUT_GAMEPAD_RIGHT_SHOULDER;
        constexpr unsigned x=XINPUT_GAMEPAD_X,rt=couch_input::kRT;
        quickBar={118,54,88,54,88,63,89,80,237};
        for(int count:{2,4}) for(int seat=2;seat<=count;++seat){
            fresh(count);
            quickStock[54]=2;quickStock[88]=1;
            const int served=quickServed[seat];
            const int weapon=home::Data(seat).tool;
            CHECK(weapon==118);
            auto key=[&](unsigned button=0,int n=1){drive(seat,n,0,0,button);};
            key(lb);key();
            CHECK(belt::Active(seat)==88 && home::Data(seat).tool==weapon);
            drive(seat,5,0,-1);
            CHECK(shownItem[seat]==yyc::kNoOne);
            for(int s=2;s<=count;++s) if(s!=seat) CHECK(belt::Active(s)==-1 && shownItem[s]==weapon);
            key(rt,65);
            CHECK(quickStock[88]==0 && quickServed[seat]==served+1 && belt::Active(seat)==-1 && shownItem[seat]==weapon);
            party::As(seat,[&]{CHECK(!g.cooldown && !g.recoil && g.beltGuard);});
            key();key(lb);key();
            CHECK(belt::Active(seat)==54);
            key(x|rt,6);key();
            CHECK(quickStock[54]==2);
            key(x,55);key();
            CHECK(quickStock[54]==1 && belt::Active(seat)==54);
            key(rb);key();
            CHECK(belt::Active(seat)==-1 && home::Data(seat).tool==weapon);
            key(rb);key();
            CHECK(home::Data(seat).tool==121);
            key(lb);key();
            CHECK(home::Data(seat).tool==weapon);
            key(lb);key();CHECK(belt::Active(seat)==54);
            const auto bar=quickBar;
            quickBar.clear();key(x,25);
            CHECK(quickStock[54]==1 && belt::Active(seat)==-1 && quickServed[seat]==served+2);
            party::As(seat,[&]{CHECK(!g.cooldown && !g.recoil);});
            quickBar=bar;key();key(lb);key();
            CHECK(belt::Active(seat)==54);
            drive(seat,2,0,0,0,false);CHECK(!party::Joined(seat) && belt::Active(seat)==-1);
            key(start);key();CHECK(party::Joined(seat) && belt::Active(seat)==-1);
        }
        fresh(2);
        quickStock[88]=3;
        step(1,lb);step();CHECK(belt::Active(2)==88);
        swapNow=true;step();swapNow=false;
        CHECK(belt::Active(2)==-1 && quickStock[88]==3);
        step(1,lb);step();CHECK(belt::Active(2)==88);
        home::Data(2).hp=0;step();
        CHECK(P2Down() && belt::Active(2)==-1 && quickStock[88]==3);
        fresh(4);
        for(int s:{3,4})guestPad[s].down=lb;
        step(1,lb);
        for(int s:{3,4})guestPad[s].down=0;
        step();
        for(int s:{2,3,4}) CHECK(belt::Active(s)==88);
        quickStock[88]=1;activeBoss=45;
        const int served=quickServed[2]+quickServed[3]+quickServed[4];
        for(int s:{3,4})guestPad[s].down=x;
        step(40,x);
        CHECK(!quickStock[88] && quickServed[2]+quickServed[3]+quickServed[4]==served+1);
        for(int s:{2,3,4})party::As(s,[&]{
            CHECK(!g.cooldown && !g.recoil && g.beltGuard && belt::Active(s)==-1);
        });
        quickBar.clear();
        puts("PASS guest belts cycle only pinned safe meals, held X/RT cannot repeat or leak attacks after depletion, unpin or rejoin");
        fresh(4);
        quickBar={118};quickStock[54]=1;quickStock[88]=1;
        home::Config().pins[1]={88};home::Config().pins[2]={54};
        for(int s:{2,3,4}) { drive(s,1,0,0,lb);step(); }
        CHECK(belt::Active(2)==88 && belt::Active(3)==54 && belt::Active(4)==-1);
        drive(3,30,0,0,x);
        CHECK(!quickStock[54] && quickStock[88]==1 && belt::Active(3)==-1 && belt::Active(2)==88);
        drive(2,30,0,0,rt);
        CHECK(!quickStock[88] && belt::Active(2)==-1 && quickBar.size()==1 && quickBar[0]==118);
        quickBar.clear();
        home::Config().pins={};
        puts("PASS custom P2 and P3 belts can cycle and use different foods absent from P1's toolbar without changing P4");
    }
    {
        auto checkSpots=[&]{
            CHECK(party::Mask()==15 && live && created[3] && created[4]);
            for(int i=2;i<=4;++i){
                auto& p=*actorAt(i);
                CHECK(p.x==home::Data(i).x && p.y==home::Data(i).y);
                CHECK(Walkable(&one,p.x,p.y) && Unobstructed(&one,float(one.x),float(one.y),float(p.x),float(p.y)));
                for(int j=1;j<i;++j){
                    auto& other=j==1?one:*actorAt(j);
                    CHECK(std::hypot(p.x-other.x,p.y-other.y)>=14);
                }
            }
        };
        fresh(4);checkSpots();
        guestPad[3]=guestPad[4]={};step(2,0,0,0,false);
        CHECK(!Active() && party::Mask()==1);
        // An older party can have saved several guests on the same spot.
        for(int i=2;i<=4;++i){home::Data(i).x=596;home::Data(i).y=700;}
        for(int i:{3,4}) guestPad[i]={true,i-1,0,0,0,0,start};
        step(1,start);checkSpots();
        CHECK(two.x==596 && two.y==700);
        for(int i:{3,4}) guestPad[i]={true,i-1};
        step(2,0,0,0,false);
        CHECK(party::Mask()==13 && !live);
        const auto stayed=third;
        home::Data(2).x=float(stayed.x+1);home::Data(2).y=float(stayed.y);
        step(1,start);checkSpots();
        CHECK(third.x==stayed.x && third.y==stayed.y);
        puts("PASS simultaneous reconnect repairs overlapping saved positions and sparse P2 rejoin respects live guests");

        step();barrier=one.x+6;
        guestPad[3].down=guestPad[4].down=recall;
        step(1,recall);checkSpots();
        for(int i=2;i<=4;++i)CHECK(actorAt(i)->x<barrier);
        guestPad[3].down=guestPad[4].down=0;
        room=14;camera=true;step(2);checkSpots();
        one.x-=100;step();checkSpots();
        for(int i=2;i<=4;++i)CHECK(std::hypot(actorAt(i)->x-one.x,actorAt(i)->y-one.y)<=26);
        puts("PASS blocked party recalls and indoor camera regroup find distinct nearby walkable positions");

        fresh(4);
        party::As(4,[&]{
            // P2 already occupies (676,640). A narrow corridor allows
            // only eight pixels of clearance on the right, or none.
            Regroup(&one,660,640,{660,640,684,640});
            CHECK(g.x==668 && g.y==640);
            Regroup(&one,660,640,{660,640,660,640});
            CHECK(g.x==660 && g.y==640);
            water=true;
            Regroup(&one,660,640,Screen(&one,660,640));
            CHECK(g.x==660 && g.y==640);
            water=false;
            // A guest in the channel can force the next guest to the
            // outer ring without moving them beyond rescue range.
            home::Data(2).x=660;home::Data(2).y=650;
            Regroup(&one,660,640,{660,640,660,664});
            CHECK(g.x==660 && g.y==664);
        });
        puts("PASS narrow exits use the safest reachable gap, water and sealed views fall back to P1");
    }
    for(int count:{3,4}) for(int seat=2;seat<=count;++seat){
        fresh(count);
        auto& self=*actorAt(seat);
        const auto ox=self.x,oy=self.y;
        const int observer=seat==2?3:2;
        const auto other=*actorAt(observer);
        const auto resting=home::Data(observer).energy;
        privateSeat=observer;
        drive(seat,155,1);
        CHECK(self.x>one.x+260 && self.y==oy && home::Data(seat).x==self.x);
        CHECK(actorAt(observer)->x==other.x && actorAt(observer)->y==other.y);
        CHECK(home::Data(observer).energy==resting && home::Data(seat).energy<resting);
        const auto beach=self.x;
        privateSeat=seat;
        drive(seat,20,-1,0,couch_input::kRT);
        CHECK(self.x==beach && !party::Voting());
        privateSeat=0;hostBag=true;
        const int priorHits=hits,priorHarvest=harvested;
        rock={4,self.x+14,self.y,2};resource=true;step();
        party::As(seat,[&]{CHECK(actor::preview.target==rock.id && actor::preview.cx==rock.x);});
        party::As(observer,[&]{CHECK(actor::preview.target!=rock.id);});
        drive(seat,1,0,0,couch_input::kRT);
        CHECK(hits==priorHits+1 && harvested==priorHarvest+1 && rock.hp<=0 && depth==0);
        resource=hostBag=false;
        drive(seat,155,-1);
        CHECK(std::hypot(self.x-ox,self.y-oy)<.1 && home::Data(seat).x==self.x);
        CHECK(!Reviving() && !party::Voting() && party::Count()==count);
    }
    puts("PASS all guest seats walk away, browse independently, aim and harvest on a distant island, then walk back");

    // Every guest has the same live target in their preview before the
    // step. A lethal hit by an earlier seat must invalidate later swings.
    for(int count:{3,4}) for(bool lethal:{false,true}) {
        fresh(count);
        for(int i=2;i<=count;++i) party::As(i,[&]{
            home::Data().x=g.x=740;
            home::Data().y=g.y=float(640+4*(i-3));
        });
        rock={4,754,640,lethal?1.0:100.0};
        resource=true;
        step(2);
        for(int i=2;i<=count;++i) party::As(i,[&]{CHECK(actor::preview.target==rock.id);});
        const int before=hits, prior=harvested;
        for(int i=3;i<=count;++i) guestPad[i]={true,i-1,0,0,0,0,couch_input::kRT};
        step(1,couch_input::kRT);
        if(lethal) {
            CHECK(rock.hp<=0 && hits==before+1 && harvested==prior+1 && depth==0);
            step(30,couch_input::kRT);
            CHECK(hits==before+1 && harvested==prior+1 && depth==0);
        } else {
            CHECK(rock.hp>0 && hits==before+count-1 && harvested==prior && depth==0);
        }
        resource=false;
    }
    puts("PASS two or three guests swing at one last resource together and trigger harvest once");

    for(int count:{3,4}) for(int seat=2;seat<=count;++seat){
        fresh(count);
        auto& self=*actorAt(seat);
        drive(seat,132,0,-1);
        const auto farY=self.y;
        CHECK(one.y-farY>220);
        activeBoss=45;camera=lostViews=true;
        home::Data(seat).hp=0;step();
        const int started=party::game.falls[seat].left;
        CHECK(party::Seconds(seat)==12 && combatLock);
        drive(seat,60,0,0,recall);
        party::As(seat,[&]{CHECK(g.recall==60*unit);});
        drive(seat,57,0,0,0,false);
        CHECK(party::Down(seat) && party::Count()==count && self.y==farY);
        CHECK(!(party::game.online&party::Bit(seat)) && party::game.falls[seat].left==started-117*unit);
        party::As(seat,[&]{CHECK(!g.recall);});
        if(seat>2){
            guestPad[seat]={true,0,0,0,0,0,recall};step(4);
            CHECK(!(party::game.online&party::Bit(seat)));
            party::As(seat,[&]{CHECK(!g.recall);});
        }
        drive(seat,1);CHECK(party::game.online==party::Mask());
        drive(seat,89,0,0,recall);
        CHECK(party::Down(seat) && self.y==farY && !party::HelpPercent(seat));
        drive(seat,1,0,0,recall);
        CHECK(party::Down(seat) && std::hypot(self.x-one.x,self.y-one.y)<=16.1);
        CHECK(!party::HelpPercent(seat) && party::Seconds(seat)<=9);
        step();lead(89,revive);CHECK(party::Down(seat) && party::HelpPercent(seat)==98);
        lead(1,revive);CHECK(!Reviving() && home::Data(seat).hp>0 && party::Count()==count);
    }
    puts("PASS every distant guest KO keeps the seat and clock through unplug, wrong-slot input, fresh recall and nearby rescue");

    for(int seat:{2,3,4}){
        fresh(4);
        drive(seat,148,-1);
        const auto original=*actorAt(seat);
        home::Data(seat).hp=0;step();camera=lostViews=true;
        const int remaining=party::game.falls[seat].left;
        drive(seat,remaining/int(unit)-1,0,0,0,false);
        CHECK(party::game.falls[seat].left==unit && !party::game.failed);
        CHECK(actorAt(seat)->x==original.x && !home::Data(seat).hp);
        drive(seat,1,0,0,0,false);
        CHECK(NativeDeathActive() && one.hp==0);
        one.hp=1;drive(seat,5,0,0,0,false);
        CHECK(!NativeDeathActive() && !Reviving() && !party::Joined(seat));
        drive(seat,1,0,0,start);drive(seat,1);
        CHECK(home::Data(seat).hp==1 && party::Joined(seat));
        CHECK(party::Count()==4 && std::hypot(actorAt(seat)->x-one.x,actorAt(seat)->y-one.y)<=16.1);
    }
    puts("PASS every disconnected guest can time out at distance, native defeat and a verified respawn regroup all four");

    for(int count:{3,4}){
        fresh(count);
        const auto p2=two,p3=third,p4=fourth;
        privateSeat=3;
        for(int i=0;i<190;++i){
            one.x-=1;one.y+=1;
            camera=i%2==0;lostViews=i>45;
            step();
            CHECK(two.x==p2.x && two.y==p2.y && third.x==p3.x && third.y==p3.y);
            CHECK(count==3 || (fourth.x==p4.x && fourth.y==p4.y));
        }
        privateSeat=0;camera=lostViews=true;
        CHECK(!party::Gathered(3));
        one.hp=0;step();CHECK(P1Down());
        drive(3,30,0,0,revive);CHECK(!party::HelpPercent(1));
        drive(3,135,-1,1,revive);
        CHECK(std::hypot(third.x-one.x,third.y-one.y)<26 && !party::HelpPercent(1));
        step();drive(3,90,0,0,revive);
        CHECK(!Reviving() && one.hp>=1 && two.x==p2.x && two.y==p2.y);
    }
    puts("PASS P1 walks away from browsing and idle guests, P3 returns under camera loss and rescues with a fresh hold");
    fresh(4);
    guestPad[3].x=-1;guestPad[4].y=1;step(148,0,1);
    const auto east=two.x;
    CHECK(east>one.x+260 && third.x<one.x-260 && fourth.y>one.y+260);
    camera=lostViews=true;guestPad[3]={};guestPad[4]={};step();
    CHECK(party::Mask()==3 && !created[3] && !created[4] && live);
    step(30,0,1);CHECK(two.x==east && home::Data(2).x==east);
    for(int i:{3,4})guestPad[i]={true,i-1,0,0,0,0,start};
    step();for(int i:{3,4})guestPad[i]={true,i-1};
    step();CHECK(party::Mask()==15 && two.x==east);
    CHECK(std::abs(third.x-one.x)<=16 && std::abs(fourth.y-one.y)<=16);
    lostViews=false;step(4,0,1);CHECK(two.x>east);
    puts("PASS distant P2 retains position while P3 and P4 leave and rejoin together under camera shortage");

    fresh(4);
    guestPad[3].x=guestPad[4].x=-1;step(175);
    guestPad[3].x=guestPad[4].x=0;
    step(2,0,0,0,false);
    CHECK(party::Mask()==13 && !live && one.x-third.x>300 && one.x-fourth.x>300);
    const auto west=third.x;
    home::Data(3).hp=0;step(2,0,0,0,false);
    barrier=(third.x+fourth.x)*.5;
    guestPad[4].down=revive;step(45,0,0,0,false);
    CHECK(!party::HelpPercent(3));
    barrier=0;step(10,0,0,0,false);CHECK(!party::HelpPercent(3));
    guestPad[4].down=0;step(1,0,0,0,false);
    guestPad[4].down=revive;step(89,0,0,0,false);
    CHECK(party::HelpPercent(3)==98 && party::game.falls[3].helper==4);
    step(1,0,0,0,false);guestPad[4].down=0;
    CHECK(!Reviving() && !party::Joined(2) && home::Data(3).hp>0 && third.x==west);
    step(1,start);step();
    CHECK(party::Mask()==15 && third.x==west && one.x==660);
    puts("PASS sparse P3 and P4 pair rescues far from P1, rejects blocked and stale holds, stays in place on P2 rejoin");

    // Exercise departure through real BeforeP1Step/Tick, including the
    // case where P2 already left and a different guest is still playing.
    // captured is cleared only by the input fixture's couch_items::Reset.
    // hostBag supplies the synthetic P1 menu report independently.
    for(int count:{3,4}) for(bool sparse:{false,true}) for(bool chord:{false,true})
    for(bool browsing:{false,true}){
        fresh(count);
        if(sparse) {
            guestPad[count].x=1;
            step(6,0,0,0,false);
            CHECK(!live && party::Extended() && party::Joined(count));
            guestPad[count].x=0;
        }
        hostBag=browsing;
        captured=couch_items::pinned=true;
        step(1,0,0,0,!sparse);
        CHECK(captured && Active());
        const int before=stopped;
        if(chord) {
            for(int i=3;i<=count;++i) guestPad[i].down=couch_input::kPhoneButtons;
            const auto joined=party::Mask();
            step(1,couch_input::kPhoneButtons,0,0,!sparse);
            CHECK(Active() && party::Mask()==joined);
            for(int i=3;i<=count;++i) guestPad[i].down=0;
            step(1,0,0,0,!sparse);
        }
        const unsigned leave=chord?XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK:0;
        for(int i=3;i<=count;++i) guestPad[i]={chord,i-1,0,0,0,0,leave};
        step(1,leave,0,0,!sparse && chord);
        CHECK(!Active() && party::Mask()==1 && !live && !created[3] && !created[4]);
        CHECK(stopped==before+1 && !protectedA && !combatLock);
        CHECK(!captured && couch_items::pinned && g.world==slot);
        hostBag=false;
        for(int i=3;i<=count;++i) guestPad[i]={};
        step(3);
        CHECK(!Active() && !captured && stopped==before+1);
        step(1,start);step(2);
        CHECK(live && party::Mask()==3 && couch_items::pinned);
    }
    puts("PASS last guest leaves by disconnect or chord, releases host controls, keeps pins and permits P2 rejoin");

    for(int count:{3,4}) for(int cover:{0,1,2,3}){
        fresh(count);
        const auto pos=two;
        const int before=invalidated,stops=stopped;
        for(int i=3;i<=count;++i) guestPad[i]={};
        menu=cover==1;rewardId=cover==2?100901:0;discovery=cover==3;
        hostBag=cover>=2;
        settings=inspecting=cover!=0;
        step();
        CHECK(Active() && live && party::Mask()==3 && stopped==stops);
        CHECK(two.x==pos.x && two.y==pos.y && invalidated==before+(cover!=0));
        CHECK(rewardSeen==rewardId && !hostBag && !settings && !inspecting);
        menu=discovery=false;rewardId=0;
        step(4,0,1);
        CHECK(live && two.x>pos.x && !rewardSeen);
    }
    puts("PASS P2 keeps position on guest exit and native menus, rewards and discovery cards retain original camera");
    Reset();trackHeld=false;
}

int main(){
    {
        using namespace coop;
        CHECK(gui::SeatText("p2   p1/p2 full menu",4)=="p4   p1/p2 full menu");
        CHECK(gui::SeatText("p1/p2 full map",3)=="p1/p2 full map");
        // The six saved colour indices must retain their exact appearance,
        // including when both players picked the same swatch.
        constexpr int original[]={
            gui::Rgb(255,244,206),gui::Rgb(113,233,251),gui::Rgb(255,169,196),
            gui::Rgb(151,245,156),gui::Rgb(255,202,99),gui::Rgb(206,171,255)};
        for(int p1=0;p1<6;++p1) for(int p2=0;p2<6;++p2) {
            const auto tint=[&](int n){return gui::SeatColor(party::ColorIndex(n,p1,p2));};
            CHECK(tint(1)==original[p1] && tint(2)==original[p2]);
            CHECK(tint(3)==gui::Rgb(255,70,199) && tint(4)==gui::Rgb(255,120,32));
            for(int n:{3,4}) CHECK(tint(n)!=tint(1) && tint(n)!=tint(2));
        }
        CHECK(gui::SeatColor(-1)==original[0] && gui::SeatColor(8)==original[0]);
        puts("PASS distinct P3/P4 accents across all 36 saved colour pairs, original duo palette preserved");
    }
    {
        using namespace coop::lab;
        int right=0,confirm=0;
        for(int i=1;i<=180;++i){
            choice.Next(true);
            choice.Observe(0,true);
            unsigned short p1=0,p3=0;
            unsigned long packet=32;
            choice.Runner(2,true,p3,packet);
            choice.Runner(0,true,p1,packet);
            CHECK(!p3);
            if(p1==8){CHECK(i==31+right);++right;}
            else if(p1==4096){
                CHECK(i==65 && right==11);++confirm;
                p1=0;
                CHECK(!choice.Runner(0,true,p1,packet) && !p1);
            } else CHECK(!p1 && packet==32);
        }
        CHECK(right==11 && confirm==1 && choice.phase==ControllerChoice::Done);
        puts("PASS simulated P1 sees Right, a neutral gap and one A, with no repeat on another read");
        for(int fault=0;fault<7;++fault){
            ControllerChoice seq;
            for(int i=1;i<=100;++i){
                seq.Next(!(fault==0 && i==33)); // focus loss
                if(fault!=1 || i>41) seq.Observe(0,!(fault==2 && i==52)); // late or unplugged
                if(fault==3 && i<=41) continue; // only capability polls during Right
                if(fault==4 && i>=42 && i<65) continue; // no release
                unsigned short key=(fault==5 && i==53)?2:0; // manual override
                unsigned long packet=0;
                seq.Runner(0,!(fault==6 && i==52),key,packet);
                CHECK(key!=4096);
            }
            CHECK(seq.phase==ControllerChoice::Done);
        }
        EndSelection();
        puts("PASS loss of focus, late connect, unplug, caps-only polls, missed release, override and gating cannot confirm");
    }
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    constexpr unsigned start=XINPUT_GAMEPAD_START,a=XINPUT_GAMEPAD_A;
    step();step(1,start);
    CHECK(live && party::Count()==2);
    constexpr unsigned lt=couch_input::kLT,heal=lt|XINPUT_GAMEPAD_DPAD_DOWN;
    trackHeld=true;
    home::Data().hp=2;one.hp=2;
    lead(1,lt);lead(50,heal);CHECK(gives==1 && giver==1 && recipient==2);step();
    step(1,lt);step(50,heal);CHECK(gives==2 && giver==2 && recipient==1);step();
    hostBag=true;
    lead(1,lt);lead(50,heal);CHECK(gives==2);step();
    step(1,lt);step(50,heal);CHECK(gives==3 && giver==2 && recipient==1);step();
    hostBag=false;
    lead(1,lt);lead(42,heal);
    activeBoss=27;
    lead(50,heal);CHECK(gives==3);step();
    gives=0;
    puts("PASS quick aid outside combat works both ways, honours personal controls and stops as combat starts");
    lead(55,heal);CHECK(!gives);step(); // simultaneous buttons
    lead(1,lt);lead(45,heal);
    CHECK(!gives && previewFor==1 && preview=="hold to heal player 2");
    lead(1,heal);CHECK(gives==1 && giver==1 && recipient==2);
    lead(80,heal);lead(3,XINPUT_GAMEPAD_DPAD_DOWN);step();CHECK(gives==1);
    fps=30;step(1,lt);step(23,heal);
    CHECK(gives==1 && previewFor==2 && preview=="hold to heal player 1");
    step(1,heal);CHECK(gives==2 && giver==2 && recipient==1);
    fps=60;step();
    for(int fault=0;fault<12;++fault){
        step(1,lt);step(44,heal);
        switch(fault){
            case 0:++focusEpoch;break;
            case 1:offlineClock+=kSecond;break;
            case 2:barrier=(two.x+one.x)/2;break;
            case 3:rewardId=220;break;
            case 4:menu=true;break;
            case 5:home::nativeOverlayHidden=true;break;
            case 6:g.iced=1;break;
            case 7:one.hp=3;break;
            case 8:activeBoss=0;break; // lock retained across phase gaps
            case 9:settings=true;break;
            case 10:break; // host disconnected
            case 11:break; // stray button
        }
        step(1,fault==11?heal|a:heal,0,0,true,0,0,0,fault!=10);
        barrier=0;rewardId=0;menu=settings=home::nativeOverlayHidden=false;
        one.hp=2;activeBoss=27;
        step(50,heal);step();CHECK(gives==2);
    }
    activeBoss=0;one.hp=3;home::Data().hp=3;step(15);trackHeld=false;
    puts("PASS ally potion chord in boss fights at 30/60 FPS, preview and single use, blocked holds require a fresh press");
    for(int i:{3,4})guestPad[i]={true,i-1,0,0,0,0,start,start,0};
    step();
    CHECK(party::Mask()==15 && created[3] && created[4]);
    CHECK(third.x<one.x && two.x>one.x && fourth.y>one.y);
    for(int i:{3,4})guestPad[i]={true,i-1};
    const int before=hostSteps;
    guestPad[3].x=-1;guestPad[4].y=1;
    step(30,0,1);
    CHECK(hostSteps==before+30 && steps[3]==steps[4] && steps[3]>=30);
    CHECK(third.x<630 && two.x>690 && fourth.y>675);
    CHECK(home::Data(3).x==third.x && home::Data(4).y==fourth.y);
    puts("PASS simultaneous Start, three guest poses, three independent sticks and one host tick");
    for(int i:{3,4})guestPad[i]={true,i-1};
    for(int boss:{24,27,45}){
        activeBoss=boss;settings=hostBag=bag=true;step();
        CHECK(combatLock && party::Fighting() && !hostBag && !bag && !settings);
        menu=true;step();CHECK(party::Fighting() && !combatLock);
        menu=false;step();CHECK(combatLock);
        rewardId=220;step();CHECK(!combatLock);
        rewardId=0;step();CHECK(combatLock);
        activeBoss=0;step(14);CHECK(combatLock);
        step();CHECK(!combatLock && !party::Fighting());
    }
    puts("PASS boss parent and standalone boss locks close private panels, allow mandatory screens and span phase gaps");
    {
        auto moveTo=[](int seat,float dx){
            party::As(seat,[&]{
                home::Data().x=g.x=float(one.x)+dx;home::Data().y=g.y=float(one.y);
            });
        };
        auto hold3=[](int n,unsigned key){guestPad[3].down=key;step(n);};
        activeBoss=45;trackHeld=true;
        moveTo(2,70);moveTo(3,-30);moveTo(4,-40);
        one.hp=2;home::Data(4).hp=2;step();
        hold3(1,lt);hold3(46,heal);
        CHECK(gives==3 && giver==3 && recipient==4 && previewFor==3 && preview=="hold to heal player 4");
        hold3(1,0);
        home::Data(4).hp=3; // healthy nearest may not redirect to wounded P1
        const int beforeMiss=notes;
        hold3(1,lt);hold3(50,heal);hold3(1,0);CHECK(gives==3);
        CHECK(previewFor==3 && preview=="move near one hurt ally" && notes==beforeMiss+1);
        home::Data(4).hp=2;
        for(float offset:{-62.f,-72.f,-90.f}){
            hold3(1,lt);hold3(45,heal);moveTo(4,offset);
            const int beforeCancel=notes;
            hold3(50,heal);hold3(1,0);CHECK(gives==3);
            CHECK(previewFor==3 && preview=="heal cancelled" && notes==beforeCancel+1);
            moveTo(4,-40);
        }
        hold3(1,lt);hold3(45,heal);guestPad[4].connected=false;
        hold3(55,heal);CHECK(gives==3 && !party::Joined(4));
        guestPad[4]={true,3,0,0,0,0,start};hold3(1,0);guestPad[4]={true,3};
        CHECK(party::Joined(4));
        puts("PASS P3 can target P4, never redirects on full health, tie, distance changes or disconnect");
        auto together=[&](){
            guestPad[3].down=lt;lead(1,lt);
            guestPad[3].down=heal;lead(75,heal);
            guestPad[3].down=0;step();
        };
        home::Data(2).hp=2;home::Data(4).hp=2;
        moveTo(2,16);moveTo(3,-30);moveTo(4,-40);
        together();CHECK(gives==5 && giver==3 && recipient==4);
        moveTo(2,-17);moveTo(4,-80);
        together();CHECK(gives==6 && giver==1 && recipient==2);
        one.hp=3;home::Data(2).hp=3;home::Data(4).hp=3;
        activeBoss=0;step(15);trackHeld=false;
        puts("PASS concurrent holds can heal different allies, two senders targeting the same wound spend only once");
    }
    const float prior2=home::Data(2).energy,prior3=home::Data(3).energy,prior4=home::Data(4).energy;
    guestPad[3].down=guestPad[4].down=couch_input::kRT;
    step();
    CHECK(home::Data(2).energy==prior2 && home::Data(3).energy<prior3 && home::Data(4).energy<prior4);
    CHECK(g.recoil==0 && g.cooldown==0);
    for(int i:{3,4}) party::As(i,[&]{CHECK(g.recoil>0 && g.cooldown>0);});
    guestPad[3].down=guestPad[4].down=0;
    step(32);
    puts("PASS concurrent P3/P4 tool use consumes only their stamina and locks only their cooldowns");
    party::As(3,[&]{Hurt(0,nullptr);CHECK(home::Data().hp==2);});
    CHECK(home::Data(2).hp==3 && home::Data(4).hp==3);
    guestPad[3].down=guestPad[3].pressed=XINPUT_GAMEPAD_RIGHT_SHOULDER;step();
    guestPad[3].down=guestPad[3].pressed=0;
    CHECK(home::Data(3).tool!=home::Data(4).tool && home::Data(2).tool==home::Data(4).tool);
    puts("PASS damage and tool changes remain local to the acting guest");
    const auto thirdX=third.x;
    guestPad[4].connected=false;step();
    CHECK(party::Mask()==7 && !created[4] && third.x==thirdX);
    guestPad[4]={true,3,0,0,0,0,start,start};step();guestPad[4]={true,3};
    CHECK(party::Mask()==15 && created[4]);
    step(1,0,0,0,false);
    CHECK(party::Mask()==13 && created[3] && created[4] && !live);
    step(1,start);CHECK(party::Mask()==15 && live);
    puts("PASS removal of P4 and P2, sparse roster and same-seat rejoin");
    for(int i=2;i<=4;++i)party::As(i,[&]{g.x=float(one.x+i*3);g.y=float(one.y);home::Data().x=g.x;home::Data().y=g.y;});
    activeBoss=27;
    home::Data(3).hp=0;home::Data(4).hp=0;step(2);
    step(1,XINPUT_GAMEPAD_DPAD_DOWN,0,0,true,0,0,XINPUT_GAMEPAD_DPAD_DOWN);
    CHECK(combatLock && hostMeals==1 && couch_items::guestMeals[2]==1 && !couch_items::guestMeals[4]);
    activeBoss=0;
    CHECK(party::Fallen()==12 && party::Seconds(4)==12);
    lead(45,a);CHECK(party::HelpPercent(3)==50 && party::HelpPercent(4)==0);
    lead(45,a);CHECK(!party::Down(3) && party::Down(4));
    step();guestPad[3].down=a;step(90);guestPad[3].down=0;
    CHECK(!Reviving() && home::Data(4).hp>0);
    one.hp=0;step();guestPad[4].down=a;step(90);guestPad[4].down=0;
    CHECK(!Reviving() && one.hp>=1);
    puts("PASS simultaneous knockdowns, nearby P1, P3 and P4 rescues including the host");
    home::Data(4).hp=0;step(721);
    CHECK(party::game.failed && one.hp==0);
    one.hp=1;step(2);CHECK(!party::game.failed && home::Data(4).hp==1);
    puts("PASS twelve second expiry requests native defeat and waits for respawn");
    {
        constexpr unsigned recall=couch_input::kLT|XINPUT_GAMEPAD_B;
        auto at=[](int seat,float dx){
            party::As(seat,[&]{
                home::Data().x=g.x=float(one.x)+dx;home::Data().y=g.y=float(one.y);
            });
        };
        camera=lostViews=true;
        at(2,12);at(3,180);at(4,-180);step();
        CHECK(third.x==one.x+180 && fourth.x==one.x-180);
        created[4]=false;step();CHECK(created[4] && fourth.x==one.x-180);
        guestPad[4].x=1;step(8);guestPad[4].x=0;
        CHECK(fourth.x>one.x-180 && fourth.x<one.x-150);
        home::Data(3).hp=0;step();
        lead(30,a);CHECK(party::HelpPercent(3)==0 && third.x==one.x+180);
        guestPad[3].down=recall;step(89);
        CHECK(third.x==one.x+180 && party::Down(3));
        step();guestPad[3].down=0;
        CHECK(third.x==home::Data(3).x && std::abs(one.x-third.x)<=16 && party::Down(3));
        lead(45,a);CHECK(party::HelpPercent(3)==50);
        guestPad[4].pressed=guestPad[4].down=recall;lead(1,a);
        CHECK(std::abs(fourth.x-one.x)<=16 && party::HelpPercent(3)>50);
        guestPad[4].pressed=guestPad[4].down=0;lead(44,a);
        CHECK(!Reviving() && home::Data(3).hp>0);
        puts("PASS lost views keep P3/P4 in place, downed recall spends 1.5s, unrelated regroup preserves ongoing rescue");
        room=14;step(2);at(3,50);step();
        home::Data(3).hp=0;step();CHECK(party::Down(3));
        one.x-=50;step();CHECK(std::abs(third.x-one.x)<=16 && third.x==home::Data(3).x);
        lead(90,a);CHECK(!Reviving());
        one.hp=0;step();CHECK(P1Down());
        one.id=11;one.hp=3;room=15;step();
        CHECK(!P1Down() && one.hp==3);
        room=yyc::kRoomGame;one.x+=50;one.id=1;camera=lostViews=false;step(2);
        puts("PASS indoor camera relocation updates rescue coordinates and a replacement avatar does not inherit the fatal hit");
        at(2,10);at(3,12);at(4,17);
        home::Data(3).hp=home::Data(4).hp=0;step();
        step(45,a,0,0,true,0,0,a);
        CHECK(party::HelpPercent(3)==50 && party::HelpPercent(4)==50);
        CHECK(party::game.falls[3].helper==1 && party::game.falls[4].helper==2);
        g.iced=1;step(45,a,0,0,true,0,0,a);
        CHECK(!party::Down(3) && party::Down(4) && !party::HelpPercent(4));
        step();step(90,a);CHECK(!Reviving());
        puts("PASS simultaneous rescues use distinct targets and a frozen helper needs a fresh hold");
        step(1,0,0,0,false);CHECK(party::Mask()==13 && !live);
        home::Data(4).hp=0;step(721,0,0,0,false);CHECK(party::game.failed);
        one.hp=1;step(2,0,0,0,false);
        CHECK(!party::game.failed && !g.rescue.failed && !g.returnAfterDeath);
        step(1,start);CHECK(live && party::Mask()==15);
        g.invulnerable=0;home::Data().hp=3;IceHit(10);
        CHECK(g.iced==10);Hurt(0,nullptr);CHECK(home::Data().hp==2);
        puts("PASS sparse party defeat does not make rejoining P2 immune to freezing or damage");
    }
    party::VoteStep(15,15,0,false,1000);CHECK(!party::Ready(1,301));
    party::VoteStep(7,15,14,false,1000);CHECK(!party::Ready(1,301));
    party::VoteStep(15,15,0,false,1000);CHECK(!party::Ready(1,301));
    party::VoteStep(15,15,8,false,1000);CHECK(party::Ready(1,301));
    CHECK(!party::Ready(1,301));party::Leave(3);
    party::VoteStep(11,11,10,false,1000);CHECK(!party::Voting());
    puts("PASS distant or stale votes cannot spend a sigil and approval is one use");
    balance::Fight fight;
    fight.Begin(balance::presets[3],yyc::kRoomGame,true);
    int dummyBoss=0;
    fight.Hit(3,8,27,&dummyBoss,100,94);
    CHECK(fight.Amount(7,3,8,27,&dummyBoss)==7);
    CHECK(fight.Amount(7,4,8,27,&dummyBoss)==4);
    fight.Hit(4,8,27,&dummyBoss,94,90);
    CHECK(fight.Amount(7,4,8,27,&dummyBoss)==7);
    CHECK(fight.Amount(7,1,8,27,&dummyBoss)==4);
    CHECK(fight.Amount(7,0,8,27,&dummyBoss)==7 && fight.Amount(7,5,8,27,&dummyBoss)==7);
    puts("PASS two guests can jointly pressure a boss without counting their own repeat attacks");
    Reset();CHECK(party::Count()==1 && !Active() && !protectedA);
    WanderTests();
    return 0;
}
