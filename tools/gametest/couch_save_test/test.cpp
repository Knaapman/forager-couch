// The default build uses synthetic files only. A separate, read-only
// probe can verify the production account lookup on a target machine.
#ifndef COUCH_ACCOUNT_PROBE
#define COUCH_PROFILE_TEST
#endif
#include "couch_save.cpp"
#include <iostream>
#include <stdexcept>
#include <iterator>
#include <limits>

namespace fs = std::filesystem;
namespace home = coop::home;
static DWORD account = 0;
static int room = yyc::kRoomGame;
static double slotNumber = 3;
static bool active = false, reviving = false;
static int notices = 0;
static std::string lastNotice;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error( \
    "line " + std::to_string(__LINE__) + " failed: " #expr); } while (0)

namespace yyc {
double GetBuiltinReal(CInstance*, uint32_t var) {
    CHECK(var == va::YYVar_room);
    return room;
}
RValue* GlobalVar(int var) {
    CHECK(var == slot::saveFile);
    static RValue value{};
    value.real = slotNumber;
    return &value;
}
bool IsNumber(const RValue& v) { return v.kind == kReal; }
double ToReal(const RValue& v) { return v.real; }
}
namespace coop {
void Log(const char*, ...) {}
namespace couch {
bool Active() { return active; }
bool Reviving() { return reviving; }
}
namespace home {
#ifndef COUCH_ACCOUNT_PROBE
DWORD TestActiveAccount() { return ::account; }
#endif
void ResetPanel() {}
void Notify(const std::string& message, int) { lastNotice=message; ++notices; }
}
}

#ifdef COUCH_ACCOUNT_PROBE
int main() {
    if (!home::Account()) {
        std::cerr << "The local Steam profile could not be verified. No changes made.\n";
        return 1;
    }
    std::cout << "PASS 32-bit Steam profile lookup and local save owner check (read only)\n";
    return 0;
}
#else
static void put(const fs::path& file, const std::string& str) {
    std::ofstream out(file, std::ios::binary);
    out << str;
    out.close();
    CHECK(out.good());
}
// Single synthetic block with a complete Cinder header and offset table.
// Body bytes are arbitrary. No part of Forager or a personal world is used.
static std::string worldBytes(const std::string& tag) {
    CHECK(tag.size()<256);
    std::string bytes(22,0);
    bytes.replace(0,4,"cndr");
    bytes[4]=3;
    bytes[6]=1;
    bytes[14]=char(tag.size());
    bytes[18]=22;
    return bytes+tag;
}
static std::string readBytes(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    CHECK(in.good());
    return {std::istreambuf_iterator<char>(in), {}};
}
static auto state(const fs::path& dir) {
    std::map<fs::path, std::pair<std::string, fs::file_time_type>> entries;
    for (const auto& file : fs::directory_iterator(dir)) {
        if(file.path().filename()=="Recovery" && file.is_directory()) continue;
        CHECK(file.is_regular_file());
        entries[file.path()] = {readBytes(file.path()), file.last_write_time()};
    }
    return entries;
}
static std::string vdf(DWORD id) {
    return "\"steam_autocloud.vdf\"\r\n{\r\n\t\"accountid\"\t\t\"" +
        std::to_string(id) + "\"\r\n}\r\n";
}
static auto partner(int seed) {
    home::Partner p;
    p.hp = seed + 0.5f;
    p.hpMax = 4;
    p.energy = float(50 + seed);
    p.energyMax = 120;
    p.x = float(-10 * seed);
    p.y = float(30 * seed);
    p.tool = 114 + seed;
    p.level = 8 + seed;
    p.xp = 6 * seed;
    p.personalLevel = 3 + seed;
    p.personalXP = seed;
    p.cosmetic = seed;
    p.items = {{1, 21 * seed}, {54, seed}};
    return p;
}
static void verify(const home::Partner& d, const home::Partner& p) {
    CHECK(d.hp == p.hp && d.hpMax == p.hpMax);
    CHECK(d.energy == p.energy && d.energyMax == p.energyMax);
    CHECK(d.x == p.x && d.y == p.y && d.tool == p.tool);
    CHECK(d.level == p.level && d.xp == p.xp && d.cosmetic == p.cosmetic);
    CHECK(d.personalLevel == p.personalLevel && d.personalXP == p.personalXP);
    CHECK(d.items == p.items);
}
static void verify(const home::Partner& p) { verify(home::Data(),p); }
static void finishWith(const home::Partner& p) {
    home::Data() = p;
    home::Dirty();
    home::EndSession();
    verify({});
}
static void run(const fs::path& root) {
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA", root.c_str()));
    CHECK(home::Local() == root);
    const auto profiles = root / "ForagerCouch" / "Profiles";
    CHECK(home::Root() == profiles);
    const auto world = root / "Forager" / "saveData3";
    const auto marker = world.parent_path() / "steam_autocloud.vdf";
    CHECK(fs::create_directories(profiles));
    CHECK(fs::create_directories(world));
    const auto worldFile=world/"Data.cin";
    put(worldFile,worldBytes("synthetic A"));
    WIN32_FILE_ATTRIBUTE_DATA attrs{};
    CHECK(GetFileAttributesExW(world.c_str(), GetFileExInfoStandard, &attrs));
    const auto time = (ULONGLONG(attrs.ftCreationTime.dwHighDateTime) << 32)
                    | attrs.ftCreationTime.dwLowDateTime;
    const auto suffix = "3-" + std::to_string(time) + ".txt";
    const auto legacy = profiles / ("player2-" + suffix);
    const auto first = profiles / ("player2-111-" + suffix);
    const auto second = profiles / ("player2-222-" + suffix);
    const auto previous = fs::path(first).concat(".previous");
    const std::string legacyBytes = "v1 1 4 25 100 8 9 114 4 1 0 1\n54 901\npersonal 1 0\nend\n";
    put(legacy, legacyBytes);
    const auto legacyTime = fs::last_write_time(legacy);
    const auto a = partner(1), b = partner(2);
    for (DWORD id : {111u, 222u}) {
        account = id;
        put(marker, vdf(id));
        home::BeginFrame(nullptr);
        verify({});
        finishWith(id == 111 ? a : b);
        CHECK(fs::is_regular_file(id == 111 ? first : second));
    }
    CHECK(state(profiles).size() == 3);
    const auto saved = state(profiles);
    for (DWORD id : {111u, 222u, 111u}) {
        account = id;
        put(marker, vdf(id));
        home::BeginFrame(nullptr);
        verify(id == 111 ? a : b);
        home::EndSession();
    }
    CHECK(state(profiles) == saved);
    std::cout << "PASS two accounts, same slot and creation time, independent totals, no legacy import\n";

    home::Config().backups=0;
    account=0;home::BeginFrame(nullptr);verify({});
    account=111;home::BeforeJoin();verify(a);home::EndSession();
    put(marker,"partial");home::BeginFrame(nullptr);verify({});
    put(marker,vdf(111));home::next=0;home::BeginFrame(nullptr);verify(a);home::EndSession();
    auto initialLock=CreateFileW(worldFile.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    CHECK(initialLock!=INVALID_HANDLE_VALUE);
    home::BeginFrame(nullptr);CHECK(home::path.empty() && home::account==111);verify({});
    CHECK(!home::BeforeJoin() && !home::dirty && lastNotice=="P2 save busy - try Start again");
    CHECK(CloseHandle(initialLock));
    CHECK(home::BeforeJoin());verify(a);home::EndSession();
    std::cout << "PASS first-frame world read lock clears before join without losing the saved partner\n";
    // Never import a new account over an earlier observed login, or a
    // verified record over changes made while ownership was unknown.
    put(marker,"partial");home::BeginFrame(nullptr);
    account=222;put(marker,vdf(222));home::BeforeJoin();verify({});
    CHECK(!home::account);home::EndSession();
    account=0;home::BeginFrame(nullptr);home::BeforeJoin();
    account=222;home::next=0;home::BeginFrame(nullptr);verify({});
    CHECK(!home::account);home::EndSession();
    account=0;home::BeginFrame(nullptr);home::Data()=a;home::Dirty();
    account=222;home::BeforeJoin();verify(a);CHECK(!home::account);home::EndSession();
    CHECK(state(profiles)==saved && !fs::exists(profiles/"Recovery"));
    account=111;put(marker,vdf(111));home::Config().backups=1;
    std::cout << "PASS transient identity recovers before joining, never after a different user, unverified play or dirty data\n";

    auto refused = [&](DWORD id) {
        account = id;
        const auto markerState = fs::exists(marker) ? readBytes(marker) : std::string();
        home::BeginFrame(nullptr);
        verify({});
        home::BeforeJoin();
        finishWith(b);
        CHECK(state(profiles) == saved && !fs::exists(profiles/"Backups"));
        CHECK(markerState.empty() ? !fs::exists(marker) : readBytes(marker) == markerState);
    };
    refused(0);
    refused(222);
    refused(333);
    put(marker, "malformed");
    refused(111);
    put(marker, "\"steam_autocloud.vdf\" { \"accountid\" \"111oops\" }");
    refused(111);
    put(marker, vdf(111) + vdf(222));
    refused(111);
    CHECK(fs::remove(marker));
    refused(0);
    home::BeginFrame(nullptr);
    account = 333;
    finishWith(a);
    CHECK(state(profiles) == saved);
    std::cout << "PASS unknown account, mismatched and malformed markers refuse load and write\n";

    account = 111;
    home::BeginFrame(nullptr);
    verify(a);
    account = 222;
    finishWith(b);
    CHECK(state(profiles) == saved);
    account = 111;
    home::BeginFrame(nullptr);
    verify(a);
    put(marker, vdf(222));
    finishWith(b);
    CHECK(state(profiles) == saved);
    CHECK(fs::remove(marker));
    auto changed = a;
    changed.items[54] += 20;
    home::BeginFrame(nullptr);
    verify(a);
    finishWith(changed);
    home::BeginFrame(nullptr);
    verify(changed);
    home::EndSession();
    CHECK(readBytes(second) == saved.at(second).first);
    std::cout << "PASS account and marker switches before flush, missing marker with active account\n";

    CHECK(readBytes(previous) == saved.at(first).first);
    const auto changedBytes = readBytes(first);
    home::BeginFrame(nullptr);
    verify(changed);
    finishWith(a);
    CHECK(readBytes(previous) == changedBytes && readBytes(first) == saved.at(first).first);
    const auto stable = state(profiles);
    home::BeginFrame(nullptr);
    finishWith(a);
    CHECK(state(profiles) == stable);
    std::cout << "PASS rolling previous revision, exact bytes and no rotation on unchanged state\n";

    auto invalidFile = [&](const std::string& bad) {
        put(first,bad);
        const auto broken = state(profiles);
        home::BeginFrame(nullptr);
        verify({});
        CHECK(home::blocked);
        finishWith(a);
        CHECK(state(profiles) == broken);
    };
    invalidFile("");
    invalidFile("v1 1 3 21 100 0 0 114 1 0 0 2\n54 3\n");
    invalidFile("v1 1 3 21 100 0 0 114 1 0 0 2\n54 3\n54 4\nend\n");
    invalidFile(legacyBytes + "junk");
    invalidFile(legacyBytes + std::string("\0",1));
    invalidFile(legacyBytes + std::string(128*1024,' '));
    invalidFile(legacyBytes.substr(0,legacyBytes.size()-4)+"world -1\nend\n");
    CHECK(fs::remove(first));
    home::BeginFrame(nullptr);
    verify({});
    CHECK(home::blocked);
    finishWith(a);
    CHECK(!fs::exists(first) && readBytes(previous) == changedBytes);
    CHECK(readBytes(legacy) == legacyBytes && fs::last_write_time(legacy) == legacyTime);
    std::cout << "PASS truncated, duplicate, oversize, extra bytes and missing primary, no automatic recovery\n";

    const auto good = saved.at(first).first;
    put(first,good);
    const auto validState = state(profiles);
    auto invalidLive = [&](const home::Partner& p) {
        home::BeginFrame(nullptr);
        verify(a);
        finishWith(p);
        CHECK(state(profiles) == validState);
    };
    auto invalid=a;
    invalid.hp=std::numeric_limits<float>::quiet_NaN();
    invalidLive(invalid);
    invalid=a;invalid.items[0]=-1;
    invalidLive(invalid);
    invalid=a;invalid.personalXP=100000;
    invalidLive(invalid);
    invalid=a;invalid.tool=-4;
    invalidLive(invalid);
    std::cout << "PASS malformed runtime state cannot replace the last usable profile\n";

    for (const auto& replaced : {saved.at(second).first, std::string("truncated"), std::string()}) {
        put(first,good);
        home::BeginFrame(nullptr);
        verify(a);
        if (replaced.empty()) CHECK(fs::remove(first));
        else put(first,replaced);
        const auto external=state(profiles);
        finishWith(changed);
        CHECK(state(profiles)==external);
    }
    CHECK(fs::remove(previous));
    home::BeginFrame(nullptr);
    verify({});
    put(first,good);
    finishWith(b);
    CHECK(readBytes(first)==good && !fs::exists(previous));
    std::cout << "PASS mid-session replacement, truncation, removal and late profile creation preserved\n";

    home::BeginFrame(nullptr);
    verify(a);
    home::Data()=changed;
    home::Dirty();
    notices=0;
    {
        home::ProfileLock competing;
        CHECK(competing.handle!=INVALID_HANDLE_VALUE);
        home::Flush(); home::Flush();
        CHECK(home::dirty && !home::blocked && notices==1 && readBytes(first)==good);
    }
    auto locked=CreateFileW(first.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    CHECK(locked!=INVALID_HANDLE_VALUE);
    home::Flush();
    CHECK(home::dirty && !home::blocked && notices==1);
    CHECK(CloseHandle(locked));
    home::Flush();
    CHECK(!home::dirty && readBytes(first)==changedBytes && readBytes(previous)==good);
    home::EndSession();
    std::cout << "PASS contending writer or exclusive reader retries after unlock with a single warning\n";

    const auto current=state(profiles);
    for(double number:{-0.1,3.8,100.,std::numeric_limits<double>::quiet_NaN()}) {
        slotNumber=number;
        home::BeginFrame(nullptr);
        CHECK(home::slot==-1);
    }
    slotNumber=3;
    home::BeginFrame(nullptr);
    verify(changed);
    const auto parked=world.parent_path()/"other";
    fs::rename(world,parked);
    CHECK(fs::create_directory(world));
    // Filesystem tunnelling can give a recreated directory its old timestamp.
    auto replacement=CreateFileW(world.c_str(),FILE_WRITE_ATTRIBUTES,0,nullptr,OPEN_EXISTING,
                                 FILE_FLAG_BACKUP_SEMANTICS,nullptr);
    CHECK(replacement!=INVALID_HANDLE_VALUE);
    CHECK(SetFileTime(replacement,&attrs.ftCreationTime,nullptr,nullptr));
    CHECK(CloseHandle(replacement));
    put(worldFile,worldBytes("replacement directory with original creation time"));
    CHECK(home::Identity(3)!=first);
    finishWith(a);
    CHECK(state(profiles)==current);
    CHECK(fs::remove(worldFile));
    CHECK(fs::remove(world));
    fs::rename(parked,world);
    std::cout << "PASS invalid slot numbers and replaced directories with identical creation times cannot redirect writes\n";

    put(previous,"broken older file");
    home::BeginFrame(nullptr);
    verify(changed);
    finishWith(a);
    CHECK(readBytes(first)==good && readBytes(previous)=="broken older file");
    put(previous,good);
    home::Config().backups=0;
    home::BeginFrame(nullptr);
    finishWith(changed);
    home::BeginFrame(nullptr);
    finishWith(b);
    CHECK(readBytes(previous)==good);
    home::Config().backups=1;
    std::cout << "PASS damaged previous revision preserved, backup switch controls future rotation\n";

    const std::string oldProfile="v1 1 4 25 100 8 9 114 4 1 0 1\r\n54 901\r\nend";
    put(first,oldProfile);
    notices=0;
    home::BeginFrame(nullptr);
    verify({});
    CHECK(home::separateWorld && home::path!=first);
    home::BeforeJoin();
    CHECK(notices>0);
    home::EndSession();
    CHECK(readBytes(first)==oldProfile);
    // Simulate an explicit user migration after verifying ownership.
    put(first,oldProfile.substr(0,oldProfile.size()-3)+good.substr(good.find("world ")));
    home::BeginFrame(nullptr);
    CHECK(home::Data().level==4 && home::Data().items.at(54)==901);
    finishWith(a);
    home::Config().progression=0;
    home::BeginFrame(nullptr);
    CHECK(home::Data().level==a.personalLevel && home::Data().xp==a.personalXP);
    home::EndSession();
    CHECK(readBytes(first)==good && readBytes(second)==saved.at(second).first);
    CHECK(readBytes(legacy)==legacyBytes && fs::last_write_time(legacy)==legacyTime);
    std::cout << "PASS old v1 unbound record preserved, manual migration, personal-level reload and unscoped legacy preservation\n";

    home::Config() = {0, 3, 0, 5, 4, 1, 2, 0, 0, 1, 0, 0};
    home::SaveSettings();
    home::Config() = {};
    const auto c = home::LoadConfig();
    CHECK(!c.enabled && c.view == 3 && !c.bags && c.color1 == 5 && c.color2 == 4);
    CHECK(c.friendly && c.difficulty == 2 && !c.progression && !c.hud && c.swap);
    CHECK(!c.rumble && !c.backups && c.xpPace==2);
    CHECK(state(profiles).size() == 5);
    std::cout << "PASS settings round trip\n";

    const auto controls=profiles/"controls.txt";
    const auto temp=profiles/"controls.txt.tmp";
    put(controls,"v2 0 3 0 5 4 1 2 0 0 1 0 1 0\n");
    const auto prior=home::LoadConfig();
    CHECK(prior.view==3 && prior.swap && !prior.rumble && !prior.backups);
    home::Config()=prior;
    home::SaveSettings();
    CHECK(readBytes(controls).find("v2 0 3 0 5 4 1 2 0 0 1 0 0 0")==0);
    home::Config()={};
    const std::string v1="v1 1 2 1 0 1 0 1 1 1 0\r\n";
    put(controls,v1);
    CHECK(home::LoadConfig().view==2 && home::LoadConfig().xpPace==2);
    put(temp,"pending");
    notices=0;
    home::SaveSettings();
    CHECK(notices==1 && readBytes(temp)=="pending" && readBytes(controls)==v1);
    CHECK(fs::remove(temp));
    home::SaveSettings();
    CHECK(home::LoadConfig().view==0 && readBytes(controls).find("v2 ")==0);
    {
        const auto file=profiles/"balance.txt",staged=profiles/"balance.txt.tmp";
        const auto old=readBytes(controls);
        CHECK(!fs::exists(file) && home::LoadConfig().combat==coop::balance::presets[0]);
        home::Config().combat={25,75,0,9};
        home::Config().measure=1;
        notices=0;
        home::SaveSettings();
        CHECK(!notices && home::LoadConfig().combat==home::Config().combat && home::LoadConfig().measure==1);
        CHECK(readBytes(controls)==old && !fs::exists(profiles/"xp-pace.txt"));
        put(staged,"pending");
        home::Config().combat={};
        home::Config().measure=0;
        home::SaveSettings();
        CHECK(notices==1 && home::LoadConfig().measure==1 && readBytes(staged)=="pending");
        CHECK(fs::remove(staged));
        for(auto* bad:{"v1 1 50 1 12 0","v1 25 125 1 12 0","v1 0 0 1 0 0","v2 0 0 0 12 1",
                      "v1 0 0 0 12 1 x","v1 50 0 0 12 -1","v1 0 0 2 12 1",""}) {
            put(file,bad);notices=0;
            home::SaveSettings();
            const auto loaded=home::LoadConfig();
            CHECK(notices==1 && readBytes(file)==bad && loaded.combat==coop::balance::presets[0] && loaded.measure==home::Settings{}.measure);
        }
        CHECK(fs::remove(file));
        notices=0;
        std::cout << "PASS 1.3 combat defaults, custom save and malformed and pending balance files preserved\n";
    }
    {
        const auto pace=profiles/"xp-pace.txt";
        const auto pending=profiles/"xp-pace.txt.tmp";
        const auto old=readBytes(controls);
        CHECK(home::Settings{}.xpPace==2 && !fs::exists(pace));
        for(int step:{0,1,2}) {
            notices=0;
            home::Config().xpPace=step;
            home::SaveSettings();
            CHECK(!notices && home::LoadConfig().xpPace==step);
            CHECK(readBytes(controls)==old);
        }
        home::Config().xpPace=1;
        put(pending,"pending");
        notices=0;
        home::SaveSettings();
        CHECK(notices==1 && readBytes(pending)=="pending" && home::LoadConfig().xpPace==2);
        CHECK(fs::remove(pending));
        for(const auto* bad:{"v1 -1","v1 3","v1 1 trailing","v1 1.5","v2 0",""}) {
            put(pace,bad);
            notices=0;
            home::SaveSettings();
            CHECK(notices==1 && readBytes(pace)==bad && readBytes(controls)==old);
            CHECK(home::LoadConfig().xpPace==2);
        }
        CHECK(fs::remove(pace));
        home::Config().xpPace=2;
        std::cout << "PASS XP pace defaults, three persisted rates, rollback-compatible v2 controls and preserved invalid files\n";
    }
    for (const auto& bad : {v1+"unknown",std::string("v3 newer"),std::string()}) {
        put(controls,bad);
        const auto before=state(profiles);
        notices=0;
        home::SaveSettings();
        CHECK(notices==1 && state(profiles)==before);
    }
    std::cout << "PASS valid v1 controls upgrade, malformed settings and pending temporary files preserved\n";

    fs::rename(root/"ForagerCouch",root/"original");
    fs::rename(world,parked);
    home::BeginFrame(nullptr);
    CHECK(home::path.empty() && !fs::exists(profiles));
    fs::rename(parked,world);
    finishWith(a);
    CHECK(readBytes(first)==good && !fs::exists(previous));
    fs::rename(world,parked);
    home::BeginFrame(nullptr);
    fs::rename(parked,world);
    finishWith(b);
    CHECK(readBytes(first)==good && !fs::exists(previous));
    room=14;
    home::BeginFrame(nullptr);
    verify(a);
    finishWith(b);
    room=yyc::kRoomGame;
    home::BeginFrame(nullptr);
    auto regroup=b;
    regroup.x=regroup.y=0;
    verify(regroup);
    home::EndSession();
    CHECK(readBytes(previous)==good);
    std::cout << "PASS first autosave creates profile folders, late existing profile preserved, dungeon coordinates cleared\n";

    // Metadata-only updates keep the P2 stats after P2 leaves or a solo save.
    home::BeginFrame(nullptr);
    verify(regroup);
    put(worldFile,worldBytes("synthetic A - solo save"));
    home::EndSession();
    CHECK(readBytes(previous)==good);
    home::BeginFrame(nullptr);
    verify(regroup);
    home::Data()=a;
    home::Dirty();
    home::Flush();
    CHECK(!home::dirty);
    put(worldFile,worldBytes("synthetic A - later save"));
    home::next=0;
    home::BeginFrame(nullptr);
    home::EndSession();
    home::BeginFrame(nullptr);
    verify(a);
    home::EndSession();
    const auto finalA=state(profiles);
    std::cout << "PASS normal solo and post-disconnect world saves keep last P2 and preserve previous copy\n";

    // Same NTFS folder and owner, entirely different world contents.
    put(worldFile,worldBytes("synthetic B - slot reused"));
    home::BeginFrame(nullptr);
    verify({});
    CHECK(!home::blocked && home::separateWorld && home::path!=first);
    const auto alternate=home::path;
    finishWith(b);
    CHECK(readBytes(first)==finalA.at(first).first && readBytes(previous)==finalA.at(previous).first);
    home::BeginFrame(nullptr);
    verify(b);
    put(worldFile,worldBytes("synthetic B - autosaved"));
    home::EndSession();
    home::BeginFrame(nullptr);
    CHECK(home::path==alternate);
    verify(b);
    home::EndSession();
    put(worldFile,worldBytes("synthetic A - later save"));
    home::BeginFrame(nullptr);
    CHECK(home::path==first);
    verify(a);
    home::EndSession();
    std::cout << "PASS in-place slot replacement, alternate profile autosave and original world return\n";

    put(worldFile,worldBytes("synthetic B - slot reused"));
    const auto alternateBytes=readBytes(alternate);
    home::BeginFrame(nullptr);
    CHECK(home::path!=alternate && !home::blocked);
    verify({});
    finishWith(a);
    CHECK(readBytes(alternate)==alternateBytes);
    put(worldFile,worldBytes("synthetic B - autosaved"));
    home::BeginFrame(nullptr);
    CHECK(home::path==alternate);
    verify(b);
    home::EndSession();
    put(worldFile,worldBytes("synthetic A - later save"));
    std::cout << "PASS rollback to a sibling's initial stamp preserves its current revision\n";

    const auto stableA=state(profiles);
    const auto recovery=profiles/"Recovery";
    const auto initialCopies=fs::exists(recovery)?state(recovery).size():0u;
    fs::rename(world,parked);
    notices=0;
    home::BeginFrame(nullptr);
    home::BeforeJoin();
    CHECK(notices==1);
    home::Data()=b;
    home::Dirty();
    home::Flush();
    CHECK(home::dirty && notices==1);
    home::EndSession();
    CHECK(state(profiles)==stableA);
    const auto copies=state(recovery);
    CHECK(copies.size()==initialCopies+1);
    bool restored=false;
    for(const auto& item:copies) {
        home::Partner p;
        uint64_t stamp=1;
        CHECK(home::ParsePartner(item.second.first,p,&stamp) && stamp==0);
        if(p.items==b.items && p.x==b.x && p.level==b.level) restored=true;
        CHECK(item.first.filename().wstring().find(L"recovery-111-3-")==0);
    }
    CHECK(restored);
    fs::rename(parked,world);
    notices=0;
    home::BeginFrame(nullptr);
    CHECK(notices==1);
    verify(a);
    home::EndSession();
    std::cout << "PASS no save folder warns, account-bound manual recovery never loaded automatically\n";

    home::BeginFrame(nullptr);
    {
        home::ProfileLock competing;
        CHECK(competing.handle!=INVALID_HANDLE_VALUE);
        finishWith(b);
    }
    CHECK(state(profiles)==stableA && state(recovery).size()==copies.size()+1);
    const auto rescued=state(recovery);
    home::BeginFrame(nullptr);
    account=222;
    finishWith(b);
    account=111;
    CHECK(state(profiles)==stableA && state(recovery)==rescued);
    std::cout << "PASS failed final flush creates separate recovery, account changes refuse it\n";

    slotNumber=4;
    const auto fresh=root/"Forager"/"saveData4";
    CHECK(fs::create_directory(fresh));
    notices=0;
    home::BeginFrame(nullptr);
    CHECK(home::path.empty());
    CHECK(home::BeforeJoin());
    CHECK(notices==1);
    home::Data()=a;
    home::Dirty();
    put(fresh/"Data.cin","cndr");
    home::next=0;
    home::BeginFrame(nullptr);
    CHECK(home::dirty && home::path.empty());
    put(fresh/"Data.cin",worldBytes("synthetic fresh world"));
    home::next=0;
    home::BeginFrame(nullptr);
    CHECK(!home::dirty && !home::blocked && !home::path.empty());
    home::EndSession();
    home::BeginFrame(nullptr);
    verify(a);
    home::EndSession();
    std::cout << "PASS late first Data.cin, partial save and subsequent retry\n";

    // A read lock or malformed header should not destroy the last valid
    // pairing, and the next game write should be picked up automatically.
    home::BeginFrame(nullptr);
    verify(a);
    auto file=fresh/"Data.cin";
    const auto lastGood=readBytes(home::path);
    auto busy=CreateFileW(file.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    CHECK(busy!=INVALID_HANDLE_VALUE);
    home::Data()=b;
    home::Dirty();
    home::Flush();
    CHECK(home::dirty && readBytes(home::path)==lastGood && lastNotice=="P2 save pending - file busy");
    CHECK(CloseHandle(busy));
    put(file,"bad header");
    home::Flush();
    CHECK(home::dirty && readBytes(home::path)==lastGood && lastNotice=="P2 save pending - incomplete file");
    put(file,worldBytes("back in service"));
    home::Flush();
    CHECK(!home::dirty);
    home::EndSession();
    home::BeginFrame(nullptr);
    verify(b);
    home::EndSession();
    std::cout << "PASS locked or damaged world cannot replace a good pairing, normal retry after repair\n";

    // The full 16-bit table fits in a single read. Never validate against
    // bytes outside the supplied prefix, even if the file itself is larger.
    constexpr size_t entries=65535, tableEnd=10+12*entries;
    std::string prefix(tableEnd,0);
    prefix.replace(0,4,"cndr");
    prefix[6]=prefix[7]=char(-1);
    const auto set32=[](std::string& bytes,size_t at,uint32_t value){
        for(unsigned j=0;j<4;++j) bytes[at+j]=char(value>>(8*j));
    };
    for(size_t offset=10;offset<tableEnd;offset+=12) set32(prefix,offset+8,tableEnd);
    const auto* header=reinterpret_cast<const uint8_t*>(prefix.data());
    CHECK(coop::files::IsCompleteCinderHeader(header,tableEnd,home::worldLimit));
    CHECK(!coop::files::IsCompleteCinderHeader(header,tableEnd-1,home::worldLimit));
    CHECK(!coop::files::IsCompleteCinderHeader(header,tableEnd,tableEnd-1));
    set32(prefix,tableEnd-8,home::worldLimit-tableEnd+1);
    CHECK(!coop::files::IsCompleteCinderHeader(header,tableEnd,home::worldLimit));
    std::cout << "PASS maximum-size Cinder table, short prefix and out-of-file payload rejected\n";

    slotNumber=5;
    const auto bigDir=root/"Forager"/"saveData5", large=bigDir/"Data.cin";
    CHECK(fs::create_directory(bigDir));
    auto block=worldBytes("Z");
    block.resize(8*1024*1024+113,'x');
    set32(block,14,uint32_t(block.size()-22));
    put(large,block);
    home::BeginFrame(nullptr);
    CHECK(!home::path.empty() && home::stamp!=0);
    uint64_t legacyStamp=14695981039346656037ull;
    for(unsigned char ch:block) legacyStamp=(legacyStamp^ch)*1099511628211ull;
    CHECK(legacyStamp==home::stamp);
    const auto bigProfile=home::path;
    home::Data()=a;
    home::Dirty();
    home::Flush();
    CHECK(!home::dirty);
    const auto& revision=home::observed.revision;
    if(revision.changed && (revision.info.nFileIndexLow || revision.info.nFileIndexHigh)){
        home::observed.until=UINT64_MAX;
        CHECK(home::WorldStamp()==legacyStamp && home::observed.until==UINT64_MAX);
        home::observed.until=0;
        CHECK(home::WorldStamp()==legacyStamp && home::observed.until!=0);
    }
    const auto oldTime=fs::last_write_time(large);
    block.back()='y';
    const auto replacementData=bigDir/"replacement";
    put(replacementData,block);
    fs::last_write_time(replacementData,oldTime);
    CHECK(MoveFileExW(replacementData.c_str(),large.c_str(),MOVEFILE_REPLACE_EXISTING));
    home::Flush();
    CHECK(home::stamp!=legacyStamp && home::stamp!=0);
    home::EndSession();
    home::BeginFrame(nullptr);
    verify(a);
    home::EndSession();
    std::cout << "PASS streamed world above 8 MiB, legacy stamp, cache expiry and same-size replacement\n";

    const auto goodLarge=readBytes(bigProfile);
    fs::resize_file(large,home::worldLimit);
    home::BeginFrame(nullptr);
    CHECK(home::stamp && !home::path.empty() && home::separateWorld);
    home::EndSession();
    CHECK(readBytes(bigProfile)==goodLarge);
    std::cout << "PASS 64 MiB Data.cin boundary recognized without replacing an earlier island\n";

    fs::resize_file(large,home::worldLimit+1);
    home::BeginFrame(nullptr);
    home::BeforeJoin();
    CHECK(lastNotice=="P2 save off - Data.cin over 64 MiB" && home::path.empty());
    const auto beforeOversize=state(recovery).size();
    finishWith(b);
    CHECK(state(recovery).size()==beforeOversize+1 && readBytes(bigProfile)==goodLarge);
    put(large,block);
    home::BeginFrame(nullptr);
    verify(a);
    home::EndSession();
    std::cout << "PASS over 64 MiB diagnosed, existing pairing untouched, manual recovery saved\n";

    slotNumber=6;
    const auto island=root/"Forager"/"saveData6", source=island/"Data.cin";
    const auto archives=profiles/"Backups";
    CHECK(fs::create_directories(island/"Zones"));
    put(source,worldBytes("island one"));
    put(island/"Zones"/"Forager.main.cin",worldBytes("overworld"));
    home::Config().backups=1;
    home::BeginFrame(nullptr);
    const auto pairedPath=home::path;
    auto down=b;
    down.hp=0;
    home::Data()=down;
    home::Dirty();
    active=true;
    reviving=true;
    home::next=0;
    home::BeginFrame(nullptr);
    CHECK(!home::dirty && fs::exists(pairedPath) && !fs::exists(archives));
    reviving=false;
    home::next=0;
    home::BeginFrame(nullptr);
    CHECK(!home::backupWarned && fs::exists(archives));
    const auto firstSnapshot=fs::directory_iterator(archives)->path();
    const auto inside=firstSnapshot/"Profiles"/pairedPath.filename();
    CHECK(readBytes(inside)==readBytes(pairedPath));
    CHECK(readBytes(firstSnapshot/"saveData6"/"Data.cin")==readBytes(source));
    std::cout << "PASS rescue defers only timed backup, zero HP and allocations still committed\n";

    const auto countArchives=[&](){return std::distance(fs::directory_iterator(archives),fs::directory_iterator());};
    put(source,worldBytes("island two"));
    home::backupAt=0;
    home::BeforeJoin();
    CHECK(home::backupWarned && lastNotice=="P2 backup waiting for matching save" && countArchives()==1);
    home::Data()=a;
    home::Dirty();
    home::Flush();
    CHECK(!home::dirty);
    Sleep(35);
    home::backupAt=0;
    home::BeforeJoin();
    CHECK(!home::backupWarned && countArchives()==2);
    put(pairedPath,readBytes(inside));
    home::backupAt=0;
    home::BeforeJoin();
    CHECK(home::backupWarned && countArchives()==2);
    active=false;
    home::EndSession();
    // Simulate restoring the first matched pair to the disposable slot.
    put(source,readBytes(firstSnapshot/"saveData6"/"Data.cin"));
    home::BeginFrame(nullptr);
    CHECK(home::path==pairedPath && !home::blocked);
    verify(down);
    home::EndSession();
    std::cout << "PASS reject stale world or external P2 edits, retry matched pair and reload first snapshot\n";
#ifdef COUCH_FOUR
#include "party.inc"
#endif
}
int main() try {
    const auto temp = fs::canonical(fs::temp_directory_path());
    const auto root = temp / ("couch-save-test-" + std::to_string(GetCurrentProcessId())
                               + "-" + std::to_string(GetTickCount64()));
    CHECK(fs::create_directory(root));
    CHECK(fs::canonical(root) == root);
    run(root);
    CHECK(fs::canonical(root) == root && root.parent_path() == temp);
    CHECK(fs::remove_all(root) > 0);
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL " << e.what() << '\n';
    return 1;
}
#endif
