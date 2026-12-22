#include "script_check.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <optional>
#include <string>
#include <utility>

#include "share.hpp"

namespace en::dk::cmd {
namespace {

using Clock = std::chrono::steady_clock;
using Bytes = std::span<const std::byte>;

constexpr std::array<char, 4> kMagic = {'E', 'V', 'D', '\0'};

struct Script {
  std::size_t place = 0;  // in the order asked for: the maps, then the two of no map
  bool there = false;
  std::optional<Fault> fault;
};

// The numbers looked for, and how often each was met in one script.
class Search {
 public:
  explicit Search(std::vector<std::uint32_t> numbers) : numbers_(std::move(numbers)) {
    std::erase(numbers_, 0u);
    std::sort(numbers_.begin(), numbers_.end());
    numbers_.erase(std::unique(numbers_.begin(), numbers_.end()), numbers_.end());
    for (const std::uint32_t n : numbers_) low_.set(n & 0xffff);
  }
  [[nodiscard]] const std::vector<std::uint32_t>& numbers() const noexcept { return numbers_; }

  // Hands `take` the number's place in numbers() and whether it lies at a multiple of four, for every one met.
  template <class Take>
  void in(Bytes b, const Take& take) const {
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < b.size(); ++i) {
      v = v >> 8 | std::to_integer<std::uint32_t>(b[i]) << 24;
      if (i < 3 || !low_[v & 0xffff]) continue;
      const auto at = std::lower_bound(numbers_.begin(), numbers_.end(), v);
      if (at != numbers_.end() && *at == v) take(static_cast<std::size_t>(at - numbers_.begin()), (i - 3) % 4 == 0);
    }
  }

 private:
  std::vector<std::uint32_t> numbers_;  // sorted, each once
  std::bitset<0x10000> low_;            // the low halves of all of them
};

bool is_script(Bytes b) {
  return b.size() >= kMagic.size() && std::equal(kMagic.begin(), kMagic.end(), b.begin(), [](char c, std::byte x) {
           return static_cast<std::byte>(c) == x;
         });
}

}  // namespace

std::vector<MapId> script_maps() {
  std::vector<MapId> out;
  for (std::uint8_t area = 10; area < 60; ++area) {
    for (std::uint8_t block = 0; block < 100; ++block) out.push_back({area, block, 0, 0});
  }
  // The open world: small, middle and large squares, each also in the variant that stands ten higher.
  for (const std::uint8_t area : {std::uint8_t{60}, std::uint8_t{61}}) {
    for (std::uint8_t last = 0; last < 3; ++last) {
      const auto side = static_cast<std::uint8_t>(72 >> last);
      for (std::uint8_t column = 0; column < side; ++column) {
        for (std::uint8_t row = 0; row < side; ++row) {
          out.push_back({area, column, row, last});
          out.push_back({area, column, row, static_cast<std::uint8_t>(last + 10)});
        }
      }
    }
    out.push_back({area, 0, 0, 99});
  }
  return out;
}

ScriptCheck check_scripts(const Install& game, const GameFiles& files, std::span<const MapId> maps,
                          std::span<const std::uint32_t> numbers, std::vector<std::uint32_t> known, unsigned threads) {
  const Clock::time_point begin = Clock::now();
  ScriptCheck out;
  const auto path = [&](std::size_t i) {
    return i < maps.size()    ? script_path(maps[i])
           : i == maps.size() ? std::string(kCommonScriptPath)
                              : std::string(kSharedScriptPath);
  };
  out.asked = maps.size() + 2;

  // Most of the paths are of no file, and a look-up costs a millisecond of one thread, so the threads share them.
  std::vector<Script> there;
  share<std::vector<Script>>(
      static_cast<std::size_t>(out.asked), threads, Clock::time_point::max(),
      [&](std::size_t i, std::vector<Script>& part) {
        const auto entry = game.find(path(i));
        if (entry) {
          part.push_back({i, true, std::nullopt});
        } else if (entry.error().kind != FaultKind::NotFound) {
          part.push_back({i, false, entry.error()});
        }
      },
      [](std::vector<Script>&) {},
      [&](std::vector<Script>& part) { there.insert(there.end(), part.begin(), part.end()); });
  std::sort(there.begin(), there.end(), [](const Script& a, const Script& b) { return a.place < b.place; });

  std::erase_if(known, [](std::uint32_t n) { return n < 1'000'000; });
  const Search one_by_one({numbers.begin(), numbers.end()}), as_a_whole(std::move(known));
  for (const std::uint32_t n : one_by_one.numbers()) out.numbers.emplace_back().number = n;
  std::vector<bool> met(as_a_whole.numbers().size());
  out.known = met.size();
  for (const Script& s : there) {
    ++out.scripts;
    if (s.fault) {
      out.refused.add(*s.fault);
      continue;
    }
    const auto bytes = files.read(path(s.place));
    if (!bytes || !is_script(*bytes)) {
      out.refused.add(bytes ? Fault{FaultKind::Malformed, 0, bytes->size(), 0} : bytes.error());
      continue;
    }
    ++out.read;
    out.bytes += bytes->size();
    const bool common = s.place >= maps.size();
    out.common += common ? 1 : 0;
    std::vector<bool> here(out.numbers.size());
    one_by_one.in(*bytes, [&](std::size_t n, bool even) {
      ++(even ? out.numbers[n].places : out.numbers[n].odd_places);
      if (even) here[n] = true;
    });
    for (std::size_t n = 0; n < here.size(); ++n) {
      if (!here[n]) continue;
      NumberCount& c = out.numbers[n];
      ++c.scripts;
      c.common += common ? 1 : 0;
      if (!common && c.maps.size() < NumberCount::kMostMaps) c.maps.push_back(maps[s.place]);
    }
    as_a_whole.in(*bytes, [&](std::size_t n, bool even) { met[n] = met[n] || even; });
  }
  out.known_found = static_cast<std::uint64_t>(std::count(met.begin(), met.end(), true));
  out.millis = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count());
  return out;
}

}  // namespace en::dk::cmd
