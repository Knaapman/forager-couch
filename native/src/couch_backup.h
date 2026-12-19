#pragma once
#include <filesystem>
namespace coop::home {
bool Snapshot(int slot,const std::filesystem::path& profile);
}