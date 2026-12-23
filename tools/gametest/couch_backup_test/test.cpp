// Link the unmodified snapshot and file implementations. No game process or profile is used.
#include "couch_backup.h"
#include "files.h"
#include "log.h"
#include <windows.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error( \
    "line " + std::to_string(__LINE__) + " failed: " #expr); } while (false)

namespace coop { void Log(const char*, ...) {} }
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
using Tree = std::map<fs::path, Bytes>;

// A single synthetic table entry followed by four arbitrary bytes.
Bytes Cinder(uint8_t marker) {
    return {'c','n','d','r', 0,0, 1,0, 0,0, 1,0,0,0,
            4,0,0,0, 22,0,0,0, marker,0,0xff,0x0a};
}

void Put(const fs::path& path, const Bytes& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!bytes.empty()) out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    out.close();
    CHECK(out.good());
}

Tree Contents(const fs::path& root) {
    Tree result;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        CHECK(!(GetFileAttributesW(entry.path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT));
        if (entry.is_directory()) continue;
        CHECK(entry.is_regular_file());
        std::ifstream in(entry.path(), std::ios::binary);
        CHECK(in.good());
        result.emplace(entry.path().lexically_relative(root),
                       Bytes(std::istreambuf_iterator<char>(in), {}));
    }
    return result;
}

std::set<fs::path> Published(const fs::path& root) {
    std::set<fs::path> names;
    for (const auto& entry : fs::directory_iterator(root)) {
        CHECK(entry.is_directory() && entry.path().extension()!=L".partial");
        CHECK(entry.path().filename().wstring().find(L"slot7-")==0);
        names.insert(entry.path());
    }
    return names;
}

