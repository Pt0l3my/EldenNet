// The rule for the game's answers (answer_meant.hpp; O286) against tests/answers/said.toml: what players say to a
// question or a list, written by somebody who had not seen the rule. It may leave any line to the model, and takes none
// for an answer that it doesn't give.
#include <doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include <toml.hpp>

#include "../test_files.hpp"
#include "en/core/answer_meant.hpp"

using namespace en::core;
using namespace en::core::test;

TEST_CASE("the answers said: the rule takes no line for an answer it doesn't give, and the plainest it takes") {
  const toml::parse_result parsed = toml::parse(test_file("tests/answers/said.toml"));
  REQUIRE(parsed.succeeded());
  int lines = 0, taken = 0, plain = 0, plain_taken = 0;
  for (const char* kind : {"question", "list"}) {
    const toml::array* sets = parsed.table()[kind].as_array();
    REQUIRE(sets != nullptr);
    for (const toml::node& s : *sets) {
      const toml::table& set = *s.as_table();
      const std::string asks = set["asks"].value_or(std::string());
      std::vector<std::string> answers;
      const toml::array* of = (set["answers"] ? set["answers"] : set["rows"]).as_array();
      REQUIRE(of != nullptr);
      for (const toml::node& a : *of) answers.push_back(a.value_or(std::string()));
      for (const toml::node& n : *set["said"].as_array()) {
        const toml::table& said = *n.as_table();
        const std::string text = said["text"].value_or(std::string());
        const auto means = said["means"].value_or(std::int64_t{-1});
        const bool one_word = said["kind"].value_or(std::string()) == "plain" && text.find(' ') == std::string::npos;
        CAPTURE(asks);
        CAPTURE(text);
        const auto at = answer_meant(text, answers, "", asks);
        if (at) CHECK(static_cast<std::int64_t>(*at) + 1 == means);
        ++lines;
        taken += at ? 1 : 0;
        plain += one_word ? 1 : 0;
        plain_taken += one_word && at ? 1 : 0;
      }
    }
  }
  CHECK(lines >= 148);
  CHECK(taken >= 15);
  CHECK(2 * plain_taken >= plain);
}
