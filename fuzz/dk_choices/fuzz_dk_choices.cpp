// The reader's answer about a person's lists (devkit/child/choices.hpp), out of arbitrary bytes for the script: the
// messages' own rules hold for it, or whoever asked would end the talk with the reader. And no words but those of
// the rows and boxes that it tells of are looked up, each once at most.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "choices.hpp"
#include "en/dk/messages.hpp"
#include "en/dk/talk.hpp"

namespace {

void check(bool right) {
  if (!right) std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  using namespace en::dk;
  constexpr TalkLimits kLimits{.max_machines = 64, .max_states = 512, .max_branches = 1024, .max_calls = 1024};
  const auto talk = Talk::open(std::as_bytes(std::span(data, size)), kLimits);
  if (!talk) return 0;
  messages::Choices question;
  question.id = 1, question.talk = 7;
  for (const bool told : {false, true}) {
    if (told) question.on = {3, 700}, question.off = {2, 701}, question.known = {{16, 1}, {57, 0}};
    std::size_t looked_up = 0;
    const messages::ChoicesFound found = child::choices_of(*talk, 7, question, [&](std::int32_t text) -> std::optional<std::string> {
      ++looked_up;
      if (text % 3 == 0) return std::nullopt;
      return std::string(text % 3 == 1 ? 6 : messages::kMostRowWords + 1, 'x');
    });
    std::size_t may = 0;
    for (const auto& list : found.lists) {
      may += list.says.has_value();
      for (const auto& row : list.rows) may += row.text.has_value();
    }
    check(looked_up <= may);
    const messages::Answer answer = found;
    const std::string bytes = messages::bytes_of(answer);
    std::array<char, messages::kLengthsBytes> begin{};
    std::copy_n(bytes.begin(), begin.size(), begin.begin());
    const auto lengths = messages::answer_lengths(begin);
    check(lengths && begin.size() + lengths->head + lengths->body == bytes.size());
    const auto back = messages::read_answer(std::string_view(bytes).substr(begin.size(), lengths->head),
                                            std::string_view(bytes).substr(begin.size() + lengths->head));
    check(back && *back == answer);
  }
  return 0;
}
