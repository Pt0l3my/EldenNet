#pragma once
// The talk as events (the thirty-fourth read round; Engine's K192, K196): an Augur of the probe's own, stepped on
// the reader's thread over a snapshot made from each of the reader's frames, and what it tells of the talks kept in
// fixed rows for the round's report. Portable, so that the same code is tested on Linux and under Wine.
// - The snapshot holds what the frame read and nothing else: the talk record's speaker and line (as the backend's
//   own snapshot holds them, ErBackend::talk_into) and the near list's characters by their handles. It names no
//   player: the frame tells no handle of the main player's.
// - The rules are the shipped files with the probe's own rule for a line after them (probe_rules.hpp); every
//   character is a mute one, so no audience is ever resolved.
// - Augur allocates as it steps. That is the reader's thread's to bear, in the plan that asks for it alone: the
//   present thread never runs this.
// - The rows hold numbers of the game's (a line's id, a handle, an entity id, a kind's number): they go to the
//   round's report on the tester's PC and nowhere else.
#include <cstdint>
#include <memory>

#include "en/augur/augur.hpp"
#include "en/core/predicates.hpp"
#include "en/gal/backend.hpp"
#include "en/gal/lodestar.hpp"
#include "en/proto/snapshot.hpp"

namespace en::shell {

class TalkEvents {
 public:
  // Loads the rules. `with_line_rule` false leaves the probe's two rules for a line out (the tests' comparison).
  explicit TalkEvents(bool with_line_rule = true);
  ~TalkEvents();
  TalkEvents(const TalkEvents&) = delete;
  TalkEvents& operator=(const TalkEvents&) = delete;

  // The rules Augur holds: 0 where the set was refused, and then frame() only counts the leads.
  [[nodiscard]] std::uint32_t rules() const noexcept;
  [[nodiscard]] bool line_rule() const noexcept;
  [[nodiscard]] std::uint64_t rules_hash() const noexcept;

  // One frame of the reader's, at `now_ms` by the reader's clock, with `span` marks passed, the last of them at
  // `mark_ms` (before the first: the time of the reader's first frame). Steps Augur once and adds what it told,
  // and what the frame read of the leads, to `out`.
  void frame(const gal::ErBackend::WorldAlone& a, std::uint64_t now_ms, std::uint32_t span, std::uint64_t mark_ms,
             gal::lodestar::WorldEvents& out);

  // The thirty-fifth round's: beside Augur's events, tell the first frame after each talk's end in which the offer
  // to talk is on screen again (WorldEvent::kTalkFree). Off unless asked, so that plan 17's rows stay as they were.
  void tell_free(bool on) noexcept;

  // The snapshot Augur was last stepped on (the tests').
  [[nodiscard]] const proto::WorldSnapshot& snapshot() const noexcept;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace en::shell
