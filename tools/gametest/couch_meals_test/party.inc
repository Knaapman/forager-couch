// Reuse the production inventory, loadout, confirmation and meal
// code. Only GameMaker hosting, inventory and the input clock are doubles.
namespace party=coop::party;
namespace ci=coop::couch_items;
namespace home=coop::home;
namespace shares=coop::shares;
for(int seat:{2,3,4}) {
    party::Bind(seat,seat-1);
    home::Data(seat)={};
    home::Data(seat).items[54]=seat;
}
auto saved=[](int seat){return home::Data(seat).items.at(54);};
grid={};grid[0]={54,12};
bags=true;
shared=false;
dispatch=available=true;
menu=true;
nativeConsumes=false;
fallen=false;
coop::couch_items::Tick(host,guest,pad);
menu=false;
{
    using coop::belt::Select;
    const auto oldBar=toolbar;
    const int oldIndex=selected;
    toolbar={114,-4,0,118};selected=2;
    auto gear=coop::couch_tools::Read(host,true);
    auto row=Select(gear,1,118);
    CHECK(row.total==3 && row.count==3 && row.current==1);
    CHECK(row.item[0]==114 && row.item[1]==0 && row.item[2]==118);
    CHECK(row.item[3]==-1 && row.item[4]==-1);
    for(int s=2;s<=4;++s) {
        row=Select(gear,s,118);
        CHECK(row.total==1 && row.count==1 && row.current==0 && row.item[0]==118);
        CHECK(Select(gear,s,114).current==-1);
    }
    CHECK(toolbar[2]==0 && selected==2);
    toolbar=oldBar;selected=oldIndex;
    gear.bar={121,0,-1,121,126,118};gear.selected=3;
    row=Select(gear,1,0);
    CHECK(row.count==5 && row.current==2 && row.item[0]==121 && row.item[2]==121 && row.item[4]==118);
    for(int index:{-1,2,6}) {
        gear.selected=index;
        CHECK(Select(gear,1,121).current==-1);
    }
    for(int size:{6,7,13,64}) {
        gear.bar.clear();
        for(int i=0;i<size;++i) gear.bar.push_back(i);
        for(int i=0;i<size;++i) {
            gear.selected=i;
            row=Select(gear,1,-1);
            CHECK(row.count==5 && row.total==size && row.current==2);
            for(int j=0;j<5;++j) CHECK(row.item[j]==(i+size+j-2)%size);
        }
    }
    // Guest weapon tiers stay in tool order. Exercise pinned consumables separately.
    gear.bar.clear();
    for(const auto& t:coop::couch_tools::tools) if(t.tier>gear.best[t.kind].tier) gear.best[t.kind]=t;
    constexpr int best[]={303,304,305,190,196,197,195};
    for(int s=2;s<=4;++s) for(int i=0;i<7;++i) {
        row=Select(gear,s,best[i]);
        CHECK(row.count==5 && row.total==7 && row.current==2);
        for(int j=0;j<5;++j) CHECK(row.item[j]==best[(i+7+j-2)%7]);
    }
    CHECK(Select(gear,2,0).current==-1 && Select(gear,3,118).current==-1);
    CHECK(Select(gear,0,303).count==0 && Select(gear,5,303).count==0);
    for(int s=1;s<=4;++s) {
        row=Select({},s,0);
        CHECK(!row.total && !row.count && row.current==-1);
        for(int id:row.item) CHECK(id==-1);
    }
    gear.bar={54,-4,88,54,88,89,63,80,1,84,237,0};
    for(int seat:{2,3,4}){
        auto next=[&](int direction){
            return coop::belt::Next(gear,seat,303,direction,[](int){return true;});
        };
        CHECK(next(-1)==88 && next(1)==304);
        coop::belt::Choose(seat,88);
        auto beltRow=Select(gear,seat,303);
        CHECK(beltRow.total==9 && beltRow.item[beltRow.current]==88);
        CHECK(next(-1)==54 && next(1)==303);
        coop::belt::Clear(seat);
    }
    puts("PASS native toolbar indexing, wood, holes, duplicates, 64-slot wrapping and independent best-tier guest belts");
}
{
    // The D-pad and stick must follow the same four-column grid, even
    // with an incomplete bottom row. Use actual BagStep reports.
    constexpr unsigned up=XINPUT_GAMEPAD_DPAD_UP,down=XINPUT_GAMEPAD_DPAD_DOWN;
    for(int players:{2,4}) {
        if(players==2) {party::Leave(3);party::Leave(4);}
        else {party::Bind(3,2);party::Bind(4,3);}
        for(int seat=1;seat<=players;++seat) {
            party::Scope scope(seat);
            const int lane=party::Lane(seat);
            const auto report=[&](unsigned held=0,unsigned edge=0,float y=0.f) {
                couch_input::Pad input{};input.connected=true;
                input.down=held;input.pressed=edge;input.y=y;
                CHECK(ci::BagStep(host,input,1,lane));
                const auto& pack=ci::PackFor(lane);
                CHECK(pack.open && pack.view.item==100+pack.selected);
                return pack.selected;
            };
            const auto tap=[&](unsigned key) {report(key,key);return report();};
            for(int count:{7,1,4,5,8,9,13}) {
                grid={};
                for(int i=0;i<count;++i) grid[i]={100+i,1};
                for(int start=0;start<count;++start) for(int sign:{1,-1}) {
                    const unsigned button=sign>0?down:up;
                    const auto from=[&]() {
                        ci::CloseBag(lane);
                        CHECK(tap(up)==0);
                        for(int j=1;j<=start;++j) CHECK(tap(XINPUT_GAMEPAD_DPAD_RIGHT)==j);
                    };
                    const int rows=(count+3)/4;
                    const int expected=count<=4?(start+count+sign)%count:
                        (std::min)(count-1,4*((start/4+rows+sign)%rows)+start%4);
                    from();CHECK(tap(button)==expected);
                    from();CHECK(report(0,button)==expected);
                    from();CHECK(report(0,0,float(sign))==expected);
                }
                for(int i=0;i<count;++i) CHECK(grid[i].amount==1);
            }
            ci::CloseBag(lane);
            CHECK(report(up,up)==0);
            for(int i=2;i<=20;++i) CHECK(report(up)==0);
            CHECK(report(up)==12);
            for(int i=22;i<=26;++i) CHECK(report(up)==12);
            CHECK(report(up)==8);
            ci::CloseBag(lane);
        }
    }
    grid={};grid[0]={54,12};
    puts("PASS shared bag D-pad and stick agree across rows, clipped columns, pages, opener and repeat for duo and four seats");
}
auto step=[&](int seat,unsigned press=0,float rx=0.f) {
    party::Scope scope(seat);
    couch_input::Pad report{};
    report.connected=true;
    report.down=report.pressed=press;
    report.rx=rx;
    ci::BagStep(host,report,1,party::Lane(seat));
};
for(int seat:{1,2,3,4}) step(seat,XINPUT_GAMEPAD_DPAD_UP);
step(3,XINPUT_GAMEPAD_LEFT_THUMB);
{
    party::Scope scope(3);
    CHECK(ci::BookmarkBag(2).tools);
}
for(int seat:{2,4}) {
    party::Scope scope(seat);
    CHECK(ci::BagOpen(2) && !ci::BookmarkBag(2).tools);
}
step(3,XINPUT_GAMEPAD_B);
auto closePacks=[&]{
    for(int seat:{1,2,3,4}) {
        party::Scope scope(seat);
        ci::CloseBag(party::Lane(seat));
    }
};
// Deliberately retain a historical split setting and oversized counts.
// No alpha control should activate a transfer or repair dormant shares.
CHECK(bags && !shares::Split() && !shares::Any());
for(int seat:{1,2,3,4}) {
    step(seat,0,1);
    step(seat,XINPUT_GAMEPAD_X);
    step(seat,XINPUT_GAMEPAD_A);
    step(seat,couch_input::kRT);
    step(seat,couch_input::kLT);
    party::Scope scope(seat);
    const int lane=party::Lane(seat);
    CHECK(ci::BookmarkBag(lane).filter==0);
    CHECK(ci::PackFor(lane).totals.at(54)==12);
    CHECK(ci::PackFor(lane).view.second==0);
    CHECK(ci::PackFor(lane).view.host==12);
    CHECK(ci::BookmarkBag(lane).quickGear && ci::BookmarkBag(lane).gearSlot==0);
    step(seat,XINPUT_GAMEPAD_X);
    const auto gear=ci::BookmarkBag(lane);
    CHECK(gear.quickGear && gear.feat==0);
    ci::CloseBag(lane);
    CHECK(ci::ResumeBag(host,lane,gear) && ci::BookmarkBag(lane).feat==0);
    step(seat,XINPUT_GAMEPAD_B);
    CHECK(ci::BookmarkBag(lane).quickGear && ci::BookmarkBag(lane).feat<0);
    step(seat,XINPUT_GAMEPAD_B);
    CHECK(ci::BagOpen(lane) && !ci::BookmarkBag(lane).tools);
}
home::Config().pins={};
CHECK(grid[0].amount==12);
for(int seat:{2,3,4}) CHECK(saved(seat)==seat);
std::puts("PASS four private panels read one native stock and ignore legacy transfer and filter shortcuts");
std::puts("PASS LT in each backpack opens Gear, X opens Feats and B returns through Gear to the backpack");

