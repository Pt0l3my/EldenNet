#include "en/dk/bnd4.hpp"

#include <algorithm>
#include <optional>

#include "little.hpp"

namespace en::dk {
namespace {

using Bytes = std::span<const std::byte>;

constexpr std::size_t kHeaderBytes = 0x40;

// The form's bits.
constexpr unsigned kHasId = 0x02;
constexpr unsigned kHasName = 0x0c;  // either of two
constexpr unsigned kLongPlace = 0x10;
constexpr unsigned kHasOwnSize = 0x20;

std::uint64_t number(Bytes b, std::size_t at, unsigned length, bool big) noexcept {
  std::uint64_t v = 0;
  for (unsigned i = 0; i < length; ++i) {
    v = (v << 8) | std::to_integer<std::uint64_t>(b[big ? at + i : at + length - 1 - i]);
  }
  return v;
}

unsigned reversed(unsigned byte) noexcept {
  unsigned r = 0;
  for (unsigned i = 0; i < 8; ++i) r |= ((byte >> i) & 1) << (7 - i);
  return r;
}

}  // namespace

bool looks_like_binder(Bytes file) noexcept { return little::begins(file, "BND4"); }
bool looks_like_first(Bytes file) noexcept { return little::begins(file, "BHF4"); }
bool looks_like_second(Bytes file) noexcept { return little::begins(file, "BDF4"); }

struct BinderReader {
  static proto::Expected<Binder, Fault> read(Bytes b, std::optional<std::uint64_t> second, const Limits& limits);
};

proto::Expected<Binder, Fault> open_binder(Bytes b, const Limits& limits) {
  if (b.size() < kHeaderBytes || !looks_like_binder(b)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeaderBytes}};
  }
  return BinderReader::read(b, std::nullopt, limits);
}

proto::Expected<Binder, Fault> open_split_binder(Bytes b, std::uint64_t second_bytes, const Limits& limits) {
  if (b.size() < kHeaderBytes || !looks_like_first(b)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeaderBytes}};
  }
  return BinderReader::read(b, second_bytes, limits);
}

proto::Expected<Binder, Fault> BinderReader::read(Bytes b, std::optional<std::uint64_t> second, const Limits& limits) {
  const auto byte = [&](std::size_t at) { return std::to_integer<unsigned>(b[at]); };
  for (const std::size_t at : {std::size_t{0x09}, std::size_t{0x0a}, std::size_t{0x30}}) {
    if (byte(at) > 1) return proto::Unexpected{Fault{FaultKind::Unsupported, at, byte(at), 1}};
  }
  Binder out;
  out.all_ = b;
  out.max_name_ = limits.max_name;
  out.big_ = byte(0x09) == 1;
  out.wide_ = byte(0x30) == 1;
  const bool as_written = byte(0x0a) == 0;  // else the bits of the form and of the flags are the other way round
  const std::uint64_t count = number(b, 0x0c, 4, out.big_);
  const std::uint64_t header = number(b, 0x10, 8, out.big_);
  const std::uint64_t record = number(b, 0x20, 8, out.big_);
  unsigned form = byte(0x31);
  // A form with its lowest bit set and its highest clear is written as it is, whatever the header says of the flags.
  if (!as_written && ((form & 0x01) == 0 || (form & 0x80) != 0)) form = reversed(form);
  const bool id_last = form == 0x04;  // names and nothing else: the number then comes after the name
  const std::uint64_t length = 0x10 + ((form & kLongPlace) != 0 ? 8u : 4u) + ((form & kHasOwnSize) != 0 ? 8u : 0u) +
                               ((form & kHasId) != 0 ? 4u : 0u) + ((form & kHasName) != 0 ? 4u : 0u) +
                               (id_last ? 8u : 0u);
  if (header != kHeaderBytes) return proto::Unexpected{Fault{FaultKind::Unsupported, 0x10, header, kHeaderBytes}};
  if (record != length) return proto::Unexpected{Fault{FaultKind::Unsupported, 0x20, record, length}};
  if (count > limits.max_binder_files) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0x0c, count, limits.max_binder_files}};
  }
  if (count * length > b.size() - kHeaderBytes) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0x0c, count, (b.size() - kHeaderBytes) / length}};
  }
  out.files_.reserve(static_cast<std::size_t>(count));
  for (std::size_t i = 0; i < count; ++i) {
    std::size_t at = kHeaderBytes + i * static_cast<std::size_t>(length);
    const std::size_t begin = at;
    const auto take = [&](unsigned n) {
      const std::uint64_t v = number(b, at, n, out.big_);
      at += n;
      return v;
    };
    Binder::File f;
    const auto flags = static_cast<unsigned>(take(1));
    f.packed = ((as_written ? flags : reversed(flags)) & 1) != 0;
    at += 3;
    if (const std::uint64_t none = take(4); none != 0xffffffffu) {
      return proto::Unexpected{Fault{FaultKind::Unsupported, begin + 4, none, 0xffffffffu}};
    }
    const std::uint64_t stored = take(8);
    if ((form & kHasOwnSize) != 0) f.own_size = take(8);
    const std::uint64_t place = take((form & kLongPlace) != 0 ? 8 : 4);
    if ((form & kHasId) != 0) f.id = static_cast<std::int32_t>(static_cast<std::uint32_t>(take(4)));
    if ((form & kHasName) != 0) {
      const std::uint64_t name = take(4);
      if (name < kHeaderBytes || name >= b.size()) {
        return proto::Unexpected{Fault{FaultKind::Malformed, at - 4, name, b.size()}};
      }
      f.name_at = static_cast<std::uint32_t>(name);
    }
    if (id_last) f.id = static_cast<std::int32_t>(static_cast<std::uint32_t>(take(4)));
    const std::uint64_t all = second.value_or(b.size());
    if (place > all || stored > all - place) {
      return proto::Unexpected{Fault{FaultKind::Malformed, begin + 8, place, all}};
    }
    f.at = place;
    f.stored = stored;
    if (!second) f.bytes = b.subspan(static_cast<std::size_t>(place), static_cast<std::size_t>(stored));
    out.files_.push_back(f);
  }
  return out;
}

std::string Binder::name(const File& file) const {
  std::string out;
  if (file.name_at == 0 || file.name_at >= all_.size()) return out;
  const Bytes from = all_.subspan(file.name_at);
  const unsigned each = wide_ ? 2 : 1;
  const std::size_t most = std::min<std::size_t>(max_name_, from.size() / each);
  const auto letter = [&](std::size_t i) {
    return static_cast<std::uint32_t>(number(from, i * each, each, big_));
  };
  if (wide_) return utf8_of(most, letter);
  for (std::size_t i = 0; i < most; ++i) {
    const std::uint32_t c = letter(i);
    if (c == 0) break;
    append_utf8(out, c < 0x80 ? c : kNoText);
  }
  return out;
}

}  // namespace en::dk
