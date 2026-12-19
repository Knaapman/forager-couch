// Adapted from melogo5/forager-coop skilltab.cpp (MIT). Only the final
// confirm needs the game's grid. Never load a save on top of a live world.
#include "couch_skills.h"
#include "couch.h"
#include "couch_place.h"
#include "puppet.h"
#include "log.h"
#include "MinHook.h"

namespace coop::couch_skills {
namespace {
using namespace yyc;
constexpr int grid=231, node=232, transition=287;
constexpr int index=0x7b6, shown=0x7b8, card=0x7ba, selection=0x7be, focus=0x790, charge=0x544;
constexpr uint32_t loadAsync=0x00519bd0, skillStep=0x00e39df0;
constexpr uint32_t gearEdit=0x006caac0,mainZone=0x00834420;
ScriptFn load=nullptr,gear=nullptr;
thread_local bool creating=false;
bool suspended=false;
RValue* __cdecl Load(CInstance* p,CInstance* other,RValue* r,int n,RValue** args) {
    return creating ? r : load(p,other,r,n,args);
}
// See upstream character.cpp and PLAYTEST8 #17. The tree avatar runs
// Player.Create, which otherwise sends starter gear to the saved player.
// Only suppress the temporary avatar's edits, never real skill effects.
RValue* __cdecl Gear(CInstance* p,CInstance* other,RValue* r,int n,RValue** args) {
    if(creating && p && GetBuiltinReal(p,va::YYVar_object_index)==obj::player) {
#ifdef COUCH_INPUT_TEST
        Log("skill: ignored starter gear on grid creation");
#endif
        return r;
    }
    return gear(p,other,r,n,args);
}
bool Main(CInstance* p) {
    RValue result{};
    At<ScriptFn>(mainZone)(p,p,&result,0,nullptr);
    bool ok=(IsNumber(result) || (result.kind&kKindMask)==kBool) && ToReal(result)==1;
    Free(&result);
    return ok;
}
std::vector<int> Instances(CInstance* p,int object) {
    std::vector<int> ids;
    const int count=int(CallReal(p,"instance_number",{double(object)}));
    for(int i=0;i<count;++i) {
        int id=int(CallReal(p,"instance_find",{double(object),double(i)}));
        if(FindInstance(id)) ids.push_back(id);
    }
    return ids;
}
void Set(int id,int key,double x) {
    auto v=Real(x);
    SetVar(id,key,&v);
}
void Retire(int id,int object) {
    auto* a=FindInstance(id);
    if(a && GetBuiltinReal(a,va::YYVar_object_index)==object)
        CallReal(a,"instance_destroy",{double(id)});
}
void DropAvatar(CInstance* first,const std::vector<int>& players) {
    for(int id:Instances(first,obj::player))
        if(std::find(players.begin(),players.end(),id)==players.end()) Retire(id,obj::player);
}
// objSkill.Step queries positions 48 pixels to either side of the
// destination coordinates. Newly created cards start together and normally
// move there over many Steps. Finish that layout on the disposable grid.
constexpr int destinationX=0x85c,destinationY=0x85e;
constexpr double spacing=48;
using Cards=std::array<int,64>;
bool Neighbor(int a,int b) {
    return std::abs(Column(a)-Column(b))+std::abs(Row(a)-Row(b))==1;
}
double Coordinate(int id,int key) {
    RValue value{};
    const double n=GetVar(id,key,&value) && IsNumber(value)?ToReal(value):0;
    Free(&value);
    return std::isfinite(n) && std::abs(n)<4096?n:0;
}
#ifdef COUCH_INPUT_TEST
void TraceLayout(const Cards& cards,int skill,const Tree& tree,const char* stage) {
    for(int n=0;n<64;++n) if(n==skill || Neighbor(n,skill)) {
        auto* a=FindInstance(cards[n]);
        if(!a) continue;
        Log("skill %s %d id %d state %d image %.1f pos %.1f,%.1f dest %.1f,%.1f scale %.2f,%.2f",stage,n,
            cards[n],tree.states[n],GetBuiltinReal(a,va::YYVar_image_index),GetBuiltinReal(a,va::YYVar_x),
            GetBuiltinReal(a,va::YYVar_y),Coordinate(cards[n],destinationX),Coordinate(cards[n],destinationY),
            GetBuiltinReal(a,va::YYVar_image_xscale),GetBuiltinReal(a,va::YYVar_image_yscale));
    }
}
#endif
bool Arrange(CInstance* first,const Cards& cards,int skill) {
    const double x=Coordinate(cards[skill],destinationX),y=Coordinate(cards[skill],destinationY);
    // Keep the selected card at the game's destination. An unset origin
    // uses the centre of rmSkillGrid (1280 x 720, upstream skilltab.cpp).
    const double originX=x?x-spacing*Column(skill):640-3.5*spacing;
    const double originY=y?y-spacing*Row(skill):360-3.5*spacing;
    for(int n=0;n<64;++n) {
        auto* a=FindInstance(cards[n]);
        if(!a || GetBuiltinReal(a,va::YYVar_object_index)!=node) return false;
        const double tx=originX+spacing*Column(n),ty=originY+spacing*Row(n);
        Set(cards[n],destinationX,tx);
        Set(cards[n],destinationY,ty);
        SetBuiltinReal(a,va::YYVar_x,tx);
        SetBuiltinReal(a,va::YYVar_y,ty);
        SetBuiltinReal(a,va::YYVar_image_xscale,1);
        SetBuiltinReal(a,va::YYVar_image_yscale,1);
    }
    // Ask the runner's spatial query before committing a point. A card
    // without a collision mask cannot reveal its branch.
    bool ok=true;
    for(int n=0;n<64;++n) if(Neighbor(n,skill)) {
        const double tx=originX+spacing*Column(n),ty=originY+spacing*Row(n);
        const double found=CallReal(first,"instance_position",{tx,ty,node});
        if(found!=cards[n]) {
            Log("skill: neighbor %d at %.1f,%.1f expected %d found %.0f",n,tx,ty,cards[n],found);
            ok=false;
        }
    }
    return ok;
}
bool Revealed(const Tree& before,const Tree& after,int skill) {
    for(int n=0;n<64;++n) if(n!=skill) {
        const int expected=Neighbor(n,skill)?(std::max)(1,before.states[n]):before.states[n];
        if(after.states[n]!=expected) {
            Log("skill: topology mismatch %d expected %d got %d",n,expected,after.states[n]);
            return false;
        }
    }
    return true;
}
void Apply(CInstance* first,int host,int skill,const Tree& before,const std::vector<int>& players) {
    creating=true;
    const int control=int(CallReal(first,"instance_create_depth",{0,0,-15000,grid}));
    creating=false;
    // The grid normally owns an avatar in room 9. Use the existing save
    // owner instead. Never touch either of the pre-existing players.
    DropAvatar(first,players);
    const auto nodes=Instances(first,node);
    int target=-1;
    Cards cards{};
    bool ok=FindInstance(control) && nodes.size()==64;
    for(int id:nodes) {
        int n=couch_tools::Number(id,index);
        if(n<0 || n>=64 || cards[n]) {ok=false;continue;}
        cards[n]=id;
        if(n==skill) target=id;
        if(auto* a=FindInstance(id)) SetBuiltinReal(a,va::YYVar_image_index,(std::max)(0,before.states[n]));
    }
    if(ok && target>0 && FindInstance(host)==first && FindInstance(target) &&
       Instances(first,obj::player)==players) {
#ifdef COUCH_INPUT_TEST
        TraceLayout(cards,skill,before,"created");
#endif
        const bool positioned=Arrange(first,cards,skill);
#ifdef COUCH_INPUT_TEST
        TraceLayout(cards,skill,before,"placed");
#endif
        if(!positioned) return;
        Set(control,shown,1);
        // The native panel and selected card have already appeared in
        // our view. Resolve their opening animation before the final Step.
        Set(control,0x40c,0);
        Set(target,0x596,1);
        Set(target,0x59,100);
        Set(target,0x78f,0);
        Set(control,selection,target);
        Set(control,card,target);
        Set(target,focus,1);
        // The pad has already completed its uninterrupted hold. Pass its
        // final frame to the native event for costs, neighbors and effects.
        Set(target,charge,1);
        auto* chosen=FindInstance(target);
        if(!chosen) return;
        couch_place::skillChoice=chosen;
        At<EventFn>(skillStep)(chosen,chosen);
        couch_place::skillChoice=nullptr;
#ifdef COUCH_INPUT_TEST
        if(FindInstance(host)==first) TraceLayout(cards,skill,Read(first),"after");
#endif
    }
}
bool Clean(CInstance* first,const std::vector<int>& players) {
    // Both object types were absent before the synchronous grid creation.
    for(int id:Instances(first,node)) Retire(id,node);
    for(int id:Instances(first,grid)) Retire(id,grid);
    DropAvatar(first,players);
    return Instances(first,obj::player)==players && Instances(first,node).empty() && Instances(first,grid).empty();
}
// The ordinary tree returns through ApplyPatches, which creates one
// companion for the world. The private tree has no room reload. Match
// upstream skills.cpp here, once, only after a verified Pet purchase.
constexpr int kPetSkill=35,kPet=79,kPetType=0x6E8;
bool PetDataAvailable() {
    const auto* value=GlobalVar(kPetType);
    if(!value || !IsNumber(*value)) return false;
    const double type=ToReal(*value);
    return type>=0 && type<=5 && type==std::floor(type);
}
void WelcomePet(CInstance* first,int host) {
    if(FindInstance(host)!=first || IsDeactivated(first) ||
       GetBuiltinReal(first,va::YYVar_room)!=kRoomGame || !Main(first) ||
       CallReal(first,"instance_exists",{transition}) ||
       CallReal(first,"instance_exists",{kPet}) || !PetDataAvailable()) return;
    const double x=GetBuiltinReal(first,va::YYVar_x),y=GetBuiltinReal(first,va::YYVar_y);
    const double depth=GetBuiltinReal(first,va::YYVar_depth);
    if(!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(depth)) return;
    if(ToReal(*GlobalVar(kPetType))==0) {
        const double type=CallReal(first,"irandom_range",{1,5});
        if(!(type>=1 && type<=5 && type==std::floor(type)) || !PetDataAvailable()) return;
        *GlobalVar(kPetType)=Real(type);
    }
    const double created=CallReal(first,"instance_create_depth",{x,y,depth,kPet});
    if(!(created>0 && created<2147483647 && created==std::floor(created))) return;
    auto* pet=FindInstance(int(created));
    if(pet && GetBuiltinReal(pet,va::YYVar_object_index)==kPet && FindInstance(host)==first) {
        Set(int(created),slot::owner,host);
        Log("skill: team pet %d owner %d",int(created),host);
    }
}
void WelcomeOnHost(CInstance* first,int host) {
    const auto acting=puppet::PauseActing();
    __try { WelcomePet(first,host); }
    __finally { puppet::ResumeActing(acting); }
}
bool Commit(CInstance* first,int host,int skill,const Tree& before,const std::vector<int>& players) {
    const auto acting=puppet::PauseActing();
    bool clean=false;
    // The outer Step hook can recover from a native fault. The menu must
    // never leave the ordinary save loader or either controller redirected.
    suspended=true;
    __try {Apply(first,host,skill,before,players);}
    __finally {
        creating=false;
        couch_place::skillChoice=nullptr;
        puppet::ResumeActing(acting);
        if(FindInstance(host)==first) clean=Clean(first,players);
    }
    return clean;
}
}
bool Install() {
    return MH_CreateHook(At<void*>(loadAsync),reinterpret_cast<void*>(&Load),
                         reinterpret_cast<void**>(&load))==MH_OK &&
           MH_CreateHook(At<void*>(gearEdit),reinterpret_cast<void*>(&Gear),
                         reinterpret_cast<void**>(&gear))==MH_OK;
}
bool Purchase(CInstance* first,int skill,int owner) {
    if(!first || !couch::Active() || (owner!=1 && owner!=2) || skill<0 || skill>=64 ||
       creating || suspended || couch_place::skillChoice || !load || !gear ||
       GetBuiltinReal(first,va::YYVar_room)!=kRoomGame ||
       GetBuiltinReal(first,va::YYVar_object_index)!=obj::player ||
       CallReal(first,"instance_exists",{transition}) || CallReal(first,"instance_exists",{grid}) ||
       CallReal(first,"instance_exists",{node}) || !Main(first)) return false;
    const Tree before=Read(first);
    if(!before.valid || before.points<1 || before.states[skill]!=1) return false;
    if(skill==kPetSkill && !PetDataAvailable()) return false;
    const auto host=int(GetBuiltinReal(first,va::YYVar_id));
    const auto players=Instances(first,obj::player);
    if(std::find(players.begin(),players.end(),host)==players.end()) return false;
    const bool clean=Commit(first,host,skill,before,players);
    if(FindInstance(host)!=first) return false;
    const auto after=Read(first);
    const bool success=clean && after.valid && after.points==before.points-1 &&
        after.states[skill]==2 && Revealed(before,after,skill);
    const bool unchanged=after.valid && after.points==before.points && after.states==before.states;
    suspended=!clean || (!success && !unchanged);
    if(success && skill==kPetSkill) WelcomeOnHost(first,host);
    Log("couch: P%d team skill %d points %d -> %d learned %d clean %d suspended %d",owner,skill,before.points,after.points,int(success),int(clean),int(suspended));
    return success;
}
} // namespace coop::couch_skills
