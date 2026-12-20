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
#include "couch_home.cpp"
namespace fake {
double w=1280,h=720;
std::vector<std::string> labels;
std::map<std::string,std::pair<double,double>> positions;
std::string value;
yyc::CInstance world;
bool open[5]{};
int draws[5]{},tools=0;
double meterTop=0;
struct Meter {int icons=0;double fill=0,stamina=0,x=0;};
Meter meter[5]{};
int ink=0;
std::vector<coop::gui::Rect> fills;
std::map<std::string,coop::gui::Rect> bars;
bool sliding=false;
int hearts=0,partial=0,dirty=0,travel=0,service=0,receipts=0;
bool Has(const std::string& str) {
    for(const auto& text:labels) if(text.find(str)!=std::string::npos) return true;
    return false;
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
            const auto& bounds=plan->panel[panel->seat].box;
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
bool GetVar(int,int,RValue*){return false;}
bool GetBuiltinVar(CInstance*,uint32_t,RValue*){return false;}
void SetBuiltinVar(CInstance*,uint32_t,RValue*){}
double GetBuiltinReal(CInstance*,uint32_t key){return key==va::YYVar_room?kRoomGame:1.;}
CInstance* FindInstance(int){return &world;}
double CallReal(CInstance*,const char*,std::initializer_list<double>){return 0;}
bool CallBuiltin(const char* fn,CInstance*,int argc,RValue* a,RValue* r) {
    const std::string name(fn);
    if(name=="display_get_gui_width") *r=Real(w);
    else if(name=="display_get_gui_height") *r=Real(h);
    else if(name=="draw_set_colour") ink=int(a[0].real);
    else if(name=="draw_text_transformed") {
        CHECK(argc==6 && a[3].real>0 && a[3].real==a[4].real);
        Check(a[0].real,a[1].real);
        labels.push_back(value);
        positions[value]={a[0].real,a[1].real};
        if(value.find("  learn ")!=std::string::npos) {
            CHECK(fills.size()>=3);
            // DecisionMeter draws its background then two progress bands.
            bars[value]=fills[fills.size()-3];
        }
    } else if(name=="draw_rectangle") {
        CHECK(argc==5 && a[0].real<=a[2].real && a[1].real<=a[3].real);
        Check(a[0].real,a[1].real);Check(a[2].real,a[3].real);
        fills.push_back({a[0].real,a[1].real,a[2].real,a[3].real});
        if(ink==coop::gui::Rgb(196,223,157) && !coop::gui::PanelTransform::current)
            meter[coop::party::Seat()].stamina=a[2].real-a[0].real;
    } else if(name=="draw_sprite_part_ext") {
        CHECK(argc==12);
        Check(a[6].real,a[7].real);
        Check(a[6].real+a[4].real*a[8].real,a[7].real+a[5].real*a[9].real);
        if(a[0].real==105) CHECK(a[8].real==a[9].real);
        if(a[0].real==1269) {
            auto& m=meter[coop::party::Seat()];
            if(a[4].real==36 && !m.icons++) m.x=a[6].real;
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
bool Active(){return true;}
bool P1Down(){return party::Down(1);}
bool NativeDeathActive(){return false;}
const char* ToolName(){return "pickaxe";}
RescueMeter RescueState(){return {};}
}
namespace coop::couch_items {
bool BagOpen(int n){return fake::open[party::Owner(n)];}
void DrawBag(yyc::CInstance*,bool bottom,int lane) {
    const int seat=party::Owner(lane);
    CHECK(fake::open[seat] && !bottom && gui::PanelTransform::current->seat==seat);
    CHECK(gui::GuiWidth()==1000 && gui::GuiHeight()==660);
    const double x=seat==1?24.:544.;
    gui::PersonalPanel({x,123,x+432,537},1.);
    gui::SpritePart(105,0,0,0,36,36,x+14,171,1,1);
    const auto& map=*gui::PanelTransform::current;
    CHECK(map.columns>=map.scale && map.columns<=map.scale*1.221);
    if(fake::w==1280 && fake::h==720) CHECK(map.columns>.67);
    const auto& c=home::Config();
    const int tint=home::Color(lane==2?c.color2:c.color1);
    CHECK(tint==home::Color(party::ColorIndex(seat,c.color1,c.color2)));
    gui::Text(x+27,142,lane==1?"p1 pack":"p2 pack",1.,tint);
    ++fake::draws[seat];
}
void DrawIcon(yyc::CInstance*,int,double,double,double){++fake::tools;}
void CloseBag(int){}
void CancelOffer(){}
bool BorrowedMenu(){return false;}
bool NativeUI(yyc::CInstance*){return false;}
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
Pad connected{true};
const Pad& Primary(){return connected;}
const Pad& Extra(int){return connected;}
bool SharedMenu(){return false;}
void SetSharedMenu(bool,bool){}
void Vibrate(int,float,int){}
void Personal(bool,bool){}
void Inspect(bool){}
}
int main(){
    using namespace fake;
    using namespace coop;
    using namespace coop::home;
    auto draw=[](int view=1){
        labels.clear();positions.clear();hearts=partial=tools=0;
        fills.clear();bars.clear();
        for(auto& m:meter) m={};
        for(auto& calls:draws) calls=0;
        gui::Begin(&world);
        Draw(&world,view);
        CHECK(!gui::PanelTransform::current && party::Seat()==2);
        gui::End();
    };
    for(int s=1;s<=4;++s){
        party::Bind(s,s-1);fake::open[s]=true;
        if(s>1) {Data(s).hpMax=float(2+s);Data(s).hp=2.5f;}
    }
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
    draw();
    CHECK(Has("boss   p4 hold a") && decisions[3].shownAt);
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
            if(party::Down(s)) {
                CHECK(!hp.icons && hp.stamina==0);
                CHECK(Has("down 12s") && Has(id+" down 12s"));
                continue;
            }
            CHECK(hp.icons==int(Data(s).hpMax) && std::abs(hp.fill-Data(s).hp)<.001);
            CHECK(std::abs(hp.stamina-87*unit*Data(s).energy/100)<.001);
            // No camera order, independent panel or incoming damage can
            // transplant a teammate's hearts to a different HUD column.
            CHECK(std::abs(hp.x-(w-unit*(6+(4-s)*141+136-38)))<.001);
        }
    };
    BeginDecisionFrame();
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
}
