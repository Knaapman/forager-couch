#include "couch_home.h"
#include "log.h"
#include "files.h"
#include "couch.h"
#include "couch_backup.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <locale>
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
    std::istringstream in(bytes);
    in.imbue(std::locale::classic());
    std::string tag;
    if(in>>tag>>c.enabled>>c.view>>c.bags>>c.color1>>c.color2>>c.friendly>>c.difficulty>>c.progression>>c.hud>>c.swap &&
       (tag=="v1" || (tag=="v2" && in>>c.rumble>>c.dutch>>c.backups && Valid(c.rumble,1) && Valid(c.dutch,1) && Valid(c.backups,1))) &&
       Valid(c.enabled,1)&& Valid(c.view,3)&& Valid(c.bags,1)&& Valid(c.color1,5)&& Valid(c.color2,5)&&
       Valid(c.friendly,1)&& Valid(c.difficulty,2)&& Valid(c.progression,1)&& Valid(c.hud,1)&& Valid(c.swap,1)){
        in>>std::ws;
        return in.eof();
    }
    return false;
}
Partner data;
bool dirty=false, blocked=false, inDungeon=false;
int slot=-1;
DWORD account=0;
// basePath binds this session to its original account, slot and directory.
// path may select a separate partner record after slot reuse.
fs::path path, basePath;
uint64_t stamp=0;
bool pendingWarned=false, separateWorld=false;
ULONGLONG pendingReminder=0;
// A warning shown while returning to the title would be cleared before
// the next draw. Show the final save result on the next visit as well.
DWORD failedOwner=0;
int failedSlot=-1;
bool failedSaved=false;
// Empty means the record did not exist. An existing empty file is an error.
std::string committed;
ULONGLONG next=0, backupAt=0;
bool backupWarned=false, identityWarned=false, writeWarned=false, previousWarned=false;
// Steam can exchange the contents of saveDataN in place on an account
// switch. Its directory creation time then stays the same for both users.
// Only use a local numeric account as a filename component. Never change
// the Steam marker or import an unowned record from an older version.
DWORD Account() {
#ifdef COUCH_PROFILE_TEST
    const DWORD active=TestActiveAccount();
#else
    DWORD active=0, bytes=sizeof(active);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam\\ActiveProcess",L"ActiveUser",
                    RRF_RT_REG_DWORD,nullptr,&active,&bytes)!=ERROR_SUCCESS) return 0;
