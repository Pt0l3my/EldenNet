#include "en/dk/icons.hpp"

#include <algorithm>
#include <tuple>

#include "en/dk/paths.hpp"

namespace en::dk {
namespace {

constexpr std::uint8_t kHigh = 0, kLow = 2;  // of icons_path's places

// By number, and of those with the same number the first alone.
void sort_out(std::vector<Icons::Place>& places) {
  std::sort(places.begin(), places.end(), [](const Icons::Place& a, const Icons::Place& b) {
    return std::tie(a.number, a.half, a.file) < std::tie(b.number, b.half, b.file);
  });
  places.erase(std::unique(places.begin(), places.end(),
                           [](const Icons::Place& a, const Icons::Place& b) { return a.number == b.number; }),
               places.end());
}

const Icons::Place* under(std::span<const Icons::Place> places, std::uint32_t number) noexcept {
  const auto at = std::lower_bound(places.begin(), places.end(), number,
                                   [](const Icons::Place& p, std::uint32_t n) { return p.number < n; });
  return at == places.end() || at->number != number ? nullptr : &*at;
}

}  // namespace

proto::Expected<Icons, Fault> Icons::open(const GameFiles& files) {
  Icons out;
  Fault none{FaultKind::NotFound, 0, 0, 0};
  for (const std::uint8_t quality : {kHigh, kLow}) {
    auto first = files.read(icons_path(quality, false));
    if (!first && first.error().kind == FaultKind::NotFound) {
      none = first.error();
      continue;
    }
    if (!first) return proto::Unexpected{first.error()};
    auto second = files.find(icons_path(quality, true));
    if (!second) return proto::Unexpected{second.error()};
    Half& half = out.halves_.emplace_back(Half{std::move(*first), {}, std::move(*second)});
    auto list = open_split_binder(half.first, half.second.stored());
    if (!list) return proto::Unexpected{list.error()};
    half.list = std::move(*list);
    const auto all = half.list.files();
    for (std::uint32_t i = 0; i < all.size(); ++i) {
      if (const auto number = icon_number(half.list.name(all[i]))) {
        const Place place{*number, static_cast<std::uint32_t>(out.halves_.size() - 1), i, quality == kLow};
        out.places_.push_back(place);
        if (place.low) out.low_.push_back(place);
      }
    }
  }
  if (out.halves_.empty()) return proto::Unexpected{none};
  sort_out(out.places_);
  sort_out(out.low_);
  return out;
}

const Icons::Place* Icons::find(std::uint32_t number) const noexcept { return under(places_, number); }

const Icons::Place* Icons::find_low(std::uint32_t number) const noexcept {
  const Place* const low = under(low_, number);
  return low != nullptr ? low : find(number);
}

std::optional<std::uint32_t> Icons::before(std::uint32_t number) const noexcept {
  const auto at = std::lower_bound(places_.begin(), places_.end(), number,
                                   [](const Place& p, std::uint32_t n) { return p.number < n; });
  if (at == places_.begin()) return std::nullopt;
  return std::prev(at)->number;
}

std::optional<std::uint32_t> Icons::after(std::uint32_t number) const noexcept {
  const auto at = std::upper_bound(places_.begin(), places_.end(), number,
                                   [](std::uint32_t n, const Place& p) { return n < p.number; });
  if (at == places_.end()) return std::nullopt;
  return at->number;
}

proto::Expected<std::vector<std::byte>, Fault> Icons::read(const GameFiles& files, const Place& place) const {
  if (place.half >= halves_.size() || place.file >= halves_[place.half].list.files().size()) {
    return proto::Unexpected{Fault{FaultKind::NotFound, 0, place.file, 0}};
  }
  const Half& half = halves_[place.half];
  const Binder::File& f = half.list.files()[place.file];
  return files.read_inner(half.second, f.at, f.stored);
}

}  // namespace en::dk
