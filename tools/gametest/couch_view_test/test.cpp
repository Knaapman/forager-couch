#define COUCH_HOLD_FIXTURE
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
struct CInstance {int id; double x,y; int object=22;};
#ifdef COUCH_FOUR
inline int viewCurrent=0;
template<> const int* At<const int*>(uint32_t addr) {
    CHECK(addr==0x01b8e118);return &viewCurrent;
}
#endif
template<> ScriptFn At<ScriptFn>(uint32_t);
template<> EventFn At<EventFn>(uint32_t);
using Element=RValue*(__cdecl*)(RValue*,int);
template<> Element At<Element>(uint32_t);
}
#include "couch_vitals.h"
#include "couch_land.cpp"
#include "couch_views.cpp"
#ifdef COUCH_FOUR
namespace coop::phone {void Draw(yyc::CInstance*) noexcept {}}
#endif
#include "couch_party.h"
namespace sim {
yyc::CInstance one{1,672,672},two{2,690,672},preview{3,1040,480},firstPreview{4,350,770};
struct Cam {
    double x=0,y=0,w=320,h=180,px=0,py=0,pw=1280,ph=720;
    bool visible=false;
    int surface=-1;
};
#ifdef COUCH_FOUR
yyc::CInstance three{5,673,672},four{6,674,672};
bool aim3=false;
int signalFills=0;
yyc::CInstance* ghostFor[4]{};
yyc::CInstance boss{55,840,570,27};
bool bossHere=false;
int ids[]={100,101,102,103,104};
#endif
Cam cameras[5];
int room=yyc::kRoomGame,mode=0;
int mainId=100,portraits=0,hearts=0,partials=0,frames=0;
double spriteWidth=32;
double width=1280,height=720;
bool browsing[4]{},missing=false,shared=false,settings=false,aim=false,firstAim=false;
bool menu=false,death=false,hints=true;
int covering=-1,originalPasses=0,hudPasses=0,beginPasses=0,endPasses=0,assetQueries=0;
std::string scriptText;
std::vector<std::string> labels;
struct Arrow {double x,y;int color;};
std::vector<Arrow> arrows;
double pinX[2]{};
std::map<int,yyc::RValue> edges;
int writes=0;
unsigned epoch=0;
struct Islands {
    bool canBuy=true,main=true,native=false,receiver=false,duplicate=false,irregular=false;
    bool failedSpawn=false,failedDebit=false,noSign=false,locked=false,shortTable=false;
    bool priceAfterPurchase=false;
    int generated=0,spawns=0,saves=0,debits=0;
    double amount=30,wallet=100,region=3,selected=0;
    yyc::CInstance helper{800,0,0,0};
    std::array<bool,49> owned{};
    std::vector<yyc::CInstance> signs;
    yyc::RValue feat{};
    Islands() { owned[24]=true; }
};
Islands islands;
}
namespace yyc {
using sim::islands;
uintptr_t g_imageDelta=0;
RValue Real(double x){RValue v{};v.real=x;return v;}
RValue String(const char* text) {
    sim::scriptText=text;
    RValue value{};value.kind=kString;return value;
}
std::string ToString(const RValue& value) {
    CHECK(value.kind==kString);
    return sim::scriptText;
}
double ToReal(const RValue& x){return x.real;}
bool IsNumber(const RValue& x){return x.kind==kReal;}
void Free(RValue*){}
RValue* GlobalVar(int slot){return &sim::edges[slot];}
bool IsDeactivated(const CInstance*){return false;}
CInstance* FindInstance(int id){
#ifdef COUCH_FOUR
    if(id==sim::boss.id && sim::bossHere) return &sim::boss;
#endif
    if(islands.receiver && id==islands.helper.id) return &islands.helper;
    for(auto& o:islands.signs) if(o.id==id) return &o;
    return id==1?&sim::one:id==2 && !sim::missing?&sim::two:nullptr;
}
double GetBuiltinReal(CInstance* p,uint32_t k) {
    if(k==va::YYVar_room) return sim::room;
    if(k==va::YYVar_object_index) return p->object;
    if(k==va::YYVar_x) return p->x;
    if(k==va::YYVar_y) return p->y;
    CHECK(k==va::YYVar_id); return p->id;
}
bool GetVar(int id,int key,RValue* out){
    auto* p=FindInstance(id);
    CHECK(p);
    if(id==1 && key==0x10c) *out=Real(islands.wallet);
    else if(p->object==0 && key==0x793) *out=Real(islands.selected);
    else if(p->object==229 && key==0x139)
        *out=Real(islands.amount+(islands.priceAfterPurchase && islands.owned[23]?10:0));
    else if(p->object==229 && key==0xb4) *out=Real(islands.region);
    else CHECK(false);
    return true;
}
void SetVar(int id,int key,RValue* value){
    if(id==islands.helper.id && key==0x793 && islands.receiver) {
        islands.selected=value->real;
        return;
    }
    CHECK(id==1 && key==0x10c);
    ++sim::writes;
    ++islands.debits;
    if(!islands.failedDebit) islands.wallet=value->real;
}
void __cdecl MakeOffers(CInstance* self,CInstance* other) {
    CHECK(self==other && self==&islands.helper && islands.receiver && islands.selected==kNoOne);
    CHECK(!islands.native && islands.main && islands.canBuy && islands.signs.empty());
    ++islands.generated;
    if(islands.noSign) return;
    for(int t:{23,25,17,31}) if(!islands.owned[t]) {
        islands.signs.push_back({900+t,96.+192*(t%7),96.+192*(t/7),229});
    }
    if(islands.priceAfterPurchase && islands.owned[23] && !islands.owned[22])
        islands.signs.push_back({922,480-192.,672,229});
    if(islands.duplicate) islands.signs.push_back({999,480,672,229});
    if(islands.irregular) ++islands.signs.front().x;
}
template<> EventFn At<EventFn>(uint32_t addr) {
    CHECK(addr==0x00df6040);
    return MakeOffers;
}
bool CallBuiltin(const char* name,CInstance* p,int n,RValue* args,RValue* out) {
    if(std::string(name)=="asset_get_index") {
        CHECK(n==1 && args->kind==kString);++sim::assetQueries;
        const auto text=ToString(*args);
        *out=Real(text=="objText"?410:text=="objNewBuff"?412:text=="objNewSeed"?413:
                  text=="assetCollision"?411:text=="fractional"?410.1:-1);
        return true;
    }
    if(std::string(name)=="object_get_name") {
        CHECK(n==1 && (args->real==410 || args->real==411 || args->real==412 || args->real==413));
        *out=String(args->real==410?"objText":args->real==412?"objNewBuff":
                    args->real==413?"objNewSeed":"objUnrelated");
        return true;
    }
    CHECK(std::string(name)=="array_length_1d" && p==&sim::one && n==1 && args[0].kind==kArray);
    *out=Real(islands.shortTable?77:80);
    return true;
}
RValue ArrayElement(RValue* array,int index) {
    CHECK(!islands.shortTable && array==GlobalVar(0x41a) && index==77);
    return Real(islands.locked);
}
RValue* __cdecl UpdateArray(RValue* array,int index) {
    CHECK(!islands.locked && !islands.shortTable && array==GlobalVar(0x415) && index==77);
    return &islands.feat;
}
template<> Element At<Element>(uint32_t addr) {
    CHECK(addr==0x016b61f0);
    return UpdateArray;
}
template<uint32_t address>
RValue* __cdecl Land(CInstance* self,CInstance* other,RValue* r,int n,RValue** a) {
    CHECK(self==other);
    *r=Real(0);
    if constexpr(address==0x008427a0) {
        CHECK(n==2);
        const int t=int(a[0]->real+7*a[1]->real);
        CHECK(t>=0 && t<49);
        *r=Real(islands.owned[t]);
    } else if constexpr(address==0x00763750) {
        CHECK(self->object==229 && n==3 && self->x==a[0]->real && self->y==a[1]->real);
        CHECK(a[2]->real==islands.region && islands.wallet>=0 && islands.debits>0);
        CHECK(islands.canBuy && islands.main && !islands.native);
        const int t=self->id-900;
        CHECK(t>=0 && t<49 && !islands.owned[t]);
        if(!islands.failedSpawn) islands.owned[t]=true;
        ++islands.spawns;
    } else {
        CHECK(!n);
        if constexpr(address==0x0083f650) *r=Real(islands.canBuy);
        else if constexpr(address==0x00834420) *r=Real(islands.main);
        else if constexpr(address==0x004ef1c0) *r=Real(double(std::count(islands.owned.begin(),islands.owned.end(),true)));
        else {
            static_assert(address==va::Script_SaveGame);
            CHECK(self->object==229 && islands.owned[self->id-900]);
            ++islands.saves;
        }
    }
    return r;
}
template<> ScriptFn At<ScriptFn>(uint32_t addr) {
    switch(addr) {
    case 0x008427a0: return Land<0x008427a0>;
    case 0x0083f650: return Land<0x0083f650>;
    case 0x00834420: return Land<0x00834420>;
    case 0x00763750: return Land<0x00763750>;
    case 0x004ef1c0: return Land<0x004ef1c0>;
    case va::Script_SaveGame: return Land<va::Script_SaveGame>;
    default: CHECK(false); return nullptr;
    }
}
double CallReal(CInstance*,const char* fn,std::initializer_list<double> args) {
    const std::string name(fn); auto a=args.begin();
    if(name=="instance_exists") {
        CHECK(args.size()==1 && (a[0]==289 || a[0]==265 || a[0]==287 || a[0]==324 ||
              a[0]==212 || a[0]==261 || a[0]==267 || a[0]==410 || a[0]==412 || a[0]==413 ||
              a[0]==234 || a[0]==235 || a[0]==263 || a[0]==264));
        return sim::covering==a[0];
    }
    if(name=="display_get_gui_width") return sim::width;
    if(name=="display_get_gui_height") return sim::height;
#ifdef COUCH_FOUR
    if(name=="instance_number" && (a[0]==24 || a[0]==27 || a[0]==45)) return a[0]==27 && sim::bossHere;
    if(name=="instance_find" && a[0]==27 && sim::bossHere) return sim::boss.id;
#endif
    if(name=="instance_number") return a[0]==229 ? double(islands.signs.size()) : a[0]==228 && islands.native;
    if(name=="instance_find") {
        CHECK(a[0]==229 && args.size()==2);
        return islands.signs.at(size_t(a[1])).id;
    }
    if(name=="instance_create_depth") {
        CHECK(args.size()==4 && a[3]==0 && !islands.receiver && islands.signs.empty());
        islands.receiver=true;
        return islands.helper.id;
    }
    if(name=="instance_destroy") {
        CHECK(args.size()==1 && FindInstance(int(a[0])));
        if(a[0]==islands.helper.id) islands.receiver=false;
        else {
            auto& signs=islands.signs;
            auto it=std::find_if(signs.begin(),signs.end(),[&](const CInstance& c){return c.id==a[0];});
            CHECK(it!=signs.end());
            signs.erase(it);
        }
        return 0;
    }
    if(name=="sprite_get_width" || name=="sprite_get_height") {
        CHECK(args.size()==1 && a[0]==0);
        return name=="sprite_get_height"?24:sim::spriteWidth;
    }
    const int id=int(a[0]);
    const bool cam=name.rfind("camera_",0)==0;
    const int i=cam?(id==sim::mainId?0:id-100):id;
    CHECK(i>=0 && i<5);
    auto& c=sim::cameras[i];
#ifdef COUCH_FOUR
    if(name=="view_get_camera") return i?sim::ids[i]:sim::mainId;
#else
    if(name=="view_get_camera") return i?100+i:sim::mainId;
#endif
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
// A fixture can never install a hook. Treat any attempt as a failure.
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID,LPVOID*){
    CHECK(!target);return MH_UNKNOWN;
}
namespace coop {void Log(const char*,...){}}
#ifdef COUCH_FOUR
namespace coop::puppet {
yyc::CInstance* Instance(net::PeerId p) {
    CHECK(p>=1 && p<=3);
    return p==3?&sim::four:p==2?&sim::three:&sim::two;
}
}
#else
namespace coop::puppet {yyc::CInstance* Instance(net::PeerId){return &sim::two;}}
#endif
namespace coop::couch {bool Active(){return true;} bool P1Down(){return false;} bool NativeDeathActive(){return sim::death;}}
#ifdef COUCH_FOUR
namespace coop::couch {bool Reviving(){return party::Fallen()!=0;}}
#endif
namespace coop::couch_place {
yyc::CInstance* Focus(int i){
#ifdef COUCH_FOUR
    if(auto* preview=sim::ghostFor[party::Owner(i)-1]) return preview;
    if(i==2 && party::Seat()>2) return party::Seat()==3 && sim::aim3?&sim::preview:nullptr;
#endif
    if(i==1 && sim::firstAim) return &sim::firstPreview;
    return i==2 && sim::aim?&sim::preview:nullptr;
}
}
namespace coop::couch_items {
bool BagOpen(int n){
#ifdef COUCH_FOUR
    if(n==2) n=party::Seat();
#endif
    return sim::browsing[n-1];
}
bool FullScreenMenu(yyc::CInstance* first) {return first && sim::menu;}
}
namespace couch_input {
bool SharedMenu(){return sim::shared;}
unsigned FocusEpoch(){return sim::epoch;}
}
namespace coop::home {
Settings& Config(){static Settings s;return s;}
Partner& Data(){static Partner p;return p;}
bool SettingsOpen(){return sim::settings;}
#ifdef COUCH_FOUR
std::string markerAuthor;
unsigned markerReaders=0;
void Notify(const std::string& msg,int who){
    if(msg.find("marked an island")!=std::string::npos){
        markerAuthor=msg;
        markerReaders|=1u<<(OwnerSeat(who)-1);
    }
}
#else
void Notify(const std::string&,int){}
#endif
void SaveSettings(){}
int Color(int n){return n;}
void Draw(yyc::CInstance*,int m,int){
    sim::mode=m;++sim::hudPasses;
    sim::hints=gui::ContextHintsAllowed();
}
}
namespace coop::gui {
void Begin(yyc::CInstance*){++sim::beginPasses;}
void End(){++sim::endPasses;}
double GuiWidth(){return sim::width;}
double GuiHeight(){return sim::height;}
void Text(double x,double y,const std::string& str,double scale,int,int) {
    CHECK(x>=0 && x<=sim::width && y>=0 && y<=sim::height && scale>0);
    sim::labels.push_back(str);
    if(str=="1" || str=="2") sim::pinX[str=="1"?0:1]=x;
}
void Box9(int,int,const Rect& r,double,double,int){Fill(r,0,1.);}
void Fill(const Rect& r,int tint,double alpha) {
    ++sim::frames;
#ifdef COUCH_FOUR
    if(alpha==.98) ++sim::signalFills;
#endif
    CHECK(r.x1>=0 && r.y1>=0 && r.x1<=r.x2 && r.y1<=r.y2 &&
          r.x2<=sim::width && r.y2<=sim::height);
#ifndef COUCH_FOUR
    // A compact arrow is five outlined strips, then five coloured
    // insets. Sample the whole silhouette, independent of direction.
    static int step=0;
    static Rect bounds{};
    if(alpha!=.97) {step=0;return;}
    if((tint==Rgb(14,26,44))!=(step<5)) step=0;
    if(step==0 && tint!=Rgb(14,26,44)) return;
    if(!step) bounds=r;
    bounds.x1=(std::min)(bounds.x1,r.x1);bounds.x2=(std::max)(bounds.x2,r.x2);
    bounds.y1=(std::min)(bounds.y1,r.y1);bounds.y2=(std::max)(bounds.y2,r.y2);
    if(++step==10) {
        const double unit=(std::min)({sim::width/1120.,sim::height/650.,1.45});
        if(std::abs(bounds.x2-bounds.x1-12*unit)<.001 && std::abs(bounds.y2-bounds.y1-12*unit)<.001)
            sim::arrows.push_back({(bounds.x1+bounds.x2)*.5,(bounds.y1+bounds.y2)*.5,tint});
        step=0;
    }
#else
    (void)tint;(void)alpha;
#endif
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
#ifdef COUCH_FOUR
#include "party.inc"
#else
int main() {
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    for(double s:{.75,1.,1.1,1.45}) {
        gui::Rect top{0,0,1280*s,360*s},bottom{0,360*s,1280*s,720*s};
        auto above=compass::Project(bottom,.5,-.4,s,2);
        auto below=compass::Project(top,.5,1.5,s,1);
        CHECK(above.edge && above.dy<0 && above.y>=bottom.y1+30*s && above.y<bottom.y1+53*s);
        CHECK(below.edge && below.dy>0 && below.y>top.y2-53*s && below.y<=top.y2-30*s);
        compass::ClearPlayer(above,bottom,640*s,431*s,s);
        CHECK(std::abs(above.x-640*s)>65*s && above.y>=bottom.y1+30*s);
        auto distant=compass::Project(top,.85,-2,s,1);
        CHECK(distant.edge && distant.y>=90*s);
    }
    puts("PASS horizontal split arrows stay by the divider, clear both actors and leave room for XP");
    cameras[0].visible=true;
    original=[](yyc::CInstance*,yyc::CInstance*){};
    originalGui=[](yyc::CInstance*,yyc::CInstance*){++originalPasses;arrows.clear();};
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
    CHECK(labels.empty() && arrows.size()==2 && arrows[0].color==home::Config().color2 && arrows[1].color==home::Config().color1);
    {
        const int before=originalPasses,draws=hudPasses,paint=frames;
        // Feed only Draw GUI, just as when a native item card suspends
        // player steps. A second reward must not briefly expose the HUD.
        labels.clear();
        const int covers[]={289,289,412,413,265,287,324,212,261,267};
        for(int id:covers) {
            covering=id;
            WorldGui(&one,&one);
            CHECK(labels.empty() && arrows.empty() && frames==paint && hudPasses==draws && home::nativeOverlayHidden);
        }
        covering=-1;death=true;WorldGui(&one,&one);
        CHECK(originalPasses==before+int(std::size(covers))+1 && hudPasses==draws && frames==paint);
        death=false;WorldGui(&one,&one);
        CHECK(originalPasses==before+int(std::size(covers))+2 && hudPasses==draws+1 && hints && arrows.size()==2);
        CHECK(beginPasses==hudPasses && endPasses==hudPasses);
    }
    puts("PASS rewards, popups, trivia, leaderboards, travel and death screens preserve original GUI and suppress couch HUD until clear");
    {
        const int draws=hudPasses;
        covering=410;browsing[0]=true;frame();
        CHECK(!hints && labels.empty() && arrows.empty() && hudPasses==draws+1 && browsing[0] && gui::ContextHintsAllowed());
        const int painted=frames;
        menu=true;frame();menu=false;
        shared=true;frame();shared=false;
        CHECK(labels.empty() && arrows.empty() && hudPasses==draws+1 && frames==painted && browsing[0] && home::nativeOverlayHidden);
        covering=411;frame();CHECK(hints && arrows.size()==1 && browsing[0] && !home::nativeOverlayHidden);
        covering=-1;menu=true;frame();CHECK(!hints && labels.empty() && arrows.empty());
        menu=false;shared=true;frame();CHECK(!hints && labels.empty() && arrows.empty());
        shared=false;browsing[0]=false;
        covering=287;room=9;WorldGui(&one,&one);
        CHECK(hudPasses==draws+5 && hints && beginPasses==endPasses && assetQueries==3);
        for(const auto invalid:{"assetCollision","fractional","missing"})
            CHECK(CoverObject(&one,invalid)==-1);
        room=yyc::kRoomGame;covering=-1;frame();CHECK(hints && arrows.size()==2);
    }
    puts("PASS native dialogue hides HUD for both owners, ambient text preserves private panels, skill handoff still works");
    for(bool borrowed:{false,true}) {
        shared=borrowed;
        const int before=originalPasses,draws=hudPasses,paint=frames;
        for(int id:{234,235,263,264,-1}) {
            covering=id;
            room=id<0?10:yyc::kRoomGame;
            menu=id!=234; // first Vault draw can precede player ownership
            WorldGui(&one,&one);
            CHECK(frames==paint && hudPasses==draws && home::nativeOverlayHidden);
        }
        room=yyc::kRoomGame;
        WorldGui(&one,&one);
        CHECK(originalPasses==before+6 && hudPasses==draws+1 && !home::nativeOverlayHidden && !hints);
        menu=shared=false;
        frame();
        CHECK(hints && arrows.size()==2);
    }
    puts("PASS Vault, socket, Market, Trader and Feats reserve the display and release it on return for both owners");
    browsing[0]=true;frame();CHECK(coop::couch::HostCueHidden());CHECK(arrows.size()==1 && arrows[0].color==home::Config().color1);
    browsing[0]=false;shared=true;frame();CHECK(labels.empty() && arrows.empty());
    shared=false;settings=true;frame();CHECK(labels.empty() && arrows.empty());
    settings=false;missing=true;frame();CHECK(cameras[0].visible && labels.empty() && arrows.empty());
    missing=false;frame();room=14;frame();CHECK(cameras[0].visible && !cameras[1].visible);
    room=yyc::kRoomGame;frame();StopViews(&one);
    cameras[1].visible=true;frame();CHECK(cameras[0].visible && cameras[1].visible);
    cameras[1].visible=false;StopViews(&one);
    puts("PASS direction cues, menu suppression, missing actors, dungeon transition and occupied camera fallback");
    {
        const auto color=home::Config().color2;
        home::Config().color2=home::Config().color1;
        two.x=one.x;two.y=one.y;home::Config().view=0;frame();
        CHECK(labels.empty() && arrows.size()==2 && arrows[0].color==arrows[1].color);
        CHECK(std::abs(arrows[1].x-arrows[0].x)>width*.02);
        const double normal=arrows[1].y;
        const double gx=cameras[1].x+cameras[1].w*arrows[1].x/width;
        const double gy=cameras[1].y+cameras[1].h*normal/height;
        home::RememberGlyph(gx,gy);
        frame();
        CHECK(arrows.size()==2 && arrows[0].y==arrows[1].y && arrows[1].y<normal-20);
        CHECK(!home::actionGlyph.visible);
        frame();CHECK(arrows.size()==2 && arrows[1].y==normal);
        puts("PASS close player badges clear an action glyph for its visible frame only");
        browsing[0]=true;frame();CHECK(labels.empty() && arrows.empty());
        browsing[0]=false;menu=true;frame();CHECK(labels.empty() && arrows.empty());
        menu=false;two.x=one.x+42;frame();CHECK(labels.empty() && arrows.empty());
        home::Config().color2=color;
        StopViews(&one);
    }
    puts("PASS overlapping players have separated pointers, even with matching colors, hidden during menus");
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
    two.x=one.x+42;
    frame();CHECK(labels.size()==2);
    for(auto bounds:{std::pair<int,int>{1024,768},{1280,720},{2560,1080}}) {
        width=cameras[0].pw=bounds.first; height=cameras[0].ph=bounds.second;
        for(int i:{0,1}) {
            browsing[i]=true;
            frame();
            CHECK(mode==1 && labels.size()==2 && labels.front()==(i?"1":"2"));
            const double cover=456.*(std::min)({width/1000.,height/660.,1.4});
            for(double x:pinX) CHECK(i?x<width-cover-8:x>cover+8);
            browsing[i]=false;
        }
    }
    puts("PASS shared view reprojects both pins clear of either backpack and prioritizes the playing partner");
    two.x=686;
    couch_land::Draw(1,false);couch_land::Draw(2,true);
    CHECK(!press(1,128) && Marker(1)==-1 && Marker(2)==25);
    pins[1].until=0;CHECK(Marker(2)==-1);
    CHECK(!press(1,128));couch_land::Reset();CHECK(Marker(1)==-1 && Marker(2)==-1);
    CHECK(!writes);
    puts("PASS two independent island pins, expiry, clearing, no confirmation or world writes");

    {
        constexpr unsigned accept=XINPUT_GAMEPAD_A,back=XINPUT_GAMEPAD_B,map=XINPUT_GAMEPAD_Y;
        home::requireDecisionDraw=false; // Quote-only cases below.
        auto fresh=[](){
            couch_land::Reset();islands=Islands{};
            edges[0x41a].kind=edges[0x415].kind=yyc::kArray;
            CHECK(Resume(&one,1,23) && Resume(&one,2,23));
            CHECK(!islands.receiver && islands.signs.empty() && islands.generated==2);
        };
        auto maintain=[&](int owner,int ticks){
            couch_input::Pad p{};p.connected=true;p.down=accept;
            while(ticks-->0) CHECK(!couch_land::Step(&one,p,owner));
        };
        fresh();
        CHECK(!press(1,accept));maintain(1,70);
        CHECK(!islands.debits);
        couch_land::Draw(1,false);
        CHECK(!press(1,0) && !press(1,accept));maintain(1,58);
        CHECK(!islands.debits && panels[0].quote.held==59);
        CHECK(!press(1,0));maintain(1,70);CHECK(!islands.debits);
        CHECK(!press(1,accept));maintain(1,59);
        CHECK(islands.debits==1 && islands.saves==1);
        puts("PASS island quote needs a visible continuous 60-step hold, interruption never spends");
        auto tap=[&](int owner,unsigned b=XINPUT_GAMEPAD_A){
            const auto prior=panels[owner-1].quote;
            CHECK(!press(owner,b));
            if(b==accept && prior.shown && prior.epoch==epoch && couch_land::Active(owner)) maintain(owner,59);
            CHECK(!islands.receiver && islands.signs.empty());
            if(b) couch_land::Draw(owner,false);
        };
        auto shows=[](int owner,const char* s) {
            labels.clear();
            couch_land::Draw(owner,false);
            return std::find(labels.begin(),labels.end(),std::string(s))!=labels.end();
        };
        for(int owner:{1,2}) {
            fresh(); CHECK(!press(owner,accept) && !press(owner,accept) && !islands.debits);
            couch_land::Draw(owner,false);
            ++epoch;tap(owner);CHECK(!islands.debits);
            tap(owner,XINPUT_GAMEPAD_RIGHT_THUMB|accept);tap(owner);
            CHECK(!islands.debits);
            fresh(); tap(owner);
            CHECK(shows(owner,"hold a buy c4") && shows(owner,"left 70"));
            CHECK(shows(3-owner,"a review c4") && !islands.debits);
            tap(owner,back);
            CHECK(Selection(owner)==23 && shows(owner,"a review c4"));
            tap(owner); tap(owner,XINPUT_GAMEPAD_DPAD_RIGHT);tap(owner,XINPUT_GAMEPAD_DPAD_LEFT);
            tap(owner); CHECK(!islands.debits);
            for(int i=0;i<480;++i) tap(owner,0);
            tap(owner); CHECK(!islands.debits);
            couch_input::Pad dropped{};
            CHECK(!couch_land::Step(&one,dropped,owner) && !couch_land::Active(owner));
            CHECK(Resume(&one,owner,23)); tap(owner);
            CHECK(!islands.debits && press(owner,map) && pending==23 && panels[owner-1].quote.tile==-1);
            CHECK(!islands.spawns && !islands.saves);
            fresh(); tap(1); tap(2);
            CHECK(!islands.debits);
            tap(owner); tap(3-owner);
            CHECK(islands.debits==1 && islands.wallet==70 && islands.saves==1 && islands.spawns==1);
            CHECK(islands.owned[23] && islands.feat.real==4.1 && panels[0].owned[23] && panels[1].owned[23]);
            CHECK(shows(owner,"land purchased") && shows(3-owner,"land unavailable"));
            CHECK(Resume(&one,3-owner,25));
            islands.locked=true;
            tap(3-owner);tap(3-owner);
            CHECK(islands.wallet==40 && islands.saves==2 && islands.owned[25] && islands.feat.real==4.1);
            fresh();CHECK(Resume(&one,2,25));tap(1);tap(2);
            tap(owner);tap(3-owner);
            CHECK(islands.wallet==70 && islands.debits==1 && islands.saves==1);
            CHECK(panels[2-owner].quote.tile>=0);
            tap(3-owner);CHECK(islands.wallet==40 && islands.debits==2 && islands.saves==2);
        }
        puts("PASS both owners, cancel, expiry, disconnect, simultaneous islands, shared wallet, save and feat");
        fresh();islands.priceAfterPurchase=true;
        tap(2,XINPUT_GAMEPAD_DPAD_LEFT);CHECK(Selection(2)==22 && shows(2,"distant"));
        tap(1);tap(1);
        CHECK(islands.saves==1 && prices[23].value<0 && prices[25].value==40);
        CHECK(shows(2,"adjacent") && shows(2,"40") && !shows(2,"a to check"));
        puts("PASS open land maps refresh native prices and newly adjacent tiles after a purchase");
        fresh();tap(1);islands.amount=38;tap(1);
        CHECK(!islands.debits && shows(1,"price or map changed") && shows(1,"38"));
        islands.region=4;tap(1);CHECK(!islands.debits);
        islands.wallet=37;tap(1);
        CHECK(!islands.debits && shows(1,"not enough coins"));
        islands.wallet=38;tap(1);CHECK(!islands.debits);
        islands.shortTable=true;tap(1);CHECK(islands.wallet==0 && islands.saves==1 && islands.owned[23]);
        fresh();tap(1);islands.owned[23]=true;tap(1);CHECK(!islands.debits);
        fresh();tap(1);islands.owned[24]=false;tap(1);CHECK(!islands.debits);
        fresh();CHECK(Resume(&one,1,22));tap(1);tap(1);CHECK(!islands.debits);
        fresh();tap(1);islands.canBuy=false;tap(1);CHECK(!islands.debits && !press(1,map));
        fresh();tap(1);islands.main=false;tap(1);CHECK(!islands.debits && press(1,map));
        fresh();tap(1);islands.native=true;tap(1);CHECK(!islands.debits && islands.generated==3);
        fresh();tap(1);room=14;tap(1);CHECK(!islands.debits && !couch_land::Active(1));room=yyc::kRoomGame;
        fresh();tap(1);islands.signs.push_back({923,480,672,229});
        CHECK(!press(1,accept) && !islands.debits && islands.signs.size()==1 && !islands.receiver);
        for(int variant=0;variant<7;++variant) {
            fresh(); tap(2);
            if(variant==0) islands.duplicate=true;
            if(variant==1) islands.irregular=true;
            if(variant==2) islands.noSign=true;
            if(variant==3) islands.amount=0;
            if(variant==4) islands.amount=3.25;
            if(variant==5) islands.region=-1;
            if(variant==6) islands.amount=std::numeric_limits<double>::quiet_NaN();
            tap(2);tap(2);
            CHECK(!islands.debits && !islands.saves && !islands.spawns && shows(2,"hold y to buy"));
        }
        fresh();islands.failedDebit=true;tap(2);tap(2);
        CHECK(!islands.spawns && !islands.saves && islands.wallet==100);
        fresh();islands.failedSpawn=true;tap(1);tap(1);
        CHECK(islands.spawns==1 && !islands.saves && islands.wallet==100 && !islands.owned[23]);
        CHECK(shows(1,"purchase failed"));
        couch_land::Reset();islands=Islands{};
        puts("PASS land repricing, stale balance, world and sign validation, fallback, debit failure and refund");
        home::requireDecisionDraw=true;
        // This fixture owns the quote renderer but stubs the home GUI.
        // Model the partner draw separately, including a missed last tick.
        for(int owner:{1,2}) for(int hide:{1,59,0}) {
            fresh();
            for(int step=1;step<=70;++step) {
                home::BeginDecisionFrame();
                if(step==1) CHECK(!press(owner,accept));
                else maintain(owner,1);
                couch_land::Draw(owner,false);
                auto& d=home::decisions[owner-1];
                if(step<60 && (!hide || step<=hide)) {
                    CHECK(d.held==step && d.action=="land c4  30 coins");
                    if(step!=hide) d.shownAt=GetTickCount64();
                } else CHECK(!d.held);
            }
            CHECK(islands.debits==(hide?0:1) && islands.saves==islands.debits);
        }
        couch_land::Reset();islands=Islands{};
        puts("PASS both owners need visible land warnings through the penultimate step before payment");
    }

    StopViews(&one);
    const auto menuFrame=[]() {
        labels.clear();edges.clear();
        SetViews(nullptr,nullptr,false);EndWorld(&one,&one);WorldGui(&one,&one);
        CHECK(cameras[0].visible && !cameras[1].visible && !cameras[2].visible);
        CHECK(mode==1 && labels.empty() && arrows.empty());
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
                for(int seat:{0,1}) {
                    const auto& area=coop::couch_place::previews[seat];
                    const double scale=(std::min)({width/1000.,height/660.,1.4});
                    const double half=23*scale/(mode==3 ? height*.5 : height);
                    auto* cursor=seat?&preview:&firstPreview;
                    CHECK(area.height>0);
                    CHECK(std::abs(area.cursor-(cursor->y-cameras[seat+1].y)/area.height)<.001);
                    const auto hint=area.HintY(half,mode==3);
                    CHECK(hint<0 || mode!=3 || hint-half>=.39 || hint+half<=.25);
                    CHECK(hint<0 || (hint>half && hint+half<1 && !area.Covers(hint,half)));
                }
            }
            firstPreview.x=120;firstPreview.y=1220;preview.x=1230;preview.y=150;
            frame();verify(cameras[1],firstPreview);verify(cameras[2],preview);
            CHECK(arrows.size()==2 && arrows[0].color==home::Config().color1 && arrows[1].color==home::Config().color2);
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
            CHECK(hearts==cap && partials==1 && frames==4+(energy?4:2)); // 2 backgrounds and 2 badge stripes
        }
    }
    puts("PASS mirrored P2 HUD, 128 cases for heart upgrades, half hearts, stamina limits and stacked views");

