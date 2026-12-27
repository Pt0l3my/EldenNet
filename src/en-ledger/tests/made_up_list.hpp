// A made-up list of lines in a small memory, for the ledger's tests.
#pragma once

#include <doctest.h>

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "en/ledger/ledger.hpp"

namespace made_up {

using namespace en::ledger;

inline constexpr std::uint64_t kSec = 1'000'000, kMs = 1'000, kTable = 0x10000, kData = 0x80000;
inline constexpr std::uint32_t kLong = 700005000, kShort = 700001000;
constexpr auto no(No why) { return static_cast<std::int32_t>(why); }

struct Game final : Memory {
  std::map<std::uint64_t, std::uint64_t> at;
  std::vector<std::uint64_t> wrote;     // the addresses, in the order of the writes
  std::uint64_t refuses = 0, not_plain = 0;  // a place that takes no write, and one that is none of the game's data
  bool plain(std::uint64_t address, std::uint32_t) noexcept override {
    return address != not_plain && at.contains(address);
  }
  bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept override {
    if (!at.contains(address)) return false;
    value = size == 4 ? at[address] & 0xFFFFFFFFu : at[address];
    return true;
  }
  bool write(std::uint64_t address, std::uint32_t, std::uint64_t value) noexcept override {
    if (address == refuses) return false;
    wrote.push_back(address);
    at[address] = value;
    return true;
  }
};

// Row `n` with both bodies' numbers, put into the memory when it is first asked for.
struct List {
  Game g;
  std::uint64_t now = 5 * kSec;

  RowPlace row(std::uint32_t n) {
    RowPlace r;
    r.id = 1000 + n;
    r.id_at = kTable + n * 24;
    r.offset_at = r.id_at + 8;
    r.offset = 0x500 + n * 96;
    const std::uint64_t data = kData + n * 96;
    r.text = {data + 0x4, 40000 + n};
    r.voice = {data + 0x8, 400000 + n * 10};
    r.text_other = {data + 0x28, 40000 + n};
    r.voice_other = {data + 0x2C, 400001 + n * 10};
    if (!g.at.contains(r.id_at)) {
      g.at[r.id_at] = r.id;
      g.at[r.offset_at] = r.offset;
      for (const auto& f : {r.text, r.voice, r.text_other, r.voice_other}) g.at[f.at] = f.is;
    }
    return r;
  }
  bool as_made(const RowPlace& r) {
    return g.at[r.text.at] == r.text.is && g.at[r.voice.at] == r.voice.is && g.at[r.text_other.at] == r.text_other.is &&
           g.at[r.voice_other.at] == r.voice_other.is;
  }
  bool hidden(const RowPlace& r, std::uint32_t mute) {
    return g.at[r.text.at] == kNoNumber && g.at[r.voice.at] == mute && g.at[r.text_other.at] == kNoNumber &&
           g.at[r.voice_other.at] == mute;
  }
};

}  // namespace made_up