#endif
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
fs::path Identity(int index){
    auto local=Local();
    if(local.empty() || !account || Account()!=account) return {};
    auto dir=local / L"Forager" / (L"saveData"+std::to_wstring(index));
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!GetFileAttributesExW(dir.c_str(),GetFileExInfoStandard,&a) ||
        (a.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))!=FILE_ATTRIBUTE_DIRECTORY) return {};
    const auto t=(ULONGLONG(a.ftCreationTime.dwHighDateTime)<<32) | a.ftCreationTime.dwLowDateTime;
    return Root() / (L"player2-"+std::to_wstring(account)+L"-"+std::to_wstring(index)+L"-"+std::to_wstring(t)+L".txt");
}
constexpr DWORD maxRecord=128*1024; // 4096 item pairs plus stats, with room for CRLF.
fs::path Previous(){ return fs::path(path).concat(L".previous"); }
// Guard the check and staging against edits. Windows requires closing
// the destination handle immediately before the atomic rename.
struct ProfileRead {
    HANDLE handle=INVALID_HANDLE_VALUE;
    std::string bytes;
    ProfileRead()=default;
    ProfileRead(const ProfileRead&)=delete;
    ProfileRead& operator=(const ProfileRead&)=delete;
    void Close() {
        if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle);
        handle=INVALID_HANDLE_VALUE;
    }
    ~ProfileRead(){Close();}
    bool Open(const fs::path& target,bool world=false) {
        if(!Safe(target.parent_path().parent_path()) || !Safe(target.parent_path())) return false;
        const DWORD share=FILE_SHARE_READ | (world ? FILE_SHARE_WRITE|FILE_SHARE_DELETE : 0);
        handle=CreateFileW(target.c_str(),GENERIC_READ,share,nullptr,
                           OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(handle==INVALID_HANDLE_VALUE) {
            const auto code=GetLastError();
            return code==ERROR_FILE_NOT_FOUND || code==ERROR_PATH_NOT_FOUND;
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(handle,&info) ||
           (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) ||
           info.nFileSizeHigh || !info.nFileSizeLow || info.nFileSizeLow>(world ? 8*1024*1024 : maxRecord)) return false;
        bytes.resize(info.nFileSizeLow);
        DWORD got=0;
        if(!ReadFile(handle,bytes.data(),info.nFileSizeLow,&got,nullptr) || got!=info.nFileSizeLow) return false;
        if(!world) return true;
        WIN32_FILE_ATTRIBUTE_DATA latest{};
        return GetFileAttributesExW(target.c_str(),GetFileExInfoStandard,&latest) &&
               latest.nFileSizeLow==got && !latest.nFileSizeHigh &&
               !CompareFileTime(&info.ftLastWriteTime,&latest.ftLastWriteTime) &&
               !CompareFileTime(&info.ftCreationTime,&latest.ftCreationTime);
    }
};
// Data.cin has no guaranteed immutable world ID. Match its last observed
// contents on entry, then follow normal in-session saves until menu return.
// This FNV-1a checksum is a local change detector, not authentication.
uint64_t WorldStamp(){
    if(!account || slot<0 || Account()!=account) return 0;
    ProfileRead file;
    if(!file.Open(Local()/L"Forager"/(L"saveData"+std::to_wstring(slot))/L"Data.cin",true)
       || file.bytes.empty()) return 0;
    if(!files::IsCompleteCinder(reinterpret_cast<const uint8_t*>(file.bytes.data()),file.bytes.size())) return 0;
    uint64_t value=14695981039346656037ull;
    for(unsigned char c:file.bytes) { value^=c; value*=1099511628211ull; }
    return value ? value : 1;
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
    if(!r.Valid() || !Valid(c.measure,1) || !file.Open(target) ||
       (!file.bytes.empty() && !ParseBalance(file.bytes,old))) return false;
    if(old.combat==r && old.measure==c.measure) return true;
    file.Close();
    return Write(target,"v1 "+std::to_string(r.normal)+" "+std::to_string(r.boss)+" "+
        std::to_string(r.together)+" "+std::to_string(r.rescue)+" "+std::to_string(c.measure)+"\n");
}
Settings LoadConfig(){
    auto root=Root();
    ProfileRead file,pace,combat;
    Settings c;
    if(root.empty()) return c;
    if(!file.Open(root/L"controls.txt") || !ParseConfig(file.bytes,c)) c={};
    if(pace.Open(root/paceFile)) ParsePace(pace.bytes,c.xpPace);
    if(combat.Open(root/balanceFile)) ParseBalance(combat.bytes,c);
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
bool ParsePartner(const std::string& bytes,Partner& p,uint64_t* world=nullptr){
    if(bytes.empty() || bytes.size()>maxRecord) return false;
    std::istringstream in(bytes);
    in.imbue(std::locale::classic());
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
    uint64_t observed=0;
    if(tag=="world" && (!(in>>observed>>tag) || !observed)) return false;
    if(world) *world=observed;
    if(tag!="end") return false;
    in>>std::ws;
    return in.eof();
}
// A replaced world keeps its original profile and .previous in place.
// Each additional world gets a distinct filename. Find its current stamp
// inside the record because every normal autosave can change the bytes.
bool Load(){
    ProfileRead current;
    if(!current.Open(path)) return false;
    Partner p;
    uint64_t found=0;
    if(!current.bytes.empty() && !ParsePartner(current.bytes,p,&found)) return false;
    if(found!=stamp){
        const auto prefix=basePath.stem().wstring()+L"-W";
        const auto parent=basePath.parent_path();
        std::error_code ec;
        if(fs::exists(parent,ec)){
            fs::directory_iterator it(parent,ec);
            for(;!ec && it!=fs::directory_iterator();it.increment(ec)){
                const auto& file=it->path();
                if(file.extension()!=L".txt" || file.filename().wstring().compare(0,prefix.size(),prefix)!=0) continue;
                Partner candidate;
                ProfileRead alt;
                uint64_t id=0;
                if(!alt.Open(file) || !ParsePartner(alt.bytes,candidate,&id)) return false;
                if(id!=stamp) continue;
                if(found==stamp) return false; // ambiguous copies
                found=id;
                path=file;
                p=std::move(candidate);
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
                    if(!other.Open(path)) return false;
                    if(other.bytes.empty()) break;
                }
            }
            ProfileRead older;
            return older.Open(Previous()) && older.bytes.empty();
        }
    }
    // A world directory may only appear at the first autosave. Never
    // replace a previously unseen record, or overwrite live changes with it.
    if(dirty) return false;
    committed=std::move(current.bytes);
    if(!Config().progression){p.level=p.personalLevel;p.xp=p.personalXP;}
    data=std::move(p);
    Log("couch: restored p2 slot %d level %d xp %d health %.1f energy %.1f tool %d stacks %u",slot,data.level,data.xp,data.hp,data.energy,data.tool,unsigned(data.items.size()));
    return true;
}
void Bind(){
    basePath=Identity(slot);
    stamp=basePath.empty()?0:WorldStamp();
    if(!stamp) return;
    path=basePath;
    if(!Load()){
        blocked=true;
        Log("couch: p2 profile unavailable, original preserved slot %d",slot);
        Notify("p2 profile unreadable");
    }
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
    const bool owner=rescue ? account && Account()==account && current.bytes.empty() :
                              Identity(slot)==basePath && !basePath.empty();
    if(ok && closed && owner && Safe(target.parent_path()) && Safe(target)) {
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
    Partner checked;
    if(!previous.bytes.empty() && !ParsePartner(previous.bytes,checked)) return false;
    return Publish(Previous(),committed,previous);
}
struct ProfileLock {
    // Independent game processes should never race between validation and
    // rename. The OS removes this transient lock on close or process exit.
    HANDLE handle=CreateFileW(fs::path(path).concat(L".writing").c_str(),DELETE,0,nullptr,
                              CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    ProfileLock()=default;
    ProfileLock(const ProfileLock&)=delete;
    ProfileLock& operator=(const ProfileLock&)=delete;
    ~ProfileLock(){if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle);}
};
bool Commit(const std::string& bytes,bool metadataOnly=false){
    Partner checked;
    if(!ParsePartner(bytes,checked)) return false;
    if(!Safe(path.parent_path().parent_path()) || !Safe(path.parent_path())) return false;
    std::error_code ec;
    if(committed.empty()) fs::create_directories(path.parent_path(),ec);
    if(ec || !Safe(path.parent_path().parent_path()) || !Safe(path.parent_path())) return false;
    ProfileLock lock;
    if(lock.handle==INVALID_HANDLE_VALUE) return false;
    ProfileRead current;
    if(!current.Open(path)) return false;
    if(current.bytes!=committed) {
        Log("couch: P2 profile changed outside this session, preserving disk copy slot %d",slot);
        blocked=true;
        return false;
    }
    if(bytes==committed) return true;
    if(committed.empty()){
        ProfileRead older;
        if(!older.Open(Previous()) || !older.bytes.empty()) return false;
    } else if(!metadataOnly && Config().backups && !RememberPrevious() && !previousWarned) {
        // A damaged/locked older copy stays intact. The verified primary can
        // still be updated independently, just as when snapshots are disabled.
        Log("couch: previous P2 revision unavailable slot %d",slot);
        Notify("check backup folder");
        previousWarned=true;
    }
    if(!Publish(path,bytes,current)) return false;
    committed=bytes;
    return true;
}
std::string Serialize(uint64_t world){
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s<<std::setprecision(9)<<"v1 "<<data.hp<<" "<<data.hpMax<<" "<<data.energy<<" "<<data.energyMax<<" "<<(inDungeon?0:data.x)<<" "<<(inDungeon?0:data.y)<<" "
        <<data.tool<<" "<<data.level<<" "<<data.xp<<" "<<data.cosmetic<<" "<<data.items.size()<<"\n";
    for(auto& it:data.items) s<<it.first<<" "<<it.second<<"\n";
    const int level=Config().progression ? data.personalLevel : data.level;
    const int xp=Config().progression ? data.personalXP : data.xp;
    s<<"personal "<<level<<" "<<xp<<"\n";
    if(world) s<<"world "<<world<<"\n";
    s<<"end\n";
    return s ? s.str() : std::string();
}
// Never auto-import an unpaired record. Preserve a new immutable copy only
// when the active account still agrees with the start of this session.
bool Rescue(){
    if(!account || Account()!=account || slot<0) return false;
    const auto root=Root();
    const auto folder=root/L"Recovery";
    if(root.empty() || !Safe(root.parent_path()) || !Safe(root) || !Safe(folder)) return false;
    auto bytes=Serialize(0);
    Partner checked;
    if(!ParsePartner(bytes,checked)) return false;
    std::error_code ec;
    fs::create_directories(folder,ec);
    if(ec || !Safe(root.parent_path()) || !Safe(root) || !Safe(folder)) return false;
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    const auto time=(ULONGLONG(now.dwHighDateTime)<<32) | now.dwLowDateTime;
    const auto filename=L"recovery-"+std::to_wstring(account)+L"-"+std::to_wstring(slot)+L"-"+
                        std::to_wstring(time)+L"-"+std::to_wstring(GetCurrentProcessId())+L".txt";
    ProfileRead absent;
    return Publish(folder/filename,bytes,absent,true);
}
void Waiting(){
    const auto now=GetTickCount64();
    if(!pendingWarned || now>=pendingReminder) {
        Notify("P2 profile waiting for world save");
        Log("couch: P2 profile waiting for save directory and Data.cin in slot %d",slot);
        pendingReminder=now+60000;
    }
    pendingWarned=true;
}
void Flush(){
    if(blocked || (!dirty && committed.empty())) return;
    if(path.empty()) { if(account && Account()==account) Waiting(); return; }
    if(Identity(slot)!=basePath) {
        if(!identityWarned) {
            Log("couch: save folder changed, P2 write suspended for slot %d",slot);
            Notify("p2 profile write failed");
        }
        identityWarned=true;
        return;
    }
    identityWarned=false;
    const auto current=WorldStamp();
    if(!current) { Waiting(); return; }
    if(!dirty && stamp==current) return;
    // Keep an already-loaded partner associated during solo saves and
    // after they leave. Do not change their stats or rotate .previous.
    std::string bytes;
    if(!dirty) {
        bytes=committed;
        const auto index=bytes.rfind("world ");
        if(index==std::string::npos) return;
        bytes.replace(index,std::string::npos,"world "+std::to_string(current)+"\nend\n");
    } else bytes=Serialize(current);
    if(Commit(bytes,!dirty)) {
        stamp=current;
        if(pendingWarned) Notify("P2 profile saved");
        pendingWarned=false;
        if(dirty && !Config().progression) {data.personalLevel=data.level;data.personalXP=data.xp;}
        dirty=false;
        writeWarned=false;
    } else if(!writeWarned) {
        Log("couch: failed to commit p2 profile");
        Notify("p2 profile write failed");
        writeWarned=true;
    }
}
}
Settings& Config(){ static Settings c=LoadConfig();return c; }
Partner& Data(){return data;}
void Dirty(){dirty=true;}
void SaveSettings(){
    const auto& c=Config();
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s<<"v2 "<<c.enabled<<" "<<c.view<<" "<<c.bags<<" "<<c.color1<<" "<<c.color2<<" "<<c.friendly<<" "<<c.difficulty<<" "<<c.progression<<" "<<c.hud<<" "<<c.swap<<" "<<c.rumble<<" "<<c.dutch<<" "<<c.backups<<"\n";
    auto root=Root();
    if(root.empty() || !s || !CommitConfig(root/L"controls.txt",s.str()) || !CommitPace(root,c.xpPace) ||
       !CommitBalance(root,c))
        Notify("settings write failed");
    else Log("couch: team xp pace %d settings %s",c.xpPace,s.str().c_str());
}
void BeforeJoin(){
    if(slot>=0 && (!account || Account()!=account)){
        if(!identityWarned || !couch::Active()) Notify("P2 save off - check Steam profile");
        identityWarned=true;
        return;
    }
    // Joined() clears the loading-screen toast. Reissue it when the
    // player actually joins, without repeating it on every periodic check.
    if(blocked && !couch::Active()) Notify("p2 profile unreadable");
    if(slot>=0 && path.empty()) {
        if(!couch::Active()) pendingReminder=0;
        Waiting();
        return;
    }
    if(separateWorld && !blocked && !couch::Active()) Notify("New P2 profile - old copy kept");
    if(blocked || !Config().backups || slot<0 || GetTickCount64()<backupAt) return;
    if(Identity(slot)==basePath && Snapshot(slot,path)){
        backupAt=GetTickCount64()+20*60*1000;
        backupWarned=false;
    } else {
        backupAt=GetTickCount64()+60*1000;
        Log("couch: backup deferred slot %d",slot);
        if(!backupWarned) Notify("check backup folder");
        backupWarned=true;
    }
}
void BeginFrame(yyc::CInstance* p){
    int room=int(yyc::GetBuiltinReal(p,yyc::va::YYVar_room));
    if(!couch::IsPartyRoom(room)) return;
    auto v=yyc::GlobalVar(yyc::slot::saveFile);
    if(!v || !yyc::IsNumber(*v)) return;
    const double raw=yyc::ToReal(*v);
    if(!(raw>=0 && raw<=99 && raw==std::floor(raw))) return;
    int now=int(raw);
    if(slot!=now) {
        EndSession();
        slot=now;
        account=Account();
        if(!account) Log("couch: unverified save owner, P2 persistence suspended for slot %d",slot);
    }
    // Tick restores the overworld actor after this frame's first possible flush.
    if(inDungeon && room==yyc::kRoomGame) data.x=data.y=0;
    inDungeon=room!=yyc::kRoomGame;
    if(GetTickCount64()<next) return;
    next=GetTickCount64()+2000;
    if(path.empty()) Bind();
    if(account && failedOwner==account && failedSlot==slot && Account()==account){
        Notify(failedSaved ? "Last P2 profile in Recovery" : "Last P2 profile save failed");
        failedOwner=0;
    }
    Flush();
    if(couch::Active() && !inDungeon) BeforeJoin();
}
void EndSession(){
    if(slot<0) return;
    if(path.empty() && dirty) Bind();
    Flush();
    if(dirty){
        const bool kept=Rescue();
        Log("couch: P2 final write failed for slot %d, manual recovery copy %s",slot,kept?"saved":"unavailable");
        if(account && Account()==account){
            failedOwner=account;
            failedSlot=slot;
            failedSaved=kept;
        }
    }
    stamp=0; basePath.clear(); pendingReminder=0; pendingWarned=separateWorld=false;
    Log("couch: closed p2 slot %d dirty %d",slot,int(dirty));
    backupAt=0;backupWarned=identityWarned=writeWarned=previousWarned=false;
    inDungeon=false;
    slot=-1;account=0;dirty=blocked=false;next=0;path.clear();committed.clear();data={};ResetPanel();
}
}
