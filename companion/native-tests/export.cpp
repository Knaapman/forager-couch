// Exercise the real compiled producer with an isolated fake runner.
// This console test is not part of local-sources.txt and never loads version.dll.
#include "../../native/src/couch_companion.cpp"
#include "../../native/src/phone_panel.cpp"
#include <cassert>
#include <filesystem>
#include <fstream>
namespace fs=std::filesystem;
using namespace coop;
static int reads=0,berries=24,bricks=0;
static std::vector<std::string> labels;
namespace coop {void Log(const char*,...) {}}
static std::vector<unsigned char> pixels(phone::bytes);
static bool target=false;
namespace coop::gui {
void Fill(const Rect&,int,double) {}
void Text(double,double,const std::string& value,double size,int,int) {assert(size>0); labels.push_back(value);}
void SpritePart(int sprite,int frame,double,double,double w,double h,double,double,double sx,double sy,int) {
    assert(sprite>=0 && frame>=0 && w>0 && h>0 && sx>0 && sy>0);
}
}
namespace yyc {
RValue Real(double d) {RValue v{};v.real=d;return v;}
BuiltinFn BuiltinAddress(const char*) {
    return [](RValue*,CInstance*,CInstance*,int,RValue*){};
}
bool CallBuiltin(const char* name,CInstance*,int,RValue*,RValue* value) {
    if(std::string(name)=="array_height_2d"){*value=Real(8);return true;}
    if(std::string(name)=="array_length_2d"){*value=Real(1);return true;}
    assert(std::string(name)=="buffer_get_address");
    value->kind=kPtr;value->ptr=pixels.data();return true;
}
double CallReal(CInstance*,const char* name,std::initializer_list<double>) {
    const std::string fn(name);
    if(fn=="surface_create")return 11;
    if(fn=="surface_get_target")return target?11:-1;
    if(fn=="surface_set_target"){assert(!target);target=true;}
    if(fn=="surface_reset_target"){assert(target);target=false;}
    if(fn=="buffer_get_size")return phone::bytes;
    if(fn=="buffer_get_surface"){
        assert(!target);
        auto front=pixels.data()+(phone::width+1)*4;
        auto back=pixels.data()+phone::bytes-(phone::width+2)*4;
        front[0]=225;front[1]=85;front[2]=40;
        back[0]=32;back[1]=134;back[2]=215;
    }
    return 1;
}
CInstance* FindInstance(int id) {return reinterpret_cast<CInstance*>(static_cast<intptr_t>(id));}
double GetBuiltinReal(CInstance*,uint32_t) {return 10;}
bool IsDeactivated(const CInstance*){return false;}
bool GetVarAt(int,int,int index,RValue* out){
    out->real=index==0?100:0; return true;
}
bool GetVar(int,int slot,RValue* out) {
    if(slot==coop::probe::buffSlot){out->kind=kArray;return true;}
    ++reads;
    out->real=slot==0x576?5:slot==0x1E2?100:slot==0x1DF?75:slot==0x10C?12.5:3;
    return true;
}
bool IsNumber(const RValue&) {return true;}
double ToReal(const RValue& r) {return r.real;}
void Free(RValue*) {}
}
namespace coop::couch {
bool GuestFrozen(int,int){return false;}
bool P1Down(){return false;}
bool P2Down(){return false;}
RescueMeter RescueState(){return {};}
}
namespace coop::home { Settings& Config(){static Settings s;return s;} bool settings=false; bool SettingsOpen(){return settings;} Partner& Data(int) {static Partner g;return g;} }
namespace coop::couch_items {
void DrawIcon(yyc::CInstance*,int item,double,double,double size){assert(item>=0 && size>0);}
int PhoneUseKind(yyc::CInstance*,int item){return item==54?1:0;}
std::string PhoneUse(yyc::CInstance*,int seat,int item,int expected) {
    if(item!=54 || expected!=berries || seat!=4) return "Test meal refused.";
    --berries;return {};
}
bool Backpack(yyc::CInstance*,std::map<int,int>& counts) {
    counts={{0,143},{1,12-bricks*2},{4,4-bricks},{54,berries}};return true;
}
std::string Label(yyc::CInstance*,int item){return item==54?"Berry":item==0?"Wood":"Coal";}
std::string ValueLabel(yyc::CInstance*,int item){return item==54?"value 1.5 C":"value 1 C";}
std::vector<std::string> DescriptionLines(int,bool){return {"A \"quoted\" \\ test","with two lines."};}
}
namespace coop::couch_craft {
std::vector<companion::Work> PhoneJobs(yyc::CInstance*) {
    return {{4,3001,1,62,"Brick","furnace",false}};
}
std::string PhoneCraft(yyc::CInstance*,int seat,int item,int station,const std::vector<std::pair<int,int>>& needs) {
    const std::vector<std::pair<int,int>> expected{{4,1},{1,2}};
    if(seat!=1 || station!=3001 || item!=23 || needs!=expected || bricks) return "Test order refused.";
    ++bricks;return {};
}
std::vector<companion::Recipe> VisibleRecipes(yyc::CInstance*) {
    companion::Recipe r{23,"Brick","furnace",{{4,1},{1,2}}};
    r.stock={{4,82},{1,930}};
    if(!bricks) r.stations[1]=3001;
    return {r};
}
}
namespace coop::couch_build {
std::vector<companion::Recipe> VisibleBuildings() {return {{109,"Furnace","industry",{{1,10}}}};}
}
namespace coop::couch_trade {void PhoneRows(companion::Journal&) {}}
namespace coop::couch_land {void PhoneRows(companion::Journal&) {}}
namespace coop::companion {
Journal ReadJournal(yyc::CInstance*) {
    Journal out{{{114,"Axe"}},{{0,true}},{{0,64,false}}};
    out.requests.push_back({0,54,"Berry","island d3","8"});
    out.vault.push_back({4,54,"Berry","stored 3","3"});
    out.market.push_back({4,0,"Wood","buy 3","3"});
    out.lands.push_back({4,-1,"a1","owned","a1"});
    return out;
}
std::pair<std::string,std::string> SkillText(int) {return {"Industry","Smelt"};}
std::pair<std::string,std::string> FeatText(int) {return {"Hidden","Mine"};}
}
void run(bool covered=false) {
    companion::Tick(yyc::FindInstance(10),covered,0,9,10,15);
    for(int i=0;i<200 && companion::pending;++i) Sleep(10);
    assert(!companion::pending);
    Sleep(350);
}
// Interop mode only. Run the production publisher, action mailbox and menu
// layout against fake actors and a synthetic pixel buffer in a fresh directory.
int simulate(const fs::path& folder){
    const auto end=GetTickCount64()+45000;
    auto* player=yyc::FindInstance(10);
    unsigned mask=0;
    while(GetTickCount64()<end && !fs::exists(folder/"finish-test")) {
        companion::Tick(player,false,0,9,10,15);
        labels.clear();
        phone::Draw(player);
        assert(!target);
        if(!labels.empty()) {
            const auto data=std::atomic_load(&phone::requested);
            if(data && labels.size()>3 && data->pages[4].title==labels[1]) {
                const auto& page=data->pages[4];
                assert(!page.title.empty() && !page.rows.empty());
                const auto menu=data->seats[4].menu;
                if(menu==phone::Goals) {
                    assert(page.rows.at(1).badge=="24/3" && page.rows.at(1).progress==100);
                    assert(page.rows[0].badge=="82/31" && page.rows[0].progress==100);
                }
                if(menu==phone::Craft) assert(page.rows[0].parts.at(0).have==930 && page.rows[0].parts.at(1).have==82);
                if(menu==phone::Build) assert(page.rows[0].parts.at(0).have==12);
                if(menu==phone::Team) assert(page.rows[0].progress==60 && page.rows[0].stamina==75);
                if(menu==phone::Bag || menu==phone::Gear)
                    assert(page.rows[0].description.find("quoted")!=std::string::npos);
                mask|=1u<<menu;
            }
        }
        Sleep(15);
    }
    while(companion::pending.load()) Sleep(5);
    return berries==23 && bricks==1 && mask==16383?0:4;
}
int wmain(int argc, wchar_t** argv) {
    if((argc!=2 && argc!=3) || !SetEnvironmentVariableW(L"LOCALAPPDATA",argv[1])) return 2;
    const auto folder=fs::path(argv[1])/L"ForagerCouch"/L"Companion";
    if(!fs::create_directories(folder)) return 3;
    const auto flag=folder/"enabled.flag",dest=folder/"state.json";
    party::Bind(1,0);party::Bind(4,3);
    if(argc==3 && std::wstring(argv[2])==L"--simulate") return simulate(folder);
    party::game.falls[4].left=300000;
    run();
    assert(reads==0 && !fs::exists(dest));
    std::ofstream(flag)<<"probe";
    fs::last_write_time(flag,fs::file_time_type::clock::now()-std::chrono::seconds(6));
    run();
    assert(reads==0 && !fs::exists(dest));
    const std::string owner="12345678-1234-4123-a123-123456789abc";
    assert(!orders::ValidOwner("enabled"));
    const auto command=" 12345678abcd567812345678abcd5678 1 54 24 "+owner;
    orders::Command order;
    assert(orders::Parse("1 1 310"+command,owner,order));
    for(auto fields:{"1 -1 310","1 1 -310","1 1 0","1 4294967296 310","1 1 310x"})
        assert(!orders::Parse(fields+command,owner,order));
    assert(!orders::Parse("1 1 310"+command+" trailing",owner,order));
    std::ofstream(flag)<<owner;
    run();
    assert(reads==0 && !fs::exists(dest));
    run();
    assert(reads>0 && fs::exists(dest));
    fs::copy_file(dest,folder/"normal.json");

    // Exercise the real worker and mailbox with a synthetic frame. The shell
    // running this test never opens a game installation or a real profile.
    const auto request=folder/"panel-4.req", image=folder/"panel-4.rgba";
    const auto generation=party::roster[4].generation;
    std::ofstream(request)<<"1 "<<generation+1<<" 0 54";
    run();
    assert(!std::atomic_load(&phone::requested));
    std::ofstream(request)<<"1 "<<generation<<" 0 54";
    run();
    const auto query=std::atomic_load(&phone::requested);
    assert(query && query->seats[4].item==54 && query->pages[4].rows.size()==4);
    assert(query->pages[4].rows[3].description.find("quoted")!=std::string::npos);
    auto result=std::make_shared<phone::Output>();
    result->source=query;
    result->created=GetTickCount64();
    result->header={0x50434f55u,generation,0,54,phone::width,phone::height,4,1};
    result->pixels.assign(phone::bytes,127);
    std::atomic_store(&phone::ready[4],result);
    run();
    assert(fs::file_size(image)==phone::bytes+32);
    result->pixels.clear();
    auto stem=phone::Stem(folder.wstring()+L"\\",4);
    assert(phone::Write(stem,*result));
    // Reject invalid selection formats and arbitrary menu numbers.
    for(const auto* fields:{"0 -1 14","0 0 7 54:0","0 0 7 54:2,54:1","0 0 2 54:3"}) {
        std::ofstream(request)<<"2 "<<generation<<" "<<fields;
        assert(!phone::Read(stem,generation).until);
    }
    const auto touched=fs::last_write_time(image);
    result->header[3]=0;
    assert(!phone::Write(stem,*result) && fs::last_write_time(image)==touched);
    fs::last_write_time(request,fs::file_time_type::clock::now()-std::chrono::seconds(2));
    assert(!phone::Read(stem,generation).until);
    std::ofstream(request)<<"1 "<<generation<<" 0 54";
    std::ofstream(flag)<<owner;
    run(true);
    assert(!std::atomic_load(&phone::requested));
    fs::copy_file(dest,folder/"covered.json");
    home::settings=true;
    run(true);
    assert(!phone::permission && !std::atomic_load(&phone::requested));
    std::ifstream paused(dest);
    const std::string json{std::istreambuf_iterator<char>(paused),{}};
    assert(json.find("\"settings\"")!=std::string::npos);
    paused.close();
    home::settings=false;
    companion::Pause();
    run();
    assert(!std::atomic_load(&phone::requested));
    fs::copy_file(dest,folder/"resume.json");
    auto old=std::make_shared<orders::Command>();
    old->seat=4; old->generation=generation; old->kind=1; old->item=54; old->expected=berries;
    old->epoch=phone::epoch.load(); old->expires=GetTickCount64()+1000;
    old->world=0; old->room=9; old->player=10;
    std::atomic_store(&orders::inbox[4],old);
    orders::waiting=true;
    companion::Suspend();
    orders::Apply(yyc::FindInstance(10),false,0,9,10,15);
    assert(!old->error.empty() && berries==24);
    std::atomic_store(&orders::results[4],orders::Job{});
    run();
    assert(!std::atomic_load(&phone::requested));
    fs::copy_file(dest,folder/"new-world.json");
    party::combat.engaged=true;
    run();
    const auto last=fs::last_write_time(dest);
    fs::remove(flag);
    run();
    assert(fs::last_write_time(dest)==last);
    const int n=reads;
    run();
    assert(reads==n);
}
