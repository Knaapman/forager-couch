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

namespace coop::home {
namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<uint8_t>;
using Stamp=std::pair<fs::file_time_type,uintmax_t>;
using Manifest=std::map<fs::path,Stamp>;
constexpr uintmax_t cap=512ull*1024*1024, single=64ull*1024*1024;

bool Plain(const fs::path& p) {
    auto attr=GetFileAttributesW(p.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
bool Folder(const fs::path& p) {
    std::error_code ec;
    fs::create_directory(p,ec);
    return !ec && Plain(p) && fs::is_directory(p);
}
bool Inventory(const fs::path& world, Manifest& manifest) {
    if(!Plain(world) || !Plain(world/L"Zones")) return false;
    uintmax_t sum=0;
    for(const auto& item:fs::recursive_directory_iterator(world)){
        if(!Plain(item.path())) return false;
        if(!item.is_regular_file() || item.path().extension()!=L".cin") continue;
        const auto n=item.file_size();
        if(n==0 || n>single || (sum+=n)>single || manifest.size()>=1024) return false;
        manifest[item.path()]={item.last_write_time(),n};
    }
    return manifest.count(world/L"Data.cin") && manifest.count(world/L"Zones"/L"Forager.main.cin");
}
bool Read(const fs::path& from, Bytes& bytes) {
    if(!Plain(from)) return false;
    auto n=fs::file_size(from);
    if(!n || n>single) return false;
    bytes.resize(size_t(n));
    std::ifstream in(from,std::ios::binary);
    return in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(n)) && in.peek()==EOF;
}
bool Capture(int slot, const fs::path& profile) {
    if(slot<0 || slot>99 || profile.empty()) return false;
    auto base=profile.parent_path().parent_path();
    if(base.empty() || !Folder(base) || !Folder(profile.parent_path())) return false;
    const auto root=profile.parent_path()/L"Backups";
    if(!Folder(root)) return false;
    auto saveDir=base.parent_path()/L"Forager";
    auto world=saveDir/(L"saveData"+std::to_wstring(slot));
    Manifest files;
    if(!Plain(saveDir) || !Inventory(world,files)) return false;
    uintmax_t used=0;
    for(auto& item:fs::recursive_directory_iterator(root)){
        if(!Plain(item.path())) return false;
        if(item.is_regular_file() && (used+=item.file_size())>=cap) return false;
    }
    // Keep originals and previous snapshots immutable. Refuse large, unstable,
    // incomplete or linked saves. Publish only after a byte-for-byte readback.
    std::map<fs::path,Bytes> batch;
    uintmax_t size=0;
    for(const auto& f:files) {
        auto& b=batch[f.first.lexically_relative(saveDir)];
        if(!Read(f.first,b) || b.size()!=f.second.second || !coop::files::IsCompleteCinder(b.data(),b.size())) return false;
        size+=b.size();
    }
    for(const auto& name:{profile,profile.parent_path()/L"controls.txt"}) {
        if(!fs::exists(name)) continue;
        auto& b=batch[fs::path(L"Profiles")/name.filename()];
        if(!Read(name,b) || b.size()>1024*1024) return false;
        size+=b.size();
    }
    if(size+used>cap || fs::space(root).available<size+single) return false;
    Manifest check;
    if(!Inventory(world,check) || files!=check) return false;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t tag[110]{};
    swprintf_s(tag,L"slot%d-%04u%02u%02u-%02u%02u%02u-%03u",slot,now.wYear,now.wMonth,now.wDay,
        now.wHour,now.wMinute,now.wSecond,now.wMilliseconds);
    auto stage=root/(std::wstring(tag)+L".partial");
    if(!fs::create_directory(stage)) return false;
    Bytes verify;
    for(auto& item:batch) {
        auto to=stage/item.first;
        if(!coop::files::WriteAtomic(to,item.second.data(),item.second.size()) || !Read(to,verify) || verify!=item.second) return false;
    }
    fs::rename(stage,root/tag);
    Log("couch: verified backup slot %d, %u files, %u bytes",slot,unsigned(batch.size()),unsigned(size));
    return true;
}
}
bool Snapshot(int slot,const std::filesystem::path& profile) {
    try { return Capture(slot,profile); }
    catch(...) {return false;}
}
}