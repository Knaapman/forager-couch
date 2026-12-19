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
#include "couch.cpp"
namespace sim {
yyc::CInstance one{1,660,640,3},two{2,676,640,3},mob{3,692,640,20},rock{4,689,640,9};
yyc::CInstance extras[5]={{5,0,0,20},{6,0,0,20},{7,0,0,20},{8,0,0,20},{9,0,0,20}};
int extraCount=0, removeOnHit=0;
int combatState=0, skillCount=64, interruptHit=0;
yyc::CInstance replacement=one;
bool replaced=false;
int room=yyc::kRoomGame,slot=3,gear[4]={114,121,126,118};
int ammo=6,checks=0,hits=0,dirty=0,folks=0,timer=0,depth=0,harvested=0,lastTool=0,warningCount=0;
double barrier=0,exitX=0,damage=0,hearts=3;
int guard=0;
bool camera=false;
bool failCreate=false;
bool menu=false,live=false,bag=false,target=false,resource=false,water=false,bridge=false;
int removeActor=0,stopped=0,invalidated=0;
bool captured=false,inspecting=false,hostAlive=true;
couch_input::Pad report;
void step(int n=1,unsigned buttons=0,float x=0,float y=0,bool connected=true) {
    for(int i=0;i<n;++i) {
        report={};report.slot=1;report.connected=connected;report.x=x;report.y=y;
        report.down=buttons;report.pressed=i==0?buttons:0;
        coop::couch::BeforeP1Step(&one);coop::couch::Tick(&one);
    }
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
    if(id==one.id && replaced) return &replacement;
    if(id==one.id) return hostAlive?&one:nullptr;
    if(id>=5 && id<5+extraCount && extras[id-5].id==id)return &extras[id-5];
    return id==2 && live?&two:id==3 && target?&mob:id==4 && resource?&rock:nullptr;
}
bool IsDeactivated(const CInstance*) {return false;}
double GetBuiltinReal(CInstance* p,uint32_t k){
    if(k==va::YYVar_id)return p->id;
    if(k==va::YYVar_object_index)return p==&mob || p->id>=5?23:p==&rock?80:22;
    if(k==va::YYVar_x || k==va::YYVar_bbox_left || k==va::YYVar_bbox_right)return p->x;
    if(k==va::YYVar_y || k==va::YYVar_bbox_top || k==va::YYVar_bbox_bottom)return p->y;
    if(k==va::YYVar_room)return room;
    if(k==0x01AD8748 || k==0x01AD88E8)return coop::couch::IsInterior(room)?(room==24?416:400):1344;
    if(k==0x01AD8750)return 60;
    return 0;
}
bool GetVar(int id,int k,RValue* r){
    if(k==0x197){ CHECK(id==2 && live);*r=Real(damage);return true;}
    if(k==0x535){r->kind=kArray;return true;}
    if(k==0x897)return false;
    if(k==0x603){*r=Real(7);return true;}
    if(k==0x90e){*r=Real(42);return true;}
    if(k==0x576){CHECK(id==one.id);*r=Real(hearts);return true;}
    CHECK(k==yyc::slot::hp && FindInstance(id));
    *r=Real(FindInstance(id)->hp);return true;
}
void SetVar(int id,int k,RValue* v){
    if(k==yyc::slot::hp) {CHECK(id==one.id);one.hp=v->real;}
    else if(k==0x5a7) {CHECK(id==one.id);timer=int(v->real);}
    else if(k==0x197) {CHECK(id==2 && live);damage=v->real;}
    else CHECK(k==0x5df && id>=3);
}
bool CallBuiltin(const char* key,CInstance*,int n,RValue* array,RValue* out){
    CHECK(n==1 && std::string(key)=="array_length_1d");*out=Real(array->i32==932?skillCount:4);return true;
}
RValue ArrayElement(RValue* array,int i) {
    if(array->i32==932){CHECK(i==52 && i<skillCount);return Real(combatState);}
    CHECK(i>=0 && i<4);return Real(gear[i]);
}
double CallReal(CInstance*,const char* fn,std::initializer_list<double> args) {
    auto a=args.begin();std::string n(fn);
    if((n=="collision_line" || n=="collision_rectangle") && a[4]==276) {
        CHECK(coop::couch::IsInterior(room));
        return exitX>0 && (std::min)(a[0],a[2])<=exitX && (std::max)(a[0],a[2])>=exitX?92:kNoOne;
    }
    if(n=="collision_line") return barrier>0 && (std::min)(a[0],a[2])<=barrier &&
                                               (std::max)(a[0],a[2])>=barrier?91:kNoOne;
    if(n=="collision_rectangle") return barrier>0 && a[0]<=barrier && a[2]>=barrier?91:kNoOne;
    if(n=="position_meeting") return a[2]==115?bridge:barrier>0 && a[0]>=barrier;
    if(n=="collision_circle") return target && std::abs(a[0]-mob.x)<4 ? mob.id:kNoOne;
    if(n=="instance_nearest") {
        if(a[2]!=23) return a[2]==80 && resource ? rock.id:kNoOne;
        auto* best=target?&mob:nullptr;
        auto dist=[&](CInstance* t){ return std::hypot(a[0]-t->x,a[1]-t->y); };
        for(int i=0;i<extraCount;++i) {
            if(extras[i].id>0 && (!best || dist(&extras[i])<dist(best))) best=&extras[i];
        }
        return best?best->id:kNoOne;
    }
    if(n=="object_is_ancestor")return 0;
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
template<> ScriptFn At<ScriptFn>(uint32_t va) {
    if(va==script::WaterCollision)return Water;
    if(va==0x00835040)return Menu;
    CHECK(va==0x00727030);return Ouch;
}
void PerformEvent(CInstance* p,CInstance* other,int k,int number) {
    CHECK(k==kEvOther && number==kEvUser0 && other==&two && depth==1);
    CHECK(p==&mob || p==&rock || p->id>=5);
    p->hp-=damage;++hits;
    if(interruptHit==1) hostAlive=false;
    if(interruptHit==2) menu=true;
    if(interruptHit==3) live=false;
    if(interruptHit==4) replaced=true;
    if(removeOnHit) { extras[removeOnHit-5].id=0;removeOnHit=0; }
}
}
namespace couch_input {
Pad Poll(bool,bool){return sim::report;}
bool SharedMenu(){return false;}
void SetSharedMenu(bool,bool){}
void GuardGuestExit(){++sim::guard;}
void Vibrate(int,float,int){}
}
namespace coop {
void Log(const char*,...){}
namespace session {Role CurrentRole(){return Role::kNone;}}
namespace couch {
void StopViews(yyc::CInstance*){++sim::stopped;}
void SetViews(yyc::CInstance* a,yyc::CInstance* b,bool){
    if(!a && !b) ++sim::invalidated;
    else CHECK(sim::hostAlive && sim::live &&
               (sim::room==yyc::kRoomGame || (IsPartyRoom(sim::room) && sim::bag)));
}
bool ViewLimits(float& x,float& y){CHECK(sim::room==yyc::kRoomGame);x=y=1300;return true;}
}
namespace puppet {
Swing ReadSwing(yyc::CInstance*){return {};}
void BeginActing(net::PeerId){++sim::depth;}
void EndActing(){--sim::depth;}
bool IsActing(){return sim::depth!=0;}
void SetEnemiesSeeAll(bool){}
void Update(yyc::CInstance*,net::PeerId,const State& v){
    if(sim::failCreate) return;
    sim::live=true;sim::two.x=v.x;sim::two.y=v.y;sim::lastTool=v.tool;
}
void Destroy(yyc::CInstance*,net::PeerId){sim::live=false;}
yyc::CInstance* Instance(net::PeerId){return sim::live?&sim::two:nullptr;}
}
namespace home {
Partner& Data(){static Partner p;return p;}
Settings& Config(){static Settings c;return c;}
void Notify(const std::string& msg,int){if(msg.find("arrow")!=std::string::npos)++sim::warningCount;}
void Dirty(){++sim::dirty;}
int Color(int){return 0;}
void Joined(){++sim::folks;}
void BeforeJoin(){}
void Alert(int){}
bool Handle(yyc::CInstance*,const couch_input::Pad&){return false;}
bool SettingsOpen(){return false;}
bool Testing(){return false;}
void ResetPanel(){sim::inspecting=false;}
}
namespace gui {
void Fill(const Rect&,int,double){}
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
void Draw(yyc::CInstance*){}
bool NativeUI(yyc::CInstance*){return sim::menu;}
bool BagOpen(int n){return n==2 && sim::bag;}
void CloseBag(int){sim::bag=false;}
void ClosePersonal(){sim::bag=false;}
void Reset(){sim::bag=sim::captured=false;}
void HostStep(yyc::CInstance*){if(sim::removeActor==1) sim::hostAlive=false;}
bool Tick(yyc::CInstance*,yyc::CInstance*,const couch_input::Pad&){
    CHECK(sim::hostAlive);
    if(sim::removeActor==2) {sim::live=false;return true;}
    return sim::bag||sim::menu;
}
void Harvest(double,double){++sim::harvested;}
bool ConsumeArrow(yyc::CInstance*){++sim::checks;if(!sim::ammo)return false;--sim::ammo;return true;}
const char* Meal(yyc::CInstance*){return "meal";}
}
}
int main(){
    using namespace sim;
    using namespace coop;
    using namespace coop::couch;
    constexpr unsigned start=XINPUT_GAMEPAD_START,rt=couch_input::kRT,a=XINPUT_GAMEPAD_A;
    auto& p=home::Data();
    step();CHECK(!Active());
    menu=true;step(1,start);CHECK(!live);
    menu=false;step(1,start);CHECK(live && Active() && p.tool==118 && lastTool==118 && p.level==7);
    water=true;step(4,0,1);CHECK(two.x==676);
    bridge=true;step(4,0,1);CHECK(two.x>680);
    barrier=two.x+5;water=bridge=false;step(10,0,1);CHECK(two.x<barrier);
    barrier=0;
    puts("PASS join gating, strongest owned tool, water and bridge traversal, wall collision");
    target=resource=true;
    rock.x=two.x+14;rock.hp=2;mob.x=two.x+29;
    step(1,rt);CHECK(rock.hp<=0 && mob.hp==20 && hits==1 && harvested==1 && depth==0);
    step(19,rt);CHECK(hits==1);
    p.tool=121;bag=true;step(1);
    CHECK(lastTool==121 && !g.recoil);
    bag=false;rock.hp=8;step(1,rt);
    CHECK(mob.hp==17 && rock.hp==8 && hits==2);
    puts("PASS one hit per swing, cooldown, resource hit, immediate gear changes, sword only targets enemies");
    step(20);p.tool=126;step();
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
    Hurt(1,args);CHECK(p.hp==0);
    step(89);CHECK(!p.hp);step();CHECK(p.hp>0);
    puts("PASS friendly-fire warning and proximity revival of P2");
    one.hp=0;bag=true;step();
    CHECK(P1Down() && !bag && one.hp==1);
    Draw(&two);CHECK(gui::lastX==one.x && gui::caption.find("p2 hold a")!=std::string::npos);
    home::vitals::Draw(1280,720,false,2,3,95,100,true,0,1,P1Down());
    CHECK(gui::filled==2 && gui::empty==2 && one.hp==1);
    puts("PASS rescue follows the fallen player, masks the temporary autosave heart and preserves native HP");
    step(30,a);step(20,0,0,0,false);
    CHECK(g.rescue.missing && !g.rescue.progress && Active());
    step(89,a);CHECK(P1Down());step(1,a);CHECK(!P1Down() && one.hp==1 && timer==120);
    puts("PASS P1 rescue closes menus, unplug resets progress, reconnect and hold resumes rescue");
    const int visits=folks;
    for(int next=14;next<=21;++next) {
        room=next;
        const int guarded=guard;
        bag=captured=inspecting=true;
        step(1,a|rt,1);
        CHECK(Active() && live && guard==guarded+1 && folks==visits && g.room==next);
        CHECK(!bag && !inspecting && !captured && !g.recoil && g.rescue.cooldown>0);
        CHECK(two.x==one.x+16 && two.y==one.y);
    }
    room=yyc::kRoomGame;step();CHECK(Active() && live && g.rescue.cooldown>0);
    puts("PASS eight dungeon ids, intact seat and rescue cooldown, closed panels and guarded actions across fades");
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
    room=14;step();g.rescue.cooldown=0;one.hp=-1;step();CHECK(P1Down());
    step(70,a);CHECK(g.rescue.progress==70);
    room=15;live=false;step(1,a);
    CHECK(live && P1Down() && !g.rescue.progress && one.hp==1);
    step(89,a);CHECK(P1Down());step(1,a);
    CHECK(!P1Down() && timer==120 && g.rescue.cooldown==600);
    room=yyc::kRoomGame;step();CHECK(g.rescue.cooldown==599);
    g.rescue.cooldown=0;one.hp=-3;step();CHECK(P1Down());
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
    one.hp=3;step();
    CHECK(!g.rescue.failed && !g.returnAfterDeath && g.rescue.cooldown==600);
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
    CHECK(blocked.blocked && !blocked.enemy);
    place(mob,12,0);barrier=two.x+10;
    blocked=actor::Trace(&two,two.x,two.y,1,0);
    CHECK(blocked.blocked && !blocked.enemy);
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
    p.energy=80;g.frames=0;
    constexpr unsigned evade=couch_input::kLT|XINPUT_GAMEPAD_X;
    const auto startX=two.x;
    ammo=10;p.tool=126;
    step(1,evade,1);CHECK(g.dodge.frames==9 && p.energy==76 && ammo==10 && two.x==startX+4);
    Hurt(1,slamArgs);CHECK(p.hp==8);
    step(5,XINPUT_GAMEPAD_X,-1);CHECK(g.dodge.frames==4 && two.x>startX+16);
    step(1,XINPUT_GAMEPAD_X);Hurt(1,slamArgs);CHECK(p.hp==6);
    step(8,XINPUT_GAMEPAD_X);CHECK(!g.dodge.frames && two.x==startX+24 && ammo==10);
    step();step(1,evade,1);CHECK(!g.dodge.frames && p.energy==76 && ammo==10);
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
    step(89,recall);CHECK(g.recall==89 && !p.hp && std::abs(one.x-two.x)>50);
    step(1,recall);CHECK(!p.hp && !g.recall && !g.revive && std::abs(one.x-two.x)<=16);
    barrier=(two.x+one.x)/2;
    step(90);CHECK(!p.hp && !g.revive);
    barrier=0;step(89);CHECK(!p.hp);step();CHECK(p.hp==5);
    puts("PASS held downed recall requires uninterrupted input and an ordinary unobstructed nearby revive");
    step(610);one.hp=-1;step();CHECK(P1Down());
    Hurt(1,args);CHECK(!p.hp);
    step();CHECK(!P1Down() && one.hp==-1 && !timer && g.rescue.failed);
    step(20);CHECK(!p.hp && one.hp==-1);
    one.x+=100;one.hp=2;step();
    CHECK(!g.rescue.failed && !g.returnAfterDeath && !p.hp && std::abs(one.x-two.x)<=16);
    step(89);CHECK(p.hp==5 && Active() && live);
    puts("PASS a double knockdown returns the fatal hit, waits for real host recovery and regroups for P2 revival");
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
    g.rescue.cooldown=0;one.hp=0;p.tool=126;ammo=5;
    actor::Equip(&one,0);step();CHECK(P1Down());
    barrier=(one.x+two.x)/2;
    step(90,a|rt);CHECK(!g.rescue.progress && P1Down() && ammo==5);
    barrier=0;step(90,a|rt);CHECK(!P1Down() && ammo==5 && one.hp==1);
    puts("PASS rescue cannot cross a wall and holding RT through a successful rescue does not spend an arrow");
    g.rescue.cooldown=0;one.hp=-2;one.x+=120;step();CHECK(P1Down());
    step(60,recall);CHECK(g.recall==60);step();CHECK(!g.recall);
    step(30,recall);step(1,0,0,0,false);CHECK(!g.recall && g.rescue.missing);
    step(89,recall|a|rt);CHECK(g.recall==89 && !g.rescue.progress && ammo==5);
    step(1,recall|a|rt);CHECK(!g.recall && !g.rescue.progress && std::abs(one.x-two.x)<=16);
    CHECK(P1Down() && g.rescue.remaining==720-182 && ammo==5);
    step(89,a);CHECK(P1Down());step(1,a);CHECK(!P1Down());
    puts("PASS P1 rescue recall resets on release and disconnect, consumes time and requires a separate nearby assist");
    g.rescue.cooldown=0;one.hp=-2;step();CHECK(P1Down());
    room=16;failCreate=true;step();CHECK(P1Down() && g.rescue.abort && !live);
    step();CHECK(NativeDeathActive() && one.hp==-2 && !live);
    failCreate=false;room=yyc::kRoomGame;one.hp=2;step();
    CHECK(!NativeDeathActive() && live && g.rescue.cooldown==600);
    puts("PASS missing dungeon actor restores the original fatal hit and waits for a verified native respawn");
    const int before=stopped;
    CHECK(g.rescue.cooldown>0);
    bag=captured=inspecting=true; one.hp=0; step(3);
    CHECK(NativeDeathActive() && !bag && !inspecting && !captured && stopped==before+1 && one.hp==0);
    one.hp=2;step(); CHECK(!NativeDeathActive() && live);
    puts("PASS native death during rescue cooldown releases panels, controller tester and cameras exactly once");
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
}