void Test(const fs::path& root) {
    const auto world=root/L"Forager"/L"saveData7";
    const auto data=world/L"Data.cin", zone=world/L"Zones"/L"Forager.main.cin";
    const auto extra=world/L"Zones"/L"Test"/L"Room.cin";
    const auto profile=root/L"TestMod"/L"Profiles"/L"partner.txt";
    const auto controls=profile.parent_path()/L"controls.txt";
    const auto backups=profile.parent_path()/L"Backups";
    using coop::home::BackupResult;
    const auto digest=[](const Bytes& bytes){
        coop::home::WorldDigest d;
        d.Add(bytes.data(),bytes.size());
        return d.Finish();
    };
    auto expectedStamp=digest(Cinder(1));
    std::string record;
    const auto Snapshot=[&](int slot,const fs::path& path){
        return coop::home::Snapshot(slot,path,expectedStamp,record)==BackupResult::Saved;
    };
    CHECK(!Snapshot(-1,profile) && !Snapshot(100,profile) && !Snapshot(7,{}));
    CHECK(!Snapshot(7,profile));
    CHECK(!fs::exists(world));
    Put(data,Cinder(1));
    CHECK(!Snapshot(7,profile));
    Put(zone,Cinder(2));
    Put(extra,Cinder(3));
    Put(world/L"notes.txt",{'x'});
    Put(world.parent_path()/L"saveData8"/L"Data.cin",Cinder(4));
    const Tree original=Contents(world.parent_path());
    const auto stamp=fs::last_write_time(data);
    CHECK(!fs::exists(backups));
    CHECK(Snapshot(7,profile));
    const auto first=Published(backups);
    CHECK(first.size()==1);
    const auto old=*first.begin();
    const Tree expected={{L"saveData7/Data.cin",Cinder(1)},
                         {L"saveData7/Zones/Forager.main.cin",Cinder(2)},
                         {L"saveData7/Zones/Test/Room.cin",Cinder(3)}};
    CHECK(Contents(old)==expected);
    CHECK(!fs::exists(profile) && !fs::exists(controls));
    CHECK(Contents(world.parent_path())==original && fs::last_write_time(data)==stamp);
    std::puts("PASS missing inputs rejected, isolated slot, exact nested bytes, no sidecars required");

    // Fixture edits simulate a later game save and two optional companion files.
    Put(data,Cinder(9));
    expectedStamp=digest(Cinder(9));
    record="v1 1 4 25 100 8 9 114 4 1 0 1\n54 901\npersonal 1 0\nworld "+std::to_string(expectedStamp)+"\nend\n";
    const Bytes profileBytes(record.begin(),record.end());
    Put(profile,profileBytes);
    Put(controls,{'o','n'});
    const auto previousStamp=fs::last_write_time(old/L"saveData7"/L"Data.cin");
    const Tree secondInput=Contents(world.parent_path());
    Sleep(35); // Snapshot names include the local wall clock in milliseconds.
    CHECK(Snapshot(7,profile));
    auto both=Published(backups);
    CHECK(both.size()==2 && both.erase(old)==1);
    Tree newer=expected;
    newer[L"saveData7/Data.cin"]=Cinder(9);
    newer[L"Profiles/partner.txt"]=profileBytes;
    newer[L"Profiles/controls.txt"]={'o','n'};
    CHECK(Contents(*both.begin())==newer);
    CHECK(Contents(old)==expected && fs::last_write_time(old/L"saveData7"/L"Data.cin")==previousStamp);
    CHECK(Contents(world.parent_path())==secondInput);
    std::puts("PASS optional sidecars captured, source and previous snapshot unchanged");

    const auto snapshots=Published(backups);
    auto reject=[&](const fs::path& file, const Bytes& bad) {
        Put(file,bad);
        const auto before=Contents(root);
        CHECK(!Snapshot(7,profile));
        CHECK(Contents(root)==before && Published(backups)==snapshots);
    };
    CHECK(coop::home::Snapshot(7,profile,expectedStamp,{})==BackupResult::Changed);
    CHECK(coop::home::Snapshot(7,profile,digest(Cinder(1)),record)==BackupResult::Changed);
    CHECK(fs::remove(profile));
    CHECK(coop::home::Snapshot(7,profile,expectedStamp,record)==BackupResult::Changed);
    auto edited=profileBytes;
    edited[3]='3';
    reject(profile,edited);
    Put(profile,profileBytes);
    reject(data,Cinder(1));
    Put(data,Cinder(9));
    CHECK(Published(backups)==snapshots);
    std::puts("PASS stale world, external partner edits and unexpected or missing records cannot publish");

    auto bytes=Cinder(2);
    for (size_t n=0; n<bytes.size(); ++n)
        reject(zone,Bytes(bytes.begin(),bytes.begin()+n));
    Put(zone,bytes);
    auto bad=Cinder(3);
    bad[0]='?'; reject(extra,bad);
    bad=Cinder(3); bad[6]=0; reject(extra,bad);
    bad=Cinder(3); bad[18]=21; reject(extra,bad);
    bad=Cinder(3); bad[17]=0xff; reject(extra,bad);
    Put(extra,Cinder(3));
    reject(data,Bytes(5,0));
    Put(data,Cinder(9));
    std::puts("PASS every truncated length and malformed signatures, tables, offsets and lengths refused");

    reject(profile,{});
    reject(profile,Bytes(1024*1024+1,0x7f));
    Put(profile,profileBytes);
    reject(controls,{});
    Put(controls,{'o','n'});
    HANDLE locked=CreateFileW(zone.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
    CHECK(locked!=INVALID_HANDLE_VALUE);
    const bool captured=Snapshot(7,profile);
    CloseHandle(locked);
    CHECK(!captured && Published(backups)==snapshots);
    CHECK(Contents(old)==expected && Contents(*both.begin())==newer);
    CHECK(Contents(world.parent_path())==secondInput);
    std::puts("PASS invalid sidecars and locked world refused, both prior backups retained");

    // The total includes all zones. An oversized set is rejected before
    // allocating buffers for the world's payloads or creating a stage.
    fs::resize_file(extra,coop::home::worldLimit);
    CHECK(coop::home::Snapshot(7,profile,expectedStamp,record)==BackupResult::Oversize);
    CHECK(Published(backups)==snapshots);
    Put(extra,Cinder(3));
    CHECK(Contents(world.parent_path())==secondInput);
    std::puts("PASS combined 64 MiB world budget includes nested zones, no partial directory created");
}

int main() {
    try {
        const auto temp=fs::canonical(fs::temp_directory_path());
        const auto root=temp/(L"couch-backup-test-"+std::to_wstring(GetCurrentProcessId())+
                              L"-"+std::to_wstring(GetTickCount64()));
        CHECK(root.parent_path()==temp && fs::create_directory(root));
        std::wprintf(L"Synthetic test directory %ls\n",root.c_str());
        Test(root);
        // Only a freshly created child of TEMP is eligible for cleanup.
        CHECK(fs::canonical(root)==root && root.parent_path()==temp);
        CHECK(fs::remove_all(root)>0);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"FAIL %s\n",e.what());
        return 1;
    }
}
