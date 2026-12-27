// What a person's own list holds (talk_rows.hpp; proposal 0024 §3; O285): the entries as they are told.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/talk_rows.hpp"

using namespace en;
using namespace en::core;
using Leads = TalkRow::Leads;

namespace {

const std::vector<TalkRow> kLampwright = {{1, "See the\nlamps ", Leads::Shop},
                                          {2, "Ask after the ford", Leads::Talk},
                                          {9, "Go on your way", Leads::Leave}};

}  // namespace

TEST_CASE("the entries of a list as they are told: on one line, each once, and none that only takes leave") {
  std::vector<TalkRow> rows = kLampwright;
  rows.push_back({3, " \n", Leads::Talk});
  rows.push_back({4, "Ask after  the ford", Leads::Talk});
  rows.push_back({5, std::string(kTalkRowBytes + 1, 'a'), Leads::Unknown});
  rows.push_back({6, std::string(kTalkRowBytes, 'a'), Leads::Unknown});
  const std::vector<TalkRow> out = offered(rows);
  REQUIRE(out.size() == 3);
  CHECK(out[0] == TalkRow{1, "See the lamps", Leads::Shop});
  CHECK(out[1] == TalkRow{2, "Ask after the ford", Leads::Talk});
  CHECK(out[2].entry == 6);

  std::vector<TalkRow> many;
  for (int i = 0; i < 40; ++i) many.push_back({i, "entry " + std::to_string(i), Leads::Talk});
  CHECK(offered(many).size() == kTalkRowsMost);
}
