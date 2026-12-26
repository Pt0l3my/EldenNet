#pragma once
// A zip file read, our own (O274; proposal 0021 §4): the download of EldenNet that a player drops on the launcher's
// Updates page. Only what our own packer writes is taken: files stored or deflated, plain names, no password, no zip64,
// no links, one disk. Whatever else a file claims is a reason to refuse it whole, before a byte of it is written. The
// inflating is written from RFC 1951, the zip's form from PKWARE's APPNOTE.TXT.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::launcher::zip {

struct Entry {
  std::string name;     // with '/'; a folder's ends with one
  bool folder = false;
  bool deflated = false;
  std::uint32_t crc = 0;
  std::uint64_t packed = 0;
  std::uint64_t size = 0;
  std::uint64_t at = 0;  // its own header, from the file's start
};

enum class Fault : std::uint8_t {
  None,
  Unreadable,  // the file can't be opened or read
  NotZip,      // no zip file's end in it: another file, or one cut short
  Damaged,     // its parts contradict each other, or a sum is wrong
  Other,       // a zip of a kind that isn't read here: a password, zip64, another packing, a link
  Names,       // a name that leads out of its folder, that Windows keeps for itself, or that comes twice
  TooMuch,     // more files or more bytes than allowed
  Refused,     // whoever took the bytes said no: the disk is full, for one
};
[[nodiscard]] const char* to_string(Fault f) noexcept;  // "none", "unreadable", …

struct Limits {
  std::size_t files = 4096;
  std::uint64_t bytes = 512ull << 20;  // unpacked, all together
};

struct Listing {
  Fault fault = Fault::None;
  std::vector<Entry> entries;  // empty with a fault
};
// The files in it, each name and size checked; nothing is unpacked yet.
[[nodiscard]] Listing list(const std::filesystem::path& file, const Limits& limits = {});

// One file's bytes, handed on piece by piece; its length and CRC-32 are checked at the end. `take` answers false to stop.
using Take = std::function<bool(std::span<const std::uint8_t>)>;
[[nodiscard]] Fault unpack(const std::filesystem::path& file, const Entry& e, const Take& take);

// A name that stays below the folder it is unpacked into and that Windows lets a file have: parts of printable ASCII
// joined by '/', none empty, "." or "..", none that ends with a dot or a space, no device's name (CON, NUL, COM1, …).
[[nodiscard]] bool plain_name(std::string_view name);

// RFC 1951. `more` fills what it is given and answers how much, 0 at the end; no more than `most` bytes are handed on.
using More = std::function<std::size_t(std::span<std::uint8_t>)>;
[[nodiscard]] Fault inflate(const More& more, const Take& take, std::uint64_t most);

}  // namespace en::launcher::zip
