#pragma once
// The light check (DESIGN §10.4; O223, O224; roadmap S7.13.d): a few keys a character, each the word, the short phrase
// or the stem that tells a thing the character must not tell yet. A key fires when a sentence of the character's holds
// it and that turn's own prompt, the Tarnished's lines left out, holds no form of it (WHY§1422, WHY§1424). It is for
// models that leak their own knowledge of the game (C9), and costs a few hashes a sentence where it does not fire.
//
// The keys ship as fingerprints only, as the safety list does (O107), so the data folder spoils nothing
// (lexicon/lightcheck.toml); the plain list stays in the Lore session's sheet (L1), never in the data folder, and the
// tool `eldennet-engine lexicon light` turns it into the shipped file. A key is the forms of one word, one or more,
// written "form|form|form" in the plain list; any of them in the prompt silences them all (L1 §11). A form is one of:
//   - a word or a phrase of at most kLightPhraseWords words, matched whole and in order: SHA-256, in lower-case hex, of
//     kLightDomain followed by its words joined by one space;
//   - a stem, written with a trailing '*' in the plain list, of at least kLightStemMin letters, one word: it matches
//     any word it begins; SHA-256 of kLightStemDomain followed by the stem.
// Words are light_words': lint_words' (lower case, accents stripped, cut at anything but letters, digits and an
// apostrophe inside a word), each losing a trailing possessive ("'s", or a lone apostrophe), so a hyphenated pair is
// two words and a name's possessive is the name. A word or a phrase is met in its plain plural too, one 's' at its end
// (L1 §2). Pure (ARCH §2.3): the check never keeps or reports the text that fired.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/speech_lint.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/llm.hpp"

namespace en::core {

inline constexpr std::string_view kLightDomain = "eldennet.light.v1:";
inline constexpr std::string_view kLightStemDomain = "eldennet.light.stem.v1:";
inline constexpr std::size_t kLightPhraseWords = 3;
inline constexpr std::size_t kLightStemMin = 5;
// The shortest word taken for a plural: "is", "as" and "his" are none.
inline constexpr std::size_t kLightPluralMin = 4;
// A stem is tried at each length from kLightStemMin up to this, or the word's length if shorter.
inline constexpr std::size_t kLightStemMax = 32;

// One character's keys, as fingerprints, each list sorted and none twice. A key of one form is its fingerprint in
// words or stems alone; a key of several forms also has a group, which names each of them.
struct LightKeys {
  std::vector<std::string> words;  // words and phrases
  std::vector<std::string> stems;
  // The keys of two forms or more: each group sorted, the groups sorted, every fingerprint in words or stems and in
  // one group at most.
  std::vector<std::vector<std::string>> groups;
  [[nodiscard]] bool empty() const noexcept { return words.empty() && stems.empty(); }
  // Fingerprints, one a form.
  [[nodiscard]] std::size_t size() const noexcept { return words.size() + stems.size(); }
  // Keys, a group counting once.
  [[nodiscard]] std::size_t keys() const noexcept {
    std::size_t n = size();
    for (const std::vector<std::string>& g : groups) n -= g.empty() ? 0 : g.size() - 1;
    return n;
  }
  bool operator==(const LightKeys&) const = default;
};

// Every character's keys, by persona id: sorted by id, none twice (a vector, so that it moves without throwing on every
// toolchain, as an Expected's value must).
struct LightList {
  std::vector<std::pair<std::string, LightKeys>> personas;
  [[nodiscard]] const LightKeys* of(std::string_view persona) const;
  // Sets a persona's keys, in its place by id, replacing any it had.
  void set(std::string persona, LightKeys keys);
  bool operator==(const LightList&) const = default;
};

// A plain key turned into its fingerprint.
struct LightKey {
  bool stem = false;
  std::string fingerprint;
};

[[nodiscard]] std::vector<std::string> light_words(std::string_view text);

// A plain key ("word", "two words", "stem*") as its fingerprint; nothing when it is not a key: no word, more than
// kLightPhraseWords words, a stem of more than one word or under kLightStemMin letters, or a '*' anywhere but at the
// end. The plain key is taken as written: light_words' form of it must give back the same words.
[[nodiscard]] std::optional<LightKey> light_key(std::string_view plain);

// The fingerprints of `keys` that `text` holds, sorted, none twice (a word's or phrase's, then a stem's, merged).
[[nodiscard]] std::vector<std::string> light_keys_in(std::string_view text, const LightKeys& keys);

// `keys` without the fingerprints in `silenced` (sorted) and without every other form of a key one of them belongs to:
// the keys that may fire this turn.
[[nodiscard]] LightKeys light_without(const LightKeys& keys, std::span<const std::string> silenced);

// What silences a turn's keys: the text of the turn's own prompt, every message, with each line that quotes the
// Tarnished left out (a line that begins kTarnishedQuote, as the templates' quote() writes the Tarnished's words, or a
// memory job's talk line, its id first: `L3 The Tarnished: "..."`), so that the player's own words never silence a key
// (L1 §2, §9). A memory job's checks block is left out too, its kChecksHeader line and the "- " lines under it: each
// check rewords a claim of the Tarnished's, and a kept sentence would carry the key into every later prompt as memory
// (the Lore session's e269). And so is the line on what the Tarnished asked about and the character knows nothing of,
// kUnknownLine: it is there because the player said the name, and says that the character was never told of it. Lines
// are joined by '\n'.
inline constexpr std::string_view kTarnishedQuote = "The Tarnished: \"";
inline constexpr std::string_view kChecksHeader = "CHECKS YOU MAY ATTACH TO A \"said\" KEEPSAKE";  // 05_checks.j2
inline constexpr std::string_view kUnknownLine = "You know nothing of this yourself:";  // dialogue/07_knowledge.j2
[[nodiscard]] std::string light_prompt_text(std::span<const proto::Message> messages);

// The keys of `persona` that may fire in a reply to `messages`: its keys without those the prompt's text silences.
// Nothing when the persona has no keys, or none is left.
[[nodiscard]] std::shared_ptr<const LightKeys> light_for(const LightList& list, std::string_view persona,
                                                         std::span<const proto::Message> messages);

// One catch of the light check, for its call's row on the Requests page (O224; K286 h): the short ids of the keys a
// sentence or line held, each the first kLightShortId hex digits of its fingerprint, sorted, none twice, joined by
// spaces. Never a word: the Lore session alone maps an id back to its key.
inline constexpr std::size_t kLightShortId = 6;
[[nodiscard]] std::string light_catch(std::span<const std::string> fingerprints);

inline constexpr std::int64_t kLightFormat = 1;

// Reads lightcheck.toml (format 1; a table per persona id with `words` and `stems`, fingerprints, 64 lower-case hex
// digits, none twice within a persona, and `groups`, a list of lists of two or more of those fingerprints, none in two
// groups). Errors name a key and an index, never a fingerprint.
[[nodiscard]] proto::Expected<LightList, LexiconError> parse_light(std::string_view text);
// The file parse_light reads, for the build tool: personas by id, fingerprints sorted.
[[nodiscard]] std::string write_light(const LightList& list);

}  // namespace en::core
