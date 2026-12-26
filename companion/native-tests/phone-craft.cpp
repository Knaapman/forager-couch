#define main original_fixture
#include "couch_craft_test/test.cpp"
#undef main

int main() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch_craft;
    const std::vector<std::pair<int,int>> review={{0,1}};
    for(int who=1;who<=4;++who) {
        party::Clear();party::game={};party::game.online=15;
        for(int s=1;s<=4;++s) party::Bind(s,s-1);
        Ready(); Reset();
        structureType=station.kind=other.kind=110;
        exposeCatalog=true;rowSize=13;cost={0,1};
        stationOffers={17,9,83,2,4,24};
        stationOutputs={9,2,4,24};lockedItems={9,2,24};
        for(int s=1;s<=4;++s) {
            party::Scope scope(s);
            CHECK(Inspect(&p1,s==1?&station:&other,party::Lane(s)));
        }
        auto rows=VisibleRecipes();
        CHECK(rows.size()==3 && rows.front().item==17);
        for(int s=1;s<=4;++s) CHECK(rows.front().stations[s]==(s==1?100:101));
        auto& target=who==1?station:other;
        {
            party::Scope scope(who);
            auto& view=ForOwner(party::Lane(who));
            view.phoneHidden=true;
            couch_input::Pad wake{};
            wake.connected=true;wake.slot=who-1;
            wake.down=wake.pressed=XINPUT_GAMEPAD_A;
            Step(&p1,&p2,wake,party::Lane(who));
            CHECK(view.keepOnTv && !view.phoneHidden && debits==0);
        }
        CHECK(!PhoneCraft(&p1,who,17,0,review).empty());
        CHECK(!PhoneCraft(&p1,who,17,target.id,{{0,2}}).empty());
        CHECK(!PhoneCraft(&p1,who,9,target.id,review).empty());
        auto& actor=who==1?p1:p2;
        actor.x+=1000;
        CHECK(!PhoneCraft(&p1,who,17,target.id,review).empty());
        actor.x-=1000;
        menu=true;CHECK(!PhoneCraft(&p1,who,17,target.id,review).empty());menu=false;
        stationOffers.erase(stationOffers.begin());
        CHECK(!PhoneCraft(&p1,who,17,target.id,review).empty());
        stationOffers.insert(stationOffers.begin(),17);
        CHECK(debits==0);
        auto r=PhoneCraft(&p1,who,17,target.id,review);
        if(!r.empty()) std::printf("P%d: %s\n",who,r.c_str());
        CHECK(r.empty() && debits==1 && target.item==17 && target.runs==1);
        CHECK(!PhoneCraft(&p1,who,17,target.id,review).empty() && debits==1);
        auto jobs=PhoneJobs(&p1);
        CHECK(jobs.size()==1 && jobs.front().seat==who && !jobs.front().free && jobs.front().quantity==1);
        Finish(target);PollOrders(&p1);
        jobs=PhoneJobs(&p1);
        CHECK(jobs.size()==1 && jobs.front().free && jobs.front().seat==who);
        ++party::roster[who].generation;
        CHECK(PhoneJobs(&p1).empty());
        for(int s=1;s<=4;++s) {
            party::Scope scope(s);
            CHECK(Active(party::Lane(s))==(s!=who));
        }
    }
    std::puts("PASS P1-P4 single craft, merged station IDs, stale price, locked row, movement, native overlay, catalogue change and replay");
}
