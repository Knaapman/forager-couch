// Compile the production startup hooks against a synthetic runner and pad.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include "../../../native/src/intro.cpp"

#define CHECK(x) do { if(!(x)) {std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);} } while(false)

namespace yyc {
struct CInstance {int id=10001,room=5,object=246;};
RValue Real(double value) {RValue r{};r.real=value;return r;}
double ToReal(const RValue& r) {
    switch(r.kind&kKindMask) {
        case kReal:case kBool:return r.real;
        case kInt32:return r.i32;
        case kInt64:return double(r.i64);
        default:return 0;
    }
}
bool IsNumber(const RValue& r) {
    const auto kind=r.kind&kKindMask;
    return kind==kReal || kind==kInt32 || kind==kInt64;
}
void Free(RValue* r) {*r={};r->kind=kUndefined;}
uintptr_t g_imageDelta=0;
}

namespace sim {
using namespace yyc;
RValue Int(int value) {auto r=Real(0);r.kind=kInt32;r.i32=value;return r;}
constexpr int optionsId=19;
enum class Manual { None, KeyDown, KeyEdge, MouseDown, MouseEdge };
struct Runner {
    CInstance picker, replacement;
    RValue gamepad=Int(3),options=Int(optionsId),choice=Int(0);
    Manual manual=Manual::None;
    int pad=1,listSize=6,nativeSteps=0,nativeDestroy=0,roomRequests=0,logoCreated=0,listWrites=0;
    bool connected=true,listExists=true,live=true,replace=false,active=true;
    bool hasIndex=true,hasOptions=true,canDestroy=true,canTravel=true,store=true;
    RValue initialized=Real(1),fade=Real(0),timer=Real(0);
    int savedPad=-1,savedChoice=-1;
};
Runner s;

void __cdecl StockStep(CInstance*,CInstance*) {++s.nativeSteps;}
void __cdecl NativeLogo(CInstance* self,CInstance* other) {
    CHECK(self==&s.picker && other==&s.replacement);
    ++s.logoCreated;
}
void __cdecl NativeDestroy(RValue* out,CInstance* self,CInstance*,int argc,RValue* args) {
    CHECK(self==&s.picker && argc==0 && !args && s.live);
    ++s.nativeDestroy;
    s.savedPad=int(ToReal(s.gamepad));
    s.savedChoice=int(ToReal(s.choice));
    s.live=false;
    s.picker.room=7;
    *out=Real(0);
}

void Prepare() {
    using namespace coop;
    s=Runner{};
    startupPending=true;
    inputStep=StockStep;
    g_origHumbleCreate=g_origHopFrogCreate=NativeLogo;
}
void Step() {coop::InputFrame(&s.picker,&s.replacement);}
void StockOnly() {
    CHECK(s.nativeSteps==1 && !s.nativeDestroy && !s.listWrites);
    CHECK(s.gamepad.kind==kInt32 && s.gamepad.i32==3);
}
}

namespace yyc {
using sim::s;
double GetBuiltinReal(CInstance* self,uint32_t key) {
    CHECK(self);
    if(key==va::YYVar_room) return self->room;
    if(key==va::YYVar_id) return self->id;
    CHECK(key==va::YYVar_object_index);
    return self->object;
}
CInstance* FindInstance(int id) {
    if(!s.live || id!=s.picker.id) return nullptr;
    return s.replace ? &s.replacement : &s.picker;
}
bool IsDeactivated(const CInstance* self) {return self==&s.picker && !s.active;}
bool GetVar(int id,int key,RValue* out) {
    CHECK(id==s.picker.id && out);
    switch(key) {
        case 0x596:*out=s.initialized;return true;
        case 0x790:*out=s.fade;return true;
        case 0x5db:*out=s.timer;return true;
        default:CHECK(false);return false;
    }
}
RValue* GlobalVar(int key) {
    if(key==0x52E) return s.hasIndex ? &s.gamepad : nullptr;
    CHECK(key==0x6BD);
    return s.hasOptions ? &s.options : nullptr;
}
double CallReal(CInstance* self,const char* name,std::initializer_list<double> args) {
    using sim::Manual;
    CHECK(self==&s.picker);
    if(!std::strcmp(name,"keyboard_check")) return s.manual==Manual::KeyDown;
    if(!std::strcmp(name,"keyboard_check_pressed")) return s.manual==Manual::KeyEdge;
    if(!std::strcmp(name,"mouse_check_button")) return s.manual==Manual::MouseDown;
    if(!std::strcmp(name,"mouse_check_button_pressed")) return s.manual==Manual::MouseEdge;
    const auto a=args.begin();
    if(!std::strcmp(name,"gamepad_is_connected")) {
        CHECK(args.size()==1 && a[0]==s.pad);
        return s.connected;
    }
    CHECK(args.size() && a[0]==sim::optionsId);
    if(!std::strcmp(name,"ds_exists")) return s.listExists;
    if(!std::strcmp(name,"ds_list_size")) return s.listSize;
    CHECK(args.size()>=2 && a[1]==5);
    if(!std::strcmp(name,"ds_list_find_value")) return ToReal(s.choice);
    CHECK(!std::strcmp(name,"ds_list_set") && args.size()==3);
    ++s.listWrites;
    if(s.store) s.choice=Real(a[2]);
    return 0;
}
BuiltinFn BuiltinAddress(const char* name) {
    CHECK(!std::strcmp(name,"instance_destroy"));
    return s.canDestroy ? sim::NativeDestroy : nullptr;
}
bool CallBuiltin(const char* name,CInstance* self,int argc,RValue* args,RValue* out) {
    CHECK(self==&s.picker);
    if(!std::strcmp(name,"instance_destroy")) {
        if(!s.canDestroy) return false;
        sim::NativeDestroy(out,self,self,argc,args);
        return true;
    }
    if(!std::strcmp(name,"ds_list_find_value")) {
        CHECK(argc==2 && args && ToReal(args[0])==sim::optionsId && ToReal(args[1])==5);
        *out=s.choice;
        return true;
    }
    if(!std::strcmp(name,"ds_list_set")) {
        CHECK(argc==3 && args && ToReal(args[0])==sim::optionsId && ToReal(args[1])==5);
        CallReal(self,name,{ToReal(args[0]),ToReal(args[1]),ToReal(args[2])});
        *out=Real(0);
        return true;
    }
    CHECK(!std::strcmp(name,"room_goto") && argc==1 && args && ToReal(*args)==5 && s.logoCreated>0);
    ++s.roomRequests;
    *out=Real(0);
    return s.canTravel;
}
}

