// Exercise the real camera controller, land panels and marker projections
// against in-memory views. No hook installation or game assets.
#include "yyc.h"
#include <cstdio>
#include <cstdlib>
#include <array>
#include <map>
#include <vector>
#include <string>
#define CHECK(e) do { if(!(e)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e); std::exit(1); } } while(false)
namespace yyc {
struct CInstance {int id; double x,y;};
template<> ScriptFn At<ScriptFn>(uint32_t);
}
#include "couch_vitals.h"
#include "couch_land.cpp"
#include "couch_views.cpp"
#include "couch_party.h"
namespace sim {
yyc::CInstance one{1,672,672},two{2,690,672},preview{3,1040,480},firstPreview{4,350,770};
struct Cam {
    double x=0,y=0,w=320,h=180,px=0,py=0,pw=1280,ph=720;
    bool visible=false;
    int surface=-1;
};
Cam cameras[3];
int room=yyc::kRoomGame,mode=0;
int mainId=100,portraits=0,hearts=0,partials=0,frames=0;
double spriteWidth=32;
double width=1280,height=720;
bool browsing[2]{},missing=false,shared=false,settings=false,aim=false,firstAim=false;
std::vector<std::string> labels;
std::map<int,yyc::RValue> edges;
int writes=0;
}
namespace yyc {
uintptr_t g_imageDelta=0;
RValue Real(double x){RValue v{};v.real=x;return v;}
double ToReal(const RValue& x){return x.real;}
bool IsNumber(const RValue& x){return x.kind==kReal;}
void Free(RValue*){}
RValue* GlobalVar(int slot){return &sim::edges[slot];}
CInstance* FindInstance(int id){return id==1?&sim::one:id==2 && !sim::missing?&sim::two:nullptr;}
double GetBuiltinReal(CInstance* p,uint32_t k) {
    if(k==va::YYVar_room) return sim::room;
    if(k==va::YYVar_x) return p->x;
    if(k==va::YYVar_y) return p->y;
    CHECK(k==va::YYVar_id); return p->id;
}
bool GetVar(int id,int key,RValue* out){CHECK(id==1 && key==0x10c);*out=Real(100);return true;}
void SetVar(int,int,RValue*){++sim::writes;}
RValue* __cdecl Land(CInstance*,CInstance*,RValue* r,int n,RValue** a) {
    CHECK(n==0||n==2);
    *r=Real(!n || (a[0]->real==3 && a[1]->real==3));return r;
}
template<> ScriptFn At<ScriptFn>(uint32_t addr) {
    CHECK(addr==0x008427a0 || addr==0x0083f650);return Land;
}
double CallReal(CInstance*,const char* fn,std::initializer_list<double> args) {
    const std::string name(fn); auto a=args.begin();
    if(name=="display_get_gui_width") return sim::width;
    if(name=="display_get_gui_height") return sim::height;
    if(name=="instance_number") return 0;
    if(name=="sprite_get_width" || name=="sprite_get_height") {
        CHECK(args.size()==1 && a[0]==0);
        return name=="sprite_get_height"?24:sim::spriteWidth;
    }
    const int id=int(a[0]);
    const bool cam=name.rfind("camera_",0)==0;
    const int i=cam?(id==sim::mainId?0:id-100):id;
    CHECK(i>=0 && i<3);
    auto& c=sim::cameras[i];
    if(name=="view_get_camera") return i?100+i:sim::mainId;
    if(name=="view_get_visible") return c.visible;
    if(name=="view_get_surface_id") return c.surface;
    if(name=="camera_get_view_width") return c.w;
    if(name=="camera_get_view_height") return c.h;
    if(name=="camera_get_view_x") return c.x;
    if(name=="camera_get_view_y") return c.y;
    if(name=="view_get_xport") return c.px;
    if(name=="view_get_yport") return c.py;
    if(name=="view_get_wport") return c.pw;
    if(name=="view_get_hport") return c.ph;
    if(name=="view_set_visible") { c.visible=a[1]!=0;return 0; }
    CHECK(i!=0 && args.size()>=2);
    if(name=="camera_set_view_size"){c.w=a[1];c.h=a[2];}
    else if(name=="camera_set_view_pos"){c.x=a[1];c.y=a[2];}
    else if(name=="view_set_xport") c.px=a[1];
    else if(name=="view_set_yport") c.py=a[1];
    else if(name=="view_set_wport") c.pw=a[1];
    else if(name=="view_set_hport") c.ph=a[1];
    else CHECK(false);
    return 0;
}
}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID,LPVOID,LPVOID*){CHECK(false);return MH_UNKNOWN;}
namespace coop {void Log(const char*,...){}}
namespace coop::puppet {yyc::CInstance* Instance(net::PeerId){return &sim::two;}}
namespace coop::couch {bool Active(){return true;} bool P1Down(){return false;} bool NativeDeathActive(){return false;}}
namespace coop::couch_place {
yyc::CInstance* Focus(int i){
    if(i==1 && sim::firstAim) return &sim::firstPreview;
    return i==2 && sim::aim?&sim::preview:nullptr;
}
}
namespace coop::couch_items {bool BagOpen(int n){return sim::browsing[n-1];}}
namespace couch_input {bool SharedMenu(){return sim::shared;}}
namespace coop::home {
Settings& Config(){static Settings s;return s;}
Partner& Data(){static Partner p;return p;}
bool SettingsOpen(){return sim::settings;}
void Notify(const std::string&,int){}
void SaveSettings(){}
int Color(int n){return n;}
void Draw(yyc::CInstance*,int m){sim::mode=m;}
}
namespace coop::gui {
void Begin(yyc::CInstance*){}
void End(){}
double GuiWidth(){return sim::width;}
double GuiHeight(){return sim::height;}
void Text(double x,double y,const std::string& str,double scale,int,int) {
    CHECK(x>=0 && x<=sim::width && y>=0 && y<=sim::height && scale>0);
    sim::labels.push_back(str);
}
void Box9(int,int,const Rect& r,double,double,int){Fill(r,0,1.);}
void Fill(const Rect& r,int,double) {
    ++sim::frames;
    CHECK(r.x1>=0 && r.y1>=0 && r.x1<=r.x2 && r.y1<=r.y2 &&
          r.x2<=sim::width && r.y2<=sim::height);
}
void SpritePart(int sprite,int frame,double,double,double w,double h,double x,double y,double sx,double sy,int tint) {
    if(sprite==1269) {
        CHECK(x>=sim::width*.81 && x+w*sx<=sim::width && y>=0 && y+h*sy<=sim::height);
        CHECK((frame==0 || frame==1) && w>0 && w<=36 && h==36 && sx==sy);
        if(w==36) ++sim::hearts;
        else {CHECK(frame==0 && w==18); ++sim::partials;}
        return;
    }
    CHECK(sprite==0 && frame==0 && w>0 && h>0 && sx==sy && sx>0);
    CHECK(tint==home::Config().color1 || tint==home::Config().color2);
    CHECK(x>=0 && y>=0 && x+w*sx<=sim::width && y+h*sy<=sim::height);
    const double scale=(std::max)(w,h)*sx/30.;
    CHECK(x>=6*scale && x+w*sx<=84*scale && y>=248*scale && y+h*sy<=412*scale);
    ++sim::portraits;
}
}
int main() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    cameras[0].visible=true;
    original=originalGui=[](yyc::CInstance*,yyc::CInstance*){};
    auto frame=[](){
        labels.clear();edges.clear();
        SetViews(&one,&two,false);
        EndWorld(&one,&one);
        WorldGui(&one,&one);
    };
    auto verify=[](const Cam& c,const yyc::CInstance& actor) {
        CHECK(c.visible && c.w>0 && c.h>0);
        CHECK(actor.x>=c.x && actor.x<=c.x+c.w);
        CHECK(actor.y-6>=c.y && actor.y-6<=c.y+c.h);
        CHECK(edges[yyc::slot::cameraLeft].real<=c.x && edges[yyc::slot::cameraRight].real>=c.x+c.w);
        CHECK(edges[yyc::slot::cameraTop].real<=c.y && edges[yyc::slot::cameraBottom].real>=c.y+c.h);
    };
    for(auto bounds: {std::pair<int,int>{1280,720},{1920,1080},{3840,2160},{1024,768},{1365,767},{2560,1080}}) {
        width=cameras[0].pw=bounds.first; height=cameras[0].ph=bounds.second;
        for(int m:{0,2,3}) {
            home::Config().view=m;
            for(int j=0;j<600;++j){
                two.x=one.x+350*std::sin(j*.012);
                two.y=one.y+225*std::sin(j*.02);
                frame();
                verify(cameras[1],one);
                verify(cameras[mode==1?1:2],two);
                if(mode==2) CHECK(cameras[1].pw+cameras[2].pw==width);
                if(mode==3) CHECK(cameras[1].ph+cameras[2].ph==height);
                if(m) CHECK(mode==m);
            }
        }
        home::Config().view=0;
        two.x=one.x+12;two.y=one.y;
        for(int j=0;j<20;++j)frame();
        CHECK(mode==1 && !cameras[2].visible);
        browsing[1]=aim=true;frame();
        CHECK(mode!=1);verify(cameras[1],one);verify(cameras[2],preview);
        browsing[1]=aim=false;
        for(int j=0;j<20;++j)frame();
        CHECK(mode==1);
        StopViews(&one);
        CHECK(cameras[0].visible && !cameras[1].visible && !cameras[2].visible);
        CHECK(cameras[2].w==320 && cameras[2].h==180 && cameras[1].x==0 && cameras[1].y==0);
    }
    puts("PASS 10800 moving frames, 6 resolutions, split and merge, preview focus, cull bounds and restoration");
    home::Config().view=2;two.x=1120;frame();
    CHECK(labels.size()==2 && labels[0]=="p2" && labels[1]=="p1");
    browsing[0]=true;frame();CHECK(labels.size()==1 && labels[0]=="p1");
    browsing[0]=false;shared=true;frame();CHECK(labels.empty());
    shared=false;settings=true;frame();CHECK(labels.empty());
    settings=false;missing=true;frame();CHECK(cameras[0].visible && labels.empty());
    missing=false;frame();room=14;frame();CHECK(cameras[0].visible && !cameras[1].visible);
    room=yyc::kRoomGame;frame();StopViews(&one);
    cameras[1].visible=true;frame();CHECK(cameras[0].visible && cameras[1].visible);
    cameras[1].visible=false;StopViews(&one);
    puts("PASS direction cues, menu suppression, missing actors, dungeon transition and occupied camera fallback");
    using namespace couch_land;
    two.x=686;home::Config().view=0;
    CHECK(Open(&one,1) && Open(&one,2));
    auto press=[](int owner,unsigned b){
        couch_input::Pad p{};p.connected=true;p.pressed=p.down=b;
        return couch_land::Step(&one,p,owner);
    };
    CHECK(!press(1,4) && !press(2,8));
    CHECK(!press(1,128|4096) && !press(2,128));
    CHECK(Marker(1)==23 && Marker(2)==25 && !writes);
    frame();CHECK(labels.size()==2);
    couch_land::Draw(1,false);couch_land::Draw(2,true);
    CHECK(!press(1,128) && Marker(1)==-1 && Marker(2)==25);
    pins[1].until=0;CHECK(Marker(2)==-1);
    CHECK(!press(1,128));couch_land::Reset();CHECK(Marker(1)==-1 && Marker(2)==-1);
    CHECK(!writes);
    puts("PASS two independent island pins, expiry, clearing, no confirmation or world writes");

    StopViews(&one);
    const auto menuFrame=[]() {
        labels.clear();edges.clear();
        SetViews(nullptr,nullptr,false);EndWorld(&one,&one);WorldGui(&one,&one);
        CHECK(cameras[0].visible && !cameras[1].visible && !cameras[2].visible);
        CHECK(mode==1 && labels.empty());
    };
    two.x=1250;two.y=390;
    frame();verify(cameras[2],two);
    // Let the game pan its primary camera. The two actors still need
    // to stay awake while the Buy Land camera is far from both.
    mainId=103;
    cameras[0].x=71;cameras[0].y=83;
    menuFrame();
    CHECK(cameras[0].x==71 && cameras[0].y==83);
    cull=wake=[](yyc::CInstance*,yyc::CInstance*,yyc::RValue* out,int,yyc::RValue**){return out;};
    yyc::RValue rv{};
    for(int tick=0;tick<150;++tick) {
        menuFrame();
        using namespace yyc::slot;
        edges[cameraLeft]=edges[cameraTop]=yyc::Real(850);
        edges[cameraRight]=edges[cameraBottom]=yyc::Real(912);
        Cull<&wake>(&one,&one,&rv,0,nullptr);
        CHECK(edges[cameraLeft].real<one.x && edges[cameraRight].real>two.x);
        CHECK(edges[cameraTop].real<two.y && edges[cameraBottom].real==912);
    }
    mainId=100;
    for(int tick=0;tick<9;++tick) {
        cameras[2].surface=12;
        frame();
        float dx=0,dy=0;
        CHECK(cameras[0].visible && !cameras[1].visible && !cameras[2].visible);
        CHECK(ViewLimits(dx,dy) && dx>two.x-one.x);
    }
    cameras[2].surface=-1;frame();
    verify(cameras[1],one);verify(cameras[2],two);
    CHECK(!cameras[0].visible && cameras[0].x==71 && cameras[0].y==83);
    StopViews(&one);edges.clear();
    Cull<&wake>(&one,&one,&rv,0,nullptr);CHECK(edges.empty());
    puts("PASS native camera replacement, party culling during 150 menu frames, grace period and instant split recovery");

    frame();menuFrame();cameras[2].visible=true;
    float dx=0,dy=0;
    for(int j=0;j<24;++j) frame();
    CHECK(!ViewLimits(dx,dy) && cameras[0].visible && cameras[2].visible);
    cameras[2].visible=false;
    for(int j=0;j<60;++j) frame();
    CHECK(ViewLimits(dx,dy) && !cameras[0].visible);
    verify(cameras[2],two);
    cameras[0].h=0;frame();CHECK(cameras[0].visible && ViewLimits(dx,dy));
    cameras[0].h=180;frame();verify(cameras[2],two);
    cameras[1].surface=74; cameras[1].x=173;
    frame();
    CHECK(cameras[1].x==173 && cameras[1].visible && cameras[0].visible);
    cameras[1].surface=-1;cameras[1].visible=false;
    frame();verify(cameras[1],one);verify(cameras[2],two);
    StopViews(&one);
    puts("PASS sustained camera conflict, automatic retry, invalid zoom and protected render target");

    for(auto bounds: {std::pair<int,int>{1280,720},{1920,1080},{3840,2160},{1024,768},{1365,767},{2560,1080}}) {
        width=cameras[0].pw=bounds.first; height=cameras[0].ph=bounds.second;
        for(int m:{0,1,2,3}) {
            home::Config().view=m;
            two.x=one.x+16;two.y=one.y;
            firstAim=aim=browsing[0]=browsing[1]=true;
            for(int j=0;j<120;++j) {
                firstPreview.x=one.x+94*std::sin(j*.16);
                firstPreview.y=one.y+84*std::cos(j*.16);
                preview.x=two.x-94*std::sin(j*.16);
                preview.y=two.y-84*std::cos(j*.16);
                frame();
                CHECK(mode!=1);
                verify(cameras[1],one);verify(cameras[1],firstPreview);
                verify(cameras[2],two);verify(cameras[2],preview);
            }
            firstPreview.x=120;firstPreview.y=1220;preview.x=1230;preview.y=150;
            frame();verify(cameras[1],firstPreview);verify(cameras[2],preview);
            CHECK(labels.size()==2 && labels[0]=="p1" && labels[1]=="p2");
            CHECK(edges[yyc::slot::cameraTop].real<one.y && edges[yyc::slot::cameraBottom].real>two.y);
            firstAim=aim=browsing[0]=browsing[1]=false;
            frame();
            verify(cameras[1],one);verify(cameras[mode==1?1:2],two);
            StopViews(&one);
        }
    }
    puts("PASS 2880 dual placement frames, independent zoom, distant builder cues and immediate cancellation");

    // A native 4K output can retain the 1280x720 logical canvas. Confirm
    // actual projected sprite positions, not just camera inclusion.
    width=1280;height=720;
    for(int pixels:{1280,3840}) for(int m:{0,1,2,3}) for(int mask:{1,2,3}) {
        cameras[0].pw=pixels;cameras[0].ph=pixels*9./16;
        home::Config().view=m;
        one.x=672;two.x=688;one.y=two.y=672;
        frame();
        browsing[0]=(mask&1)!=0;browsing[1]=(mask&2)!=0;
        for(int tick=0;tick<21;++tick) {
            one.x+=.6;two.x-=.4;
            frame();
            const bool pair=m<2;
            CHECK(mode==(pair?1:m==3?3:2));
            if(pair) CHECK(!cameras[2].visible);
            const double scale=720./(mode==3?878.:660.);
            for(int i=0;i<2;++i) {
                const auto& c=cameras[pair?1:i+1];
                const auto& actor=i?two:one;
                verify(c,actor);
                const double actorU=(actor.x-c.x)/c.w;
                const double screenWidth=width*c.pw/cameras[0].pw;
                const double margin=(mode==3 && !i?.109*width:24*scale)+432*scale;
                const double radius=14.*screenWidth/c.w;
                if(pair) {
                    CHECK(actorU*screenWidth-radius>(browsing[0]?margin:0));
                    CHECK(actorU*screenWidth+radius<screenWidth-(browsing[1]?margin:0));
                } else if(!browsing[i]) CHECK(std::abs(actorU-.5)<.02);
                else {
                    const double fromOutside=screenWidth*(i?1.-actorU:actorU);
                    CHECK(fromOutside-radius>margin && fromOutside+radius<screenWidth);
                }
            }
        }
        browsing[0]=browsing[1]=false;
        for(int tick=0;tick<20;++tick) {
            frame();verify(cameras[1],one);verify(cameras[mode==1?1:2],two);
        }
        CHECK(!layout.lens[0].panelShift && !layout.lens[1].panelShift);
        StopViews(&one);
    }
    puts("PASS either or both private menus clear the actors at 720p and 4K on the same logical canvas");
    home::Config().view=0;
    browsing[0]=browsing[1]=true;
    one.x=672;two.x=688;one.y=two.y=672;
    frame();CHECK(mode==1 && !cameras[2].visible);
    home::Data().hpMax=20;frame();CHECK(mode==1 && !cameras[2].visible);
    home::Data().hpMax=3;
    two.x+=151;frame();CHECK(mode==2 && cameras[2].visible);
    two.x=656;frame();CHECK(mode==1 && !cameras[2].visible);
    browsing[0]=browsing[1]=false;
    StopViews(&one);
    puts("PASS nearby packs use one shared centre view without duplicate actors and still split at distance");

    // Both players can cross the centre while only one menu stays open.
    // Check the *rendered* edges after camera transforms on every frame,
    // including the first after switching panel owners in place.
    for(auto bounds: {std::pair<int,int>{1280,720},{1024,768},{1365,767},{2560,1080}}) {
        width=cameras[0].pw=bounds.first; height=cameras[0].ph=bounds.second;
        const double cover=456.*(std::min)({width/1000.,height/660.,1.4});
        for(int m:{0,1}) {
            home::Config().view=m;
            for(int j=0;j<240;++j) {
                browsing[0]=(j/60)%2==0;browsing[1]=!browsing[0];
                two.x=one.x+79*std::cos(j*.1);two.y=one.y+73*std::sin(j*.1);
                frame();
                CHECK(mode==1 && !cameras[2].visible);
                const auto& c=cameras[1];
                for(auto actor:{one,two}) {
                    verify(c,actor);
                    CHECK(width*(actor.x-16-c.x)/c.w>(browsing[0]?cover:0));
                    CHECK(width*(actor.x+16-c.x)/c.w<width-(browsing[1]?cover:0));
                    CHECK((actor.y-26-c.y)/c.h>.12 && (actor.y+9-c.y)/c.h<.88);
                }
            }
            two.x=one.x+160;frame();CHECK(mode!=1 && !layout.menuPan);
            two.x=one.x+140;frame();CHECK(mode!=1);
            two.x=one.x+24;two.y=one.y;frame();CHECK(mode==1);
            firstAim=true;firstPreview.x=one.x;firstPreview.y=one.y;
            frame();CHECK(mode!=1);verify(cameras[1],firstPreview);
            firstAim=false;frame();CHECK(mode==1);
            browsing[0]=browsing[1]=false;
            for(int j=0;j<24;++j) frame();
            CHECK(mode==1 && !layout.menuPan);
            StopViews(&one);
        }
    }
    width=cameras[0].pw=1280;height=cameras[0].ph=720;
    home::Config().view=0;
    puts("PASS one-panel shared camera, both owners crossing, HUD clearance, placement override and split hysteresis");

    labels.clear();portraits=0;
    home::Data().x=1343;home::Data().y=1;
    MenuPortraits(&one,1.45);
    CHECK(portraits==2 && labels.size()==2 && labels[0]=="d4" && labels[1]=="g1");
    labels.clear();portraits=0;
    room=14;MenuPortraits(&one,1.45);CHECK(labels.empty() && portraits==0);
    room=yyc::kRoomGame;MenuPortraits(nullptr,1);CHECK(labels.empty());
    home::Data().x=1344;MenuPortraits(&one,.7);
    CHECK(portraits==1 && labels.size()==1 && labels[0]=="d4");
    labels.clear();portraits=0;
    spriteWidth=0;MenuPortraits(&one,.7);CHECK(!portraits && labels.size()==1 && labels[0]=="d4");
    puts("PASS both native menu portraits, island coordinates, invalid positions and fallback when sprite is missing");

    for(int w:{640,1280,1920,3840}) for(bool stacked:{true,false}) for(int cap:{3,6,10,20}) {
        width=w;height=w*9./16;
        for(int energy:{0,25,100,200}) {
            hearts=partials=frames=0;
            home::vitals::Draw(width,height,stacked,1.5,cap,energy,100,true,0,1,false);
            CHECK(hearts==cap && partials==1 && frames==(energy?4:2));
        }
    }
    puts("PASS mirrored P2 HUD, 128 cases for heart upgrades, half hearts, stamina limits and stacked views");
}
