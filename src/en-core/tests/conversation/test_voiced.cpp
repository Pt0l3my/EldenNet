// Pages and sentences of one text (voiced.hpp), with a voice made up here: how long each sentence takes to make and to
// say is the case's, and the clock is its own.
#include <doctest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/voiced.hpp"
#include "fake_voice.hpp"

using namespace en::core;
using en::core::test::Voice;

namespace {

// A text shown page by page with the voice beside it: when each page came up, and when the last had had its time.
struct Show {
  Voice voice;
  en::proto::SpeechId next = 0;
  Voiced v{next, "wren", en::proto::ChrHandle{7}};
  std::vector<std::string> pages;
  Mono reading = 4000;
  Mono now = 10000;
  std::size_t at = 0;
  std::optional<Mono> shown;
  std::vector<Mono> came;
  std::optional<Mono> ended;

  explicit Show(std::vector<std::string> p) : pages(std::move(p)) {}
  Voiced::Share share(std::size_t i) const {
    std::size_t from = 0;
    for (std::size_t k = 0; k < i; ++k) from += solid(pages[k]);
    return {from, from + solid(pages[i])};
  }
  void step() {
    v.told(voice.states(now));
    if (shown && v.over(share(at), *shown, reading, now)) {
      if (at + 1 == pages.size()) {
        if (!ended) ended = now;
      } else if (v.ready(share(at + 1), now)) {
        ++at;
        shown.reset();
      }
    }
    if (!shown && (at > 0 || v.ready(share(0), now))) {
      shown = now;
      came.push_back(now);
      v.up(share(at), now);
    }
    voice.take(v.orders(), now);
    now += 100;
  }
  void run(Mono until = 60000) {
    while (!ended && now < until) step();
  }
};

}  // namespace

TEST_CASE("voiced: a page waits for its sound, stays until it is said, and the next follows") {
  Show s({"The ford is shut. Go by the mill.", "Mind the dog there."});
  s.v.text("The ford is shut.", false);
  s.v.text("The ford is shut. Go by the mill.", false);
  s.v.text("The ford is shut. Go by the mill. Mind the dog there.", true);
  s.run();
  CHECK(s.voice.made == std::vector<std::string>{"The ford is shut.", "Go by the mill.", "Mind the dog there."});
  CHECK(s.voice.played == s.voice.made);
  REQUIRE(s.came.size() == 2);
  CHECK(s.came[0] == 10200);  // as soon as its first sentence is made
  // 14 and 12 letters of 60 ms, then a breath, each to a step of 100 ms.
  const Mono said = s.came[0] + 26 * 60;
  CHECK(s.came[1] >= said + Voiced::kAfterMs - 100);
  CHECK(s.came[1] <= said + Voiced::kAfterMs + 300);
  REQUIRE(s.ended);
  CHECK(*s.ended >= s.came[1] + 16 * 60 + Voiced::kAfterMs - 100);
  CHECK(*s.ended <= s.came[1] + 16 * 60 + Voiced::kAfterMs + 300);
}

TEST_CASE("voiced: a voice slower than the wait is heard on the page that is up, which then waits for its end") {
  Show s({"The ford is shut and will be for a week."});
  s.voice.make_ms = 2500;
  s.v.text("The ford is shut and will be for a week.", true);
  s.run();
  REQUIRE(s.came.size() == 1);
  CHECK(s.came[0] == 10000 + Voiced::kWaitMs);
  CHECK(s.voice.played.size() == 1);
  CHECK(*s.ended >= 10000 + 2500 + 31 * 60);
  // Slower than the reading: the page goes in its own time, and the sentence isn't said after it.
  Show t({"The ford is shut and will be for a week.", "Go by the mill then."});
  t.voice.make_ms = 12000;
  t.v.text("The ford is shut and will be for a week.", false);
  t.v.text("The ford is shut and will be for a week. Go by the mill then.", true);
  t.run();
  REQUIRE(t.came.size() == 2);
  CHECK(t.came[1] - t.came[0] >= 4000);
  CHECK(t.came[1] - t.came[0] <= 4200);  // and no page waits a second time
  CHECK(t.voice.played.empty());
  CHECK(*t.ended - t.came[1] <= 4200);
}