toolbar={114,121,126,-4};selected=0;
for(int seat:{1,2,3,4}) step(seat,XINPUT_GAMEPAD_LEFT_THUMB);
step(2,XINPUT_GAMEPAD_DPAD_DOWN);
step(3,XINPUT_GAMEPAD_DPAD_UP);
step(4,XINPUT_GAMEPAD_DPAD_UP);
for(int seat:{3,4,2}) step(seat,XINPUT_GAMEPAD_A);
CHECK(selected==0 && home::Data(2).tool==121 && home::Data(3).tool==126 && home::Data(4).tool==126);
step(1,XINPUT_GAMEPAD_DPAD_DOWN);step(1,XINPUT_GAMEPAD_A);
CHECK(selected==1 && home::Data(2).tool==121 && home::Data(3).tool==126 && home::Data(4).tool==126);
toolbar[2]=129;
step(4,XINPUT_GAMEPAD_A); // A changed row must be shown before equipping it.
CHECK(home::Data(4).tool==126 && home::Data(3).tool==126);
step(4,XINPUT_GAMEPAD_DPAD_UP);step(4,XINPUT_GAMEPAD_A);
CHECK(selected==1 && home::Data(4).tool==129 && home::Data(3).tool==126);
for(int seat:{1,2,3,4}) step(seat,XINPUT_GAMEPAD_B);
toolbar[2]=126;selected=0;
std::puts("PASS shared gear allows concurrent bows, upgrades require a refreshed selection and guest equipment stays independent");

