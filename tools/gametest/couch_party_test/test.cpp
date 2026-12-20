// Exercise the real frame dispatcher, simulated native calls only.
#define COUCH_FOUR
#include "../couch_actor_test/test.cpp"
#define COUCH_INPUT_TEST
#include "intro.h"
#undef COUCH_INPUT_TEST

int main(){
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
    return 0;
}
