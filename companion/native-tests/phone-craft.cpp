#define main original_fixture
#include "couch_craft_test/test.cpp"
#undef main

static void LastGold() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch_craft;
    // Two distinct forges force the second consumer to check materials.
    // Repeat at the same forge to check that the winning job stays intact.
    for(int phone:{1,4}) for(bool phoneFirst:{false,true})
    for(bool stored:{false,true}) for(bool same:{false,true}) {
        party::Clear();party::game={};party::game.online=15;
        for(int s=1;s<=4;++s) party::Bind(s,s-1);
        Ready();Reset();
        structureType=station.kind=other.kind=110;
        exposeCatalog=true;rowSize=13;
        stationOffers=stationOutputs={111};
        cost={25,1};
        bag.clear();
        (stored?vault:bag)[25]=1;
        if(same) p2.x=0;
        const int pad=5-phone;
        // Reset() clears only the selected guest's panel, so drop any older
        // fixture's P3/P4 catalogue before merging the two new offers.
        for(int s=2;s<=4;++s) party::As(s,[] {Close(2);});
        for(int seat:{phone,pad}) {
            party::Scope scope(seat);
            CHECK(Inspect(&p1,seat==1 || same?&station:&other,party::Lane(seat)));
        }
        const auto offers=VisibleRecipes(&p1);
        CHECK(offers.size()==1 && offers.front().stock.at(25)==1);
        const auto& coin=offers.front();
        CHECK(coin.item==111 && coin.stations[1]==100 && coin.stations[4]==(same?100:101));
        auto submit=[&] {
            CHECK(PhoneCraft(&p1,phone,coin.item,coin.stations[phone],coin.needs).empty()==phoneFirst);
        };
        if(phoneFirst) submit();
        party::As(pad,[&] {Press(party::Lane(pad),XINPUT_GAMEPAD_A);});
        if(!phoneFirst) submit();
        CHECK(!bag.count(25) && !vault.count(25) && debits==1 && gains==0);
        const int winner=phoneFirst?phone:pad;
        CHECK(station.runs+other.runs==1 && (winner==1 || same?station:other).item==111);
        const auto jobs=PhoneJobs(&p1);
        CHECK(jobs.size()==1 && jobs.front().seat==winner && jobs.front().quantity==1);
    }
    std::puts("PASS last pack or Vault gold funds one phone or controller job in either order at one or two forges");
}

