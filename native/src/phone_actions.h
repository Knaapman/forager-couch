#pragma once
#include "couch_companion.h"
#include "phone_transport.h"
#include "party_seats.h"
#include <windows.h>
#include <array>
#include <atomic>
#include <algorithm>
#include <charconv>
#include <deque>
#include <memory>
#include <map>
#include <sstream>

// The worker never dereferences game objects. Only the game thread can
// consume a validated order, exactly once. No game input or scripts in IPC.
namespace coop::orders {
struct Snapshot {
    ULONGLONG revision=0,epoch=0;
    int world=-1,player=-1,room=-1;
    std::array<unsigned,5> generations{};
    std::vector<companion::Recipe> recipes;
    std::map<int,int> servings;
};
struct Command {
    int seat=0,kind=0,item=-1,expected=0;
    unsigned generation=0;
    ULONGLONG revision=0,expires=0,epoch=0,appliedAt=0;
    int world=-1,player=-1,room=-1;
    std::string id,owner;
    std::vector<std::pair<int,int>> needs;
    std::string error;
};
using Job=std::shared_ptr<Command>;
inline std::array<Job,5> inbox,results;
inline std::atomic<bool> waiting{false};

// Only fixed, small regular files directly under the bridge directory.
inline std::string Small(const std::wstring& name,unsigned maxAge,ULONGLONG* remaining=nullptr) {
    HANDLE h=CreateFileW(name.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION info{};
    char data[201]{}; DWORD size=0;
    const bool ok=GetFileInformationByHandle(h,&info) &&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
        info.nNumberOfLinks==1 && !info.nFileSizeHigh && info.nFileSizeLow>0 && info.nFileSizeLow<sizeof(data) &&
        ReadFile(h,data,info.nFileSizeLow,&size,nullptr) && size==info.nFileSizeLow;
    CloseHandle(h);
    if(!ok) return {};
    FILETIME stamp{};GetSystemTimeAsFileTime(&stamp);
    auto ticks=[](FILETIME f){return (ULONGLONG(f.dwHighDateTime)<<32)|f.dwLowDateTime;};
    const auto now=ticks(stamp),written=ticks(info.ftLastWriteTime);
    if(now<written || (now-written)/10000>=maxAge) return {};
    if(remaining) *remaining=maxAge-(now-written)/10000;
    return std::string(data,size);
}
inline bool ValidOwner(const std::string& owner) {
    if(owner.size()!=36) return false;
    for(size_t i=0;i<owner.size();i++) {
        if(i==8 || i==13 || i==18 || i==23) {
            if(owner[i]!='-') return false;
        } else if(!((owner[i]>='0' && owner[i]<='9') || (owner[i]>='a' && owner[i]<='f'))) return false;
    }
    return true;
}
inline bool Parse(const std::string& line,const std::string& owner,Command& c) {
    if(line.empty() || !ValidOwner(owner)) return false;
    std::istringstream input(line);
    std::string version,extra,g,r,k,i,n;
    if(!(input>>version>>g>>r>>c.id>>k>>i>>n>>c.owner)
       || version!="1" || (input>>extra) || !phone::Decimal(g,c.generation) ||
       !phone::Decimal(r,c.revision) || !c.revision || !phone::Decimal(k,c.kind) ||
       !phone::Decimal(i,c.item) || !phone::Decimal(n,c.expected) || c.owner!=owner || c.id.size()!=32 ||
       c.id.find_first_not_of("0123456789abcdef")!=std::string::npos ||
       !c.generation || (c.kind!=1 && c.kind!=2) || c.item<0 || c.item>65535 || c.expected<1) return false;
    return true;
}
inline bool Reply(const std::wstring& stem,const Command& order) {
    const std::string message=order.error.empty()?(order.kind==1?"Item used.":"Craft started."):order.error;
    std::string ack="1 "+std::to_string(order.generation)+" "+order.id+
        (order.error.empty()?" 1 ":" 0 ")+message;
    for(char& c:ack) if(c=='\r'||c=='\n') c=' ';
    const auto tmp=stem+L"-"+std::to_wstring(GetCurrentProcessId())+L"-"+
        std::to_wstring(GetTickCount64())+L".tmp";
    HANDLE file=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD size=0;
    bool ok=WriteFile(file,ack.data(),DWORD(ack.size()),&size,nullptr) && size==ack.size();
    if(!CloseHandle(file)) ok=false;
    if(ok && MoveFileExW(tmp.c_str(),(stem+L".ack").c_str(),MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}
inline bool Match(Command& c,const Snapshot& snap) {
    if(!party::Valid(c.seat) || c.generation!=snap.generations[c.seat]) return false;
    c.world=snap.world;c.room=snap.room;c.player=snap.player;
    if(c.kind==1) {
        const auto i=snap.servings.find(c.item);
        return i!=snap.servings.end() && i->second==c.expected;
    }
    for(const auto& row:snap.recipes) if(row.item==c.item && row.stations[c.seat]==c.expected && !row.needs.empty()) {
        if(!c.needs.empty() && c.needs!=row.needs) return false;
        c.needs=row.needs;return true;
    }
    return false;
}
template<class Frame> void Exchange(const std::wstring& dir,const Frame& data) {
    static std::deque<Snapshot> history;
    static std::string previous;
    static std::map<std::string,ULONGLONG> recent;
    const auto now=GetTickCount64();
    const auto owner=Small(dir+L"enabled.flag",5000);
    if(data.epoch!=phone::epoch.load() || !ValidOwner(owner) || owner!=data.owner) return;
    if(previous!=owner || (!history.empty() && history.back().epoch!=data.epoch)) history.clear();
    previous=owner;
    for(auto it=recent.begin();it!=recent.end();) {
        if(it->second<=now) it=recent.erase(it);else ++it;
    }
    while(!history.empty() && history.front().revision+2500<now) history.pop_front();
    Snapshot current{};
    current.revision=data.revision;current.epoch=data.epoch;
    current.world=data.world; current.room=data.room; current.player=data.player;
    if(data.blocked[0]=='n') {
        for(const auto& p:data.players) if(p.rescueSeconds==0 && p.hp>0 && (data.connected&party::Bit(p.seat)))
            current.generations[p.seat]=p.generation;
        for(const auto& i:data.items) if(i.useKind && i.count>0) current.servings.emplace(i.item,i.count);
        current.recipes=data.recipes;
    }
    // Drop an old offer even if the player later returns to exactly the
    // same stack count or reopens the same station within the review window.
    std::map<int,const companion::Recipe*> offers;
    for(const auto& recipe:current.recipes) offers.emplace(recipe.item,&recipe);
    for(auto& seen:history) {
        for(auto it=seen.servings.begin();it!=seen.servings.end();) {
            const auto value=current.servings.find(it->first);
            if(value==current.servings.end() || value->second!=it->second) it=seen.servings.erase(it);
            else ++it;
        }
        for(int s=1;s<=4;s++) if(current.generations[s]!=seen.generations[s]) seen.generations[s]=0;
        for(auto& r:seen.recipes) {
            const auto entry=offers.find(r.item);
            const auto* match=entry!=offers.end() && entry->second->needs==r.needs?entry->second:nullptr;
            for(int s=1;s<=4;s++) if(!match || match->stations[s]!=r.stations[s]) r.stations[s]=0;
        }
    }
    for(int s=1;s<=4;s++) {
        const auto stem=dir+L"action-"+std::to_wstring(s);
        if(auto done=std::atomic_exchange(&results[s],Job{})) {
            // An acknowledgement must not expose inventory captured before the transaction.
            if(done->owner==owner && (data.revision<=done->appliedAt || !Reply(stem,*done)))
                std::atomic_store(&results[s],done);
            continue;
        }
        if(std::atomic_load(&inbox[s])) continue;
        ULONGLONG remaining=0;
        const auto line=Small(stem+L".req",1800,&remaining);
        if(line.empty()) continue;
        auto job=std::make_shared<Command>();
        if(!Parse(line,owner,*job) || recent.count(job->id)) continue;
        recent.emplace(job->id,now+6000);
        job->seat=s;job->epoch=data.epoch;
        // Only accept a revision previously published by this process, for
        // this player, world and room. Match the exact displayed stack/cost.
        const auto seen=std::find_if(history.begin(),history.end(),[&](const auto& entry){
            return entry.revision==job->revision;
        });
        if(seen==history.end() || current.generations[s]!=job->generation ||
           current.world!=seen->world || current.room!=seen->room || current.player!=seen->player ||
           !Match(*job,*seen) || !Match(*job,current)) {
            job->error="Selection changed. Check the menu again.";
            Reply(stem,*job);
            continue;
        }
        job->expires=now+(std::min)(remaining,ULONGLONG(350));
        std::atomic_store(&inbox[s],job);
        waiting=true;
    }
    if(history.size()>=10) history.pop_front();
    history.push_back(std::move(current));
}
// Run after pad polling, before the next controller transaction. No file IO,
// input synthesis or untrusted function IDs. Recheck the real live state here.
inline void Apply(yyc::CInstance* first,bool blocked,int world,int room,int player,unsigned connected) {
    if(!waiting.exchange(false)) return;
    for(int s=1;s<=4;s++) {
        auto order=std::atomic_exchange(&inbox[s],Job{});
        if(!order) continue;
        try {
            if(blocked || !first || order->epoch!=phone::epoch.load() || !party::Joined(s) || party::Count()<2 ||
               !(connected&party::Bit(s)) || party::roster[s].generation!=order->generation ||
               GetTickCount64()>=order->expires || order->world!=world || order->room!=room ||
               order->player!=player) order->error="Player or game changed. Check the TV.";
            else if(order->kind==1)
                order->error=couch_items::PhoneUse(first,s,order->item,order->expected);
            else
                order->error=couch_craft::PhoneCraft(first,s,order->item,order->expected,order->needs);
        } catch(...) {order->error="Check the result in game before trying again.";}
        order->appliedAt=GetTickCount64();
        std::atomic_store(&results[s],std::move(order));
    }
}
} // namespace coop::orders
