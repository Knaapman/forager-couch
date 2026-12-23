#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
namespace coop::home {
constexpr uint32_t worldLimit=64u*1024*1024;
// This FNV-1a change detector must match the existing partner records.
struct WorldDigest {
    uint64_t value=14695981039346656037ull;
    void Add(const uint8_t* bytes,size_t length){
        for(size_t i=0;i<length;++i) { value^=bytes[i]; value*=1099511628211ull; }
    }
    uint64_t Finish() const { return value ? value : 1; }
};
enum class BackupResult { Saved, Unavailable, Changed, Budget, Space, Oversize };
// The caller passes the exact validated partner revision and the world
// stamp it contains. An empty revision requires a missing partner file.
BackupResult Snapshot(int slot,const std::filesystem::path& profile,
                      uint64_t expectedStamp,const std::string& expectedRecord);
}
