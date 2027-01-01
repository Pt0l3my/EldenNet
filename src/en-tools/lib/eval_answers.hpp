#pragma once
// Which answer of the game's a line gives, outside the game (proposal 0024 §9; O286): invented questions and lists,
// what players say to them, and the answer each line comes to, written before the rule or the models were seen. The
// lines that the rule settles (answer_meant) are left out, as the game leaves them out. Each of the rest is asked with
// the core's own answer_call, exported as an item of a Jobrunner jobpack at the `decisions` slot's temperature, and the
// key that comes back is read as the decision client reads a plain answer. A choice can settle a quest for good, so the
// count keeps a wrong choice apart from a line put back to the player.
//
// The set (tests/answers/said.toml):
//
//   schema = 1
//   name = "said"
//   kind = "answers"
//   pack = "v124-which-answer"             # the jobpack: a slug of at most 40 characters
//   [[question]]                           # or [[list]], with `rows` for `answers` and no `asks`
//   code = "letter"                        # in the item's id, <set>-<code>-<the line's number>: 1 to 8 of a-z and 0-9
//   asks = "Would you carry this letter to the ferry for me?"
//   answers = ["Yes", "No"]
//   said = [{ text = "sure", means = 1, kind = "own" }]   # means 0: no answer is given; `unsure`: counted apart
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/expected.hpp"
#include "en/proto/llm.hpp"
#include "eval_x1.hpp"

namespace en::tools {

// The answer in few words; in words of their own; with a word of another answer in it; a no that means to comfort; a
// choice put as a question; then what gives none: put off, unsure, on a condition, a question, talk of other things.
inline constexpr std::array<std::string_view, 10> kAnswerKinds = {"plain", "own",   "turn", "gentle", "request",
                                                                  "late",  "doubt", "if",   "ask",    "other"};

struct AnswerLine {
  std::string code;  // "letter-03": the question's, and the line's number from 1
  std::string text, kind;
  std::size_t means = 0;  // the answer, from 1; 0: none
  bool unsure = false;
  std::size_t of = 0;  // its question's place in the set
};
struct AnswerQuestion {
  std::string code, asks;  // `asks` empty: a list
  std::vector<std::string> answers;
};
struct AnswerSet {
  std::string name, pack;
  std::vector<AnswerQuestion> questions;
  std::vector<AnswerLine> lines;
};

[[nodiscard]] bool is_answer_set(std::string_view text);
[[nodiscard]] proto::Expected<AnswerSet, std::string> parse_answer_set(std::string_view text);

struct AnswerAsks {
  std::vector<proto::DecisionCall> calls;  // as `items`
  std::vector<std::size_t> lines;          // each item's line in the set
  std::vector<X1Item> items;
  std::size_t by_rule = 0, rule_wrong = 0;  // the lines the rule took, and those it took for another answer
};
[[nodiscard]] proto::Expected<AnswerAsks, std::string> build_answer_asks(const AnswerSet& set);
[[nodiscard]] proto::Expected<X1Jobpack, std::string> answer_jobpack(const AnswerSet& set, const AnswerAsks& asks);

struct AnswerResult {
  nlohmann::json summary;  // numbers and the lines' codes
  std::string printed;     // the same, for standard output, with the models' bounded names
};
[[nodiscard]] AnswerResult answer_result(const AnswerSet& set, const AnswerAsks& asks, const X1Import& import);

}  // namespace en::tools