party::Leave(4);
step(1,XINPUT_GAMEPAD_X);
party::Bind(4,0);
for(int seat:{1,2,3,4}) {
    step(seat,XINPUT_GAMEPAD_LEFT_THUMB);
    step(seat,XINPUT_GAMEPAD_DPAD_LEFT);
    step(seat,0,-1);
    step(seat,XINPUT_GAMEPAD_X);
    step(seat,couch_input::kRT);
}
CHECK(grid[0].amount==12);
for(int seat:{2,3,4}) CHECK(saved(seat)==seat);
std::puts("PASS roster changes and supply shortcuts leave stock and rollback records untouched");
closePacks();

for(int seat:{2,3,4}) {
    home::Data(seat).items[54]=2147483647;
    home::Data(seat).hp=1;
    home::Data(seat).energy=20;
}
grid[0].amount=4;
tree={};hostHp=1;hostEnergy=5;
mealHp=1;mealEnergy=15;
debits=0;
CHECK(std::string(ci::HostMeal(host,54))=="ate food");
CHECK(debits==1 && hostHp==2 && grid[0].amount==3);
for(int seat:{2,3,4}) CHECK(home::Data(seat).hp==1);
shared=true;
{
    party::Scope scope(4);
    CHECK(Select(54));
    CHECK(home::Data().hp==1);
}
CHECK(home::Data(2).hp==2 && home::Data(3).hp==1 && hostHp==2 && grid[0].amount==2);
shared=false;
for(int seat:{3,4}) {
    party::Scope scope(seat);
    CHECK(std::string(ci::Meal(host))=="ate food");
}
CHECK(debits==4 && !grid[0].amount);
for(int seat:{2,3,4}) CHECK(home::Data(seat).hp==2 && saved(seat)==2147483647);
CHECK(hostHp==2 && hostEnergy==20);
std::puts("PASS P1 and P2 native owner selection and guest quick meals debit only the real inventory and heal one eater");

