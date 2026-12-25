#pragma once
// Serving own-initiative lines (NPC §9.5; v0.4 slice 2): the line a speaker says for a key, from generated lines (the
// pools' cache, pool_path.hpp) and then the seeds, never twice in a row for the key, never what the speaker said
// already while the key has others, never the line its squad said last. Pure; serving never touches the network.
//
// pick_line, as NPC §9.5 writes it: a line that is not in the key's ring (the last 6 served for the key, all spawns),
// not in the speaker's set and not the squad's last; from the generated lines first, then the seeds; else the ring's
// oldest line, if the speaker has not said it (the ring relaxed first); else the speaker's least recently said line of
// the key (O31: exhausted, it repeats rather than falls silent). The draw is `rng.below(n)` over the lines that fit, in
// their order. The rng is seeded with BLAKE3 over the event's id, the speaker's handle, the journey and a seed root
// (0 in game; the scenarios run 5 roots for line choice alone, NPC §9.6).
//
// The rings, the speakers' sets and the squads' last lines live in RAM and are cleared on loading; handles change on
// respawn, so a speaker's set resets with it. Bounds (impl): 256 keys, 512 speakers, 256 squads, the oldest first out.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/types.hpp"
#include "en/core/gate.hpp"  // Mono

namespace en::core {

struct LineRef {
  std::uint32_t id = 0;  // stable: FNV-1a over "<source>/<key>/<index>" for a seed, over "pool/<row id>" for a pool's
  std::string text;
  bool generated = false;

  friend bool operator==(const LineRef&, const LineRef&) = default;
};

// A seed's id.
[[nodiscard]] std::uint32_t seed_line_id(std::string_view source, std::string_view key, std::size_t index) noexcept;
// A generated line's id, from its row in pools.sqlite (64-bit there; the ring and the said sets keep 32 bits).
[[nodiscard]] std::uint32_t pool_line_id(std::int64_t row) noexcept;

// splitmix64 over a hashed seed: `below(n)` is uniform enough for a handful of lines.
class LineRng {
 public:
  explicit LineRng(std::uint64_t seed) noexcept : s_(seed) {}
  [[nodiscard]] std::uint64_t next() noexcept;
  [[nodiscard]] std::size_t below(std::size_t n) noexcept { return n == 0 ? 0 : static_cast<std::size_t>(next() % n); }

 private:
  std::uint64_t s_;
};
[[nodiscard]] LineRng line_rng(augur::EventId ev, std::uint64_t speaker, std::uint16_t journey, std::uint64_t root);

class BarkState {
 public:
  static constexpr std::size_t kRing = 6;
  static constexpr std::size_t kMaxKeys = 256;
  static constexpr std::size_t kMaxSpeakers = 512;
  static constexpr std::size_t kMaxSquads = 256;

  [[nodiscard]] bool in_ring(std::string_view key, std::uint32_t id) const noexcept;
  [[nodiscard]] std::optional<std::uint32_t> oldest_in_ring(std::string_view key) const noexcept;
  [[nodiscard]] bool said(std::uint64_t speaker, std::uint32_t id) const noexcept;
  // When the speaker last said the line (0: never).
  [[nodiscard]] Mono said_at(std::uint64_t speaker, std::uint32_t id) const noexcept;
  [[nodiscard]] std::optional<std::uint32_t> squad_last(std::uint64_t squad) const noexcept;
  // A line served: into the key's ring, the speaker's set and the squad's last (squad 0: none).
  void served(const std::string& key, std::uint64_t speaker, std::uint64_t squad, std::uint32_t id, Mono at);
  void clear() noexcept;
  [[nodiscard]] std::size_t keys() const noexcept { return rings_.size(); }

 private:
  std::map<std::string, std::deque<std::uint32_t>, std::less<>> rings_;
  std::map<std::uint64_t, std::map<std::uint32_t, Mono>> said_;
  std::map<std::uint64_t, std::uint32_t> squads_;
};

// NPC §9.5's serving algorithm.
[[nodiscard]] std::optional<LineRef> pick_line(std::string_view key, std::uint64_t speaker,
                                               std::optional<std::uint32_t> squad_last, const BarkState& st,
                                               std::span<const LineRef> generated, std::span<const LineRef> seeds,
                                               LineRng& rng);

}  // namespace en::core
