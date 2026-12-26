#define COUCH_HOLD_FIXTURE
// End-to-end offline path: XInput filtering -> gamepad edges -> independent
// panels -> handoff. No hooked process, game assets, device or Steam required.
#define COUCH_MENU_INTEGRATION
#define COUCH_INPUT_SELFTEST
#include "test.cpp"
#include "couch_input.cpp"
#include <vector>
void HudOffer(int owner);
bool HudOfferSeen();

namespace coop::home {
int savedPace=-1;
void SaveSettings() {savedPace=Config().xpPace;}
}
namespace coop::couch { const char* ToolName() { return "pickaxe"; } }
namespace coop::gui {
double width=1280,height=720;
double GuiWidth(){return width;}
double GuiHeight(){return height;}
struct Row { double x,y;std::string value; double scale; int align; };
std::vector<Row> rows;
bool checkMargin=false;
void Text(double x,double y,const std::string& str,double scale,int,int align) {
    CHECK(x>=0 && y>=0 && x<=width && y<=height && scale>0);
    if(checkMargin) {
        const double half=8.*scale*home::Translate(str).size();
        CHECK(align==kAlignCenter && x-half>=0 && x+half<=85.*width/1280.);
        CHECK(y>=85.*(std::min)({width/1280.,height/720.,1.45}) && y<.91*height);
    }
    rows.push_back({x,y,str,scale,align});
}
void Fill(const Rect& r,int,double){
    CHECK(r.x1>=0 && r.y1>=0 && r.x1<=r.x2 && r.y1<=r.y2 && r.x2<=width && r.y2<=height);
    if(checkMargin) {
        CHECK(r.x2<=85.*width/1280. && r.y2<.91*height);
    }
}
bool Has(const std::string& msg,bool right=false){
    for(auto& row:rows) if(row.value==msg && ((row.x>=width*.5)==right)) return true;
    return false;
}
}
namespace {
using namespace coop;
using namespace coop::couch_items;
using namespace couch_input;
XINPUT_STATE reports[2]{}, nativeState{};
int bTaps=0, tabs=0;
WORD previousButtons=0;
DWORD WINAPI ReadReport(DWORD i,XINPUT_STATE* out) {
    if(i>1) return ERROR_DEVICE_NOT_CONNECTED;
    *out=reports[i];
    return ERROR_SUCCESS;
}
void WriteReport(int i, unsigned b,int x) {
    auto& r=reports[i];
    ++r.dwPacketNumber;
    r.Gamepad={};
    r.Gamepad.wButtons=WORD(b&~(kLT|kRT));
    r.Gamepad.bLeftTrigger=(b&kLT)?255:0;
    r.Gamepad.bRightTrigger=(b&kRT)?255:0;
    r.Gamepad.sThumbLX=SHORT(x);
}
bool sampleMenuHold=false;
bool Frame(unsigned a=0, unsigned b=0,int dx1=0,int dx2=0,int view=2){
    WriteReport(0,a,dx1);
    WriteReport(1,b,dx2);
    CHECK(GetState(0,&nativeState)==ERROR_SUCCESS);
    auto buttons=nativeState.Gamepad.wButtons;
    auto edge=buttons & ~previousButtons;
    previousButtons=buttons;
    // The test runner only models Forager's B toggle and tab edges.
    if(edge & XINPUT_GAMEPAD_B) {fake::menu=!fake::menu;++bTaps;}
    if(edge & XINPUT_GAMEPAD_RIGHT_SHOULDER) ++tabs;
    auto pad=Poll(BagOpen(2) || home::SettingsOpen() || NativeUI(fake::host),true,NativeUI(fake::host));
    if(sampleMenuHold) {
        consentClock+=100;
        PanelButtons(pad,BagOpen(1),BagOpen(2));
    }
    bool handled=home::Handle(fake::host,pad);
    if(handled) {
        if(!home::Testing() && !NativeUI(fake::host)) HostStep(fake::host);
        else ClosePersonal();
    } else {
        HostStep(fake::host);
        handled=Tick(fake::host,fake::guest,pad);
    }
    gui::rows.clear();
    home::Draw(fake::host,view);
    return handled;
}
}
int main(){
    using namespace coop;
    using namespace coop::couch_items;
    using namespace couch_input;
    exeEnd=UINTPTR_MAX;
    readPad=ReadReport;
    fake::dispatch=true;
    yyc::CInstance a,b;
    fake::host=&a;fake::guest=&b;
    fake::grid[0]={0,10};fake::grid[1]={1,8};fake::grid[2]={4,4};
    constexpr unsigned B=8192,A=4096,Y=32768,Up=1,Down=2,Left=4,Right=8,R3=128;
    Frame(); Frame();
    Frame(B,B);Frame();
    CHECK(BagOpen(1) && BagOpen(2) && !fake::menu);
    Frame(B,B);Frame();CHECK(!BagOpen(1) && !BagOpen(2));
    for(int tick=0;tick<21;++tick) Frame(0,B);
    Frame();CHECK(!BagOpen(2));
    Frame(0,B,0,32000);Frame();CHECK(!BagOpen(2));
    puts("PASS both controllers tap B for the pack without opening on sprint, release or movement");
    CHECK(!Frame(B,0,0,32000) && BagOpen(1) && !BagOpen(2) && !fake::menu);
    CHECK(!Frame(0,0,29000,-29000) && !nativeState.Gamepad.sThumbLX && Primary().x>.8);
    CHECK(Frame(0,Y) && BagOpen(1) && BagOpen(2) && !fake::menu && !bTaps);
    CHECK(gui::Has("p1 backpack") && gui::Has("p2 backpack",true));
    Frame();
    CHECK(Frame(R3,Down) && gui::Has("p1 help") && gui::Has("hold a 1.5s   revive p2") && gui::Has("p2 backpack",true));
    Frame();Frame(XINPUT_GAMEPAD_RIGHT_SHOULDER,0);Frame();
    CHECK(gui::Has("l3   tools   start in tools   gear") && gui::Has("p2 backpack",true));
    Frame(XINPUT_GAMEPAD_RIGHT_SHOULDER,0);Frame();
    CHECK(gui::Has("r3   pin for the team") && gui::Has("hold a 1s   buy land"));
    Frame(XINPUT_GAMEPAD_RIGHT_SHOULDER,0);Frame();
    CHECK(gui::Has("x   max or one   a craft") && gui::Has("up down   recipe") &&
          gui::Has("lb rb   page") && gui::Has("in book   lb rb recipes"));
    Frame(XINPUT_GAMEPAD_RIGHT_SHOULDER,0);Frame();
    CHECK(gui::Has("lb   1 / 4   rb"));
    std::puts("PASS private help pages wrap independently without navigating the other pack");
    CHECK(Frame(A,A) && home::Data().items[1]==8 && home::Data().items[0]==0);
    Frame();
    Frame(B,R3);
    CHECK(!BagOpen(1) && gui::Has("p2 help",true) && gui::Has("hold a 1.5s   revive p1",true));
    Frame();
    CHECK(Frame(0,0,32000,32000) && nativeState.Gamepad.sThumbLX==32000);
    Frame(0,B);Frame();
    CHECK(!BagOpen(2) && !bTaps);
    std::puts("PASS two raw controllers, B and Y private packs, R3 help, independent movement reports and transfers");
    home::Notify("p1 action",1); home::Notify("p2 action",2);
    home::Notify("+1 wood",2);
    Frame();
    CHECK(gui::Has("p1 action") && gui::Has("p2 action",true));
    Frame(0,0,0,0,1);
    CHECK(gui::Has("p1 action") && gui::Has("p2 action",true));
    home::Notify("ate food",1);home::Notify("ate food",2);
    Frame(0,0,0,0,1);
    CHECK(gui::Has("ate food") && gui::Has("ate food",true));
    home::Notify("p2 action",2);
    home::Notify("check backup folder",1);home::Notify("ordinary",1);
    Frame();
    CHECK(gui::Has("check backup folder") && gui::Has("p2 action",true));
    std::puts("PASS simultaneous notices and backup warning priority over pickup messages");
    Frame(Up,Up);Frame();
    Frame(kLT,kLT); Frame();
    CHECK(gui::Has("lt  mine") && gui::Has("lt  mine",true));
    Frame(kRT,kRT);
    CHECK(Neutral(nativeState.Gamepad) && home::Data().items[0]==5 && home::Data().items[1]==4);
    Frame(); Frame(kLT,0);
    CHECK(gui::Has("lt  partner") && gui::Has("lt  mine",true));
    Frame(); Frame(B,B); Frame();
    CHECK(!bTaps && !fake::menu);
    home::Data().items.erase(0);home::Data().items[1]=8;
    std::puts("PASS independent trigger filters and simultaneous splits through raw controller reports");
    Frame(Up,Up);Frame();
    Frame(64,64);Frame();
    CHECK(gui::Has("p1 tools") && gui::Has("p2 tools",true) && !SharedMenu());
    Frame(Down,Up);Frame();Frame(A,A);Frame();
    CHECK(fake::selected==1 && home::Data().tool==126 && !fake::menu);
    Frame(B,B); Frame();
    CHECK(gui::Has("p1 backpack") && gui::Has("p2 backpack",true));
    fake::selected=0; home::Data().tool=0;
    fake::requestCount=1;
    Frame(64,64);Frame();Frame(Right,Right);Frame();
    CHECK(gui::Has("p1 requests") && gui::Has("p2 requests",true));
    CHECK(gui::Has("wood") && gui::Has("wood",true));
    Frame(A,0);Frame();
    CHECK(fake::mapTile[0]==4 && fake::mapTile[1]==-1 && !fake::menu);
    fake::requested=7;
    Frame(0,A);Frame();
    CHECK(fake::mapTile[1]==-1 && fake::grid[0].amount==10);
    fake::spoken=false;
    Frame(A,A);Frame();
    CHECK(gui::Has("no nearby requests") && gui::Has("no nearby requests",true));
    fake::spoken=true; fake::requestCount=0;
    Frame(B,B);Frame();
    CHECK(gui::Has("p1 tools") && gui::Has("p2 tools",true));
    Frame(B,B);Frame();
    CHECK(gui::Has("p1 backpack") && gui::Has("p2 backpack",true));
    std::puts("PASS two request trackers, hidden quest and changed amount protection, no purchases or debits");
    std::puts("PASS two physical-format reports open private tools without borrowed controls");
    auto openFull=[&](int owner,bool both=false){
        sampleMenuHold=true;
        Frame();
        const int before=bTaps;
        for(int tick=0;tick<50;++tick){
            Frame(owner==1?Y:0,both || owner==2?Y:0);
            CHECK(MenuProgress(owner) && !MenuProgress(3-owner));
            CHECK(!fake::menu && BagOpen(owner) && !SharedMenu() && bTaps==before);
        }
        CHECK(MenuProgress(owner)==98);
        Frame(owner==1?Y:0,both || owner==2?Y:0);
        CHECK(!MenuProgress(1) && !MenuProgress(2));
        sampleMenuHold=false;
    };
    openFull(1,true);
    for(int k=0;k<8;++k) Frame(0,0);
    CHECK(fake::menu && bTaps==1 && !SharedMenu() && !BagOpen(1) && !BagOpen(2));
    Frame(B);Frame();
    CHECK(!fake::menu && !BagOpen(1) && bTaps==2);
    Frame(Right,Right);Frame();
    CHECK(couch_build::Active(1) && couch_build::Active(2) && !SharedMenu() && !fake::menu);
    CHECK(gui::Has("p1 build") && gui::Has("p2 build",true));
    auto material=[](int owner,const char* label,const char* counts,const char* shortage) {
        const auto& rows=gui::rows;
        for(size_t i=0;i+2<rows.size();++i) {
            const auto& name=rows[i]; const auto& pair=rows[i+1]; const auto& gap=rows[i+2];
            if((name.x>=gui::width*.5)!=(owner==2) || name.value!=label ||
               pair.value!=counts || gap.value!=shortage) continue;
            CHECK(name.y==pair.y && name.y==gap.y && name.align==gui::kAlignLeft &&
                  pair.align==gui::kAlignRight && gap.align==gui::kAlignRight);
            auto width=[](const gui::Row& r){return 16*r.scale*home::Translate(r.value).size();};
            CHECK(name.x+width(name)<pair.x-width(pair) && pair.x<gap.x-width(gap));
            return true;
        }
        return false;
    };
    CHECK(gui::Has("have / need") && gui::Has("short",true));
    CHECK(material(1,"stone","8 / 7","0") && material(2,"stone","8 / 7","0"));
    Frame(Down,XINPUT_GAMEPAD_RIGHT_SHOULDER); Frame();
    CHECK(material(1,"wood","10 / 4","0") && material(1,"stone","8 / 1","0"));
    CHECK(material(2,"wood","10 / 3","0") && !material(2,"stone","8 / 1","0"));
    CHECK(!tabs && couch_build::Selected(1)==2 && couch_build::Selected(2)==5);
    fake::stonePrice=9;
    Frame(Up,XINPUT_GAMEPAD_LEFT_SHOULDER); Frame();
    CHECK(material(1,"stone","8 / 9","1") && material(2,"stone","8 / 9","1"));
    CHECK(gui::Has("need materials") && gui::Has("need materials",true));
    Frame(A,A);Frame();
    CHECK(!fake::cursorCount && !fake::menu && !tabs && !fake::debits);
    auto refreshBuild=[](){for(int tick=0;tick<15;++tick) Frame();};
    fake::grid[1].amount=0;refreshBuild();
    CHECK(material(1,"stone","0 / 9","9") && material(2,"stone","0 / 9","9"));
    fake::storedStone=6;fake::stonePrice=7;refreshBuild();
    CHECK(material(1,"stone","6 / 7","1") && material(2,"stone","6 / 7","1"));
    fake::unreadableStone=true;refreshBuild();
    CHECK(material(1,"stone","? / 7","?") && material(2,"stone","? / 7","?"));
    fake::unreadableStone=false;fake::storedStone=12345678;fake::stonePrice=700000;refreshBuild();
    CHECK(material(1,"stone","12345678 / 700000","0") && gui::Has("a place"));
    fake::storedStone=0;fake::extraMaterials=true;
    fake::stonePrice=7;
    refreshBuild();
    CHECK(gui::Has("material 1/2") && gui::Has("material 1/2",true));
    for(int tick=0;tick<70;++tick) Frame();
    CHECK(gui::Has("material 2/2") && material(2,"wood","10 / 13","3"));
    CHECK(!fake::cursorCount && !fake::debits);
    fake::extraMaterials=false;fake::grid[1].amount=8;refreshBuild();
    puts("PASS building stock includes storage, zero and unknown counts, discounted costs, paged shortages and no debits");
    for (auto dim : {std::pair<int,int>{960,540},{1280,720},{1920,1080},{3840,2160},{1024,768}}) {
        gui::width=dim.first; gui::height=dim.second;
        for (int view : {1,2,3}) {
            Frame(0,0,0,0,view);
            CHECK(gui::Has("p1 build") && gui::Has("p2 build",true));
            CHECK(material(1,"stone","8 / 7","0") && material(2,"stone","8 / 7","0"));
        }
    }
    Frame(R3,R3);Frame();
    CHECK(gui::Has("r3 untrack") && gui::Has("r3 untrack",true));
    CHECK(couch_build::Progress(1)=="furnace ready" && couch_build::Progress(2)=="furnace ready");
    Frame(R3,0); Frame();
    CHECK(couch_build::Progress(1).empty() && !couch_build::Progress(2).empty());
    fake::stonePrice=11;
    for(int i=0;i<31;++i) Frame();
    CHECK(couch_build::Progress(2)=="furnace   3 stone" && !fake::debits);
    fake::stonePrice=7;
    Frame(0,R3);Frame();
    CHECK(couch_build::Progress(2).empty());
    std::puts("PASS two build goals, independent clearing, price changes and material shortages");
    Frame(B,0);Frame();
    CHECK(!BagOpen(1) && BagOpen(2) && bTaps==2);
    std::puts("PASS two build panels, material labels, live price change, blocked A and panel bounds");
    openFull(2);Frame();
    for(int k=0;k<25;++k) Frame();
    CHECK(fake::menu && SharedMenu() && tabs==1 && bTaps==3);
    Frame(0,B);Frame();Frame();
    CHECK(!fake::menu && !SharedMenu() && bTaps==4);
    std::puts("PASS P1 native full menu, no repeated B, P2 build handoff and exactly one RB edge");
    Frame(kLT|A,kLT|A);
    CHECK(BagOpen(1) && BagOpen(2) && Neutral(nativeState.Gamepad));
    sampleMenuHold=true;
    Frame();Frame(XINPUT_GAMEPAD_START,0);Frame();
    CHECK(couch_craft::BlocksFullMenu(1) && !couch_craft::BlocksFullMenu(2));
    Frame(Y,Y);
    CHECK(!MenuProgress(1) && MenuProgress(2));
    Frame();Frame(0,XINPUT_GAMEPAD_START);Frame();
    for(int tick=0;tick<55;++tick){
        Frame(Y,Y);
        CHECK(!MenuProgress(1) && !MenuProgress(2) && !SharedMenu() && !fake::menu);
    }
    Frame();Frame(B,B);Frame();
    CHECK(!couch_craft::BlocksFullMenu(1) && !couch_craft::BlocksFullMenu(2));
    CHECK(couch_craft::Active(1) && couch_craft::Active(2) && bTaps==4);
    sampleMenuHold=false;
    Frame(Down,Down);Frame();Frame(Right,Right);Frame();
    CHECK(gui::Has("a craft x2") && gui::Has("a craft x2",true));
    Frame(A,A);Frame();
    CHECK(fake::job==23 && fake::runs==2 && fake::grid[1].amount==4 && fake::grid[2].amount==2);
    CHECK(!BagOpen(1) && !BagOpen(2));
    std::puts("PASS two LT+A openers, simultaneous batch request, one queue and one material debit");
    Frame(Up,Left);Frame();
    CHECK(!home::SettingsOpen() && BagOpen(1) && BagOpen(2));
    CHECK(gui::Has("p1 backpack") && gui::Has("team skills  p2",true) && gui::Has("b close",true));
    Frame(0,B);Frame();Frame();Frame(B);Frame();
    CHECK(!home::SettingsOpen() && !BagOpen(1) && !BagOpen(2));
    CHECK(bTaps==4);
    std::puts("PASS P2 skill shortcut leaves P1 menu open and B closes only its owner");
    Frame(Up,Up);Frame();
    for(auto dim : {std::pair<int,int>{960,540},{1280,720},{1920,1080},{3840,2160},{1024,768}}){
        gui::width=dim.first; gui::height=dim.second;
        for(int view:{1,2,3}){
            Frame(0,0,0,0,view);
            CHECK(gui::Has("p1 backpack") && gui::Has("p2 backpack",true));
            Frame(R3,R3,0,0,view);
            CHECK(gui::Has("p1 help") && gui::Has("p2 help",true));
            Frame(0,0,0,0,view);
            Frame(R3,R3,0,0,view);
            Frame(0,0,0,0,view);Frame(64,64,0,0,view);
            CHECK(gui::Has("p1 tools") && gui::Has("p2 tools",true));
            fake::requestCount=1;
            Frame(Right,Right,0,0,view);
            CHECK(gui::Has("p1 requests") && gui::Has("p2 requests",true));
            Frame(B,B,0,0,view);Frame(0,0,0,0,view);Frame(B,B,0,0,view);
            fake::requestCount=0;
        }
    }
    Frame();Frame(B,B);Frame();
    CHECK(!BagOpen(1) && !BagOpen(2) && bTaps==4);
    std::puts("PASS menu text anchors and panel bounds at five sizes and all three view arrangements");
    for (int i=3;i<8;i++) fake::grid[i]={i+2,1};
    Frame(Up,Up);Frame();
    CHECK(gui::Has("1 / 8") && gui::Has("1 / 8",true));
    fake::grid[8]={10,2};Frame();
    CHECK(gui::Has("1 / 2") && gui::Has("1 / 2",true));
    Frame(XINPUT_GAMEPAD_RIGHT_SHOULDER,0);Frame();
    CHECK(gui::Has("2 / 2") && gui::Has("1 / 2",true));
    Frame(0,XINPUT_GAMEPAD_LEFT_SHOULDER);Frame();
    CHECK(gui::Has("2 / 2") && gui::Has("2 / 2",true));
    Frame(B,B);Frame();
    CHECK(!BagOpen(1) && !BagOpen(2) && tabs==1);
    std::puts("PASS independent grid paging, wrap and item counts at the eight-slot boundary");
    for (int owner : {1,2}) {
        const int before=tabs, taps=bTaps, focus=fake::focusCalls;
        Frame(Right,Right); Frame();
        CHECK(couch_build::Active(1) && couch_build::Active(2));
        Frame(owner==1?XINPUT_GAMEPAD_X:0,owner==2?XINPUT_GAMEPAD_X:0);
        Frame();
        CHECK(couch_land::Active(owner) && couch_build::Active(owner) && !fake::menu);
        Frame(owner==1?B:0,owner==2?B:0); Frame();
        CHECK(!couch_land::Active(owner) && couch_build::Active(owner) && !fake::menu);
        Frame(owner==1?XINPUT_GAMEPAD_X:0,owner==2?XINPUT_GAMEPAD_X:0); Frame();
        CHECK(couch_land::Active(owner) && !SharedMenu() && bTaps==taps && tabs==before);
        Frame(owner==1?A:0,owner==2?A:0);Frame();
        CHECK(couch_land::Active(owner) && !SharedMenu() && bTaps==taps && tabs==before);
        openFull(owner);
        for (int i=0;i<68;++i) {
            Frame();
            CHECK(!(nativeState.Gamepad.wButtons & XINPUT_GAMEPAD_A));
        }
        CHECK(fake::menu && SharedMenu()==(owner==2) && tabs==before+2 && bTaps==taps+1);
        CHECK(fake::focusCalls==focus+1);
        CHECK(!fake::cursorCount && !BagOpen(1) && !BagOpen(2));
        Frame(owner==1?B:0,owner==2?B:0); Frame(); Frame();
        CHECK(!fake::menu && !SharedMenu() && bTaps==taps+2);
    }
    std::puts("PASS private land X, B and A stay local, five-second Y requests two native RB edges and sign focus without auto-buy");
    for (int owner : {1,2}) {
        const int before=fake::cursorCount;
        Frame(Right,Right); Frame();
        Frame(owner==1?Down:0,owner==2?Down:0); Frame();
        Frame(owner==1?A:0,owner==2?A:0); Frame();
        CHECK(fake::cursorCount==before+1 && fake::byOwner(owner) && fake::byOwner(owner)->structure==2);
        CHECK(couch_build::Active(3-owner) && !SharedMenu() && !fake::menu);
        Frame(owner==1?0:B,owner==2?0:B); Frame();
        CHECK(!BagOpen(3-owner) && fake::byOwner(owner) && !fake::menu);
        if(owner==2) {
            gui::rows.clear();home::Draw(fake::host,3);
            bool lower=false;
            for(const auto& row:gui::rows) if(row.value=="p2") {
                CHECK(row.y>gui::height*.5 && row.x>gui::width*.8);
                lower=true;
            }
            CHECK(lower);
            puts("PASS horizontal split keeps the P2 vitals badge on the lower view during placement");
        }
        CHECK(Frame(0,0,32000,32000)==(owner==2));
        CHECK(nativeState.Gamepad.sThumbLX==(owner==2?32000:0));
        Frame(owner==1?B:0,owner==2?B:0); Frame();
        CHECK(!fake::hasPreview() && !fake::placing && !SharedMenu() && bTaps==8);
    }
    std::puts("PASS both private cursor owners, partner pack input, movement routing and B cancellation");
    for (int owner : {1,2}) {
        Frame(Right,Right); Frame();
        Frame(Down,XINPUT_GAMEPAD_RIGHT_SHOULDER); Frame();
        Frame(A,A); Frame();
        CHECK(fake::byOwner(1) && fake::byOwner(2) && !SharedMenu());
        CHECK(fake::byOwner(1)->structure==2 && fake::byOwner(2)->structure==5);
        CHECK(couch_place::Focus(1)!=couch_place::Focus(2));
        auto* partner=couch_place::Focus(3-owner);
        Frame(owner==1?B:0,owner==2?B:0); Frame();
        CHECK(!BagOpen(owner) && couch_place::Focus(3-owner)==partner && !fake::menu);
        Frame(owner==1?0:B,owner==2?0:B); Frame();
        CHECK(!fake::hasPreview() && !SharedMenu() && bTaps==8);
    }
    std::puts("PASS two raw pad reports start independent forge and bridge previews and cancel in either order");
    Reset();
    Frame(B);
    CHECK(fake::menu && bTaps==9 && !BagOpen(1));
    std::puts("PASS reset restores unmodified B input");
    Frame();Frame(B);Frame();Frame();
    CHECK(!fake::menu && !SharedMenu());
    for(int owner : {1,2}) {
        auto turn=[&](unsigned actor=0,unsigned partner=0) {
            return owner==1?Frame(actor,partner):Frame(partner,actor);
        };
        turn(Up,Up);turn();turn(Y);
        for(int i=0;i<15;++i) turn();
        CHECK(fake::menu && SharedMenu()==(owner==2));
        gui::checkMargin=true;
        turn();
        CHECK(gui::Has(owner==1?"p2 up":"p1 up") && gui::Has("pack"));
        CHECK(gui::Has("return")==bool(owner==2));
        turn(0,Up);turn();
        CHECK(SideOpen(3-owner) && gui::Has(owner==1?"p2 pack":"p1 pack") && gui::Has("b back"));
        const auto stock=home::Data().items;
        home::nativeOverlayHidden=true;
        turn(0,XINPUT_GAMEPAD_X);turn();
        CHECK(!SideOpen(3-owner) && home::Data().items==stock);
        turn(0,Up);turn();CHECK(!SideOpen(3-owner));
        home::nativeOverlayHidden=false;
        turn(0,Up);turn();CHECK(SideOpen(3-owner));
        for(auto dim:{std::pair<int,int>{960,540},{1280,720},{1920,1080},{3840,2160},{1024,768}}){
            gui::width=dim.first;gui::height=dim.second;
            turn();
            CHECK(gui::Has("x give") && gui::Has("rt split") && gui::Has("menu") && gui::Has(owner==1?"p1":"p2"));
        }
        gui::width=1280;gui::height=720;
        gui::checkMargin=false;
        fake::grid[0].amount=44+owner*2;
        home::Data().items[0]=1;
        turn(0,kRT);turn();
        CHECK(home::Data().items[0]==1);
        home::Data().items[0]=2;
        turn(0,XINPUT_GAMEPAD_X);turn();
        CHECK(home::Data().items[0]==2);
        turn(0,kRT);turn();
        CHECK(home::Data().items[0]==22+owner);
        turn(0,4);turn();
        CHECK(home::Data().items[0]==22+owner+(owner==1?-1:1) && gui::Has("l/r one"));
        turn(0,Right);turn();
        CHECK(home::Data().items[0]==22+owner && fake::menu);
        turn(0,Right|XINPUT_GAMEPAD_X);turn();
        CHECK(home::Data().items[0]==22+owner);
        turn(0,XINPUT_GAMEPAD_X);turn();
        CHECK(home::Data().items[0]==(owner==1?0:48) && fake::menu);
        turn(0,B);turn();
        CHECK(!SideOpen(3-owner) && fake::menu);
        turn(B);
        for(int i=0;i<10;++i) turn();
        CHECK(!fake::menu && !SharedMenu() && BagOpen(3-owner));
        turn(0,B);turn();
        CHECK(!BagOpen(3-owner));
    }
    std::puts("PASS either waiting controller can manage shares and close its side pack without affecting the native menu");
    std::puts("PASS native dialogue and rewards block hidden side pack transfers and reopening for either controller");
    std::puts("PASS one-item transfers in either side pack, conflicting transfer edges ignored");
    std::puts("PASS both owners' status, pack hints and expanded packs stay left of the native settings panel at five sizes");
    Frame(Up);Frame();Frame(Y);
    for(int i=0;i<12;++i) Frame();
    Frame(0,Up);Frame();
    CHECK(SideOpen(2));
    CHECK(Frame(B,kRT) && !fake::menu && !SideOpen(2));
    Frame(0,kRT);
    CHECK(!couch_input::previous.down);
    Frame();
    std::puts("PASS native close plus guest split button cannot leak a held attack");
    Frame(Up,Up);Frame();Frame(64,64);Frame();Frame(4,4);Frame();
    CHECK(gui::Has("p1 supplies") && gui::Has("p2 supplies",true) && !fake::menu);
    CHECK(gui::Has("no supplies in pack") && gui::Has("no supplies in pack",true));
    fake::grid[20]={84,200};Frame();
    CHECK(gui::Has("200 / 200") && gui::Has("0 / 200",true));
    Frame(XINPUT_GAMEPAD_X);Frame();
    CHECK(gui::Has("199 / 200") && gui::Has("1 / 200",true));
    fake::grid[19]={54,5};fake::hostHp=2;fake::hostEnergy=63;
    home::Data().items[54]=2;
    home::Data().hp=1;home::Data().energy=35;
    Frame(Up,Up);Frame();
    CHECK(gui::Has("3 / 5") && gui::Has("2 / 5",true));
    Frame(A,A);Frame(A,A);Frame();
    CHECK(fake::hostHp==3 && fake::hostEnergy==93);
    CHECK(fake::grid[19].amount==3 && home::Data().hp==2 && home::Data().energy==65);
    CHECK(gui::Has("2 / 3") && gui::Has("1 / 3",true) && !fake::menu);
    std::puts("PASS two pads eat their own serving on one frame and held triggers do not repeat");
    home::Data().items.erase(54);
    Frame(0,kLT);Frame();
    CHECK(gui::Has("stock changed",true) && fake::grid[19].amount==3 && home::Data().energy==65);
    std::puts("PASS a changed personal share still cancels the meal");
    home::Config().bags=0;
    fake::grid[19].amount=1;fake::hostEnergy=40;Frame();
    Frame(kLT,kLT);Frame();
    CHECK(fake::grid[19].amount==0 && fake::hostEnergy==70 && home::Data().energy==65);
    CHECK(fake::grid[20].amount==200);
    home::Config().bags=1;fake::grid[19]={54,3};home::Data().items[54]=1;Frame();
    std::puts("PASS two pads on the last shared berry pay once, heal once and leave the next row alone");
    Frame(B,B);Frame();
    CHECK(gui::Has("p1 tools") && gui::Has("p2 tools",true));
    std::puts("PASS real report format and two supply panels, live stock and independent navigation");

    fake::tree.fill(-1);
    for(int i:{0,16,32,48}) fake::tree[i]=1;
    fake::points=2;
    Frame(kRT,kRT);Frame();
    CHECK(gui::Has("team skills  p1") && gui::Has("team skills  p2",true) && !fake::menu && !SharedMenu());
    CHECK(BookmarkBag(1).skill==0 && BookmarkBag(2).skill==0);
    Frame(Right,Down);Frame();
    CHECK(BookmarkBag(1).skill==16 && BookmarkBag(2).skill==32);
    Frame(0,0,-30000,30000);Frame();
    CHECK(BookmarkBag(1).skill==0 && BookmarkBag(2).skill==48);
    Frame(B,B);Frame();
    CHECK(gui::Has("p1 tools") && gui::Has("p2 tools",true) && !fake::menu && !SharedMenu());
    puts("PASS RT in both tool panels opens private skills, two sticks and D-pads move independently and B returns");

    fake::equipment={114,-4,-4,-4,-4,-4,-4,-4,175,-4};
    constexpr unsigned equipmentPad=XINPUT_GAMEPAD_START;
    Frame(equipmentPad,equipmentPad);Frame();
    CHECK(gui::Has("p1 team gear") && gui::Has("p2 team gear",true));
    CHECK(panels[0].gear.slots==std::vector<int>({114,-1,-1,-1,-1,-1,-1,-1,175,-1}));
    CHECK(gui::Has("discovered 2/10") && gui::Has("discovered 2/10",true));
    Frame(Right,XINPUT_GAMEPAD_RIGHT_SHOULDER);Frame();
    CHECK(BookmarkBag(1).gearSlot==1 && BookmarkBag(2).gearSlot==8);
    CHECK(gui::Has("undiscovered gear") && gui::Has("item 175",true));
    const int equipped=fake::selected,guestTool=home::Data().tool;
    Frame(A,A);Frame();
    CHECK(fake::selected==equipped && home::Data().tool==guestTool && !fake::menu);
    const auto gear=BookmarkBag(2);
    CloseBag(2);
    CHECK(ResumeBag(&a,2,gear) && BookmarkBag(2).gearSlot==8);
    Frame(B,B);Frame();
    CHECK(gui::Has("p1 tools") && gui::Has("p2 tools",true));
    fake::equipment.assign(41,-4);
    fake::equipment[0]=114;
    fake::equipment[11]=175;
    fake::equipment[12]=176;
    Frame(equipmentPad,equipmentPad);Frame();
    CHECK(gui::Has("tools and weapons 1/11") && gui::Has("tools and weapons 1/11",true));
    CHECK(gui::Has("treasures 4/46") && gui::Has("lands 3/49",true));
    Frame(XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_LEFT_SHOULDER);Frame();
    CHECK(gui::Has("accessories 2/6") && gui::Has("artifacts 0/15",true));
    CHECK(BookmarkBag(1).gearSlot==11 && BookmarkBag(2).gearSlot==26);
    Frame(0,0,30000,0);Frame();
    CHECK(BookmarkBag(1).gearSlot==12 && gui::Has("item 176"));
    fake::featUnlocked[0]=1;
    fake::featProgress[0]=100;
    fake::featProgress[24]=30;
    Frame(XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_X);Frame();
    CHECK(gui::Has("p1 team feats") && gui::Has("p2 team feats",true));
    CHECK(gui::Has("first feat") && gui::Has("reward") && gui::Has("fill your pack"));
    CHECK(fake::featNameReads==2);
    Frame(0,XINPUT_GAMEPAD_RIGHT_SHOULDER);Frame();
    CHECK(BookmarkBag(1).feat==0 && BookmarkBag(2).feat==24 && fake::featNameReads==2);
    CHECK(gui::Has("????",true) && gui::Has("then discover an island",true) && !gui::Has("reward",true));
    CHECK(panels[1].feats.state.entries[24].progress==.30);
    const auto feat=BookmarkBag(2);
    CloseBag(2);
    CHECK(ResumeBag(&a,2,feat) && BookmarkBag(2).feat==24 && BookmarkBag(2).gearSlot==26);
    fake::featUnlocked[24]=1;
    for(int tick=0;tick<30;++tick) Frame();
    CHECK(gui::Has("first feat",true) && gui::Has("reward",true) && fake::featNameReads==3);
    Frame(B,B);Frame();
    CHECK(BookmarkBag(1).gearSlot==12 && BookmarkBag(2).gearSlot==26 && BookmarkBag(2).feat<0);
    Frame(B,B);Frame();
    fake::equipment.clear();
    puts("PASS both controllers browse native team gear and undiscovered slots independently without equipment changes");
    puts("PASS private feats preserve native locked names, visible requirements, progress, reward icons and menu focus");

    Frame(kRT,kRT);Frame();
    for(int clear:{0,58}) {
        for(int tick=0;tick<clear;++tick) Frame(A,A);
        if(clear) CHECK(home::decisions[0].shownAt && home::decisions[1].shownAt);
        {
            gui::ContextHints hidden(false);
            Frame(A,A);
            CHECK(!home::decisions[0].shownAt && !home::decisions[1].shownAt);
        }
        for(int tick=0;tick<70;++tick) Frame(A,A);
        CHECK(!fake::skillCalls && fake::points==2);
        CHECK(!panels[0].skills.charge && !panels[1].skills.charge);
        Frame();
    }
    puts("PASS a hidden first or penultimate skill warning cancels both holds until a fresh press");
    for(int tick=0;tick<59;++tick) Frame(A,A);
    CHECK(!fake::skillCalls && gui::Has("learn for both") && gui::Has("learn for both",true));
    Frame(A,A);
    CHECK(fake::points==1 && fake::purchases==1 && fake::skillOwner==1 && fake::tree[0]==2);
    CHECK(gui::Has("both learned") && gui::Has("both learned",true));
    for(int tick=0;tick<80;++tick) Frame(A,A);
    CHECK(fake::skillCalls==1 && !fake::menu && !SharedMenu());
    Frame();Frame(0,Down);Frame();
    fake::rejectSkill=true;
    for(int tick=0;tick<90;++tick) Frame(0,A);
    CHECK(fake::skillCalls==2 && fake::purchases==1 && fake::points==1);
    CHECK(gui::Has("hold y for full tree",true) && gui::Has("use gear > skills",true));
    fake::rejectSkill=false;
    Frame();Frame(B,B);Frame();
    CHECK(gui::Has("p1 tools") && gui::Has("p2 tools",true));
    puts("PASS simultaneous raw A holds resolve once, both see the unlock and a rejected P2 attempt shows native help");

    Frame(B,B);Frame();Frame(B,B);Frame();Frame();
    for(int owner:{1,2}) {
        auto turn=[&](unsigned actor=0,unsigned partner=0) {
            return owner==1?Frame(actor,partner):Frame(partner,actor);
        };
        turn(Up,Up);turn();turn(64,64);turn();turn(kRT,kRT);turn();
        turn(Right,Down);turn();
        CHECK(BookmarkBag(owner).skill==16 && BookmarkBag(3-owner).skill==32);
        for(int i=0;i<42;++i) turn(0,A);
        CHECK(panels[2-owner].skills.charge==42);
        turn(Y,A);
        for(int i=0;i<15;++i) turn();
        CHECK(fake::menu && SharedMenu()==(owner==2) && !BagOpen(1) && !BagOpen(2));
        turn(B);
        for(int i=0;i<12;++i) turn();
        CHECK(!fake::menu && !SharedMenu() && !BagOpen(owner) && BagOpen(3-owner));
        CHECK(BookmarkBag(3-owner).skill==32 && !panels[2-owner].skills.charge);
        CHECK(fake::purchases==1 && fake::skillCalls==2 && fake::points==1);
        turn(0,B);turn();CHECK(BookmarkBag(3-owner).tools && BookmarkBag(3-owner).skill==-1);
        turn(0,B);turn();turn(0,B);turn();
        CHECK(!BagOpen(1) && !BagOpen(2) && !fake::menu);
    }
    puts("PASS Y from either skills panel opens the full menu and restores only the other cursor without a partial hold");
    for(int owner:{1,2}) {
        home::ResetPanel();
        Reset();
        fake::menu=true;
        home::Handle(fake::host,Poll(true));
        SetSharedMenu(owner==2);
        home::Draw(fake::host,1);
        fake::menu=false;
        SetSharedMenu(false);
        for(int i=0;i<60;++i) home::Draw(fake::host,1);
        fake::area=9;
        Personal(true,false);
        gui::rows.clear();home::Draw(fake::host,1);
        CHECK(couch_input::pack.load()==couch_input::Pack::Off && SharedMenu()==(owner==2));
        CHECK(gui::rows.size()==1 && gui::Has(owner==1?"p1":"p2"));
        fake::area=yyc::kRoomGame;
        home::Draw(fake::host,1);
        CHECK(!SharedMenu());
    }
    puts("PASS native skill room remembers either opener across the fade, releases B and returns control to P1");
    home::ResetPanel();
    Reset();
    home::Config()={};
    Frame();
    constexpr auto pairButtons=couch_input::kPhoneButtons;
    Frame(0,XINPUT_GAMEPAD_BACK);Frame(0,pairButtons);Frame(0,XINPUT_GAMEPAD_BACK);Frame();
    CHECK(!home::SettingsOpen() && !fake::menu);
    Frame(0,XINPUT_GAMEPAD_START);Frame(0,pairButtons);
    CHECK(!home::SettingsOpen() && gui::Has("p2   hold for phones   3",true));
    const auto began=GetTickCount64();
    while(!home::SettingsOpen() && GetTickCount64()-began<3700) {
        Sleep(25);Frame(0,pairButtons);
    }
    CHECK(GetTickCount64()-began>=2950 && home::SettingsOpen());
    Frame(0,pairButtons);Frame(0,XINPUT_GAMEPAD_BACK);Frame();
    CHECK(home::SettingsOpen());
    Frame(0,B);Frame();
    CHECK(!home::SettingsOpen() && !BagOpen(2) && !fake::menu);
    puts("PASS Select + Start requires three seconds, tolerates either order, cancels cleanly and B returns directly");
    Frame(0,XINPUT_GAMEPAD_BACK);Frame();
    CHECK(home::SettingsOpen() && gui::Has("team xp pace",true) && gui::Has("80% more effort",true));
    auto key=[](unsigned button){Frame(0,button);Frame();};
    key(Y);
    CHECK(gui::Has("tap for pack   hold to run",true) && gui::Has("dodge",true));
    key(Y);
    key(Down);
    CHECK(home::Config().xpPace==2 && gui::Has("5/9 team xp   full rod harvest",true));
    CHECK(gui::Has("manual work   11% faster for two",true));
    key(Right);
    CHECK(home::Config().xpPace==0 && gui::Has("full team xp   solo unchanged",true));
    key(Right);
    CHECK(home::Config().xpPace==1 && gui::Has("2/3 team xp   full rod harvest",true));
    key(Right);
    CHECK(home::Config().xpPace==2 && home::Config().view==0 && home::Config().progression==1);
    for(auto dim:{std::pair<int,int>{960,540},{1024,768},{1280,720},{1920,1080},{3840,2160}}) {
        gui::width=dim.first; gui::height=dim.second;
        for(int view:{1,2,3}) {
            for(int pace:{2,1,0}) {
                home::Config().xpPace=pace;
                Frame(0,0,0,0,view);
                bool panel=false;
                int labels=0;
                const double left=view==3 ? 0 : gui::width/2;
                const double top=view==3 ? gui::height/2 : 0;
                double right=0,line=-1;
                for(const auto& item:gui::rows) {
                    if(item.value=="couch co-op") panel=true;
                    if(!panel) continue;
                    ++labels;
                    const double width=16*item.scale*home::Translate(item.value).size();
                    const double x=item.x-(item.align==gui::kAlignRight?width:item.align==gui::kAlignCenter?width/2:0);
                    CHECK(x>=left && x+width<=gui::width && item.y>=top && item.y<=gui::height);
                    CHECK(line!=item.y || x>right);
                    right=x+width;
                    line=item.y;
                }
                CHECK(labels==23);
                CHECK(gui::Has("phones") || gui::Has("phones",true));
            }
        }
    }
    key(XINPUT_GAMEPAD_DPAD_LEFT);
    CHECK(home::Config().xpPace==2);
    key(Down);key(Right);
    CHECK(home::Config().view==1 && home::Config().xpPace==2);
    key(XINPUT_GAMEPAD_DPAD_LEFT);key(Up);key(Up);
    key(XINPUT_GAMEPAD_RIGHT_SHOULDER);key(Down);
    CHECK(gui::Has("p2 level",true) && gui::Has("team xp   one skill tree",true));
    balance::ready=true;
    key(XINPUT_GAMEPAD_RIGHT_SHOULDER);key(Up);
    CHECK(gui::Has("combat preset",true) && gui::Has("original",true));
    key(Right);CHECK(home::Config().combat.rescue==18 && gui::Has("casual",true));
    key(Right);CHECK(home::Config().combat.boss==50 && gui::Has("balanced",true));
    key(Right);CHECK(home::Config().combat.normal==25 && gui::Has("challenging",true));
    key(Down);key(Right);CHECK(gui::Has("custom",true) && home::Config().combat.normal==0);
    key(Down);key(Right);CHECK(gui::Has("67%",true) && home::Config().combat.boss==50);
    key(Down);key(Right);CHECK(gui::Has("two alive",true));
    key(Down);key(Right);CHECK(gui::Has("18 sec",true));
    key(Down);key(Right);CHECK(home::Config().measure==1);
    CHECK(home::Config().xpPace==2 && home::Config().progression==1 && home::Config().view==0);
    key(Right);
    for(auto dim:{std::pair<int,int>{960,540},{1280,720},{1920,1080},{3840,2160}}) {
        gui::width=dim.first;gui::height=dim.second;
        for(int view:{1,2,3}) {
            for(int i=0;i<6;++i) {
                Frame(0,0,0,0,view);
                bool panel=false;
                double last=-1,edge=0;
                for(const auto& item:gui::rows) {
                    if(item.value=="couch co-op") panel=true;
                    if(!panel) continue;
                    const double width=16*item.scale*home::Translate(item.value).size();
                    const double x=item.x-(item.align==gui::kAlignRight?width:item.align==gui::kAlignCenter?width/2:0);
                    CHECK(x>=(view==3?0:gui::width/2) && x+width<=gui::width);
                    CHECK(last!=item.y || x>edge);
                    last=item.y;edge=x+width;
                }
                CHECK(panel);
                if(i!=5) key(Up);
            }
            for(int i=0;i<5;++i) key(Down);
        }
    }
    home::Config().combat={};
    for(int i=0;i<4;++i) key(Up);
    key(XINPUT_GAMEPAD_LEFT_SHOULDER);
    CHECK(gui::Has("p2 level",true));
    puts("PASS gamepad combat presets, manual tuning, independent pacing and 72 simulated balance layouts");
    key(XINPUT_GAMEPAD_LEFT_SHOULDER);key(XINPUT_GAMEPAD_DPAD_LEFT);key(B);
    CHECK(!home::SettingsOpen() && home::savedPace==1 && home::Config().view==0 && home::Config().progression);
    CHECK(!SharedMenu() && !fake::menu);
    puts("PASS XP pace controller navigation, save, camera and level independence, 45 simulated TV layouts");

    constexpr unsigned inspect=XINPUT_GAMEPAD_START,prevItem=XINPUT_GAMEPAD_LEFT_SHOULDER,
        nextItem=XINPUT_GAMEPAD_RIGHT_SHOULDER;
    for(int owner:{1,2}) {
        Reset();home::Config()={};
        fake::grid={};fake::grid[0]={237,2};fake::summon=yyc::Remove;
        home::Data().items={{237,1}};
        const int before=fake::debits;
        auto turn=[&](unsigned button=0){return owner==1?Frame(button):Frame(0,button);};
        turn();turn(Up);turn();turn(inspect);turn();
        CHECK(BookmarkBag(owner).item==237);
        for(int tick=0;tick<73;++tick) turn(A);
        CHECK(gui::Has(owner==1?"p1  summoning boss":"p2  summoning boss",owner==1));
        {
            gui::ContextHints hidden(false);
            turn(A);
        }
        for(int tick=0;tick<85;++tick) turn(A);
        CHECK(BagOpen(owner) && fake::debits==before && fake::grid[0].amount==2);
        turn();
        for(int tick=0;tick<75;++tick) turn(A);
        CHECK(!BagOpen(owner) && fake::debits==before+1 && fake::grid[0].amount==1);
        turn();fake::summon=nullptr;
    }
    puts("PASS suppressed boss warning on step 74 cancels either sigil until release and a fresh visible hold");
    Reset();home::Config()={};
    fake::grid={};fake::grid[0]={54,5};fake::grid[1]={55,3};fake::grid[2]={31,2};
    fake::tree[42]=2;fake::tree[45]=-1;
    home::Data().items={{54,2},{55,1},{31,1}};
    fake::hostHp=2;fake::hostEnergy=20;fake::debits=0;
    home::Data().hp=1;home::Data().energy=10;
    Frame();Frame(Up,Up);Frame();
    CHECK(gui::Has("start info") && gui::Has("start info",true));
    Frame(inspect,inspect);Frame();
    CHECK(gui::Has("p1 details") && gui::Has("p2 details",true));
    CHECK(gui::Has("use supplies for minerals") && gui::Has("use supplies for minerals",true));
    Frame(kLT,kLT);Frame();Frame(kLT,kLT);Frame();
    CHECK(!fake::menu && !fake::debits && fake::grid[2].amount==2);
    Frame(nextItem,prevItem);Frame();
    CHECK(BookmarkBag(1).item==54 && BookmarkBag(2).item==55);
    CHECK(gui::Has("lt eat one") && gui::Has("lt eat one",true));
    CHECK(gui::Has("value 2.5 C") && !gui::Has("value 2.5 C",true));
    Frame(B,prevItem);Frame();
    CHECK(gui::Has("p1 backpack") && gui::Has("p2 details",true) && BookmarkBag(2).item==54);
    CHECK(!nativeState.Gamepad.wButtons && !fake::menu && !SharedMenu());
    puts("PASS Start opens independent details, bumpers browse, B returns to grid and LT cannot eat gems");

    Frame(inspect,0);Frame();
    Frame(kLT,kLT);Frame(kLT,kLT);Frame();
    CHECK(fake::debits==2 && fake::grid[0].amount==3 && home::Data().items[54]==1);
    CHECK(fake::hostEnergy==50 && home::Data().energy==40 && !fake::menu);
    Frame(kLT|A,kLT|nextItem);Frame();
    CHECK(fake::debits==2 && home::Data().items[54]==1);
    home::Data().items[54]=2;Frame(kLT,kLT);Frame();
    CHECK(fake::debits==2 && gui::Has("stock changed") && gui::Has("stock changed",true));
    fake::grid[0]={};Frame(kLT,kLT);Frame();
    CHECK(fake::debits==2 && fake::grid[1].amount==3 && gui::Has("p1 backpack") && gui::Has("p2 backpack",true));
    puts("PASS simultaneous detail meals charge one serving per player with no held repeats, stale uses or mixed actions");

    const auto sample=ItemLines(R"({"itemDescription123":"room for a short note*and another line with more information"})",123);
    CHECK(sample.size()==3 && sample.front()=="room for a short note" && ItemLines("{}",123).empty());
    const std::string descriptions=R"({"gearDesc142":"**attack speed increased by 70%!","itemDescription142":"attack speed increased by 40%!"})";
    CHECK(ItemLines(descriptions,142,true).front()=="attack speed increased by 70%!");
    CHECK(ItemLines(descriptions,142).front()=="attack speed increased by 40%!");
    for(auto& line:sample) CHECK(!line.empty() && line.size()<=30 && line.find('*')==std::string::npos);
    Frame(inspect,inspect);Frame();
    for(auto dim:{std::pair<int,int>{960,540},{1280,720},{1920,1080},{3840,2160}}) {
        gui::width=dim.first;gui::height=dim.second;
        for(int mode:{1,2,3}) {
            Frame(0,0,0,0,mode);
            CHECK(gui::Has("p1 details") && gui::Has("p2 details",true));
        }
    }
    Frame(0,Y);for(int i=0;i<15;++i) Frame();
    CHECK(fake::menu && SharedMenu() && !BagOpen(2) && !BagOpen(1));
    Frame(0,B);for(int i=0;i<12;++i) Frame();
    CHECK(!fake::menu && !SharedMenu() && BagOpen(1) && !BagOpen(2));
    CHECK(BookmarkBag(1).item==55 && gui::Has("p1 backpack") && fake::debits==2);
    puts("PASS detail text wrapping, 12 TV views, Y full menu and partner grid recovery without stale details");

    Frame(B);Frame();
    for(int count:{1,2}) {
        Reset();home::Config().bags=0;
        home::Data().items.clear();
        fake::grid={};fake::grid[0]={54,count};fake::grid[1]={55,3};
        fake::hostHp=2;fake::hostEnergy=20;fake::debits=0;
        home::Data().hp=1;home::Data().energy=10;
        gui::width=1024;gui::height=768;
        Frame();Frame(Up,Up);Frame();Frame(inspect,inspect);Frame();
        CHECK(gui::Has("p1 details") && gui::Has("p2 details",true));
        for(int mode:{1,2,3}) {
            Frame(0,0,0,0,mode);
            for(int owner:{1,2}) {
                bool card=false;
                double line=-1,right=-1;
                for(auto& row:gui::rows) {
                    if(row.value==(owner==1?"p1 details":"p2 details")) card=true;
                    if(!card) continue;
                    const double width=16*row.value.size()*row.scale;
                    const double x=row.x-(row.align==gui::kAlignRight?width:0.);
                    CHECK(x>=(owner==1?0:512) && x+width<=(owner==1?512:1024));
                    CHECK(line!=row.y || x>right);
                    line=row.y;right=x+width;
                    if(row.value=="1 / 2") break;
                }
                CHECK(card);
            }
        }
        Frame(kLT,kLT);Frame(kLT,kLT);Frame();
        CHECK(fake::debits==count && !fake::grid[0].amount && fake::grid[1].amount==3);
        CHECK(fake::hostEnergy==50 && home::Data().energy==(count==1?10:40));
        CHECK(gui::Has("p1 backpack") && gui::Has("p2 backpack",true));
        Frame(B,B);Frame();
    }
    puts("PASS 4:3 detail bounds and shared servings protect the last berry and never spend the following row");

    Reset();home::Config()={};home::Config().bags=1;
    fake::grid={};fake::grid[0]={54,5};fake::grid[1]={88,2};
    home::Data().items={{54,2},{88,1}};
    fake::hostHp=2;fake::hostEnergy=20;fake::debits=0;
    home::Data().hp=1;home::Data().energy=10;
    Frame();Frame();
    Frame(Down|kLT,Down|kLT);Frame();
    CHECK(!fake::debits);
    Frame(Down,Down);
    CHECK(!(nativeState.Gamepad.wButtons & Down));
    for(int i=0;i<80;++i) Frame(Down,Down);
    Frame();
    CHECK(fake::debits==2 && fake::grid[0].amount==3 && home::Data().items[54]==1);
    CHECK(fake::hostEnergy==50 && home::Data().energy==40 && !fake::menu);
    Frame(Up);Frame();Frame(Down,Down);Frame();
    CHECK(fake::debits==3 && BagOpen(1) && !BagOpen(2));
    CHECK(fake::hostEnergy==50 && home::Data().energy==70);
    Frame(B);Frame();Frame(0,Up);Frame();Frame(Down,Down);Frame();
    CHECK(fake::debits==4 && !BagOpen(1) && BagOpen(2));
    CHECK(fake::hostEnergy==80 && home::Data().energy==70);
    Frame(0,B);Frame();
    Frame(0,Down);Frame();
    CHECK(fake::debits==4 && fake::grid[1].amount==2 && !home::Data().items.count(54));
    fake::menu=true;Frame();Frame(Down,Down);Frame();
    CHECK(fake::debits==4 && fake::grid[0].amount==1);
    fake::menu=false;Frame();Frame();
    Frame(0,XINPUT_GAMEPAD_BACK);Frame();Frame(0,Down);Frame();
    CHECK(home::SettingsOpen() && fake::debits==4);
    Frame(Down);Frame();
    CHECK(home::SettingsOpen() && fake::debits==5 && fake::hostEnergy==100);
    Frame(Left);Frame();
    CHECK(home::SettingsOpen() && BagOpen(1) && gui::Has("team skills  p1"));
    home::Alert(1);home::Alert(2);Frame();
    CHECK(gui::Has("p1 hit   b to return") && gui::Has("p2 hit   b to return",true));
    Frame(B);Frame();CHECK(home::SettingsOpen() && !BagOpen(1));
    puts("PASS P1 Down, Left, damage warning and B stay independent of P2 settings");
    Frame(0,B);Frame();Frame();
    CHECK(!home::SettingsOpen());
    home::Config().bags=0;
    Frame(Down,Down);Frame();
    CHECK(fake::debits==5 && fake::grid[0].amount==0 && fake::grid[1].amount==2);
    CHECK(fake::hostEnergy==100 && home::Data().energy==70);
    puts("PASS Down alone eats once per seat, respects menus and shares and cannot double-spend a final berry");

    fake::tree.fill(-1);
    for(int i:{0,16,32,48}) fake::tree[i]=1;
    fake::points=1;
    const int purchases=fake::purchases;
    Frame(Left|kLT,Left|kLT);Frame();
    CHECK(!BagOpen(1) && !BagOpen(2));
    Frame(Left,Left);
    CHECK(!(nativeState.Gamepad.wButtons & Left));
    for(int i=0;i<45;++i) Frame(Left,Left);
    CHECK(gui::Has("team skills  p1") && gui::Has("team skills  p2",true));
    CHECK(gui::Has("b close") && gui::Has("b close",true));
    CHECK(BookmarkBag(1).skill==0 && BookmarkBag(2).skill==0);
    Frame();Frame(Down,Right);Frame();
    CHECK(BookmarkBag(1).skill==32 && BookmarkBag(2).skill==16);
    CHECK(fake::purchases==purchases && fake::debits==5);
    Frame(B,0);Frame();
    CHECK(!BagOpen(1) && BagOpen(2) && !fake::menu);
    Frame(0,B);Frame();
    CHECK(!BagOpen(1) && !BagOpen(2) && !fake::menu);
    puts("PASS Left opens independent shared skill views without drifting or buying, B returns straight to play");

    for(int actor:{0,1,2}) {
        Frame(actor==1?0:Up,actor==1?Up:0);Frame();
        CHECK(BagOpen(1)==(actor!=1) && BagOpen(2)==(actor==1));
        for(auto size:{std::pair<int,int>{1024,768},{1280,720},{2560,1080}}) {
            gui::width=size.first;gui::height=size.second;
            for(int view:{1,2,3}) for(int hud:{0,1}) {
                home::Config().hud=hud;
                HudOffer(actor);
                {
                    gui::ContextHints hidden(false);
                    gui::rows.clear();home::Draw(fake::host,view);
                    CHECK(!HudOfferSeen());
                }
                gui::rows.clear();home::Draw(fake::host,view);
                CHECK(HudOfferSeen());
                int drawn=0;
                for(const auto& row:gui::rows) if(row.value=="fixture confirmation") {
                    const double radius=(8*row.value.size()+14)*row.scale;
                    if(view==3) CHECK(actor==1?row.y<gui::height*.5:row.y>gui::height*.5);
                    else CHECK(actor==1?row.x+radius<gui::width*.5:row.x-radius>gui::width*.5);
                    ++drawn;
                }
                CHECK(drawn==1);
                CancelOffer();
            }
        }
        Frame(actor==1?0:B,actor==1?B:0);Frame();
        CHECK(!BagOpen(1) && !BagOpen(2));
    }
    puts("PASS private and shared confirmations avoid either partner's panel, remain essential and cannot acknowledge hidden dialogue");
    home::ResetPanel();
    Frame();Frame(Left);Frame();CHECK(BagOpen(1));
    Frame(0,XINPUT_GAMEPAD_BACK);Frame();
    CHECK(home::SettingsOpen() && BagOpen(1));
    for(auto size:{std::pair<int,int>{960,540},{1024,768},{1280,720},{2560,1080}}) {
        gui::width=size.first;gui::height=size.second;
        for(int view:{1,2,3}) for(int hud:{0,1}) {
            home::Config().hud=hud;
            home::Decision(1,"learn industry",15,60);
            gui::rows.clear();home::Draw(fake::host,view);
            CHECK(gui::Has("p1  learn industry",true) || gui::Has("p1  learn industry"));
            double warning=-1,header=-1;
            for(const auto& row:gui::rows) {
                if(row.value=="couch co-op") header=row.y;
                if(row.value!="p1  learn industry") continue;
                warning=row.y;
                const double r=(8*row.value.size()+14)*row.scale/.89;
                CHECK(row.x-r>=(view==3?0:gui::width/2) && row.x+r<gui::width);
                const double scale=(std::min)({gui::width/1120.,gui::height/650.,1.45});
                CHECK(warning-15*scale>=(view==3?gui::height/2:64*scale));
            }
            CHECK(warning>0 && warning<header-20);
            home::CancelDecision(1);
            gui::rows.clear();home::Draw(fake::host,view);
            for(const auto& row:gui::rows) {
                CHECK(row.value!="p1  learn industry");
                if(row.value=="couch co-op") CHECK(row.y==header);
            }
        }
    }
    puts("PASS P1 decision warning clears XP and P2 settings without moving rows across four resolutions and three camera layouts");

    home::ResetPanel();Reset();home::Config()={};
    gui::width=1280;gui::height=720;
    fake::hostHp=2;home::Data().hp=1;Frame();Frame();
    home::Config().bags=1;
    fake::grid={};fake::grid[0]={54,1};fake::grid[1]={60,2};fake::grid[2]={88,2};
    home::Data().items={{54,1},{60,1},{88,1}};
    fake::hostEnergy=10;home::Data().energy=10;fake::debits=0;
    Frame();Frame(Down,Down);Frame();
    CHECK(fake::debits==2 && !fake::grid[0].amount && fake::grid[1].amount==1);
    CHECK(home::Data().items.at(60)==1 && fake::hostEnergy==40 && home::Data().energy==40);
    Frame(Down);Frame();CHECK(fake::debits==2 && fake::grid[1].amount==1);
    Frame(0,Down);Frame();
    CHECK(fake::debits==3 && !fake::grid[1].amount && fake::grid[2].amount==2);
    CHECK(home::Data().energy==70 && fake::hostEnergy==40);
    home::Config().bags=0;
    puts("PASS Down prefers berries, falls back to owned eggs and never takes the partner's last egg or a potion");


    // No View button is needed to recover from changing the co-op setting.
    home::ResetPanel();
    Reset();
    home::Config().enabled=0;
    constexpr unsigned Start=XINPUT_GAMEPAD_START, View=XINPUT_GAMEPAD_BACK;
    Frame();Frame(0,Start|View);Frame(0,Start);Frame();
    CHECK(!home::SettingsOpen() && !home::Config().enabled);
    Frame(0,Start);Frame(0,Start);Frame();
    CHECK(home::SettingsOpen() && !home::Config().enabled && gui::Has("disabled",true));
    Frame(0,Right);Frame();
    CHECK(home::Config().enabled && gui::Has("enabled",true));
    Frame(0,B);Frame();
    CHECK(!home::SettingsOpen() && home::Config().enabled);
    Frame(0,Start);Frame();
    CHECK(!home::SettingsOpen());
    puts("PASS disabled co-op can be re-enabled using Start, Right and B on the second controller");
}
#include "../phone_fixture.h"
