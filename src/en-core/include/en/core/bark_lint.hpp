#pragma once
// The rules one bark line of a card is held to, line by line (NPC §4.4's seed rules 1 to 8, §9.5's validation steps 2,
// 4, 6, 7, 8 and 11): the seed lint (cards.cpp) and the pools' validation (bark_pool.hpp) both call it, so a seed and a
// generated line answer to the same words. What only one of them asks stays with it: the seed lint's count of the
// Tarnished per key, its hard lists as written and its repeats; the pools' sanitizer, hard lint, player name, meta text,
// share of the Tarnished and near-duplicates. Pure.
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/cards.hpp"

namespace en::core {

enum class BarkRule : std::uint8_t {
  Gendered,    // rule 1, step 6: a gendered word
  Amnesia,     // rule 2, step 6: what implies an earlier meeting
  Tarnished,   // rule 3, step 11: names the Tarnished where the line may serve another opponent or the own side
  ProperNoun,  // rule 4, step 4: a proper noun the card's lexicon does not hold
  Coined,      // rule 5, step 8: a word of the signature list
  Words,       // rule 6, step 2: more than bark_words_max words
  Bytes,       // rule 6, step 2: more than 120 bytes
  Sentences,   // rule 6, step 2: more than two sentences, or four scraps of the broken register
  Context,     // rule 7, step 7: a time, daylight, weather or place word the line's key does not allow
  Greeting,    // rule 8: a friendly greeting outside `greet_npc`
};
inline constexpr std::size_t kBarkLineMaxBytes = 120;
inline constexpr std::size_t kBarkSentencesMax = 2;
// The broken register speaks in scraps of a word or three (its preset; Q9: ten good lines of six and seven words were
// refused for their full stops): four of them are still one breath, within the card's words.
inline constexpr std::size_t kBarkScrapsMax = 4;

// The seed lint's words for a rule, "(seed rule n)" included.
[[nodiscard]] const char* seed_message(BarkRule r) noexcept;
// "gendered", "amnesia", ...: a rule's short name, for the pools' notes.
[[nodiscard]] const char* to_string(BarkRule r) noexcept;

// What a line's key allows beside the card (rules 3, 7 and 8).
struct BarkKey {
  std::string_view trigger;         // the key's trigger: `greet_npc` may greet
  bool names_tarnished_ok = false;  // whether the line may name the Tarnished
  // The words that fit the key's time and weather buckets (context_words.toml's [bucket]); null where the bucket is
  // `-`, as every seed's: then no time, daylight or weather word passes but the card's exemptions.
  const std::vector<LexiconEntry>* time = nullptr;
  const std::vector<LexiconEntry>* weather = nullptr;
  std::uint8_t words_max = 0;  // the line's own bound of words; 0: the card's
  // The lint words of the line it answers (a call-out's reply): a place the other named is not one the speaker makes
  // up. Never the hour or the sky, which the buckets above hold as they are.
  const std::vector<std::string>* heard = nullptr;
};

class BarkLint {
 public:
  BarkLint(const Card& card, const SeedWords& words);

  // The rules `line` breaks, each once, in the order above.
  [[nodiscard]] std::vector<BarkRule> check(std::string_view line, const BarkKey& key) const;
  // Rule 1 alone, for a card's other fields.
  [[nodiscard]] bool gendered(std::string_view text) const;
  // Whether lint words name the Tarnished ("tarnished", or "tarnished'" begun: the Tarnished's).
  [[nodiscard]] static bool names_tarnished(const std::vector<std::string>& words);

 private:
  [[nodiscard]] bool proper_nouns_ok(std::string_view line) const;
  [[nodiscard]] bool context_ok(const std::vector<std::string>& words, const BarkKey& key) const;

  const Card& card_;
  const SeedWords& words_;
  std::vector<LexiconEntry> gendered_, amnesia_, greetings_;
  std::set<std::string, std::less<>> lexicon_words_;
  const std::vector<LexiconEntry>* exempt_ = nullptr;
  const std::vector<LexiconEntry>* base_exempt_ = nullptr;  // a character's base card's
  std::vector<std::string> ground_;                         // a character's `home`, in words; empty for a card
};

// A word or phrase as a lexicon entry: a last word ending in '*' matches any word it begins.
[[nodiscard]] LexiconEntry lexicon_entry(std::string_view text);
// The words of `text` (lint_words) joined by one space: what dedupe compares.
[[nodiscard]] std::string normalised_line(std::string_view text);
// Sentences as rule 6 counts them: one, and one more for each '.', '!', '?' or ellipsis followed by a space and a
// capital. A cry of one word at the line's start or its end ("Ha!") is none of them, once a line: of 768 lines a model
// wrote, 31 of the 36 refused for a third sentence were two short ones and such a cry (Lore, 2026-12-26).
[[nodiscard]] std::size_t bark_sentences(std::string_view line);
// Words as rule 6 counts them: runs of characters between spaces.
[[nodiscard]] std::size_t bark_words(std::string_view line);

}  // namespace en::core
