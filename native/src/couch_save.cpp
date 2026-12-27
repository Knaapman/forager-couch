#include "couch_home.h"
#include <array>
#include <string_view>
#ifdef COUCH_FOUR
#include "party_seats.h"
#endif
#include "log.h"
#include "files.h"
#include "couch.h"
#include "couch_backup.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <locale>
#include <memory>
#include <set>
#ifndef COUCH_PROFILE_TEST
#pragma comment(lib,"Advapi32.lib")
#endif

namespace coop::home {
#ifdef COUCH_PROFILE_TEST
DWORD TestActiveAccount();
#endif
namespace fs = std::filesystem;
namespace {
fs::path Local() {
    wchar_t root[MAX_PATH+1]={};
    auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    return n && n<MAX_PATH ? fs::path(root) : fs::path();
}
fs::path Root() {
    auto root=Local();
    if(root.empty()) return {};
#ifdef COUCH_INPUT_TEST
    return root / L"ForagerCouch" / L"LabProfiles";
#else
    return root / L"ForagerCouch" / L"Profiles";
#endif
}
bool Safe(const fs::path& file){
    DWORD a=GetFileAttributesW(file.c_str());
    return a==INVALID_FILE_ATTRIBUTES ? GetLastError()==ERROR_FILE_NOT_FOUND || GetLastError()==ERROR_PATH_NOT_FOUND :
          (a&FILE_ATTRIBUTE_REPARSE_POINT)==0;
}
bool Write(const fs::path& path,const std::string& str) {
    if(path.empty() || !Safe(path.parent_path().parent_path()) || !Safe(path.parent_path()) ||
       !Safe(path) || !Safe(path.wstring()+L".tmp")) return false;
    if(GetFileAttributesW((path.wstring()+L".tmp").c_str())!=INVALID_FILE_ATTRIBUTES) return false;
    return files::WriteAtomic(path,reinterpret_cast<const uint8_t*>(str.data()),str.size());
}
bool Valid(int x,int max){return x>=0 && x<=max;}
bool ParseConfig(const std::string& bytes,Settings& c){
    // Retain the reserved v2 slot so older controls and backup choices still load.
    int legacyLanguage=0;
    std::istringstream in(bytes);
    in.imbue(std::locale::classic());
    std::string tag;
    if(in>>tag>>c.enabled>>c.view>>c.bags>>c.color1>>c.color2>>c.friendly>>c.difficulty>>c.progression>>c.hud>>c.swap &&
       (tag=="v1" || (tag=="v2" && in>>c.rumble>>legacyLanguage>>c.backups && Valid(c.rumble,1) && Valid(legacyLanguage,1) && Valid(c.backups,1))) &&
       Valid(c.enabled,1)&& Valid(c.view,3)&& Valid(c.bags,1)&& Valid(c.color1,5)&& Valid(c.color2,5)&&
       Valid(c.friendly,1)&& Valid(c.difficulty,2)&& Valid(c.progression,1)&& Valid(c.hud,1)&& Valid(c.swap,1)){
        in>>std::ws;
        return in.eof();
    }
    return false;
}
// Promote on the first extra guest change. One world stamp, lock, rename,
// .previous and backup cover all three guests, including disconnected seats.
using Guests=std::array<Partner,3>;
Guests guests{};
#ifdef COUCH_FOUR
fs::path partyPath;
#endif
bool expanded=false, expanding=false;
unsigned inDungeonSeats=0;
bool dirty=false, blocked=false, inDungeon=false, stampPending=false;
int slot=-1;
DWORD account=0, firstUser=0;
bool unverifiedJoin=false, ownerChanged=false;
// basePath binds this session to its original account, slot and directory.
// path may select a separate partner record after slot reuse.
fs::path path, basePath;
BY_HANDLE_FILE_INFORMATION boundDirectory{};
uint64_t stamp=0;
std::set<uint64_t> sessionStamps;
bool profileBusy=false, worldChanged=false;
bool pendingWarned=false, separateWorld=false;
ULONGLONG pendingReminder=0;
// A warning shown while returning to the title would be cleared before
// the next draw. Show the final save result on the next visit as well.
DWORD failedOwner=0;
int failedSlot=-1;
bool failedSaved=false, failedParty=false;
// Empty means the record did not exist. An existing empty file is an error.
std::string committed;
ULONGLONG next=0, backupAt=0;
bool backupWarned=false, identityWarned=false, writeWarned=false, previousWarned=false;
// Steam can exchange the contents of saveDataN in place on an account
// switch. Its directory creation time then stays the same for both users.
// Only use a local numeric account as a filename component. Never change
// the Steam marker or import an unowned record from an older version.
DWORD Account(DWORD* observedUser=nullptr) {
#ifdef COUCH_PROFILE_TEST
    const DWORD active=TestActiveAccount();
#else
    DWORD active=0, bytes=sizeof(active);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam\\ActiveProcess",L"ActiveUser",
                    RRF_RT_REG_DWORD,nullptr,&active,&bytes)!=ERROR_SUCCESS) return 0;
#endif
    if(observedUser) *observedUser=active;
    const auto base=Local();
    if(!active || base.empty() || !Safe(base/L"Forager")) return 0;
    const auto marker=base/L"Forager"/L"steam_autocloud.vdf";
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!GetFileAttributesExW(marker.c_str(),GetFileExInfoStandard,&a)) {
        const auto error=GetLastError();
        return (error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND) ? active : 0;
    }
    if((a.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) ||
       a.nFileSizeHigh || a.nFileSizeLow>4096) return 0;
    std::ifstream in(marker,std::ios::binary);
    std::string root,open,key,value,close,extra;
    if(!(in>>root>>open>>key>>value>>close) || root!="\"steam_autocloud.vdf\"" ||
       open!="{" || key!="\"accountid\"" || value!="\""+std::to_string(active)+"\"" ||
       close!="}" || (in>>extra) || !in.eof()) return 0;
    return active;
}
// The account or cloud marker can be momentarily unavailable at load.
// Only retry before a guest has played or changed this session. Once a
// user ID has been seen, a different one must reopen the world to bind.
bool VerifyPendingOwner() {
    if(slot<0 || account || dirty || blocked || unverifiedJoin || couch::Active() ||
       !path.empty() || !committed.empty()) return false;
    DWORD observedUser=0;
    const DWORD verified=Account(&observedUser);
    if(!firstUser) firstUser=observedUser;
    if(!verified || verified!=firstUser) return false;
    account=verified;
    identityWarned=false;
    return true;
}
bool SameOwner(){
    if(!account || ownerChanged) return false;
    DWORD observedUser=0;
    const DWORD verified=Account(&observedUser);
    if(observedUser && observedUser!=account) ownerChanged=true;
    return verified==account && !ownerChanged;
}
fs::path Identity(int index,bool bind=false){
    auto local=Local();
    if(local.empty() || !SameOwner()) return {};
    auto dir=local / L"Forager" / (L"saveData"+std::to_wstring(index));
    const auto handle=CreateFileW(dir.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(handle==INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION a{};
    const bool read=GetFileInformationByHandle(handle,&a)!=FALSE;
    CloseHandle(handle);
    if(!read ||
        (a.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))!=FILE_ATTRIBUTE_DIRECTORY) return {};
    // Same-name directory recreation can preserve its creation time on
    // Windows. Keep the legacy filename, while pinning the actual open slot.
    if(boundDirectory.nFileIndexHigh || boundDirectory.nFileIndexLow) {
        if(boundDirectory.dwVolumeSerialNumber!=a.dwVolumeSerialNumber ||
           boundDirectory.nFileIndexHigh!=a.nFileIndexHigh || boundDirectory.nFileIndexLow!=a.nFileIndexLow) return {};
    } else if(bind) boundDirectory=a;
    const auto t=(ULONGLONG(a.ftCreationTime.dwHighDateTime)<<32) | a.ftCreationTime.dwLowDateTime;
    return Root() / (L"player2-"+std::to_wstring(account)+L"-"+std::to_wstring(index)+L"-"+std::to_wstring(t)+L".txt");
}
constexpr DWORD maxPartner=128*1024; // 4096 item pairs plus stats, with room for CRLF.
constexpr DWORD maxRecord=3*maxPartner+256;
fs::path Previous(){ return fs::path(path).concat(L".previous"); }
// Guard the check and staging against edits. Windows requires closing
// the destination handle immediately before the atomic rename.
struct ReadHandle {
    HANDLE handle=INVALID_HANDLE_VALUE;
    ReadHandle()=default;
    ReadHandle(const ReadHandle&)=delete;
    ReadHandle& operator=(const ReadHandle&)=delete;
    void Close() {
        if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle);
        handle=INVALID_HANDLE_VALUE;
    }
    ~ReadHandle(){Close();}
};
struct ProfileRead:ReadHandle {
    std::string bytes;
    bool busy=false;
    bool Open(const fs::path& target) {
        if(!Safe(target.parent_path().parent_path()) || !Safe(target.parent_path())) return false;
        handle=CreateFileW(target.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                           OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(handle==INVALID_HANDLE_VALUE) {
            const auto code=GetLastError();
            busy=code==ERROR_SHARING_VIOLATION || code==ERROR_LOCK_VIOLATION;
            return code==ERROR_FILE_NOT_FOUND || code==ERROR_PATH_NOT_FOUND;
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(handle,&info) ||
           (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) ||
           info.nFileSizeHigh || !info.nFileSizeLow || info.nFileSizeLow>maxRecord) return false;
        bytes.resize(info.nFileSizeLow);
        DWORD got=0;
        if(!ReadFile(handle,bytes.data(),info.nFileSizeLow,&got,nullptr)) {
            busy=GetLastError()==ERROR_LOCK_VIOLATION;
            return false;
        }
        if(got!=info.nFileSizeLow) return false;
        return true;
    }
};
// Data.cin has no guaranteed immutable world ID. Match its last observed
// contents on entry, then follow normal in-session saves until menu return.
enum class WorldIssue { None, Waiting, Busy, Incomplete, Oversize, ProfileUnavailable };
WorldIssue issue=WorldIssue::Waiting, reported=WorldIssue::None;
struct Revision {
    BY_HANDLE_FILE_INFORMATION info{};
    LONGLONG changed=0;
    bool operator==(const Revision& other) const {
        const auto& b=other.info;
        return changed==other.changed && info.nFileSizeLow==b.nFileSizeLow &&
            info.dwVolumeSerialNumber==b.dwVolumeSerialNumber &&
            info.nFileIndexHigh==b.nFileIndexHigh && info.nFileIndexLow==b.nFileIndexLow &&
            !CompareFileTime(&info.ftLastWriteTime,&b.ftLastWriteTime) &&
            !CompareFileTime(&info.ftCreationTime,&b.ftCreationTime);
    }
};
struct WorldRead:ReadHandle {
    Revision revision;
    WorldIssue Open(const fs::path& file){
        // Never block a native autosave or atomic rename.
        handle=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        if(handle==INVALID_HANDLE_VALUE){
            const auto code=GetLastError();
            return (code==ERROR_FILE_NOT_FOUND || code==ERROR_PATH_NOT_FOUND) ? WorldIssue::Waiting : WorldIssue::Busy;
        }
        auto& i=revision.info;
        if(!GetFileInformationByHandle(handle,&i) ||
           (i.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) return WorldIssue::Busy;
        if(i.nFileSizeHigh || i.nFileSizeLow>worldLimit) return WorldIssue::Oversize;
        if(!i.nFileSizeLow) return WorldIssue::Incomplete;
        FILE_BASIC_INFO basic{};
        if(GetFileInformationByHandleEx(handle,FileBasicInfo,&basic,sizeof(basic)))
            revision.changed=basic.ChangeTime.QuadPart;
        return WorldIssue::None;
    }
};
struct ObservedWorld {
    Revision revision;
    uint64_t digest=0;
    ULONGLONG until=0;
} observed;
uint64_t Unavailable(WorldIssue why){
    issue=why;
    observed={};
    return 0;
}
fs::path WorldFile(){
    return Local()/L"Forager"/(L"saveData"+std::to_wstring(slot))/L"Data.cin";
}
uint64_t WorldStamp(bool fresh=false){
    if(slot<0 || !SameOwner()) return Unavailable(WorldIssue::Busy);
    const auto target=WorldFile();
    if(!Safe(target.parent_path().parent_path()) || !Safe(target.parent_path())) return Unavailable(WorldIssue::Busy);
    WorldRead input;
    issue=input.Open(target);
    if(issue!=WorldIssue::None) return Unavailable(issue);
    const auto& r=input.revision;
    const auto& info=r.info;
    // Reopen every time so a missing, locked or replaced file is detected.
    // Reuse a large digest only inside this session with an unchanged file
    // ID and Windows change time. Recompute on entry, exit and periodically.
    const auto now=GetTickCount64();
    constexpr DWORD chunk=1024u*1024; // fits the maximum 65535-entry Cinder table
    if(!fresh && info.nFileSizeLow>=chunk && r.changed && (info.nFileIndexHigh || info.nFileIndexLow) &&
       observed.digest && now<observed.until && observed.revision==r) return observed.digest;
    DWORD left=info.nFileSizeLow;
    std::unique_ptr<uint8_t[]> buffer(new(std::nothrow) uint8_t[left<chunk ? left : chunk]);
    if(!buffer) return Unavailable(WorldIssue::Busy);
    WorldDigest digest;
    while(left){
        const DWORD n=left<chunk ? left : chunk;
        DWORD got=0;
        if(!ReadFile(input.handle,buffer.get(),n,&got,nullptr) || got!=n) return Unavailable(WorldIssue::Busy);
        if(left==info.nFileSizeLow && !files::IsCompleteCinderHeader(buffer.get(),n,left))
            return Unavailable(WorldIssue::Incomplete);
        digest.Add(buffer.get(),n);
        left-=n;
    }
    // Check the path as well as the original handle in case of replacement.
    WorldRead latest;
    if(latest.Open(target)!=WorldIssue::None || !(latest.revision==r)) return Unavailable(WorldIssue::Busy);
    observed={r,digest.Finish(),now+60000};
    return observed.digest;
}
// Keep the v2 controls file readable after rolling back to 0.7. Pace is
// a machine preference, independent of the world and partner save format.
constexpr wchar_t paceFile[]=L"xp-pace.txt";
bool ParsePace(const std::string& bytes,int& pace) {
    std::istringstream in(bytes);
    in.imbue(std::locale::classic());
    std::string tag;
    int value=-1;
    if(!(in>>tag>>value) || tag!="v1" || !Valid(value,2)) return false;
    in>>std::ws;
    if(!in.eof()) return false;
    pace=value;
    return true;
}
bool CommitPace(const fs::path& root,int pace) {
    ProfileRead file;
    const auto target=root/paceFile;
    int current=Settings{}.xpPace;
    if(!Valid(pace,2) || !file.Open(target) ||
       (!file.bytes.empty() && !ParsePace(file.bytes,current))) return false;
    if(current==pace) return true;
    file.Close();
    return Write(target,"v1 "+std::to_string(pace)+"\n");
}
// Remain compatible with both the 1.2 controls and the XP preference.
constexpr wchar_t balanceFile[]=L"balance.txt";
bool ParseBalance(const std::string& bytes,Settings& c) {
    std::istringstream stream(bytes);
    stream.imbue(std::locale::classic());
    balance::Rules r;
    int measure=0;
    std::string version;
    if(!(stream>>version>>r.normal>>r.boss>>r.together>>r.rescue>>measure) ||
       version!="v1" || !r.Valid() || !Valid(measure,1)) return false;
    stream>>std::ws;
    if(!stream.eof()) return false;
    c.combat=r;c.measure=measure;
    return true;
}
bool CommitBalance(const fs::path& root,const Settings& c) {
    const auto target=root/balanceFile;
    ProfileRead file;
    Settings old;
    const auto& r=c.combat;
#ifdef COUCH_FOUR
    old.measure=0; // Default for a two-player install without balance.txt.
#endif
    if(!r.Valid() || !Valid(c.measure,1) || !file.Open(target) ||
       (!file.bytes.empty() && !ParseBalance(file.bytes,old))) return false;
#ifdef COUCH_FOUR
    const int measure=old.measure; // Never change the other branch's opt-in.
#else
    const int measure=c.measure;
#endif
    if(old.combat==r && old.measure==measure) return true;
    file.Close();
    return Write(target,"v1 "+std::to_string(r.normal)+" "+std::to_string(r.boss)+" "+
        std::to_string(r.together)+" "+std::to_string(r.rescue)+" "+std::to_string(measure)+"\n");
}
#ifdef COUCH_FOUR
// Local controller preferences. Do not put toolbar references, quantities
// or preferred food into the world's character files.
constexpr wchar_t pinsFile[]=L"party-belts.txt";
constexpr wchar_t personalFile[]=L"party-options.txt";
bool ReadPersonal(const fs::path& root,ProfileRead& file,Preferences& out) {
    if(!file.Open(root/personalFile) || file.bytes.size()>128) return false;
    Preferences result{};
    if(!file.bytes.empty()) {
        std::istringstream input(file.bytes);
        input.imbue(std::locale::classic());
        std::string version;
        if(!(input>>version) || version!="v1") return false;
        for(auto& p:result) {
            int panel=0,tracking=0,orders=0;
            if(!(input>>p.vibration>>panel>>tracking>>orders) || !Valid(p.vibration,2) ||
               !Valid(panel,1) || !Valid(tracking,1) || !Valid(orders,1)) return false;
            p.compact=panel!=0;p.goals=tracking!=0;p.production=orders!=0;
        }
        input>>std::ws;
        if(!input.eof()) return false;
    }
    out=result;
    return true;
}
bool ReadPins(const fs::path& root,ProfileRead& file,belt::Sheet& pins) {
    if(!file.Open(root/pinsFile)) return false;
    belt::Sheet loaded{};
    if(!file.bytes.empty()){
        if(file.bytes.size()>256) return false;
        std::istringstream input(file.bytes);
        input.imbue(std::locale::classic());
        std::string version;
        if(!(input>>version) || version!="v1") return false;
        for(auto& row:loaded){
            for(int& item:row) if(!(input>>item)) return false;
            if(!belt::Valid(row)) return false;
        }
        input>>std::ws;
        if(!input.eof()) return false;
    }
    pins=loaded;
    return true;
}
constexpr wchar_t measureFile[]=L"party-measure.txt";
bool ReadMeasure(const fs::path& root, ProfileRead& file, int& value) {
    value=Settings{}.measure;
    return file.Open(root/measureFile) &&
        (file.bytes.empty() || (ParsePace(file.bytes,value) && Valid(value,1)));
}
bool CommitMeasure(const fs::path& root,int measure) {
    ProfileRead file;
    int previous=0;
    if(!Valid(measure,1) || !ReadMeasure(root,file,previous)) return false;
    if(previous==measure) return true;
    file.Close();
    return Write(root/measureFile,"v1 "+std::to_string(measure)+"\n");
}
#endif
Settings LoadConfig(){
    auto root=Root();
    ProfileRead file,pace,combat;
    Settings c;
#ifdef COUCH_FOUR
    c.bags=0;
#endif
    if(root.empty()) return c;
    if(!file.Open(root/L"controls.txt") || !ParseConfig(file.bytes,c)) c={};
    if(pace.Open(root/paceFile)) ParsePace(pace.bytes,c.xpPace);
    if(combat.Open(root/balanceFile)) ParseBalance(combat.bytes,c);
#ifdef COUCH_FOUR
    ProfileRead measure;
    if(!ReadMeasure(root,measure,c.measure)) c.measure=0;
    ProfileRead pins;
    ReadPins(root,pins,c.pins);
    ProfileRead personal;
    ReadPersonal(root,personal,c.personal);
    // v2 stored ownership labels within the native total. Dropping
    // the labels exposes every item exactly once, with no grants.
    c.bags=0;
#endif
    return c;
}
bool CommitConfig(const fs::path& target,const std::string& bytes){
    // Fall back to defaults for this session without silently replacing
    // unreadable, malformed or newer-version settings when the menu closes.
    ProfileRead current;
    Settings candidate,existing;
    if(!ParseConfig(bytes,candidate) || !current.Open(target) ||
       (!current.bytes.empty() && !ParseConfig(current.bytes,existing))) return false;
    if(current.bytes==bytes) return true;
    current.Close();
    return Write(target,bytes);
}
bool ReadWorldEnd(std::istream& in,std::string tag,uint64_t* world){
    uint64_t worldId=0;
    if(tag=="world"){
        in>>std::ws;
        if(!world || in.peek()<'0' || in.peek()>'9' || !(in>>worldId>>tag) || !worldId) return false;
    }
    if(world) *world=worldId;
    return tag=="end";
}
bool ReadPartner(std::istream& in,Partner& p,uint64_t* world){
    std::string tag;
    int count=0;
    if(!(in>>tag>>p.hp>>p.hpMax>>p.energy>>p.energyMax>>p.x>>p.y>>p.tool>>p.level>>p.xp>>p.cosmetic>>count) ||
        tag!="v1" || !Valid(count,4096)||!Valid(p.cosmetic,3)|| !Valid(p.tool,65535)|| p.level<1 || p.level>10000 ||
        p.xp<0 || !(p.hp>=0 && p.hp<=p.hpMax && p.hpMax>=1 && p.hpMax<=10000 &&
        p.energy>=0 && p.energy<=p.energyMax && p.energyMax>=1 && p.energyMax<=100000 &&
        fabs(p.x)<1000000 && fabs(p.y)<1000000)) return false;
    for(int i=0;i<count;++i) {
        int id,n;
        if(!(in>>id>>n)|| !Valid(id,65535) || n<=0 || !p.items.emplace(id,n).second) return false;
    }
    if(!(in>>tag)) return false;
    if(tag=="personal") {
        if(!(in>>p.personalLevel>>p.personalXP>>tag) || p.personalLevel<1 || p.personalLevel>10000 ||
           !Valid(p.personalXP,10*p.personalLevel)) return false;
    }
    return ReadWorldEnd(in,tag,world);
}
bool ParsePartner(const std::string& bytes,Partner& p,uint64_t* world=nullptr){
    if(bytes.empty() || bytes.size()>maxPartner) return false;
    std::istringstream in(bytes);
    in.imbue(std::locale::classic());
    uint64_t discarded=0;
    if(!ReadPartner(in,p,world?world:&discarded)) return false;
    in>>std::ws;
    return in.eof();
}
bool ParseRecord(const std::string& bytes,Guests& members,bool partyFile,uint64_t* world=nullptr){
    if(!partyFile) return ParsePartner(bytes,members[0],world);
    if(bytes.empty() || bytes.size()>maxRecord) return false;
    std::istringstream in(bytes);
    in.imbue(std::locale::classic());
    std::string tag;
    if(!(in>>tag) || tag!="party-v1") return false;
    for(int i=0;i<3;++i) {
        int seat=0;
        if(!(in>>tag>>seat) || tag!="seat" || seat!=i+2 ||
           !ReadPartner(in,members[i],nullptr)) return false;
    }
    uint64_t discarded=0;
    if(!(in>>tag) || !ReadWorldEnd(in,tag,world?world:&discarded)) return false;
    in>>std::ws;
    return in.eof();
}
// A replaced world keeps its original profile and .previous in place.
// Each additional world gets a distinct filename. Find its current stamp
// inside the record because every normal autosave can change the bytes.
bool Load(const fs::path& base,bool partyFile){
    path=base;
    const auto read=[](ProfileRead& input,const fs::path& target){
        const bool ok=input.Open(target);
        profileBusy=input.busy;
        return ok;
    };
    ProfileRead current;
    if(!read(current,path)) return false;
    Guests loaded{};
    uint64_t found=0;
    if(!current.bytes.empty() && (!ParseRecord(current.bytes,loaded,partyFile,&found) ||
                                   (partyFile && !found))) return false;
    if(found!=stamp){
        const auto prefix=base.stem().wstring()+L"-W";
        const auto parent=base.parent_path();
        std::error_code ec;
        if(fs::exists(parent,ec)){
            fs::directory_iterator it(parent,ec);
            for(;!ec && it!=fs::directory_iterator();it.increment(ec)){
                const auto& file=it->path();
                if(file.extension()!=L".txt" || file.filename().wstring().compare(0,prefix.size(),prefix)!=0) continue;
                Guests candidate{};
                ProfileRead alt;
                uint64_t id=0;
                if(!read(alt,file) || !ParseRecord(alt.bytes,candidate,partyFile,&id) ||
                   (partyFile && !id)) return false;
                if(id!=stamp) continue;
                if(found==stamp) return false; // ambiguous copies
                found=id;
                path=file;
                loaded=std::move(candidate);
                current.bytes=std::move(alt.bytes);
            }
        }
        if(ec) return false;
        if(found!=stamp) {
            if(!current.bytes.empty()) {
                // Older profiles have no stamp and cannot establish ownership
                // of a particular world. Leave them available for manual recovery.
                separateWorld=true;
                const auto name=prefix+std::to_wstring(stamp);
                // A cloud rollback can revisit the original stamp used to
                // name a sibling whose actual stamp has since advanced.
                for(unsigned suffix=0;;++suffix){
                    if(suffix>=64) return false;
                    auto tail=suffix ? L"-"+std::to_wstring(suffix) : std::wstring();
                    path=parent/(name+tail+L".txt");
                    ProfileRead other;
                    if(!read(other,path)) return false;
                    if(other.bytes.empty()) break;
                }
            }
            ProfileRead older;
            return read(older,Previous()) && older.bytes.empty();
        }
    }
    // A world directory may only appear at the first autosave. Never
    // replace a previously unseen record, or overwrite live changes with it.
    if(dirty) return false;
    committed=std::move(current.bytes);
    if(!Config().progression) for(auto& p:loaded){p.level=p.personalLevel;p.xp=p.personalXP;}
    guests=std::move(loaded);
    expanded=partyFile;
    Log("couch: restored %s profile slot %d",expanded?"party":"p2",slot);
    return true;
}
#ifdef COUCH_FOUR
fs::path PartyBase(){
    auto name=basePath.filename().wstring();
    name.replace(0,std::wstring_view(L"player2").size(),L"party");
    return basePath.parent_path()/name;
}
#endif
bool LoadWorld(){
#ifdef COUCH_FOUR
    // A party revision wins over a retained two-player migration source
    // only when the world stamp matches. Never trust a stale sibling.
    if(!Load(PartyBase(),true)) return false;
    partyPath=path;
    if(expanded) return true;
    const bool separateParty=separateWorld;
    separateWorld=false;
    if(!Load(basePath,false)) return false;
    if(separateParty && committed.empty()) separateWorld=true;
    return true;
#else
    return Load(basePath,false);
#endif
}
bool PartyRecord(){
    return expanded || expanding || (blocked && path.filename().wstring().find(L"party-")==0);
}
void ProfileNotice(std::string message) {
    if(PartyRecord()){
        const auto i=message.find("P2");
        if(i!=std::string::npos) message.replace(i,2,"Party");
        else if(message.find("p2 ")==0) message.replace(0,2,"party");
    }
    Notify(message);
}
void Bind(){
    basePath=Identity(slot,true);
    stamp=basePath.empty()?Unavailable(WorldIssue::Waiting):WorldStamp(true);
    if(!stamp) return;
    path=basePath;
    profileBusy=false;
    if(!LoadWorld()){
        if(profileBusy && !dirty && !couch::Active()) {
            path.clear();
            separateWorld=false;
            issue=WorldIssue::Busy;
            return;
        }
        blocked=true;
        Log("couch: profile unavailable, original preserved slot %d",slot);
        ProfileNotice("p2 profile unreadable");
    }
    if(!blocked) sessionStamps.insert(stamp);
}
enum class WorldMatch { New, Known, Unavailable };
WorldMatch OtherWorld(uint64_t digest){
    if(sessionStamps.count(digest)) return WorldMatch::Known;
    const auto matches=[&](const fs::path& file,bool partyFile,bool required){
        ProfileRead revision;
        Guests checked{};
        uint64_t bound=0;
        if(!revision.Open(file)) return WorldMatch::Unavailable;
        if(revision.bytes.empty()) return required ? WorldMatch::Unavailable : WorldMatch::New;
        if(!ParseRecord(revision.bytes,checked,partyFile,&bound)) return WorldMatch::Unavailable;
        return bound==digest ? WorldMatch::Known : WorldMatch::New;
    };
    const auto previous=matches(Previous(),expanded,false);
    if(previous!=WorldMatch::New) return previous;
    const auto matchesFamily=[&](const fs::path& base,bool partyFile){
        const auto prefix=base.stem().wstring()+L"-W";
        std::error_code ec;
        const auto parent=base.parent_path();
        if(!fs::exists(parent,ec)) return ec ? WorldMatch::Unavailable : WorldMatch::New;
        for(fs::directory_iterator it(parent,ec); !ec && it!=fs::directory_iterator(); it.increment(ec)) {
            const auto& file=it->path();
            if(file==path || file.extension()!=L".txt") continue;
            if(file!=base && file.filename().wstring().compare(0,prefix.size(),prefix)!=0) continue;
            const auto result=matches(file,partyFile,true);
            if(result!=WorldMatch::New) return result;
        }
        return ec ? WorldMatch::Unavailable : WorldMatch::New;
    };
    const auto legacy=matchesFamily(basePath,false);
    if(legacy!=WorldMatch::New) return legacy;
#ifdef COUCH_FOUR
    return matchesFamily(PartyBase(),true);
#else
    return WorldMatch::New;
#endif
}
bool Publish(const fs::path& target,const std::string& bytes,ProfileRead& current,bool rescue=false){
    // Never truncate a temporary file left by another writer or a crash.
    auto temp=fs::path(target).concat(L".tmp-"+std::to_wstring(GetCurrentProcessId())+
                                      L"-"+std::to_wstring(GetTickCount64()));
    auto file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD written=0;
    const bool ok=WriteFile(file,bytes.data(),DWORD(bytes.size()),&written,nullptr) &&
                  written==bytes.size() && FlushFileBuffers(file);
    const bool closed=CloseHandle(file)!=FALSE;
    const bool owner=rescue ? SameOwner() && current.bytes.empty() :
                              Identity(slot)==basePath && !basePath.empty();
    WorldRead latest;
    if(ok && closed && owner && Safe(target.parent_path()) && Safe(target) &&
       (rescue || (latest.Open(WorldFile())==WorldIssue::None && latest.revision==observed.revision))) {
        current.Close();
        if(MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH |
                       (current.bytes.empty()?0:MOVEFILE_REPLACE_EXISTING))) return true;
    }
    DeleteFileW(temp.c_str());
    return false;
}
bool RememberPrevious(){
    ProfileRead previous;
    if(!previous.Open(Previous())) return false;
    if(previous.bytes==committed) return true;
    Guests checked{};
    if(!previous.bytes.empty() && !ParseRecord(previous.bytes,checked,expanded)) return false;
    return Publish(Previous(),committed,previous);
}
struct ProfileLock {
    // Independent game processes should never race between validation and
    // rename. The OS removes this transient lock on close or process exit.
    HANDLE handle=INVALID_HANDLE_VALUE;
    explicit ProfileLock(const fs::path& target=path){
        if(!target.empty()) handle=CreateFileW(fs::path(target).concat(L".writing").c_str(),DELETE,0,nullptr,
            CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    }
    ProfileLock(const ProfileLock&)=delete;
    ProfileLock& operator=(const ProfileLock&)=delete;
    ~ProfileLock(){if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle);}
};
bool Commit(const std::string& bytes,bool metadataOnly=false){
    Guests checked{};
    if(!ParseRecord(bytes,checked,expanded || expanding)) return false;
    if(!Safe(path.parent_path().parent_path()) || !Safe(path.parent_path())) return false;
    std::error_code ec;
    if(committed.empty()) fs::create_directories(path.parent_path(),ec);
    if(ec || !Safe(path.parent_path().parent_path()) || !Safe(path.parent_path())) return false;
    ProfileLock lock;
    if(lock.handle==INVALID_HANDLE_VALUE) return false;
    ProfileRead current;
    if(!current.Open(path)) return false;
    if(current.bytes!=committed) {
        Log("couch: profile changed outside this session, preserving disk copy slot %d",slot);
        blocked=true;
        return false;
    }
#ifdef COUCH_FOUR
    ProfileLock partyLock(expanded ? fs::path{} : partyPath);
    ProfileRead dest;
    if(!expanded){
        if(partyPath.parent_path()!=path.parent_path() || partyLock.handle==INVALID_HANDLE_VALUE ||
           !dest.Open(partyPath)) return false;
        if(!dest.bytes.empty()) {
            Log("couch: party profile appeared outside this session, preserving both records slot %d",slot);
            blocked=true;
            return false;
        }
    }
    if(expanding && !expanded) {
        // Keep the old v1 record and .previous exactly as rollback found
        // them. Hold its lock and read handle until the new primary exists.
        ProfileRead older;
        if(!older.Open(fs::path(partyPath).concat(L".previous")) || !older.bytes.empty() ||
           !Publish(partyPath,bytes,dest)) return false;
        path=partyPath;
        expanded=true;
        committed=bytes;
        return true;
    }
#endif
    if(bytes==committed) return true;
    if(committed.empty()){
        ProfileRead older;
        if(!older.Open(Previous()) || !older.bytes.empty()) return false;
    } else if(!metadataOnly && Config().backups && !RememberPrevious() && !previousWarned) {
        // A damaged/locked older copy stays intact. The verified primary can
        // still be updated independently, just as when snapshots are disabled.
        Log("couch: previous profile revision unavailable slot %d",slot);
        Notify("check backup folder");
        previousWarned=true;
    }
    if(!Publish(path,bytes,current)) return false;
    committed=bytes;
    return true;
}
void PutPartner(std::ostream& s,const Partner& data,bool clearLocation){
    s<<std::setprecision(9)<<"v1 "<<data.hp<<" "<<data.hpMax<<" "<<data.energy<<" "<<data.energyMax<<" "<<(clearLocation?0:data.x)<<" "<<(clearLocation?0:data.y)<<" "
        <<data.tool<<" "<<data.level<<" "<<data.xp<<" "<<data.cosmetic<<" "<<data.items.size()<<"\n";
    for(auto& it:data.items) s<<it.first<<" "<<it.second<<"\n";
    const int level=Config().progression ? data.personalLevel : data.level;
    const int xp=Config().progression ? data.personalXP : data.xp;
    s<<"personal "<<level<<" "<<xp<<"\n";
}
std::string Serialize(uint64_t world){
    std::ostringstream s;
    s.imbue(std::locale::classic());
    if(expanded || expanding) {
        s<<"party-v1\n";
        for(int i=0;i<3;++i) {
            s<<"seat "<<i+2<<"\n";
            PutPartner(s,guests[i],(inDungeonSeats&(1u<<i))!=0);
            s<<"end\n";
        }
    } else PutPartner(s,guests[0],inDungeon);
    if(world) s<<"world "<<world<<"\n";
    s<<"end\n";
    return s ? s.str() : std::string();
}
std::string Restamp(std::string bytes,uint64_t world){
    // The committed record was parsed when loaded or written, so this
    // token can only be the outer world marker, regardless of spacing.
    const auto index=bytes.rfind("world");
    if(index==std::string::npos) return {};
    bytes.resize(index);
    if(world) bytes+="world "+std::to_string(world)+"\n";
    return bytes+"end\n";
}
// Never auto-import an unpaired record. Preserve a new immutable copy only
// when the active account still agrees with the start of this session.
bool Rescue(){
    if(slot<0 || !SameOwner()) return false;
    const auto root=Root();
    const auto folder=root/L"Recovery";
    if(root.empty() || !Safe(root.parent_path()) || !Safe(root) || !Safe(folder)) return false;
    auto bytes=dirty ? Serialize(0) : Restamp(committed,0);
    Guests checked{};
    if(!ParseRecord(bytes,checked,expanded || expanding)) return false;
    std::error_code ec;
    fs::create_directories(folder,ec);
    if(ec || !Safe(root.parent_path()) || !Safe(root) || !Safe(folder)) return false;
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    const auto time=(ULONGLONG(now.dwHighDateTime)<<32) | now.dwLowDateTime;
    // Two quick failures can fall in one clock tick. Never replace the first
    // recovery or change the filename format expected by the recovery tool.
    for(unsigned attempt=0;attempt<16;++attempt){
        const auto filename=(expanded || expanding?L"party-recovery-":L"recovery-")+std::to_wstring(account)+L"-"+std::to_wstring(slot)+L"-"+
                            std::to_wstring(time+attempt)+L"-"+std::to_wstring(GetCurrentProcessId())+L".txt";
        const auto target=folder/filename;
        if(GetFileAttributesW(target.c_str())!=INVALID_FILE_ATTRIBUTES) continue;
        ProfileRead absent;
        if(Publish(target,bytes,absent,true)) return true;
        if(GetFileAttributesW(target.c_str())==INVALID_FILE_ATTRIBUTES) break;
    }
    return false;
}
void Waiting(){
    const auto now=GetTickCount64();
    if(!pendingWarned || reported!=issue || now>=pendingReminder) {
        const char* message="P2 profile waiting for world save";
        if(issue==WorldIssue::Oversize) message="P2 save off - Data.cin over 64 MiB";
        if(issue==WorldIssue::Incomplete) message="P2 save pending - incomplete file";
        if(issue==WorldIssue::Busy) message="P2 save pending - file busy";
        if(issue==WorldIssue::ProfileUnavailable) message="P2 save pending - check profile copies";
        ProfileNotice(message);
        Log("couch: %s in slot %d",message,slot);
        reported=issue;
        pendingReminder=now+60000;
    }
    pendingWarned=true;
}
void Flush(bool final=false){
    if(blocked || (!dirty && committed.empty())) return;
    if(path.empty()) { if(account && Account()==account) Waiting(); return; }
    if(Identity(slot)!=basePath) {
        if(!identityWarned) {
            Log("couch: save folder changed, profile write suspended for slot %d",slot);
            ProfileNotice("p2 profile write failed");
        }
        identityWarned=true;
        return;
    }
    identityWarned=false;
    const auto current=WorldStamp(final);
    if(!current) { Waiting(); return; }
    // A native solo save can advance the world even after every guest left.
    // If its matching metadata cannot commit, include it in exit recovery.
    stampPending=!dirty && stamp!=current;
    if(current!=stamp) {
        const auto match=OtherWorld(current);
        if(match==WorldMatch::Unavailable){
            issue=WorldIssue::ProfileUnavailable;
            Waiting();
            return;
        }
        if(match==WorldMatch::Known){
            blocked=worldChanged=true;
            stampPending=false;
            Log("couch: world reverted or changed to another known revision, preserving profile slot %d",slot);
            ProfileNotice("P2 profile paused - world changed");
            return;
        }
    }
    if(!dirty && stamp==current) {
        if(pendingWarned) ProfileNotice("P2 profile saved");
        pendingWarned=false;
        return;
    }
    // Keep an already-loaded partner associated during solo saves and
    // after they leave. Do not change their stats or rotate .previous.
    const auto bytes=dirty ? Serialize(current) : Restamp(committed,current);
    if(Commit(bytes,!dirty)) {
        stamp=current;
        sessionStamps.insert(stamp);
        stampPending=false;
        if(pendingWarned) ProfileNotice("P2 profile saved");
        pendingWarned=false;
        if(dirty && !Config().progression) for(auto& data:guests) {
            data.personalLevel=data.level;
            data.personalXP=data.xp;
        }
        expanding=false;
        dirty=false;
        writeWarned=false;
    } else if(!writeWarned) {
        Log("couch: failed to commit profile");
        ProfileNotice("p2 profile write failed");
        writeWarned=true;
    }
}
}
Settings& Config(){ static Settings c=LoadConfig();return c; }
#ifdef COUCH_FOUR
bool StorePersonal(int seat,const Personal& options) {
    if(!party::Valid(seat) || !Valid(options.vibration,2)) return false;
    const auto root=Root();
    ProfileRead file;
    Preferences previous{};
    auto& current=Config().personal;
    if(root.empty() || !ReadPersonal(root,file,previous) || previous!=current) return false;
    if(previous[seat-1]==options) return true;
    previous[seat-1]=options;
    std::ostringstream bytes;
    bytes.imbue(std::locale::classic());
    bytes<<"v1\n";
    for(const auto& row:previous)
        bytes<<row.vibration<<" "<<row.compact<<" "<<row.goals<<" "<<row.production<<"\n";
    file.Close();
    if(!bytes || !Write(root/personalFile,bytes.str())) return false;
    current=previous;
    return true;
}
bool StorePins(int seat,const belt::Pins& updated){
    if(!party::Valid(seat) || !belt::Valid(updated)) return false;
    const auto root=Root();
    ProfileRead file;
    belt::Sheet previous{};
    auto& current=Config().pins;
    if(root.empty() || !ReadPins(root,file,previous) || previous!=current) return false;
    if(previous[seat-1]==updated) return true;
    previous[seat-1]=updated;
    std::string bytes="v1\n";
    for(const auto& row:previous){
        for(int item:row) bytes+=std::to_string(item)+" ";
        bytes.back()='\n';
    }
    file.Close();
    if(!Write(root/pinsFile,bytes)) return false;
    current=previous;
    return true;
}
Partner& Data(int seat){return guests.at(size_t(seat-2));}
Partner& Data(){return Data(party::Seat());}
void Dirty(int seat){
    if(seat<2 || seat>4) return;
    if(seat>2 && !expanded) expanding=true;
    if(inDungeon) inDungeonSeats|=1u<<(seat-2);
    dirty=true;
}
void Dirty(){Dirty(party::Seat());}
#else
Partner& Data(){return guests[0];}
void Dirty(){dirty=true;}
#endif
void SaveSettings(){
    const auto& c=Config();
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s<<"v2 "<<c.enabled<<" "<<c.view<<" "<<c.bags<<" "<<c.color1<<" "<<c.color2<<" "<<c.friendly<<" "<<c.difficulty<<" "<<c.progression<<" "<<c.hud<<" "<<c.swap<<" "<<c.rumble<<" "<<"0 "<<c.backups<<"\n";
    auto root=Root();
    if(root.empty() || !s || !CommitConfig(root/L"controls.txt",s.str()) || !CommitPace(root,c.xpPace) ||
       !CommitBalance(root,c)
#ifdef COUCH_FOUR
       || !CommitMeasure(root,c.measure)
#endif
       )
        Notify("settings write failed");
    else Log("couch: team xp pace %d settings %s",c.xpPace,s.str().c_str());
}
bool BeforeJoin(){
    if(!account && slot>=0 && !VerifyPendingOwner()) unverifiedJoin=true;
    if(slot>=0 && !SameOwner()){
        if(!identityWarned || !couch::Active()) ProfileNotice("P2 save off - check Steam profile");
        identityWarned=true;
        return true;
    }
    // A first autosave or read lock can clear before the next 2 s poll.
    // Retry while the seat is still untouched, before spawning P2 dirties it.
    if(slot>=0 && path.empty() && !blocked && !dirty && !couch::Active()) Bind();
    // Joined() clears the loading-screen toast. Reissue it when the
    // player actually joins, without repeating it on every periodic check.
    if(blocked && !couch::Active()) ProfileNotice(worldChanged ? "P2 profile paused - world changed" : "p2 profile unreadable");
    if(slot>=0 && path.empty()) {
        if(!couch::Active()) {
            pendingReminder=0;
            if(issue==WorldIssue::Busy){
                ProfileNotice("P2 save busy - try Start again");
                return false;
            }
        }
        Waiting();
        return true;
    }
    if(separateWorld && !blocked && !couch::Active()) Notify("New P2 profile - old copy kept");
    if(blocked || !Config().backups || slot<0 || GetTickCount64()<backupAt || couch::Reviving()) return true;
    // Validate the on-disk pair, not the current in-memory character. During
    // an autosave the world may advance before its matching P2 commit.
    Guests check{};
    uint64_t bound=0;
    auto result=BackupResult::Changed;
    if(Identity(slot)==basePath && (committed.empty() || (ParseRecord(committed,check,expanded,&bound) && bound==stamp)))
        result=Snapshot(slot,path,stamp,committed);
    if(result==BackupResult::Saved){
        backupAt=GetTickCount64()+20*60*1000;
        backupWarned=false;
    } else {
        backupAt=GetTickCount64()+(result==BackupResult::Changed?10000:60000);
        const char* message="check backup folder";
        if(result==BackupResult::Changed) message="P2 backup waiting for matching save";
        if(result==BackupResult::Oversize) message="backup off - world over 64 MiB";
        if(result==BackupResult::Budget) message="backup folder at 512 MiB limit";
        if(result==BackupResult::Space) message="backup paused - low disk space";
        Log("couch: backup deferred slot %d - %s",slot,message);
        if(!backupWarned) ProfileNotice(message);
        backupWarned=true;
    }
    return true;
}
void BeginFrame(yyc::CInstance* p){
    int room=int(yyc::GetBuiltinReal(p,yyc::va::YYVar_room));
    if(!couch::IsPartyRoom(room)) return;
    auto v=yyc::GlobalVar(yyc::slot::saveFile);
    if(!v || !yyc::IsNumber(*v)) return;
    const double raw=yyc::ToReal(*v);
    if(!(raw>=0 && raw<=99 && raw==std::floor(raw))) return;
    int now=int(raw);
    const bool opening=slot!=now;
    if(opening) {
        EndSession();
        slot=now;
        account=Account(&firstUser);
        if(!account) Log("couch: unverified save owner, profile persistence suspended for slot %d",slot);
    }
    // Tick restores the overworld actor after this frame's first possible flush.
    if(inDungeon && room==yyc::kRoomGame) {
        // Never leak one actor's dungeon coordinates into a later flush
        // caused by another guest. A partner at home keeps their position.
        for(int i=0;i<3;++i)
            if(!(expanded || expanding) || (inDungeonSeats&(1u<<i))) guests[i].x=guests[i].y=0;
        inDungeonSeats=0;
    }
    inDungeon=room!=yyc::kRoomGame;
    if(GetTickCount64()<next) return;
    next=GetTickCount64()+2000;
    if(!opening && !account) VerifyPendingOwner();
    if(account) SameOwner();
    if(path.empty()) Bind();
    if(account && failedOwner==account && failedSlot==slot && Account()==account){
        if(failedParty) Notify(failedSaved ? "Last party profile in Recovery" : "Last party profile save failed");
        else Notify(failedSaved ? "Last P2 profile in Recovery" : "Last P2 profile save failed");
        failedOwner=0;
    }
    Flush();
    if(couch::Active() && !inDungeon) BeforeJoin();
}
void EndSession(){
    if(slot<0) return;
    if(path.empty() && dirty) Bind();
    Flush(true);
    if(dirty || stampPending){
        const bool kept=Rescue();
        Log("couch: final profile write failed for slot %d, manual recovery copy %s",slot,kept?"saved":"unavailable");
        if(account && Account()==account){
            failedOwner=account;
            failedSlot=slot;
            failedSaved=kept;
            failedParty=expanded || expanding;
        }
    }
    stamp=0; observed={}; boundDirectory={}; issue=WorldIssue::Waiting; reported=WorldIssue::None;
    sessionStamps.clear();
    profileBusy=worldChanged=false;
    basePath.clear(); pendingReminder=0; pendingWarned=separateWorld=false;
    Log("couch: closed profile slot %d dirty %d",slot,int(dirty));
    backupAt=0;backupWarned=identityWarned=writeWarned=previousWarned=false;
    inDungeon=false;
    firstUser=0;unverifiedJoin=ownerChanged=false;
    slot=-1;account=0;dirty=blocked=stampPending=false;next=0;path.clear();committed.clear();guests={};
#ifdef COUCH_FOUR
    partyPath.clear();
#endif
    expanded=expanding=false;
    inDungeonSeats=0;
    ResetPanel();
}
}
