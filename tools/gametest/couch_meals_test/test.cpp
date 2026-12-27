// Use the same simulated item table and stock as the production bag tests.
#define COUCH_MENU_INTEGRATION
#include "../couch_bag_test/test.cpp"
#include "couch_meals.cpp"
#ifdef COUCH_FOUR
#include "couch_belt.h"
#endif

namespace fake { int noticesFor=0, natives=0; bool nativeConsumes=false; }
namespace yyc { uintptr_t g_imageDelta=0x130000; }
namespace coop::home {
int Color(int) { return 0; }
bool SettingsOpen() { return false; }
void Notify(const std::string& msg,int who) { fake::notice=msg;fake::noticesFor=who; }
}
namespace coop::gui {
double GuiWidth() { return 1280; }
double GuiHeight() { return 720; }
bool blockedPrompt=false, readyPrompt=false;
void Text(double,double,const std::string& str,double,int,int) {
#ifdef COUCH_FOUR
    if(fake::menuSurvey) fake::drawnLines.push_back(SeatText(str,fake::menuSeat));
#endif
    if(str=="boss already here") blockedPrompt=true;
    if(str=="hold a to summon") readyPrompt=true;
}
void Fill(const Rect&,int,double) {}
}
namespace couch_input {
const Pad& Primary() { return fake::primary; }
unsigned FocusEpoch() {return fake::epoch;}
void GuardGuestExit() {}
void GuardHostAction() {}
void Personal(bool,bool) {}
void FullMenu() {}
void SetSharedMenu(bool active,bool) { fake::shared=active; }
bool SharedMenu() { return fake::shared; }
void BuildTab() {}
}

yyc::RValue* __cdecl Native(yyc::CInstance* self,yyc::CInstance* other,yyc::RValue* result,int argc,yyc::RValue** args) {
    CHECK(self==fake::host && self==other && argc==1 && args && *args);
    ++fake::natives;
    if(fake::nativeConsumes) yyc::Remove(self,other,result,argc,args);
    if(yyc::buffRows) yyc::buffMask|=4;
    *result=yyc::Real(1);
    return result;
}
MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID detour,LPVOID* original) {
    CHECK(target==yyc::At<void*>(0x006B9160) && detour && original);
    *original=reinterpret_cast<void*>(&Native);
    return MH_OK;
}
bool Select(double item,uint32_t caller=0x00D5ED6C) {
    fake::notice.clear();
    fake::noticesFor=0;
    auto arg=yyc::Real(item),out=yyc::Real(-1);
    yyc::RValue* args[]{&arg};
    CHECK(coop::couch_meals::Dispatch(yyc::At<void*>(caller),fake::host,fake::host,&out,1,args)==&out);
    CHECK(yyc::ToReal(arg)==item && (out.real==0 || out.real==1));
    return out.real==1;
}