static void VaultCrafts() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch_craft;
    for(int who=1;who<=4;++who) {
        party::Clear();party::game={};party::game.online=15;
        for(int s=1;s<=4;++s) party::Bind(s,s-1);
        Ready();Reset();
        structureType=station.kind=other.kind=110;
        exposeCatalog=true;rowSize=13;
        // Coin is deliberately off the current four-row TV page. The Key
        // shares its gold, but neither item has a backpack gold stack.
        stationOffers=stationOutputs={110,84,112,17,111};
        prices={{110,{24,4,25,2}},{84,{0,1,1,1}},{112,{30,2,20,1}},
                {17,{0,1}},{111,{25,1}}};
        bag={{1,533},{0,2}};
        vault={{25,8242},{24,100},{0,4}};
        const auto initial=bag;
        for(int s=1;s<=4;++s) {
            party::Scope scope(s);
            CHECK(Inspect(&p1,s==1?&station:&other,party::Lane(s)));
        }
        stockQueries.clear();
        const auto displayed=VisibleRecipes(&p1);
        CHECK(displayed.size()==5 && displayed[4].item==111);
        CHECK(displayed[4].stock.at(25)==8242 && displayed[0].stock.at(25)==8242);
        CHECK(displayed[0].stock.at(24)==100 && displayed[1].stock.at(0)==6);
        CHECK(displayed[2].stock.at(30)==0 && displayed[2].stock.at(20)==0);
        CHECK(stockQueries.size()==6);
        for(const auto& item:stockQueries) CHECK(item.second==1);
        const auto& coin=displayed[4];
        auto& target=who==1?station:other;
        CHECK(coin.stations[who]==target.id && bag==initial);
        auto submit=[&] {return PhoneCraft(&p1,who,coin.item,target.id,coin.needs);};

        unreadableStock=25;
        CHECK(!VisibleRecipes(&p1)[4].stock.count(25) && !submit().empty());
        unreadableStock=-1;
        vault.erase(25);
        CHECK(VisibleRecipes(&p1)[4].stock.at(25)==0 && !submit().empty());
        vault[25]=8242;
        prices[111]={25,2};
        CHECK(!submit().empty());
        prices[111]={25,1};
        limit=0;CHECK(!submit().empty());limit=10;
        CHECK(!target.runs && !debits && !gains && bag==initial && vault.at(25)==8242);
        CHECK(submit().empty() && target.item==111 && target.runs==1);
        CHECK(debits==1 && gains==0 && vault.at(25)==8241 && bag==initial && spent.empty());
        CHECK(!submit().empty() && debits==1);
        // The other players still have an open catalogue. Their next frame
        // must read fresh counts, without changing the prior snapshot.
        CHECK(VisibleRecipes(&p1)[4].stock.at(25)==8241 && coin.stock.at(25)==8242);
        Finish(target);
        {
            party::Scope scope(who);
            CHECK(Inspect(&p1,&target,party::Lane(who)));
        }
        bag[25]=1;
        const auto rows=VisibleRecipes(&p1);
        CHECK(rows[0].stock.at(25)==8242 && rows[0].stock.at(24)==100);
        CHECK(PhoneCraft(&p1,who,110,target.id,rows[0].needs).empty());
        CHECK(target.item==110 && target.runs==1 && debits==3 && !gains);
        CHECK(bag==initial && vault.at(25)==8240 && vault.at(24)==96);
        CHECK(!spent.count(24) && (who==1?spent.empty():spent.at(25)==1));
    }
    std::puts("PASS P1-P4 Forge uses Vault totals off-page, rejects stale funds/costs and pays Vault-only Coin or mixed Key once");
}

static void QueuedForge() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch_craft;
    party::Clear();party::game={};party::game.online=3;
    party::Bind(1,0);party::Bind(2,1);
    Ready();Reset();
    structureType=station.kind=110;
    exposeCatalog=true;rowSize=13;
    stationOffers=stationOutputs={111};
    cost={25,1};
    bag={{25,1}};
    p2.x=0;
    CHECK(Inspect(&p1,&station,1));
    const auto offers=VisibleRecipes(&p1);
    CHECK(offers.size()==1 && offers.front().stations[1]==station.id);
    const auto& coin=offers.front();

    party::As(2,[&] {
        Busy(station,2);
        Press(2,XINPUT_GAMEPAD_A);Press(2,XINPUT_GAMEPAD_A);
        CHECK(ForOwner(2).phase==Phase::Waiting);
        Press(2,XINPUT_GAMEPAD_B);
    });
    const auto queued=PhoneJobs(&p1);
    CHECK(queued.size()==1 && queued.front().seat==2 && queued.front().queued && !debits);
    CHECK(!PhoneCraft(&p1,1,coin.item,station.id,coin.needs).empty() && !debits);
    station.runs=1;
    party::As(2,[] {Advance(2);});
    Finish(station);
    CHECK(!PhoneCraft(&p1,1,coin.item,station.id,coin.needs).empty() && !debits);
    party::As(2,[] {Advance(2);Advance(2);});
    const auto running=PhoneJobs(&p1);
    CHECK(running.size()==1 && running.front().seat==2 && !running.front().queued);
    CHECK(station.item==111 && station.runs==1 && !bag.count(25) && debits==1);
    CHECK(!PhoneCraft(&p1,1,coin.item,station.id,coin.needs).empty() && debits==1);
    std::puts("PASS a detached controller Forge queue keeps its reservation against a stale phone confirmation and pays once");
}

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
        auto rows=VisibleRecipes(&p1);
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
    LastGold();
    VaultCrafts();
    QueuedForge();
}
