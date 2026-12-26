#pragma once
// Bark pools, part (a) of S13.2.a slice 9 (NPC §9.5; DESIGN §9.3; P3 §6.3): a pool key, a generated batch's
// validation, the reply's form and the job's prompt. Pure. The store is pools.sqlite (en-store, part b), the core's
// cache and the job are pool_path.hpp (parts b and c), and the page comes with part (d).
//
// Validation holds each line of a batch to NPC §9.5's eleven steps, in that order:
//   1 the sanitizer's steps 0 to 6 (speech.hpp), whose cleaned text is what the other steps read and what is kept; a
//     line the sanitizer finds model text in (reasoning, a trailer, a run-on, a Recall line) is meta text (step 9);
//   2, 4, 6, 7, 8, 11 the card's rules, as its seeds' (bark_lint.hpp), the key deciding rules 3 and 7: a `vs:other` key
//     or `greet_npc` never names the Tarnished, an idle key's time and weather buckets allow their words, and a
//     frostbite status key allows "frost" and "frosty" (the Lore session's sheet G1);
//   3 the lint's hard lists (hard_hit) at the player's safety level, and for a persona's key the light check's keys
//     its prompt left live (O224: hard, light, after safety and before the rest);
//   5 not the Tarnished's name as the game shows it, whole or any of its words of four letters or more, and
//     "Tarnished" in at most a quarter of the accepted lines (the later ones go);
//   9 no meta text: JSON or markup characters left, an enumerator or a list marker at the start, the words "bark",
//     "json", "npc" or "prompt", or "line" or "lines" followed by a colon or a number ("Hold the line!" passes);
//   10 no line the key holds, a seed of the key's trigger or an earlier line of the batch holds, after normalisation,
//     and none whose word set is that near one of them (Jaccard >= 0.8).
// A batch is accepted when at least 8 of its lines pass; the accepted lines are kept in the reply's order.
//
// Step 4's second clause, a sentence-initial capital being a common English word from a bundled list, waits for that
// list (a licence-checked source, WHY§1384): until then a capital at a sentence's start is not checked, as in the seeds,
// and the signature list (rule 5) is what catches a coined name there.
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/bark_lint.hpp"
#include "en/core/cards.hpp"
#include "en/core/content.hpp"
#include "en/core/speech.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/llm.hpp"

namespace en::core {

struct LightKeys;

inline constexpr std::size_t kPoolBatchLines = 16;     // asked of each job
inline constexpr std::size_t kPoolBatchAcceptMin = 8;  // a batch's least passing lines
inline constexpr std::size_t kPoolKeyLinesMax = 16;    // generated lines served per key
inline constexpr std::size_t kPoolRecentLines = 6;     // the key's latest lines the prompt shows
inline constexpr std::string_view kPoolFolder = "prompts/pool";

// `{card}@{card_hash}/{variant}/{trigger}/{ctx}`: a combat trigger's ctx is its opponent bucket (`vs:tarnished` or
// `vs:other`); idle's is `{region}:{time}:{weather}`, each `-` when not known; `answer:{t}` and the status keys carry
// their detail after a colon in the trigger. A card's key only: persona and character keys come with their pools.
struct PoolKey {
  std::string card;
  std::string card_hash;
  std::string variant;
  std::string trigger;
  std::string ctx;

  [[nodiscard]] std::string text() const;
  // Nothing unless the text has the form above, with no part empty and no '/' or '@' inside a part.
  [[nodiscard]] static std::optional<PoolKey> parse(std::string_view text);
  // The trigger without its detail: "answer" for "answer:ally_fell", the seeds' key.
  [[nodiscard]] std::string_view base() const noexcept;
  // What follows the trigger's colon; empty without one.
  [[nodiscard]] std::string_view detail() const noexcept;
  [[nodiscard]] bool vs_other() const noexcept { return ctx == "vs:other"; }
  // A status key's detail in lower case with its letters and digits only ("scarletrot" of "status_foe:ScarletRot");
  // empty for every other key.
  [[nodiscard]] std::string status() const;
  // An idle key's buckets ("-" when not known, and for every other key).
  [[nodiscard]] std::string_view region() const noexcept;
  [[nodiscard]] std::string_view time() const noexcept;
  [[nodiscard]] std::string_view weather() const noexcept;

