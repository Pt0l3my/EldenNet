#pragma once
// The game's packed container, DCX (a lead, ER08 §4; DataPiler has opened such files on the owner's PC, WHY§72): a
// header of 76 bytes, the most significant byte first whatever the platform, and one packed run of bytes after it.
//
//   "DCX", 0, a version, the places of the parts below, "DCS", 0, the unpacked and the packed size,
//   "DCP", 0, four letters that name the packing, its settings, "DCA", 0, 8
//
// The reader holds no decompressor of its own: whoever calls it brings an Unpacker (oodle.hpp).
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/limits.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

enum class Packing : std::uint8_t {
  Kraken,   // "KRAK", Oodle's
  Deflate,  // "DFLT", zlib's
  Zstd,     // "ZSTD", Zstandard's
  Other,
};
[[nodiscard]] const char* to_string(Packing packing) noexcept;

struct DcxHeader {
  static constexpr std::size_t kBytes = 0x4c;

  Packing packing = Packing::Other;
  std::uint32_t packed = 0;    // bytes after the header
  std::uint32_t unpacked = 0;

  // The whole file, without whatever is stored after it.
  [[nodiscard]] std::uint64_t file_bytes() const noexcept { return kBytes + std::uint64_t{packed}; }
};

[[nodiscard]] bool looks_packed(std::span<const std::byte> file) noexcept;  // begins as a DCX does

// Malformed for what is not a DCX of this form, or gives more bytes than there are.
[[nodiscard]] proto::Expected<DcxHeader, Fault> read_dcx_header(std::span<const std::byte> file) noexcept;
// The same from a file's first 76 bytes, when the whole of it is `file_bytes` long.
[[nodiscard]] proto::Expected<DcxHeader, Fault> read_dcx_header(std::span<const std::byte> start,
                                                                std::uint64_t file_bytes) noexcept;

// Unpacks one packing or more. Used by one thread at a time.
class Unpacker {
 public:
  virtual ~Unpacker() = default;
  [[nodiscard]] virtual bool takes(Packing packing) const noexcept = 0;
  // Bytes that it may write past the end of what it unpacks, and that the caller has to have ready.
  [[nodiscard]] virtual std::size_t room() const noexcept = 0;
  // Whether `in` unpacked to exactly `size` bytes, at the front of `out`, which holds size + room() bytes.
  [[nodiscard]] virtual bool unpack(Packing packing, std::span<const std::byte> in, std::span<std::byte> out,
                                    std::size_t size) = 0;

 protected:
  Unpacker() = default;
  Unpacker(const Unpacker&) = default;
  Unpacker& operator=(const Unpacker&) = default;
};

// The bytes that were packed. Faults: Malformed, also when they don't unpack to the size the header gives; TooLarge;
// Unsupported, for a packing the Unpacker doesn't take.
[[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> unpack(std::span<const std::byte> file, Unpacker& unpacker,
                                                                    const Limits& limits = {});

}  // namespace en::dk
