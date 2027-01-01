#pragma once
// The knowledge files' lints and the unlock golden (proposal 0006 §9.3, §9.4), over a built Knowledge and the fixture
// flag states. Pure. KN1 (ids and references), KN2 (criteria) and the files' caps are errors of Knowledge::build
// itself; these are the checks that need the states, the chains and the wording:
//
// - KN1 (warn): a stand-in for a unit its file does not link.
// - KN3 Narrowing (warn): a part or version whose own criteria hold at a fixture state where its parent is closed.
// - KN4 Versions (warn): per versioned part and fixture state, also with each world stage its versions name turned
//   off: a gap (the part is open and no version holds, unless it declares `silent = true`), a version that holds at
//   no fixture state, and a later winner of a lower spoiler than an earlier version that also holds.
// - KN5 Spoiler: each level's spoiler at least what its own criteria read (MEM §5.1), and no unit of an effective
//   spoiler of 1 or more open at every state: some level of its chain has no `true` criterion.
// - KN6 Verified (release, report): a criterion at spoiler 2 or more on a flag not verified in the game's realm is
//   inert.
// - KN7 Caps: at most four `always` units open per fixture state, and the open `self` units within 80 words.
// - KN8 Wording: every capitalised non-initial word of a text in its lexicon or the public one (W6), or a word of a
//   persona's name (its display_name_fallback, read from the pack's persona files; O196); the library's
//   and a `known` segment's texts impersonal (a character's own profile lines may say "you"); a news line with no
//   witness verb, no doer and no number; no text that says a later event has not happened (the stale-safe list); no
//   "quest" (W7).
// - KN9 Coverage (report): profiles with no knowledge file, and census ids no entry holds.
// - KN11 Aliases: a word of the Tarnished's under two alias tables, compared as the matcher compares it (a plural's
//   ending aside): an error where the tables name different topics, a warning where it is only said twice.
// - KN15 The encyclopedia (proposal 0015 §3, §4; O234): every entry of the library stands in a record, a record has a
//   link and every link comes back, `opens` says what the record's texts do, and a locked text names the place or the
//   event that opens it. A record's own notes keep KN8 as the library's texts do, and have for a lexicon the names of
//   the library's texts: an open note those of the open ones alone.
// - KN16 (warn): a unit that can never open in the game, or a stage that can never hold, though a fixture state shows
//   it, since it asks "not yet" (`!flag()`, `!passed()`) of a step with no number: Unknown is never False (MEM §6.6),
//   and at spoiler 2 or more a criterion with such a step in it opens nothing (MEM §7.4). It ends once the step has a
//   number, or the condition has a criterion of its own that asks only what can be read.
// - KN17 Names: a library text that says what the one it is about is called (`called`) holds that name in each of its
//   versions, and whoever a profile calls by a name (`calls`; lint_calls) is a character of the indexes.
// - KN18 Unheard (warning): a library text that is given to nobody at any fixture state, every character's file read.
// - KN19 The private self (lint_self_block): what block 3 holds of a character, at each of its stages, fits the block.
// - KN20 Looks: a word of a library text's `looks` is one of aliases.toml's names, which would slip in as a look; or
//   (warning) another shipped entry's search word, so that a question that names the one would bring the other.
// - KN22 The light check (lint_light_keys; warning): a key that its own character may say from the start of a journey.
//
// The library is read through the land's own view (Knowledge::kLand), a personal file through its own NPC. A finding
// names its file, its line and its key in fixed words, never a value of the file.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/light_check.hpp"

namespace en::core {

enum class LintLevel : std::uint8_t { Error, Warn, Report };
[[nodiscard]] const char* to_string(LintLevel v) noexcept;  // "error", "warn", "report"

struct UnitFinding {
  std::string rule;  // "KN4"
  LintLevel level = LintLevel::Error;
  std::string file;
  std::size_t line = 0;
  std::string words;

