// The reader's answer about a talk's next lines (devkit/child/next.hpp), out of arbitrary bytes for the script: the
// messages' own rules hold for it, or whoever asked would end the talk with the reader.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>

#include "en/dk/messages.hpp"
#include "en/dk/talk.hpp"
#include "next.hpp"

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
  messages::Lines question;
  question.id = 1, question.talk = 7;
  question.on = {3, 700, 1'000'001}, question.off = {2, 701};
  question.known = {{1, 1}, {57, 0}};
  for (const bool chosen : {false, true}) {
    if (chosen) question.chosen = {1, 2};
    const messages::Answer answer = child::lines_of(*talk, 7, question);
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
