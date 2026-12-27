// en-core: whom the Tarnished struck first (WHY§2047; Lore's V84). A fighter's line as the fight goes is told that the
// Tarnished began it, but only where the game showed it: somebody who stood there without enmity, whose health fell,
// and who is a foe from then on. One who turned by a story of their own, with no blow before it, isn't one, nor is one
// who was a foe from the first look on. A soldier or a beast whose live team names no side stands in no peace: seen in
// play, some soldiers have none while they notice nobody, and all who do have 48 (WHY§1771), so that whoever crept up on
// one would have struck a man without a quarrel. Of the people we know, some who wait in peace have none as well: with
// them it counts as peace. Pure; its keeper is barks.cpp, on every step.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>

#include "en/core/bark_world.hpp"

namespace en::core {

class StruckFirst {
 public:
  static constexpr Mono kBlowMs = 10'000;  // a blow this long before the turn belongs to it: some bear one or two
  static constexpr Mono kAfterMs = 1'000;  // and one this long after it: the health may be read a look later
  static constexpr Mono kNowMs = 15'000;   // "has just struck" is said this long, and "struck first" after it
  static constexpr Mono kGoneMs = 60'000;  // out of every look for this long, and the meeting is over
  static constexpr std::size_t kMost = 256;

  enum class When : std::uint8_t { No, Now, Earlier };

  void step(std::span<const BarkActor> actors, Mono now);
  [[nodiscard]] When of(proto::ChrHandle who, Mono now) const;
  void clear() { met_.clear(); }

 private:
  struct Met {
    bool calm = false;           // seen without enmity in this meeting
    std::optional<float> hp;     // the last one read
    std::optional<Mono> hurt;    // when it last fell
    std::optional<Mono> turned;  // since when it is a foe, after a calm look
    bool struck = false;         // and a blow was there
    Mono seen = 0;
  };
  std::map<std::uint64_t, Met> met_;
};

// The word the prompt gets: "" | "now" | "earlier".
[[nodiscard]] constexpr std::string_view word(StruckFirst::When w) noexcept {
  return w == StruckFirst::When::Now ? "now" : w == StruckFirst::When::Earlier ? "earlier" : "";
}

}  // namespace en::core
