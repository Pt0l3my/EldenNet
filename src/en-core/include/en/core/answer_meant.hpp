// Which answer of the game's own list or question the Tarnished's words give, where a rule can tell (proposal 0024 §9;
// O286): an answer's own words, its number, or a plain yes or no where one answer agrees and the other refuses.
// Everything else is the model's to match (answer_call), and what fits no answer brings the question back.
//
// A choice can settle a quest for good, so the rules take a line only where the whole of it says so: "Yes, but who are
// you?" is no yes. The words are English; a line in another language goes to the model.
#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "en/core/content.hpp"
#include "en/proto/llm.hpp"

namespace en::core {

inline constexpr std::string_view kAnswerTask = "game_answer";
inline constexpr std::string_view kAnswerTemplate = "prompts/decisions/30_game_answer.j2";
inline constexpr std::string_view kNoAnswerKey = "none";
inline constexpr std::size_t kAnswerOptionsMost = 11;  // and "none": a decision's twelve

// The place of the answer that `line` gives, by rule. `name` is the asker's, which a line may address. `asks` is the
// question's own words, empty for a list: a yes to "You won't tell her?" may mean either, so that is the model's.
[[nodiscard]] std::optional<std::size_t> answer_meant(std::string_view line, std::span<const std::string> answers,
                                                      std::string_view name, std::string_view asks);

// The answer whose own words the line has, and beside them nothing but that it is chosen ("I'd like to sell"): none by
// a number or by a yes or no, for where nothing was asked.
[[nodiscard]] std::optional<std::size_t> words_meant(std::string_view line, std::span<const std::string> answers,
                                                     std::string_view name);

// The matching by a model: which of the answers the line gives, by its number from 1, or "none", which is the rule too.
// `asks` is the question's own words; empty for a list.
[[nodiscard]] proto::DecisionCall answer_call(std::string_view asks, std::span<const std::string> answers,
                                              std::string_view line, std::span<const ContentFile> files);
// The place that a pick's key names; none for "none" and for a key that is no answer's.
[[nodiscard]] std::optional<std::size_t> answer_of(std::string_view key, std::size_t answers) noexcept;

}  // namespace en::core
