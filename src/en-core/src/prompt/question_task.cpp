#include "en/core/question_task.hpp"

#include <algorithm>

#include "en/core/taken_task.hpp"  // text_end

namespace en::core {

QuestionTask question_task(bool list, std::string_view asks, std::span<const std::string> answers,
                           std::string_view said, std::span<const QuestionSaid> talk, std::uint16_t usual) {
  QuestionTask t;
  t.list = list;
  t.asks = std::string(text_end(asks, kQuestionBytes));
  t.answers.assign(answers.begin(), answers.end());
  t.said = std::string(said);
  t.talk.assign(talk.begin(), talk.end());
  t.most = std::clamp<std::uint32_t>(usual, kQuestionWordsLeast, kQuestionWordsMost);
  return t;
}

}  // namespace en::core
