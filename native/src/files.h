// Writing files that must not be left half-written (saves, a guest's character): the data goes to a temporary file
// next to the target, which then replaces it in one step.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace coop::files {

// Validate the full Cinder table against the declared extent. A streaming
// caller only needs to hold its prefix, not every payload byte, in memory.
bool IsCompleteCinderHeader(const uint8_t* data, size_t available, size_t size);
bool IsCompleteCinder(const uint8_t* data, size_t size);

// Creates the parent folders, writes `data` and replaces `path` with it. False (and `path` untouched) on failure.
bool WriteAtomic(const std::filesystem::path& path, const uint8_t* data, size_t size);

}  // namespace coop::files
