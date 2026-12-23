// The speed test of a cloud preset's models (lib/speed.hpp), with the sending made up: no provider, and no clock but
// the tests' own.
#include <doctest.h>

#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "en/llm/config.hpp"
#include "en/proto/llm.hpp"
#include "speed.hpp"

using namespace en;
using nlohmann::json;
using tools::SpeedCall;

namespace {

json pack(std::size_t n) {
  json j = {{"format", "jobpack/1"}, {"defaults", {{"max_tokens", 90}, {"temperature", 0.8}, {"stop", {"\nYou:"}}}}};
  j["items"] = json::array();
  for (std::size_t i = 0; i < n; ++i) {
    j["items"].push_back({{"id", "x"}, {"messages", {{{"role", "user"}, {"content", "line " + std::to_string(i)}}}}});
  }
  return j;
}

SpeedCall timed(std::string slot, std::int64_t first, std::int64_t sentence, std::int64_t total = 0) {
  SpeedCall c;
  c.slot = std::move(slot);
  c.first_ms = first;
  c.sentence_ms = sentence;
  c.total_ms = total;
  if (first < 0) c.error = proto::ErrorClass::FirstTokenTimeout;
  return c;
}

// The time at which a reply that comes in these pieces, 100 ms apart, has its first sentence; -1 while it has none.
std::int64_t sentence_of(const std::vector<std::string>& pieces) {
  std::int64_t now = 0;
  tools::SentenceClock clock([&] { return now; });
  for (const std::string& p : pieces) {
    now += 100;
    clock.on_delta(p);
  }
  return clock.sentence_ms();
}

}  // namespace

TEST_CASE("speed: a pack's items are taken evenly over it, with its sampling, on the slot") {
  const auto items = tools::speed_items(pack(10), proto::kBarkLive, 4);
  REQUIRE(items.size() == 4);
  std::vector<std::string> lines;
  for (const auto& i : items) lines.push_back(i.request.messages.front().joined());
  CHECK(lines == std::vector<std::string>{"line 0", "line 2", "line 5", "line 7"});
  CHECK(items[1].request.slot == proto::kBarkLive);
  CHECK(items[1].request.purpose == proto::Purpose::Reply);
  CHECK(items[1].request.max_tokens == 90);
  CHECK(items[1].request.stop == std::vector<std::string>{"\nYou:"});
  CHECK(tools::speed_items(pack(3), proto::kDialogue, 20).size() == 3);
  CHECK(tools::speed_items(pack(90), proto::kDialogue, 90).size() == tools::kSpeedCountMax);
}

TEST_CASE("speed: a file that is no jobpack is refused, and what is wrong never quotes it") {
  CHECK_THROWS_AS((void)tools::speed_items(json::array(), proto::kDialogue, 5), std::runtime_error);
  CHECK_THROWS_AS((void)tools::speed_items(pack(0), proto::kDialogue, 5), std::runtime_error);
  json odd = pack(2);
  odd["items"][1] = {{"id", "x"}, {"messages", "a secret line"}};
  try {
    (void)tools::speed_items(odd, proto::kDialogue, 5);
    FAIL("taken");
  } catch (const std::runtime_error& e) {
    CHECK(std::string(e.what()) == "item 2 has no messages this tool can read");
  }
}

TEST_CASE("speed: the first sentence ends with the space after its stop, closing marks included") {
  CHECK(sentence_of({"Aye", ".", " Cold", "."}) == 300);
  CHECK(sentence_of({"\"Aye.", "\"", " he"}) == 300);
  CHECK(sentence_of({"Aye.\xE2\x80\x9D", " x"}) == 200);
  CHECK(sentence_of({"It is 3.", "5 leagues", "! ", "x"}) == 300);  // a number's point ends nothing
  CHECK(sentence_of({"... ", "well. ", "x"}) == 200);                // nor do dots before any word
  CHECK(sentence_of({"Aye."}) == -1);                                 // a reply that is one sentence: its own end
}

TEST_CASE("speed: a call keeps times and counts, and whether the second model took over") {
  const auto item = tools::speed_items(pack(1), proto::kDialogue, 1).front();
  std::int64_t now = 5000;
  const SpeedCall won = tools::speed_call(
      item,
      [&](const llm::ChatRequest&, llm::StreamSink* sink) {
        now += 900;
        sink->on_delta("Aye. ");
        now += 300;
        sink->on_delta("Cold.");
        llm::ChatResult r;
        r.model = "b";
        r.first_token = std::chrono::milliseconds(900);
        r.total = std::chrono::milliseconds(1200);
        r.usage.prompt_tokens = 4000;
        r.attempts.resize(2);
        r.attempts[0].model = "a";
        r.attempts[1].model = "b";
        r.attempts[1].http_status = 200;
        return r;
      },
      [&] { return now; });
  CHECK(won.first_ms == 900);
  CHECK(won.sentence_ms == 900);
  CHECK(won.total_ms == 1200);
  CHECK(won.tokens_in == 4000);
  CHECK(won.tokens_out == -1);
  CHECK(won.second_sent);
  CHECK(won.second_won);

  const SpeedCall refused = tools::speed_call(
      item,
      [&](const llm::ChatRequest&, llm::StreamSink*) {
        llm::ChatResult r;
        r.error = proto::ErrorClass::Auth;
        r.model = "a";
        r.attempts.resize(1);
        r.attempts[0].model = "a";
        r.attempts[0].http_status = 401;
        return r;
      },
      [&] { return now; });
  CHECK(refused.first_ms == -1);
  CHECK(refused.sentence_ms == -1);
  CHECK(refused.http_status == 401);
  CHECK_FALSE(refused.second_sent);
  CHECK(tools::speed_stops(refused));
  CHECK_FALSE(tools::speed_stops(won));
  CHECK_FALSE(tools::speed_stops(timed("bark_live", -1, -1)));  // late: the next may not be
}