constexpr bool classic=coop::shares::track;
namespace sigils {
using namespace coop::couch_items;
using namespace fake;
constexpr unsigned a=XINPUT_GAMEPAD_A;
constexpr unsigned next=XINPUT_GAMEPAD_RIGHT_SHOULDER;
constexpr int hold=75;
int calls=0,expected=0;
bool accept=true,charge=true;
unsigned clockStep=0;

// Use the actual Remove double here, inside the native call. A second
// manual debit by the card would be visible in both the stock and count.
yyc::RValue* __cdecl Use(yyc::CInstance* first,yyc::CInstance* other,yyc::RValue* out,
                          int argc,yyc::RValue** args) {
    CHECK(first==host && first==other && argc==1 && args && args[0]);
    CHECK(yyc::IsNumber(*args[0]) && yyc::ToReal(*args[0])==expected);
    CHECK(dispatch && !fallen && !bossActive && !changing && area==yyc::kRoomGame);
    ++calls;
    if(charge) yyc::Remove(first,other,out,argc,args);
    *out=yyc::Real(accept?1:0);
    return out;
}
void Prepare(int id=237,int total=3,int count=2,bool split=true) {
    Reset();
    summon=Use;
    calls=debits=changing=0;
    expected=id;
    accept=charge=dispatch=available=true;
    menu=shared=fallen=bossActive=false;
    area=yyc::kRoomGame;
    grid={};grid[0]={id,total};
    notice.clear();noticesFor=0;
    auto& p=coop::home::Data();
    p.hp=3;
    p.items.clear();
    if(count) p.items[id]=count;
    coop::home::Config().bags=split;
}
void Step(int owner,unsigned down=0,unsigned edge=0,bool connected=true) {
    couch_input::Pad pad{};
    pad.connected=connected;pad.pressed=edge;pad.down=down;
    BagStep(host,pad,++clockStep,owner);
}
void Press(int owner,unsigned button) {
    Step(owner,button,button);
    Step(owner);
}
void Inspect(int owner) {
    Press(owner,XINPUT_GAMEPAD_DPAD_UP);
    Press(owner,XINPUT_GAMEPAD_START);
    CHECK(BagOpen(owner) && PackFor(owner).detail.item==expected);
}
void Hold(int owner,int steps=hold,bool fresh=true) {
    for(int i=0;i<steps;++i) Step(owner,a,i==0 && fresh?a:0);
}
int Share() {return Amount(coop::home::Data().items,expected);}
void Test() {
    for(int id:{237,238,240,317}) for(int owner:{1,2}) {
        Prepare(id);
        Inspect(owner);
        Hold(owner,hold-1);
        CHECK(!calls && !debits && grid[0].amount==3 && Share()==2 && BagOpen(owner));
        Step(owner,a);
        CHECK(calls==1 && debits==1 && grid[0].amount==2 && !BagOpen(owner));
        CHECK(Share()==(owner==1 || !classic?2:1) && noticesFor==owner && notice=="boss summoned");
        Hold(owner,100,false);
        CHECK(calls==1 && debits==1);
    }
    std::puts("PASS four boss sigils wait for step 75 and use only one native debit");

    for(int owner:{1,2}) {
        Prepare(317,1,owner==1?1:0);
        Inspect(owner);Hold(owner);
        CHECK(Share()==(owner==1?1:0));
        if(classic){
            CHECK(!calls && !debits && grid[0].amount==1);
            CHECK(PackFor(owner).detail.message=="in partner pack");
        } else CHECK(calls==1 && debits==1 && !grid[0].amount);
        Prepare(317,1,0,false);
        Inspect(owner);Hold(owner);
        CHECK(calls==1 && debits==1 && !grid[0].amount && !Share() && !BagOpen(owner));
    }
    Prepare(240,1,1);
    Inspect(2);Hold(2);
    CHECK(calls==1 && debits==1 && !grid[0].amount && Share()==int(!classic));
    std::puts("PASS sigils respect current inventory rules and permit either owner in shared mode");

    for(int owner:{1,2}) for(int interrupted=0;interrupted<5;++interrupted) {
        Prepare();Inspect(owner);
        Hold(owner,hold-1);
        switch(interrupted) {
            case 0: Step(owner);break;
            case 1: Step(owner,a|couch_input::kLT,couch_input::kLT);break;
            case 2: Step(owner,a,0,false);break;
            case 3: ++epoch;Step(owner,a);break;
            case 4: Step(owner,a,XINPUT_GAMEPAD_X);break;
        }
        Hold(owner,hold+5,false);
        CHECK(!calls && !debits && grid[0].amount==3 && !PackFor(owner).detail.summon);
        Step(owner);
        Hold(owner,hold-1);
        CHECK(!calls && !debits);
        Step(owner,a);
        CHECK(calls==1 && debits==1);
    }
    std::puts("PASS release, mixed gestures, lost focus and disconnect cancel sigil charge until a new full hold");

    for(int owner:{1,2}) for(int axis=0;axis<5;++axis) {
        Prepare();Inspect(owner);Hold(owner,hold-1);
        couch_input::Pad report{};
        report.connected=true;report.down=a;
        if(axis==0) report.x=.75f;
        if(axis==1) report.y=-.75f;
        if(axis==2) report.rx=-.75f;
        if(axis==3) report.ry=.75f;
        if(axis==4) report.slot=3;
        BagStep(host,report,++clockStep,owner);Hold(owner,hold+5,false);
        CHECK(!calls && !debits && !PackFor(owner).detail.summon && grid[0].amount==3);
        Step(owner);Hold(owner);CHECK(calls==1 && debits==1);
    }
    std::puts("PASS sigil hold cancels on either stick or a different device for both players");

    for(int owner:{1,2}) {
        Prepare();Inspect(owner);
        namespace h=coop::home;
        h::requireDecisionDraw=true;
        h::CancelDecision(owner);
        auto draw=[&](bool card) {
            h::decisionMillis+=16;
            if(card) DrawBag(host,false,owner);
            // Simulate only the remote warning. DrawBag above must supply
            // an independent receipt for the actual summoner's own card.
            auto& warning=h::decisions[owner-1];
            if(warning.held) warning.shownAt=h::decisionMillis;
            h::BeginDecisionFrame();
        };
        draw(true);
        for(int i=1;i<hold;++i) {
            Step(owner,a,i==1?a:0);
            CHECK(PackFor(owner).detail.summon==i);
            draw(i!=hold-1);
        }
        Step(owner,a);CHECK(!calls && !debits && !PackFor(owner).detail.summon);
        draw(true);Step(owner,a);CHECK(!calls && !debits && !PackFor(owner).detail.summon);
        // A drawn warning expires after 250 ms. Holding through a stall
        // cannot finish the summon or restart it without a fresh press.
        Step(owner);draw(true);
        for(int i=1;i<hold;++i) {Step(owner,a,i==1?a:0);draw(true);}
        CHECK(PackFor(owner).detail.summon==hold-1);
        h::decisionMillis+=251;
        Step(owner,a);CHECK(!calls && !debits && !PackFor(owner).detail.summon);
        draw(true);Step(owner,a);CHECK(!calls && !debits && !PackFor(owner).detail.summon);
        Step(owner);draw(true);
        for(int i=1;i<=hold;++i) {Step(owner,a,i==1?a:0);draw(true);}
        CHECK(calls==1 && debits==1 && grid[0].amount==2);
        h::requireDecisionDraw=false;
    }
    std::puts("PASS a visible partner warning alone cannot authorize an unseen sigil card");
    std::puts("PASS a stalled sigil confirmation requires release and a new full hold");

    for(int invalid=0;invalid<7;++invalid) {
        Prepare();Inspect(2);Hold(2,hold-1);
        switch(invalid) {
            case 0: bossActive=true;break;
            case 1: changing=287;break;
            case 2: area=14;break;
            case 3: fallen=true;break;
            case 4: coop::home::Data().hp=0;break;
            case 5: dispatch=false;break;
            case 6: changing=324;break;
        }
        Step(2,a);
        CHECK(!calls && !debits && grid[0].amount==3 && Share()==2);
        if(invalid==0) CHECK(PackFor(2).detail.message=="boss already here");
        bossActive=fallen=false;changing=0;area=yyc::kRoomGame;dispatch=true;coop::home::Data().hp=3;
        Hold(2,hold+5,false);
        CHECK(!calls && !debits);
    }
    std::puts("PASS an active boss, travel, dungeon, downed player or solo transition on the last tick cancels the summon");

    for(int invalid=0;invalid<6;++invalid) {
        Prepare();Inspect(2);Hold(2,hold-1);
        switch(invalid) {
            case 0: grid[0].amount=2;break;
            case 1: grid[0].amount=0;break;
            case 2: coop::home::Data().items[237]=1;break;
            case 3: coop::home::Config().bags=false;break;
            case 4: available=false;break;
            case 5: grid[0]={238,3};coop::home::Data().items[238]=3;break;
        }
        Step(2,a);Hold(2,hold+5,false);
        if constexpr(!classic) {
            if(invalid==2 || invalid==3) {
                CHECK(calls==1 && debits==1);
                continue;
            }
        }
        CHECK(!calls && !debits);
        if(invalid==4) CHECK(!BagOpen(2));
        if(invalid==5) CHECK(grid[0].amount==3 && coop::home::Data().items.at(238)==3);
    }
    Prepare();grid[1]={238,3};coop::home::Data().items[238]=2;
    Inspect(2);Hold(2,hold-1);Step(2,next,next);Hold(2,hold+5,false);
    CHECK(!calls && !debits && PackFor(2).detail.item==238);
    std::puts("PASS changed sigil stock, unreadable inventory and browsing never spend a replacement stack");

    for(int winner:{1,2}) {
        Prepare();Inspect(1);Inspect(2);
        Hold(1,hold-1);Hold(2,hold-1);
        Step(winner,a);Step(3-winner,a);
        CHECK(calls==1 && debits==1 && grid[0].amount==2 && Share()==(winner==1 || !classic?2:1));
        CHECK(!BagOpen(winner) && BagOpen(3-winner));
        Hold(3-winner,hold+5,false);
        CHECK(calls==1 && debits==1);
    }
    std::puts("PASS simultaneous matching sigils in either order commit once and leave the other player's panel open");

    // A boss is shared even if the two summoners select different items.
    // 12 ordered pairs x 2 processing orders x 2 stack sizes x 2 bag
    // modes x 2 spawn timings. Feed both seats one update per frame.
    {
        namespace h=coop::home;
        constexpr int ids[]={237,238,240,317};
        int cases=0,duplicates=0;
        for(int p1:ids) for(int p2:ids) if(p1!=p2)
        for(int winner:{1,2}) for(int count:{1,2})
        for(bool separate:{true,false}) for(bool immediate:{true,false}) {
            const int low=(std::min)(p1,p2),high=(std::max)(p1,p2);
            Prepare(low,count,0,separate);
            grid[1]={high,count};
            h::Data().items[p2]=count;
            Inspect(1); Inspect(2);
            Press(p1==high?1:2,next);
            CHECK(PackFor(1).detail.item==p1 && PackFor(2).detail.item==p2);
            h::CancelDecision(1); h::CancelDecision(2);
            h::requireDecisionDraw=true;
            auto draw=[&] {
                h::decisionMillis+=16;
                for(int seat:{1,2}) {
                    if(BagOpen(seat)) DrawBag(host,false,seat);
                    auto& warning=h::decisions[seat-1];
                    if(warning.held) warning.shownAt=h::decisionMillis;
                }
                h::BeginDecisionFrame();
            };
            for(int frame=1;frame<=hold;++frame) {
                draw();
                for(int seat:{winner,3-winner}) {
                    expected=seat==1?p1:p2;
                    Step(seat,a,frame==1?a:0);
                    if(frame<hold) CHECK(!calls && !debits && PackFor(seat).detail.summon==frame);
                    if(immediate && calls) bossActive=true;
                }
            }
            ++cases;
            if(calls>1) { CHECK(!immediate && debits==2); ++duplicates; continue; }
            const int other=3-winner,won=winner==1?p1:p2;
            CHECK(calls==1 && debits==1 && !BagOpen(winner) && BagOpen(other));
            CHECK(grid[0].amount==count-int(won==low) && grid[1].amount==count-int(won==high));
            if(separate) CHECK(Amount(h::Data().items,p2)==count-int(classic && winner==2));
            // No second call on the held button, even after the boss is gone.
            expected=other==1?p1:p2;
            bossActive=true;draw();Step(other,a);bossActive=false;
            for(int i=0;i<hold+1;++i) {draw();Step(other,a);}
            CHECK(calls==1 && debits==1);
            // After release a completely new request is allowed.
            draw();Step(other);
            for(int i=0;i<hold;++i) {draw();Step(other,a,i?0:a);}
            CHECK(calls==2 && debits==2);
        }
        h::requireDecisionDraw=false;
        std::printf("Distinct sigils: %d cases, %d duplicate summons\n",cases,duplicates);
        CHECK(cases==192 && duplicates==0);
        std::puts("PASS different sigils compete for one boss even when spawning takes another frame");
    }
    for(int owner:{1,2}) {
        Prepare();Inspect(owner);
        for(bool active:{false,true,true,false}) {
            bossActive=active;
            Step(owner);
            coop::gui::readyPrompt=coop::gui::blockedPrompt=false;
            DrawBag(host,false,owner);
            CHECK(coop::gui::blockedPrompt==active && coop::gui::readyPrompt!=active);
            CHECK(!calls && !debits);
        }
        // A genuine refusal with unchanged stock must leave the other
        // request intact. Only a successful use consumes its confirmation.
        Inspect(3-owner);
        Hold(owner,hold-1); Hold(3-owner,hold-1);
        accept=charge=false;
        Step(owner,a);
        CHECK(calls==1 && !debits && PackFor(3-owner).detail.summon==hold-1);
        accept=charge=true;
        Step(3-owner,a);
        CHECK(calls==2 && debits==1 && BagOpen(owner) && !BagOpen(3-owner));
    }
    std::puts("PASS idle sigil prompts track boss availability and a rejected use preserves the other hold");

    for(int conflict=0;conflict<3;++conflict) {
        Prepare();Inspect(2);
        accept=conflict==1;
        charge=conflict==2;
        Hold(2);Hold(2,hold+5,false);
        CHECK(calls==1 && debits==int(charge) && grid[0].amount==3-int(charge));
        CHECK(Share()==2-int(classic && charge) && BagOpen(2)==(!accept && !charge));
        CHECK(noticesFor==2 && notice==(conflict?"check sigil stock":"cannot summon here"));
    }
    std::puts("PASS refused or inconsistent native sigil results reconcile only observed consumption and never retry on hold");
    Reset();summon=nullptr;
}
} // namespace sigils

