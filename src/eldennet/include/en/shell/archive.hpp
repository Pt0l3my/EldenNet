#pragma once
// A `.7z` of a few files, for System › Logs' Pack all logs (O258): our own writer, portable and tested on Linux. The
// files are packed one after another into one LZMA stream, so that what the logs repeat from one to the next costs next
// to nothing, and the container's header, which knows every size, comes last. Written from the format's public
// description (LZMA's specification and 7zFormat.txt, both in the public domain); no library.
//
// - **It streams.** A file is read in pieces and packed as it comes, whatever its length says it is: a log that grows
//   while it is read is packed as far as it was read. What it holds itself is about 25 MB, for the time it runs.
// - **It packs plainly**: hash chains and one symbol's look ahead, about what 7-Zip's Fast makes of a log, on one
//   thread.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace en::shell {

// One LZMA stream (lc 3, lp 0, pb 0; no end marker), its bytes handed to `out` as they come.
class LzmaEncoder {
 public:
  using Out = std::function<bool(std::span<const std::uint8_t>)>;  // false: nothing more can be written
  explicit LzmaEncoder(Out out);
  ~LzmaEncoder();
  LzmaEncoder(const LzmaEncoder&) = delete;
  LzmaEncoder& operator=(const LzmaEncoder&) = delete;

  // At most kLzmaMost bytes in all. False once `out` has said so, or past the most.
  [[nodiscard]] bool write(std::span<const std::uint8_t> bytes);
  [[nodiscard]] bool finish();
  [[nodiscard]] std::uint64_t packed() const noexcept;  // the bytes handed to `out`
  // The five bytes a decoder needs first: the properties and the dictionary's size.
  [[nodiscard]] static std::array<std::uint8_t, 5> properties() noexcept;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
inline constexpr std::uint64_t kLzmaMost = 1u << 30;

struct ArchiveFile {
  std::string name;               // UTF-8, `/` between folders
  std::uint64_t written = 0;      // when it was last written, as Windows counts it (100 ns since 1601); 0: not said
  // The next bytes of the file into the span, and how many: 0 at its end, nothing when it can't be read (the file then
  // stands in the archive as far as it was read).
  std::function<std::optional<std::size_t>(std::span<std::uint8_t>)> read;
};

struct ArchiveMade {
  std::uint64_t bytes = 0;     // the archive's
  std::uint64_t unpacked = 0;  // the files' together
};

// Writes the archive through `put`, which writes bytes at a place counted from the archive's start (the first 32 come
// last). Nothing: `put` failed, or `stop` said to.
[[nodiscard]] std::optional<ArchiveMade> write_7z(
    std::span<const ArchiveFile> files,
    const std::function<bool(std::uint64_t at, std::span<const std::uint8_t>)>& put,
    const std::function<bool()>& stop = {});

}  // namespace en::shell
