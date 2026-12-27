// A list of steps on its way into the game's picture (steps_view.hpp): the words there and back, and the section.
#include <doctest.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>

#include "en/proto/steps_view.hpp"

namespace st = en::proto::steps;

namespace {

st::View sample() {
  st::View v;
  v.heading = "EldenNet: step 2 of 4";
  v.rows = {{"Look round", "0:12", st::Sign::Done},
            {"The menu", "0:42", st::Sign::Now},
            {"Another", "", st::Sign::Later},
            {"The end", "", st::Sign::Later}};
  v.words = {"Where: anywhere", "Press F5. Then look."};
  v.brief = "Press F5. Then look.";
  v.keys = {"As it should be: Pause", "Went wrong: F10"};
  v.note = "To write a note: press Scroll Lock.";
  return v;
}

std::unique_ptr<st::Share> section() {
  auto s = std::make_unique<st::Share>();
  st::prepare(*s, 7);
  return s;
}

}  // namespace

TEST_CASE("steps view: the words there and back") {
  const st::View v = sample();
  CHECK(st::from_text(st::to_text(v)) == v);
  st::View signs = v;
  signs.rows[0].sign = st::Sign::Wrong;
  signs.rows[2].sign = st::Sign::Skipped;
  CHECK(st::from_text(st::to_text(signs)) == signs);
  // A line break or a tab inside a part is a space: it can't begin another part.
  st::View broken = v;
  broken.words = {"one\nRnow\ttwo"};
  broken.rows[1].title = "a\tb\nc";
  const st::View back = st::from_text(st::to_text(broken));
  CHECK(back.words == std::vector<std::string>{"one Rnow two"});
  CHECK(back.rows.size() == 4);
  CHECK(back.rows[1].title == "a b c");
}

TEST_CASE("steps view: a note as it stands, what was gathered, a question, a word and the side") {
  st::View v = sample();
  v.rows[0].said = "Got it.";
  v.question = "Step 1 was not gathered: what did you see?";
  v.said = "Picture kept.";
  v.left = true;
  st::Typing t;
  t.heading = "A note. Enter keeps it, Escape drops it.";
  t.lines = {"The first", "", " and\xC3\xA9 third", ""};
  t.from = {0, 4};
  t.to = {2, 5};
  t.live = true;
  v.typing = t;
  CHECK(st::from_text(st::to_text(v)) == v);
  // No word yet is one empty line, and the field without the keys is told too.
  v.typing->lines = {""};
  v.typing->from = v.typing->to = {};
  v.typing->live = false;
  CHECK(st::from_text(st::to_text(v)) == v);
  // The words can't begin another part, and a list too long for the section keeps the box, which comes first.
  v.typing->lines = {"one\nRnow\ttwo"};
  for (int i = 0; i < 400; ++i) v.rows.push_back({std::string(60, 'x'), "0:00", st::Sign::Later});
  const st::View back = st::from_text(st::to_text(v));
  REQUIRE(back.typing);
  CHECK(back.typing->lines == std::vector<std::string>{"one Rnow two"});
  CHECK(back.left);
  // Without a step there is still something to draw: the box, or a word.
  CHECK(st::View{}.empty());
  st::View alone;
  alone.said = "Picture kept.";
  CHECK_FALSE(alone.empty());
  alone = {};
  alone.typing = t;
  CHECK_FALSE(alone.empty());
  CHECK(st::from_text(st::to_text(alone)) == alone);
  // A box that isn't whole is none, and its lines are nobody's.
  for (const char* const bad : {"Hh\nT\nL.x\n", "Hh\nT1\nL.x\n", "Hh\nT1 1 2 3\tA\nL.x\n", "Hh\nT2 0 0 0 0\tA\nL.x\n",
                                "Hh\nT1 0 x 0 0\tA\nL.x\n", "Hh\nL.x\n", "Hh\nT1 0 0 0 99999999999\tA\n"}) {
    CAPTURE(bad);
    CHECK_FALSE(st::from_text(bad).typing);
    CHECK(st::from_text(bad).heading == "h");
  }
}

TEST_CASE("steps view: any text is taken") {
  CHECK(st::from_text("").empty());
  CHECK(st::from_text("\n\n\nX\nR\nRx\tno\nRn no tab\n").empty());
  const st::View v = st::from_text("Hhead\nRn0:01\tone");
  CHECK(v.heading == "head");
  REQUIRE(v.rows.size() == 1);
  CHECK(v.rows[0] == st::Row{"one", "0:01", st::Sign::Now});
  // Far too long a list is cut at a line's end, and what is there is whole.
  st::View far = sample();
  for (int i = 0; i < 400; ++i) far.rows.push_back({std::string(60, 'x'), "0:00", st::Sign::Later});
  const std::string text = st::to_text(far);
  CHECK(text.size() <= st::kTextMax);
  CHECK(text.back() == '\n');
  CHECK(st::from_text(text).rows.back().title == std::string(60, 'x'));
}

TEST_CASE("steps view: the section gives each text once") {
  const auto s = section();
  CHECK(st::valid(*s));
  std::uint32_t seen = 0;
  CHECK_FALSE(st::take(*s, seen));  // nothing written yet
  st::put(*s, "Rn\tone");
  CHECK(st::take(*s, seen) == "Rn\tone");
  CHECK_FALSE(st::take(*s, seen));
  st::put(*s, "");  // a shorter text, and none at all, leave nothing of the longer one
  CHECK(st::take(*s, seen) == "");
  st::put(*s, std::string(st::kTextMax + 9, 'a'));
  CHECK(st::take(*s, seen)->size() == st::kTextMax);
  s->turn.store(s->turn.load() + 1);  // a writer in the middle of its work
  CHECK_FALSE(st::take(*s, seen));
  s->magic.store(0);
  CHECK_FALSE(st::valid(*s));
}

TEST_CASE("steps view: a text is never a mixture of two") {
  const auto s = section();
  std::atomic<bool> stop{false};
  std::thread writer([&] {
    for (int i = 0; i < 20000; ++i) st::put(*s, std::string(300 + (i % 2) * 300, i % 2 != 0 ? 'b' : 'a'));
    stop.store(true);
  });
  std::uint32_t seen = 0;
  int mixed = 0;
  while (!stop.load()) {
    if (const auto text = st::take(*s, seen)) {
      const char c = text->front();
      if (text->size() != (c == 'b' ? 600u : 300u) || text->find_first_not_of(c) != std::string::npos) ++mixed;
    }
  }
  writer.join();
  CHECK(mixed == 0);
}

TEST_CASE("steps view: in the picture while its frames come") {
  const auto s = section();
  CHECK_FALSE(st::in_picture(*s, 500));  // no frame yet
  s->drawn_ms.store(10'000);
  CHECK(st::in_picture(*s, 10'000));
  CHECK(st::in_picture(*s, 10'000 + st::kFreshMs));
  CHECK_FALSE(st::in_picture(*s, 10'001 + st::kFreshMs));
}
