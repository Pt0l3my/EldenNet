#pragma once
// The lengths in an archive's index (index.hpp says what the parts are), shared by the survey and the look-up.
#include <array>
#include <cstdint>

namespace en::dk::format {

inline constexpr std::array<char, 4> kIndexMagic = {'B', 'H', 'D', '5'};
inline constexpr std::uint64_t kHeaderBytes = 0x1c;  // up to the salt
inline constexpr std::uint64_t kBucketBytes = 8;
inline constexpr std::uint64_t kEntryBytes = 40;
inline constexpr std::uint64_t kDigestBytes = 32;
inline constexpr std::uint64_t kKeyBytes = 16;
inline constexpr std::uint64_t kRangeBytes = 16;
inline constexpr std::uint64_t kNone = ~std::uint64_t{0};  // -1, a range's end that says "none"

}  // namespace en::dk::format
