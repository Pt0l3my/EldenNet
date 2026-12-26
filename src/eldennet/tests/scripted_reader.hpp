#pragma once
// A devkit's reader of the tests' own behind ReaderProcess: what it was asked, held to the messages' rules, and what it
// is to say.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/shell/devkit.hpp"

namespace en::shell::test {

class Scripted final : public ReaderProcess {
 public:
  Started started = Started::Yes;
  bool takes = true, open = true;
  std::optional<std::uint32_t> code;
  int starts = 0, ends = 0;
  std::vector<dk::messages::Question> asked;
  std::string to_come;

  Started start() override {
    ++starts;
    open = true;
    to_come.clear();
    return started;
  }
  bool give(std::string_view bytes) override {
    namespace msg = dk::messages;
    if (!takes) return false;
    std::array<char, msg::kLengthsBytes> begin{};
    REQUIRE(bytes.size() >= begin.size());
    std::copy_n(bytes.begin(), begin.size(), begin.begin());
    const auto lengths = msg::question_lengths(begin);
    REQUIRE(lengths.has_value());
    auto question = msg::read_question(bytes.substr(begin.size(), lengths->head),
                                       bytes.substr(begin.size() + lengths->head, lengths->body));
    REQUIRE(question.has_value());  // the reader would take it
    asked.push_back(std::move(*question));
    return true;
  }
  bool take(std::string& into) override {
    into += std::exchange(to_come, {});
    return open;
  }
  std::optional<std::uint32_t> end() override {
    ++ends;
    return code;
  }
  void say(const dk::messages::Answer& a) { to_come += dk::messages::bytes_of(a); }
  void ready(std::string label) {
    dk::messages::Ready r;
    r.label = std::move(label);
    r.oodle = dk::messages::Outcome::Ok;
    say(r);
  }
};

}  // namespace en::shell::test
