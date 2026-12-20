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
}
CHECK(grid[0].amount==12);
for(int seat:{2,3,4}) CHECK(saved(seat)==seat);
std::puts("PASS four private panels read one native stock and ignore legacy transfer and filter shortcuts");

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

for(bool cancel:{false,true}){
    home::Data(3)={};home::Data(4)={};
    sigils::Prepare(237,2,1);
    party::game={};
    sigils::Inspect(1);
    sigils::Hold(1,75);
    CHECK(party::Voting() && !debits);
    party::VoteStep(15,15,14,cancel,cancel?1000:900000);
    sigils::Hold(1,80,false);
    CHECK(!party::Voting() && !debits && !sigils::calls && !ci::PackFor(1).detail.summon);
    sigils::Step(1);
    sigils::Hold(1,75);
    CHECK(party::Voting() && !debits);
    party::VoteStep(15,15,14,false,1000);
    sigils::Hold(1,1,false);
    CHECK(debits==1 && sigils::calls==1 && !party::Voting());
}
std::puts("PASS a cancelled or expired vote requires a new A hold before another boss request");
