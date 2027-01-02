#pragma once
// The own-initiative task block (NPC §7.8; DESIGN §8.9; v0.4 slice 4): what a persona's own line is asked for. A
// persona's own line renders blocks 1 to 9 of its dialogue prompt as a reply does, and then this task in place of
// blocks 10 and 11 (`prompts/dialogue/11_unasked.j2`, at most 120 tokens). The motive lines are ours and fixed, set by
// code with the stage's `beckon` or one of the persona's `subjects`; `to_whom` is set by code from the motive's talk
// target, never by the model. Pure.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/types.hpp"  // EventId

namespace en::core {

// The motives a persona speaks up for (NPC §9.1's rows): a greeting, quest business and autonomy (v0.4 slice 4), the
// answer to a line it heard, a greeting to another persona of its side that has just come near (NPC §9.8), and a remark
// on a kill or on a great foe's fall it has just seen (NPC §9.2).
// The last two are a companion's who travels with the Tarnished with no body (O242): a land the Tarnished has not stood
// in before, and a talk with someone else just over. A visit is one who comes to them now and then before that (O245).
enum class OwnMotive : std::uint8_t {
  StageTalk, GreetPlayer, Autonomy, Answer, GreetNpc, SawKill, SawVictory, NewLand, TalkEnded, Visit
};
inline constexpr std::size_t kOwnMotiveCount = 10;
// "stage_talk", "greet_player", "autonomy", "answer", "greet_npc", "saw_kill", "saw_victory", "new_land", "talk_ended",
// "visit"
[[nodiscard]] const char* to_string(OwnMotive m) noexcept;

inline constexpr std::uint32_t kUnaskedCap = 120;      // the task block's tokens (NPC §7.8; lint W5)
// Beside it, what they opened with the last times (`before`): so many lines at most, and the tokens they may take.
inline constexpr std::size_t kOpenedKept = 3;
inline constexpr std::uint32_t kOpenedRoom = 120;
inline constexpr std::uint32_t kUnaskedWordsMax = 20;  // one page (NPC §5.9); less for a limit of their own below

// The task block's data (`unasked` in the template's names): empty outside an own line.
struct UnaskedTask {
  std::string motive;       // its motive's name (to_string), for a prompt that words the motives itself
  std::string about;        // what the motive line names: the beckon, the subject, the other's name; empty for none
  std::string motive_line;
  std::string to_whom;  // " to the Tarnished" for a line addressed to it, " to <name>" for an answer; empty for a remark
  std::uint32_t words = kUnaskedWordsMax;
  // What they spoke up with lately, the newest last (OwnLines): three greetings in five began with the same two words
  // on the owner's round of 2026-12-28 (WHY§2120).
  std::vector<std::string> before;
  // What the line is about, a heard line or a deed seen: its line leads block 9's "just now" lines (witnessed.hpp).
  std::optional<augur::EventId> moment;

  friend bool operator==(const UnaskedTask&, const UnaskedTask&) = default;
};

// The motive's line (NPC §7.8's table): `beckon` is the stage's (stage_talk), `subject` the rotation's (autonomy; empty
// when the persona has no subjects), `speaker` the heard line's speaker as block 9 names it (answer), or the other
// persona that came near (greet_npc: "{{ other }} is near you."), the land's name (new_land) or the name of whom the
// Tarnished spoke with (talk_ended); of a visit, the whole line, its moment's words (visits.hpp). `afar`: the Tarnished
// stands farther off than kNearByM, seen and not at hand (greet_player, stage_talk; e630).
// saw_victory's line for a companion who comes at the graces, told of it at the next one: `foe`, the name on the great
// foe's bar, or none.
[[nodiscard]] std::string late_fall_line(std::string_view foe);
[[nodiscard]] std::string late_land_line(std::string_view land);  // new_land's for her, by the land's name
[[nodiscard]] std::string motive_line(OwnMotive m, std::string_view beckon, std::string_view subject,
                                      std::string_view speaker = {}, bool afar = false);
// The whole task for a motive: its line, its addressee (the Tarnished for a greeting, quest business and a companion's
// two; for autonomy `to`, or no one; for an answer `to`, the pair's addressee as block 9 names it, else the heard line's speaker; for a greeting
// to another persona, that persona, `speaker` or `to`; for a remark on a deed `to`, or no one) and n.
[[nodiscard]] UnaskedTask unasked_task(OwnMotive m, std::string_view beckon, std::string_view subject,
                                       std::uint32_t reply_words_max, std::string_view speaker = {},
                                       std::string_view to = {}, bool afar = false);

// The seed key a failed live line falls back to (NPC §5.9, §7.8): `greet` for a greeting, `beckon` for quest business;
// none for autonomy, an answer, a greeting to another persona and a remark on a deed (NPC §9.1: persona live), whose
// failure is silence.
[[nodiscard]] std::optional<std::string_view> seed_key(OwnMotive m) noexcept;

// The subjects' rotation (NPC §4.6): i = (hash64(key, profile_hash) + floor(play_ms / period_ms)) mod n, with key the
// persona's id and the journey, so a persona offers one subject a period and walks its list in a fixed order of its own.
// None with no subjects; a zero period counts as one millisecond.
[[nodiscard]] std::optional<std::size_t> subject_index(std::size_t n, std::string_view persona, std::uint16_t journey,
                                                       std::string_view profile_hash, std::uint64_t play_ms,
                                                       std::uint64_t period_ms) noexcept;

}  // namespace en::core