  friend bool operator==(const PoolKey&, const PoolKey&) = default;
};

enum class PoolReject : std::uint8_t {
  Empty,          // step 1: nothing left after the sanitizer
  Rule,           // a card rule (PoolRejection::rule)
  Hard,           // step 3 (PoolRejection::hard)
  PlayerName,     // step 5
  TarnishedShare, // step 5: past a quarter of the accepted lines
  Meta,           // step 9
  Duplicate,      // step 10
  NearDuplicate,  // step 10
  SameStart,      // step 10: it begins with the same two words as a line of its batch
  QuestionShare,  // past a quarter of the accepted lines
  ThirdPerson,    // said to the Tarnished, and of them as of someone else (of_the_tarnished)
};
// Whether a line speaks of the Tarnished as of someone not there: "the Tarnished", "this Tarnished", "that Tarnished", or
// the bare word with a verb of the third person after it ("Tarnished hits hard"). Said to their face it is "Tarnished"
// alone (Lore's V15). "Tarnished, this ends here" and "Tarnished blood" are no such lines.
[[nodiscard]] bool of_the_tarnished(std::string_view text);
[[nodiscard]] const char* to_string(PoolReject v) noexcept;  // "empty", "rule", "hard", ...

struct PoolRejection {
  std::size_t index = 0;  // in the reply's lines
  PoolReject why = PoolReject::Rule;
  std::optional<BarkRule> rule;  // the first card rule it breaks
  std::optional<HardList> hard;

  friend bool operator==(const PoolRejection&, const PoolRejection&) = default;
};

struct PoolBatch {
  std::vector<std::string> accepted;  // sanitized, in the reply's order
  std::vector<PoolRejection> rejected;

  [[nodiscard]] bool ok() const noexcept { return accepted.size() >= kPoolBatchAcceptMin; }
};

// What validation reads beside the key and the lines.
struct PoolChecks {
  const Card* card = nullptr;            // the key's card (required)
  const SeedWords* words = nullptr;      // the context words, the buckets and the signature list (required)
  const Lexicon* lexicon = nullptr;      // the hard lists (required)
  const Sanitizer* sanitizer = nullptr;  // step 1 (required)
  Safety safety = Safety::Faithful;
  std::span<const std::string> player_names;  // the Tarnished's name as the game shows it
  std::span<const std::string> key_lines;     // the key's kept lines
  const LightKeys* light = nullptr;           // a persona's keys its prompt left live (light_for); null: none
  // One line said to the Tarnished (a call-out's reply, callout.hpp): it may name them, whatever step 5's share says,
  // and has a bound of words of its own (0: the card's).
  bool alone = false;
  std::uint8_t words_max = 0;
  std::string_view heard;  // the line it answers, whose places it may take up (bark_lint.hpp); empty: none
};

[[nodiscard]] PoolBatch validate_pool_batch(const PoolKey& key, std::span<const std::string> lines,
                                            const PoolChecks& checks);

// The reply's schema, {"lines": [strings]}, asked as json_schema where the provider takes one.
[[nodiscard]] nlohmann::json pool_schema();
// The lines of a reply: the object (or the last balanced {...} in the text) and its `lines`, a list's strings in order,
// at most twice kPoolBatchLines; a bare list of strings is read too. Nothing when neither is there.
[[nodiscard]] std::optional<std::vector<std::string>> parse_pool_reply(std::string_view text);

// A retry's reminder (NPC §9.5: one retry, told what the first batch missed), in our words: what most of the refused
// lines broke, or the reply's form when nothing could be read from it (`batch` null).
[[nodiscard]] std::string pool_reminder(const PoolBatch* batch);

struct PoolPromptInput {
  const Card* card = nullptr;  // required
  std::uint8_t variant = 0;    // the card's variant, by index (a persona's card: its stage's)
  // A persona's card's persona (part e), whose block replaces the card's: who it is, its temper and voice, its
  // instructions and the stage's road (Persona::resolved at that stage), and in a `vs:other` key its companion layer.
  const Persona* persona = nullptr;
  PoolKey key;
  std::span<const std::string> recent;  // the key's latest lines, oldest first: the last kPoolRecentLines are shown
  std::string_view reminder;            // a retry's line on what the first batch missed; empty on the first try
  // One line, for a fight as it goes, in place of a batch (fight_lines.hpp's fight_messages): what the task reads beside
  // the moment (`shape`, `may_name`, `state`, `near`, `just_now`, `ring`), and `recent` is what was said in the fight.
  const nlohmann::json* one = nullptr;
};

// The card's part of a prompt's context, as prompts/pool/01_frame.j2 reads it: "card", "variant" and "register", and
// "persona" with every key empty. A live line's prompt (live_lines.hpp) takes the same frame, so both share one cached
// prefix.
[[nodiscard]] nlohmann::json card_context(const Card& card, std::uint8_t variant);
// The messages a prompts folder renders to (`files`: path and text); an error when the folder is missing or fails.
[[nodiscard]] proto::Expected<std::vector<proto::Message>, std::string> prompt_messages(
    std::map<std::string, std::string> files, std::string_view folder, const nlohmann::json& context);

// The job's messages from prompts/pool/ (our own words): the shared frame and the card's block as the system message,
// cached per card variant; the trigger in words, the key's buckets, its latest lines and the task as the user's. A
// persona's card has the persona's block instead (`persona.name` set), with no hostility clause (NPC §9.11).
[[nodiscard]] proto::Expected<std::vector<proto::Message>, std::string> pool_messages(std::span<const ContentFile> files,
                                                                                     const PoolPromptInput& in);

}  // namespace en::core
