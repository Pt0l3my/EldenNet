#pragma once
// The match (proposal 0013 §9.2): does the reader give the same bytes as a copy of the game's files that another tool
// unpacked on the same PC? Every file of that copy is looked up by its place in the folder, so no path of the game is
// carried; then an even sample is read from the archives and compared. On the way it settles what the key check could
// not: the path's hash, the files' encryption, what the digests cover, where a file's own size comes from, and which
// packings are met. What it answers holds numbers and fixed words only.
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "en/dk/archive.hpp"
#include "en/dk/dcx.hpp"
#include "en/dk/install.hpp"
#include "en/gal/pe.hpp"
#include "en/gal/report.hpp"

namespace en::dk::cmd {

using Millis = std::chrono::milliseconds;

// The files of the unpacked copy, by their places in the folder.
struct UnpackedFile {
  std::string path;         // with '/' between folders and one in front
  std::uint64_t bytes = 0;
};
struct Unpacked {
  std::filesystem::path root;
  std::vector<UnpackedFile> files;
  std::uint64_t unsupported = 0;  // names with anything but printable ASCII: none of the game's
  bool cut = false;               // past the limit of files or of time
};
[[nodiscard]] Unpacked walk(const std::filesystem::path& root, Millis limit, std::size_t max_files = 1'000'000);

struct FaultCounts {
  std::array<std::uint64_t, 10> of{};  // by FaultKind
  void add(FaultKind kind) noexcept { ++of[static_cast<std::size_t>(kind)]; }
  void add(const FaultCounts& other) noexcept {
    for (std::size_t i = 0; i < of.size(); ++i) of[i] += other.of[i];
  }
  [[nodiscard]] std::uint64_t all() const noexcept;
};

// Every file looked up, in every archive.
struct LookUps {
  std::uint64_t asked = 0;
  std::uint64_t found = 0;
  std::uint64_t missing = 0;      // in no archive, and none refused
  std::uint64_t in_more = 0;      // in more than one archive
  FaultCounts refused;
  // The copy's size against the entry's, of the files that were found.
  std::uint64_t as_own = 0;       // the entry's own size
  std::uint64_t as_stored = 0;    // what is stored, where the entry gives another size of its own or none
  std::uint64_t shorter = 0;      // less than is stored, by under 16 bytes, where the entry gives no size
  std::uint64_t other_size = 0;
  std::uint64_t own_over = 0;     // the entry's own size is more than it stores
  std::vector<std::uint64_t> by_archive;
  std::uint64_t millis = 0;
  bool cut = false;
};

// Where a file's own size comes from, by the first bytes of as many files as the time allows.
struct SizeCounts {
  std::uint64_t looked = 0;
  std::uint64_t from_index = 0;
  std::uint64_t from_packed = 0;
  std::uint64_t nowhere = 0;
  std::array<std::uint64_t, 4> packings{};  // by Packing, whatever gives the size
  std::uint64_t odd_header = 0;             // begins as a packed file does and is none the reader knows
  std::uint64_t binders = 0;                // not packed, and begins as a binder does
  FaultCounts refused;
  std::uint64_t millis = 0;
  bool cut = false;
};

// What an entry's digest may cover: the bytes as they are stored or decrypted, with the index's salt before them, after
// them or not at all.
inline constexpr std::size_t kDigestWays = 6;
struct DigestWay {
  bool decrypted = false;
  enum class Salt : std::uint8_t { None, Before, After } salt = Salt::None;
};
[[nodiscard]] constexpr DigestWay digest_way(std::size_t i) noexcept {
  return DigestWay{i >= 3, static_cast<DigestWay::Salt>(i % 3)};
}

// An even sample read whole and held against the copy.
struct Compared {
  std::uint64_t files = 0;
  std::uint64_t encrypted = 0;    // of them
  std::uint64_t bytes = 0;        // read from the archives
  std::uint64_t same = 0;         // the copy is the reader's bytes
  std::uint64_t same_filled = 0;  // the copy also holds the filling after them
  std::uint64_t other_size = 0;   // as many bytes as both have are the same
  std::uint64_t other_bytes = 0;  // the same size, other bytes
  std::uint64_t other_both = 0;
  std::uint64_t unreadable = 0;   // the copy's file couldn't be read
  std::uint64_t too_large = 0;    // left out
  FaultCounts refused;
  std::array<std::uint64_t, kDigestWays> digest_tried{};
  std::array<std::uint64_t, kDigestWays> digest_held{};
  std::uint64_t read_micros = 0;  // reading and decrypting, all threads together
  std::uint64_t unpacked = 0;     // Kraken files the player's Oodle opened to the size the header gives
  std::uint64_t not_unpacked = 0;
  std::uint64_t packed_bytes = 0;
  std::uint64_t unpacked_bytes = 0;
  std::uint64_t unpack_micros = 0;
  std::uint64_t binders = 0;      // opened, packed or not
  std::uint64_t binder_files = 0;
  FaultCounts binder_refused;
  std::uint64_t millis = 0;

  [[nodiscard]] bool clean() const noexcept;  // something was compared, and nothing differed or was refused
};

struct MatchOptions {
  unsigned threads = 1;
  std::uint64_t seed = 1;                         // of the sample's order
  Millis look_up{120'000};
  Millis sizes{60'000};
  Millis compare{120'000};
  std::uint64_t max_file = 256ull << 20;          // stored or unpacked; a larger file is left out of the comparison
};

// How the folder that was chosen relates to the game's own paths: folders to leave out at the front of a file's place,
// or, below 0, folders above the chosen one to put before it. Chosen so that the most of a few hundred files are found.
struct Shift {
  int folders = 0;
  std::uint32_t tried = 0;
  std::uint32_t found = 0;
};
[[nodiscard]] Shift find_shift(const Install& game, const Unpacked& copy);

// A file of the copy that an archive holds.
struct Known {
  std::uint32_t file = 0;     // its place in Unpacked::files
  std::uint32_t archive = 0;
  std::uint64_t hash = 0;
};
[[nodiscard]] LookUps look_up_all(const Install& game, const Unpacked& copy, const Shift& shift,
                                  const MatchOptions& options, std::vector<Known>& known);
[[nodiscard]] SizeCounts look_at_sizes(const Install& game, std::span<const Known> known, const MatchOptions& options);
// `oodle` may be none: packed files are then only compared as they are.
[[nodiscard]] Compared compare(const Install& game, const Unpacked& copy, std::span<const Known> known, Unpacker* oodle,
                               const MatchOptions& options);

struct MatchPart {
  bool ran = false;
  bool game_running = false;
  Compared compared;
};

struct Match {
  std::uint64_t file_bytes = 0;  // the executable's
  bool has_version = false;
  std::array<std::uint16_t, 4> file_version{};
  std::vector<std::optional<Fault>> archives;  // why each can't be used, if so
  std::uint64_t open_millis = 0;
  std::uint64_t copy_files = 0;
  std::uint64_t copy_unsupported = 0;
  bool copy_cut = false;
  Shift shift;
  std::optional<Fault> oodle;  // why the player's library can't be used, if so
  unsigned threads = 0;
  LookUps look_ups;
  SizeCounts sizes;
  MatchPart closed;   // with the game closed
  MatchPart running;  // and again while it runs

  // Every archive is open, every look-up was answered, and both parts were clean.
  [[nodiscard]] bool complete() const noexcept;
};

[[nodiscard]] proto::Expected<std::string, gal::report::Problem> write_report(const Match& match);

}  // namespace en::dk::cmd
