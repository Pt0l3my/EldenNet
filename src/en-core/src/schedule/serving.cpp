// Serving own-initiative lines (serving.hpp; NPC §9.5).
#include "en/core/serving.hpp"

#include <algorithm>
#include <array>
#include <cstring>

#include "en/proto/blake3.hpp"

namespace en::core {

std::uint32_t seed_line_id(std::string_view source, std::string_view key, std::size_t index) noexcept {
  std::uint32_t h = 2166136261u;
  const auto feed = [&](std::string_view s) {
    for (const char c : s) {
      h ^= static_cast<unsigned char>(c);
      h *= 16777619u;
    }
  };
  feed(source);
  feed("/");
  feed(key);
  feed("/");
  const char digit[2] = {static_cast<char>('0' + static_cast<char>(index % 10)), '\0'};
  feed(std::string_view(digit, 1));
  return h == 0 ? 1 : h;
}

std::uint32_t pool_line_id(std::int64_t row) noexcept {
  std::uint32_t h = 2166136261u;
  const auto feed = [&](char c) {
    h ^= static_cast<unsigned char>(c);
    h *= 16777619u;
  };
  for (const char c : std::string_view("pool/")) feed(c);
  char digits[20];
  std::size_t n = 0;
  auto v = static_cast<std::uint64_t>(row);
  do {
    digits[n++] = static_cast<char>('0' + static_cast<char>(v % 10));
    v /= 10;
  } while (v != 0 && n < sizeof digits);
  while (n > 0) feed(digits[--n]);
  return h == 0 ? 1 : h;
}

std::uint64_t LineRng::next() noexcept {
  std::uint64_t z = (s_ += 0x9E3779B97F4A7C15ull);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

LineRng line_rng(augur::EventId ev, std::uint64_t speaker, std::uint16_t journey, std::uint64_t root) {
  proto::Blake3 h = proto::Blake3::derive_key("eldennet bark line v1");
  std::array<std::uint8_t, 8 * 4 + 2> bytes{};
  const auto put = [&](std::size_t at, std::uint64_t v) {
    for (std::size_t i = 0; i < 8; ++i) bytes[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
  };
  put(0, ev.step);
  put(8, ev.index);
  put(16, speaker);
  put(24, root);
  bytes[32] = static_cast<std::uint8_t>(journey);
  bytes[33] = static_cast<std::uint8_t>(journey >> 8);
  h.update(std::as_bytes(std::span<const std::uint8_t>(bytes)));
  const proto::Blake3::Digest d = h.finish();
  std::uint64_t seed = 0;
  for (std::size_t i = 0; i < 8; ++i) seed |= std::uint64_t{d[i]} << (8 * i);
  return LineRng(seed);
}

bool BarkState::in_ring(std::string_view key, std::uint32_t id) const noexcept {
  const auto it = rings_.find(key);
  return it != rings_.end() && std::find(it->second.begin(), it->second.end(), id) != it->second.end();
}

std::optional<std::uint32_t> BarkState::oldest_in_ring(std::string_view key) const noexcept {
  const auto it = rings_.find(key);
  if (it == rings_.end() || it->second.empty()) return std::nullopt;
  return it->second.front();
}

bool BarkState::said(std::uint64_t speaker, std::uint32_t id) const noexcept { return said_at(speaker, id) != 0; }

Mono BarkState::said_at(std::uint64_t speaker, std::uint32_t id) const noexcept {
  const auto it = said_.find(speaker);
  if (it == said_.end()) return 0;
  const auto line = it->second.find(id);
  return line == it->second.end() ? 0 : line->second;
}

std::optional<std::uint32_t> BarkState::squad_last(std::uint64_t squad) const noexcept {
  if (squad == 0) return std::nullopt;
  const auto it = squads_.find(squad);
  if (it == squads_.end()) return std::nullopt;
  return it->second;
}

void BarkState::served(const std::string& key, std::uint64_t speaker, std::uint64_t squad, std::uint32_t id, Mono at) {
  if (rings_.size() >= kMaxKeys && rings_.find(key) == rings_.end()) rings_.erase(rings_.begin());
  auto& ring = rings_[key];
  ring.push_back(id);
  while (ring.size() > kRing) ring.pop_front();
  if (said_.size() >= kMaxSpeakers && said_.find(speaker) == said_.end()) said_.erase(said_.begin());
  said_[speaker][id] = std::max<Mono>(at, 1);
  if (squad != 0) {
    if (squads_.size() >= kMaxSquads && squads_.find(squad) == squads_.end()) squads_.erase(squads_.begin());
    squads_[squad] = id;
  }
}

void BarkState::clear() noexcept {
  rings_.clear();
  said_.clear();
  squads_.clear();
}

std::optional<LineRef> pick_line(std::string_view key, std::uint64_t speaker, std::optional<std::uint32_t> squad_last,
                                 const BarkState& st, std::span<const LineRef> generated,
                                 std::span<const LineRef> seeds, LineRng& rng) {
  const auto ok = [&](const LineRef& l) {
    return !st.in_ring(key, l.id) && !st.said(speaker, l.id) && (!squad_last || l.id != *squad_last);
  };
  const auto pick = [&](std::span<const LineRef> lines) -> std::optional<LineRef> {
    std::vector<const LineRef*> fit;
    for (const LineRef& l : lines) {
      if (ok(l)) fit.push_back(&l);
    }
    if (fit.empty()) return std::nullopt;
    return *fit[rng.below(fit.size())];
  };
  if (auto l = pick(generated)) return l;
  if (auto l = pick(seeds)) return l;
  const auto find = [&](std::uint32_t id) -> const LineRef* {
    for (const LineRef& l : generated) {
      if (l.id == id) return &l;
    }
    for (const LineRef& l : seeds) {
      if (l.id == id) return &l;
    }
    return nullptr;
  };
  // Relax the ring first: its oldest line, if this speaker has not said it.
  if (const auto oldest = st.oldest_in_ring(key)) {
    if (const LineRef* l = find(*oldest); l != nullptr && !st.said(speaker, l->id)) return *l;
  }
  // Exhausted: the speaker's least recently said line of the key (O31).
  const LineRef* least = nullptr;
  Mono least_at = 0;
  for (const auto lines : {generated, seeds}) {
    for (const LineRef& l : lines) {
      const Mono at = st.said_at(speaker, l.id);
      if (least == nullptr || at < least_at) {
        least = &l;
        least_at = at;
      }
    }
  }
  if (least == nullptr) return std::nullopt;
  return *least;
}

}  // namespace en::core
