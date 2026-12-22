#pragma once
// The key check (proposal 0013 §9.1): can the keys of the game's archives be found in its executable by a description
// of our own? It runs the quick searches (keys.hpp), then the trial (trial.hpp) for whatever they leave closed, and
// proves each key by opening an index whole. What it answers holds numbers and fixed words only: no key, no digest of
// one, no place where one lies, no name and no path.
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "en/dk/index.hpp"
#include "en/dk/keys.hpp"
#include "en/dk/trial.hpp"
#include "en/gal/pe.hpp"
#include "en/gal/report.hpp"

namespace en::dk::cmd {

struct ArchiveInput {
  std::span<const std::byte> index;  // the .bhd's bytes
  std::uint64_t data_bytes = 0;      // the .bdt's size
  unsigned depth = 0;                // 0 beside the executable, 1 one folder down
};

struct KeyCheckOptions {
  unsigned threads = 1;
  std::chrono::milliseconds trial_limit{240'000};  // 0: no trial
};

enum class OpenedBy : std::uint8_t { None, Plain, Text, Binary, Trial };  // Plain: the index was never encrypted
enum class TrialRun : std::uint8_t { No, Cut, Whole };                   // on this archive's index, over the whole file
enum class SectionKind : std::uint8_t { Headers, Code, ReadOnly, Writable, Outside };

struct ArchiveCheck {
  unsigned depth = 0;
  std::uint64_t index_bytes = 0;
  std::uint64_t data_bytes = 0;
  bool whole_blocks = false;       // its size is a whole number of 256-byte blocks
  OpenedBy by = OpenedBy::None;
  Exponent exponent = Exponent::Other;
  std::uint32_t key_bits = 0;
  std::uint64_t blocks_opened = 0;  // by the key that opens it, or by the one that came furthest
  TrialRun trial = TrialRun::No;
  // How a key the trial found lies in the file, for the quick search that would replace the trial.
  NumberOrder order = NumberOrder::Big;
  std::uint32_t align = 0;  // its place modulo 16
  SectionKind section = SectionKind::Outside;
  IndexFacts index;

  [[nodiscard]] bool opened() const noexcept { return by != OpenedBy::None; }
};

struct KeyCheck {
  std::uint64_t file_bytes = 0;
  bool has_version = false;
  std::array<std::uint16_t, 4> file_version{};
  std::uint32_t sections = 0;
  KeyCounts quick;
  std::uint64_t quick_kept = 0;
  std::uint64_t quick_millis = 0;
  bool trial_ran = false;
  bool trial_cut = false;
  std::uint32_t trial_threads = 0;
  std::uint64_t trial_millis = 0;
  std::uint32_t trial_permille = 0;  // of the file, in the last pass over it
  TrialCounts trial;
  std::uint32_t trial_keys = 0;      // different places at which it found a key that opens an index whole
  bool close_together = false;       // all of them within 64 KiB
  bool evenly_spaced = false;        // three or more, at equal distances
  std::vector<ArchiveCheck> archives;

  [[nodiscard]] std::size_t opened() const noexcept;
  // Every archive opened, and what each index says agrees with itself and with its .bdt.
  [[nodiscard]] bool complete() const noexcept;
};

[[nodiscard]] KeyCheck check_keys(std::span<const std::byte> exe, const gal::ImageInfo& image,
                                  std::span<const ArchiveInput> archives, const KeyCheckOptions& options);

[[nodiscard]] proto::Expected<std::string, gal::report::Problem> write_report(const KeyCheck& check);

}  // namespace en::dk::cmd
