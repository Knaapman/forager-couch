// Reuse the same GameMaker doubles without running the unrelated duo suite.
#define main UnusedDuoChecks
#pragma warning(push)
#pragma warning(disable:4715)
#include "../couch_bag_test/test.cpp"
#pragma warning(pop)
#undef main
#include "party_rules.h"
void StartDelayedResponse();
int main(){
    using namespace coop;
    using namespace coop::couch_items;
    constexpr unsigned a=XINPUT_GAMEPAD_A;
    yyc::CInstance first{},guest{90};
    fake::host=&first;
    fake::guest=&guest;
    fake::dispatch=true;
    fake::stationX=149;
    auto report=[&](int seat,bool hold=false,bool edge=false){
        couch_input::Pad p{};
        p.connected=true;p.slot=seat-1;
        p.down=hold?a:0;p.pressed=edge?a:0;
        return p;
    };
    auto prepare=[&](unsigned mask){
        party::Clear();
        for(int s=1;s<=4;++s) if(mask&party::Bit(s)) party::Bind(s,s-1);
        fake::menu=fake::shared=false;
        fake::piece=132;
        fake::wallet=100;
        fake::primary=report(1);
        for(int s=2;s<=4;++s) party::As(s,[]{Reset();});
        yyc::puzzle.x=first.x;
        BeginInteractionFrame();
        HostStep(&first);
        for(int s=2;s<=4;++s) if(party::Joined(s)) party::As(s,[&]{Tick(&first,&guest,report(s));});
    };
    for(int s:{3,4}) for(unsigned mask:{1u|party::Bit(s),15u}){
        prepare(mask);
        const int host=fake::hostRequests,partner=fake::guestRequests;
        party::As(s,[&]{
            auto key=[&](unsigned button){
                auto p=report(s);p.down=p.pressed=button;
                Tick(&first,&guest,p);
                CHECK(!fake::shared && !fake::menu && !BorrowedMenu());
                CHECK(fake::hostRequests==host && fake::guestRequests==partner);
            };
            for(unsigned panel:{unsigned(XINPUT_GAMEPAD_DPAD_UP),unsigned(XINPUT_GAMEPAD_DPAD_LEFT),
                                unsigned(XINPUT_GAMEPAD_DPAD_RIGHT)}){
                key(panel);CHECK(BagOpen(2));
                key(XINPUT_GAMEPAD_Y);CHECK(BagOpen(2));
                if(panel==XINPUT_GAMEPAD_DPAD_RIGHT){
                    key(XINPUT_GAMEPAD_X);CHECK(couch_land::Active(2));
                    key(XINPUT_GAMEPAD_Y);CHECK(couch_land::Active(2));
                }
                CloseBag(2);
            }
            couch_trade::guestPreview=true;
            key(XINPUT_GAMEPAD_Y);CHECK(couch_trade::Active(2));
            CloseBag(2);
        });
    }
    puts("PASS raw P3/P4 Y cannot open a global menu from private bags, skills, build, land or trade previews");
    for(int s:{2,3,4}) for(bool changed:{false,true}) {
        prepare(15);
        party::As(s,[]{StartDelayedResponse();});
        if(changed) party::Leave(4);
        fake::menu=true;
        HostStep(&first);
        CHECK(fake::shared==(s==2 && !changed));
    }
    puts("PASS delayed native dialogue borrows only from P2 and cancels handoff across roster changes");
    for(bool door:{false,true}) for(unsigned mask:{5u,9u,13u,15u}) for(int caller=1;caller<=4;++caller) {
        if(!(mask&party::Bit(caller))) continue;
        prepare(mask);
        const int before=door?fake::trips:fake::specials;
        if(door) {fake::piece=165;fake::guestY=28;}
        const int service=caller!=1?caller:(mask&2)?2:(mask&4)?3:4;
        home::Data(2).hp=mask&2?3.f:0.f;
        yyc::puzzle.x=caller==1?first.x:guest.x;
        for(int step=0;step<60;++step) {
            BeginInteractionFrame();
            if(!step && caller==1) CHECK(HostStation(&yyc::puzzle));
            fake::primary=report(1,caller==1,!step && caller==1);
            HostStep(&first);
            for(int s=2;s<=4 && !fake::menu;++s) if(party::Joined(s)) party::As(s,[&]{
                Tick(&first,&guest,report(s,s==caller,!step && s==caller));
            });
            if(step==59) break;
            if(TravelProgress()!=step+1) std::fprintf(stderr,"mask=%u caller=%d step=%d got=%d: %s\n",mask,caller,step,TravelProgress(),fake::notice.c_str());
            CHECK(TravelProgress()==step+1);
            for(int s=2;s<=4;++s) if(party::Joined(s)) party::As(s,[&]{
                const auto msg=Confirmation();
                CHECK((s==service)==!msg.empty());
                if(!msg.empty()) CHECK(msg.find("p"+std::to_string(caller)+"  hold a")!=std::string::npos);
            });
        }
        CHECK(!TravelProgress() && fake::shared==(!door && caller==2));
        if(door) {
            CHECK(fake::wallet==100 && fake::trips==before+1);
            fake::changing=0;fake::guestY=0;
        } else CHECK(fake::wallet==89 && fake::specials==before+1);
    }
    puts("PASS sparse P1/P3, P1/P4, P1/P3/P4 and full rosters bind each station or travel hold to one seat and one event");
    for(int interruption:{0,1,2}) {
        prepare(13);
        fake::primary=report(1,true,true);
        HostStep(&first);
        CHECK(HostStation(&yyc::puzzle));
        CHECK(TravelProgress()==1);
        party::As(interruption==1?4:3,[&]{Confirmation();});
        if(!interruption) party::Leave(3);
        if(interruption==2) ++fake::epoch;
        fake::primary=report(1,true);
        HostStep(&first);
        party::As(interruption==0?4:3,[&]{Tick(&first,&guest,report(party::Seat()));});
        CHECK(!TravelProgress() && fake::wallet==100);
    }
    prepare(15);
    fake::primary=report(1,true,true);
    HostStep(&first);
    CHECK(HostStation(&yyc::puzzle) && TravelProgress()==1);
    StartDelayedResponse();
    fake::shared=true;
    party::combat.engaged=true;
    const auto trips=fake::trips,specials=fake::specials,talks=fake::conversations;
    const auto hostRequests=fake::hostRequests,guestRequests=fake::guestRequests;
    fake::stationX=guest.x;
    yyc::puzzle.x=guest.x;
    fake::requestCount=1;
    auto press=[&](int s,unsigned button) {
        auto p=report(s);p.down=p.pressed=button;
        if(s==1) {fake::primary=p;HostStep(&first);}
        else party::As(s,[&]{
            Tick(&first,&guest,p);
            CHECK(!BagOpen(2) && !SideOpen(2) && Confirmation().empty());
        });
    };
    fake::menu=true;
    press(1,0);press(2,XINPUT_GAMEPAD_LEFT_THUMB);
    CHECK(fake::shared && fake::menu);
    fake::menu=false;
    for(int piece:{132,165,191,0}) {
        fake::piece=piece;
        for(unsigned button:std::array<unsigned,9>{a, a|couch_input::kLT, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_DPAD_RIGHT,
                XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_LEFT_THUMB,0}) {
            BeginInteractionFrame();
            CHECK(HostStation(&yyc::furnace) && HostStation(&yyc::npc));
            if(piece) CHECK(HostStation(&yyc::puzzle));
            for(int s=1;s<=4;++s) press(s,button);
            if(button==XINPUT_GAMEPAD_Y) CHECK(fake::notice=="boss   down to eat");
            CHECK(!fake::menu && !fake::shared && !BorrowedMenu() && !TravelProgress() && !BagOpen(1));
            CHECK(fake::wallet==100 && fake::trips==trips && fake::specials==specials && fake::conversations==talks);
            CHECK(fake::hostRequests==hostRequests && fake::guestRequests==guestRequests);
        }
    }
    fake::requestCount=0;
    fake::piece=71;
    fake::animalDelay=0;
    const int animals=fake::animalCalls;
    CHECK(!HostStation(&yyc::puzzle));
    press(2,a);
    CHECK(fake::animalCalls==animals+1 && !fake::menu && !fake::shared);
    guest.x=first.x;
    for(int kind:{112,125}) {
        fake::piece=fake::payoutType=kind;
        fake::payoutLength=2;
        fake::payout=kind==112?-1:0;
        CHECK(HostStation(&yyc::collection));
        fake::payout=1;
        CHECK(!HostStation(&yyc::collection));
    }
    home::Config().bags=0;
    fake::grid[3]={54,4};fake::debits=0;
    fake::hostEnergy=20;
    for(int s=2;s<=4;++s) home::Data(s).energy=20;
    home::nativeOverlayHidden=true;
    for(int s=1;s<=4;++s) press(s,XINPUT_GAMEPAD_DPAD_DOWN);
    CHECK(!fake::debits && HostStation(&yyc::collection));
    home::nativeOverlayHidden=false;
    for(int s=1;s<=4;++s) {
        press(s,XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_Y);
        CHECK(fake::debits==s-1);
        press(s,XINPUT_GAMEPAD_DPAD_DOWN);
        CHECK(fake::debits==s && (s==1?fake::hostEnergy:home::Data(s).energy)==50);
        if(s<4) CHECK(home::Data(s+1).energy==20);
    }
    party::combat={};
    press(1,0);press(2,XINPUT_GAMEPAD_LEFT_THUMB);
    CHECK(fake::shared);
    puts("PASS stale holds cancel on changes, bosses block menus and travel, keep meals and quick actions, then restore borrowing");
}