namespace couch_input {int StartupPad(){return sim::s.pad;}}
namespace coop {void Log(const char*,...) {}}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID,LPVOID,LPVOID*) {return MH_ERROR_UNSUPPORTED_FUNCTION;}
extern "C" const char* WINAPI MH_StatusToString(MH_STATUS) {return "fixture";}

int main() {
    using namespace sim;
    for(int pad=0;pad<4;++pad) {
        Prepare();s.pad=pad;Step();
        CHECK(s.nativeDestroy==1 && !s.nativeSteps && !s.roomRequests && s.listWrites==1);
        CHECK(s.savedPad==pad && s.savedChoice==2 && s.picker.room==7);
    }
    std::puts("PASS stock picker Destroy saves Controller once for each available logical pad and reaches the title without a Start input");

    for(auto manual:{Manual::KeyDown,Manual::KeyEdge,Manual::MouseDown,Manual::MouseEdge}) {
        Prepare();s.manual=manual;Step();StockOnly();
        s.manual=Manual::None;Step();
        CHECK(s.nativeSteps==2 && !s.nativeDestroy && !s.listWrites);
    }
    std::puts("PASS held or freshly pressed keyboard and mouse controls leave the picker to the player for the rest of startup");

    for(int guard=0;guard<19;++guard) {
        Prepare();
        switch(guard) {
            case 0:s.pad=-1;break;
            case 1:s.connected=false;break;
            case 2:s.hasIndex=false;break;
            case 3:s.hasOptions=false;break;
            case 4:s.listExists=false;break;
            case 5:s.listSize=5;break;
            case 6:s.choice.kind=kUndefined;break;
            case 7:s.choice=Real(std::numeric_limits<double>::quiet_NaN());break;
            case 8:s.choice=Real(4);break;
            case 9:s.picker.room=7;break;
            case 10:s.picker.object=247;break;
            case 11:s.live=false;break;
            case 12:s.replace=true;break;
            case 13:s.initialized=Real(0);break;
            case 14:s.fade=Real(1);break;
            case 15:s.timer=Real(1);break;
            case 16:s.pad=4;break;
            case 17:s.options.kind=kUndefined;break;
            case 18:s.active=false;break;
        }
        Step();StockOnly();
    }
    std::puts("PASS missing devices, invalid picker and option state, and unavailable stock settings preserve the native step");

    Prepare();s.canDestroy=false;Step();
    CHECK(s.nativeSteps==1 && !s.nativeDestroy && s.gamepad.kind==kInt32 && s.gamepad.i32==3 && ToReal(s.choice)==0);
    Prepare();s.store=false;Step();
    CHECK(s.nativeSteps==1 && !s.nativeDestroy && s.gamepad.kind==kInt32 && s.gamepad.i32==3 && ToReal(s.choice)==0);
    std::puts("PASS an unavailable native Destroy or rejected choice preserves both prior settings and falls back to the picker");

    Prepare();coop::EndIntro();Step();StockOnly();
    Prepare();Step();CHECK(s.nativeDestroy==1);
    s.picker.room=5;s.live=true;Step();
    CHECK(s.nativeDestroy==1 && s.nativeSteps==1 && s.listWrites==1);
    std::puts("PASS disarmed or already completed startup cannot select another input method on later screens");

    Prepare();
    coop::HumbleCreateHook(&s.picker,&s.replacement);
    CHECK(s.logoCreated==1 && s.roomRequests==1 && !s.nativeDestroy);
    s.canTravel=false;
    coop::HopFrogCreateHook(&s.picker,&s.replacement);
    CHECK(s.logoCreated==2 && s.roomRequests==2 && !s.nativeDestroy);
    std::puts("PASS each logo runs its native Create first and only requests the normal input picker room");
}
