// The production purchase path, including its hooks, against a synthetic
// YYC world. This executable never loads Forager or patches a process.
#include "yyc.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#define CHECK(expr) do { if(!(expr)) { \
    std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr); std::exit(1); \
} } while(false)

namespace yyc {
struct CInstance {
    int id=0, object=0, skill=-1;
    bool live=false;
    double image=0,x=0,y=0,sx=0,sy=0;
    std::map<int,double> vars;
};
template<> ScriptFn At<ScriptFn>(uint32_t);
template<> EventFn At<EventFn>(uint32_t);
}
#include "couch_learn.cpp"

namespace sim {
using namespace yyc;
constexpr int kHost=0,kGuest=1,kGrid=2,kAvatar=3,kNodes=4;
constexpr int kFirstId=100001,kControl=231,kNode=232;
constexpr DWORD kInjected=0xE000A017;
constexpr std::array<int,3> categories{0,11,12};
constexpr std::array<int,3> upgraded{117,411,412};
enum class Result { Success, NoGrid, TooFew, Duplicate, Invalid, NoChange, DebitOnly, UnlockOnly,
                    FaultCreate, FaultStep, StuckNode, MissingMask, NoReveal, WrongReveal };
struct World {
    std::array<CInstance,kNodes+65> actors;
    RValue petType=Real(0);
    int rolls=0;
    std::array<int,64> states{};
    std::array<int,3> gear=upgraded;
    int room=kRoomGame,points=2,pending=0,creates=0,steps=0,loads=0,edits=0;
    int chosen=0,pauses=0,resumes=0;
    bool active=true,main=true;
    Result result=Result::Success;
    coop::puppet::Acting acting{2,kFirstId+kGuest};
    RValue learned=Real(1);
    CInstance* add(int pos,int kind) {
        auto& a=actors.at(pos);
        CHECK(!a.live);
        a={};
        a.id=kFirstId+pos;
        a.object=kind;
        a.live=true;
        return &a;
    }
};
World world;
ScriptFn loadHook=nullptr,gearHook=nullptr;
StackFrame creator{nullptr,"gml_Object_objPlayer_Create_0",0};
StackFrame regular{nullptr,"gml_Object_objItemGet_Other_10",0};
StackFrame* frame=&regular;
CInstance* Host(){return &world.actors[kHost];}
void Reset(int skill=0,Result result=Result::Success) {
    world=World{};
    world.add(kHost,obj::player);
    world.add(kGuest,obj::player);
    world.chosen=skill;
    world.states.fill(-1);
    world.states[63]=2;
    world.states.at(skill)=1;
    world.result=result;
    frame=&regular;
}
RValue* __cdecl NativeLoad(CInstance*,CInstance*,RValue* r,int,RValue**) {
    ++world.loads;*r=Real(90);return r;
}
RValue* __cdecl NativeGear(CInstance*,CInstance*,RValue* r,int n,RValue** args) {
    CHECK(n==3 && ToReal(*args[1])==2);
    const int category=int(ToReal(*args[0]));
    auto it=std::find(categories.begin(),categories.end(),category);
    CHECK(it!=categories.end());
    // In the real game the temporary avatar's starter writes would go
    // through PlayerFind() to P1. Any unguarded write is observable here.
    world.gear.at(it-categories.begin())=int(ToReal(*args[2]));
    ++world.edits;
    return r;
}
RValue* __cdecl MainZone(CInstance* first,CInstance*,RValue* r,int,RValue**) {
    CHECK(first==Host());*r=Real(world.main);return r;
}
RValue* __cdecl PlayerFind(CInstance*,CInstance*,RValue* r,int,RValue**) {
    *r=Real(Host()->id);return r;
}
void Gear(CInstance* self,int category,int value) {
    auto a=Real(category),b=Real(2),c=Real(value);
    RValue* args[]={&a,&b,&c};
    RValue result{};
    CHECK(gearHook(self,self,&result,3,args)==&result);
}
void Load(CInstance* self) {
    RValue result{};
    CHECK(loadHook(self,self,&result,0,nullptr)==&result);
}
void OrdinaryCalls() {
    // Deliberately use the same event name as the transient avatar.
    // The host must still be able to equip gear during a normal Create.
    const int loads=world.loads,edits=world.edits;
    frame=&creator;
    Load(Host());
    Gear(Host(),0,114);
    frame=&regular;
    CHECK(world.gear[0]==114);
    Gear(Host(),0,upgraded[0]);
    CHECK(world.loads==loads+1 && world.edits==edits+2 && world.gear==upgraded);
}
int CreateGrid() {
    CHECK(!world.acting.depth && !world.acting.actorId);
    ++world.creates;
    if(world.result==Result::NoGrid) return kNoOne;
    auto* control=world.add(kGrid,kControl);
    auto* temporary=world.add(kAvatar,obj::player);
    Load(control);
    frame=&creator;
    for(int key:categories) Gear(temporary,key,10+key);
    frame=&regular;
    for(int i=0;i<64;++i) {
        if(i==63 && world.result==Result::TooFew) break;
        auto* n=world.add(kNodes+i,kNode);
        n->skill=(i*17+31)%64; // deliberately unrelated to instance order
        n->x=640;n->y=360;
        if(world.chosen%2) {
            n->vars[0x85c]=420+48*coop::couch_skills::Column(n->skill);
            n->vars[0x85e]=125+48*coop::couch_skills::Row(n->skill);
        }
        if(i==63 && world.result==Result::Duplicate) n->skill=31;
        if(i==63 && world.result==Result::Invalid) n->skill=64;
        if(i==12 && world.result==Result::FaultCreate) RaiseException(kInjected,0,0,nullptr);
    }
    return control->id;
}
void __cdecl NativeStep(CInstance* self,CInstance* other) {
    CHECK(self && self==other && self->live && self->object==kNode && self->skill==world.chosen);
    CHECK(coop::couch_place::skillChoice==self && !world.acting.depth);
    CHECK(!world.actors[kAvatar].live && world.loads==0 && world.edits==0);
    CHECK(!coop::couch_skills::Purchase(Host(),world.chosen,1));
    CHECK(self->image==1 && world.states[self->skill]==1 && world.points>0);
    auto& c=world.actors[kGrid];
    CHECK(c.live && c.vars[0x7b8]==1 && c.vars[0x7be]==self->id && c.vars[0x7ba]==self->id);
    for(auto& actor:world.actors) if(actor.live && actor.object==kNode)
        CHECK(actor.image==(std::max)(0,world.states[actor.skill]));
    ++world.steps;
    if(world.result==Result::FaultStep) RaiseException(kInjected,0,0,nullptr);
    if(world.result==Result::NoChange) return;
    if(world.result==Result::DebitOnly) {--world.points;return;}
    world.states[self->skill]=2;
    if(world.result==Result::UnlockOnly) return;
    // Like objSkill.Step, use the actual collision positions around the
    // target. A fresh grid with all cards at its centre cannot reveal.
    const double x=self->vars[0x85c],y=self->vars[0x85e];
    CHECK(self->x==x && self->y==y && self->sx==1 && self->sy==1);
    if(world.result!=Result::NoReveal) for(auto& n:world.actors) {
        if(!n.live || n.object!=kNode || n.sx!=1 || n.sy!=1) continue;
        if(std::abs(n.x-x)+std::abs(n.y-y)==48 && world.states[n.skill]<1) world.states[n.skill]=1;
    }
    if(world.result==Result::WrongReveal) world.states[15]=1;
    --world.points;
    ++world.learned.real;
    // Outside avatar construction, a genuine gear edit must still pass.
    Gear(Host(),0,upgraded[0]);
}
}

