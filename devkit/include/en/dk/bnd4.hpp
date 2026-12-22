#pragma once
// The game's binder, BND4 (as the owner's files have it, 0013 §9.2; the form in two files is a lead until `devkit map` has
// run there, O48): several files in one. A header of 64 bytes, one record for each inner file, their names, their bytes.
//
//   header   "BND4", 5 bytes, 1 when numbers are big-endian, 0 when a byte's bits are written the other way round, 0,
//            the count of files, 64, 8 letters of version, a record's length, where the bytes begin,
//            1 when names have 16-bit letters, the form, which says what a record holds
//   record   flags, -1, the stored size; then, as the form says, the file's own size, where it lies (4 or 8 bytes),
//            its number, where its name lies
//
// A binder of thousands of files comes in two: BHF4 holds the header, the records and the names, and BDF4 beside it the
// bytes, where the records' places count from its start.
//
// A Binder holds no copy of the binder's bytes: they must outlive it.
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/limits.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct BinderReader;

class Binder {
 public:
  struct File {
    std::int32_t id = -1;            // -1 when the form has no numbers
    std::span<const std::byte> bytes;  // as they are stored; packed as a DCX when `packed`; none of a binder in two
    std::uint64_t at = 0, stored = 0;  // where they lie, in the second file of a binder in two, and how many
    std::uint64_t own_size = 0;      // 0 when the form doesn't give it
    bool packed = false;
    std::uint32_t name_at = 0;       // 0 when the form has no names
  };

  [[nodiscard]] std::span<const File> files() const noexcept { return files_; }
  // The name as UTF-8, with '\\' between folders as the game writes it; empty for a file without one. A letter that is
  // no text becomes U+FFFD, and so does one past ASCII in a binder with 8-bit names, whose code page isn't known.
  [[nodiscard]] std::string name(const File& file) const;

 private:
  friend struct BinderReader;

  std::span<const std::byte> all_;
  std::vector<File> files_;
  std::uint32_t max_name_ = 0;
  bool wide_ = false;
  bool big_ = false;
};

[[nodiscard]] bool looks_like_binder(std::span<const std::byte> file) noexcept;  // begins as a BND4 does

// Faults: Malformed; Unsupported, for a form this reader doesn't know; TooLarge.
[[nodiscard]] proto::Expected<Binder, Fault> open_binder(std::span<const std::byte> binder, const Limits& limits = {});

// A binder in two files. `second_bytes` is the size of the second, which is not needed here: its own start is checked
// with looks_like_second. The same faults.
[[nodiscard]] bool looks_like_first(std::span<const std::byte> file) noexcept;   // begins as a BHF4 does
[[nodiscard]] bool looks_like_second(std::span<const std::byte> file) noexcept;  // begins as a BDF4 does
[[nodiscard]] proto::Expected<Binder, Fault> open_split_binder(std::span<const std::byte> first,
                                                               std::uint64_t second_bytes, const Limits& limits = {});

}  // namespace en::dk
