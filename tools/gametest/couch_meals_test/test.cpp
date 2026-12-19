// Use the same simulated item table and stock as the production bag tests.
#define COUCH_MENU_INTEGRATION
#include "../couch_bag_test/test.cpp"
#include "couch_meals.cpp"

namespace fake { int noticesFor=0, natives=0; }
namespace yyc { uintptr_t g_imageDelta=0x130000; }
namespace coop::home {
int Color(int) { return 0; }
bool SettingsOpen() { return false; }
void Notify(const std::string& msg,int who) { fake::notice=msg;fake::noticesFor=who; }
}
namespace coop::gui {
double GuiWidth() { return 1280; }
double GuiHeight() { return 720; }
void Text(double,double,const std::string&,double,int,int) {}
void Fill(const Rect&,int,double) {}
}
namespace couch_input {
const Pad& Primary() { return fake::primary; }
unsigned FocusEpoch() {return fake::epoch;}
void GuardGuestExit() {}
void Personal(bool,bool) {}
void FullMenu() {}
void SetSharedMenu(bool active,bool) { fake::shared=active; }
bool SharedMenu() { return fake::shared; }
void BuildTab() {}
}

yyc::RValue* __cdecl Native(yyc::CInstance* self,yyc::CInstance* other,yyc::RValue* result,int argc,yyc::RValue** args) {
    CHECK(self==fake::host && self==other && argc==1 && args && *args);
    ++fake::natives;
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

int main() {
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
    CHECK(grid[0].amount==2 && p.items.at(54)==1 && debits==1);
    std::puts("PASS P2 eats once, P1 unchanged");

    shared=false;
    CHECK(Select(54) && natives==1);
    p.items[54]=2;
    CHECK(!Select(54) && noticesFor==1 && natives==1);
    dispatch=false;
    CHECK(Select(54) && natives==2 && !noticesFor);
    dispatch=true;
    CHECK(p.hp==2 && p.energy==70 && debits==1);
    std::puts("PASS P1 uses native food only when available, solo unchanged");

    shared=true;
    p.hp=3;p.energy=100;
    CHECK(!Select(54) && noticesFor==2);
    p.energy=10;
    p.items[54]=0;
    CHECK(!Select(54) && notice=="in p1 backpack");
    p.items[54]=3;
    CHECK(!Select(54) && notice=="stock changed");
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
    CHECK(debits==1 && natives==2);
    rejectRemoval=true;
    CHECK(!Select(54) && noticesFor==2);
    rejectRemoval=false;
    CHECK(debits==2 && natives==2 && p.energy==10 && grid[0].amount==2 && p.items.at(54)==2);
    std::puts("PASS invalid, full, stale, busy or refused meals never restore");

    for(int id:{61,63,89,96}) {
        grid[1]={id,1};p.items[id]=1;
        CHECK(!Select(id) && noticesFor==2 && !notice.empty());
        CHECK(p.items.at(id)==1 && grid[1].amount==1);
        p.items.erase(id);
    }
    CHECK(Select(63,0x009D81AA) && Select(54,0x009C6699) && Select(114));
    CHECK(Select(97) && Select(105) && Select(192));
    CHECK(natives==8 && debits==2);
    std::puts("PASS unsupported specials blocked, automatic fairy, toolbar and gear untouched");

    bags=false;
    p.items.clear();tree[45]=2;
    CHECK(Select(54) && debits==3 && p.energy==46 && mealXp==12);
    grid[1]={1,1};
    CHECK(!Select(1) && debits==3);
    tree[42]=2;
    CHECK(Select(1) && debits==4 && p.energy==82 && mealXp==24);
    CHECK(natives==8 && hostHp==2 && hostEnergy==45);
    std::puts("PASS shared bag, Gluttony and mineral unlock reach P2");
    grid[1]={88,2};mealHp=4;mealEnergy=230;p.hp=1;p.energy=10;
    CHECK(Select(88) && debits==5 && grid[1].amount==1 && p.hp==3 && p.energy==100);
    CHECK(!Select(88) && debits==5 && hostHp==2 && hostEnergy==45 && mealXp==24);
    std::puts("PASS one healing potion restores only P2 without food XP and full health rejects a second dose");
    return 0;
}
