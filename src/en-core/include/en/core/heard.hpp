#pragma once
// Heard lines (NPC §9.8; MEM §1.4; DESIGN §9.7): every NpcSaid of the last `heard_ttl_s` (6 s), a bark's, an own
// line's and a reply's alike, kept in RAM with its frozen audience, so that what a persona heard reaches its prompt as
// block 9's "just now" lines and may be answered (the `answer` motive, own_lines.hpp). The core makes a line's NpcSaid
// after the scheduler has run, so a line said in one step reaches the readers of the next. A heard line never adds a
// `known()` path (MEM §12.5): it is what was said aloud, rendered as said (MEM §12.8), and nothing spreads by it.
// Bounded (impl: 32 lines, the oldest go first). Pure.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/gate.hpp"  // Mono
#include "en/core/witnessed.hpp"  // JustNow

namespace en::core {

inline constexpr std::size_t kHeardMax = 32;
inline constexpr std::size_t kHeardLineTokens = 25;  // MEM §1.4: the whole line, by MEM §0's estimate
inline constexpr std::size_t kHeardMinWords = 3;     // fewer words of room: the line without its text

struct HeardLine {
  augur::Event ev;           // the NpcSaid, its audience frozen
  std::string speaker_name;  // as the feed showed it: a persona's name, or a card's label after its article
  std::string to_name;       // its addressee's: "the Tarnished", a persona's name, a card's label; empty: none
  Mono at = 0;               // when it was said: the step that made its NpcSaid
  Mono until = 0;            // `at` plus heard_ttl_s

  [[nodiscard]] const augur::NpcSaid& said() const { return std::get<augur::NpcSaid>(ev.kind); }
};

// MEM §1.4's line for a heard NpcSaid: "{speaker} just said to {to}: "{line}"", the line cut at a word boundary with
// "…" so that the whole stays within 25 tokens; "{speaker} just said something to {to}" when the names leave room for
// fewer than three words; with no addressee "{speaker} just called out: "{line}"" or "{speaker} just called out". The
// line's own double quotes become single ones. A fragment, as block 9's other "just now" lines are: no stop of its own
// and the speaker as named ("a castle soldier"), since block 9 joins them with "; " and ends them with one stop.
[[nodiscard]] std::string heard_line(std::string_view speaker, std::string_view to, std::string_view text);

// A card's label as a line names it, after its article and lowered, since our labels are common nouns ("Castle
// soldier": "a castle soldier"; "Academy soldier": "an academy soldier").
[[nodiscard]] std::string card_named(std::string_view label);

class Heard {
 public:
  // A line whose speaker has no name, or whose NpcSaid holds no text, is not kept.
  void add(HeardLine line);
  void expire(Mono now);
  void clear() noexcept { lines_.clear(); }

  // What persona p heard said lately, for block 9's "just now" lines (MEM §1.4; just_now_lines): the live lines it
  // perceived (`visible_to`), never its own, the newest of each speaker, newest first. A line addressed to p names p
  // "you", and `name`, where given, says what p calls the others (else as the feed showed them).
  [[nodiscard]] std::vector<JustNow> lately(augur::PersonaId p, Mono now, const ActorNamer& name = {}) const;
  [[nodiscard]] const std::deque<HeardLine>& lines() const noexcept { return lines_; }

 private:
  std::deque<HeardLine> lines_;
};

}  // namespace en::core
