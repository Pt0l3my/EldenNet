#pragma once
// The most the reader takes on at once (proposal 0013 §6). A caller may set each lower.
#include <cstdint>

#include "en/dk/index.hpp"

namespace en::dk {

inline constexpr std::uint64_t kMaxExeBytes = 1ull << 30;  // of the game's executable, which a caller may read whole

struct Limits {
  IndexLimits index;
  std::uint32_t max_bucket = 1024;             // entries of one bucket; the game's hold about seven
  std::uint64_t max_stored = 512ull << 20;     // bytes of one file as it is stored
  std::uint64_t max_unpacked = 1ull << 30;     // bytes of one file unpacked
  std::uint32_t max_binder_files = 50'000;
  std::uint32_t max_name = 1024;               // letters of an inner file's name
};

}  // namespace en::dk