namespace yyc {
// TopFrame() looks up one cell through g_imageDelta. Redirect just that
// cell to a local stack-frame pointer. Hook addresses are opaque tokens.
uintptr_t g_imageDelta=reinterpret_cast<uintptr_t>(&sim::frame)-va::StackTraceTop;
RValue Real(double d) {RValue v{};v.real=d;return v;}
double ToReal(const RValue& v) {CHECK(v.kind==kReal);return v.real;}
bool IsNumber(const RValue& v) {return v.kind==kReal;}
void Free(RValue*) {}
template<> ScriptFn At<ScriptFn>(uint32_t address) {
    if(address==0x00834420) return sim::MainZone;
    CHECK(address==va::Script_PlayerFind);return sim::PlayerFind;
}
template<> EventFn At<EventFn>(uint32_t address) {
    CHECK(address==0x00E39DF0);return sim::NativeStep;
}
CInstance* FindInstance(int id) {
    const int i=id-sim::kFirstId;
    if(i<0 || i>=int(sim::world.actors.size())) return nullptr;
    auto& a=sim::world.actors[i];return a.live?&a:nullptr;
}
bool IsDeactivated(const CInstance* a){CHECK(a && a->live);return false;}
RValue* GlobalVar(int key) {
    static RValue tree{};
    if(key==slot::learnedSkills) return &sim::world.learned;
    if(key==0x6E8) return &sim::world.petType;
    CHECK(key==slot::skillUnlocked);
    tree.kind=kArray;return &tree;
}
bool CallBuiltin(const char* key,CInstance* first,int n,RValue* args,RValue* r) {
    CHECK(first==sim::Host() && n==1 && args->kind==kArray);
    CHECK(std::string(key)=="array_length_1d");*r=Real(64);return true;
}
RValue ArrayElement(RValue* array,int i) {
    CHECK(array->kind==kArray && i>=0 && i<64);
    return Real(sim::world.states[i]);
}
double GetBuiltinReal(CInstance* a,uint32_t k) {
    CHECK(a && a->live);
    if(k==va::YYVar_room) return sim::world.room;
    if(k==va::YYVar_depth) return -72;
    if(k==va::YYVar_object_index) return a->object;
    if(k==va::YYVar_image_index) return a->image;
    if(k==va::YYVar_x) return a->x;
    if(k==va::YYVar_y) return a->y;
    if(k==va::YYVar_image_xscale) return a->sx;
    if(k==va::YYVar_image_yscale) return a->sy;
    CHECK(k==va::YYVar_id);return a->id;
}
void SetBuiltinReal(CInstance* a,uint32_t k,double d) {
    CHECK(a && a->live && a->object==sim::kNode);
    if(k==va::YYVar_image_index) a->image=d;
    else if(k==va::YYVar_x) a->x=d;
    else if(k==va::YYVar_y) a->y=d;
    else if(k==va::YYVar_image_xscale) a->sx=d;
    else if(k==va::YYVar_image_yscale) a->sy=d;
    else CHECK(false);
}
bool GetVar(int id,int key,RValue* out) {
    auto* a=FindInstance(id);
    CHECK(a);
    if(a==sim::Host() && key==0x7bd) {*out=Real(sim::world.points);return true;}
    if(a->object==sim::kNode && key==0x7b6) {*out=Real(a->skill);return true;}
    auto it=a->vars.find(key);
    if(it==a->vars.end()) return false;
    *out=Real(it->second);return true;
}
void SetVar(int id,int key,RValue* v) {
    auto* a=FindInstance(id);
    CHECK(a && (a->object==sim::kNode || a->object==sim::kControl ||
        (a->object==79 && key==slot::owner)));
    a->vars[key]=ToReal(*v);
}
bool GetVarAt(int id,int slot,int i,RValue* out) {
    CHECK(FindInstance(id)==sim::Host() && slot==0x535);
    auto& cats=sim::categories;
    auto it=std::find(cats.begin(),cats.end(),i);
    if(it==cats.end()) return false;
    *out=Real(sim::world.gear[it-cats.begin()]);return true;
}
double CallReal(CInstance* p,const char* key,std::initializer_list<double> args) {
    auto& w=sim::world;
    CHECK(p && p->live);
    const std::string action(key);
    const double* a=args.begin();
    if(action=="instance_position") {
        CHECK(args.size()==3 && a[2]==sim::kNode);
        if(w.result==sim::Result::MissingMask) return kNoOne;
        for(const auto& item:w.actors) if(item.live && item.object==sim::kNode &&
            item.x==a[0] && item.y==a[1] && item.sx==1 && item.sy==1) return item.id;
        return kNoOne;
    }
    if(action=="irandom_range") {
        CHECK(args.size()==2 && a[0]==1 && a[1]==5);
        ++w.rolls;return 3;
    }
    if(action=="instance_create_depth" && args.size()==4 && a[3]==79) {
        CHECK(w.states[35]==2 && !w.acting.depth && p==sim::Host());
        CHECK(a[0]==p->x && a[1]==p->y && a[2]==-72 && w.petType.real>=1);
        return w.add(sim::kNodes+64,79)->id;
    }
    if(action=="instance_create_depth") {
        CHECK(args.size()==4 && a[3]==sim::kControl && p==sim::Host());
        return sim::CreateGrid();
    }
    if(action=="instance_destroy") {
        CHECK(args.size()==1);
        auto* target=FindInstance(int(a[0]));
        CHECK(target && target->id>=sim::kFirstId+sim::kGrid);
        if(w.result==sim::Result::StuckNode && target->id==sim::kFirstId+sim::kNodes) return 0;
        target->live=false;return 0;
    }
    CHECK(args.size()>=1);
    const int kind=int(a[0]);
    if(action=="instance_exists") {
        if(w.pending==kind) return 1;
        for(auto& x:w.actors) if(x.live && (x.object==kind || x.id==kind)) return 1;
        return 0;
    }
    CHECK(action=="instance_number" || action=="instance_find");
    const bool find=action=="instance_find";
    CHECK(!find || args.size()==2);
    int count=0;
    for(auto& x:w.actors) if(x.live && x.object==kind) {
        if(find && count==int(a[1])) return x.id;
        ++count;
    }
    return find?kNoOne:count;
}
}

extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID target,LPVOID detour,LPVOID* original) {
    const auto address=reinterpret_cast<uintptr_t>(target)-yyc::g_imageDelta;
    CHECK(original && detour);
    if(address==0x00519BD0) {
        sim::loadHook=reinterpret_cast<yyc::ScriptFn>(detour);
        *original=reinterpret_cast<LPVOID>(&sim::NativeLoad);
    } else {
        CHECK(address==0x006CAAC0);
        sim::gearHook=reinterpret_cast<yyc::ScriptFn>(detour);
        *original=reinterpret_cast<LPVOID>(&sim::NativeGear);
    }
    return MH_OK;
}
namespace coop {
void Log(const char*,...) {}
namespace couch {
bool Active(){return sim::world.active;}
bool P1Down(){return false;}
}
namespace puppet {
bool IsCreatingPuppet(){return false;}
yyc::CInstance* Instance(net::PeerId){return &sim::world.actors[sim::kGuest];}
Acting PauseActing(){
    auto& w=sim::world;
    auto saved=w.acting;w.acting={};++w.pauses;return saved;
}
void ResumeActing(const Acting& previous){
    auto& w=sim::world;
    CHECK(!w.acting.depth && !w.acting.actorId);
    w.acting=previous;++w.resumes;
}
}
}

