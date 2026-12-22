#include "en/dk/dcx.hpp"

#include <algorithm>
#include <string_view>

namespace en::dk {
namespace {

using Bytes = std::span<const std::byte>;

// Big-endian, wherever the file comes from. The caller has checked that the four bytes are there.
constexpr std::uint32_t u32(Bytes file, std::size_t at) noexcept {
  std::uint32_t v = 0;
  for (std::size_t i = 0; i < 4; ++i) v = (v << 8) | std::to_integer<std::uint32_t>(file[at + i]);
  return v;
}

constexpr std::uint32_t letters(std::string_view four) noexcept {
  std::uint32_t v = 0;
  for (std::size_t i = 0; i < 4; ++i) v = (v << 8) | static_cast<unsigned char>(i < four.size() ? four[i] : '\0');
  return v;
}

struct Fixed {
  std::size_t at;
  std::uint32_t value;
};

// What every header of this form holds at the same places.
constexpr Fixed kFixed[] = {
    {0x00, letters("DCX")}, {0x08, 0x18}, {0x0c, 0x24},           {0x18, letters("DCS")},
    {0x24, letters("DCP")}, {0x2c, 0x20}, {0x44, letters("DCA")}, {0x48, 8},
};

}  // namespace

const char* to_string(Packing packing) noexcept {
  switch (packing) {
    case Packing::Kraken: return "kraken";
    case Packing::Deflate: return "deflate";
    case Packing::Zstd: return "zstd";
    case Packing::Other: break;
  }
  return "other";
}

bool looks_packed(Bytes file) noexcept { return file.size() >= 4 && u32(file, 0) == letters("DCX"); }

proto::Expected<DcxHeader, Fault> read_dcx_header(Bytes file) noexcept { return read_dcx_header(file, file.size()); }

proto::Expected<DcxHeader, Fault> read_dcx_header(Bytes file, std::uint64_t file_bytes) noexcept {
  if (file.size() < DcxHeader::kBytes) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, file.size(), DcxHeader::kBytes}};
  }
  for (const Fixed& f : kFixed) {
    if (const std::uint32_t v = u32(file, f.at); v != f.value) {
      return proto::Unexpected{Fault{FaultKind::Malformed, f.at, v, f.value}};
    }
  }
  if (const std::uint32_t version = u32(file, 0x04); version != 0x10000 && version != 0x11000) {
    return proto::Unexpected{Fault{FaultKind::Unsupported, 0x04, version, 0x11000}};
  }
  DcxHeader h;
  h.unpacked = u32(file, 0x1c);
  h.packed = u32(file, 0x20);
  switch (u32(file, 0x28)) {
    case letters("KRAK"): h.packing = Packing::Kraken; break;
    case letters("DFLT"): h.packing = Packing::Deflate; break;
    case letters("ZSTD"): h.packing = Packing::Zstd; break;
    default: break;
  }
  if (h.file_bytes() > file_bytes) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0x20, h.packed, file_bytes}};
  }
  return h;
}

proto::Expected<std::vector<std::byte>, Fault> unpack(Bytes file, Unpacker& unpacker, const Limits& limits) {
  const auto header = read_dcx_header(file);
  if (!header) return proto::Unexpected{header.error()};
  if (header->unpacked > limits.max_unpacked) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0x1c, header->unpacked, limits.max_unpacked}};
  }
  if (!unpacker.takes(header->packing)) {
    return proto::Unexpected{Fault{FaultKind::Unsupported, 0x28, u32(file, 0x28), 0}};
  }
  std::vector<std::byte> out(header->unpacked + unpacker.room());
  if (!unpacker.unpack(header->packing, file.subspan(DcxHeader::kBytes, header->packed), out, header->unpacked)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, DcxHeader::kBytes, header->packed, header->unpacked}};
  }
  out.resize(header->unpacked);
  return out;
}

}  // namespace en::dk
