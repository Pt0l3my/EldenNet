#pragma once
// What became of each line somebody had a mind to say (proto/fates.hpp; PAGES §4.6.8): Tools › Event monitor's
// Decisions. Fed by the scheduler's notes and refusals (bark_world.hpp), the newest kFatesKept of the session. Pure.
//
// Left out, each for its reason: a speaker gone, dead, asleep or with no voice had no mind to say anything; a loading,
// a menu's new epoch and the scheduler's own housekeeping are no rule's refusal. And by SP7, a refusal of a speaker off
// screen, who may be somebody the Tarnished has not noticed; a line chosen for one is told once it has shown.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "en/core/bark_world.hpp"
#include "en/core/cards.hpp"
#include "en/core/identity.hpp"
#include "en/proto/fates.hpp"

namespace en::core {

inline constexpr std::size_t kFatesKept = 100;
inline constexpr Mono kFateAgainMs = 10'000;  // the same refusal within this counts on its row (impl)

struct FateAt {
  std::uint16_t journey = 0;  // from 1
  PlayMs play = 0;
  const Directory* cast = nullptr;
  std::span<const Card> cards;
};

class FateLog {
 public:
  // A line's admission, showing or end; `own`: a persona's own line (own_lines.hpp), else a reaction's.
  void note(const BarkNote& n, bool own, const FateAt& at);
  void refused(const Refused& r, bool own, const FateAt& at);
  void clear() noexcept { kept_.clear(); }
  // Newest first.
  [[nodiscard]] std::vector<proto::LineFate> view() const;

 private:
  struct Row {
    proto::LineFate fate;
    std::uint32_t id = 0;  // the note's, for a reaction's line
    proto::ChrHandle speaker;
    Mono last = 0;
    bool told = true;  // false: chosen off screen, and not shown yet
  };
  void push(Row r);

  std::deque<Row> kept_;  // oldest first
};

}  // namespace en::core