TEST_CASE("speed: every call counts, one with no answer as the slowest, and each slot is held to its own aims") {
  std::vector<SpeedCall> calls;
  for (int i = 0; i < 18; ++i) calls.push_back(timed("bark_live", 600 + 10 * i, 900, 1000 + 10 * i));
  calls.push_back(timed("bark_live", -1, -1, 3000));  // the time a failed call took is no answer's
  calls.push_back(timed("bark_live", -1, -1, 3000));
  auto s = tools::summarise(calls);
  REQUIRE(s.size() == 1);
  CHECK(s[0].calls == 20);
  CHECK(s[0].answered == 18);
  CHECK(s[0].first_median == 690);
  CHECK(s[0].first_late == 770);
  CHECK(s[0].shown_median == 1090);  // the whole line, which its label shows at once
  CHECK(s[0].shown_late == 1170);
  CHECK(s[0].meets);
  calls.push_back(timed("bark_live", -1, -1, 3000));  // three of twenty-one: the 9 in 10 falls on one
  s = tools::summarise(calls);
  CHECK(s[0].first_late == -1);
  CHECK(s[0].shown_late == -1);
  CHECK_FALSE(s[0].meets);

  std::vector<SpeedCall> shouts = {timed("bark_live", 1500, 1500, 1500), timed("bark_live", 700, 900, 1500),
                                   timed("bark_live", 700, 900, 2500)};
  CHECK(tools::summarise(shouts)[0].meets);
  shouts[2].total_ms = 2501;
  CHECK_FALSE(tools::summarise(shouts)[0].meets);
  shouts[2].total_ms = 2500;
  shouts[1].total_ms = 1501;
  CHECK_FALSE(tools::summarise(shouts)[0].meets);
  shouts[1].total_ms = 1500;
  shouts[0].first_ms = 1501;
  CHECK_FALSE(tools::summarise(shouts)[0].meets);

  std::vector<SpeedCall> replies = {timed("dialogue", 700, 1500, 9000), timed("dialogue", 700, 1600, 9000),
                                    timed("dialogue", 700, 3000, 9000)};
  CHECK(tools::summarise(replies)[0].meets);
  replies[2].sentence_ms = 3001;
  CHECK_FALSE(tools::summarise(replies)[0].meets);
  replies[2].sentence_ms = 1700;
  replies[1].sentence_ms = 1601;
  CHECK_FALSE(tools::summarise(replies)[0].meets);
  CHECK(tools::summarise({}).empty());
}

TEST_CASE("speed: the words and the report hold times, counts and models' names") {
  std::vector<SpeedCall> calls = {timed("dialogue", 700, 1504), timed("bark_live", -1, -1)};
  calls[0].model = "some/model";
  const std::string text = tools::speed_text(tools::summarise(calls));
  CHECK(text.find("Replies: 1 of 1 answered") != std::string::npos);
  CHECK(text.find("first sentence: 1.50 s in the middle") != std::string::npos);
  CHECK(text.find("1.60 s in the middle and 3.00 s for 9 in 10: met") != std::string::npos);
  CHECK(text.find("Answers to a shout: 0 of 1 answered") != std::string::npos);
  CHECK(text.find("first word:     none in the middle") != std::string::npos);
  CHECK(text.find("whole answer:   none in the middle") != std::string::npos);
  CHECK(text.find("within 1.50 s for 9 in 10, and the whole answer") != std::string::npos);
  CHECK(text.find("within 1.50 s in the middle and 2.50 s for 9 in 10: NOT met") != std::string::npos);
  const json j = tools::speed_report(calls, "1.2.3", "cloud-budget");
  CHECK(j["speed"] == 1);
  CHECK(j["calls"].size() == 2);
  CHECK(j["calls"][0]["model"] == "some/model");
  CHECK(j["calls"][1]["first_ms"].is_null());
  CHECK(j["calls"][1]["error"].is_string());
  CHECK(j["summary"][0]["meets"] == true);
}

TEST_CASE("speed: the shipped preset stands on its own with a key asked for, which no text of it holds") {
  std::vector<std::string> asked;
  const llm::Config c = tools::speed_config(llm::shipped_models(), "cloud-budget", [&](const std::string& provider) {
    asked.push_back(provider);
    return llm::Secret("typed-key");
  });
  CHECK(asked == std::vector<std::string>{"openrouter"});
  REQUIRE(c.providers.size() == 1);
  REQUIRE(c.providers[0].key);
  CHECK(c.providers[0].key->reveal() == "typed-key");
  CHECK(c.providers[0].key_ref == "env:openrouter");
  CHECK(c.preset == "cloud-budget");
  const llm::Config none =
      tools::speed_config(llm::shipped_models(), "cloud-budget", [](const std::string&) { return llm::Secret(); });
  CHECK_FALSE(none.providers.at(0).keys_resolved());
  CHECK_THROWS_AS(
      (void)tools::speed_config(llm::shipped_models(), "no-such", [](const std::string&) { return llm::Secret(); }),
      llm::ConfigError);
}