  friend bool operator==(const UnitFinding&, const UnitFinding&) = default;
};
// "KN4 warn knowledge/lore/things/test_bridge.toml:12: entry[0].part[1]: ..."
[[nodiscard]] std::string describe(const UnitFinding& f);

// A fixture flag state by its name (MEM §7.8).
struct LintState {
  std::string name;
  FlagState state;
};

struct UnitLintOptions {
  bool release = false;                          // KN6, and KN10: a review of "pending" is an error
  std::vector<std::string> public_lexicon;       // more public words, beside the content's lexicon/public.toml
  std::vector<std::int64_t> census;              // the census's ids, once a census file exists (KN9)
  std::vector<std::string> npcs;                 // the NPCs whose files are read, by id (empty: every one). For a test
                                                 // that changes one file: the walks of all the others are most of the time
};

[[nodiscard]] std::vector<UnitFinding> lint_units(const Knowledge& k, std::span<const LintState> states,
                                                  const UnitLintOptions& options = {});

// KN10's other half (release; PL12, S14.4.a): each shipped persona, character and card of `files` whose own review is
// still to come. A persona's or a character's `review` names its sheet; a card's is "reviewed" once the owner has read
// its lines (O166). No finding for a file that does not parse, nor for a profile without the key: the load answers
// both, and a test's profile needs none.
[[nodiscard]] std::vector<UnitFinding> lint_reviews(std::span<const ContentFile> files);

// KN17: every `calls.who` of the shipped profiles (content.hpp's Call) is a row of the indexes. The load passes a row it
// doesn't know, since a player may hold fewer.
[[nodiscard]] std::vector<UnitFinding> lint_calls(std::span<const ContentFile> files);

// KN19: block 3 of the dialogue prompt (03_private.j2), for every character at every one of its stages: its own words as
// the stage has them, with the most of its later truths that any fixture state opens there. One finding a character, at
// its longest stage. Over the block's cap a talk with them is refused (PromptRefusal::OverCap), so it is an error.
// `people` in the order the knowledge was built from.
[[nodiscard]] std::vector<UnitFinding> lint_self_block(std::span<const Persona> people, const Knowledge& k,
                                                       std::span<const LintState> states);

// KN22 (O224): each key of the light check that its character's own words hold at `first`, the state a journey starts
// in: in their profile, which every prompt shows, so that the key never fires; or in a line they may tell from the
// start, so that it is silent in a turn that brings it. The library grows and the keys do not, so a guarded thing that
// has become common knowledge shows here. `known` are those that stand there on purpose (parse_light_open's), and one
// of them that no longer does is a finding too. A key is named by its short id alone (kLightShortId), never by its
// word; a key of several forms by the first the list has, whichever of them stands there. `people` in the order the
// knowledge was built from.
struct LightOpen {
  std::string persona, id;
  friend bool operator==(const LightOpen&, const LightOpen&) = default;
};
[[nodiscard]] std::vector<UnitFinding> lint_light_keys(const LightList& light, std::span<const Persona> people,
                                                       const Knowledge& k, const LintState& first,
                                                       std::span<const LightOpen> known = {});
// `<persona> = ["<short id>", ...]` lines of TOML (tests/knowledge/light_open.toml); nothing for any other text.
[[nodiscard]] std::optional<std::vector<LightOpen>> parse_light_open(std::string_view text);

// PL10 (release, report): who of the shipped cast nothing in the game reaches yet, one finding for the profiles with no
// verified row, placement or bar, and one for the great foes of the journey (knowledge/foes.toml) no bar of ours
// names. Each names them all: a profile without a number is written in vain until it has one.
[[nodiscard]] std::vector<UnitFinding> lint_reach(std::span<const ContentFile> files, const KnowledgeFiles& k);

// The unlock golden (0006 §9.4; MEM §7.8): per NPC with a knowledge file and fixture state, the open units with their
// block, mode, certainty, effective spoiler, the version given, their id and their text. A character's first section
// is the state `fresh`, in full (without one, the state at which the fewest units are open); each other state lists what
// differs from it (`+` open here and not there, `-` open there and not here), so a file does not hold every line once
// for every state. Made by
// `eldennet-engine golden update --unlock`, read by the reviewer and committed; a later change shows as a diff.
// `only`: the NPCs it covers, by id (empty: every NPC with a knowledge file), so that a test content's golden does
// not move with the shipped content it is laid over.
[[nodiscard]] std::string unlock_golden(const Knowledge& k, std::span<const LintState> states,
                                        std::span<const std::string> only = {});

// The encyclopedia's golden (proposal 0015 §9): each locked text with what opens it and the fixture states at which it
// is open, so that a change of a condition shows as a diff. Made by `eldennet-engine golden update --book`.
[[nodiscard]] std::string book_golden(const Knowledge& k, std::span<const LintState> states);

// The unlock golden as one file per character, so that no one file grows with the roster: the NPCs it covers, sorted
// by id (those with a knowledge file and a profile; `only` as above), and the index that lists their files, one
// `@ <folder>/<npc>.txt` line each under a comment header. Each file is unlock_golden(k, states, {npc}).
[[nodiscard]] std::vector<std::string> unlock_npcs(const Knowledge& k, std::span<const std::string> only = {});
[[nodiscard]] std::string unlock_index(const Knowledge& k, std::string_view folder,
                                       std::span<const std::string> only = {});

}  // namespace en::core