for(bool detail:{false,true}) for(int total:{1,2,3,4}) {
    grid[0].amount=total;
    grid[1]={55,5}; // Never eat the replacement after a stack disappears.
    debits=0;
    hostHp=1;hostEnergy=20;
    for(int seat:{2,3,4}) {home::Data(seat).hp=1;home::Data(seat).energy=20;}
    for(int seat:{1,2,3,4}) {
        step(seat,XINPUT_GAMEPAD_DPAD_UP);
        if(detail) step(seat,XINPUT_GAMEPAD_START);
        else {step(seat,XINPUT_GAMEPAD_LEFT_THUMB);step(seat,XINPUT_GAMEPAD_DPAD_LEFT);}
        step(seat);
    }
    int used=0;
    for(int seat:{3,1,4,2}) {
        step(seat,couch_input::kLT);
        const bool ate=used<total;
        used+=int(ate);
        CHECK((seat==1?hostHp:home::Data(seat).hp)==(ate?2:1));
        CHECK(debits==used && grid[0].amount==total-used && grid[1].amount==5);
    }
    closePacks();
}
std::puts("PASS four simultaneous personal food actions on both cards consume only the available portions without falling through");

grid={};grid[0]={84,1};debits=0;
for(int seat:{2,3,4}) home::Data(seat).items[84]=99;
for(int seat:{4,2,3}) {
    party::Scope scope(seat);
    CHECK(ci::ConsumeArrow(host)==(seat==4));
}
CHECK(debits==1 && !grid[0].amount);
grid[0]={63,1};debits=0;
for(int seat:{2,3,4}) {
    party::Scope scope(seat);
    home::Data().hp=0;
    CHECK(ci::TryFairy(host)==(seat==2));
    CHECK(home::Data().hp==(seat==2?1:0));
}
CHECK(debits==1 && !grid[0].amount);
std::puts("PASS the last arrow or automatic fairy can only be used by one player");

grid[0]={54,5};
{
    party::Scope scope(3);
    ci::Counts before;
    CHECK(ci::Backpack(host,before));
    grid[0].amount=3;
    ci::ReconcileSpend(host,before);
    ci::ValidateShares(host);
}
for(int seat:{2,3,4}) CHECK(saved(seat)==2147483647);
CHECK(shares::Read(1,54,3).host==3 && !shares::Held(4,54));
std::puts("PASS spending cannot revive or mutate dormant reservations even when an old profile exceeds the live stock");

for(int seat:{2,3,4}) home::Data(seat)={};
sigils::Prepare(237,3,1);
home::Data(3).items[237]=1;
home::Data(4).items[237]=1;
party::game={};
CHECK(!Select(237,0x009C6699));
CHECK(!sigils::calls && !debits);
sigils::Inspect(1);
sigils::Hold(1,75);
CHECK(!sigils::calls && party::Voting() && party::Caller()==1);
ci::CloseBag(1);
party::game={};
{
    party::Scope scope(4);
    sigils::Inspect(2);
    sigils::Hold(2,75);
    CHECK(party::Voting() && party::Caller()==4 && !sigils::calls && !debits);
}
party::VoteStep(7,15,7,false,1000);
{
    party::Scope scope(4);
    sigils::Hold(2,1,false);
    CHECK(!sigils::calls && !debits);
}
party::VoteStep(15,15,7,false,1000);
{
    party::Scope scope(4);
    sigils::Hold(2,1,false);
}
CHECK(sigils::calls==1 && debits==1 && grid[0].amount==2 && shares::Held(4,237)==0);
for(int seat:{2,3,4}) CHECK(home::Data(seat).items.at(237)==1);
std::puts("PASS P1 can request a shared sigil, P4 waits at 74 until all four players agree and gather, then spends exactly one");

for(int interruption:{0,1,2,3}){
    home::Data(3)={};home::Data(4)={};
    sigils::Prepare(237,2,1);
    party::game={};
    sigils::Inspect(1);
    sigils::Hold(1,75);
    CHECK(party::Voting() && !debits);
    // Cancel with B, expire, unplug before roster processing, or lose
    // both extra seats while P1 is still holding for all four votes.
    if(interruption==3){party::Leave(3);party::Leave(4);}
    party::VoteStep(15,interruption==2?7u:15u,14,interruption==0,interruption==1?900000:1000);
    sigils::Hold(1,80,false);
    CHECK(!party::Voting() && !debits && !sigils::calls && !ci::PackFor(1).detail.summon);
    if(interruption==3){party::Bind(3,2);party::Bind(4,3);}
    sigils::Step(1);
    sigils::Hold(1,75);
    CHECK(party::Voting() && !debits);
    party::VoteStep(15,15,14,false,1000);
    sigils::Hold(1,1,false);
    CHECK(debits==1 && sigils::calls==1 && !party::Voting());
}
std::puts("PASS cancelled, expired and disconnected votes never debit, even when four seats shrink to two during the hold");