TEST_CASE("voiced: a voice that fails leaves each page to be read") {
  Show s({"The ford is shut.", "Go by the mill."});
  s.voice.fails = true;
  s.v.text("The ford is shut.", false);
  s.v.text("The ford is shut. Go by the mill.", true);
  s.run();
  REQUIRE(s.came.size() == 2);
  CHECK(s.came[0] <= 10100);
  CHECK(s.came[1] - s.came[0] >= 4000);
  CHECK(s.came[1] - s.came[0] <= 4200);
  CHECK(s.voice.played.empty());
}

TEST_CASE("voiced: a sentence that goes on over the page's end turns the page where it stands") {
  Show s({"It was the last winter before the water came and took", "the bridge and the mill with it."});
  s.v.text("It was the last winter before the water came and took the bridge and the mill with it.", true);
  s.run();
  CHECK(s.voice.made.size() == 1);
  CHECK(s.voice.played.size() == 1);
  REQUIRE(s.came.size() == 2);
  const std::size_t first = solid(s.pages[0]), all = first + solid(s.pages[1]);
  CHECK(s.came[1] - s.came[0] >= first * 60);
  CHECK(s.came[1] - s.came[0] <= first * 60 + 500);
  CHECK(*s.ended >= s.came[0] + all * 60 + Voiced::kAfterMs - 100);
}

TEST_CASE("voiced: where a sentence ends") {
  const auto first = [](std::string_view t) { return std::string(t.substr(0, sentence_end(t))); };
  CHECK(first("Traveller. I am no miller, though I know the mill.") == "Traveller.");
  CHECK(first("Aye.") == "Aye.");
  CHECK(first("What?! Say that again.") == "What?!");
  CHECK(first("He said \"no.\" And so it was.") == "He said \"no.\"");
  CHECK(first("\xE2\x80\x9CNo.\xE2\x80\x9D That was all.") == "\xE2\x80\x9CNo.\xE2\x80\x9D");
  CHECK(first("I had... well, a cart. It is gone.") == "I had... well, a cart.");
  CHECK(first("I had\xE2\x80\xA6 well, a cart. It is gone.") == "I had\xE2\x80\xA6 well, a cart.");
  CHECK(first("I had... No. It is gone.") == "I had...");
  CHECK(first("... Aye. It is gone.") == "... Aye.");  // marks alone are said with what follows
  CHECK(first("Ask at St. Wren, by the ford. Go now.") == "Ask at St. Wren, by the ford.");
  CHECK(first("He ran first. Then I.") == "He ran first.");  // a word that ends so is no title
  CHECK(first("It cost 3.5 coins. No more.") == "It cost 3.5 coins.");
  CHECK(first("Ask at St.").empty());
  CHECK(first("The ford is").empty());
  CHECK(first("...").empty());
  CHECK(first("").empty());
}

TEST_CASE("voiced: every sentence is said by itself, however short") {
  Show s({"Aye. The ford is shut."});
  s.v.text("Aye.", false);
  s.v.text("Aye. The ford is shut.", true);
  s.run();
  CHECK(s.voice.made == std::vector<std::string>{"Aye.", "The ford is shut."});
  CHECK(s.voice.played == s.voice.made);
  REQUIRE(s.came.size() == 1);
  CHECK(s.came[0] == 10200);  // up with the first of them, which is made at once
  CHECK(*s.ended >= s.came[0] + 18 * 60 + Voiced::kAfterMs - 100);
  // The whole of a line that is known at once goes the same way, and nothing of it is left out.
  Show t({"Hold, friend. The ford is shut", "since the flood! Go by the mill"});
  t.v.text("Hold, friend. The ford is shut since the flood! Go by the mill", true);
  t.run();
  CHECK(t.voice.made ==
        std::vector<std::string>{"Hold, friend.", "The ford is shut since the flood!", "Go by the mill"});
  CHECK(t.voice.played == t.voice.made);
  CHECK(t.came.size() == 2);
}

