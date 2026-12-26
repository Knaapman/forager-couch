#define main original_fixture
#include "couch_meals_test/test.cpp"
#undef main
// This legacy bag fixture supplies stand-ins for trade and land APIs.
// The real panel readers run separately in phone-rows.cpp.
namespace coop::couch_trade { void PhoneRows(companion::Journal&) {} }
namespace coop::couch_land { void PhoneRows(companion::Journal&) {} }

static void LastServing() {
    using namespace fake;
    using namespace coop;
    using namespace coop::couch_items;
    // Both players reviewed the last berry. Keep another edible row directly
    // behind it to catch a stale LT moving onto the newly selected stack.
    for(int phone:{1,3,4}) for(bool phoneFirst:{false,true}) {
        const int pad=phone==4?1:4, lane=party::Lane(pad);
        grid={};grid[0]={54,1};grid[1]={88,2};
        hostHp=1;hostEnergy=20;
        for(int s=2;s<=4;++s) {home::Data(s).hp=1;home::Data(s).energy=20;}
        const int before=debits;
        party::Scope controller(pad);
        CloseBag(lane);
        sigils::Press(lane,XINPUT_GAMEPAD_DPAD_UP);
        sigils::Press(lane,XINPUT_GAMEPAD_START);
        CHECK(PackFor(lane).detail.item==54 && PackFor(lane).detail.total==1);
        auto use=[&] {
            CHECK(PhoneUse(host,phone,54,1).empty()==phoneFirst);
        };
        if(phoneFirst) use();
        sigils::Press(lane,couch_input::kLT);
        if(!phoneFirst) use();
        CHECK(debits==before+1 && grid[0].amount==0 && grid[1].amount==2);
        const int winner=phoneFirst?phone:pad;
        for(int seat=1;seat<=4;++seat) {
            CHECK((seat==1?hostHp:home::Data(seat).hp)==(seat==winner?3:1));
            CHECK((seat==1?hostEnergy:home::Data(seat).energy)==(seat==winner?100:20));
        }
        CloseBag(lane);
    }
    std::puts("PASS last berry goes to one phone or controller in either order, adjacent potion untouched");
}

int main() {
    using namespace fake;
    using namespace coop;
    using namespace coop::couch_items;
    yyc::CInstance one{},two{};
    host=&one;guest=&two;
    dispatch=available=aidActors=namedEnergy=true;
    area=yyc::kRoomGame;
    hostHp=1;hostMax=3;hostEnergy=20;hostLimit=100;
    mealHp=2;mealEnergy=90;
    party::Clear();party::game={};party::game.online=15;
    for(int s=1;s<=4;++s){
        party::Bind(s,s-1);
        if(s>1){home::Data(s)={};home::Data(s).hp=1;home::Data(s).energy=20;}
    }
    grid={};grid[0]={54,5};grid[1]={88,2};
    CHECK(PhoneUseKind(host,54)==1 && PhoneUseKind(host,88)==2);
    for(int id:{-1,31,63,78,79,80,81,84,89,237}) CHECK(!PhoneUseKind(host,id));
    for(int s=1;s<=4;++s) {
        const int before=6-s;
        CHECK(!PhoneUse(host,s,54,before+1).empty());
        auto r=PhoneUse(host,s,54,before);
        if(!r.empty()) std::printf("P%d: %s\n",s,r.c_str());
        CHECK(r.empty() && grid[0].amount==before-1 && debits==s);
        CHECK(hostHp==3);
        for(int p=2;p<=4;++p) CHECK(home::Data(p).hp==(p<=s?3:1));
        CHECK(!PhoneUse(host,s,54,before-1).empty());
    }
    CHECK(!PhoneUse(host,1,88,2).empty());
    home::Data(4).hp=1;
    absentSeat=4; CHECK(!PhoneUse(host,4,88,2).empty()); absentSeat=0;
    party::combat.engaged=true; CHECK(!PhoneUse(host,4,88,2).empty());party::combat.engaged=false;
    shared=true; CHECK(!PhoneUse(host,4,88,2).empty());shared=false;
    CHECK(PhoneUse(host,4,88,2).empty() && home::Data(4).hp==3 && debits==5 && grid[1].amount==1);
    std::puts("PASS P1-P4 phone food, healing, unchanged other seats, stale counts, full vitals, absent guest, combat, shared overlay and specials");
    LastServing();
    const auto oldDebits=debits, oldConversations=conversations;
    menuSurvey=true;
    metadata.clear();
    requestCount=1;requestItem=54;requested=7;
    reqLength=2;spoken=true;unloaded=false;
    yyc::npc.x=959;npcY=577;
    auto requests=[](){return companion::ReadJournal(fake::host).requests;};
    for(int s=1;s<=4;++s){
        party::Scope scope(s);
        const auto rows=requests();
        CHECK(rows.size()==1 && rows[0].seat==0 && rows[0].item==54);
        CHECK(rows[0].name=="sample 54" && rows[0].badge=="7");
        CHECK(rows[0].description.find("island e4")!=std::string::npos);
    }
    spoken=false;CHECK(requests().empty());spoken=true;
    unloaded=true;CHECK(requests().empty());unloaded=false;
    area=24;CHECK(requests().empty());area=yyc::kRoomGame;
    reqLength=1;CHECK(requests().empty());reqLength=2;
    requested=0;CHECK(requests().empty());requested=12;
    requestItem=55;yyc::npc.x=0;npcY=0;
    const auto refreshed=requests();
    CHECK(refreshed.size()==1 && refreshed[0].item==55 && refreshed[0].badge=="12");
    CHECK(refreshed[0].description.find("island a1")!=std::string::npos);
    requestCount=0;CHECK(requests().empty());
    CHECK(debits==oldDebits && conversations==oldConversations);
    std::puts("PASS real ReadJournal requests follow spoken, loaded NPCs, changed items, islands, quantities and rooms without spending");
}
