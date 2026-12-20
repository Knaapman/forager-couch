#include "couch_backup.h"
#include "log.h"
#include "files.h"
#include <windows.h>
#include <fstream>
#include <vector>
#include <map>
#include <string>
#include <array>
#include <cstdio>
#include <cstring>

namespace coop::home {
namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<uint8_t>;
using Stamp=std::pair<fs::file_time_type,uintmax_t>;
using Manifest=std::map<fs::path,Stamp>;
constexpr uintmax_t cap=512ull*1024*1024;
constexpr uintmax_t sideLimit=1024ull*1024;

bool Plain(const fs::path& p) {
    auto attr=GetFileAttributesW(p.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
bool Folder(const fs::path& p) {
    std::error_code ec;
    fs::create_directory(p,ec);
    return !ec && Plain(p) && fs::is_directory(p);
}
bool Inventory(const fs::path& world, Manifest& manifest, uintmax_t& sum) {
    if(!Plain(world) || !Plain(world/L"Zones")) return false;
    sum=0;
    for(const auto& item:fs::recursive_directory_iterator(world)){
        if(!Plain(item.path())) return false;
        if(!item.is_regular_file() || item.path().extension()!=L".cin") continue;
        const auto n=item.file_size();
        if(n>worldLimit-sum) { sum=worldLimit+1; return false; }
        sum+=n;
        if(n==0 || manifest.size()>=1024) return false;
        manifest[item.path()]={item.last_write_time(),n};
    }
    return manifest.count(world/L"Data.cin") && manifest.count(world/L"Zones"/L"Forager.main.cin");
}
bool Read(const fs::path& from, Bytes& bytes,uintmax_t limit) {
    if(!Plain(from)) return false;
    auto n=fs::file_size(from);
    if(!n || n>limit) return false;
    bytes.resize(size_t(n));
    std::ifstream in(from,std::ios::binary);
    return in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(n)) && in.peek()==EOF;
}
bool Verified(const fs::path& file,const Bytes& expected){
    if(!Plain(file) || fs::file_size(file)!=expected.size()) return false;
    std::ifstream in(file,std::ios::binary);
    // Keep only one copy of the snapshot in the 32-bit process.
    std::array<char,16384> part;
    for(size_t offset=0;offset<expected.size();){
        const auto left=expected.size()-offset;
        const auto n=left<part.size()?left:part.size();
        if(!in.read(part.data(),std::streamsize(n)) || std::memcmp(part.data(),expected.data()+offset,n)) return false;
        offset+=n;
    }
    return in.peek()==EOF && !in.bad();
}
using Result=BackupResult;
Result Capture(int slot, const fs::path& profile,uint64_t expectedStamp,const std::string& expectedRecord) {
    if(slot<0 || slot>99 || profile.empty() || !expectedStamp || expectedRecord.size()>sideLimit)
        return Result::Unavailable;
    auto base=profile.parent_path().parent_path();
    if(base.empty()) return Result::Unavailable;
    auto saveDir=base.parent_path()/L"Forager";
    auto world=saveDir/(L"saveData"+std::to_wstring(slot));
    Manifest files;
    uintmax_t size=0;
    if(!Plain(saveDir) || !Inventory(world,files,size))
        return size>worldLimit ? Result::Oversize : Result::Unavailable;
    const auto root=profile.parent_path()/L"Backups";
    if(!Folder(base) || !Folder(profile.parent_path()) || !Folder(root)) return Result::Unavailable;
    uintmax_t used=0;
    for(auto& item:fs::recursive_directory_iterator(root)){
        if(!Plain(item.path())) return Result::Unavailable;
        if(item.is_regular_file()) {
            const auto n=item.file_size();
            if(n>=cap-used) return Result::Budget;
            used+=n;
        }
    }
    // Keep originals and previous snapshots immutable. Refuse large, unstable,
    // incomplete or linked saves. Publish only after a byte-for-byte readback.
    std::map<fs::path,Bytes> batch;
    // Reject a missing, replaced or unexpectedly created P2 file. A new
    // world can legitimately have no partner record before its first join.
    const bool paired=!expectedRecord.empty();
    if(fs::exists(profile)!=paired) return Result::Changed;
    for(const auto& name:{profile,profile.parent_path()/L"controls.txt"}) {
        const bool partner=name==profile;
        if(partner ? !paired : !fs::exists(name)) continue;
        auto& b=batch[fs::path(L"Profiles")/name.filename()];
        if(!Read(name,b,sideLimit)) return Result::Unavailable;
        if(partner && (b.size()!=expectedRecord.size() || std::memcmp(b.data(),expectedRecord.data(),b.size())))
            return Result::Changed;
        size+=b.size();
    }
    if(size+used>cap) return Result::Budget;
    if(fs::space(root).available<size+worldLimit) return Result::Space;
    const auto data=world/L"Data.cin";
    for(const auto& f:files) {
        auto& b=batch[f.first.lexically_relative(saveDir)];
        if(!Read(f.first,b,f.second.second) || b.size()!=f.second.second ||
           !coop::files::IsCompleteCinder(b.data(),b.size())) return Result::Unavailable;
        if(f.first==data){
            WorldDigest digest;
            digest.Add(b.data(),b.size());
            if(digest.Finish()!=expectedStamp) return Result::Changed;
        }
    }
    Manifest check;
    uintmax_t checked=0;
    if(!Inventory(world,check,checked) || files!=check || fs::exists(profile)!=paired)
        return Result::Changed;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t tag[110]{};
    swprintf_s(tag,L"slot%d-%04u%02u%02u-%02u%02u%02u-%03u",slot,now.wYear,now.wMonth,now.wDay,
        now.wHour,now.wMinute,now.wSecond,now.wMilliseconds);
    auto stage=root/(std::wstring(tag)+L".partial");
    if(!fs::create_directory(stage)) return Result::Unavailable;
    for(auto& item:batch) {
        auto to=stage/item.first;
        if(!coop::files::WriteAtomic(to,item.second.data(),item.second.size()) || !Verified(to,item.second))
            return Result::Unavailable;
    }
    fs::rename(stage,root/tag);
    Log("couch: verified backup slot %d, %u files, %u bytes",slot,unsigned(batch.size()),unsigned(size));
    return Result::Saved;
}
}
BackupResult Snapshot(int slot,const std::filesystem::path& profile,
                      uint64_t expectedStamp,const std::string& expectedRecord) {
    try { return Capture(slot,profile,expectedStamp,expectedRecord); }
    catch(...) {return BackupResult::Unavailable;}
}
}
