// The task of one who waits for the Tarnished's answer to a question of the game's, or before their open list (O286;
// proposal 0024 §9): block 11's fourth form, `prompts/dialogue/11_question.j2`, in the place of blocks 10 and 11. They
// say in their own words that there is a choice to make, and what it is; or, when what the Tarnished said gave none of
// the answers, they take it up in a few words and put the choice again. The question and its answers are the game's: in
// memory alone, and left out of every file of ours. Pure.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::core {

inline constexpr std::uint32_t kQuestionCap = 780;     // tokens: a long question and eleven long answers
inline constexpr std::size_t kQuestionBytes = 400;     // of the question's own words: its end is what is asked
inline constexpr std::uint32_t kQuestionWordsLeast = 25, kQuestionWordsMost = 45;

struct QuestionSaid {
  bool tarnished = false;  // else the person
  std::string text;

  friend bool operator==(const QuestionSaid&, const QuestionSaid&) = default;
};

struct QuestionTask {
  bool list = false;                 // their list stands open; else they have asked something
  std::string asks;                  // the question's own words; empty for a list, or when they aren't known
  std::vector<std::string> answers;  // in the window's order
  std::string said;                  // what the Tarnished said that gives none of them; empty: nothing yet
  std::vector<QuestionSaid> talk;    // what the two said since the question came, before `said`, oldest first
  std::uint32_t most = 0;            // words

  friend bool operator==(const QuestionTask&, const QuestionTask&) = default;
};

// `usual` is the person's most words in a reply.
[[nodiscard]] QuestionTask question_task(bool list, std::string_view asks, std::span<const std::string> answers,
                                         std::string_view said, std::span<const QuestionSaid> talk,
                                         std::uint16_t usual);

}  // namespace en::core