TEST_CASE("voiced: a page that ends in no sentence waits a moment for the rest of it") {
  Show s({"Ask at St.", "Wren, by the ford."});
  s.v.text("Ask at St.", false);
  s.step();
  s.step();
  CHECK(s.came.empty());
  CHECK(s.voice.made.empty());
  s.v.text("Ask at St. Wren, by the ford.", true);
  s.run();
  CHECK(s.voice.made == std::vector<std::string>{"Ask at St. Wren, by the ford."});
  CHECK(s.came.size() == 2);
  Show t({"Ask at St."});  // nothing follows in time
  t.v.text("Ask at St.", false);
  t.run(10000 + Voiced::kNextMs);
  CHECK(t.voice.made.empty());
  t.run(12000);
  CHECK(t.voice.made == std::vector<std::string>{"Ask at St."});
  Show u({"Aye."});  // a sentence, if a short one: no wait
  u.v.text("Aye.", false);
  CHECK(u.v.orders().size() == 1);
}

TEST_CASE("voiced: the player goes on: this page falls silent, the next is said") {
  Show s({"The ford is shut and will be for a week.", "Go by the mill then."});
  s.v.text("The ford is shut and will be for a week.", false);
  s.v.text("The ford is shut and will be for a week. Go by the mill then.", true);
  while (s.now < 10900) s.step();
  s.v.skip(s.share(0), s.now);
  s.reading = 100;  // the conversation ends its hold
  s.step();
  CHECK(s.voice.stops == 1);
  s.step();
  s.step();
  REQUIRE(s.came.size() == 2);
  s.reading = 4000;
  s.run();
  CHECK(s.voice.played == std::vector<std::string>{"The ford is shut and will be for a week.", "Go by the mill then."});
  CHECK(*s.ended >= s.came[1] + 16 * 60);
}

TEST_CASE("voiced: held, it falls silent; the page that comes back is said from its beginning") {
  Show s({"The ford is shut and will be for a week."});
  s.v.text("The ford is shut and will be for a week.", true);
  while (s.now < 11000) s.step();
  s.v.hold();
  s.v.hold();  // it stays so
  s.voice.take(s.v.orders(), s.now);
  CHECK(s.voice.stops == 1);
  s.now += 5000;
  s.shown = *s.shown + 5000;
  s.run();
  CHECK(s.voice.played.size() == 2);
  CHECK(*s.ended >= 16000 + 31 * 60);
}

TEST_CASE("voiced: how long a page will be up, once its sound is made, and as long as it is read before") {
  en::proto::SpeechId next = 0;
  Voiced v(next, "test", {});
  const std::string text = "The ford is shut. Go by the mill.";
  v.text(text, true);
  const std::size_t first = solid("The ford is shut."), all = solid(text);
  CHECK(v.takes({0, all}, 4'000) == 4'000);
  std::vector<en::proto::SpeechState> now;
  using At = en::proto::SpeechState::At;
  now.push_back({1 + v.voice(), At::Ready, 1'400, 0});
  now.push_back({2 + v.voice(), At::Making, 0, 0});
  v.told(now);
  CHECK(v.takes({0, first}, 4'000) == 1'400 + Voiced::kAfterMs);
  CHECK(v.takes({0, all}, 4'000) == 4'000);
  now[1] = {2 + v.voice(), At::Ready, 1'600, 0};
  v.told(now);
  CHECK(v.takes({0, all}, 4'000) == 3'000 + Voiced::kAfterMs);
  // A sentence that goes on on the next page: its letters' part of it.
  const std::size_t half = first + (all - first) / 2;
  CHECK(v.takes({0, half}, 4'000) < 3'000);
  CHECK(v.takes({0, half}, 4'000) > 1'400 + Voiced::kAfterMs);
  CHECK(v.takes({half, all}, 4'000) >= Voiced::kLeastMs);
  now[1].at = At::Failed;
  v.told(now);
  CHECK(v.takes({first, all}, 4'000) == 4'000);
}

TEST_CASE("voiced: cut off, the sentence that sounds is the last") {
  Show s({"The ford is shut. Go by the mill, or wait here for a week."});
  s.v.text("The ford is shut.", false);
  s.voice.make_ms = 100;
  while (s.now < 10400) s.step();
  s.v.text("The ford is shut. Go by the mill, or wait here for a week.", false);
  s.v.cut();
  s.v.text("The ford is shut. Go by the mill, or wait here for a week. And more of it.", true);
  s.reading = 300;
  s.run();
  CHECK(s.voice.played == std::vector<std::string>{"The ford is shut."});
  CHECK(*s.ended >= s.came[0] + 14 * 60);
  CHECK(*s.ended <= s.came[0] + 14 * 60 + 600);
}
