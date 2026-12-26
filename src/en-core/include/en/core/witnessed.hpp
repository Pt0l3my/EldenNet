#pragma once
// What a persona has just seen (MEM §1.4; DESIGN §6.4): block 9's "just now" lines of the fight around it, made from the
// K events Augur's store holds live (a blow, a fight begun or broken off, a kill, the steed), and the deeds kept here, a
// kill or a great foe's fall that a persona saw: the moments of `saw_kill` and `saw_victory` (own_lines.hpp). A line
// goes only to a persona in the event's frozen audience that saw it, never to one the event is about, and names a
// character as a heard line does; one no name is held for is told without a name, never guessed at. A persona who
// cannot see (Persona::sees) is told of the same events as one line of what is heard: a fight near by, begun, going on
// or over, and never who fought or fell. Pure.
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/events.hpp"
#include "en/augur/kstore.hpp"
#include "en/core/gate.hpp"  // Mono
#include "en/core/npc_types.hpp"  // Life

namespace en::core {

inline constexpr std::size_t kJustNowMax = 3;       // block 9's "just now" lines, heard and seen together
inline constexpr Mono kJustNowMs = 10000;           // older than this: "a moment ago", and no "just"
inline constexpr float kJustNowConfidence = 0.6f;   // MEM §1.4: a K event told is at least this sure
inline constexpr Mono kDeedKeptMs = 120000;         // a great foe's fall is told as long as a kill's K event lives
inline constexpr std::size_t kDeedsMax = 16;        // (impl) the oldest go first
inline constexpr std::size_t kFellMax = 32;         // (impl) as many who fell are kept as lived or lived in death

// An actor as a line names it: "the Tarnished", a persona's name, a card's label after its article; empty: no name held.
using ActorNamer = std::function<std::string(const augur::ActorRef&)>;

// One "just now" line: its words, when it happened, its rule's priority (ties), and the events it tells.
struct JustNow {
  std::string text;
  Mono at = 0;
  std::uint8_t priority = 50;
  std::vector<augur::EventId> events;
};

// MEM §1.4's line for one event, a fragment with no stop; empty where its form names someone no name is held for and no
// nameless form exists, or for a kind that has no line. `kills` is how many the Tarnished felled, this one the last; `bar`
// the name the game showed over a great foe that has no profile here.
[[nodiscard]] std::string seen_line(const augur::Event& ev, const ActorNamer& name, std::size_t kills = 1,
                                    std::string_view bar = {});
// The same line once 10 s have passed: "a moment ago" before it, without "just" and in the past. An aged line stays as it
// is.
[[nodiscard]] std::string aged_line(std::string_view line);

// A kill (KilledNear) outside a great foe's fight, or a great foe's fall (BossFightEnded, a victory), that a persona saw.
struct Deed {
  augur::Event ev;
  std::string line;  // seen_line's
  Mono at = 0;
  // Two more moments are kept so, for a companion who travels with the Tarnished with no body (O242; core_own.cpp): a
  // land new to the journey (a PlaceEntered) and a talk just over (a ConversationEnded), with its last lines. `line`
  // says it, and `about` is the land's name, or the other's. Of a great foe's fall `about` is the name on its bar, as the
  // game shows it: who saw it fall is told that, or the model makes up which one it was (V23).
  std::string about = {};
  // And what brings one who visits the Tarnished (O245; visits.hpp): no line of block 9's, its words in `about`, for the
  // `visit` line's task alone.
  bool visit = false;
  // And what a companion who comes at the graces kept for the next one (core_own.cpp's follow_kept): a great foe's fall or
  // a land new to the journey, `line` told whole, as of something since they last stood together.
  bool late = false;
};
// A great foe's fall as one told of it later has it; from seen_line's.
[[nodiscard]] std::string late_line(std::string_view fall);
// Whether it is one of those two, or a late one: told by its own line.
[[nodiscard]] bool companions_moment(const Deed& d) noexcept;

class Deeds {
 public:
  void add(Deed d);
  void expire(Mono now);
  void clear() noexcept {
    deeds_.clear();
    fell_.clear();
  }
  void forget(augur::PersonaId persona);  // it has been made to forget (MEM §9.5): it saw none of them
  void let_go(const augur::EventId& deed, augur::PersonaId persona);  // this one is told it later, in other words
  [[nodiscard]] const std::deque<Deed>& deeds() const noexcept { return deeds_; }  // oldest first
  // One who fell just now, and whether its kind lives or lives in death: read as it falls, for the character may be gone
  // when the fall is told. Kept as long as a deed is.
  void fell(proto::ChrHandle who, Life life, Mono at);
  [[nodiscard]] Life life_of(proto::ChrHandle who) const noexcept;

 private:
  struct Fell {
    proto::ChrHandle who;
    Life life = Life::Unsaid;
    Mono at = 0;
  };
  std::deque<Deed> deeds_;
  std::deque<Fell> fell_;
};

// What persona p has seen that is still live, newest first: one line a key, all the Tarnished's kills in one line, and
// nothing of a character's fight once its fall is told. `sees` false: at most one line, of what is heard. `tells_dead`:
// p knows the living from those who live in death, and a fall's line ends with which of them the fallen was, where its
// type says (Lore's e500.5).
[[nodiscard]] std::vector<JustNow> seen_lately(augur::PersonaId p, Mono now, const augur::KStore& live,
                                               const Deeds& deeds, const ActorNamer& name, bool sees = true,
                                               bool tells_dead = false);

// Who fell by the event: a kill's, an ally's or a foe's; none for any other event.
[[nodiscard]] std::optional<augur::ActorRef> fallen_one(const augur::Event& ev);

// Block 9's "just now" lines: heard and seen together, newest first, then by priority, at most three; the line that
// tells `moment`, what an own line is about, always first.
[[nodiscard]] std::vector<std::string> just_now_lines(std::vector<JustNow> heard, std::vector<JustNow> seen,
                                                      const augur::EventId* moment = nullptr);

}  // namespace en::core
