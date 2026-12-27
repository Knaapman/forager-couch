// The real player tick, attack, aiming and rescue code with deterministic
// world responses. No DLL, game files, hooks or actual controllers.
#include <cstdio>
#include <cstdlib>
#include <string>
#include "yyc.h"
#define CHECK(e) do{ if(!(e)){ std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e); std::exit(1); } }while(false)
namespace yyc {
struct CInstance {int id;double x,y,hp;};
template<> ScriptFn At<ScriptFn>(uint32_t);
}
#include "couch.h"
#include "couch_vitals.h"
#include "couch_actor.cpp"
#define COUCH_ACTOR_SELFTEST
#include "couch.cpp"
#ifdef COUCH_FOUR
#include "../phone_fixture.h"
namespace coop::companion {
void Suspend() noexcept{}
void Pause() noexcept{}
void Tick(yyc::CInstance*,bool,int,int,int,unsigned) noexcept{}
}
#endif
namespace sim {
yyc::CInstance one{1,660,640,3},two{2,676,640,3},mob{3,692,640,20},rock{4,689,640,9};
yyc::CInstance puzzle{10,0,0,0};
int puzzleKind=0,groundCursors=0,markerSize=1;
double markerLift=0;
int mobKind=23,projectileKind=0;
int beamMask=0,beamLength=2;
double beamEnd=740;
double projectileOwner=0;
bool mobHidden=false,immune=false,doorFrozen=true;
double mobWidth=0,mobHeight=0;
double frozen=0,burning=0,charge=0,mobIce=0,mobFire=0;
bool noStatus=false;
yyc::CInstance extras[5]={{5,0,0,20},{6,0,0,20},{7,0,0,20},{8,0,0,20},{9,0,0,20}};
int extraCount=0, removeOnHit=0;
int combatState=0, skillCount=64, interruptHit=0;
int ballistics=0, renewal=0;
double wrath=0,roll=99;
double nativePeriod=27,nativeSpeed=1.005,energyCap=72;
bool hasFairy=false,learnedEvade=false,canExchange=false,swapNow=false;
int digs=0,dugWith=0;
double overriddenBase=0;
bool traceMode=false,hostSwing=false,holdingAction=false,discovery=false;
int gearCopies=0;
yyc::CInstance replacement=one;
bool replaced=false;
int room=yyc::kRoomGame,slot=3,gear[4]={114,121,126,118};
int ammo=6,checks=0,hits=0,dirty=0,folks=0,timer=0,depth=0,harvested=0,lastTool=0,warningCount=0;
double barrier=0,exitX=0,damage=0,hearts=3;
int guard=0;
int rewardId=0,rewardSeen=0,coverKind=0;
bool camera=false,lostViews=false;
bool failCreate=false;
bool menu=false,live=false,bag=false,hostBag=false,target=false,resource=false,water=false,bridge=false;
float aimX=0,aimY=0,facing=0,toolSwing=0;
int removeActor=0,stopped=0,invalidated=0;
bool captured=false,inspecting=false,hostAlive=true;
couch_input::Pad report,primary;
#ifdef COUCH_FOUR
couch_input::Pad guestPad[5];
std::vector<int> quickBar;
int quickStock[100]{},quickServed[5]{},shownItem[5]{};
yyc::CInstance third{31,0,0,3},fourth{41,0,0,3};
bool created[5]{};
bool protectedA=false,combatLock=false;
int activeBoss=0;
bool rewardOnVictory=false;
unsigned focusEpoch=0,held[5]{};
bool trackHeld=false;
int gives=0,giver=0,recipient=0,previewFor=0,notes=0;
std::string preview;
void edges(couch_input::Pad& pad,int seat){
    pad.pressed=pad.down & ~held[seat];
    pad.released=held[seat] & ~pad.down;
    held[seat]=pad.connected?pad.down:0;
}
int hostSteps=0,steps[5]{},privateSeat=0;
unsigned guestPressed[5]{};
yyc::CInstance* actorAt(int seat){return seat==3?&third:seat==4?&fourth:&two;}
#endif
double leadEnergy=72;
bool settings=false;
int hostMeals=0,fps=60;
int64_t sampleFrame=0;
constexpr auto unit=coop::couch::kSecond/60;
void step(int n=1,unsigned buttons=0,float x=0,float y=0,bool connected=true,float rx=0,float ry=0,
          unsigned hostButtons=0,bool hostConnected=true) {
    for(int i=0;i<n;++i) {
        primary={};primary.slot=0;primary.connected=hostConnected;
        primary.down=hostButtons;primary.pressed=i==0?hostButtons:0;
        report={};report.slot=1;report.connected=connected;report.x=x;report.y=y;
        report.rx=rx;report.ry=ry;
        report.down=buttons;report.pressed=i==0?buttons:0;
#ifdef COUCH_FOUR
        if(trackHeld){
            edges(primary,1);edges(report,2);
            for(int j:{3,4}) edges(guestPad[j],j);
        }
#endif
        using namespace coop::couch;
        offlineClock+=(sampleFrame+1)*kSecond/fps-sampleFrame*kSecond/fps;
        ++sampleFrame;
        coop::couch::BeforeP1Step(&one);coop::couch::Tick(&one);
    }
}
void lead(int frames,unsigned buttons,bool connected=true) {
    step(frames,0,0,0,true,0,0,buttons,connected);
}
}
namespace yyc {
using namespace sim;
RValue Real(double d){RValue r{};r.real=d;return r;}
double ToReal(const RValue& r){return r.real;}
bool IsNumber(const RValue& v){return v.kind==kReal;}
void Free(RValue*){}
BuiltinFn BuiltinAddress(const char*){return nullptr;}
RValue* GlobalVar(int key){
    static RValue v;
    if(key==yyc::slot::skillUnlocked){v={};v.kind=kArray;v.i32=932;return &v;}
    CHECK(key==0x527 || key==yyc::slot::saveFile);
    v=Real(key==0x527?0:sim::slot);return &v;
}
CInstance* FindInstance(int id){
#ifdef COUCH_FOUR
    if(id==31 && created[3])return &third;
    if(id==41 && created[4])return &fourth;
#endif
    if(id==10 && puzzleKind) return &puzzle;
    if(id==one.id && replaced) return &replacement;
    if(id==one.id) return hostAlive?&one:nullptr;
    if(id>=5 && id<5+extraCount && extras[id-5].id==id)return &extras[id-5];
    return id==2 && live?&two:id==3 && target?&mob:id==4 && resource?&rock:nullptr;
}
bool IsDeactivated(const CInstance*) {return false;}
double GetBuiltinReal(CInstance* p,uint32_t k){
    if(k==va::YYVar_object_index && p==&puzzle)return puzzleKind;
    if(k==va::YYVar_object_index && p==&mob)return mobKind;
    if(k==va::YYVar_object_index && p==&rock && projectileKind)return projectileKind;
    if(k==0x01AD8C80)return p!=&mob || !mobHidden;
    if(p==&mob && k==va::YYVar_bbox_left)return p->x-mobWidth;
    if(p==&mob && k==va::YYVar_bbox_right)return p->x+mobWidth;
    if(p==&mob && k==va::YYVar_bbox_top)return p->y-mobHeight;
    if(k==va::YYVar_id)return p->id;
    if(k==va::YYVar_object_index && (p->id==31 || p->id==41))return 22;
    if(k==va::YYVar_object_index)return p==&mob || p->id>=5?23:p==&rock?80:22;
    if(k==va::YYVar_x || k==va::YYVar_bbox_left || k==va::YYVar_bbox_right)return p->x;
    if(k==va::YYVar_y || k==va::YYVar_bbox_top || k==va::YYVar_bbox_bottom)return p->y;
    if(k==va::YYVar_room)return room;
    if(k==0x01AD8748 || k==0x01AD88E8)return coop::couch::IsInterior(room)?(room==24?416:400):1344;
    if(k==0x01AD8750)return 60;
    return 0;
}
bool GetVar(int id,int k,RValue* r){
    if(id==rock.id && (k==0x799 || k==0x432)) {*r=Real(k==0x799?markerSize:markerLift);return true;}
    if(k==0x626) {
        CHECK(id==rock.id && projectileKind==318);
        r->kind=kArray;r->i32=933;return true;
    }
    if(k==yyc::slot::owner){CHECK(id==4);*r=Real(projectileOwner);return true;}
    if(k==0x447){CHECK(id==10 && puzzleKind==209);*r=Real(doorFrozen);r->kind=kBool;return true;}
    if(k==0x443 || k==0xD7 || k==0x565 || k==0x1D2){
        if(noStatus)return false;
        if(id==10)*r=Real(k==0x443?frozen:k==0xD7?burning:charge);
        else if(id==3)*r=Real(k==0x443?mobIce:mobFire);
        else return false;
        return true;
    }
    if(k==0x197 && id==rock.id && projectileKind==38){*r=Real(2);return true;}
    if(k==0x197){ CHECK((id==2 && live) || (id>=31 && FindInstance(id)));*r=Real(damage);return true;}
    if(k==0x535){r->kind=kArray;return true;}
#ifdef COUCH_FOUR
    if(k==0x897 && !quickBar.empty()){*r=Real(18);return true;}
    if(k==0x89C){*r=Real(0);return true;}
#endif
    if(k==0x897)return false;
    if(k==0x603){*r=Real(7);return true;}
    if(k==0x90e){*r=Real(42);return true;}
    if(k==0x576){CHECK(id==one.id);*r=Real(hearts);return true;}
    if(k==0x1df){CHECK(id==one.id);*r=Real(leadEnergy);return true;}
    if(k==0x1e2){CHECK(id==one.id);*r=Real(energyCap);return true;}
    if(k==0x63A){CHECK(id==one.id);*r=Real(nativeSpeed);return true;}
    if(k==0x903){CHECK(id==one.id);*r=Real(wrath);return true;}
    if(k==0x7d){CHECK(id==one.id);*r=Real(nativePeriod);return true;}
    if(k==0x63a){CHECK(id==one.id);*r=Real(1.005);return true;}
    CHECK(k==yyc::slot::hp && FindInstance(id));
    *r=Real(FindInstance(id)->hp);return true;
}
void SetVar(int id,int k,RValue* v){
    if(k==0x443 || k==0xD7 || k==0x565 || k==0x1D2){
        CHECK(!noStatus && (id==3 || id==10));
        if(id==3)(k==0x443?mobIce:mobFire)=v->real;
        else (k==0x443?frozen:k==0xD7?burning:charge)=v->real;
        return;
    }
    if(k==yyc::slot::hp) {CHECK(id==one.id);one.hp=v->real;}
    else if(k==0x1df) {CHECK(id==one.id);leadEnergy=v->real;}
    else if(k==0x5a7) {CHECK(id==one.id);timer=int(v->real);}
    else if(k==0x197) {CHECK((id==2 && live) || (id>=31 && FindInstance(id)));damage=v->real;}
    else CHECK(k==0x5df && id>=3);
}
bool CallBuiltin(const char* key,CInstance*,int n,RValue* array,RValue* out){
    CHECK(n==1 && std::string(key)=="array_length_1d");
    *out=Real(array->i32==932?skillCount:array->i32==933?beamLength:4);return true;
}
RValue ArrayElement(RValue* array,int i) {
    if(array->i32==933) {CHECK(i>=0 && i<2 && i<beamLength);return Real(i?650:beamEnd);}
    if(array->i32==932){
        CHECK(i<skillCount);
        if(i==52)return Real(combatState);
        if(i==40)return Real(ballistics);
        if(i==56)return Real(renewal);
        CHECK(i==53);return Real(learnedEvade?2:0);
    }
    CHECK(i>=0 && i<4);return Real(gear[i]);
}
double CallReal(CInstance* self,const char* fn,std::initializer_list<double> args) {
    auto a=args.begin();std::string n(fn);
#ifdef COUCH_FOUR
    if(n=="ds_exists" && a[0]==18)return 1;
    if(n=="ds_list_size" && a[0]==18)return double(quickBar.size());
    if(n=="ds_list_find_value" && a[0]==18)return quickBar.at(size_t(a[1]));
#endif
    if(n=="draw_sprite") {
        CHECK((self==&two || self==&rock) && args.size()==4 && a[1]==0);
        CHECK(a[0]==(markerSize>=2 && markerSize<=4?1209+markerSize:1209));
        CHECK(a[2]==rock.x && a[3]==rock.y+markerLift);
        ++groundCursors;
        return 0;
    }
    if(n=="collision_line" && projectileKind==318 && (a[4]==one.id || a[4]==two.id)) {
        CHECK(args.size()==7 && a[0]==rock.x && a[1]==rock.y && a[2]==beamEnd && a[3]==650 &&
              a[5]==1 && a[6]==0);
        if(beamMask<0 && a[4]==one.id)return 999;
        return (beamMask&int(a[4]))?a[4]:kNoOne;
    }
    if(n=="instance_exists") {
#ifdef COUCH_FOUR
        if(a[0]==24 || a[0]==27 || a[0]==45) return a[0]==activeBoss;
#endif
        CHECK(args.size()==1 && (a[0]==287 || a[0]==324 || a[0]==265));
        return a[0]==coverKind;
    }
    if(n=="instance_find" && a[0]==289) {
        CHECK(args.size()==2 && a[1]==0);
        return rewardId?rewardId:kNoOne;
    }
    if(n=="collision_line" && puzzleKind && a[4]==puzzleKind) {
        const bool aimed=puzzleKind==75 ? a[3]>=puzzle.y-2 && a[3]<=puzzle.y+5 :
                                            std::abs(a[3]-puzzle.y+5)<1;
        return a[0]<puzzle.x && a[2]>=puzzle.x && aimed ? 10:kNoOne;
    }
    if(n=="collision_line" && a[4]==mobKind && target && mobKind!=23) {
        return std::abs(a[2]-mob.x)<=mobWidth && a[3]<=mob.y && a[3]>=mob.y-mobHeight?mob.id:kNoOne;
    }
    if((n=="collision_line" || n=="collision_rectangle") && a[4]==276) {
        CHECK(coop::couch::IsInterior(room));
        return exitX>0 && (std::min)(a[0],a[2])<=exitX && (std::max)(a[0],a[2])>=exitX?92:kNoOne;
    }
    if(n=="collision_line") return barrier>0 && (std::min)(a[0],a[2])<=barrier &&
                                               (std::max)(a[0],a[2])>=barrier?91:kNoOne;
    if(n=="collision_rectangle") return barrier>0 && a[0]<=barrier && a[2]>=barrier?91:kNoOne;
    if(n=="position_meeting") return a[2]==115?bridge:barrier>0 && a[0]>=barrier;
    if(n=="random") return roll;
    if(n=="collision_circle") {
        if(!traceMode) return target && std::abs(a[0]-mob.x)<4 ? mob.id:kNoOne;
        auto touches=[&](CInstance& t){return std::hypot(a[0]-t.x,a[1]+5.-t.y)<=a[2];};
        if(target && touches(mob)) return mob.id;
        for(int i=0;i<extraCount;++i) if(extras[i].id>0 && touches(extras[i])) return extras[i].id;
        return kNoOne;
    }
    if(n=="instance_nearest") {
        if(target && (a[2]==mobKind || (a[2]==24 && mobKind>30 && mobKind<=42)) && a[2]!=23)
            return mob.id;
        if(a[2]!=23) return a[2]==80 && resource ? rock.id:kNoOne;
        auto* best=target?&mob:nullptr;
        auto dist=[&](CInstance* t){ return std::hypot(a[0]-t->x,a[1]-t->y); };
        for(int i=0;i<extraCount;++i) {
            if(extras[i].id>0 && (!best || dist(&extras[i])<dist(best))) best=&extras[i];
        }
        return best?best->id:kNoOne;
    }
    if(n=="object_is_ancestor")return a[1]==23 && a[0]>23 && a[0]<=45;
    if(n=="view_get_camera")return camera?42:-1;
    if(n=="camera_get_view_width")return 160;
    if(n=="camera_get_view_height")return 112;
    if(n=="camera_get_view_x")return one.x-80;
    if(n=="camera_get_view_y")return one.y-56;
    CHECK(false);return 0;
}
RValue* __cdecl Water(CInstance*,CInstance*,RValue* r,int,RValue**){*r=Real(water);return r;}
RValue* __cdecl Menu(CInstance*,CInstance*,RValue* r,int,RValue**){*r=Real(menu);return r;}
RValue* __cdecl Ouch(CInstance*,CInstance*,RValue* r,int,RValue**){--one.hp;return r;}
RValue* __cdecl Item(CInstance* first,CInstance*,RValue* r,int argc,RValue** args){
    CHECK(first==&one && argc==2 && args[1]->real==8);
    // Fixture values only. Production reads the selected weapon's own
    // item table row even if P1 has selected a different type of tool.
    const int item=int(args[0]->real);
    CHECK(coop::couch::SelectedTool()==item);
    if(overriddenBase) *r=Real(overriddenBase);
    else switch(item) {
    case 114: *r=Real(1);break;
    case 115: *r=Real(1.5);break;
    case 118: *r=Real(5);break;
    case 121: *r=Real(3);break;
    case 126: *r=Real(2);break;
    case 284: *r=Real(9);break;
    case 304: *r=Real(10);break;
    case 287: *r=Real(8);break;
    case 181:case 182:case 183:case 195:case 196:case 197:*r=Real(2);break;
    default: CHECK(false);
    }
    return r;
}
template<> ScriptFn At<ScriptFn>(uint32_t va) {
    if(va==0x006C5F10)return Item;
    if(va==script::WaterCollision)return Water;
    if(va==0x00835040)return Menu;
    CHECK(va==0x00727030);return Ouch;
}
void PerformEvent(CInstance* p,CInstance* other,int k,int number) {
    CHECK(k==kEvOther && number==kEvUser0 && other==coop::puppet::Instance(coop::couch::GuestPeer()) && depth==1);
    CHECK(p==&mob || p==&rock || p->id>=5);
    if(p==&mob && immune)return;
    p->hp-=damage;++hits;
#ifdef COUCH_FOUR
    if(p==&mob && rewardOnVictory && p->hp<=0) {activeBoss=0;rewardId=100900;}
#endif
    if(interruptHit==1) hostAlive=false;
    if(interruptHit==2) menu=true;
    if(interruptHit==3) live=false;
    if(interruptHit==4) replaced=true;
    if(removeOnHit) { extras[removeOnHit-5].id=0;removeOnHit=0; }
}
}
namespace couch_input {
#ifdef COUCH_FOUR
const Pad& Extra(int seat){return sim::guestPad[seat];}
void BlockConfirm(bool active){sim::protectedA=active;}
void CombatLock(bool active){sim::combatLock=active;}
unsigned FocusEpoch(){return sim::focusEpoch;}
#endif
void Reward(int instance){sim::rewardSeen=instance;}
Pad Poll(bool,bool,bool){return sim::report;}
const Pad& Primary(){return sim::primary;}
void PanelButtons(Pad&,bool,bool){}
int Exchange(bool allowed){sim::canExchange=allowed;return allowed && sim::swapNow?100:0;}
bool SharedMenu(){return false;}
void SetSharedMenu(bool,bool){}
void GuardGuestExit(){++sim::guard;}
void Vibrate(int,float,int){}
}
namespace coop {
void Log(const char*,...){}
namespace couch_dig {
bool Use(yyc::CInstance* first,yyc::CInstance* second,int tool){
    CHECK(first==&sim::one && second==puppet::Instance(couch::GuestPeer()));
    ++sim::digs;sim::dugWith=tool;return true;
}
}
namespace session {Role CurrentRole(){return Role::kNone;}}
namespace couch {
bool DiscoveryCard(yyc::CInstance* world){CHECK(world==&sim::one);return sim::discovery;}
void StopViews(yyc::CInstance*){++sim::stopped;}
void SetViews(yyc::CInstance* a,yyc::CInstance* b,bool){
    if(!a && !b) ++sim::invalidated;
    else CHECK(sim::hostAlive && (sim::live || party::Extended()) &&
               (sim::room==yyc::kRoomGame || (IsPartyRoom(sim::room) && (party::Extended() || sim::bag || sim::hostBag || sim::settings || sim::holdingAction))));
}
bool ViewLimits(float& x,float& y){CHECK(sim::room==yyc::kRoomGame);x=y=1300;return !sim::lostViews;}
}
namespace puppet {
Swing ReadSwing(yyc::CInstance*){
    Swing s{};s.toolSwing=sim::hostSwing?120.f:0.f;s.facing=1.f;return s;
}
void BeginActing(net::PeerId){++sim::depth;}
void EndActing(){--sim::depth;}
bool IsActing(){return sim::depth!=0;}
void SetEnemiesSeeAll(bool){}
void Update(yyc::CInstance*,net::PeerId peer,const State& v){
#ifdef COUCH_FOUR
    CHECK(peer+1==party::Seat() && v.name[1]=='1'+peer);
    sim::shownItem[peer+1]=v.tool;
    if(peer>1){
        auto* p=sim::actorAt(peer+1);p->x=v.x;p->y=v.y;
        sim::created[peer+1]=true;return;
    }
#else
    (void)peer;
#endif
    if(sim::failCreate) return;
    sim::live=true;sim::two.x=v.x;sim::two.y=v.y;sim::lastTool=v.tool;
    sim::aimX=v.aimX;sim::aimY=v.aimY;sim::facing=v.swing.facing;sim::toolSwing=v.swing.toolSwing;
}
void Destroy(yyc::CInstance*,net::PeerId peer){
#ifdef COUCH_FOUR
    if(peer>1){sim::created[peer+1]=false;return;}
#else
    (void)peer;
#endif
    sim::live=false;
}
yyc::CInstance* Instance(net::PeerId peer){
#ifdef COUCH_FOUR
    if(peer>1)return sim::created[peer+1]?sim::actorAt(peer+1):nullptr;
#else
    (void)peer;
#endif
    return sim::live?&sim::two:nullptr;
}
}
namespace home {
#ifdef COUCH_FOUR
Partner& Data(int seat){static Partner state[5];return state[seat];}
Partner& Data(){return Data(party::Seat());}
#else
Partner& Data(){static Partner p;return p;}
#endif
Settings& Config(){static Settings c;return c;}
void Notify(const std::string& msg,int owner){
    if(msg.find("arrow")!=std::string::npos) ++sim::warningCount;
#ifdef COUCH_FOUR
    ++sim::notes;sim::previewFor=owner;sim::preview=msg;
#else
    (void)owner;
#endif
}
void Dirty(){++sim::dirty;}
int Color(int){return 0;}
void Joined(){++sim::folks;}
bool BeforeJoin(){return true;}
void Alert(int){}
bool Handle(yyc::CInstance*,const couch_input::Pad&){return sim::settings;}
bool SettingsOpen(){return sim::settings;}
bool Testing(){return false;}
void ResetPanel(){sim::settings=sim::inspecting=false;}
}
namespace gui {
bool recording=false;
std::vector<Rect> marks;
void Fill(const Rect& r,int,double){if(recording)marks.push_back(r);}
int filled=0,empty=0;std::string caption;double lastX=0,lastY=0;
void Text(double x,double y,const std::string& value,double,int,int){caption=value;lastX=x;lastY=y;}
void SpritePart(int sprite,int frame,double,double,double w,double h,double,double,double scale,double,int){
    CHECK(sprite==1269 && w>0 && h>0 && scale>0);
    if(frame==1) ++empty;else ++filled;
}
double Call(const char*,std::initializer_list<double>){return 0;}
}
namespace couch_place {void AdvanceTimer(yyc::CInstance*){}}
namespace couch_items {
void SyncGear(yyc::CInstance* first,yyc::CInstance* second) {
    CHECK(first==&sim::one && second==puppet::Instance(couch::GuestPeer()));
    ++sim::gearCopies;
}
bool TryFairy(yyc::CInstance* first){
    if(!sim::hasFairy)return false;
    CHECK(first==&sim::one && !sim::depth);
    sim::hasFairy=false;home::Data().hp=3;home::Data().energy=72;return true;
}
int cueDraws=0;
void Draw(yyc::CInstance*){++cueDraws;}
bool NativeUI(yyc::CInstance*){return sim::menu;}
bool BagOpen(int n){
#ifdef COUCH_FOUR
    if(n==2 && sim::privateSeat==party::Seat()) return true;
#endif
    return n==2?sim::bag:n==1 && sim::hostBag;
}
void CloseBag(int){sim::bag=false;}
void ClosePersonal(){sim::bag=sim::hostBag=false;}
bool pinned=false;
void Reset(bool keepGoals){sim::bag=sim::hostBag=sim::captured=false;if(!keepGoals)pinned=false;}
void HostStep(yyc::CInstance*){
#ifdef COUCH_FOUR
    ++sim::hostSteps;
#endif
    if(sim::removeActor==1) sim::hostAlive=false;}
bool Tick(yyc::CInstance*,yyc::CInstance*,const couch_input::Pad& pad){
    CHECK(sim::hostAlive);
#ifdef COUCH_FOUR
    ++sim::steps[party::Seat()];
    sim::guestPressed[party::Seat()]=pad.pressed;
#else
    (void)pad;
#endif
    if(sim::removeActor==2) {sim::live=false;return true;}
    return BagOpen(2)||sim::menu||sim::holdingAction;
}
void Harvest(double,double){++sim::harvested;}
bool ConsumeArrow(yyc::CInstance*){++sim::checks;if(!sim::ammo)return false;--sim::ammo;return true;}
#ifdef COUCH_FOUR
int guestMeals[5]{};
bool BeltAvailable(yyc::CInstance* first,int item){
    CHECK(first==&sim::one && belt::Quick(item));
    return sim::quickStock[item]>0;
}
std::string Label(yyc::CInstance*,int item){return std::to_string(item);}
const char* BeltMeal(yyc::CInstance* first,int item){
    CHECK(BeltAvailable(first,item));
    --sim::quickStock[item];++sim::quickServed[party::Seat()];
    return "ate food";
}
bool GivePotion(yyc::CInstance* first,int sender,int target){
    CHECK(first==&sim::one && party::Fighting()==bool(sim::activeBoss) && sim::combatLock==party::Fighting());
    CHECK(sender!=target && party::Joined(sender) && party::Joined(target));
    CHECK(!couch::Reviving() && !home::nativeOverlayHidden && !sim::menu && !sim::settings);
    CHECK(party::game.online==party::Mask());
    ++sim::gives;sim::giver=sender;sim::recipient=target;
    return true; // Keep HP low to detect accidental repeats.
}
#endif
const char* Meal(yyc::CInstance*){
#ifdef COUCH_FOUR
    ++guestMeals[party::Seat()];
#endif
    return "meal";
}
const char* HostMeal(yyc::CInstance*,int){++sim::hostMeals;return "host meal";}
}
}
#ifndef COUCH_FOUR
int main(){
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    constexpr unsigned start=XINPUT_GAMEPAD_START,rt=couch_input::kRT,a=XINPUT_GAMEPAD_A;
    auto& p=home::Data();
    step();CHECK(!Active());
    for(int k:{287,324,265,289,-1}) {
        coverKind=k>0?k:0;discovery=k<0;rewardId=k==289?100900:0;
        step(1,start|rt,1);
        CHECK(!Active() && !live && !rewardSeen && !hits);
        coverKind=rewardId=0;discovery=false;step();
    }
    puts("PASS native cards block joining and shooting without claiming a solo player's reward");
    menu=true;step(1,start);CHECK(!live);
    menu=false;step(1,start);CHECK(live && Active() && p.tool==118 && lastTool==118 && p.level==7);
    water=true;step(4,0,1);CHECK(two.x==676);
    bridge=true;step(4,0,1);CHECK(two.x>680);
    barrier=two.x+5;water=bridge=false;step(10,0,1);CHECK(two.x<barrier);
    barrier=0;
    puts("PASS join gating, strongest owned tool, water and bridge traversal, wall collision");
    {
        const double before=two.x;
        const int views=invalidated;
        rewardId=100900;bag=true;
        step(5,a|rt|XINPUT_GAMEPAD_DPAD_UP,1);
        CHECK(rewardSeen==rewardId && !bag && !canExchange && two.x==before && !hits);
        CHECK(invalidated>views && Active() && live);
        rewardId=100901;step(1,a);CHECK(rewardSeen==rewardId);
        rewardId=0;step();CHECK(!rewardSeen && Active() && !bag);
        discovery=true;bag=true;step(5,a|rt,1);
        CHECK(!rewardSeen && !bag && !canExchange && two.x==before && !hits);
        discovery=false;step();CHECK(Active() && !bag);
    }
    puts("PASS item rewards and discovery cards close panels, suppress P2 and follow consecutive prizes");
    {
        const auto before=two.x;
        const auto saved=g;
        const auto energy=p.energy;
        g.invulnerable=60;g.cooldown=25;g.dodge.cooldown=45;
        p.energy=0;g.exhaust=100;g.recoil=8;
        holdingAction=true;step(20,rt,1);
        CHECK(g.invulnerable==40 && g.cooldown==5 && g.dodge.cooldown==25);
        CHECK(!g.recoil && g.exhaust==120 && g.frames==saved.frames+20 && two.x==before && !hits);
        menu=true;step(5);menu=false;holdingAction=false;
        CHECK(g.invulnerable==40 && g.cooldown==5 && g.dodge.cooldown==25 && g.exhaust==120);
        step(5);CHECK(g.invulnerable==35 && g.cooldown==0 && g.dodge.cooldown==20);
        g=saved;p.energy=energy;
    }
    puts("PASS holding an action without a panel advances combat timers and hunger until a native pause");
    {
        const auto savedRock=rock;
        resource=true;
        rock.x=two.x-19;rock.y=two.y;
        step(1,0,-1);
        CHECK(actor::preview.target==rock.id && facing==-1 && aimX==two.x-23);
        step();
        CHECK(actor::preview.target==rock.id && actor::preview.cx==rock.x);
        step(1,0,1,0,true,-1,0);
        CHECK(facing==-1 && aimX==two.x-23 && actor::preview.target==rock.id);
        auto drawMarker=[](){
            gui::marks.clear();gui::recording=true;
            groundCursors=0;
            actor::DrawShot();
            CHECK(gui::marks.empty() && groundCursors==0);
            actor::DrawGroundAim(&two);
            gui::recording=false;
            return groundCursors;
        };
        hostBag=true;step();
        CHECK(drawMarker()==1 && actor::preview.target==rock.id);
        CHECK(actor::preview.parent==80);
        actor::EnableGroundLayer(false,true);
        CHECK(drawMarker()==0);
        actor::DrawResourceAim(&two,false);actor::DrawResourceAim(&rock,true);
        CHECK(!groundCursors);
        markerLift=-2.5;
        for(markerSize=1;markerSize<=5;++markerSize) actor::DrawResourceAim(&rock,false);
        CHECK(groundCursors==5);
        markerSize=1;markerLift=0;
        actor::EnableGroundLayer(false,false);
        puts("PASS resource cursor follows size and vertical offset without a second foreground copy");
        hostBag=false;
        rock.hp=0;CHECK(drawMarker()==0);rock.hp=9;
        bag=true;step();CHECK(drawMarker()==0);
        bag=false;step();CHECK(drawMarker()==1);
        menu=true;step();CHECK(drawMarker()==0);
        menu=false;step();CHECK(drawMarker()==1);
        for(int kind:{287,324,265}) {
            coverKind=kind;step(1,rt);CHECK(drawMarker()==0 && hits==0);
            coverKind=0;step();CHECK(drawMarker()==1);
        }
        home::Config().hud=0;step();CHECK(drawMarker()==1);
        home::Config().hud=1;
        step(1,0,0,0,true,0,-1);
        CHECK(aimY==two.y-23 && aimX==two.x && actor::preview.target==0);
        step(1,0,0,0,true,1,0);
        CHECK(facing==1 && aimX==two.x+23 && actor::preview.target==0);
        step();CHECK(drawMarker()==0 && hits==0);
        rock=savedRock;resource=false;
    }
    puts("PASS pickaxe marker follows movement or aim, survives P1 inventory, hides on pause, P2 menus and a dead target");
    step(1,rt,0,0,true,-1,0);CHECK(facing==-1 && toolSwing==140 && hits==0);
    step(1,0,0,0,true,1,0);CHECK(facing==1 && toolSwing==-105);
    step(7);CHECK(toolSwing==0);
    step(19);step(1,rt);CHECK(facing==1 && toolSwing==-120 && hits==0);
    step(27);CHECK(toolSwing==0);
    puts("PASS native left and right pickaxe recoil, mid-swing reversal and return to idle");
    target=resource=true;
    rock.x=two.x+14;rock.hp=2;mob.x=two.x+29;
    step(1,rt);CHECK(rock.hp<=0 && mob.hp==20 && hits==1 && harvested==1 && depth==0);
    step(26,rt);CHECK(hits==1);
    p.tool=121;bag=true;step(1);
    CHECK(lastTool==121 && !g.recoil);
    bag=false;rock.hp=8;step(1,rt);
    CHECK(mob.hp==17 && rock.hp==8 && hits==2);
    puts("PASS one hit per swing, cooldown, resource hit, immediate gear changes, sword only targets enemies");
    step(27);p.tool=126;step();
    mob.x=two.x+70;
    barrier=two.x+24;
    actor::Aim(&two,float(two.x),float(two.y),1,0,true);
    CHECK(actor::preview.danger && !actor::preview.target && ammo==6);
    step(1,rt);CHECK(ammo==5 && hits==2 && actor::shot.tx<=barrier+.01);
    step(30);barrier=0;
    actor::Aim(&two,float(two.x),float(two.y),1,0,true);
    CHECK(actor::preview.target==3 && ammo==5);
    step(1,rt);CHECK(ammo==4 && hits==3 && mob.hp==15);
    bag=true;step(6);CHECK(!actor::shot.frames && g.recoil==2);
    step(20);bag=false;ammo=0;checks=0;
    step(60,rt);CHECK(checks<=8 && warningCount==1 && hits==3);
    puts("PASS bow trace and preview, obstacles, ammo pacing and clearing shot animation inside menus");
    ammo=1;step(20);home::Config().friendly=1;one.x=two.x+14;
    actor::Aim(&two,float(two.x),float(two.y),1,0,true);
    CHECK(actor::preview.danger && actor::preview.target==0);
    step(1,rt);CHECK(one.hp==2 && hits==3);
    home::Config().friendly=0;
    auto hurt=yyc::Real(50);yyc::RValue* args[]={&hurt};
    p.energy=2;Hurt(1,args);CHECK(p.hp==0);
    lead(90,a);CHECK(P2Down() && Reviving() && !p.hp && !RescueState().assisted && BlockRescueA());
    step(90);CHECK(!p.hp && !RescueState().assisted);
    lead(30,a);lead(10,0,false);CHECK(RescueState().missing && !RescueState().assisted);
    lead(10,a);CHECK(!RescueState().missing && !RescueState().assisted);
    step();lead(89,a);CHECK(!p.hp && RescueState().assisted>.98);
    lead(1,a);CHECK(p.hp==2 && p.energy==30 && g.invulnerable==120 && !Reviving() && !BlockRescueA());
    puts("PASS friendly-fire warning and P1 holds A for 90 fresh steps after reconnect to restore half P2 hearts and energy");
    leadEnergy=2;
    one.hp=0;bag=true;step();
    CHECK(P1Down() && !bag && one.hp==1 && RescueState().seconds==12);
    gui::caption.clear();Draw(&two);CHECK(gui::caption.empty() && RescueState().timeLeft==1);
    home::vitals::Draw(1280,720,false,2,3,95,100,true,0,1,P1Down());
    CHECK(gui::filled==2 && gui::empty==2 && one.hp==1);
    puts("PASS rescue meter starts full without duplicate world text, masks the autosave heart and preserves native HP");
    step(30,a);step(20,0,0,0,false);
    CHECK(RescueState().missing && RescueState().assisted==0 && Active());
    step(10,a);CHECK(!RescueState().missing && !RescueState().assisted);
    step();step(89,a);CHECK(P1Down() && RescueState().assisted>.98 && RescueState().timeLeft<1);step(1,a);
    CHECK(!P1Down() && one.hp==2 && timer==120 && leadEnergy==30 && !BlockRescueA());
    puts("PASS P1 rescue closes menus, unplug resets progress, reconnect and hold resumes rescue");
    const int visits=folks;
    for(int next=14;next<=21;++next) {
        room=next;
        const int guarded=guard;
        bag=captured=inspecting=true;
        step(1,a|rt,1);
        CHECK(Active() && live && guard==guarded+1 && folks==visits && g.room==next);
        CHECK(!bag && !inspecting && !captured && !g.recoil && !Reviving());
        CHECK(two.x==one.x+16 && two.y==one.y);
    }
    room=yyc::kRoomGame;step();CHECK(Active() && live && !Reviving());
    puts("PASS eight dungeon ids, intact seat and shared rescue state, closed panels and guarded actions across fades");
    camera=true;
    for(int next:{22,23,24}) {
        // Spawn positions from upstream interior_plans.inc. The synthetic
        // exit is deliberately placed on the first possible regroup path.
        room=next;one.x=next==23?184:192;one.y=next==22?264:next==23?268:360;
        exitX=one.x+8;water=true;step(1,rt,1);
        CHECK(Active() && live && folks==visits && two.x==one.x-16 && two.y==one.y);
        step(40,0,1);CHECK(two.x>one.x && two.x+3<exitX);
        exitX=0;step(80,0,1);CHECK(two.x>one.x+60 && two.x<=one.x+66);
        bag=true;one.x-=80;step();
        CHECK(bag && two.x==one.x+16 && two.y==one.y && p.x==two.x);
        bag=false;water=false;
        room=yyc::kRoomGame;one.x=660;one.y=640;step();
        CHECK(Active() && live && two.x==676 && two.y==640 && folks==visits);
    }
    camera=false;
    puts("PASS wizard tower, druid tree and museum regroup, exit exclusion, stock view limits and bag-open follow");
    room=14;step();one.hp=-1;step();CHECK(P1Down());
    step(70,a);CHECK(g.rescue.progress==70*unit);
    room=15;live=false;step(1,a);
    CHECK(live && P1Down() && !g.rescue.progress && one.hp==1);
    step(89,a);CHECK(P1Down());step(1,a);
    CHECK(!P1Down() && timer==120 && one.hp==2);
    room=yyc::kRoomGame;step();CHECK(!Reviving());
    one.hp=-3;step();CHECK(P1Down());
    one.id=10;one.hp=2;one.x+=70;step();
    CHECK(Active() && live && !P1Down() && one.hp==2 && two.x==one.x+16 && g.player==10);
    one.id=1;one.x=660;step();
    puts("PASS dungeon rescue, fresh hold after moving rooms and no fatal HP transfer onto a replacement host");
    room=9;step();CHECK(!Active() && !live);
    room=yyc::kRoomGame;step(16,rt);CHECK(!Active());
    step();CHECK(Active() && live);
    room=9;step();room=yyc::kRoomGame;slot=2;step(24);CHECK(!Active());
    step(1,start);room=9;step();Reset();room=yyc::kRoomGame;step(20);CHECK(!Active());
    step(1,start);room=9;step();step(1,0,0,0,false);room=yyc::kRoomGame;step(20);CHECK(!Active());
    step(1,start);room=9;step();room=14;step(20);CHECK(!Active());
    puts("PASS skill auto-return needs neutral input and the original room, slot, session and connected pad");
    room=24;one.x=192;one.y=360;step(1,start);CHECK(Active() && live);
    step(1,0,0,0,false);CHECK(!Active() && !live);
    step(1,start);CHECK(Active() && live && two.x==208);
    room=yyc::kRoomGame;slot=3;one.x=660;one.y=640;step(20);CHECK(!Active() && !live);
    step(1,start);room=13;step();room=yyc::kRoomGame;step(20);CHECK(!Active() && !live);
    puts("PASS interior join and reconnect, changed world and unsupported rooms never resume the old party");
    step(1,start);one.hp=-2;step();CHECK(P1Down());step(720);CHECK(!P1Down() && one.hp==-2);
    puts("PASS expired rescue returns the original fatal health to the native death check");
    for(int seconds:{9,18}) {
        one.hp=3;step();
        home::Config().combat.rescue=seconds;
        one.hp=-2;step();
        CHECK(P1Down() && RescueState().seconds==seconds);
        home::Config().combat.rescue=12;
        step(30*seconds);
        CHECK(P1Down() && RescueState().timeLeft==.5);
        step(30*seconds);CHECK(!P1Down() && one.hp==-2);
    }
    puts("PASS selected rescue window and frozen countdown stay consistent across changes");
    one.hp=3;step();
    CHECK(!g.rescue.failed && !g.returnAfterDeath && !Reviving());
    for(int seconds:{9,12,18}) {
        home::Config().combat.rescue=seconds;
        p.hp=0;p.energy=1;timer=120;
        const auto stops=stopped;
        step();
        CHECK(P2Down() && !P1Down() && RescueState().seconds==seconds && RescueState().timeLeft==1);
        home::Config().combat.rescue=12;
        lead(1,XINPUT_GAMEPAD_DPAD_DOWN);
        step(30*seconds-1);
        CHECK(RescueState().timeLeft==.5 && one.hp==3);
        lead(30*seconds-1,0,false);
        CHECK(Reviving() && RescueState().missing && RescueState().seconds==1);
        lead(1,0,false);
        CHECK(!Reviving() && NativeDeathActive() && !BlockRescueA() && !one.hp && !timer && !p.hp);
        step(20);CHECK(stopped==stops+1 && !p.hp && !one.hp);
        one.hp=3;step();
        CHECK(!NativeDeathActive() && !Reviving() && p.hp==1 && p.energy==30);
    }
    CHECK(hostMeals==3);
    puts("PASS all three P2 countdowns stay fixed through changes and disconnection, with one native party defeat and one recovery");
    for(int rate:{30,38,60}) {
        fps=rate;
        const int half=rate*3/2;
        p.hp=0;step();lead(half-1,a);
        CHECK(P2Down() && RescueState().assisted>.97 && RescueState().assisted<1);
        lead(1,a);CHECK(!P2Down() && p.hp==2);
        one.hp=0;step();step(half-1,a);
        CHECK(P1Down() && RescueState().assisted>.97 && RescueState().assisted<1);
        step(1,a);CHECK(!P1Down() && one.hp==2);
        one.hp=0;step();step(rate*6);
        CHECK(P1Down() && RescueState().timeLeft==.5 && RescueState().seconds==6);
        step(rate*6-1);CHECK(P1Down() && RescueState().seconds==1);
        step();CHECK(NativeDeathActive() && !one.hp);
        one.hp=3;step();
    }
    puts("PASS 30/38/60 FPS both 1.5 s holds and 12 s active countdown use the same wall time");
    fps=60;
    p.hp=0;step();lead(60,a);
    auto elapsed=g.rescue.remaining;
    offlineClock+=kSecond*5;lead(1,a);
    CHECK(P2Down() && !g.rescue.progress && g.rescue.remaining==elapsed);
    lead(40,a);CHECK(!g.rescue.progress);
    step();lead(30,a);elapsed=g.rescue.remaining;
    offlineClock+=kSecond*4;lead(1,a,false);
    CHECK(P2Down() && RescueState().missing && g.rescue.remaining==elapsed);
    offlineClock+=kSecond*30;lead(1,a);
    CHECK(P2Down() && !g.rescue.progress && g.rescue.remaining==elapsed && !RescueState().missing);
    step();elapsed=g.rescue.remaining;offlineClock+=kSecond/5;lead(1,a);
    CHECK(g.rescue.remaining==elapsed-kSecond/10 && g.rescue.progress==kSecond/10);
    menu=true;step();elapsed=g.rescue.remaining;
    offlineClock+=kSecond*20;menu=false;lead(1,a);
    CHECK(P2Down() && g.rescue.remaining==elapsed && !g.rescue.progress);
    step();lead(90,a);CHECK(!P2Down() && p.hp==2);
    puts("PASS long stalls, pause and reconnect do not skip rescue progress; a slow step spends at most 100 ms");
    p.hp=0;step();
    lead(60,a);CHECK(RescueState().assisted>.65);
    const auto waiting=g.rescue.remaining;
    discovery=true;lead(5,a);
    CHECK(!BlockRescueA() && !RescueState().assisted && g.rescue.remaining==waiting && P2Down());
    discovery=false;rewardId=100900;lead(5,a);
    CHECK(!BlockRescueA() && !RescueState().assisted && g.rescue.remaining==waiting && P2Down());
    rewardId=0;menu=true;lead(160,a);
    CHECK(!BlockRescueA() && !RescueState().assisted && g.rescue.remaining==waiting && P2Down());
    menu=false;lead(90,a);CHECK(P2Down() && BlockRescueA() && !RescueState().assisted);
    step();lead(89,a);CHECK(RescueState().assisted>.98);
    one.hp=-3;lead(1,a);
    CHECK(NativeDeathActive() && !Reviving() && !p.hp && one.hp==-3);
    one.hp=3;step();
    CHECK(!Reviving() && p.hp==1);
    puts("PASS a shared screen breaks and suspends the hold, and a lethal hit on the last assist step wins over a revival");
    p.hp=3;settings=true;g.invulnerable=0;
    Hurt(0,nullptr);CHECK(p.hp==2 && g.invulnerable==60);
    step(60);CHECK(settings && !g.invulnerable);
    Hurt(1,args);step();
    CHECK(!settings && P2Down() && !p.hp);
    lead(90,a);CHECK(!P2Down() && p.hp==2 && g.invulnerable==120);
    puts("PASS personal settings do not grant immunity or extend invulnerability and close when a teammate needs help");
    p.hp=0;p.energy=1;step();step(720);
    CHECK(NativeDeathActive() && !one.hp && !p.hp);
    Reset();live=false;one.hp=1;step(1,start);step();
    CHECK(Active() && !Reviving() && !NativeDeathActive() && one.hp==1 && p.hp==1);
    CHECK(p.energy==30 && g.invulnerable>0 && std::abs(one.x-two.x)<=16);
    step(750);CHECK(Active() && p.hp==1 && !Reviving() && one.hp==1);
    Reset();live=false;one.hp=3;p.hp=0;p.energy=53;p.x=float(one.x+95);p.y=float(one.y);
    step(1,start);step();
    CHECK(p.hp==1 && p.energy==53 && !Reviving() && std::abs(one.x-two.x)<=16);
    puts("PASS native Game Over reload and old zero-HP profiles recover one heart beside a living host without another wipe");
    g.invulnerable=0;Hurt(1,args);CHECK(!p.hp);
    report.connected=false;Tick(&one);CHECK(Active() && !p.hp);
    step(1,0,0,0,false);CHECK(P2Down() && Active() && RescueState().missing);
    step();CHECK(P2Down() && !RescueState().missing && !p.hp);
    lead(60,a);CHECK(RescueState().assisted>.65);
    const auto left=g.rescue.remaining;
    step(2,0,0,0,false);CHECK(RescueState().missing && !RescueState().assisted && Active());
    step();CHECK(P2Down() && !p.hp && g.rescue.remaining<left);
    lead(90,a);CHECK(!Reviving() && p.hp==2 && one.hp==3);
    puts("PASS unplug on the lethal frame or mid-hold preserves the original rescue timer and requires a fresh hold");
    {
        constexpr unsigned leave=XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK;
        p.hp=0;step();lead(60,a);
        const auto remaining=g.rescue.remaining;
        step(1,leave,0,0,true,0,0,a);
        CHECK(P2Down() && !g.rescue.abort && g.rescue.progress==61*unit && g.rescue.remaining==remaining-unit);
        lead(29,a);CHECK(!Reviving() && !NativeDeathActive() && p.hp==2);
        one.hp=0;report.down=leave;report.pressed=XINPUT_GAMEPAD_B;Tick(&one);
        CHECK(Active());step();CHECK(P1Down());
        for(int i=0;i<60;++i) step(1,leave);
        CHECK(P1Down() && !g.rescue.abort && g.rescue.remaining==11*kSecond);
        step();step(90,a);CHECK(!Reviving() && one.hp==2);
        g.invulnerable=0;Hurt(1,args);CHECK(!p.hp);
        report.down=leave;report.pressed=XINPUT_GAMEPAD_B;Tick(&one);CHECK(Active());
        step(1,leave);CHECK(P2Down());step(1,0,0,0,false);CHECK(g.rescue.missing);
        live=false;step(5,0,0,0,false);CHECK(P2Down() && !NativeDeathActive());
        step(1,leave);CHECK(P2Down() && live && !g.rescue.abort);
        room=14;live=false;step(60,0,0,0,false);
        CHECK(P2Down() && g.rescue.missing && g.room==14 && live && g.rescue.remaining<11*kSecond);
        step();lead(90,a);CHECK(!Reviving() && p.hp==2);
        room=yyc::kRoomGame;one.hp=3;step();
        puts("PASS Select+B cannot abort, renew or skip an assist; unplug during a room change keeps the timer running");
        auto& pin=couch_items::pinned;
        pin=true;room=14;step();CHECK(pin && Active());
        room=yyc::kRoomGame;step();CHECK(pin && Active());
        step(1,start|XINPUT_GAMEPAD_BACK);CHECK(pin && Active());
        step(1,0);step(1,leave);CHECK(pin && !Active());
        step(1,start);CHECK(pin && Active());
        step(1,0,0,0,false);CHECK(pin && !Active());
        Reset();CHECK(!pin);
        step(1,start);pin=true;room=9;step();CHECK(pin && !Active());
        room=yyc::kRoomGame;step(16);CHECK(pin && Active());
        p.hp=0;one.hp=0;step();CHECK(NativeDeathActive() && pin);
        one.hp=3;step();CHECK(pin && p.hp==1);
        step(1,leave);CHECK(!Active() && pin);
        slot=2;step();CHECK(!pin && !Active());
        step(1,start);pin=true;slot=3;step();CHECK(!pin && !Active());
        step(1,start);pin=true;slot=-1;step();CHECK(!pin && !Active());
        step(1,start);CHECK(!Active());
        slot=3;step(1,start);pin=true;room=13;step();CHECK(!pin && !Active());
        room=yyc::kRoomGame;step(1,start);CHECK(Active());
        puts("PASS recipe pins survive room changes, defeat, leave and unplug; title, invalid world and slot changes clear them");
    }
    {
        constexpr unsigned rollNow=couch_input::kLT|XINPUT_GAMEPAD_X;
        one.hp=0;p.energy=60;step();
        step(1,rollNow,-1);CHECK(P1Down() && g.dodge.frames && p.energy==56);
        step(11,a);CHECK(!g.dodge.frames && !g.rescue.progress);
        step(50);step(1,a|rollNow);
        CHECK(!g.dodge.frames && g.rescue.progress==unit && p.energy==56);
        step(89,a);CHECK(!P1Down() && one.hp==2 && p.energy==56);
        one.hp=3;one.x=660;one.y=640;Regroup(&one,660,640,Screen(&one,660,640));step();
        puts("PASS a survivor can dodge toward P1 but cannot roll and charge an assist in the same step");
    }
    {
        one.hp=0;p.energy=60;step();
        const auto x=two.x;
        step(8,XINPUT_GAMEPAD_B,-1);
        CHECK(P1Down() && !g.recall && !g.rescue.progress && std::abs((x-two.x)-8*2*1.18)<.01);
        CHECK(std::abs(60-p.energy-couch_perks::WalkCost(float(x-two.x),true))<.001);
        step();step(90,a);CHECK(!P1Down() && !BlockRescueA() && one.hp==2);
        one.hp=-4;step();step(30,a);CHECK(P1Down());
        room=14;p.hp=0;live=false;step();
        CHECK(NativeDeathActive() && !BlockRescueA() && one.hp==-4 && !timer);
        room=15;step(5);CHECK(NativeDeathActive() && one.hp==-4 && !p.hp);
        one.hp=3;room=yyc::kRoomGame;step();
        CHECK(!NativeDeathActive() && !P2Down() && one.hp==3 && p.hp==1 && live);
        one.hp=-2;step();step(30,a);CHECK(P1Down());
        room=16;one.id=11;one.hp=3;live=false;step();
        CHECK(!Reviving() && !NativeDeathActive() && !BlockRescueA() && one.hp==3);
        room=yyc::kRoomGame;one.id=1;step();
        CHECK(!Reviving() && !NativeDeathActive() && one.hp==3);
        puts("PASS sprint during rescue, one defeat on map transition, and fresh player health after respawn or replacement");
    }
    auto place=[&](yyc::CInstance& obj,double dx,double dy){
        obj.x=two.x+dx;obj.y=two.y+dy;obj.hp=20;
    };
    auto strike=[&](){actor::Strike(&one,&two,float(two.x),float(two.y),1,0);};
    p.tool=121;step();
    target=resource=true;
    hits=0;place(mob,16,0);place(rock,13,0);
    extraCount=3;
    place(extras[0],14,13);place(extras[1],14,-13);place(extras[2],-12,0);
    strike();
    CHECK(hits==3 && mob.hp==17 && extras[0].hp==17 && extras[1].hp==17);
    CHECK(rock.hp==20 && extras[2].hp==20 && actor::arc.frames==5);
    actor::DrawShot();step(5);CHECK(!actor::arc.frames);
    place(extras[3],28,0);place(extras[4],24,18);extraCount=5;
    strike();CHECK(hits==7 && extras[2].hp==20 && rock.hp==20);
    extraCount=2;removeOnHit=5;
    strike();CHECK(hits==9 && depth==0 && extras[0].hp==14 && !yyc::FindInstance(5));
    puts("PASS directional sword cone, four-hit limit, unique targets, losing a target mid-swing and arc expiry");
    extras[0].id=5;damage=11;
    for(int cause=1;cause<=4;++cause) {
        hits=0;interruptHit=cause;
        place(mob,16,0);place(extras[0],14,13);place(extras[1],14,-13);
        strike();
        CHECK(hits==1 && mob.hp==17 && extras[0].hp==20 && extras[1].hp==20 && depth==0);
        CHECK(!live || damage==11);
        hostAlive=live=true;menu=replaced=false;damage=11;interruptHit=0;
    }
    puts("PASS sword stops on host removal or replacement, native menu or P2 loss and restores only a live P2's damage");
    combatState=2;hits=0;place(mob,16,0);strike();
    CHECK(hits==3 && mob.hp==16 && extras[0].hp==16 && extras[1].hp==16 && damage==11);
    combatState=1;strike();CHECK(mob.hp==13 && damage==11);
    skillCount=52;combatState=2;strike();CHECK(mob.hp==10 && damage==11);
    skillCount=64;extraCount=0;
    p.tool=126;actor::Equip(&one,0);strike();CHECK(mob.hp==7 && damage==11);
    p.tool=118;actor::Equip(&one,0);strike();CHECK(mob.hp==1 && damage==11);
    combatState=0;damage=0;
    puts("PASS shared Combat adds one per hit to sword, bow and pick, ignoring unlearned and truncated skill lists");
    extraCount=0;hits=0;place(mob,26,0);place(rock,14,0);
    gear[1]=284;p.tool=284;actor::Equip(&one,0);
    strike();CHECK(mob.hp==11 && rock.hp==11 && hits==2);
    gear[1]=304;p.tool=304;actor::Equip(&one,0);
    barrier=two.x+20;strike();CHECK(mob.hp==11 && rock.hp==1 && hits==3);
    barrier=0;gear[1]=121;p.tool=121;actor::Equip(&one,0);
    strike();CHECK(rock.hp==1 && hits==4);
    puts("PASS cosmic and nuclear swords cut resources, ordinary swords leave resources alone, walls block hits");
    place(mob,11,0);barrier=two.x+9;
    auto blocked=actor::Trace(&two,two.x,two.y,1,0);
    CHECK(blocked.blocked && !blocked.target);
    place(mob,12,0);barrier=two.x+10;
    blocked=actor::Trace(&two,two.x,two.y,1,0);
    CHECK(blocked.blocked && !blocked.target);
    home::Config().friendly=1;one.x=two.x+13;one.y=two.y;
    strike();CHECK(one.hp==3);
    barrier=0;
    actor::Aim(&two,float(two.x),float(two.y),1,0,true);
    CHECK(actor::preview.danger && !actor::preview.target);
    strike();CHECK(one.hp==2);
    target=resource=false;home::Config().friendly=0;
    puts("PASS arrows stop at thin barriers and blocked radius hits, melee friendly warning and wall protection");
    hearts=8;Stats(&one);CHECK(p.hpMax==8);
    p.hp=5;Stats(&one);CHECK(p.hp==5);
    hearts=9;Stats(&one);CHECK(p.hp==6 && p.hpMax==9);
    hearts=1e40;Stats(&one);CHECK(p.hpMax==9 && p.hp==6);
    hearts=9;home::Config().progression=0;Stats(&one);CHECK(p.hpMax==4);
    home::Config().progression=1;Stats(&one);CHECK(std::abs(p.hp-6)<.01);
    p.hp=0;hearts=10;Stats(&one);CHECK(p.hp==0 && p.hpMax==10);
    p.hp=10;
    puts("PASS shared heart upgrades preserve missing hearts, ignore malformed values and cannot revive anyone");
    target=true;place(mob,0,0);g.invulnerable=0;
    actor::EnemyContact(&rock,&two,0,nullptr);
    actor::EnemyContact(&mob,&one,0,nullptr);
    ++depth;actor::EnemyContact(&mob,&two,0,nullptr);--depth;
    mob.x+=3;actor::EnemyContact(&mob,&two,0,nullptr);mob.x-=3;
    mob.hp=0;actor::EnemyContact(&mob,&two,0,nullptr);mob.hp=15;
    CHECK(p.hp==10);
    auto slam=yyc::Real(2);yyc::RValue* slamArgs[]={&slam};
    actor::EnemyContact(&mob,&two,1,slamArgs);
    actor::EnemyContact(&mob,&two,1,slamArgs);
    CHECK(p.hp==8 && one.hp==2 && g.invulnerable==60);
    puts("PASS P2 enemy contact routes only live, touching attacks and suppresses duplicate damage");
    target=false;g.invulnerable=0;
    p.energy=70;g.frames=0;
    constexpr unsigned evade=couch_input::kLT|XINPUT_GAMEPAD_X;
    const auto startX=two.x;
    ammo=10;p.tool=126;g.aimX=-1;g.aimY=0;
    step(1,evade,1);CHECK(g.dodge.frames==9 && p.energy==66 && ammo==10 && two.x==startX+4);
    Hurt(1,slamArgs);CHECK(p.hp==8);
    step(5,XINPUT_GAMEPAD_X,-1);CHECK(g.dodge.frames==4 && two.x>startX+16);
    step(1,XINPUT_GAMEPAD_X);Hurt(1,slamArgs);CHECK(p.hp==6);
    step(8,XINPUT_GAMEPAD_X);CHECK(!g.dodge.frames && two.x==startX+24 && ammo==10);
    CHECK(g.aimX==1 && g.aimY==0 && facing==1 && aimX==two.x+23);
    step();step(1,evade,1);CHECK(!g.dodge.frames && p.energy<=66 && p.energy>65.9f && ammo==10);
    step(1);step(1,XINPUT_GAMEPAD_X);CHECK(ammo==9);
    puts("PASS LT + X evades for six steps, locks direction, costs energy once and consumes held X without firing");
    step(60);const auto wallStart=two.x;
    barrier=two.x+9;step(10,evade,1);
    CHECK(two.x<=wallStart+6 && two.x>wallStart);barrier=0;
    step(50);water=true;const auto waterStart=two.x;
    step(9,evade,1);CHECK(two.x==waterStart);water=false;
    step(50);p.energy=1;step(1,evade);CHECK(!g.dodge.frames && ammo==9);
    p.energy=70;step(1,evade,1);CHECK(g.dodge.frames);
    bag=true;step();CHECK(!g.dodge.frames);bag=false;
    step(50);const auto x0=two.x,y0=two.y;
    step(9,evade,1,-1);CHECK(std::abs(std::hypot(two.x-x0,two.y-y0)-24)<.01);
    puts("PASS evasion respects walls, water, low energy, private menus and normalized diagonal speed");
    g.invulnerable=0;Hurt(1,args);CHECK(!p.hp);
    one.x=two.x+65;one.y=two.y;
    constexpr unsigned recall=couch_input::kLT | XINPUT_GAMEPAD_B;
    step(70,recall);step();CHECK(!g.recall && !p.hp);
    step(89,recall);CHECK(g.recall==89*unit && !p.hp && std::abs(one.x-two.x)>50);
    step(1,recall);CHECK(!p.hp && !g.recall && !g.rescue.progress && std::abs(one.x-two.x)<=16);
    barrier=(two.x+one.x)/2;
    lead(90,a);CHECK(!p.hp && !g.rescue.progress);
    barrier=0;step();lead(89,a);CHECK(!p.hp);lead(1,a);CHECK(p.hp==5);
    puts("PASS held downed recall requires uninterrupted input and an ordinary unobstructed nearby revive");
    step(610);one.hp=-1;step();CHECK(P1Down());
    Hurt(1,args);CHECK(!p.hp);
    step();CHECK(!P1Down() && one.hp==-1 && !timer && g.rescue.failed);
    step(20);CHECK(!p.hp && one.hp==-1);
    one.x+=100;one.hp=2;step();
    CHECK(!g.rescue.failed && !g.returnAfterDeath && p.hp==1 && std::abs(one.x-two.x)<=16);
    step(89);CHECK(p.hp==1 && Active() && live && !Reviving());
    puts("PASS a double knockdown returns the fatal hit, waits for real host recovery and regroups without a second wipe");
    target=true;p.tool=121;actor::Equip(&one,0);
    for(int degrees=0;degrees<360;++degrees) {
        const auto angle=degrees*.017453292519943295;
        const float u=float(std::cos(angle)),v=float(std::sin(angle));
        const auto x=float(two.x),y=float(two.y);
        place(mob,31*u,31*v);hits=0;
        actor::Strike(&one,&two,x,y,u,v);CHECK(hits==1 && mob.hp==17);
        actor::Strike(&one,&two,x,y,-u,-v);CHECK(hits==1);
        place(mob,37*u,37*v);
        actor::Strike(&one,&two,x,y,u,v);CHECK(hits==1);
    }
    target=false;
    puts("PASS 360 aim directions distinguish in-cone, behind and out-of-reach enemies");
    one.hp=0;p.tool=126;ammo=5;
    actor::Equip(&one,0);step();CHECK(P1Down());
    barrier=(one.x+two.x)/2;
    step(90,a|rt);CHECK(!g.rescue.progress && P1Down() && ammo==5);
    barrier=0;step();step(90,a|rt);CHECK(!P1Down() && ammo==5 && one.hp==5);
    puts("PASS rescue cannot cross a wall and holding RT through a successful rescue does not spend an arrow");
    one.hp=-2;one.x+=120;step();CHECK(P1Down());
    step(60,recall);CHECK(g.recall==60*unit);step();CHECK(!g.recall);
    step(30,recall);step(1,0,0,0,false);CHECK(!g.recall && g.rescue.missing);
    step(89,recall|a|rt);CHECK(g.recall==89*unit && !g.rescue.progress && ammo==5);
    step(1,recall|a|rt);CHECK(!g.recall && !g.rescue.progress && std::abs(one.x-two.x)<=16);
    CHECK(P1Down() && g.rescue.remaining==(720-182)*unit && ammo==5);
    step();step(89,a);CHECK(P1Down() && RescueState().assisted>.98 && RescueState().timeLeft<1);step(1,a);CHECK(!P1Down());
    puts("PASS P1 rescue recall resets on release and disconnect, consumes time and requires a separate nearby assist");
    one.hp=-2;step();CHECK(P1Down());
    room=16;failCreate=true;step();CHECK(P1Down() && g.rescue.abort && !live);
    step();CHECK(NativeDeathActive() && one.hp==-2 && !live);
    failCreate=false;room=yyc::kRoomGame;one.hp=2;step();
    CHECK(!NativeDeathActive() && live && !Reviving());
    puts("PASS missing dungeon actor restores the original fatal hit and waits for a verified native respawn");
    const int before=stopped;
    bag=captured=inspecting=true; one.hp=0;p.hp=0; step(3);
    CHECK(NativeDeathActive() && !bag && !inspecting && !captured && stopped==before+1 && one.hp==0);
    one.hp=2;step(); CHECK(!NativeDeathActive() && live);
    puts("PASS simultaneous party defeat releases panels, controller tester and cameras exactly once");
    int lost=invalidated;
    removeActor=1;step(); CHECK(!hostAlive && invalidated==++lost);
    hostAlive=true;removeActor=2;step(); CHECK(!live && invalidated==++lost);
    removeActor=0;step();CHECK(live && Active());
    puts("PASS removal of either actor during a menu event stops the frame before stale view or player access");

    home::vitals::Progress(1280,720,false,p.level,p.xp,1,2);
    CHECK(gui::caption=="team xp");
    home::Config().progression=0;p.level=1;p.xp=8;target=true;
    mob.hp=1;actor::Damage(&two,3,1);
    CHECK(p.level==2 && p.xp==1);
    home::vitals::Progress(1280,720,true,p.level,p.xp,1,2);
    CHECK(gui::caption=="p2 level 2  [1/20]");
    const double originalY=gui::lastY;
    home::vitals::Progress(1280,720,true,p.level,p.xp,1,2,true);
    CHECK(gui::lastY>originalY && gui::lastY>82);
    gui::caption.clear();home::vitals::Progress(1280,720,false,p.level,p.xp,1,2,true);
    CHECK(gui::caption.empty());
    puts("PASS unspent skills keep the native banner clear in both progression modes");
    step();CHECK(p.energyMax==102);
    puts("PASS personal XP carries the remainder into the new threshold and updates stamina without a shared skill award");
    mob.hp=10;p.level=100;p.xp=0;actor::Damage(&two,3,1);
    home::vitals::Progress(1280,720,true,p.level,p.xp,1,2);
    CHECK(gui::caption=="p2 level 100  max" && p.xp==0);
    home::Config().progression=1;step();CHECK(p.level==7 && p.xp==42);
    puts("PASS personal level cap, max label and immediate return to the native XP source");

    constexpr int hands[]={139,140,141,142,290,291,292,307};
    constexpr int feet[]={135,136,137,138,293,294,295,308};
    int lastPeriod=27;nativePeriod=-1;
    for(int i=0;i<8;++i) {
        gear[0]=114;gear[1]=hands[i];gear[2]=feet[i];gear[3]=139;
        auto equipped=couch_tools::Read(&one,false);
        CHECK(equipped.gloves==i+1 && equipped.boots==i+1);
        p.tool=114;actor::Equip(&one,0);
        CHECK(actor::Period()<lastPeriod && actor::Period()>=6);
        lastPeriod=actor::Period();
    }
    gear[0]=175;gear[1]=176;gear[2]=177;gear[3]=178;
    auto passives=couch_tools::Read(&one,false);
    CHECK(passives.wings && passives.shield && passives.quiver && passives.fairy);
    passives.Passive(307.5);passives.Passive(HUGE_VAL);passives.Passive(-1);
    CHECK(!passives.gloves && !passives.boots);
    gear[0]=114;gear[1]=121;gear[2]=126;gear[3]=-4;
    nativePeriod=27;p.tool=114;actor::Equip(&one,0);CHECK(actor::Period()==27);
    puts("PASS all glove and boot tiers, strongest equipped bonus only, artifacts, invalid gear and base pick cadence");
    target=true;resource=false;extraCount=0;place(mob,16,0);
    wrath=.25;combatState=2;strike();CHECK(mob.hp==17.75);
    p.tool=121;actor::Equip(&one,0);strike();CHECK(mob.hp==13.5);
    p.tool=126;actor::Equip(&one,0);strike();CHECK(mob.hp==10.25);
    combatState=0;wrath=HUGE_VAL;strike();CHECK(mob.hp==8.25);
    wrath=-4;strike();CHECK(mob.hp==6.25);wrath=0;
    puts("PASS permanent spirit orb quarter damage stacks with Combat across tools and rejects invalid values");
    gear[3]=176;ammo=0;checks=0;actor::Equip(&one,0);
    CHECK(actor::AttackReady(&one) && !ammo && !checks);
    gear[3]=-4;actor::Equip(&one,0);CHECK(!actor::AttackReady(&one) && checks==1);
    gear[3]=176;actor::Equip(&one,0);CHECK(actor::AttackReady(&one) && checks==1);
    for(int i=0;i<8;++i)actor::Step();
    gear[3]=-4;actor::Equip(&one,0);ammo=2;
    puts("PASS quiver fires on an empty backpack, bypasses retry and leaves arrow stock untouched");
    gear[3]=176;
    CHECK(actor::AttackReady(&one) && checks==1 && ammo==2);
    gear[3]=-4;
    CHECK(actor::AttackReady(&one) && checks==2 && ammo==1);
    gear[2]=287;
    CHECK(!actor::AttackReady(&one) && p.tool==287 && checks==2 && ammo==1);
    gear[2]=126;
    CHECK(!actor::AttackReady(&one) && p.tool==126 && checks==2 && ammo==1);
    menu=true;CHECK(!actor::AttackReady(&one) && checks==2 && ammo==1);menu=false;ammo=2;
    puts("PASS bow tier changes do not spend arrows and live Quiver ownership controls the next shot");
    {
        const auto savedOne=one;
        const auto hp=p.hp;
        const int difficulty=home::Config().difficulty;
        traceMode=true;extraCount=0;ballistics=2;hits=0;
        home::Config().friendly=1;one.hp=3;p.hp=3;
        target=true;place(mob,96,0);
        auto sight=[&](){actor::Aim(&two,float(two.x),float(two.y),1,0,true,true);};
        one.x=two.x+60;one.y=two.y+16;
        actor::preview={};sight();
        CHECK(actor::preview.danger && actor::preview.cx==one.x && actor::preview.cy==one.y-5);
        CHECK(actor::AttackReady(&one));strike();CHECK(one.hp==2);
        one.y=two.y-16;sight();CHECK(actor::preview.danger && actor::preview.cy==one.y-5);
        one.y=two.y+30;sight();CHECK(!actor::preview.danger);
        one.y=two.y;one.hp=3;
        ballistics=0;place(mob,24,0);sight();CHECK(!actor::preview.danger);
        gear[2]=287;p.tool=287;actor::Equip(&one,0);
        sight();CHECK(actor::preview.danger && actor::preview.cx==one.x);
        CHECK(actor::AttackReady(&one));strike();CHECK(one.hp==2);
        barrier=two.x+40;one.hp=3;actor::preview={};sight();
        CHECK(actor::preview.cx!=one.x);strike();CHECK(one.hp==3);barrier=0;
        puts("PASS ally warnings follow both volley flanks and piercing arrows, respecting enemies and walls");
        one.hp=1;actor::FriendlyHit(&one);CHECK(one.hp==1);
        one.hp=1.5;actor::FriendlyHit(&one);CHECK(one.hp==1.5);
        p.hp=1;g.invulnerable=0;g.dodge.frames=0;hasFairy=true;roll=99;
        home::Config().difficulty=2;one.x=two.x-10;one.y=two.y;
        actor::swinging=false;hostSwing=true;
        actor::FriendlySwing(&one,10,0);
        CHECK(p.hp==1 && !g.invulnerable && hasFairy);
        p.hp=1.5f;actor::swinging=false;
        actor::FriendlySwing(&one,10,0);CHECK(p.hp==1.5f && !g.invulnerable && hasFairy);
        p.hp=2;actor::swinging=false;
        actor::FriendlySwing(&one,10,0);CHECK(p.hp==1 && g.invulnerable && hasFairy);
        puts("PASS friendly fire cannot down either player or consume a fairy, including on hard difficulty");
        hostSwing=false;actor::swinging=false;hasFairy=false;g.invulnerable=0;
        home::Config().friendly=0;home::Config().difficulty=difficulty;
        one=savedOne;p.hp=hp;gear[2]=126;p.tool=126;actor::Equip(&one,0);ammo=2;
    }
    traceMode=true;extraCount=2;ballistics=2;hits=0;
    place(mob,64,0);place(extras[0],62,-17);place(extras[1],62,17);
    CHECK(actor::AttackReady(&one));strike();
    CHECK(hits==3 && ammo==1 && mob.hp==18 && extras[0].hp==18 && extras[1].hp==18);
    CHECK(actor::flanks[0].frames==6 && actor::flanks[1].frames==6);
    actor::DrawShot();
    for(int i=0;i<6;++i)actor::Step();
    CHECK(!actor::flanks[0].frames && !actor::flanks[1].frames);
    place(mob,8,0);strike();CHECK(hits==4 && mob.hp==18);
    barrier=two.x+18;place(mob,64,0);strike();CHECK(hits==4);
    barrier=0;ballistics=1;strike();CHECK(hits==5 && mob.hp==18);
    puts("PASS Ballistics emits three lanes per paid arrow, clips at walls and avoids hitting a wide target three times");
    ballistics=2;interruptHit=2;strike();CHECK(menu && hits==6);
    menu=false;interruptHit=0;ballistics=0;
    gear[2]=287;p.tool=287;actor::Equip(&one,0);
    place(mob,16,0);place(extras[0],36,0);place(extras[1],72,0);
    barrier=two.x+50;strike();
    CHECK(hits==8 && mob.hp==12 && extras[0].hp==12 && extras[1].hp==20);
    barrier=0;gear[2]=126;p.tool=126;actor::Equip(&one,0);
    strike();CHECK(hits==9 && mob.hp==10 && extras[0].hp==12);
    traceMode=false;extraCount=0;
    puts("PASS cosmic bow pierces distinct enemies up to the wall, ordinary arrows stop and native menus end the volley");
    gear[3]=177;p.tool=114;actor::Equip(&one,0);renewal=2;
    p.hpMax=5;p.hp=2;p.energyMax=80;p.energy=60;
    roll=29;place(mob,15,0);mob.hp=2;strike();CHECK(p.hp==2 && p.energy==60);
    strike();CHECK(p.hp==3 && p.energy==68);
    roll=30;mob.hp=1;strike();CHECK(p.hp==3 && p.energy==76);
    roll=0;mob.hp=1;strike();CHECK(p.hp==4 && p.energy==80);
    p.energy=40;target=false;resource=true;place(rock,15,0);rock.hp=1;strike();
    CHECK(p.hp==4 && p.energy==40);
    renewal=1;gear[3]=-4;actor::Equip(&one,0);target=true;resource=false;mob.hp=1;strike();
    CHECK(p.hp==4 && p.energy==40);
    puts("PASS Renewal and Vampyr Wings only pay for enemy kills, respect caps and stop on gear removal");
    nativePeriod=13.5;gear[0]=115;gear[3]=307;p.tool=115;actor::Equip(&one,0);
    CHECK(actor::Period()==14 && actor::AttackEnergy()==.35f);
    place(mob,16,0);wrath=.75;strike();CHECK(mob.hp==17.75);
    overriddenBase=4.25;strike();CHECK(mob.hp==12.75);
    overriddenBase=HUGE_VAL;strike();CHECK(mob.hp==10.5);
    overriddenBase=wrath=0;
    p.tool=121;actor::Equip(&one,0);CHECK(actor::AttackEnergy()==.25f);
    p.tool=126;actor::Equip(&one,0);CHECK(actor::AttackEnergy()==0);
    puts("PASS read live damage for selected weapon, quarter-point bonus, shared attack speed and action costs");
    gearCopies=0;gear[3]=120;actor::Equip(&one,1);CHECK(gearCopies==1);
    CHECK(p.tool==120 && actor::AttackEnergy()==0 && actor::Period()>=20);
    actor::Equip(&one,1);CHECK(p.tool==115);
    actor::Equip(&one,-1);CHECK(p.tool==120);
    const int lastHits=hits,lastAmmo=ammo;
    for(int id:{120,187,188,189,190}) {
        gear[3]=id;actor::Equip(&one,0);
        CHECK(p.tool==id && actor::AttackReady(&one));
        actor::Aim(&two,31,34,1,0,true);
        CHECK(actor::preview.cx==24 && actor::preview.cy==40 && !actor::preview.target);
        actor::DrawShot();strike();CHECK(dugWith==id);
    }
    CHECK(gearCopies==6);
    room=14;CHECK(!actor::AttackReady(&one));strike();actor::Aim(&two,31,34,1,0,true);
    CHECK(!actor::preview.updated && digs==5 && hits==lastHits && ammo==lastAmmo);
    puts("PASS five shovel tiers, wraparound, controller dig cell, one ground action per strike and no dungeon or combat fallthrough");
    room=yyc::kRoomGame;
    traceMode=true;barrier=0;p.energy=60;ballistics=2;ammo=0;hits=0;checks=0;
    home::Config().friendly=0;
    auto rod=[&](int id){gear[3]=p.tool=id;actor::Equip(&one,0);CHECK(p.tool==id);};
    gear[0]=114;gear[1]=181;gear[2]=196;gear[3]=197;p.tool=181;actor::Equip(&one,0);
    CHECK(p.tool==196);actor::Equip(&one,1);CHECK(p.tool==197);
    actor::Equip(&one,1);CHECK(p.tool==114);
    gear[1]=gear[2]=-4;rod(181);
    gear[3]=-4;CHECK(!actor::AttackReady(&one) && p.tool==114);
    rod(181);p.energy=.4f;CHECK(!actor::AttackReady(&one));
    p.energy=58;room=24;CHECK(!actor::AttackReady(&one));
    strike();CHECK(!hits);
    room=16;menu=true;CHECK(!actor::AttackReady(&one));menu=false;
    room=16;CHECK(actor::AttackReady(&one) && actor::AttackEnergy()==.5f && actor::Period()==24);
    rod(182);CHECK(actor::AttackEnergy()==.75f && actor::Period()==36);
    gear[1]=179;CHECK(actor::AttackReady(&one) && actor::Period()==14);gear[1]=-4;
    puts("PASS rods cycle by element, revalidate ownership and honor energy, interior and Magic Scepter gates");
    target=true;place(mob,52,0);extraCount=2;place(extras[0],52,-14);place(extras[1],52,14);
    rod(182);actor::Aim(&two,float(two.x),float(two.y),1,0,true);
    CHECK(actor::preview.target==3 && !mobIce && hits==0);
    strike();CHECK(mob.hp==18 && mobIce==90 && !mobFire && hits==1);
    rod(183);strike();CHECK(mob.hp==16 && mobFire==90 && hits==2);
    mobIce=240;rod(182);strike();CHECK(mobIce==240 && hits==3);
    noStatus=true;mobFire=0;rod(183);strike();CHECK(hits==4 && !mobFire);noStatus=false;
    puts("PASS independent elemental aim, optional burn and freeze timers, longer effects preserved, no Ballistics doubling");
    {
        const auto savedOne=one;
        home::Config().friendly=1;one.x=two.x+30;one.y=two.y-8;one.hp=3;
        rod(183);actor::Aim(&two,float(two.x),float(two.y),1,0,true);
        CHECK(!actor::preview.danger);
        rod(197);actor::Aim(&two,float(two.x),float(two.y),1,0,true);
        CHECK(actor::preview.danger && actor::preview.cx==one.x);strike();CHECK(one.hp==2);
        one=savedOne;home::Config().friendly=0;
        puts("PASS upgraded rod warning catches a teammate on the flank, base rod remains a single ray");
    }
    for(int id:{195,196,197}) {
        rod(id);CHECK(actor::AttackReady(&one));hits=0;strike();actor::DrawShot();
        CHECK(hits==3 && actor::flanks[1].frames==6 && !ammo && !checks);
        barrier=two.x+12;strike();CHECK(hits==3);barrier=0;
    }
    place(mob,8,0);hits=0;strike();CHECK(hits==1);
    puts("PASS Meteor Storm and Blizzard fire three rays, respect walls, spend no arrows and hit once per enemy");
    extraCount=0;target=false;hits=0;place(puzzle,55,0);
    rod(181);puzzleKind=175;strike();CHECK(charge==30 && !hits);
    for(int kind:{193,194}) {puzzleKind=kind;charge=0;strike();CHECK(charge==1);}
    rod(182);puzzleKind=151;strike();CHECK(frozen==90 && !hits);
    rod(183);
    for(int kind:{178,209}) {
        puzzleKind=kind;burning=0;frozen=0;strike();CHECK(!burning);
        frozen=30;barrier=two.x+45;strike();CHECK(!burning);barrier=0;
        strike();CHECK(burning==90 && frozen==30);
    }
    burning=0;doorFrozen=false;strike();CHECK(!burning && frozen==30);
    doorFrozen=true;
    burning=0;target=true;place(mob,24,0);strike();CHECK(!burning && hits==1);
    puzzleKind=0;traceMode=false;ballistics=0;
    puts("PASS rods reach the closest eligible puzzle timer without crossing walls or enemies or awarding loot");
    target=false;traceMode=true;
    for(int kind:{75,153}) {
        puzzleKind=kind;frozen=180;burning=0;room=14;
        strike();CHECK(frozen==180 && !burning);
        room=16;barrier=two.x+24;strike();CHECK(frozen==180);barrier=0;
        noStatus=true;strike();CHECK(frozen==180);noStatus=false;
        rod(182);strike();CHECK(frozen==180);
        rod(195);strike();CHECK(frozen==90 && !burning);
        rod(183);strike();CHECK(frozen==0 && !burning);
        strike();CHECK(frozen==0 && !burning);
    }
    puzzleKind=0;traceMode=false;
    puts("PASS two unobstructed fire impacts thaw Crystal Cave key and small chest, with no free unlock or hits in other rooms");
    target=true;resource=false;extraCount=0;room=16;
    gear[1]=p.tool=121;actor::Equip(&one,0);
    mobWidth=22;mobHeight=28;
    for(int boss:{27,32,34,36,41,42,45}) {
        mobKind=boss;hits=0;place(mob,49,12);
        strike();CHECK(mob.hp==17 && hits==1);
        barrier=two.x+15;strike();CHECK(mob.hp==17 && hits==1);barrier=0;
        mobHidden=true;strike();CHECK(mob.hp==17 && hits==1);mobHidden=false;
        place(mob,60,12);strike();CHECK(mob.hp==20 && hits==1);
        place(mob,-49,12);strike();CHECK(mob.hp==20 && hits==1);
    }
    puts("PASS seven boss classes use live melee contact mask and respect aim, visibility, range and dungeon walls");
    mobKind=36;place(mob,49,12);hits=0;
    barrier=two.x+38;
    strike();CHECK(mob.hp==17 && hits==1);
    barrier=two.x+15;
    strike();CHECK(mob.hp==17 && hits==1);
    barrier=0;
    puts("PASS a dungeon sword can hit the boss mask when a wall blocks only the boss's origin");
    mobKind=36;place(mob,51,9);
    balance::fight.Begin(balance::presets[2],room,true);
    balance::meter.Step(true,true,2,balance::presets[2]);
    strike();CHECK(mob.hp==17);
    balance::fight.Hit(1,mob.id,mobKind,&mob,20,17);
    strike();CHECK(mob.hp==15);
    actor::Damage(&two,mob.id,3,false,false);CHECK(mob.hp==12);
    resource=true;rock.hp=10;actor::Damage(&two,rock.id,3);CHECK(rock.hp==7);resource=false;
    CHECK(balance::meter.sample.hits==2 && balance::meter.sample.damage==5);
    CHECK(balance::meter.sample.scaled[1]==1 && balance::meter.sample.bossHits[1]==2);
    CHECK(balance::meter.sample.bossDamage[1]==5 && !balance::meter.sample.bossDamage[0]);
    balance::End();
    strike();CHECK(mob.hp==9);
    puts("PASS P2 melee adapts to team hits while ranged damage and resources stay outside the sample");
    mobKind=36;place(mob,51,9);extraCount=2;hits=0;
    place(extras[0],14,10);place(extras[1],14,-10);
    strike();CHECK(hits==3 && mob.hp==17 && extras[0].hp==17 && extras[1].hp==17);
    extraCount=0;hits=0;
    mobWidth=0;mobHeight=0;place(mob,15,0);immune=true;
    const auto oldHarvest=harvested;
    const auto oldXp=p.xp;
    strike();CHECK(!hits && mob.hp==20 && harvested==oldHarvest && p.xp==oldXp);
    immune=false;mob.hp=1;strike();strike();CHECK(mob.hp<=0 && hits==1 && harvested==oldHarvest+1);
    puts("PASS adds cannot hide a nearby boss from a sword and native immunity or defeat yields no duplicate damage or reward");
    rod(195);place(mob,8,0);hits=0;mobFire=0;traceMode=true;
    mobHidden=true;strike();CHECK(!hits && !mobFire && mob.hp==20);mobHidden=false;
    mobKind=22;strike();CHECK(!hits && !mobFire && mob.hp==20);
    mobKind=41;strike();CHECK(hits==1 && mob.hp==18);
    puts("PASS a boss can take one hit per Meteor volley and hidden targets and player collisions never receive burn or damage");
    traceMode=false;resource=true;place(rock,0,0);rock.hp=0;place(mob,0,0);
    for(int kind:{305,306,307,317,308}) {
        projectileKind=kind;projectileOwner=mob.id;g.invulnerable=0;p.hp=3;
        rock.x+=12;actor::EnemyContact(&rock,&two,0,nullptr);rock.x-=12;CHECK(p.hp==3);
        actor::EnemyContact(&rock,&two,0,nullptr);
        actor::EnemyContact(&rock,&two,0,nullptr);CHECK(p.hp==2 && g.invulnerable==60);
    }
    for(double owner:{1.,2.,-4.,3.5,999.}) {
        projectileOwner=owner;g.invulnerable=0;p.hp=3;
        actor::EnemyContact(&rock,&two,0,nullptr);CHECK(p.hp==3 && !g.invulnerable);
    }
    projectileKind=303;actor::EnemyContact(&rock,&two,0,nullptr);CHECK(p.hp==3);
    {
        room=g.room;Regroup(&one,float(one.x),float(one.y),Screen(&one,float(one.x),float(one.y)));
        step();place(rock,0,0);
        projectileKind=38;
        auto hit=yyc::Real(2);yyc::RValue* impact[]={&hit};
        p.hp=3;g.invulnerable=0;
        actor::EnemyContact(&rock,&two,0,nullptr);CHECK(p.hp==3);
        hit.real=1;actor::EnemyContact(&rock,&two,1,impact);CHECK(p.hp==3);
        hit.real=2;rock.x+=4;actor::EnemyContact(&rock,&two,1,impact);CHECK(p.hp==3);rock.x-=4;
        actor::EnemyContact(&rock,&two,1,impact);CHECK(p.hp==1);
        actor::EnemyContact(&rock,&two,1,impact);CHECK(p.hp==1 && g.invulnerable==60);
        puts("PASS electric spike needs direct overlap and exact trap damage, with no enemy HP requirement");
        projectileKind=308;projectileOwner=mob.id;hit.real=1;p.hp=3;
        actor::EnemyContact(&rock,&two,1,impact);CHECK(!g.iced && p.hp==3);
        g.invulnerable=0;g.dodge.frames=8;
        actor::EnemyContact(&rock,&two,1,impact);CHECK(!g.iced && p.hp==3);
        g.dodge.frames=0;projectileOwner=one.id;
        actor::EnemyContact(&rock,&two,1,impact);CHECK(!g.iced && p.hp==3);
        projectileOwner=mob.id;
        actor::EnemyContact(&rock,&two,1,impact);CHECK(g.iced==120 && p.hp==2);
        const auto x=two.x,energy=double(p.energy);
        menu=true;step(15);CHECK(g.iced==120);
        menu=false;step(10,rt,1);CHECK(g.iced==110 && x==two.x && p.energy==energy);
        step(110,XINPUT_GAMEPAD_X|couch_input::kLT,1);
        CHECK(!g.iced && two.x==x && !g.dodge.frames && p.energy==energy);
        step(1,0,1);CHECK(two.x>x);
        step(1,0,-1);
        place(rock,0,0);p.hp=2;g.invulnerable=0;
        actor::EnemyContact(&rock,&two,1,impact);CHECK(g.iced==120 && p.hp==1);
        g.invulnerable=0;actor::EnemyContact(&rock,&two,1,impact);CHECK(!g.iced && !p.hp);
        step();lead(90,a);CHECK(!Reviving() && !g.iced);
        puts("PASS hostile ice freezes only on HP loss; native menus pause it, and thaw or revival returns movement");
    }
    projectileKind=318;
    auto oneHit=yyc::Real(1),flag=yyc::Real(0);
    yyc::RValue* beamArgs[]={&oneHit,&flag};
    auto beam=[&]{return actor::ToxicBeam(&rock,2,beamArgs);};
    for(int mask:{0,1,2,3}) {
        beamMask=mask;g.invulnerable=0;p.hp=3;
        CHECK(beam()==(mask==2) && p.hp==((mask&2)?2:3));
        CHECK(beam()==(mask==2) && p.hp==((mask&2)?2:3));
    }
    beamMask=2;p.hp=3;g.invulnerable=0;g.dodge.frames=8;
    CHECK(beam() && p.hp==3);g.dodge.frames=0;
    beamMask=-1;CHECK(!beam());beamMask=2;
    beamLength=1;CHECK(!beam());beamLength=2;
    beamEnd=HUGE_VAL;CHECK(!beam());beamEnd=740;
    hostAlive=false;CHECK(!beam());hostAlive=true;
    CHECK(!actor::ToxicBeam(&rock,0,nullptr));
    ++depth;CHECK(!beam());--depth;
    projectileKind=317;CHECK(!beam() && p.hp==3);
    puts("PASS Toxic Laser checks exact individual masks, preserves native P1 hits and never transfers a protected P2 hit");
    projectileKind=0;mobKind=23;target=resource=false;
    puts("PASS hostile arrows, boomerangs, beet shots, toxic shots and enemy ice hits damage P2 only with contact and respect invulnerability");
    Reset();live=false;room=yyc::kRoomGame;slot=3;
    one={1,660,640,3};two={2,676,640,3};
    p={};home::Config()={};hearts=3;energyCap=72;
    barrier=exitX=0;target=resource=bag=menu=water=false;hostAlive=true;
    gear[0]=114;gear[1]=gear[2]=gear[3]=-4;
    step();step(1,start);step();
    CHECK(Active() && live && p.hp==3 && p.hpMax==3 && p.energy==72 && p.energyMax==72);
    p.hp=2;p.energy=42;
    step(400);CHECK(p.energy==42 && p.hp==2 && one.hp==3 && canExchange);
    bag=true;step(400);CHECK(p.energy==42 && p.hp==2 && !canExchange);
    bag=false;step();CHECK(canExchange);
    puts("PASS equal base capacities, independent wounds, idle and backpack browsing cost no stamina");
    rod(183);step(1,rt);CHECK(p.energy==41.25f && g.cooldown==36 && !checks);
    step(35,rt);CHECK(p.energy==41.25f);step(1,rt);CHECK(p.energy==40.5f && !checks && one.hp==3);
    gear[3]=-4;p.tool=114;p.energy=42;step(36);
    puts("PASS held cast charges only P2 once per recovery period through the real player tick");
    hearts=5;energyCap=108;Stats(&one);
    CHECK(p.hp==4 && p.hpMax==5 && p.energy==78 && p.energyMax==108);
    hearts=HUGE_VAL;energyCap=-1;Stats(&one);CHECK(p.hp==4 && p.energy==78);
    hearts=5;energyCap=108;Stats(&one);CHECK(p.hp==4 && p.energy==78);
    for(int t=0;t<20;++t){
        home::Config().progression=0;Stats(&one);
        home::Config().progression=1;Stats(&one);
    }
    CHECK(std::abs(p.energy-78)<.001 && std::abs(p.hp-4)<.001);
    puts("PASS upgrades preserve deficits, invalid caps hold steady and repeated mode changes do not heal");
    const auto basePos=two.x;
    step(5,0,1);CHECK(std::abs(two.x-basePos-10)<.01);
    const auto afterPos=two.x;
    nativeSpeed=1.805;gear[1]=308;Stats(&one);
    step(5,0,1);CHECK(std::abs(two.x-afterPos-18)<.01);
    nativeSpeed=HUGE_VAL;Stats(&one);CHECK(std::abs(g.perks.Speed()-3.6)<.01);
    barrier=two.x+5;step(4,0,1);CHECK(two.x<barrier-2.99);
    const auto locked=p.energy;step(4,0,1);CHECK(p.energy==locked);
    barrier=0;nativeSpeed=1.005;
    puts("PASS matched walking speed, permanent boots, fallback, no tunneling or wall stamina loss");
    gear[2]=178;learnedEvade=true;Stats(&one);CHECK(g.perks.Dodge()==70);
    p.hp=3;roll=69;g.invulnerable=0;Hurt(0,nullptr);CHECK(p.hp==3 && g.invulnerable>0);
    roll=70;g.invulnerable=0;Hurt(0,nullptr);CHECK(p.hp==2);
    g.invulnerable=0;roll=0;p.energy=0;g.exhaust=299;Survive(&one,{});
    CHECK(p.hp==1 && p.energy==6 && !g.starving);
    puts("PASS passive dodge chance, exact boundary, hunger bypass and recovery");
    gear[3]=175;p.energy=8;Stats(&one);
    g.aura=8998;Survive(&one,{});CHECK(p.hp==1 && p.energy==8);
    Survive(&one,{});CHECK(p.hp==2 && p.energy==32);
    g.aura=8999;p.energy=106;p.hp=4.5;Survive(&one,{});CHECK(p.hp==5 && p.energy==108);
    p.hp=0;g.aura=8999;Survive(&one,{});CHECK(!p.hp);
    gear[3]=-4;Stats(&one);CHECK(!g.aura);
    puts("PASS fairy aura timer, caps, no passive revival and removal");
    gear[2]=gear[1]=-4;learnedEvade=false;Stats(&one);
    p.hp=1;g.invulnerable=0;hasFairy=true;Hurt(0,nullptr);
    CHECK(p.hp==3 && !hasFairy && g.invulnerable==120 && one.hp==3);
    Hurt(0,nullptr);CHECK(p.hp==3);
    p.hp=1;g.invulnerable=0;Hurt(0,nullptr);CHECK(!p.hp);
    puts("PASS exactly one automatic fairy rescue with invulnerability followed by a normal down");
    auto fresh=[&](){
        Reset();live=false;room=yyc::kRoomGame;one={1,660,640,3};p={};slot=3;
        home::Config()={};step(1,start);CHECK(Active());
    };
    for(int fallen:{1,2}) {
        fresh();if(fallen==1) one.hp=0;else p.hp=0;
        step();step(600);
        const auto timeBeforeFade=g.rescue.remaining;
        CHECK(timeBeforeFade==2*kSecond);
        slot=-1;step(3);
        CHECK(Reviving() && !g.rescue.progress && g.rescue.remaining==timeBeforeFade);
        slot=3;step(1,start);CHECK(Reviving() && g.rescue.remaining==timeBeforeFade);
        room=9;step(120);
        CHECK(Reviving() && !live && !BlockRescueA() && g.rescue.remaining==timeBeforeFade);
        room=yyc::kRoomGame;step();
        CHECK(Reviving() && live && g.rescue.remaining==timeBeforeFade && g.rescue.down==fallen);
        if(fallen==1) step(90,a);else lead(90,a);
        CHECK(!Reviving() && one.hp>0 && p.hp>0);
    }
    fresh();p.hp=0;step();step(600);
    room=14;one.id=11;step(2,0,0,0,false);step(1,start);
    CHECK(P2Down() && !p.hp && g.rescue.player==11 && g.rescue.remaining<2*kSecond);
    slot=-1;step();slot=2;step();
    CHECK(!Active() && !Reviving() && !live);
    puts("PASS both rescues pause across unknown slots and skill avatars, P2 retains time with a replacement helper and a real world change clears it");
    fresh();p.energy=0;step(290);p.hp=3;g.iced=60;g.cooldown=25;g.dodge.cooldown=35;
    step(1,0,0,0,false);CHECK(!Active());
    step(1,start|rt,1);CHECK(Active() && g.iced>0 && !g.recoil && g.exhaust==291);
    couch_items::cueDraws=0;Draw(&two);CHECK(!couch_items::cueDraws);
    step(20);CHECK(p.hp==2 && g.iced>0 && g.cooldown==4 && g.dodge.cooldown==14);
    step(50);Draw(&two);CHECK(couch_items::cueDraws==1);
    g.iced=60;step(1,0,0,0,false);slot=2;step(1,start);
    CHECK(Active() && !g.iced && !g.exhaust && !g.cooldown && !g.dodge.cooldown);
    puts("PASS reconnect retains hunger, freeze and cooldowns, hides frozen prompts and clears state on a new world");
    fresh();step(160,0,1);
    const auto distant=two.x;
    CHECK(distant>one.x+128);
    camera=lostViews=true;
    step(90);CHECK(two.x==distant && p.x==two.x);
    live=false;step();CHECK(live && two.x==distant);
    step(8,0,1);CHECK(two.x==distant);
    step(5,0,0,1);CHECK(two.y>one.y && two.x==distant);
    barrier=distant-10;step(15,0,-1);
    CHECK(two.x<distant && two.x>=barrier+2.99);
    barrier=0;step(10,0,-1);CHECK(two.x<distant-10);
    const auto beforeRestore=two.x;
    lostViews=false;step();CHECK(two.x==beforeRestore);
    step(10,0,1);CHECK(two.x>beforeRestore);
    lostViews=true;step(1,recall);
    CHECK(two.x==one.x+16 && two.y==one.y && p.x==two.x);
    puts("PASS camera loss and puppet rebuild preserve position, return or slide along edge, respect walls and allow explicit regroup");
    g.x=float(one.x)+62;g.y=float(one.y);step(1,0,1);
    CHECK(two.x>one.x+62 && two.x<one.x+62.9);
    step(30,0,1);CHECK(two.x<=one.x+66 && two.x>one.x+65);
    const auto atEdge=two.x;
    step(9,couch_input::kLT|XINPUT_GAMEPAD_X,1);
    CHECK(two.x==atEdge);
    step(4,0,-1);CHECK(two.x<atEdge-2);
    camera=lostViews=false;
    puts("PASS native camera fallback eases outward walking, blocks escaping rolls and lets the guest turn back");

    // P1 is moved by the native game. Supply sampled coordinates while
    // running the real co-op tick, movement, collision and rescue logic.
    for(int dx=-1;dx<=1;++dx) for(int dy=-1;dy<=1;++dy) if(dx || dy){
        fresh();
        const auto ox=two.x,oy=two.y;
        hostBag=true;step(128,0,float(dx),float(dy));hostBag=false;
        CHECK(std::hypot(two.x-ox,two.y-oy)>200 && one.x==660 && one.y==640);
        const auto farX=two.x,farY=two.y;
        bag=true;
        for(int tick=0;tick<96;++tick){
            one.x-=dx;one.y-=dy;
            camera=tick%3!=0;lostViews=tick%5!=0;
            step(1,rt,float(-dx),float(-dy));
            CHECK(two.x==farX && two.y==farY && two.x==p.x && two.y==p.y);
        }
        bag=false;camera=lostViews=true;
        step(12,0,float(dx),float(dy));CHECK(two.x==farX && two.y==farY);
        step(16,0,float(-dx),float(-dy));
        CHECK(std::hypot(two.x-ox,two.y-oy)<std::hypot(farX-ox,farY-oy)-25);
        camera=lostViews=false;
        for(int tick=0;tick<96;++tick){one.x+=dx;one.y+=dy;step();}
        step(112,0,float(-dx),float(-dy));
        CHECK(std::hypot(two.x-ox,two.y-oy)<.1 && one.x==660 && one.y==640);
        CHECK(Active() && live && !Reviving());
    }
    puts("PASS eight P2 departures, P1 travels during private browsing, repeated camera drops and walked reunions");

    fresh();step(150,0,-1);
    const auto coast=two.x;
    CHECK(one.x-coast>260);
    camera=lostViews=true;
    p.hp=0;step();CHECK(P2Down() && RescueState().seconds==12);
    step(40,recall);CHECK(g.recall==40*unit);
    step(45,0,0,0,false);CHECK(g.rescue.missing && !g.recall && two.x==coast);
    CHECK(g.rescue.remaining==(720-85)*unit && !p.hp);
    step();step(89,recall);CHECK(two.x==coast && g.recall==89*unit);
    step(1,recall);CHECK(P2Down() && !p.hp && !g.rescue.progress && std::abs(one.x-two.x)<=16);
    step();lead(90,a);CHECK(!Reviving() && p.hp>0);
    puts("PASS lost camera and unplug during distant P2 knockout preserve the countdown and require fresh recall and rescue");

    camera=lostViews=false;fresh();step(170,0,1);
    one.hp=0;step();CHECK(P1Down());
    step(120,a,0,0);CHECK(!g.rescue.progress && std::abs(two.x-one.x)>300);
    camera=lostViews=true;
    step(170,a,-1,0);CHECK(P1Down() && std::abs(two.x-one.x)<26 && !g.rescue.progress);
    step();step(89,a);CHECK(P1Down());step(1,a);
    CHECK(!Reviving() && one.hp>0 && two.x==p.x);
    puts("PASS P2 walks back to a fallen host through a camera outage, held distant A cannot auto-revive");

    camera=lostViews=false;fresh();step(160,0,1);
    p.hp=0;step();
    step(30,0,0,0,false);CHECK(P2Down() && g.rescue.missing);
    step(689,0,0,0,false);CHECK(P2Down() && g.rescue.remaining==unit);
    step(1,0,0,0,false);CHECK(NativeDeathActive() && !one.hp);
    step(8,start|rt,1);CHECK(NativeDeathActive() && !one.hp && !p.hp);
    one.hp=1;step(5,0,0,0,false);CHECK(!Active() && !live);
    step(1,start);step();
    CHECK(Active() && live && !NativeDeathActive() && !Reviving() && p.hp==1);
    CHECK(std::hypot(one.x-two.x,one.y-two.y)<=16.1);
    puts("PASS disconnected P2 expires in twelve seconds, stays blocked through defeat and rejoins after a verified respawn");
}

#endif
