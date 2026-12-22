#include "en/dk/text.hpp"

#include <algorithm>

#include "little.hpp"

namespace en::dk {

using little::fits;
using little::u32;
using little::u64;
using little::u8;

proto::Expected<TextTable, Fault> TextTable::open(std::span<const std::byte> b, const TextLimits& limits) {
  constexpr std::uint64_t kHeader = 0x28, kGroup = 16;
  if (b.size() < kHeader) return proto::Unexpected{Fault{FaultKind::Malformed, 0, b.size(), kHeader}};
  if (u8(b, 0) != 0) return proto::Unexpected{Fault{FaultKind::Malformed, 0, u8(b, 0), 0}};
  if (u8(b, 1) != 0) return proto::Unexpected{Fault{FaultKind::Unsupported, 1, u8(b, 1), 0}};
  if (u8(b, 2) != 2) return proto::Unexpected{Fault{FaultKind::Unsupported, 2, u8(b, 2), 2}};
  if (u8(b, 8) != 1) return proto::Unexpected{Fault{FaultKind::Unsupported, 8, u8(b, 8), 1}};
  const std::uint32_t groups = u32(b, 0x0c), places = u32(b, 0x10);
  if (places > limits.max_numbers) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0x10, places, limits.max_numbers}};
  }
  if (groups > places) return proto::Unexpected{Fault{FaultKind::Malformed, 0x0c, groups, places}};
  TextTable out;
  out.all_ = b;
  out.places_at_ = u64(b, 0x18);
  out.max_letters_ = limits.max_letters;
  if (!fits(b, kHeader, groups, kGroup)) return proto::Unexpected{Fault{FaultKind::Malformed, 0x0c, groups, b.size()}};
  if (!fits(b, out.places_at_, places, 8)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0x18, out.places_at_, b.size()}};
  }
  out.groups_.reserve(groups);
  std::uint64_t numbers = 0;
  for (std::uint64_t i = 0; i < groups; ++i) {
    const std::uint64_t at = kHeader + i * kGroup;
    Group g;
    g.place = u32(b, at);
    g.first = static_cast<std::int32_t>(u32(b, at + 4));
    g.last = static_cast<std::int32_t>(u32(b, at + 8));
    if (g.last < g.first) {
      return proto::Unexpected{Fault{FaultKind::Malformed, at + 8, u32(b, at + 8), u32(b, at + 4)}};
    }
    const std::uint64_t count = static_cast<std::uint64_t>(std::int64_t{g.last} - g.first) + 1;
    if (g.place > places || count > places - g.place) {
      return proto::Unexpected{Fault{FaultKind::Malformed, at, g.place, places}};
    }
    numbers += count;
    out.groups_.push_back(g);
  }
  if (numbers > places) return proto::Unexpected{Fault{FaultKind::Malformed, 0x10, numbers, places}};
  std::sort(out.groups_.begin(), out.groups_.end(), [](const Group& x, const Group& y) { return x.first < y.first; });
  for (std::size_t i = 1; i < out.groups_.size(); ++i) {  // a number stands in one group alone
    if (out.groups_[i].first <= out.groups_[i - 1].last) {
      return proto::Unexpected{Fault{FaultKind::Malformed, kHeader, i, groups}};
    }
  }
  out.numbers_ = static_cast<std::uint32_t>(numbers);
  for (const Group& g : out.groups_) {
    for (std::int64_t n = g.first; n <= g.last; ++n) {
      const std::uint64_t place = out.places_at_ + (g.place + static_cast<std::uint64_t>(n - g.first)) * 8;
      const std::uint64_t text = u64(b, place);
      if (text == 0) ++out.without_;
      if (text > b.size() - 2) return proto::Unexpected{Fault{FaultKind::Malformed, place, text, b.size()}};
    }
  }
  return out;
}

std::uint64_t TextTable::place_of(std::int32_t number, bool& there) const noexcept {
  const auto after = std::upper_bound(groups_.begin(), groups_.end(), number,
                                      [](std::int32_t n, const Group& g) { return n < g.first; });
  there = after != groups_.begin() && number <= (after - 1)->last;
  if (!there) return 0;
  const Group& g = *(after - 1);
  return u64(all_, places_at_ + (g.place + static_cast<std::uint64_t>(std::int64_t{number} - g.first)) * 8);
}

TextTable::Has TextTable::has(std::int32_t number) const noexcept {
  bool there = false;
  const std::uint64_t place = place_of(number, there);
  return !there ? Has::NoNumber : place == 0 ? Has::NoText : Has::Text;
}

std::optional<std::string> TextTable::text(std::int32_t number) const {
  bool there = false;
  const std::uint64_t place = place_of(number, there);
  if (!there || place == 0) return std::nullopt;
  return little::wide_text(all_, place, max_letters_);
}

}  // namespace en::dk
