// Exercise production GUI and party HUD against an in-memory draw sink.
// Does not load the game or look up a single asset from disk.
#include "yyc.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include <cmath>
#define CHECK(e) do { if(!(e)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e); std::exit(1); } } while(false)
namespace yyc {
struct CInstance {};
RValue* __cdecl Stub(CInstance*,CInstance*,RValue* r,int,RValue**){return r;}
template<> ScriptFn At<ScriptFn>(uint32_t){return Stub;}
}
#include "gui.cpp"
#include "couch_strip.h"
#include "couch_tools.h"
#include "couch_home.cpp"
#include "../phone_fixture.h"
namespace fake {
double w=1280,h=720;
std::vector<std::string> labels;
std::map<std::string,std::pair<double,double>> positions;
std::string value;
yyc::CInstance world;
bool open[5]{};
int draws[5]{},tools=0;
double meterTop=0;
struct Meter {
    int icons=0,light=-1,shade=-1;
    double fill=0,stamina=0,darkWidth=0;
    coop::gui::Rect corner{};
};
Meter meter[5]{};
bool menu=false,borrowed=false,hostPresent=true;
bool active=true;
int duoDown=0;
coop::couch::RescueMeter rescue{};
std::vector<int> equipped{114,118,121,126,120,181,182,183};
std::vector<int> toolbar{118,-4,0,121,126,120,181,182};
int selected=2;
int toolbarReads=0;
std::map<int,int> stock{{0,37}};
int backpackReads=0;
struct Icon {int id;double x,y,size;};
std::vector<Icon> icons;
int menuProgress[3]{};
bool legacyDocks=false;
struct Heart {coop::gui::Rect box;int seat;double fill;bool whole;};
std::vector<Heart> sprites;
double dockScale[5]{},dockColumns[5]{};
int ink=0;
std::vector<coop::gui::Rect> fills;
std::vector<int> colorsDrawn;
std::map<std::string,coop::gui::Rect> bars;
bool sliding=false;
int hearts=0,partial=0,dirty=0,travel=0,service=0,receipts=0;
bool Has(const std::string& str) {
    for(const auto& text:labels) if(text.find(str)!=std::string::npos) return true;
    return false;
}
coop::home::vitals::PanelArea DisplayPanel(const coop::home::vitals::PanelPlan& base,int seat) {
    if(!coop::strip::Compact()) return base.panel[seat];
    const auto& pane=coop::party::roster[seat].pane;
    return coop::home::vitals::ReadingPlan(base,{pane.x,pane.y,pane.w,pane.h}).panel[seat];
}
void Check(double x,double y){
    const auto* panel=coop::gui::PanelTransform::current;
    // Only the active dock may be clipped during its entry slide.
    CHECK(y>=-.001 && y<=h+.001);
    if(!sliding || !panel) CHECK(x>=-.001 && x<=w+.001);
    if(panel) {
        const auto& pane=coop::party::roster[panel->seat].pane;
        CHECK(y>=h*pane.y && y<=h*(pane.y+pane.h));
        if(!sliding) CHECK(x>=w*pane.x && x<=w*(pane.x+pane.w));
        if(const auto* plan=coop::home::vitals::CurrentPanels(panel->seat,w,h)){
            const auto bounds=DisplayPanel(*plan,panel->seat).box;
            CHECK(x>=bounds.x1-.01 && x<=bounds.x2+.01 && y>=bounds.y1-.01 && y<=bounds.y2+.01);
        }
    }
}
}
namespace yyc {
using namespace fake;
RValue Real(double d){RValue n{};n.real=d;return n;}
RValue String(const char* s){value=s;return {};}
std::string ToString(const RValue&){return {};}
bool IsNumber(const RValue&){return true;}
double ToReal(const RValue& r){return r.real;}
void Free(RValue*){}
bool GetVar(int id,int key,RValue* out){
    if((!menu && !coop::strip::Cards()) || !hostPresent || id!=51) return false;
    if(key==slot::hp) *out=Real(4.5);
    else if(key==0x576) *out=Real(5);
    else if(key==0x1df) *out=Real(36);
    else if(key==0x1e2) *out=Real(90);
    else if(key==0x535) out->kind=kArray;
    else if(key==coop::couch_tools::kToolbar) {++toolbarReads;*out=Real(15);}
    else if(key==coop::couch_tools::kSelected) *out=Real(selected);
    else return false;
    return true;
}
RValue ArrayElement(RValue* array,int index) {
    CHECK(array && array->kind==kArray);
    return Real(equipped.at(index));
}
bool GetBuiltinVar(CInstance*,uint32_t,RValue*){return false;}
void SetBuiltinVar(CInstance*,uint32_t,RValue*){}
double GetBuiltinReal(CInstance*,uint32_t key){return key==va::YYVar_room?kRoomGame:key==va::YYVar_id?51.:1.;}
CInstance* FindInstance(int){return &world;}
double CallReal(CInstance*,const char* fn,std::initializer_list<double> args) {
    const std::string name(fn);
    if(args.size()>0 && args.begin()[0]==15) {
        if(name=="ds_exists") return 1;
        if(name=="ds_list_size") return double(toolbar.size());
        if(name=="ds_list_find_value" && args.size()==2) return toolbar.at(size_t(args.begin()[1]));
    }
    return 0;
}
bool CallBuiltin(const char* fn,CInstance*,int argc,RValue* a,RValue* r) {
    const std::string name(fn);
    if(name=="array_length_1d") {
        CHECK(argc==1 && a[0].kind==kArray);
        *r=Real(double(equipped.size()));
    }
    else if(name=="display_get_gui_width") *r=Real(w);
    else if(name=="display_get_gui_height") *r=Real(h);
    else if(name=="draw_set_colour") ink=int(a[0].real);
    else if(name=="draw_text_transformed") {
        CHECK(argc==6 && a[3].real>0 && a[3].real==a[4].real);
        Check(a[0].real,a[1].real);
        labels.push_back(value);
        positions[value]={a[0].real,a[1].real};
        if(value.find("  learn ")!=std::string::npos || value.find("  opening menu ")!=std::string::npos) {
            CHECK(fills.size()>=3);
            // DecisionMeter draws its background then two progress bands.
            bars[value]=fills[fills.size()-3];
        }
    } else if(name=="draw_rectangle") {
        CHECK(argc==5 && a[0].real<=a[2].real && a[1].real<=a[3].real);
        Check(a[0].real,a[1].real);Check(a[2].real,a[3].real);
        fills.push_back({a[0].real,a[1].real,a[2].real,a[3].real});
        colorsDrawn.push_back(ink);
        // Find both stamina bands by their geometry, then check their
        // colours independently. A seat accent also appears on badges.
        if(!menu && !coop::gui::PanelTransform::current) {
            const auto& rect=fills.back();
            const double unit=(std::min)({w/1260.,h/620.,1.12});
            auto& m=meter[coop::party::Seat()];
            if(std::abs(rect.x2-rect.x1-136*unit)<.001 && std::abs(rect.y2-rect.y1-49*unit)<.001)
                m.corner=rect;
            if(std::abs(rect.x1-m.corner.x1-40*unit)<.001 && std::abs(rect.y2-rect.y1-3*unit)<.001) {
                if(std::abs(rect.y1-m.corner.y1-25*unit)<.001) {m.stamina=rect.x2-rect.x1;m.light=ink;}
                if(std::abs(rect.y1-m.corner.y1-28*unit)<.001) {m.darkWidth=rect.x2-rect.x1;m.shade=ink;}
            }
        }
    } else if(name=="draw_sprite_part_ext") {
        CHECK(argc==12);
        Check(a[6].real,a[7].real);
        Check(a[6].real+a[4].real*a[8].real,a[7].real+a[5].real*a[9].real);
        if(a[0].real==105) CHECK(a[8].real==a[9].real);
        if(a[0].real==1269) {
            auto& m=meter[coop::party::Seat()];
            if(a[4].real==36) ++m.icons;
            sprites.push_back({{a[6].real,a[7].real,a[6].real+a[4].real*a[8].real,
                                a[7].real+a[5].real*a[9].real},coop::party::Seat(),
                                a[1].real==0?a[4].real/36.:0.,a[4].real==36});
            if(a[1].real==0) m.fill+=a[4].real/36.;
            if(hearts==0) meterTop=a[7].real;
            if(a[4].real<36) ++partial;
            else ++hearts;
        }
    } else if(name=="sprite_get_width" || name=="sprite_get_height") *r=Real(64);
    return true;
}
}
namespace coop {void Log(const char*,...){}}
namespace coop::home {
Settings& Config(){static Settings c;return c;}
Partner& Data(int seat){static Partner p[5];CHECK(seat>=2 && seat<=4);return p[seat];}
Partner& Data(){return Data(party::Seat());}
void Dirty(int seat){fake::dirty|=party::Bit(seat);}
void Dirty(){Dirty(party::Seat());}
void SaveSettings(){}
std::string Translate(const std::string& s){return s;}
}
namespace coop::couch {
bool Active(){return fake::active;}
bool P1Down(){return party::Down(1) || (!party::Extended() && fake::duoDown==1);}
bool P2Down(){return party::Extended()?party::Down(party::Seat()):fake::duoDown==2;}
bool NativeDeathActive(){return false;}
const char* ToolName(){return "pickaxe";}
RescueMeter RescueState(){return fake::rescue;}
}
namespace coop::couch_items {
bool Backpack(yyc::CInstance* first,std::map<int,int>& counts) {
    CHECK(first==&fake::world);
    ++fake::backpackReads;
    counts=fake::stock;
    return true;
}
bool BagOpen(int n){return fake::open[party::Owner(n)];}
void DrawBag(yyc::CInstance*,bool bottom,int lane) {
    const int seat=party::Owner(lane);
    if(fake::legacyDocks) {
        const auto* map=gui::PanelTransform::current;
        CHECK(fake::open[seat] && bool(map)==home::Config().personal[seat-1].compact);
        if(map) {
            const double x=seat==1?24.:544.;
            const auto card=map->Map({x,123,x+432,537});
            CHECK(!bottom && map->seat==seat && map->columns==map->scale);
            CHECK(card.x1>0 && card.y1>0 && card.x2<fake::w && card.y2<fake::h);
            CHECK(seat==1?card.x2<fake::w*.5:card.x1>fake::w*.5);
            fake::dockScale[seat]=map->scale;
        }
        ++fake::draws[seat];
        return;
    }
    CHECK(fake::open[seat] && !bottom && gui::PanelTransform::current->seat==seat);
    CHECK(gui::GuiWidth()==1000 && gui::GuiHeight()==660);
    const double x=seat==1?24.:544.;
    gui::PersonalPanel({x,123,x+432,537},1.);
    gui::SpritePart(105,0,0,0,36,36,x+14,171,1,1);
    const auto& map=*gui::PanelTransform::current;
    fake::dockScale[seat]=map.scale;fake::dockColumns[seat]=map.columns;
    CHECK(map.columns>=map.scale && map.columns<=map.scale*(strip::Compact()?1.52:1.221)+.000001);
    if(const auto* plan=home::vitals::CurrentPanels(seat,fake::w,fake::h)) {
        const auto expected=fake::DisplayPanel(*plan,seat);
        const double ratio=home::Config().personal[seat-1].compact?.8:1.;
        CHECK(std::abs(map.scale-expected.scale*ratio)<.000001 && std::abs(map.columns-expected.columns*ratio)<.000001);
        const auto actual=map.Map({x,123,x+432,537});
        CHECK(std::abs(actual.x1+actual.x2-expected.box.x1-expected.box.x2)<.001);
        CHECK(std::abs(actual.y1+actual.y2-expected.box.y1-expected.box.y2)<.001);
        CHECK(map.scale>=plan->panel[seat].scale*ratio-.001 && map.columns>=plan->panel[seat].columns*ratio-.001);
    }
    // The fallback fixtures use equal splits. In a weighted 3+1 split,
    // two browsing companions must leave the field open for the third.
    if(!strip::Compact() && fake::w==1280 && fake::h==720) CHECK(map.columns>.67);
    const auto& c=home::Config();
    const int tint=home::Color(lane==2?c.color2:c.color1);
    CHECK(tint==home::Color(party::ColorIndex(seat,c.color1,c.color2)));
    gui::Text(x+27,142,lane==1?"p1 pack":"p2 pack",1.,tint);
    ++fake::draws[seat];
}
std::string Label(yyc::CInstance*,int id){return id==0?"wood":"item "+std::to_string(id);}
void DrawIcon(yyc::CInstance*,int id,double x,double y,double size){
    ++fake::tools;
    fake::icons.push_back({id,x,y,size});
}
void CloseBag(int){}
void CancelOffer(){}
bool BorrowedMenu(){return false;}
bool NativeUI(yyc::CInstance*){return fake::menu;}
bool SideOpen(int){return false;}
bool FullScreenMenu(yyc::CInstance*){return false;}
void DrawSide(yyc::CInstance*,double,int){}
int TravelProgress(){return fake::travel;}
std::string Confirmation(){
    if(fake::travel && party::Seat()==fake::service) {
        ++fake::receipts;return "p1  hold a   shrine";
    }
    return {};
}
std::string Prompt(){return {};}
}
namespace coop::couch_place {bool Active(int){return false;}void Draw(int,bool){}}
namespace coop::couch_craft {std::string Progress(int,unsigned){return {};}}
namespace coop::couch_build {std::string Progress(int,unsigned){return {};}}
namespace couch_input {
unsigned focus=0;
unsigned FocusEpoch(){return focus;}
Pad connected{true};
const Pad& Primary(){return connected;}
const Pad& Extra(int){return connected;}
bool SharedMenu(){return fake::borrowed;}
int MenuProgress(int seat){CHECK(seat>=1 && seat<=2);return fake::menuProgress[seat];}
void SetSharedMenu(bool,bool){}
void Vibrate(int,float,int){}
void Personal(bool,bool){}
void Inspect(bool){}
}
int main(){
    using namespace fake;
    using namespace coop;
    using namespace coop::home;
    {
        const auto both=couch_input::kPhoneButtons;
        for(int interruption=0;interruption<7;++interruption) {
            PairingHold hold;
            couch_input::Pad pad{true,1};
            pad.pressed=pad.down=both;
            CHECK(!hold.Ready(pad,true,0));
            pad.pressed=0;
            for(int t=100;t<=2900;t+=100) CHECK(!hold.Ready(pad,true,t));
            if(interruption==1) pad.down=XINPUT_GAMEPAD_BACK;
            if(interruption==2) pad.slot=3;
            if(interruption==3) pad.connected=false;
            if(interruption==4) ++couch_input::focus;
            CHECK(!hold.Ready(pad,interruption!=5,interruption==6?3500:2999));
            pad.down=both;pad.connected=true;pad.slot=1;
            CHECK(hold.Ready(pad,true,interruption==6?3600:3000)==(interruption==0));
            CHECK(!hold.Ready(pad,true,6300));
            pad.down=0;
            CHECK(!hold.Ready(pad,true,6400) && !hold.latched);
        }
        puts("PASS Phones opens once at 3000 ms, release, disconnect, focus, slot, overlay and pause interrupt the hold");
    }
    for(auto bounds:{std::pair<int,int>{320,180},{640,360},{1024,768},{1365,767},{2560,1080},{3840,2160}}) {
        const auto bar=strip::row=strip::Fit(bounds.first,bounds.second);
        CHECK(bar.mid==std::floor(bounds.first*.5) && bar.X(bar.mid)==bar.mid);
        CHECK(bar.factor>0 && bar.factor<=.57 && bar.unit>0);
        const double left=bar.X(bar.mid-400),right=bar.X(bar.mid+400);
        CHECK(left>=350*bar.unit-.001 && right<=bounds.first-350*bar.unit+.001);
        CHECK(std::abs(left+right-2*bar.mid)<.001 && right<bar.coin && bar.coin<bounds.first);
        for(int mask=0;mask<16;++mask) {
            strip::installed=(mask&1)!=0;strip::prepared=(mask&2)!=0;
            fake::active=(mask&4)!=0;Config().hud=(mask&8)!=0;
            const bool enabled=mask==15;
            CHECK(strip::Compact()==enabled);
            for(uintptr_t caller:{0x92b3fb,0x92b71a,0x92bba5,0x92889e,0x92ccfb,0x92b3fc})
                for(int sprite:{1269,1275,762,105}) {
                    float x=17,y=11,sx=2,sy=3;
                    const bool hide=strip::Sprite(caller,sprite,x,y,sx,sy);
                    const bool heart=caller==0x92b3fb || caller==0x92b71a || caller==0x92bba5;
                    CHECK(hide==(enabled && heart && sprite==1269));
                    if(enabled && caller==0x92889e && sprite==1275) {
                        CHECK(x==17 && y==11 && std::abs(sx-2*bar.factor)<.001 && sy==3);
                    } else if(enabled && caller==0x92ccfb && sprite==762) {
                        CHECK(std::abs(x-bar.coin)<.001 && y==20 && sx==sy && std::abs(sx-1.7*bar.unit)<.001);
                    } else CHECK(x==17 && y==11 && sx==2 && sy==3);
                }
        }
    }
    strip::prepared=strip::installed=false;fake::active=true;Config().hud=1;
    puts("PASS centred native XP and coin strip, exact sprite and caller filters, disabled and solo fallback");
    auto draw=[](int view=1){
        labels.clear();positions.clear();hearts=partial=tools=0;
        fills.clear();bars.clear();colorsDrawn.clear();sprites.clear();icons.clear();toolbarReads=backpackReads=0;
        for(auto& m:meter) m={};
        for(auto& calls:draws) calls=0;
        gui::Begin(&world);
        Draw(&world,view,strip::Compact()?51:-1);
        CHECK(!gui::PanelTransform::current && party::Seat()==2);
        gui::End();
    };
    for(int s=1;s<=4;++s){
        party::Bind(s,s-1);fake::open[s]=true;
        if(s>1) {Data(s).hpMax=float(2+s);Data(s).hp=2.5f;}
    }
    for(int pref=0;pref<4;++pref) {
        Config().view=pref;
        ui.row=Camera;
        CHECK(Value(Camera)=="auto   party");
        Change(1);CHECK(couch::fixedSeats && Value(Camera)=="fixed seats" && Config().view==pref);
        Change(-1);CHECK(!couch::fixedSeats && Value(Camera)=="auto   party" && Config().view==pref);
    }
    ui.row=Enabled;Config().view=0;
    puts("PASS fixed seats setting in a party preserves every saved two-controller camera preference");
    for(auto bounds: {std::pair<int,int>{1280,720},{1365,767},{2560,1080},{1024,768},{3840,2160},{640,360}}){
        w=bounds.first;h=bounds.second;
        for(int mode=0;mode<5;++mode){
            for(int s=1;s<=4;++s){
                const int i=s-1;
                if(mode==0) party::SetPane(s,1,0,0,1,1);
                if(mode==1) party::SetPane(s,i%2+1,(i%2)*.5,0,.5,1);
                if(mode==2) party::SetPane(s,i/2+1,0,(i/2)*.5,1,.5);
                if(mode==3) party::SetPane(s,i<2?s:3,i<2?i*.5:0,(i/2)*.5,i<2?.5:1,.5);
                if(mode==4) party::SetPane(s,s,(i%2)*.5,(i/2)*.5,.5,.5);
            }
            draw();
            CHECK(hearts==15 && partial==3);
            for(int s=1;s<=4;++s) CHECK(Has("p"+std::to_string(s)+" pack"));
        }
    }
    puts("PASS party HUD, fractional hearts, four independent scaled panel frames across six resolutions and five camera layouts");
    w=1280;h=720;
    BeginDecisionFrame();
    for(int s=1;s<=4;++s) party::As(s,[&]{CHECK(Decision(party::Lane(s),"learn skill",1,60));});
    draw();
    for(int s=1;s<=4;++s) CHECK(Has("p"+std::to_string(s)+"  learn skill") && decisions[s-1].shownAt);
    BeginDecisionFrame();
    for(int s=1;s<=4;++s) party::As(s,[&]{CHECK(Decision(party::Lane(s),"learn skill",2,60,1));});
    {gui::ContextHints hidden(false);draw();}
    for(auto& d:decisions) CHECK(!d.shownAt);
    BeginDecisionFrame();
    for(int s=1;s<=4;++s) party::As(s,[&]{CHECK(!Decision(party::Lane(s),"learn skill",3,60,2));});
    party::As(4,[&]{CHECK(Decision(2,"summoning boss",74,75));});
    party::game.vote.caller=4;
    party::game.vote.yes=11;party::game.nearby=15;
    draw();
    CHECK(Has("boss   p4 hold a") && Has("p3 tap a") && !Has("p4 ok") && decisions[3].shownAt);
    party::game.nearby=7;draw();
    CHECK(Has("p4 hold a near p1") && !Has("p4 ok"));
    BeginDecisionFrame();
    party::As(4,[&]{CHECK(Decision(2,"summoning boss",75,75,74));});
    party::Knock(3);draw();
    CHECK(Has("p3 down 12s") && Has("hold a nearby"));
    puts("PASS independent warning receipts, hidden hold interruption, P4 boss vote and P3 rescue countdown");
    party::game={};
    for(int s=2;s<=4;++s){
        Data(s).personalXP=3*s;Data(s).personalLevel=2*s;
        Data(s).xp=88;Data(s).level=21;
    }
    ui.row=Level;Change(1);
    CHECK(!Config().progression && dirty==14);
    for(int s=2;s<=4;++s){
        CHECK(Data(s).level==2*s && Data(s).xp==3*s);
        Data(s).xp=s;
    }
    Change(1);CHECK(Config().progression);
    for(int s=2;s<=4;++s) CHECK(Data(s).personalXP==s);
    party::Leave(2);
    service=3;travel=28;
    {gui::ContextHints hidden(false);draw();CHECK(!receipts && !Has("hold a   shrine"));}
    draw();
    CHECK(receipts==1 && Has("hold a   shrine") && Has("p3 pack") && Has("p4 pack"));
    travel=0;party::As(3,[]{Notify("p2 joined");});fake::open[3]=false;draw();
    CHECK(Has("p3 joined") && !Has("p2 pack"));
    for(int s=1;s<=4;++s) fake::open[s]=false;
    party::Leave(3);party::Leave(4);party::Bind(2,1);
    for(int view:{2,3}) {
        const double x=view==2?.5:0.,y=view==3?.5:0.;
        party::SetPane(1,2,x,y,1-x,1-y);
        party::SetPane(2,1,0,0,1-x,1-y);
        Notify("first",1);Notify("second",2);draw(view);
        CHECK(Has("first") && Has("second"));
        const auto lane=[&](const std::string& text){
            return view==2?positions.at(text).first/w:positions.at(text).second/h;
        };
        CHECK(lane("first")>.5 && lane("second")<.5);
        party::Knock(1);draw(view);
        CHECK(lane("p1 down   p2 hold a   0s")<.5);
        party::game={};Data(2).hp=0;draw(view);
        CHECK(lane("p2 down   p1 hold a   0s")>.5);
        Data(2).hp=3;
    }
    puts("PASS scoped notices, absent P2, personal progress and reversed duo feedback and rescue lanes");

    using namespace home::vitals;
    const auto overlaps=[](const gui::Rect& a,const gui::Rect& b) {
        return a.x1<b.x2 && b.x1<a.x2 && a.y1<b.y2 && b.y1<a.y2;
    };
    for(auto bounds: {std::pair<int,int>{1280,720},{1365,767},{2560,1080},{1024,768},{3840,2160},{640,360}}){
        w=bounds.first;h=bounds.second;
        for(const auto& shape:spatial::patterns) for(int i=0;i<shape.count;++i){
            const auto t=shape.tile[i];
            for(unsigned members=1;members<16;++members) for(unsigned mask=0;mask<16;++mask){
                const auto plan=PlanPanels(t,w,h,members,mask);
                CHECK(plan.members==members && plan.panels==(mask&members));
                CHECK(plan.left>=0 && plan.right>=0 && plan.left+plan.right<=.731);
                CHECK(plan.free.x2>plan.free.x1 && plan.free.y2>plan.free.y1);
                for(int s=1;s<=4;++s) if(plan.panels&party::Bit(s)){
                    const auto& p=plan.panel[s];
                    CHECK(p.scale>0 && p.columns>=p.scale && p.columns<=1.221*p.scale);
                    CHECK(p.box.x1>=w*t.x && p.box.x2<=w*(t.x+t.w));
                    CHECK(p.box.y1>=h*t.y && p.box.y2<=h*(t.y+t.h));
                    CHECK(p.box.y1>=PanelTop(w,h) && !overlaps(p.box,plan.free));
                    CHECK(std::abs(p.x+p.columns*(s==1?24:544)-p.box.x1)<.01);
                    CHECK(std::abs(p.y+p.scale*123-p.box.y1)<.01);
                    const auto one=PlanPanels(t,w,h,members,party::Bit(s));
                    CHECK((p.box.x2<=plan.free.x1)==(one.panel[s].box.x2<=one.free.x1));
                    for(int j=1;j<s;++j) if(plan.panels&party::Bit(j))
                        CHECK(!overlaps(p.box,plan.panel[j].box));
                }
            }
        }
    }
    puts("PASS compact panel bounds, stable docks and open actor space for every membership and menu mask");
    w=1280;h=720;ui={};Data(2).hp=2.5f;Data(2).tool=126;
    for(int view:{1,2,3}) for(bool swapped:{false,true}) for(unsigned mask:{1u,2u,3u}) {
        ClearPanels();
        BeginDecisionFrame();
        for(int s=1;s<=2;++s) {
            fake::open[s]=(mask&party::Bit(s))!=0;
            const int i=view==1?0:swapped?2-s:s-1;
            const auto pane=spatial::patterns[view-1].tile[i];
            party::SetPane(s,i+1,pane.x,pane.y,pane.w,pane.h);
            PublishPanels(PlanPanels(pane,w,h,view==1?3u:party::Bit(s),mask));
        }
        fake::open[1]=fake::open[2]=false;
        draw(view);
        const auto top=meterTop;
        CHECK(fake::tools==1 && top<h*.25);
        fake::open[1]=(mask&1)!=0;fake::open[2]=(mask&2)!=0;
        draw(view);
        const auto initial=positions;
        CHECK(hearts==4 && partial==1 && meterTop==top);
        CHECK(fake::tools==(fake::open[2]?0:1));
        for(int s=1;s<=2;++s) if(fake::open[s]) CHECK(Decision(s,"learn skill",1,60));
        draw(view);
        for(int s=1;s<=2;++s) if(fake::open[s]) {
            const auto id="p"+std::to_string(s);
            CHECK(positions.at(id+" pack")==initial.at(id+" pack"));
            const auto receipt=positions.at(id+"  learn skill");
            const auto& observer=party::roster[3-s].pane;
            CHECK(receipt.first>=w*observer.x && receipt.first<=w*(observer.x+observer.w));
            CHECK(receipt.second>=h*observer.y && receipt.second<=h*(observer.y+observer.h));
            CHECK(decisions[s-1].shownAt);
            for(int j=1;j<=2;++j) if(fake::open[j])
                CHECK(!CurrentPanels(j,w,h)->panel[j].box.Contains(receipt.first,receipt.second));
        }
        {gui::ContextHints hidden(false);draw(view);}
        CHECK(!decisions[0].shownAt && !decisions[1].shownAt);
        // A trial candidate is deliberately evaluated after publishing.
        // Its pane cannot displace the dock the camera has already used.
        PlanPanels(spatial::TR,w,h,3,3);
        draw(view);
        for(int s=1;s<=2;++s) if(fake::open[s]) {
            const auto id="p"+std::to_string(s)+" pack";
            CHECK(positions.at(id)==initial.at(id));
        }
        if(fake::open[2]) {
            ui.open=true;draw(view);
            CHECK(Has("couch co-op") && !Has("p2 pack") && !decisions[1].shownAt);
            ui.open=false;
        }
    }
    CHECK(!CurrentPanels(1,w+5,h));
    ClearPanels();
    BeginDecisionFrame();
    fake::legacyDocks=true;
    for(int view:{1,2,3}) for(int seat:{1,2}) {
        fake::open[1]=seat==1;
        fake::open[2]=seat==2;
        menuProgress[seat]=43;
        ui.open=false;
        draw(view);
        const auto countdown="p"+std::to_string(seat)+"  opening menu 3s";
        CHECK(Has(countdown) && bars.size()==1);
        if(view==3 && seat==1) {
            const double scale=(std::min)({w/1000.,h/878.,1.4});
            const double packRight=(w>1.55*h?.109*w:24*scale)+432*scale;
            CHECK(bars.at(countdown).x1>packRight);
        }
        if(seat==1) {
            ui.open=true;
            draw(view);
            CHECK(Has("couch co-op") && Has("p1  opening menu 3s") && bars.size()==1);
        }
        menuProgress[seat]=0;
        ui.open=false;
    }
    for(int view:{1,2,3}) for(int compact:{1,2}) {
        fake::open[1]=fake::open[2]=true;
        for(int s=1;s<=2;++s) Config().personal[s-1].compact=s==compact;
        draw(view);
        CHECK(draws[1]==1 && draws[2]==1);
        CHECK(std::abs(dockScale[compact]-.8*(std::min)({w/1000.,h/(view==3?878.:660.),1.4}))<.001);
        Config().personal[compact-1].compact=false;
    }
    puts("PASS compact menus also respect manual duo layouts without shrinking a partner's panel");
    fake::legacyDocks=false;
    fake::open[1]=fake::open[2]=false;
    puts("PASS native menu hold countdown in all manual camera modes and beside settings");
    party::Leave(2);
    CHECK(!CurrentPanels(1,w,h));
    ClearPanels();
    puts("PASS adaptive duo private screens, mirrored hearts, partner warning receipts, settings and hidden holds");

    // Feed the GUI actual published weighted plans. Deliberately reverse
    // camera numbers and vary visible seat membership independently.
    party::game={};ui={};
    for(int s=2;s<=4;++s){
        party::Bind(s,s-1);
        Data(s).hpMax=float(3*s);Data(s).hp=float(s)-.25f;
        Data(s).energyMax=100;Data(s).energy=float(s*21);
    }
    const auto publish=[&](const spatial::Plan& layout,unsigned mask) {
        ClearPanels();
        for(int s=1;s<=4;++s) fake::open[s]=(mask&party::Bit(s))!=0;
        for(int i=0;i<layout.Count();++i) {
            const auto t=layout.Tile(i);
            const double x=std::floor(w*t.x),y=std::floor(h*t.y);
            const spatial::Rect r{x/w,y/h,(std::floor(w*(t.x+t.w))-x)/w,(std::floor(h*(t.y+t.h))-y)/h};
            for(int s=1;s<=4;++s) if(layout.members[i]&party::Bit(s))
                party::SetPane(s,4-i,r.x,r.y,r.w,r.h);
            PublishPanels(PlanPanels(r,w,h,layout.members[i],mask));
        }
    };
    const auto checkParty=[&](unsigned mask) {
        draw();
        const double unit=(std::min)({w/1260.,h/620.,1.12});
        for(int s=1;s<=4;++s) {
            const auto* p=CurrentPanels(s,w,h);
            const auto id="p"+std::to_string(s);
            const bool browsing=(mask&party::Bit(s))!=0;
            CHECK(p && draws[s]==int(browsing) && Has(id+" pack")==browsing);
            if(browsing) {
                const auto point=positions.at(id+" pack");
                const auto& box=p->panel[s].box;
                CHECK(box.Contains(point.first,point.second));
                CHECK(!overlaps(box,p->free));
                for(int j=1;j<s;++j) if(mask&party::Bit(j))
                    CHECK(!overlaps(box,CurrentPanels(j,w,h)->panel[j].box));
                for(const auto& bar:bars) CHECK(!overlaps(box,bar.second));
            }
            if(s==1) continue;
            const auto& hp=meter[s];
            // P2 top right, P3 bottom left and P4 bottom right, even
            // when the assigned camera is in the opposite quadrant.
            const auto corner=hp.corner;
            const double x=s==3?6*unit:w-142*unit;
            const double y=s==2?0.:h-PanelBottom(w,h);
            CHECK(std::abs(corner.x1-x)<.001 && std::abs(corner.y1-y-5*unit)<.001);
            CHECK(std::abs(corner.x2-x-136*unit)<.001 && std::abs(corner.y2-y-54*unit)<.001);
            CHECK(s==2?corner.y2<PanelTop(w,h):corner.y1>h-PanelBottom(w,h));
            for(int j=2;j<s;++j) CHECK(!overlaps(corner,meter[j].corner));
            for(int j=1;j<=4;++j) if(mask&party::Bit(j))
                CHECK(!overlaps(corner,CurrentPanels(j,w,h)->panel[j].box));
            for(const auto& bar:bars) CHECK(!overlaps(corner,bar.second));
            const gui::Rect heartsBox{x+38*unit,y+6*unit,x+130*unit,y+27*unit};
            for(const auto& heart:sprites) if(heart.seat==s) {
                CHECK(heartsBox.Contains(heart.box.x1,heart.box.y1));
                CHECK(heartsBox.Contains(heart.box.x2,heart.box.y2));
            }
            if(party::Down(s)) {
                CHECK(!hp.icons && hp.stamina==0 && hp.darkWidth==0);
                CHECK(Has("down 12s") && Has(id+" down 12s"));
                continue;
            }
            CHECK(hp.icons==int(Data(s).hpMax) && std::abs(hp.fill-Data(s).hp)<.001);
            CHECK(std::abs(hp.stamina-87*unit*Data(s).energy/100)<.001);
            const int accent=gui::SeatColor(party::ColorIndex(s,Config().color1,Config().color2));
            CHECK(std::abs(hp.darkWidth-hp.stamina)<.001);
            CHECK(hp.light==(s==2?gui::Rgb(196,223,157):accent));
            CHECK(hp.shade==(s==2?gui::Rgb(126,196,118):accent-((accent&0xfcfcfc)>>2)));
        }
    };
    BeginDecisionFrame();
    int grids=0;
    for(auto bounds: {std::pair<int,int>{1280,720},{1365,767},{1281,1025},{1024,768},{3840,2160}}) {
        w=bounds.first;h=bounds.second;
        unsigned order[]={1,2,4,8};
        do {
            publish({7,{order[0],order[1],order[2],order[3]}},15);
            checkParty(15);
            for(int s=2;s<=4;++s) {
                CHECK(std::abs(dockScale[1]-dockScale[s])<.000001);
                CHECK(std::abs(dockColumns[1]-dockColumns[s])<.000001);
            }
            ++grids;
        } while(std::next_permutation(order,order+4));
    }
    CHECK(grids==120);
    // Both controllers can request the native menu. Only the leading
    // visible hold gets the warning lane, and rescue takes precedence.
    w=1365;h=767;
    const spatial::Plan grid{7,{8,1,4,2}};
    publish(grid,15);
    for(int seat:{1,2}) {
        for(int pct=1;pct<=99;++pct) {
            menuProgress[seat]=pct;
            checkParty(15);
            const auto id="p"+std::to_string(seat)+"  opening menu "+std::to_string(5-pct/20)+"s";
            CHECK(Has(id) && bars.size()==1 && bars.at(id).y2<=PanelTop(w,h));
        }
        {gui::ContextHints hidden(false);draw();CHECK(!Has("opening menu"));}
        menuProgress[seat]=0;draw();CHECK(!Has("opening menu"));
    }
    menuProgress[1]=1;menuProgress[2]=82;
    draw();CHECK(Has("p2  opening menu 1s") && bars.size()==1);
    publish(grid,1);draw();CHECK(Has("p1  opening menu 5s") && bars.size()==1);
    party::Knock(3);draw();CHECK(!Has("opening menu") && Has("p3 down"));
    party::game={};menuProgress[1]=menuProgress[2]=0;
    puts("PASS native menu hold countdown for both controllers, hidden and closed docks, rescue priority");
    // Keep both lower meters anchored when P2 leaves an ultrawide game.
    w=1517;h=650;
    publish({0,{15}},0);
    checkParty(0);
    const auto leftMeter=meter[3].corner,rightMeter=meter[4].corner;
    party::Leave(2);
    publish({0,{13}},0);draw();
    CHECK(meter[2].icons==0 && meter[2].stamina==0);
    CHECK(leftMeter.x1==meter[3].corner.x1 && leftMeter.y2==meter[3].corner.y2);
    CHECK(rightMeter.x2==meter[4].corner.x2 && rightMeter.y2==meter[4].corner.y2);
    party::Bind(2,1);
    puts("PASS 120 corner HUD assignments, seat-coloured stamina and uniform quadrant docks on even and odd displays");
    for(auto bounds: {std::pair<int,int>{960,540},{1365,767},{1920,1080},{2560,1080}}){
        w=bounds.first;h=bounds.second;
        for(int solo=1;solo<=4;++solo) for(int axis:{1,2}) for(bool first:{false,true}){
            const auto one=party::Bit(solo),rest=15u^one;
            spatial::Plan layout{axis,{first?one:rest,first?rest:one},first?4:6};
            for(unsigned mask:{0u,rest,15u,one,15u,rest}) {
                publish(layout,mask);checkParty(mask);
                const auto& a=party::roster[solo].pane;
                CHECK(std::abs((axis==1?a.w:a.h)-.4)<.003);
                const auto& field=CurrentPanels(solo,w,h)->free;
                if(mask==rest) CHECK(std::abs(field.x2-field.x1-w*a.w)<.001);
                if(mask&one) {
                    const auto& box=CurrentPanels(solo,w,h)->panel[solo].box;
                    if(axis==1) CHECK(first?box.x2<field.x1:box.x1>field.x2);
                }
            }
        }
    }
    puts("PASS 384 simulated split HUD frames, every 40 percent wanderer position, isolated browsing, hearts and stamina");

    // Match the routes fixture's five virtual display and world sizes.
    // Hold actor grouping constant: panel readability and space for an
    // avatar must not force a 3+1 split to turn or swap sides.
    struct Display {double w,h,world;};
    const Display screens[]={{1024,768,180},{1280,720,180},{1365,767,180},
                             {1920,1080,240},{2560,1080,180}};
    int combinations=0;
    for(const auto& display:screens) {
        w=display.w;h=display.h;
        const double worldW=w*display.world/h;
        for(int solo=1;solo<=4;++solo) for(int axis:{1,2}) for(bool first:{false,true}) {
            const unsigned one=party::Bit(solo),rest=15u^one;
            const bool weighted=axis==1?worldW>=300.:display.world>=240.;
            const spatial::Plan plan{axis,{first?one:rest,first?rest:one},weighted?(first?4:6):5};
            for(unsigned j=0;j<16;++j) {
                const auto mask=j^(j>>1);
                publish(plan,mask);
                for(int s=1;s<=4;++s){
                    const auto* p=CurrentPanels(s,w,h);
                    CHECK(p && p->members==(s==solo?one:rest));
                    const auto& a=party::roster[s].pane;
                    const double freeX=(p->free.x2-p->free.x1)*worldW/w;
                    const double freeY=(p->free.y2-p->free.y1)*display.world/h;
                    CHECK(p->left+p->right<=.75 && freeX/.75>=38 && freeY/.75>=45);
                    if(!p->readable) std::fprintf(stderr,"unreadable %.0fx%.0f solo %d axis %d first %d mask %u seat %d\n",w,h,solo,axis,int(first),mask,s);
                    CHECK(p->readable);
                    if(!(mask&party::Bit(s))) continue;
                    const auto& b=p->panel[s].box;
                    CHECK(b.x1>=w*a.x && b.x2<=w*(a.x+a.w)+.01 && b.y1>=h*a.y && b.y2<=h*(a.y+a.h)+.01);
                    CHECK(!overlaps(b,p->free));
                    for(int i=1;i<s;++i) if(p->panels&party::Bit(i)) {
                        const auto& prior=p->panel[i].box;
                        CHECK(!overlaps(b,prior));
                        if((b.x2<=p->free.x1)==(prior.x2<=p->free.x1) &&
                           b.y1<prior.y2 && b.y2>prior.y1)
                            CHECK((p->fixed&party::Bit(s)) && (p->fixed&party::Bit(i)));
                    }
                }
                if(w==1024 || w==1365) checkParty(mask);
                ++combinations;
            }
        }
    }
    CHECK(combinations==1280);
    puts("PASS 1280 compact trio and wanderer combinations keep readable panels and room for every actor");

    const spatial::Plan route[]={
        {0,{15}}, {1,{8,7},4}, {1,{3,12}}, {3,{1,2,12}}, {7,{8,4,2,1}},
        {4,{3,4,8}}, {2,{7,8},6}, {1,{7,8},6}, {0,{15}}
    };
    const auto hold=[&](unsigned mask,int step) {
        BeginDecisionFrame();
        for(int s=1;s<=4;++s) if(mask&party::Bit(s)) party::As(s,[&]{
            CHECK(Decision(party::Lane(s),"learn automation",step,60,step-1));
        });
    };
    for(auto bounds:{std::pair<int,int>{960,540},{1365,767},{1920,1080}}){
        w=bounds.first;h=bounds.second;
        int step=0;
        for(const auto& layout:route) {
            publish(layout,15);hold(15,++step);checkParty(15);
            CHECK(bars.size()==4);
            for(int s=1;s<=4;++s) {
                const auto& bar=bars.at("p"+std::to_string(s)+"  learn automation");
                CHECK(decisions[s-1].shownAt && bar.y2<=PanelTop(w,h));
                const double host=(std::min)({1.,w/960.,h/540.});
                const double guest=(std::min)({w/1260.,h/620.,1.12});
                // Reserve native stamina and buff space as well as all three
                // guest meters, even on a 960-wide four-warning frame.
                CHECK(!overlaps(bar,{0,0,112*host,100*host}));
                CHECK(!overlaps(bar,{w-425*guest,0,w,68*guest}));
                for(int j=1;j<s;++j)
                    CHECK(!overlaps(bar,bars.at("p"+std::to_string(j)+"  learn automation")));
            }
            if(step==3) {
                // Both tall panes have two independent panels stacked
                // on their own outer edge, no crossover through the seam.
                const auto& leftPlan=*CurrentPanels(1,w,h);
                const auto& rightPlan=*CurrentPanels(3,w,h);
                CHECK(leftPlan.panel[1].box.y2<leftPlan.panel[2].box.y1);
                CHECK(rightPlan.panel[3].box.y2<rightPlan.panel[4].box.y1);
                CHECK(leftPlan.right==0 && rightPlan.left==0);
            }
        }
        publish(route[1],7);hold(15,++step);checkParty(7);
        CHECK(!decisions[3].shownAt && bars.size()==3);
        BeginDecisionFrame();
        for(int s=1;s<=4;++s) party::As(s,[&]{
            CHECK(Decision(party::Lane(s),"learn automation",step+1,60,step)==(s!=4));
        });
    }
    puts("PASS stacked private menus, moving three-way and four-way groups and uninterrupted visible-only skill warnings");
    w=1365;h=767;
    for(int solo=2;solo<=4;++solo) {
        const auto one=party::Bit(solo),rest=15u^one;
        publish({1,{rest,one},6},rest);
        hold(rest,1);checkParty(rest);
        party::Knock(solo);checkParty(rest);
        CHECK(bars.empty() && Has("hold a nearby"));
        for(const auto& d:decisions) CHECK(!d.shownAt);
        BeginDecisionFrame();
        for(int s=1;s<=4;++s) if(s!=solo) party::As(s,[&]{
            CHECK(!Decision(party::Lane(s),"learn automation",2,60,1));
        });
        party::game={};checkParty(rest);
    }
    puts("PASS downed wanderer gets their own rescue meter, blocks unseen charges and restores only their own vitals");

    // Feed the GUI translated, published boxes as the camera does while
    // opening an outer dock. Retain the fully visible partner's warning.
    int clipped=0;
    for(bool leftSide:{false,true}) {
        const spatial::Plan plan{1,{leftSide?8u:7u,leftSide?7u:8u},leftSide?4:6};
        sliding=true;
        for(int frame=0;frame<=11;++frame) {
            publish(plan,9);
            auto moving=*CurrentPanels(4,w,h);
            const auto pane=party::roster[4].pane;
            const double t=frame/11.,portion=t*t*(3.-2*t);
            double& inset=leftSide?moving.left:moving.right;
            const double dx=(leftSide?-1.:1.)*inset*w*pane.w*(1-portion);
            auto& guest=moving.panel[4];
            guest.x+=dx;guest.box.x1+=dx;guest.box.x2+=dx;
            inset*=portion;
            moving.free.x1=w*(pane.x+pane.w*moving.left);
            moving.free.x2=w*(pane.x+pane.w*(1-moving.right));
            PublishPanels(moving);
            hold(9,1);
            checkParty(9);
            CHECK(decisions[0].shownAt && bars.count("p1  learn automation")==1);
            CHECK((leftSide?guest.box.x2:moving.free.x2)<=w*(pane.x+pane.w));
            CHECK((leftSide?moving.free.x1:guest.box.x1)>=w*pane.x);
            if(guest.box.x1<0 || guest.box.x2>w) {
                ++clipped;
                CHECK(!decisions[3].shownAt && !bars.count("p4  learn automation"));
                BeginDecisionFrame();
                CHECK(Decision(1,"learn automation",2,60,1));
                party::As(4,[&]{CHECK(!Decision(2,"learn automation",2,60,1));});
            }
            if(frame==11) CHECK(decisions[3].shownAt);
        }
        sliding=false;
    }
    CHECK(clipped>=20);
    puts("PASS clipped menus withhold spend receipts while the visible partner keeps browsing on both entry slides");
    // Sample the actual full-screen menu path. The party scope is not a
    // roster index here, so attribute each heart to its rendered row.
    ui={};ui.host=51;party::game={};menu=true;
    Data(4).hpMax=20;Data(4).hp=13.25f;
    const auto rosterFrame=[&]() {
        draw();
        const double unit=(std::min)({w/1280.,h/720.,1.45});
        int line=0,seen=0;
        for(int s=1;s<=4;++s) {
            const auto id="p"+std::to_string(s);
            CHECK(Has(id)==party::Joined(s));
            if(!party::Joined(s)) continue;
            const bool extended=party::Extended();
            const double row=couch::margin::top+line++*(extended?couch::margin::compactStep:couch::margin::step);
            const double top=row+(extended?27:76);
            const gui::Rect area{14*unit,top*unit,78*unit,(top+21)*unit};
            const auto point=positions.at(id);
            CHECK(point.first>=6*unit && point.first<=84*unit && point.second>=row*unit && point.second<area.y1);
            if(extended && s==(borrowed?2:1)) {
                CHECK(positions.count("menu")==1);
                const double owner=positions.at("menu").second;
                CHECK(owner>=row*unit && owner<area.y1);
            }
            double hp=0;int capacity=0;
            for(const auto& item:sprites) if(area.Contains(item.box.x1,item.box.y1)) {
                CHECK(area.Contains(item.box.x2,item.box.y2));
                capacity+=int(item.whole);hp+=item.fill;++seen;
            }
            const bool missing=s==1 && !hostPresent;
            CHECK(capacity==(missing?0:s==1?5:int(Data(s).hpMax)));
            CHECK(std::abs(hp-(missing || party::Down(s)?0.:s==1?4.5:Data(s).hp))<.001);
            const double ratio=missing || party::Down(s)?0.:s==1?.4:Data(s).energy/Data(s).energyMax;
            int bands=0;
            for(size_t i=0;i<fills.size();++i) {
                const auto& r=fills[i];
                if(std::abs(r.x1-15*unit)>.001 || std::abs(r.y1-(top+25)*unit)>.001) continue;
                CHECK(colorsDrawn[i]==gui::SeatColor(party::ColorIndex(s,Config().color1,Config().color2)));
                CHECK(std::abs(r.x2-r.x1-62*unit*ratio)<.001 && std::abs(r.y2-r.y1-5*unit)<.001);
                ++bands;
            }
            CHECK(bands==int(ratio>0));
        }
        CHECK(seen==int(sprites.size()));
    };
    for(auto bounds:{std::pair<int,int>{640,360},{1365,767},{3840,2160}}) {
        w=bounds.first;h=bounds.second;
        for(bool guest:{false,true}) {
            borrowed=guest;
            rosterFrame();
            hostPresent=false;rosterFrame();hostPresent=true;
            party::Knock(4);rosterFrame();CHECK(Has("down"));party::game={};
        }
    }
    borrowed=false;party::Leave(2);rosterFrame();
    party::Bind(2,1);party::Leave(3);party::Leave(4);
    rosterFrame();borrowed=true;rosterFrame();
    puts("PASS full menu roster, fractional and 20-heart rows, guest control, sparse party, duo and unavailable host");
    // Enable the replacement strip just for these real Draw calls. The
    // previous fixtures also exercise the fallback without hooks.
    menu=borrowed=false;ui={};ui.host=51;
    BeginDecisionFrame();
    strip::prepared=strip::installed=true;
    Data(2).tool=118;Data(3).tool=120;Data(4).tool=183;
    const int belts[4][5]={{182,118,0,121,126},{182,183,118,121,126},
                           {121,126,120,181,182},{181,182,183,118,121}};
    const auto cards=[&]() {
        strip::row=strip::Fit(w,h);
        const auto corners=CardCorners();
        draw();
        CHECK(toolbarReads==1 && backpackReads<=1 && CardCorners()==corners);
        const double unit=strip::row.unit;
        for(const auto& bar:bars) for(int j=1;j<=4;++j) if(fake::open[j] && party::Joined(j)) {
            const auto screen=DisplayPanel(*CurrentPanels(j,w,h),j).box;
            CHECK(!overlaps(screen,bar.second));
        }
        size_t seenHearts=0,seenIcons=0;
        unsigned assigned=0;
        for(int s=1;s<=4;++s) if(party::Joined(s)) {
            const int corner=corners[s];
            CHECK(corner>=1 && corner<=(party::Extended()?4:2) && !(assigned&party::Bit(corner)));
            assigned|=party::Bit(corner);
            const double x=corner%2?6*unit:w-166*unit,y=corner<=2?5*unit:h-76*unit;
            const gui::Rect card{x,y,x+160*unit,y+70*unit};
            if(s==1 && !couch::P1Down()) {
                CHECK(std::count(labels.begin(),labels.end(),"37")==1);
                const auto amount=positions.at("37");
                CHECK(card.Contains(amount.first,amount.second));
            } else if(s==1) CHECK(!positions.count("37"));
            for(int j=1;j<=4;++j) if(fake::open[j] && party::Joined(j))
                CHECK(!overlaps(card,DisplayPanel(*CurrentPanels(j,w,h),j).box));
            for(const auto& bar:bars) CHECK(!overlaps(card,bar.second));
            const auto inkForSeat=gui::SeatColor(party::ColorIndex(s,Config().color1,Config().color2));
            const auto ratio=s==1?.4:Data(s).energy/Data(s).energyMax;
            int background=0,bands=0,capacity=0,items=0;
            double hp=0;
            for(size_t i=0;i<fills.size();++i) {
                const auto& r=fills[i];
                if(std::abs(r.x1-x)<.001 && std::abs(r.x2-card.x2)<.001 &&
                   std::abs(r.y1-y)<.001 && std::abs(r.y2-card.y2)<.001) ++background;
                if(std::abs(r.x1-x-13*unit)>.001 || std::abs(r.y1-y-31*unit)>.001) continue;
                CHECK(colorsDrawn[i]==inkForSeat && std::abs(r.x2-r.x1-138*unit*ratio)<.001);
                ++bands;
            }
            for(const auto& item:sprites) if(card.Contains(item.box.x1,item.box.y1)) {
                CHECK(item.box.x2<=card.x2 && item.box.y2<=y+27*unit);
                capacity+=int(item.whole);hp+=item.fill;++seenHearts;
            }
            for(const auto& icon:icons) if(card.Contains(icon.x,icon.y)) {
                CHECK(items<5 && icon.id==belts[s-1][items]);
                CHECK(std::abs(icon.size-(items==2?21:18)*unit)<.001);
                CHECK(std::abs(icon.x-x-(24+29*items)*unit)<.001 && std::abs(icon.y-y-55*unit)<.001);
                ++items;++seenIcons;
            }
            CHECK(background==1);
            if(party::Down(s) || (!party::Extended() && duoDown==s)) {
                CHECK(!capacity && !items && !bands && Has("hold a nearby"));
            } else {
                CHECK(capacity==(s==1?5:int(Data(s).hpMax)) && bands==1 && items==5);
                CHECK(std::abs(hp-(s==1?4.5:Data(s).hp))<.001);
            }
        }
        CHECK(seenHearts==sprites.size() && seenIcons==icons.size());
    };
    publish({0,{3}},0);cards();
    CHECK(backpackReads==1);
    for(int fallen:{1,2}) {
        duoDown=fallen;
        const float initial=Data(2).hp;
        if(fallen==2) Data(2).hp=0;
        for(int seconds:{12,7,1}) {
            rescue={false,false,seconds,seconds/12.,.35};
            cards();
            const auto timer="down "+std::to_string(seconds)+"s";
            CHECK(positions.count(timer)==1);
            const auto pos=positions.at(timer);
            CHECK((pos.first<w*.5)==(CardCorners()[fallen]==1) && pos.second<h*.2);
        }
        Data(2).hp=initial;duoDown=0;rescue={};
        cards();CHECK(!Has("down "));
    }
    puts("PASS duo rescue cards show the correct seat and the live countdown, then restore both belts");
    publish({1,{2,1}},3);cards();
    CHECK(CardCorners()[1]==2 && CardCorners()[2]==1);
    party::Bind(3,2);party::Bind(4,3);
    w=1365;h=767;
    int permutations=0;
    int order[]={1,2,3,4};
    do {
        const spatial::Plan pattern{7,{party::Bit(order[0]),party::Bit(order[1]),party::Bit(order[2]),party::Bit(order[3])}};
        publish(pattern,0);
        const auto expected=CardCorners();
        for(int i=0;i<4;++i) CHECK(expected[order[i]]==i+1);
        // A different reader, a rescue or a different borrowed camera
        // number does not move the card away from its stable quadrant.
        for(unsigned mask:{0u,3u,12u,15u,0u}) {
            publish(pattern,mask);
            for(int i=0;i<4;++i) party::roster[order[i]].pane.view=i+1;
            cards();
            CHECK(CardCorners()==expected);
        }
        party::Knock(order[0]);
        ResetPanel();CHECK(ui.host!=51);
        cards();CHECK(ui.host==51 && CardCorners()==expected);party::game={};
        ++permutations;
    } while(std::next_permutation(order,order+4));
    CHECK(permutations==24);
    for(unsigned roster=3;roster<16;roster+=2) {
        for(int s=2;s<=4;++s) {
            if(roster&party::Bit(s)) party::Bind(s,s-1);
            else party::Leave(s);
        }
        const unsigned guests=roster^1u;
        for(const auto& layout:{spatial::Plan{0,{roster}},spatial::Plan{1,{guests,1}},spatial::Plan{2,{1,guests}}}) {
            publish(layout,0);cards();
            const auto stable=CardCorners();
            for(unsigned openMask:{guests,roster,1u,0u}) {
                publish(layout,openMask);cards();
                CHECK(CardCorners()==stable);
            }
        }
    }
    for(int s=1;s<=4;++s) for(int axis:{1,2}) for(bool first:{false,true}) {
        const auto solo=party::Bit(s),rest=15u^solo;
        publish({axis,{first?solo:rest,first?rest:solo},first?4:6},0);
        const int corner=CardCorners()[s];
        CHECK((axis==1?corner%2==1:corner<=2)==first);
    }
    puts("PASS cards follow all 24 camera quadrant permutations and keep distinct stable corners across sparse and shared parties");
    // Display-only enlargement must never move a camera or a reader next
    // to an active player. Include rotated T splits and weighted parties.
    const spatial::Plan readingLayouts[]={
        {0,{15}},{1,{3,12}},{2,{5,10}},{1,{1,14},4},{2,{7,8},6},
        {3,{4,2,9}},{4,{6,1,8}},{5,{1,4,10}},{6,{3,8,4}},grid
    };
    int readingFrames=0,expanded=0;
    for(auto bounds:{std::pair<int,int>{1280,720},{1365,767},{1281,1025},{2560,1080}}) {
        w=bounds.first;h=bounds.second;
        for(const auto& layout:readingLayouts) for(unsigned mask=1;mask<=15;++mask) {
            publish(layout,mask);
            PanelPlan before[5]{};
            for(int s=1;s<=4;++s) before[s]=*CurrentPanels(s,w,h);
            cards();
            gui::Rect boxes[5]{};
            for(int s=1;s<=4;++s) {
                const auto& base=before[s];
                const auto& camera=*CurrentPanels(s,w,h);
                CHECK(camera.left==base.left && camera.right==base.right);
                CHECK(camera.free.x1==base.free.x1 && camera.free.x2==base.free.x2 &&
                      camera.free.y1==base.free.y1 && camera.free.y2==base.free.y2);
                CHECK(camera.panel[s].scale==base.panel[s].scale && camera.panel[s].columns==base.panel[s].columns);
                CHECK(draws[s]==int(fake::open[s]));
                if(!fake::open[s]) continue;
                const auto dock=DisplayPanel(base,s);
                const auto& normal=base.panel[s];
                const auto& tile=party::roster[s].pane;
                const auto& b=dock.box;boxes[s]=b;
                CHECK(b.x1>=w*tile.x-.001 && b.y1>=h*tile.y-.001);
                CHECK(b.x2<=w*(tile.x+tile.w)+.001 && b.y2<=h*(tile.y+tile.h)+.001);
                CHECK(dock.scale>0 && dock.columns>=dock.scale && dock.columns<=1.52*dock.scale+.000001);
                for(int j=1;j<s;++j) if(fake::open[j]) CHECK(!overlaps(b,boxes[j]));
                if(base.panels!=base.members || base.fixed) {
                    CHECK(dock.scale==normal.scale && dock.columns==normal.columns && dock.x==normal.x && dock.y==normal.y);
                    CHECK(!overlaps(b,base.free));
                } else if(dock.columns>normal.columns+.001 || dock.scale>normal.scale+.001) ++expanded;
                if(layout.shape==7 && mask==15) {
                    CHECK(std::abs(dock.scale-dockScale[1])<.000001 && std::abs(dock.columns-dockColumns[1])<.000001);
                    CHECK(dock.columns>normal.columns+.001 || dock.scale>normal.scale+.001);
                }
            }
            ++readingFrames;
        }
        auto moving=PlanPanels(spatial::left,w,h,1,1);
        const double shift=moving.panel[1].box.x1+20;
        moving.panel[1].x-=shift;moving.panel[1].box.x1-=shift;moving.panel[1].box.x2-=shift;
        const auto entering=ReadingPlan(moving,spatial::left);
        CHECK(entering.panel[1].x==moving.panel[1].x && entering.panel[1].scale==moving.panel[1].scale);
    }
    CHECK(readingFrames==600 && expanded>0);
    puts("PASS 600 reading layouts preserve camera plans, active seats, card clearance and panel boundaries");
    for(auto bounds:{std::pair<int,int>{640,360},{1280,720},{1365,767},{3840,2160}}) {
        w=bounds.first;h=bounds.second;
        for(const auto& plan:{spatial::Plan{0,{15}},spatial::Plan{2,{3,12}},spatial::Plan{3,{1,2,12}},grid}) {
            publish(plan,15);
            for(unsigned mask=0;mask<=15;++mask) {
                for(int s=1;s<=4;++s) Config().personal[s-1].compact=(mask&party::Bit(s))!=0;
                draw();
                for(int s=1;s<=4;++s) CHECK(draws[s]==1);
            }
        }
    }
    for(auto& pref:Config().personal) pref.compact=false;
    puts("PASS 256 compact menu combinations keep independent sizes and dock centres through shared and split layouts");
    for(auto bounds:{std::pair<int,int>{640,360},{1024,768},{1365,767},{1517,650},{3840,2160}}) {
        w=bounds.first;h=bounds.second;
        publish({0,{15}},0);cards();
        publish(grid,15);hold(15,1);cards();
        CHECK(bars.size()==4);
        BeginDecisionFrame();
        for(int s=1;s<=4;++s) {
            party::Knock(s);cards();party::game={};
        }
    }
    party::Leave(2);publish({1,{5,8}},0);cards();
    strip::prepared=strip::installed=false;
    puts("PASS compact HUD cards, independent hearts and stamina, one toolbar read, centred tool selection and rescue");
}