namespace sim {
using coop::couch_skills::Purchase;
void Verify(bool spent=false) {
    CHECK(world.actors[kHost].live && world.actors[kGuest].live);
    CHECK(world.actors[kHost].vars.empty() && world.actors[kGuest].vars.empty());
    for(size_t i=kGrid;i<world.actors.size();++i) CHECK(!world.actors[i].live);
    CHECK(world.pauses==world.resumes && world.acting.depth==2 && world.acting.actorId==kFirstId+kGuest);
    CHECK(!coop::couch_place::skillChoice && !coop::couch_skills::creating);
    CHECK(world.loads==0 && world.edits==int(spent) && world.gear==upgraded);
}
// Match the surrounding native Step hook. Only the test's own exception
// is caught. A real fault must fail the executable.
bool CatchInjected() {
    __try { Purchase(Host(),world.chosen,2); }
    __except(GetExceptionCode()==kInjected?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {
        return true;
    }
    return false;
}
void VerifySuspended() {
    const int count=world.creates;
    world.chosen=16;
    world.states[16]=1;
    CHECK(coop::couch_skills::suspended && !Purchase(Host(),16,2) && world.creates==count);
    OrdinaryCalls();
    // Emulate a new process for the next independent failure fixture.
    coop::couch_skills::suspended=false;
}
}

int main() {
    using namespace sim;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    static_assert(sizeof(void*)==4,"Use the x86 Build Tools");
    Reset();
    CHECK(!Purchase(Host(),0,1));
    CHECK(coop::couch_skills::Install() && loadHook && gearHook);
    OrdinaryCalls();
    puts("PASS both hook addresses captured, normal load and host equipment edits still reach the game doubles");

    Reset();
    CHECK(!Purchase(nullptr,0,1) && !Purchase(Host(),0,3));
    CHECK(!Purchase(Host(),-1,2) && !Purchase(Host(),64,1));
    world.active=false;CHECK(!Purchase(Host(),0,1));world.active=true;
    for(int room:{9,14,22,24}) {world.room=room;CHECK(!Purchase(Host(),0,2));}
    world.room=yyc::kRoomGame;
    for(int object:{287,kControl,kNode}) {world.pending=object;CHECK(!Purchase(Host(),0,1));}
    world.pending=0;
    world.main=false;CHECK(!Purchase(Host(),0,1));world.main=true;
    world.states[35]=1;world.petType=yyc::Real(7);CHECK(!Purchase(Host(),35,2));
    world.points=0;CHECK(!Purchase(Host(),0,1));world.points=2;
    for(int state:{-1,0,2,8}) {world.states[0]=state;CHECK(!Purchase(Host(),0,2));}
    CHECK(!world.creates && !world.pauses && !world.steps);
    Verify();
    puts("PASS invalid choices, solo play, occupied grid, transition, side rooms, Void and invalid pet data never create a grid");

    for(int owner:{1,2}) for(int type:{0,5}) {
        Reset(35);world.petType=yyc::Real(type);
        Host()->x=140;Host()->y=246;
        CHECK(Purchase(Host(),35,owner));
        auto& pet=world.actors.back();
        CHECK(pet.live && pet.object==79 && pet.vars.at(yyc::slot::owner)==Host()->id);
        CHECK(world.rolls==(type==0) && world.petType.real==(type?type:3));
        CHECK(!Purchase(Host(),35,3-owner) && world.points==1 && world.pauses==world.resumes);
        pet.live=false;Verify(true);
    }
    puts("PASS either pad learns Pet with one team point and one pet for the world owner");
    Reset(35);world.pending=79;
    CHECK(Purchase(Host(),35,2) && !world.actors.back().live && !world.rolls);
    Reset(35,Result::NoChange);
    CHECK(!Purchase(Host(),35,1) && !world.actors.back().live && !world.rolls);
    puts("PASS no duplicate pet or companion on failed purchase");

    for(int owner:{1,2}) for(int skill=0;skill<64;++skill) {
        if(skill==35) continue;
        Reset(skill);
        CHECK(Purchase(Host(),skill,owner));
        CHECK(world.points==1 && world.states[skill]==2);
        // Independent topology check. A step away from the centre
        // advances inside a 4x4 quadrant. Crossing a centre seam changes
        // only the horizontal or vertical quadrant bit.
        std::array<int,64> expected;
        expected.fill(-1);
        for(int stride:{1,4}) {
            int offset=skill/stride%4;
            if(offset<3) expected[skill+stride]=1;
            expected[offset?skill-stride:skill^(stride==1?16:32)]=1;
        }
        expected[skill]=expected[63]=2;
        CHECK(world.states==expected);
        CHECK(world.learned.real==2 && world.creates==1 && world.pauses==1 && world.steps==1);
        CHECK(!Purchase(Host(),skill,3-owner) && world.creates==1 && world.points==1);
        Verify(true);OrdinaryCalls();
    }
    puts("PASS 126 synthetic selections dispatch once, isolate starter gear and LoadAsync, preserve both actors and restore routing");

    for(auto result:{Result::NoGrid,Result::TooFew,Result::Duplicate,Result::Invalid,Result::MissingMask,Result::NoChange}) {
        Reset(16,result);
        const auto initial=world.states;
        CHECK(!Purchase(Host(),16,2));
        CHECK(world.steps==int(result==Result::NoChange) && world.creates==1);
        CHECK(world.points==2 && world.states==initial);
        Verify();
        world.result=Result::Success;
        CHECK(Purchase(Host(),16,1) && world.points==1 && world.creates==2);
        Verify(true);
    }
    puts("PASS failed creation, incomplete or malformed node sets and unchanged rejection clean up and permit a fresh attempt");

    for(auto result:{Result::DebitOnly,Result::UnlockOnly}) {
        Reset(0,result);
        CHECK(!Purchase(Host(),0,2) && world.steps==1);
        Verify();VerifySuspended();
    }
    puts("PASS partial debit or partial unlock suspends further private purchases without blocking normal load or gear edits");

    for(auto result:{Result::NoReveal,Result::WrongReveal}) {
        Reset(0,result);
        CHECK(!Purchase(Host(),0,1) && world.steps==1 && world.points==1);
        Verify(true);VerifySuspended();
    }
    puts("PASS orthogonal skill reveals, preserved learned neighbors, missing masks and incomplete or unrelated unlock rejection");

    for(auto fault:{Result::FaultCreate,Result::FaultStep}) {
        Reset(32,fault);
        CHECK(CatchInjected());
        CHECK(world.creates==1 && world.steps==int(fault==Result::FaultStep) && world.points==2);
        Verify();VerifySuspended();
    }
    puts("PASS injected native faults during grid creation and Step release load and input guards, clear transient actors and restore acting");

    Reset(0,Result::StuckNode);
    Purchase(Host(),0,1);
    CHECK(world.points==1 && world.actors[kNodes].live && world.steps==1);
    CHECK(world.actors[kHost].live && world.actors[kGuest].live);
    CHECK(world.pauses==world.resumes && !coop::couch_place::skillChoice);
    VerifySuspended();
    puts("PASS incomplete native cleanup suspends private purchases and leaves original controller and save paths available");
}
