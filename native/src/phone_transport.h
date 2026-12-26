#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include <atomic>
#include <sstream>
#include <tuple>
#include <charconv>
#include <string_view>
#include "yyc.h"

// Only a whole, opaque page may leave the renderer. There are no commands for
// game actions, individual images, input injection, paths, or arbitrary draws.
namespace coop::phone {
// Incremented by the game thread on loss of control, roster/room changes
// and world teardown. Copied into all jobs that can cross a callback.
inline std::atomic<ULONGLONG> epoch{1};
inline ULONGLONG Stamp(FILETIME stamp) {
    return (ULONGLONG(stamp.dwHighDateTime)<<32)|stamp.dwLowDateTime;
}
inline ULONGLONG FileNow() {
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    return Stamp(now);
}
template<class T> inline bool Decimal(std::string_view token,T& value) {
    if(token.empty()) return false;
    const auto end=token.data()+token.size();
    const auto result=std::from_chars(token.data(),end,value);
    return result.ec==std::errc{} && result.ptr==end;
}
constexpr int width=900, height=400, perPage=15;
constexpr size_t bytes=width*height*4;
struct Item { int item,count; std::string name,value; int useKind=0; };
enum Menu {Bag,Craft,Build,Skills,Gear,Feats,Team,Goals,More,Settings,Requests,Vault,Market,Lands};
struct Part {
    int id,have,need;
    std::string name;
    bool operator==(const Part& b) const {return id==b.id && have==b.have && need==b.need && name==b.name;}
};
struct Row {
    int icon=-1;
    std::string name,badge,subtitle,description,footer;
    std::vector<Part> parts;
    int sprite=-1,sub=0;
    double w=0,h=0;
    // Percentages are part of the render key so cached pictures never hide progress.
    int progress=-1,stamina=-1;
    auto values() const {return std::tie(icon,name,badge,subtitle,description,footer,parts,sprite,sub,w,h,progress,stamina);}
    bool operator==(const Row& b) const {return values()==b.values();}
};
struct Page {
    std::string title,caption,empty;
    int tint=0;
    std::vector<Row> rows;
    int total=0;
    bool operator==(const Page& b) const {
        return tint==b.tint && total==b.total && title==b.title && caption==b.caption && empty==b.empty && rows==b.rows;
    }
};
struct Query {
    unsigned generation=0;
    int page=0, item=-1;
    ULONGLONG until=0;
    int menu=0;
    std::vector<std::pair<int,int>> goals;
    unsigned tag=1;
    int shown=0;
    ULONGLONG shownUntil=0;
    bool same(const Query& b) const {
        return generation==b.generation && page==b.page && item==b.item && menu==b.menu && goals==b.goals;
    }
};
struct Request {
    ULONGLONG epoch=0;
    std::array<Query,5> seats{};
    std::array<Page,5> pages{};
};
struct Output {
    std::array<uint32_t,8> header;
    std::vector<unsigned char> pixels;
    ULONGLONG created=0;
    std::shared_ptr<const Request> source;
};
inline std::shared_ptr<const Request> requested;
inline std::array<std::shared_ptr<Output>,5> ready;
inline ULONGLONG permission=0; // Step and Draw GUI on the game thread only
void Draw(yyc::CInstance* world) noexcept;
inline bool StationShown(int seat,unsigned generation,int station) {
    const auto now=GetTickCount64();
    if(now>=permission || seat<1 || seat>4 || station<=0) return false;
    const auto current=std::atomic_load(&requested);
    if(!current || current->epoch!=epoch.load()) return false;
    const auto& q=current->seats[seat];
    return q.generation==generation && q.menu==Craft && q.shown==station &&
           now<q.until && now<q.shownUntil;
}

inline std::wstring Stem(const std::wstring& dir,int seat) {
    return dir+L"panel-"+std::to_wstring(seat);
}
inline Query Read(const std::wstring& stem,unsigned generation,ULONGLONG since=0) {
    Query none;
    const auto path=stem+L".req";
    HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
        OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file==INVALID_HANDLE_VALUE) return none;
    BY_HANDLE_FILE_INFORMATION info{};
    DWORD length=0;
    char data[320]{};
    const bool ok=GetFileInformationByHandle(file,&info) &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
        info.nNumberOfLinks==1 && !info.nFileSizeHigh && info.nFileSizeLow>0 && info.nFileSizeLow<sizeof(data) &&
        ReadFile(file,data,info.nFileSizeLow,&length,nullptr) && length==info.nFileSizeLow;
    CloseHandle(file);
    if(!ok) return none;
    const auto stamp=Stamp(info.ftLastWriteTime), now=FileNow();
    if(stamp<since || now<stamp || now-stamp>=15000000ULL || !generation) return none;
    const auto age=(now-stamp)/10000;
    unsigned version=0; Query q;
    std::istringstream input(std::string(data,length));
    std::string v,g,p,i,m,a;
    if(!(input>>v>>g>>p>>i) || !Decimal(v,version) || !Decimal(g,q.generation) ||
       !Decimal(p,q.page) || !Decimal(i,q.item) || q.generation!=generation ||
       q.page<0 || q.page>255 || q.item< -1 || q.item>65535) return none;
    if(version==3) {
        if(!(input>>m>>a) || !Decimal(m,q.menu) || !Decimal(a,q.shown) || q.menu!=Craft || q.shown<=0) return none;
        q.tag=1u+q.menu;
        if(age<1050) q.shownUntil=GetTickCount64()+(1050-age);
    } else if(version==2) {
        if(!(input>>m) || !Decimal(m,q.menu) || q.menu<1 || q.menu>Lands) return none;
        q.tag=1u+q.menu;
    } else if(version!=1) return none;
    std::string list,extra;
    if(input>>list) {
        if(q.menu!=Goals || (input>>extra) || list.find_first_not_of("0123456789:,")!=std::string::npos) return none;
        std::istringstream pairs(list);
        int prior=-1;
        for(;;) {
            int id,need; char sep;
            if(!(pairs>>id>>sep>>need) || sep!=':' || id<=prior || id>65535 ||
               need<1 || need>99999999 || q.goals.size()>=perPage) return none;
            q.goals.emplace_back(id,need);prior=id;
            if(pairs.eof()) break;
            if(!(pairs>>sep) || sep!=',') return none;
        }
        // Bind a shopping-list picture to this exact list of material counts.
        unsigned crc=~0u;
        for(unsigned char c:list) {
            crc^=c;
            for(int bit=0;bit<8;bit++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
        }
        q.tag|=(~crc)<<8;
    }
    q.until=GetTickCount64()+(std::min)(ULONGLONG(900),1500-age);
    return q;
}
inline bool Write(const std::wstring& stem,const Output& frame) {
    const auto tmp=stem+L"-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(frame.created)+L".tmp";
    const auto path=stem+L".rgba";
    if(frame.pixels.empty()) {
        // Refresh the lease of an identical panel without rewriting 1.44 MB.
        HANDLE file=CreateFileW(path.c_str(),GENERIC_READ|FILE_WRITE_ATTRIBUTES,
            FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(file==INVALID_HANDLE_VALUE) return false;
        FILETIME now{}; GetSystemTimeAsFileTime(&now);
        BY_HANDLE_FILE_INFORMATION info{};
        decltype(frame.header) header{};
        DWORD size=0;
        const bool ok=GetFileInformationByHandle(file,&info) &&
            !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
            info.nNumberOfLinks==1 && !info.nFileSizeHigh && info.nFileSizeLow==bytes+32 &&
            ReadFile(file,header.data(),32,&size,nullptr) && size==32 && header==frame.header &&
            SetFileTime(file,nullptr,nullptr,&now)!=0;
        CloseHandle(file);
        return ok;
    }
    HANDLE file=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD size=0;
    bool ok=frame.pixels.size()==bytes &&
        WriteFile(file,frame.header.data(),32,&size,nullptr) && size==32 &&
        WriteFile(file,frame.pixels.data(),DWORD(bytes),&size,nullptr) && size==bytes;
    if(!CloseHandle(file)) ok=false;
    if(ok && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}
inline std::array<std::atomic<bool>,5> refresh{};
inline void Invalidate() {
    permission=0;
    ++epoch;
    std::atomic_store(&requested,std::shared_ptr<const Request>{});
    for(int s=1;s<=4;s++) {
        std::atomic_store(&ready[s],std::shared_ptr<Output>{});
        refresh[s]=true;
    }
}
// Worker only, sharing immutable requests and single-slot output queues.
template<class Frame,class Populate>
void Exchange(const std::wstring& dir,const Frame& data,Populate populate) {
    auto request=std::make_shared<Request>();
    request->epoch=data.epoch;
    bool any=false;
    for(const auto& actor:data.players) {
        const int seat=actor.seat;
        const auto stem=Stem(dir,seat);
        if(data.epoch!=epoch.load()) return;
        Query q=data.blocked[0]=='n' && (data.connected&(1u<<(seat-1)))?
            Read(stem,actor.generation,data.since):Query{};
        if(q.shown) {
            bool onPage=false;
            const int first=q.page*perPage;
            for(int i=first;i<first+perPage && i<int(data.recipes.size());i++)
                if(data.recipes[i].stations[seat]==q.shown) {onPage=true;break;}
            if(!onPage || (q.item!=-1 && (q.item<first || q.item>=first+perPage || q.item>=int(data.recipes.size())))) {
                q.shown=0;q.shownUntil=0;
            }
        }
        auto result=std::atomic_exchange(&ready[seat],std::shared_ptr<Output>{});
        if(!q.until) {refresh[seat]=true;continue;}
        request->seats[seat]=q;
        populate(request->pages[seat],q,seat);
        any=true;
        if(!result) continue;
        // While running, stamina can change on every tick. Publish the last
        // finished vitals frame for this same roster instead of starving Team.
        if(result->created+900<GetTickCount64() || !result->source ||
           result->source->epoch!=data.epoch || !result->source->seats[seat].same(q) ||
           (q.menu!=Team && !(result->source->pages[seat]==request->pages[seat]))) {refresh[seat]=true;continue;}
        const auto& h=result->header;
        if(h[1]!=q.generation || h[2]!=uint32_t(q.page) || h[3]!=uint32_t(q.item) ||
           h[6]!=unsigned(seat) || h[7]!=q.tag || !Write(stem,*result)) {refresh[seat]=true;continue;}
        // A phone can disconnect or change its selection during the write.
        const auto latest=Read(stem,actor.generation,data.since);
        if(data.epoch!=epoch.load() || !latest.until || !q.same(latest)) {
            DeleteFileW((stem+L".rgba").c_str());
            refresh[seat]=true;
        }
    }
    if(data.epoch==epoch.load()) std::atomic_store(&requested,any?std::shared_ptr<const Request>(request):nullptr);
}
} // namespace coop::phone