#ifdef COUCH_FOUR
bool TravelBlockedByPanel(int);
#include "parity.inc"
#endif
int main() {
    coop::home::requireDecisionDraw=false; // No GUI in this fixture. flow.cpp tests live holds.
    using namespace fake;
    CHECK(coop::couch_meals::Install());
    yyc::CInstance first{},second{};
    host=&first;guest=&second;
    dispatch=menu=true;
    couch_input::Pad pad{};pad.connected=true;
    coop::couch_items::Tick(host,guest,pad);
    shared=true;
    auto& p=coop::home::Data();
    auto& bags=coop::home::Config().bags;
    bags=true;
    p.hp=1;p.hpMax=3;p.energy=40;p.energyMax=100;
    hostHp=2;hostEnergy=45;
    grid[0]={54,3};p.items[54]=2;
    CHECK(Select(54) && noticesFor==2 && !natives);
    CHECK(p.hp==2 && p.energy==70 && hostHp==2 && hostEnergy==45);
    CHECK(grid[0].amount==2 && p.items.at(54)==(classic?1:2) && debits==1);
    std::puts("PASS P2 eats once, P1 unchanged");

    shared=false;
    CHECK(Select(54) && natives==1);
    p.items[54]=2;
    if(classic) CHECK(!Select(54) && noticesFor==1 && natives==1);
    else CHECK(Select(54) && !noticesFor && natives==2);
    const int nativeMeals=classic?2:3;
    dispatch=false;
    CHECK(Select(54) && natives==nativeMeals && !noticesFor);
    dispatch=true;
    CHECK(p.hp==2 && p.energy==70 && debits==1);
    std::puts("PASS P1 uses native food only when available, solo unchanged");

    shared=true;
    p.hp=3;p.energy=100;
    CHECK(!Select(54) && noticesFor==2);
    p.energy=10;
    p.items[54]=0;
    if(classic) {
        CHECK(!Select(54) && notice=="in p1 backpack");
        p.items[54]=3;
        CHECK(!Select(54) && notice=="stock changed");
    } else {
        grid[0].amount=0;
        CHECK(!Select(54) && notice=="stock changed");
        grid[0].amount=2;
    }
    p.items[54]=2;
    available=false;
    CHECK(!Select(54));
    available=true;
    CHECK(!Select(54.5));
    guest=nullptr;
    CHECK(!Select(54) && notice=="meal unavailable");
    guest=&second;
    p.hp=0;
    CHECK(!Select(54) && notice=="revive p2 first");
    p.hp=3;
    fallen=true;
    CHECK(!Select(54) && notice=="meal unavailable");
    fallen=false;
    coop::couch_meals::processing=true;
    CHECK(!Select(54));
    coop::couch_meals::processing=false;
    CHECK(debits==1 && natives==nativeMeals);
    rejectRemoval=true;
    CHECK(!Select(54) && noticesFor==2);
    rejectRemoval=false;
    CHECK(debits==2 && natives==nativeMeals && p.energy==10 && grid[0].amount==2 && p.items.at(54)==2);
    std::puts("PASS invalid, full, stale, busy or refused meals never restore");

    for(int id:{61,63,89,90,91,92,93,94,95,96}) {
        grid[1]={id,1};p.items[id]=1;
        CHECK(!Select(id) && noticesFor==2 && !notice.empty());
        if(id>=89) {
            CHECK(notice==(classic?"give timed potions to p1":"timed potions need p1"));
            bags=false;
            CHECK(!Select(id) && noticesFor==2 && notice=="timed potions need p1");
            bags=true;
        }
        CHECK(p.items.at(id)==1 && grid[1].amount==1);
        p.items.erase(id);
    }
    CHECK(Select(63,0x009D81AA) && Select(54,0x009C6699) && Select(114));
    CHECK(Select(97) && Select(105) && Select(192));
    CHECK(natives==nativeMeals+6 && debits==2);
    std::puts("PASS unsupported specials blocked, automatic fairy, toolbar and gear untouched");

    bags=false;
    p.items.clear();tree[45]=2;
    CHECK(Select(54) && debits==3 && p.energy==46 && mealXp==12);
    grid[1]={1,1};
    CHECK(!Select(1) && debits==3);
    tree[42]=2;
    for(bool owner2:{false,true}) {
        shared=owner2;
        CHECK(!Select(1) && notice=="lt twice in supplies" && debits==3 && grid[1].amount==1);
        for(int id:{237,238,240,317})
            CHECK(!Select(id) && notice=="hold a in your pack" && debits==3);
    }
    std::puts("PASS full-screen Items cannot bypass mineral confirmation or the boss warning for either controller");
    CHECK(std::string(coop::couch_items::SupplyAction(host,2,1,1,0,couch_input::kLT))=="ate food");
    CHECK(debits==4 && p.energy==82 && mealXp==24);
    CHECK(natives==nativeMeals+6 && hostHp==2 && hostEnergy==45);
    std::puts("PASS shared bag, Gluttony and mineral unlock reach P2");
    grid[1]={88,2};mealHp=4;mealEnergy=230;p.hp=1;p.energy=10;
    CHECK(Select(88) && debits==5 && grid[1].amount==1 && p.hp==3 && p.energy==100);
    CHECK(!Select(88) && debits==5 && hostHp==2 && hostEnergy==45 && mealXp==24);
    std::puts("PASS one healing potion restores only P2 without food XP and full health rejects a second dose");
    {
        namespace b=coop::balance;
        namespace probe=coop::probe;
        shared=false;bags=false;
        using namespace yyc;
        buffRows=5;buffSkip=3;
        const int prev=natives;
        CHECK(Select(89) && !buffReads && !probe::watch.item);
        buffMask=0;b::hostId=42;b::meter.Step(true,true,2,{});
        CHECK(Select(91) && buffReads==8 && probe::watch.item==91 && probe::watch.row==2);
        for(int i=0;i<30;++i) probe::Step(host);
        CHECK(buffReads==9 && probe::watch.steps==30);
        buffMask=0;
        for(int i=0;i<30;++i) probe::Step(host);
        CHECK(!probe::watch.item && buffReads==10);
        buffRows=65;
        CHECK(Select(89) && !probe::watch.item && buffReads==10);
        buffRows=5;buffMask=4;
        CHECK(Select(89) && !probe::watch.item);
        buffMask=0;CHECK(Select(89) && !probe::watch.item); // a different potion became active
        buffMask=0;CHECK(Select(91) && probe::watch.item==91);
        b::End();probe::Step(host);CHECK(!probe::watch.item && natives==prev+6);
        b::hostId=42;b::meter.Step(true,true,2,{});
        buffRows=10;buffSkip=-1;
        coop::couch_buffs::Sample before{};
        before.rows=buffRows;
        constexpr int expected[]={0,1,2,3,6,4,7,5};
        for(int item=89;item<=96;++item) for(int row=0;row<10;++row) for(bool delay:{false,true}) {
            buffMask=delay?0:1<<row;
            probe::Observe(42,host,item,before);
            if(delay) {
                CHECK(probe::delayed.item==item);
                buffMask=1<<row;
                for(int k=0;k<12;++k) probe::Step(host);
            }
            if(row==expected[item-89]) CHECK(probe::watch.item==item && probe::watch.row==row);
            else CHECK(!probe::watch.item);
            CHECK(!probe::delayed.item);
        }
        b::End();probe::Step(host);CHECK(!probe::watch.item && natives==prev+6);
        puts("PASS all eight potion rows reject unrelated immediate and delayed effects, with no P2 charges");
        buffRows=0;buffSkip=-1;shared=true;bags=true;
        puts("PASS opt-in P1 potion observation, single native dispatch, empty rows, ambiguous refresh, expiry and reset");
    }
    shared=false;bags=false;
    p.items={{54,1}};grid={};grid[0]={54,1};
    const int prior=natives;
    nativeConsumes=true;
    CHECK(Select(54) && natives==prior+1 && !grid[0].amount && p.items.empty()==classic);
    nativeConsumes=false;
    for(int item:{1,16,31,34,78,79,80,81}) for(bool split:{false,true}) for(bool guestSeat:{false,true}) {
        shared=guestSeat;bags=split;invalidMeal=true;
        p.items.clear();grid[0]={item,1};
        if(guestSeat) p.items[item]=1;
        CHECK(!Select(item) && noticesFor==(guestSeat?2:1) && natives==prior+1);
    }
    invalidMeal=false;
    std::puts("PASS native P1 meals debit once and malformed rare nutrition never bypasses confirmation");
    for(int owner:{1,2}) {
        grid={};grid[0]={54,2};p.items={{54,1}};bags=true;
        const auto* msg=coop::couch_items::SupplyAction(host,owner,54,2,1,XINPUT_GAMEPAD_X);
        if(!classic) {
            CHECK(std::string(msg)=="one shared bag" && p.items.at(54)==1 && grid[0].amount==2);
            continue;
        }
        CHECK(std::string(msg)==(owner==1?"sent to p2":"sent to p1"));
        CHECK(noticesFor==3-owner && notice.find(owner==1?"p1 sent ":"p2 sent ")==0);
        CHECK(grid[0].amount==2 && (owner==1?p.items.at(54)==2:p.items.empty()));
    }
    std::puts(classic?"PASS gifts notify the receiving seat in both directions without changing stock":
        "PASS gift shortcuts never move stock or rewrite legacy records");

    for(int owner:{1,2}) for(int item:{31,79}) {
        namespace ci=coop::couch_items;
        ci::CloseBag(1);ci::CloseBag(2);
        coop::home::requireDecisionDraw=true;
        tree[42]=2;shared=false;bags=true;
        p.hp=1;hostHp=1;p.energy=20;hostEnergy=20;
        mealHp=1;mealEnergy=10;
        grid={};grid[0]={item,2};p.items={{item,1}};
        debits=0;
        auto button=[&](unsigned input,bool draw=true){
            couch_input::Pad report{};
            report.connected=true;report.pressed=report.down=input;
            ci::BagStep(host,report,1,owner);
            if(draw) ci::DrawBag(host,false,owner);
        };
        button(XINPUT_GAMEPAD_DPAD_UP);button(XINPUT_GAMEPAD_LEFT_THUMB);button(XINPUT_GAMEPAD_DPAD_LEFT);
        button(couch_input::kLT,false);button(0,false);button(couch_input::kLT);
        CHECK(!debits && grid[0].amount==2);
        button(0);
        coop::home::nativeOverlayHidden=true;button(couch_input::kLT);
        coop::home::nativeOverlayHidden=false;button(0);button(couch_input::kLT);
        CHECK(!debits && grid[0].amount==2);
        button(0);button(couch_input::kLT);
        CHECK(debits==1 && grid[0].amount==1 && (owner==1 || !classic?p.items.at(item)==1:p.items.empty()));
        ci::CloseBag(owner);
        coop::home::requireDecisionDraw=false;
    }
    std::puts("PASS rare food and mineral confirmation needs a visible prompt on the correct player's panel");
    sigils::Test();
#ifdef COUCH_FOUR
#include "party.inc"
    parity::Run();
#endif
    return 0;
}
