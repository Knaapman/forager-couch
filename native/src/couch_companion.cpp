#include "couch_companion.h"
#include "phone_transport.h"
#include "phone_actions.h"
#include "phone_menus.h"
#include "couch.h"
#include "couch_home.h"
#include "gui.h"
#include "couch_probe.h"
#include "couch_items.h"
#include "party_rules.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <locale>
#include <memory>
#include <sstream>
#include <objbase.h>
#pragma comment(lib,"ole32.lib")

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace coop::companion {
namespace {
struct Actor {
    int seat;
    unsigned generation;
    double hp, maxHp, energy, maxEnergy;
    int rescueSeconds=0,color=0;
    bool frozen=false;
    std::vector<std::string> potions;
};
using Item=phone::Item;
struct Frame {
    int world=-1,room=-1,player=-1;
    unsigned long long revision=0;
    ULONGLONG epoch=0,session=0,since=0;
    unsigned connected=0;
    std::string worldSession,owner;
    const char* blocked="null";
    double coins=-1, level=-1, xp=-1, points=-1;
    std::vector<Work> jobs;
    std::vector<Actor> players;
    std::vector<Item> items;
    std::vector<Recipe> recipes,buildings;
    Journal journal;
    std::map<int,std::string> names;
};

// No waiting for file IO on game ticks. A delayed or failed worker drops
// frames instead of accumulating work. Probe only until a live helper is seen.
std::atomic<bool> pending{false};
std::atomic<ULONGLONG> enabledUntil{0};
// Written only on the game thread. The worker receives immutable copies.
struct Lifecycle {
    bool active=false,blocked=false;
    ULONGLONG session=0,since=0,next=0;
    int world=-1,room=-1,player=-1;
    unsigned roster=0,connected=0;
};
Lifecycle context;

std::string WorldId() {
    GUID id{};
    if(FAILED(CoCreateGuid(&id))) return {};
    constexpr char digits[]="0123456789abcdef";
    std::string result;
    const auto* raw=reinterpret_cast<const unsigned char*>(&id);
    for(size_t i=0;i<sizeof(id);i++) {
        result+=digits[raw[i]>>4];result+=digits[raw[i]&15];
    }
    return result;
}

double Stat(int id,int slot) {
    yyc::RValue v{};
    const double n=yyc::GetVar(id,slot,&v) && yyc::IsNumber(v)?yyc::ToReal(v):-1;
    yyc::Free(&v);
    return n>=0 && n<=1.e15?n:-1;
}

bool Capture(yyc::CInstance* first,bool covered,Frame& out) {
    const int id=out.player;
    if(id<=0 || yyc::GetBuiltinReal(first,yyc::va::YYVar_id)!=id ||
       yyc::FindInstance(id)!=first || party::Count()<2) return false;
    out.blocked=party::Fighting()?"\"boss\"":!covered?"null":
                home::SettingsOpen()?"\"settings\"":"\"story\"";
    const auto& config=home::Config();
    out.coins=Stat(id,0x10C);
    out.level=Stat(id,0x603);
    out.xp=Stat(id,0x90E);
    out.points=Stat(id,0x7BD);
    for(int s=1;s<=4;++s) {
        if(!party::Joined(s)) continue;
        Actor p{s,party::roster[s].generation};
        p.color=gui::SeatColor(party::ColorIndex(s,config.color1,config.color2));
        p.rescueSeconds=party::Extended()?party::Seconds(s):
            ((s==1?couch::P1Down():couch::P2Down())?couch::RescueState().seconds:0);
        if(s==1) {
            p.hp=couch::P1Down()?0:Stat(id,yyc::slot::hp);
            p.maxHp=Stat(id,0x576);
            p.energy=Stat(id,0x1DF);
            p.maxEnergy=Stat(id,0x1E2);
        } else {
            const auto& guest=home::Data(s);
            p.hp=p.rescueSeconds?0:guest.hp; p.maxHp=guest.hpMax;
            p.energy=guest.energy; p.maxEnergy=guest.energyMax;
        }
        if(!(p.maxHp>0 && p.maxHp<=10000 && p.hp>=0 && p.hp<=p.maxHp &&
             p.maxEnergy>0 && p.maxEnergy<=100000 && p.energy>=0 && p.energy<=p.maxEnergy)) return false;
        // Only the lead actor owns Forager's countdown array. Its units
        // are not verified for every buff, so display names without timers.
        if(!covered && !p.rescueSeconds && p.hp>0) {
            if(s==1) {
                couch_buffs::Sample effects{};
                if(probe::Read(id,first,effects)) {
                    for(int item=couch_buffs::kFirstPotion;item<=couch_buffs::kLastPotion;++item) {
                        const int row=couch_buffs::ExpectedPotionRow(item);
                        if(row>=0 && row<effects.rows && effects.flag[row]>0)
                            p.potions.push_back(couch_items::Label(first,item));
                    }
                }
            } else p.frozen=couch::GuestFrozen(s,out.room);
        }
        out.players.push_back(std::move(p));
    }
    std::map<int,int> counts;
    if(!couch_items::Backpack(first,counts)) return false;
    for(auto [item,count]:counts) {
        const int useKind=out.blocked[0]=='n'?couch_items::PhoneUseKind(first,item):0;
        out.items.push_back({item,count,couch_items::Label(first,item),couch_items::ValueLabel(first,item),useKind});
    }
    if(!covered && !party::Fighting()) {
        out.recipes=couch_craft::VisibleRecipes(first);
        out.jobs=couch_craft::PhoneJobs(first);
        out.buildings=couch_build::VisibleBuildings();
        out.journal=ReadJournal(first);
        couch_land::PhoneRows(out.journal);
        couch_trade::PhoneRows(out.journal);
        for(auto* rows:{&out.recipes,&out.buildings}) for(const auto& r:*rows) for(auto [item,n]:r.needs)
            if(!out.names.count(item)) out.names[item]=couch_items::Label(first,item);
    }
    return true;
}

std::string Quote(std::string text) {
    std::string result="\"";
    for(unsigned char c:text) {
        if(c=='\\' || c=='"') result+='\\';
        result+=c<32 || c=='*'?' ':char(c);
    }
    return result+'"';
}
const char* Icon(int item) {
    static const char* icons[]={
        "wood","stone","ironOre","goldOre","coal","coal","flower","fiber","backpack","bone","jelly",
        "bottle","bottle","flower","bottle","flower","crystal","bottle","flower","bone","thread","hide",
        "sand","brick","iron","gold","backpack","leather","steel","steel","glass","ruby","emerald","crystal",
        "crystal","bottle","wheat"
    };
    if(item>=0 && item<int(std::size(icons))) return icons[item];
    switch(item) {
        case 54:return "berry"; case 55:return "orange"; case 56:return "beet";
        case 60:return "egg"; case 62:case 83:return "meat"; case 67:case 82:return "fish";
        case 69:return "bread"; case 110:return "key"; case 111:return "coin"; case 112:return "bottle";
    }
    if(item>=88 && item<=96) return "potion";
    if(item>=114 && item<=119) return "pickaxe";
    if(item>=121 && item<=125) return "sword";
    if(item>=126 && item<=129) return "bow";
    if(item>=135 && item<=138) return "boots";
    if(item>=139 && item<=142) return "glove";
    if(item>=143 && item<=146) return "amulet";
    if(item==178) return "shield";
    if(item==120 || (item>=187 && item<=190)) return "shovel";
    return "backpack";
}
const char* BuildingIcon(int object) {
    switch(object) {
        case 109:return "furnace"; case 110:return "forge"; case 111:return "table";
        case 114:return "vault"; case 121:return "mill"; case 125:return "bank";
        default:return "table";
    }
}
const char* Category(int item) {
    if(item>=54 && item<=83 && item!=63) return "Food";
    if((item>=31 && item<=34) || (item>=46 && item<=52) || item==111) return "Valuables";
    return item<=53?"Materials":"Supplies";
}
std::string Price(const std::string& value) {
    // The existing pack formats base value as "value <number> C".
    if(value.size()<9 || value.compare(0,6,"value ") || value.compare(value.size()-2,2," C")) return "null";
    std::istringstream input(value.substr(6,value.size()-8));
    input.imbue(std::locale::classic());
    double n=-1;
    if(!(input>>n) || !input.eof() || !(n>=0 && n<=1.e12)) return "null";
    return std::to_string(n);
}
std::string Description(int item,bool gear=false) {
    // DescriptionLines only parses cached local text, no runner access.
    static std::map<int,std::string> cache[2];
    auto [it,inserted]=cache[gear].try_emplace(item);
    if(inserted) for(const auto& line:couch_items::DescriptionLines(item,gear)) {
        if(!it->second.empty()) it->second+=' ';
        it->second+=line;
    }
    return it->second;
}
std::string Json(const Frame& f) {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream.precision(15);
    stream<<"{\"actions\":1,\"panels\":1,\"producerPid\":"<<GetCurrentProcessId()
          <<",\"worldSession\":"<<Quote(f.worldSession)
          <<",\"revision\":"<<f.revision<<",\"blocked\":"<<f.blocked<<",\"players\":[";
    bool comma=false;
    for(const auto& p:f.players) {
        if(comma) stream<<',';
        char color[8]{};
        std::snprintf(color,sizeof(color),"#%02x%02x%02x",p.color&255,(p.color>>8)&255,(p.color>>16)&255);
        stream<<"{\"color\":"<<Quote(color)<<",\"seat\":"<<p.seat<<",\"generation\":"<<p.generation
              <<",\"hp\":"<<p.hp<<",\"maxHp\":"<<p.maxHp
              <<",\"energy\":"<<p.energy<<",\"maxEnergy\":"<<p.maxEnergy
              <<",\"downed\":"<<(p.rescueSeconds>0?"true":"false")<<",\"effects\":[";
        if(p.rescueSeconds>0) stream<<"{\"name\":\"Downed\",\"icon\":\"heart\",\"seconds\":"<<p.rescueSeconds<<'}';
        else if(p.frozen) stream<<"{\"name\":\"Frozen\",\"icon\":\"crystal\"}";
        else for(size_t i=0;i<p.potions.size();++i)
            stream<<(i?",":"")<<"{\"name\":"<<Quote(p.potions[i])<<",\"icon\":\"potion\"}";
        stream<<"]}";
        comma=true;
    }
    stream<<"],\"jobs\":[";
    comma=false;
    for(const auto& job:f.jobs) {
        if(comma) stream<<',';
        stream<<"{\"seat\":"<<job.seat<<",\"stationId\":"<<job.stationId
              <<",\"station\":"<<Quote(job.station)<<",\"name\":"<<Quote(job.name)
              <<",\"quantity\":"<<job.quantity<<",\"percent\":"<<job.percent
              <<",\"free\":"<<(job.free?"true":"false")
              <<",\"queued\":"<<(job.queued?"true":"false")<<'}';
        comma=true;
    }
    stream<<"],\"nextXp\":null";
    auto field=[&](const char* key,double n) {
        stream<<",\""<<key<<"\":";
        if(n<0) stream<<"null"; else stream<<n;
    };
    field("coins",f.coins); field("level",f.level); field("xp",f.xp); field("points",f.points);
    stream<<",\"items\":[";
    comma=false;
    for(const auto& item:f.items) {
        if(comma) stream<<',';
        stream<<"{\"id\":\"item-"<<item.item<<"\",\"name\":"<<Quote(item.name)
              <<",\"useKind\":"<<item.useKind<<",\"category\":\""<<Category(item.item)<<"\",\"count\":"<<item.count
              <<",\"icon\":\""<<Icon(item.item)<<"\",\"value\":"<<Price(item.value)
              <<",\"description\":"<<Quote(Description(item.item))<<'}';
        comma=true;
    }
    stream<<"],\"gear\":[";
    comma=false;
    for(const auto& [id,name]:f.journal.gear) {
        if(comma) stream<<',';
        stream<<"{\"name\":"<<Quote(name)<<",\"icon\":\""<<Icon(id)<<"\",\"description\":"<<Quote(Description(id,true))<<'}';
        comma=true;
    }
    stream<<"],\"skills\":[";
    comma=false;
    for(const auto& [id,learned]:f.journal.skills) {
        const auto [name,desc]=SkillText(id);
        if(name.empty()) continue;
        if(comma) stream<<',';
        const char* icons[]={"anvil","coin","berry","crystal"};
        stream<<"{\"id\":\"skill-"<<id<<"\",\"name\":"<<Quote(name)<<",\"icon\":\""<<icons[id/16]
              <<"\",\"learned\":"<<(learned?"true":"false")<<",\"description\":"<<Quote(desc)<<'}';
        comma=true;
    }
    stream<<"],\"feats\":[";
    comma=false;
    for(const auto& entry:f.journal.feats) {
        const auto [name,desc]=FeatText(entry.id);
        if(desc.empty()) continue;
        if(comma) stream<<',';
        stream<<"{\"name\":"<<Quote(entry.completed?name:"????")<<",\"icon\":\"shield\",\"description\":"<<Quote(desc)
              <<",\"current\":"<<entry.percent<<",\"target\":100}";
        comma=true;
    }
    for(bool building:{false,true}) {
      stream<<(building?"],\"buildings\":[":"],\"recipes\":[");
      comma=false;
      for(const auto& r:building?f.buildings:f.recipes) {
        if(comma) stream<<',';
        stream<<"{\"id\":\""<<(building?"structure-":"item-")<<r.item<<"\",\"name\":"<<Quote(r.name);
        if(!building) {
            stream<<",\"stations\":[0";
            for(int s=1;s<=4;s++) stream<<','<<r.stations[s];
            stream<<"],\"stock\":{";
            bool sep=false;
            for(const auto& [id,qty]:r.stock) {
                if(sep) stream<<',';
                stream<<"\"item-"<<id<<"\":"<<qty;
                sep=true;
            }
            stream<<'}';
        }
        if(building)
            stream<<",\"description\":"<<Quote(r.station)<<",\"icon\":\""<<BuildingIcon(r.item)<<"\",\"needs\":{";
        else
            stream<<",\"station\":"<<Quote(r.station)<<",\"icon\":\""<<Icon(r.item)
                  <<"\",\"seconds\":null,\"output\":null,\"needs\":{";
        std::map<int,int> needs;
        for(auto [item,n]:r.needs) needs[item]+=n;
        bool more=false;
        for(auto [item,n]:needs) {
            if(more) stream<<',';
            stream<<"\"item-"<<item<<"\":"<<n;
            more=true;
        }
        stream<<"},\"ingredientNames\":{";
        more=false;
        for(auto [item,n]:needs) {
            if(more) stream<<',';
            stream<<"\"item-"<<item<<"\":"<<Quote(f.names.at(item));
            more=true;
        }
        stream<<"}}";
        comma=true;
      }
    }
    const auto list=[&](const char* key,const std::vector<Info>& rows){
        stream<<"],\""<<key<<"\":[";
        bool sep=false;
        for(const auto& row:rows) {
            if(sep)stream<<',';
            stream<<"{\"seat\":"<<row.seat<<",\"name\":"<<Quote(row.name)
                  <<",\"description\":"<<Quote(row.description)<<",\"icon\":\""
                  <<(row.item<0?"island":Icon(row.item))<<"\"}";
            sep=true;
        }
    };
    list("requests",f.journal.requests);list("market",f.journal.market);
    list("vault",f.journal.vault);list("lands",f.journal.lands);
    stream<<"]}";
    return stream.str();
}

void Publish(Frame& f) {
    static ULONGLONG session=0;
    static std::string identity,owner;
    static std::map<int,std::string> seenMaterials;
    static ULONGLONG ownerSince=0;
    if(f.epoch!=phone::epoch.load()) return;
    wchar_t local[4096]{};
    const DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,DWORD(std::size(local)));
    if(!n || n>=std::size(local)) return;
    const std::wstring dir=std::wstring(local)+L"\\ForagerCouch\\Companion\\";
    const auto flag=dir+L"enabled.flag";
    f.owner=orders::Small(flag,5000);
    if(!orders::ValidOwner(f.owner)) {enabledUntil=0;owner.clear();return;}
    if(f.owner!=owner) {
        owner=f.owner;
        ownerSince=phone::FileNow();
        seenMaterials.clear();
    }
    f.since=(std::max)(f.since,ownerSince);
    enabledUntil=GetTickCount64()+1250;
    if(f.players.empty() || GetTickCount64()-f.revision>1000 || f.epoch!=phone::epoch.load()) return;
    if(f.session!=session || identity.empty()) {
        identity=WorldId();
        if(identity.empty()) return;
        session=f.session;
        seenMaterials.clear();
    }
    f.worldSession=identity;
    // Pinned recipes can outlive their station and the last stack of an
    // ingredient. Retain only game-supplied names, never counts or costs.
    for(const auto& [id,name]:f.names)
        if(!name.empty() && seenMaterials.size()<512) seenMaterials[id]=name;
    for(const auto& item:f.items)
        if(!item.name.empty() && seenMaterials.size()<512) seenMaterials[item.item]=item.name;
    f.names.insert(seenMaterials.begin(),seenMaterials.end());
    phone::Exchange(dir,f,[&](phone::Page& page,const phone::Query& query,int seat) {
        phone::MenuPage(page,query,seat,f);
        if(query.menu==phone::Bag || query.menu==phone::Gear)
            for(auto& row:page.rows) row.description=Description(row.icon,query.menu==phone::Gear);
    });
    const auto json=Json(f);
    if(json.size()>1024*1024 || f.epoch!=phone::epoch.load() || orders::Small(flag,5000)!=owner) return;
    const auto tmp=dir+L"state-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(f.revision)+L".tmp";
    const auto target=dir+L"state.json";
    const auto handle=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(handle==INVALID_HANDLE_VALUE) return;
    DWORD written=0;
    bool complete=WriteFile(handle,json.data(),DWORD(json.size()),&written,nullptr) && written==json.size();
    if(!CloseHandle(handle)) complete=false;
    if(!complete || f.epoch!=phone::epoch.load() || GetTickCount64()-f.revision>1000 ||
       !MoveFileExW(tmp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING)) DeleteFileW(tmp.c_str());
    else orders::Exchange(dir,f);
}
void CALLBACK Worker(PTP_CALLBACK_INSTANCE,void* context) noexcept {
    std::unique_ptr<Frame> frame(static_cast<Frame*>(context));
    try {Publish(*frame);} catch(...) { enabledUntil=0; }
    pending=false;
}
}
void Pause() noexcept {
    if(!context.active) return;
    context.active=false;
    phone::Invalidate();
}
void Suspend() noexcept {
    Pause();
    context.world=-1;
}
void Tick(yyc::CInstance* first,bool covered,int world,int room,int player,unsigned connected) noexcept {
    if(!first || world<0 || room<0 || player<=0 || party::Count()<2) {Pause();return;}
    const auto now=GetTickCount64();
    const bool blocked=covered || party::Fighting();
    if(!context.active || context.world!=world || context.room!=room || context.player!=player ||
       context.blocked!=blocked || context.roster!=party::revision || context.connected!=connected) {
        phone::Invalidate();
        if(context.world!=world) ++context.session;
        context.world=world; context.room=room; context.player=player;
        context.blocked=blocked; context.connected=connected; context.roster=party::revision;
        context.since=phone::FileNow(); context.active=true; context.next=0;
    }
    phone::permission=(!blocked && now<enabledUntil)?now+120:0;
    if(orders::waiting.load()) {
        try {
            orders::Apply(first,!phone::permission || party::Fallen() || party::Voting() || party::game.failed,
                          world,room,player,connected);
        } catch(...) {return;}
    }
    if(now<context.next) return;
    if(pending.exchange(true)) return;
    context.next=now+333;
    try {
        auto frame=std::make_unique<Frame>();
        frame->revision=now;frame->world=world;frame->room=room;frame->player=player;
        frame->epoch=phone::epoch.load(); frame->session=context.session;
        frame->since=context.since;frame->connected=connected;
        if(now<enabledUntil && !Capture(first,covered,*frame)) {
            phone::Invalidate();pending=false;return;
        }
        TP_CALLBACK_ENVIRON env;
        InitializeThreadpoolEnvironment(&env);
        SetThreadpoolCallbackLibrary(&env,reinterpret_cast<HMODULE>(&__ImageBase));
        auto* raw=frame.release();
        const bool queued=TrySubmitThreadpoolCallback(Worker,raw,&env)!=0;
        DestroyThreadpoolEnvironment(&env);
        if(queued) return;
        delete raw;
    } catch(...) {}
    pending=false;
}
} // namespace coop::companion