{
    constexpr auto up=XINPUT_GAMEPAD_DPAD_UP,down=XINPUT_GAMEPAD_DPAD_DOWN;
    constexpr auto a=XINPUT_GAMEPAD_A,x=XINPUT_GAMEPAD_X,back=XINPUT_GAMEPAD_B;
    auto prepareAid=[&](int item=88,int count=2) {
        closePacks();
        party::game={};party::combat={};party::Clear();
        for(int s=1;s<=4;++s){
            party::Bind(s,s-1);
            if(s==1)continue;
            home::Data(s)={};home::Data(s).hp=1;home::Data(s).energy=20;
        }
        party::game.online=15;
        hostHp=1;hostMax=3;hostEnergy=20;hostLimit=100;namedEnergy=true;
        aidActors=true;absentSeat=0;
        grid={};grid[0]={item,count};debits=mealXp=0;mealHp=2;mealEnergy=90;
        tree={};dispatch=available=true;fallen=rejectRemoval=invalidMeal=menu=shared=false;
        home::nativeOverlayHidden=false;area=yyc::kRoomGame;changing=0;
        home::requireDecisionDraw=true;noticesFor=0;
    };
    const auto originalPins=toolbar;
    const auto originalSlot=selected;
    {
        prepareAid(88,3);
        grid[1]={237,1};
        home::Data(4).hp=1.5;
        step(4,up);step(4,XINPUT_GAMEPAD_DPAD_RIGHT);step(4,XINPUT_GAMEPAD_START);
        party::Scope scope(4);
        CHECK(ci::PackFor(2).detail.readiness=="hp 1.5/3   healing x3");
        home::Data(4).hp=3;grid[0].amount=0;
        step(4);
        CHECK(ci::PackFor(2).detail.readiness=="hp 3/3   healing x0" && !debits);
        puts("PASS boss sigil shows current reader HP and live healing potion count without changing stock");
    }
    {
        prepareAid(54,4);
        grid[1]={55,4};grid[2]={88,2};grid[3]={90,1};
        toolbar={114,121,126,-4};selected=1;
        const auto gear=coop::couch_tools::Read(host,true);
        constexpr unsigned right=XINPUT_GAMEPAD_DPAD_RIGHT,rt=couch_input::kRT;
        for(int seat=1;seat<=4;++seat) {
            step(seat,up);
            for(int i=1;i<seat;++i) step(seat,right);
            if(seat==2) step(seat,XINPUT_GAMEPAD_START);
            step(seat,rt);
            if(seat==2) step(seat,back);
        }
        CHECK(!debits && selected==1 && toolbar[3]==-4);
        CHECK(coop::belt::Favorites(1)[0]==54 && coop::belt::Favorites(2)[0]==55);
        CHECK(coop::belt::Favorites(3)[0]==88 && coop::belt::Favorites(4)[0]==0);
        CHECK(coop::belt::CustomPins());
        const std::map<int,int> empty,stock{{55,4},{88,2}};
        for(int seat:{2,3}){
            const int item=seat==2?55:88;
            CHECK(coop::belt::Next(gear,seat,114,-1,[](int){return true;})==item);
            CHECK(coop::belt::Next(gear,seat,114,-1,[](int){return false;})==126);
            CHECK(coop::belt::Select(gear,seat,114,&empty).total==3);
            CHECK(coop::belt::Select(gear,seat,114,&stock).total==4);
            CHECK(coop::belt::Select(gear,seat,114,&stock).item[3]==item);
        }
        CHECK(coop::belt::Select(gear,1,114,&stock).total==3);
        CHECK(coop::belt::Select(gear,4,114,&stock).total==3);
        step(1,right);step(1,rt); // second favorite
        step(1,XINPUT_GAMEPAD_LEFT_THUMB);step(1,XINPUT_GAMEPAD_RIGHT_THUMB);
        CHECK(ci::BookmarkBag(1).favorite==0);
        step(1,XINPUT_GAMEPAD_RIGHT_SHOULDER);
        CHECK(coop::belt::Favorites(1)[0]==55 && coop::belt::Favorites(1)[1]==54);
        auto mark=ci::BookmarkBag(1);
        CHECK(mark.favorite==1);
        ci::CloseBag(1);
        CHECK(ci::ResumeBag(host,1,mark) && ci::BookmarkBag(1).favorite==1);
        step(1,back);CHECK(ci::BookmarkBag(1).tools && ci::BookmarkBag(1).favorite<0);
        step(1,back);CHECK(ci::BagOpen(1) && !ci::BookmarkBag(1).tools);
        closePacks();
        CHECK(std::string(ci::HostMeal(host))=="ate food" && grid[1].amount==3);
        {
            party::Scope scope(2);
            coop::belt::Choose(2,55);
            CHECK(std::string(ci::BeltMeal(host,55))=="ate food" && grid[1].amount==2);
        }
        {
            party::Scope scope(3);
            CHECK(std::string(ci::Meal(host))=="ate food" && grid[2].amount==1);
            home::Data(3).energy=10;
            CHECK(std::string(ci::Meal(host))=="ate food" && grid[2].amount==1 && grid[0].amount==3);
        }
        CHECK(hostHp==3 && home::Data(2).hp==3 && home::Data(3).hp==3 && home::Data(4).hp==1);
        CHECK(debits==4 && selected==1 && toolbar[3]==-4 && grid[3].amount==1);
        grid[1].amount=0; // sold-out pins can be removed from Tools
        step(2,up);step(2,XINPUT_GAMEPAD_LEFT_THUMB);step(2,XINPUT_GAMEPAD_RIGHT_THUMB);
        step(2,rt);
        CHECK(!coop::belt::Favorites(2)[0] && coop::belt::Active(2)<0);
        CHECK(coop::belt::Favorites(1)[0]==55 && coop::belt::Favorites(3)[0]==88);
        closePacks();
        for(int s=1;s<=4;++s){
            party::Scope scope(s);
            const int lane=party::Lane(s);
            step(s,up);step(s,XINPUT_GAMEPAD_LEFT_THUMB);step(s,couch_input::kLT);
            CHECK(ci::BookmarkBag(lane).options==0);
            step(s,down);step(s,right);
            auto options=ci::BookmarkBag(lane);
            CHECK(options.options==1 && home::Config().personal[s-1].vibration==0);
            for(int other=s+1;other<=4;++other) CHECK(home::Config().personal[other-1].vibration==2);
            ci::CloseBag(lane);
            CHECK(ci::ResumeBag(host,lane,options) && ci::BookmarkBag(lane).options==1);
            if(s>1) {
                const int before=home::Data(s).cosmetic;
                step(s,up);step(s,up);step(s,right);
                CHECK(ci::BookmarkBag(lane).options==4 && home::Data(s).cosmetic==(before+1)%4);
                const auto cosmeticBookmark=ci::BookmarkBag(lane);
                ci::CloseBag(lane);
                CHECK(ci::ResumeBag(host,lane,cosmeticBookmark) && ci::BookmarkBag(lane).options==4);
                step(s,XINPUT_GAMEPAD_DPAD_LEFT);
                CHECK(home::Data(s).cosmetic==before);
            }
            step(s,back);
            CHECK(ci::BookmarkBag(lane).tools && ci::BookmarkBag(lane).options<0);
            step(s,back);CHECK(ci::BagOpen(lane) && !ci::BookmarkBag(lane).tools);
        }
        closePacks();
        home::Config().personal={};
        home::Config().pins={};
        puts("PASS independent favorites, real grid and detail buttons, priority, out-of-stock pins and a protected host toolbar");
        puts("PASS LT in Tools isolates controller options for every seat and resumes the bookmarked option");
        puts("PASS P2 through P4 can change and restore their own world decoration without moving another menu");
    }
    toolbar={114,54,88,121};selected=3;
    for(int seat:{2,3,4}) for(int meal:{54,88}){
        prepareAid(meal,1);
        party::Scope scope(seat);
        coop::belt::Choose(seat,meal);
        CHECK(ci::BeltAvailable(host,meal));
        CHECK(std::string(ci::BeltMeal(host,meal))==(meal==88?"used healing potion":"ate food"));
        CHECK(!ci::BeltAvailable(host,meal) && !grid[0].amount && debits==1);
        CHECK(hostHp==1 && hostEnergy==20);
        for(int s=2;s<=4;++s){
            CHECK(home::Data(s).hp==(seat==s?3:1));
            CHECK(home::Data(s).energy==(seat==s?100:20));
        }
        CHECK(std::string(ci::BeltMeal(host,meal))=="item unavailable" && debits==1);
        coop::belt::Clear(seat);
    }
    for(int item:{1,53,61,63,78,79,80,81,84,89,96,114,237}){
        prepareAid(item,1);
        CHECK(!ci::BeltAvailable(host,item));
        CHECK(std::string(ci::BeltMeal(host,item))=="item unavailable" && !debits && grid[0].amount==1);
    }
    for(int fault=0;fault<9;++fault){
        prepareAid(88,1);
        party::Scope scope(3);
        coop::belt::Choose(3,88);
        if(fault==0) toolbar[2]=-4;
        if(fault==1) party::game.vote.caller=1;
        if(fault==2) party::game.falls[4].left=300;
        if(fault==3) party::game.online&=~party::Bit(3);
        if(fault==4) menu=true;
        if(fault==5) shared=true;
        if(fault==6) home::Data(3).hp=3;
        if(fault==7){party::Leave(3);party::Bind(3,2);}
        if(fault==8) absentSeat=3;
        CHECK(std::string(ci::BeltMeal(host,88))!="used healing potion" && !debits && grid[0].amount==1);
        CHECK(hostHp==1 && home::Data(3).energy==20 && selected==3);
        toolbar[2]=88;
    }
    prepareAid(88,1);
    party::combat.engaged=true;
    for(int seat:{4,2,3}){
        party::Scope scope(seat);
        coop::belt::Choose(seat,88);
        CHECK((std::string(ci::BeltMeal(host,88))=="used healing potion")==(seat==4));
        coop::belt::Clear(seat);
    }
    CHECK(debits==1 && !grid[0].amount && selected==3 && toolbar[2]==88);
    CHECK(home::Data(4).hp==3 && home::Data(3).hp==1 && home::Data(2).hp==1 && hostHp==1);
    toolbar=originalPins;selected=originalSlot;
    puts("PASS pinned guest meals spend one shared serving for that seat only and refuse protected or timed supplies");
    auto button=[&](int s,unsigned edge=0,bool draw=true,int slot=-1,float y=0.f) {
        party::Scope scope(s);
        auto lane=party::Lane(s);
        couch_input::Pad report{true,slot<0?s-1:slot};
        report.pressed=report.down=edge;
        report.y=y;
        ci::BagStep(host,report,1,lane);
        if(draw) ci::DrawBag(host,false,lane);
        return ci::PackFor(lane).aid.target;
    };
    auto openPicker=[&](int s,int via=0) {
        button(s,up);
        if(via==1) button(s,XINPUT_GAMEPAD_START);
        if(via==2){button(s,XINPUT_GAMEPAD_LEFT_THUMB);button(s,XINPUT_GAMEPAD_DPAD_LEFT);}
        button(s,x);
        return button(s);
    };
    for(int from=1;from<=4;++from) for(int to=1;to<=4;++to) if(from!=to){
        prepareAid();
        int target=openPicker(from,(from+to)%3);
        CHECK(target>0 && target!=from && !debits);
        for(int i=0;target!=to && i<3;++i){
            button(from,down);
            target=button(from);
        }
        CHECK(target==to && !debits);
        button(from,a);
        CHECK(debits==1 && grid[0].amount==1 && !mealXp && noticesFor==to);
        CHECK(hostHp==(to==1?3:1) && hostEnergy==(to==1?100:20));
        for(int s=2;s<=4;++s) {
            CHECK(home::Data(s).hp==(to==s?3:1));
            CHECK(home::Data(s).energy==(to==s?100:20));
        }
    }
    puts("PASS all 12 teammate directions through the grid, details and supplies consume one Healing Potion and cap only the target");
    prepareAid(54);
    mealHp=0;mealEnergy=15;tree[45]=2;hostEnergy=100;
    CHECK(openPicker(4)==2); // skip the full host
    button(4,0,true,-1,.88f);
    CHECK(button(4)==3);
    button(4,a);
    CHECK(debits==1 && mealXp==6 && home::Data(3).energy==38 && home::Data(2).energy==20 && home::Data(4).energy==20);
    puts("PASS energy food skips a full host and Gluttony pays one shared award after stick selection");
    for(int item:{1,16,31,53,61,63,78,79,80,81,84,89,90,91,92,93,94,95,96,237}) {
        prepareAid(item);
        tree[42]=2;
        CHECK(!openPicker(3) && !debits);
    }
    puts("PASS protected meals, minerals, fairies, timed potions, ammunition and sigils have no ally shortcut");
    for(int fault=0;fault<18;++fault) {
        prepareAid();
        CHECK(openPicker(1)==2);
        switch(fault){
        case 0:party::Leave(2);party::Bind(2,1);break;
        case 1:home::Data(2).hp=3;break; // energy missing, still protect a potion
        case 2:home::Data(2).hp=0;break;
        case 3:party::game.online&=~2u;break;
        case 4:++epoch;break;
        case 5:area=18;break;
        case 6:grid[0].amount=1;break;
        case 7:grid[0]={54,1};break;
        case 8:mealHp=1;break;
        case 9:button(1,0,false);break;
        case 10:home::nativeOverlayHidden=true;break;
        case 11:party::combat.engaged=true;break;
        case 12:party::Knock(3);break;
        case 13:changing=324;break;
        case 14:party::game.vote.caller=4;break;
        case 15:fallen=true;break;
        case 16:break;
        case 17:absentSeat=2;break;
        }
        button(1,a,true,fault==16?3:0);
        CHECK(!debits && hostHp==1 && home::Data(3).hp==1 && home::Data(4).hp==1);
    }
    puts("PASS changed roster, vitals, connection, seat, avatar, focus, room, stock, effect, visibility, boss, rescue, travel and vote never redirect A");
    prepareAid();
    CHECK(openPicker(1,2)==2);
    button(1,back);
    CHECK(!debits && ci::BookmarkBag(1).supplies);
    button(1,x);
    button(1,a); // no release
    CHECK(!debits);
    button(1);
    button(1,a|x);
    CHECK(!debits);
    button(1);
    rejectRemoval=true;
    button(1,a);
    CHECK(debits==1 && grid[0].amount==2 && !mealXp && hostHp==1 && home::Data(2).hp==1);
    puts("PASS cancel returns to Supplies, chords and missing releases are inert and a refused debit cannot heal");
    prepareAid(88,1);
    CHECK(openPicker(3)==1 && openPicker(4)==1);
    button(3,a);button(4,a);
    CHECK(debits==1 && !grid[0].amount && hostHp==3 && home::Data(3).hp==1 && home::Data(4).hp==1);
    puts("PASS simultaneous attempts at the last potion cannot charge twice or use the next stack");
    prepareAid();
    CHECK(openPicker(1)==2);
    rejoinDuringDebit=2;
    button(1,a);
    CHECK(!rejoinDuringDebit && debits==1 && grid[0].amount==1);
    CHECK(home::Data(2).hp==1 && home::Data(2).energy==20 && !mealXp);
    puts("PASS a replacement seat inside the native debit cannot inherit healing or earn XP");
    prepareAid(88,1);party::Leave(3);party::Leave(4);
    CHECK(ci::GivePotion(host,1,2) && home::Data(2).hp==3 && hostHp==1 && debits==1);
    CHECK(!ci::GivePotion(host,2,1) && hostHp==1 && debits==1);
    prepareAid(88,1);party::Leave(3);party::Leave(4);
    party::combat.engaged=true;
    CHECK(!ci::GivePotion(host,2,2));
    CHECK(ci::GivePotion(host,2,1));
    CHECK(!ci::GivePotion(host,1,2) && hostHp==3 && home::Data(2).hp==1 && debits==1);
    prepareAid(88,1);party::combat.engaged=true;
    home::Data(2).hp=3;
    CHECK(!ci::GivePotion(host,4,2) && !debits);
    home::Data(2).hp=1;
    CHECK(ci::GivePotion(host,4,2) && debits==1 && home::Data(2).hp==3 && home::Data(4).hp==1);
    puts("PASS nearby aid inside and outside boss fights spends potion 88 only on the injured ally");
    aidActors=false;
    closePacks();
}