    StopViews(&one);
    one.x=192;one.y=264;
    two.y=264;
    cameras[0].x=21;cameras[0].y=130;
    for(int roomId=14;roomId<=24;++roomId) for(int w:{1024,1280,3840}) {
        room=roomId;
        width=w==1024?1024:1280;
        height=w==1024?768:720;
        cameras[0].pw=w;
        cameras[0].ph=w==1024?768:w*9./16;
        cameras[0].w=180*width/height;
        for(int mask:{1,2,3}) for(int delta:{-80,-16,16,80}) {
            two.x=one.x+delta;
            browsing[0]=(mask&1)!=0;
            browsing[1]=(mask&2)!=0;
            frame();
            CHECK(!cameras[0].visible && cameras[1].visible && edges.empty());
            CHECK(cameras[0].x==21 && cameras[0].y==130 && cameras[0].h==180);
            CHECK(mode==1 || mode==3);
            if(width==1280 && std::abs(delta)==16) CHECK(mode==1 && !cameras[2].visible);
            const auto scale=(std::min)({width/1000.,height/(mode==3?878.:660.),1.4});
            for(int i=0;i<2;++i) {
                const auto& c=cameras[mode==1?1:i+1];
                const auto& actor=i?two:one;
                CHECK(c.visible && actor.y-20>c.y && actor.y+10<c.y+c.h);
                const double left=(mode==3 && width>1.55*height?.109*width:24*scale)+432*scale;
                const double right=456*scale;
                CHECK((actor.x-14-c.x)*width/c.w>(browsing[0] && (mode==1 || !i)?left:0));
                CHECK((actor.x+14-c.x)*width/c.w<width-(browsing[1] && (mode==1 || i)?right:0));
            }
            browsing[0]=browsing[1]=false;
            SetViews(nullptr,nullptr,false);EndWorld(&one,&one);
            CHECK(cameras[0].visible && !cameras[1].visible && !cameras[2].visible && !layout.active);
        }
    }
    puts("PASS 396 indoor layouts, either or both backpacks, movement camera preserved and original view restored");
    room=22;two.x=208;browsing[1]=true;
    for(int i=0;i<3;++i) {
        cameras[i].surface=12;frame();
        CHECK(!layout.active && cameras[0].visible && !cameras[1].visible && !cameras[2].visible);
        cameras[i].surface=-1;
    }
    cameras[1].visible=true;frame();CHECK(!layout.active && cameras[1].visible && cameras[0].visible);
    cameras[1].visible=false;frame();CHECK(layout.active);
    shared=true;frame();CHECK(!layout.active && cameras[0].visible);
    shared=false;frame();CHECK(layout.active);
    room=9;frame();CHECK(!layout.active && cameras[0].visible);
    puts("PASS occupied indoor views and render targets untouched, native menu handoff and skill screen restoration");
    home::Decision(1,"learn magic",20,60);
    home::Decision(2,"buy land",30,60);
    home::Decision(3,"ignore",40,60);
    CHECK(home::decisions[0].action=="learn magic" && home::decisions[1].held==30);
    home::CancelDecision(1);CHECK(!home::decisions[0].held && home::decisions[1].held==30);
    home::Decision(2,"buy land",60,60);CHECK(!home::decisions[1].held);
    for(auto res:{std::pair{640,360},{1024,768},{1280,720},{1920,1080},{3840,2160}}) {
        width=res.first;height=res.second;
        const double s=(std::min)({width/1120.,height/650.,1.45});
        for(int p:{1,2}) for(bool stacked:{false,true}) {
            const auto lane=home::vitals::Feedback(width,height,stacked,p,true,true);
            const double a=lane.x-lane.width*.5,b=lane.x+lane.width*.5;
            CHECK(0<=a && a<b && b<=width);
            if(stacked){
                if(p==1) {
                    const auto freeLane=home::vitals::Feedback(width,height,true,p,false,true);
                    CHECK(lane.y-15*s>height*.30 && freeLane.y-15*s>height*.30);
                }
                const double ps=(std::min)({width/1000.,height/878.,1.4});
                CHECK(p==1?a>(width>1.55*height?.109*width:24*ps)+432*ps:b<width-456*ps);
            } else {
                CHECK(lane.y+18*s<height*.5-207*(std::min)({width/1000.,height/660.,1.4}));
                // The native feat banner occupies the centre above both
                // bags. Check the full lane including long warnings.
                CHECK(p==1?b<=width*.35+.001:a>=width*.65-.001);
                CHECK(p==1?a>0:b<width);
            }
            labels.clear();
            home::vitals::DecisionMeter(lane,"buy land",3-p,19,60,0,s);
            CHECK(labels.size()==1 && labels[0]==(p==1?"p2  buy land":"p1  buy land"));
        }
    }
    puts("PASS independent spend warnings, cancellation and completion, partner ID and clearance around personal panels");
    for(int owner:{1,2}) for(int failure=0;failure<=6;++failure) {
        home::BeginDecisionFrame();
        CHECK(home::Decision(owner,"summoning boss",74,75,0));
        auto& d=home::decisions[owner-1];
        if(failure!=1) d.shownAt=GetTickCount64();
        if(failure==2) d.shownAt-=300;
        if(failure==3) d.action="learn magic";
        if(failure==4) d.held=73;
        if(failure==5) d.limit=60;
        home::BeginDecisionFrame();
        home::nativeOverlayHidden=failure==6;
        CHECK(home::Decision(owner,"summoning boss",75,75,74)==(failure==0));
        home::nativeOverlayHidden=false;
        CHECK(!home::decisions[owner-1].held);
    }
    puts("PASS shared confirmation blocks missing, stale, mismatched and covered sigil warnings for either owner");
}
#endif
