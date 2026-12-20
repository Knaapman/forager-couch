#include "couch_dig.h"
#include "couch.h"
#include "couch_home.h"
#include "couch_items.h"
#include "log.h"
#include "puppet.h"

#include <algorithm>
#include <cmath>

namespace coop::couch_dig {
namespace {
using namespace yyc;
// 4.1.9, Steam build 6160665. UseShovel(item) chooses the area from
// GearGet(1,2), checks terrain and invokes CreateDirt, dig spots and
// drops itself. Its return value is zero even when several tiles change.
constexpr uint32_t kUseShovel=0x006E6520;
constexpr uint32_t kGetSelectionDirt=0x004E5D00;
constexpr int kSelection=0x797;
constexpr int kOptions=0x6BD,kGear=0x535,kShovelSlot=1;
constexpr int kEat=0x1C9,kEnergy=0x1DF,kEnergyDmg=0x1E0,kEnergyMax=0x1E2;
constexpr int fields[]={kEnergy,kEnergyDmg,kEat};
using Scratch=RValue[3];

bool Unavailable(const char* message) {
    static ULONGLONG next=0;
    const auto now=GetTickCount64();
    if(now>=next) {
        next=now+2400;
        home::Notify(message,2);
        Log("couch: P2 shovel unavailable (%s)",message);
    }
    return false;
}
int Actor(CInstance* p) {
    if(!p || IsDeactivated(p) || GetBuiltinReal(p,va::YYVar_object_index)!=obj::player) return -1;
    const auto id=GetBuiltinReal(p,va::YYVar_id);
    return id>0 && id<2147483647 && std::floor(id)==id && FindInstance(int(id))==p ? int(id) : -1;
}
bool Live(int id,CInstance* p) {
    return FindInstance(id)==p && !IsDeactivated(p);
}
bool HasTool(CInstance* p,int id,int tool) {
    // Match the exact equipped shovel on both characters. A toolbar
    // entry left over after an upgrade isn't evidence of ownership.
    RValue gear{},len{};
    bool ok=false;
    if(GetVar(id,kGear,&gear) && (gear.kind&kKindMask)==kArray &&
       CallBuiltin("array_length_1d",p,1,&gear,&len) && IsNumber(len)) {
        const double n=ToReal(len);
        if(n>kShovelSlot && n<=128 && n==std::floor(n)) {
            const auto v=ArrayElement(&gear,kShovelSlot);
            ok=IsNumber(v) && ToReal(v)==tool;
        }
    }
    Free(&len);Free(&gear);
    return ok;
}
bool Controller(CInstance* p) {
    // With mouse input UseShovel reads the system cursor, which can be
    // on a different island. Never change the global setting here.
    const auto* options=GlobalVar(kOptions);
    if(!options || !IsNumber(*options)) return false;
    const double list=ToReal(*options);
    if(!(list>=0 && list<1e9 && list==std::floor(list))) return false;
    const auto exists=CallReal(p,"ds_exists",{list,kDsTypeList});
    const auto count=std::isfinite(exists) && exists!=0 ? CallReal(p,"ds_list_size",{list}) : 0.;
    const auto input=count>=6 ? CallReal(p,"ds_list_find_value",{list,5}) : 0.;
    // The native branch compares option 5 to zero (mouse).
    return std::isfinite(input) && input!=0;
}
bool Number(int id,int key,RValue& out) {
    return GetVar(id,key,&out) && IsNumber(out) && std::isfinite(ToReal(out));
}
// GetSelectionDirt() reads PlayerFind().selectionData[1] == 6. The guest
// has a private selection array from objPlayer Create but no Step to set
// its shovel cursor. Only change that one number for this native call.
bool PrivateSelection(CInstance* second,int host,int guest,RValue& saved) {
    RValue a{},b{},len{};
    bool ok=GetVar(host,kSelection,&a) && (a.kind&kKindMask)==kArray && a.ptr &&
        GetVar(guest,kSelection,&b) && (b.kind&kKindMask)==kArray && b.ptr && a.ptr!=b.ptr &&
        CallBuiltin("array_length_1d",second,1,&b,&len) && IsNumber(len) &&
        ToReal(len)>=2 && ToReal(len)<=128;
    if(ok) {
        const auto sel=ArrayElement(&b,1);
        ok=IsNumber(sel) && std::isfinite(ToReal(sel));
        if(ok) saved=sel;
    }
    Free(&len);Free(&b);Free(&a);
    return ok;
}
// EnergyDmg debits self, consuming any pending meal before energy. The
// puppet skips the native player step. Give the script an empty meal and
// a full meter so it can calculate the cost of the tiles it actually digs
// without triggering the host's hunger dialogue. Restore the puppet's
// original values on every exit. The only lasting debit goes to P2 below.
bool Invoke(CInstance* second,int id,int tool,double cap,Scratch& saved,RValue& selection,double& cost) {
    bool ran=false;
    bool changed=false;
    RValue dirt=Real(6),checkDirt{};
    RValue result{},remaining{},item=Real(tool),full=Real(cap),zero=Real(0);
    RValue* args[]={&item};
    puppet::BeginActing(couch::GuestPeer());
    __try {
        if(puppet::IsActing() && puppet::ActingPlayer()==couch::GuestPeer() && puppet::Instance(couch::GuestPeer())==second) {
            SetVar(id,kEnergy,&full);
            SetVar(id,kEnergyDmg,&zero);
            SetVar(id,kEat,&zero);
            RValue check[3]{};
            bool ready=true;
            for(int i=0;i<3;++i) {
                if(!Number(id,fields[i],check[i]) || ToReal(check[i])!=(i==0?cap:0.)) ready=false;
                Free(&check[i]);
            }
            if(ready) {
                changed=true;
                SetVarAt(id,kSelection,1,&dirt);
                At<ScriptFn>(kGetSelectionDirt)(second,second,&checkDirt,0,nullptr);
                ready=IsNumber(checkDirt) && ToReal(checkDirt)==1;
            }
            if(ready) {
                At<ScriptFn>(kUseShovel)(second,second,&result,1,args);
                if(Live(id,second) && puppet::Instance(couch::GuestPeer())==second && Number(id,kEnergy,remaining)) {
                    cost=cap-ToReal(remaining);
                    ran=cost>=0 && cost<=cap;
                }
            }
        }
    } __finally {
        puppet::EndActing();
        if(Live(id,second) && puppet::Instance(couch::GuestPeer())==second) {
            if(changed) SetVarAt(id,kSelection,1,&selection);
            for(int i=0;i<3;++i) SetVar(id,fields[i],&saved[i]);
        }
        Free(&checkDirt);
        Free(&remaining);
        Free(&result);
    }
    return ran;
}
} // namespace

bool Use(CInstance* first,CInstance* second,int tool) {
    if(!first || !second || first==second || !couch::Active() || puppet::IsActing() ||
       puppet::Instance(couch::GuestPeer())!=second || home::SettingsOpen() || couch_input::SharedMenu() ||
       couch_items::BagOpen(2) || couch::P1Down()) return false;
    const int host=Actor(first),guest=Actor(second);
    if(host<0 || guest<0 || host==guest || couch_items::NativeUI(first)) return false;
    if(GetBuiltinReal(first,va::YYVar_room)!=kRoomGame || GetBuiltinReal(second,va::YYVar_room)!=kRoomGame)
        return Unavailable("dig in the overworld");
    const double x=GetBuiltinReal(second,va::YYVar_x),y=GetBuiltinReal(second,va::YYVar_y);
    if(!(x>=0 && y>=0 && x<1344 && y<1344)) return false;
    auto& p=home::Data();
    if(!(p.hp>0 && p.energy>=0 && p.energy<=p.energyMax)) return false;
    if(p.energy<=0) return Unavailable("eat before digging");
    if((tool!=120 && (tool<187 || tool>190)) || p.tool!=tool ||
       !HasTool(first,host,tool) || !HasTool(second,guest,tool))
        return Unavailable("check shared shovel");
    if(!Controller(first)) return Unavailable("choose controller input");
    RValue selection{};
    if(!PrivateSelection(second,host,guest,selection)) return Unavailable("check shovel cursor");
    Scratch saved{};
    RValue limit{};
    bool ready=Number(guest,kEnergyMax,limit) && ToReal(limit)>=10 && ToReal(limit)<=100000;
    for(int i=0;i<3;++i) ready=ready && Number(guest,fields[i],saved[i]);
    double cost=0;
    const bool ran=ready && Invoke(second,guest,tool,ToReal(limit),saved,selection,cost);
    for(auto& value:saved) Free(&value);
    Free(&limit);
    if(!Live(host,first) || !Live(guest,second) || puppet::Instance(couch::GuestPeer())!=second ||
       !couch::Active() || GetBuiltinReal(first,va::YYVar_room)!=kRoomGame) return false;
    if(!ran) return Unavailable("shovel unavailable");
    if(cost>0) {
        p.energy=(std::max)(0.f,p.energy-float(cost));
        home::Dirty();
        couch_items::Harvest(16*std::floor(x/16)+8,16*std::floor(y/16)+8);
        couch_input::Vibrate(party::Seat(),.27f,58);
        Log("couch: P2 shovel %d at %.1f,%.1f cost %.3f energy %.2f",tool,x,y,cost,p.energy);
    }
    return true;
}
} // namespace coop::couch_dig
