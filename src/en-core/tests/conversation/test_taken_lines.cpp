// The game's own talk in the person's own words, as it is carried out (taken_lines.hpp, talk_watch.hpp; O267; proposal
// 0018): how a talk is known without its subtitle, what the reader and the model are asked for, how an answer is held
// against the passage, how a version is shown, spoken and cut, a choice told by the line behind it, and the dry way,
// which shows nothing. Every line and name here is invented.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "../conversation/fake_voice.hpp"
#include "en/core/stubs.hpp"
#include "en/core/taken_lines.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr proto::ChrHandle kFerryman{0x700}, kStranger{0x800};

GameLine line(std::uint32_t id, std::string text) { return GameLine{id, std::move(text)}; }

const std::vector<GameLine> kOpening = {line(11, "The bridge at Harrow Ford is down."),
                                        line(12, "Go by the reeds, and go by day.")};
const std::vector<GameLine> kToll = {line(21, "The toll at Harrow Ford is three candles.")};
const std::vector<GameLine> kBrother = {line(31, "My brother Osric kept the ferry before me.")};

const std::string kTold = "Harrow Ford has no bridge now, it is down. Go through the reeds, and by day.";
const std::string kTollTold = "Three candles, that is the toll at Harrow Ford.";

struct Ferry {
  Persona who;
  stubs::StubSpeech speech;
  SpeechParts parts = speech.parts();
  proto::WorldSnapshot s;
  TakenLines lines;
  TakenWay way = TakenWay::Over;
  bool allowed = true, page_free = true;
  Mono now = 10'000;
  std::optional<proto::UiEvent> ui;
  std::optional<proto::LlmEvent> llm;
  std::vector<std::uint32_t> told;
  std::string voice;  // the ferryman's, where a case gives him one
  Voice heard;
  proto::SpeechNow aloud;
  // The one who hides the game's lines: all that was asked for at the last step, but for those held back.
  HushNow hush{{5'000, 1'000}, {}};
  std::vector<std::uint32_t> held_back;

  TakenOut last;
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<TakenTask> tasks;
  std::vector<std::string> pages;  // as they came up
  std::vector<std::string> said;
  std::vector<TakenNote> notes;
  std::vector<CallNote> calls;

  Ferry() {
    who.id = "ferryman_test";
    who.display_name_fallback = "Ferryman";
    who.reply_words_max = 30;
    who.stages.push_back(PersonaStage{});
    who.stages.back().id = "base";
    who.record = nlohmann::json{{"stages", {{{"id", "base"}}}}};
    s.life.main_player = true;
    for (const proto::ChrHandle h : {kFerryman, kStranger}) {
      proto::Chr c;
      c.handle = h;
      c.dist_m = 2.0f;
      (void)s.chars.try_push_back(c);
    }
    s.ui.hud = proto::HudState::Default;
  }

  void offer(std::optional<proto::ChrHandle> to) {
    s.ui.offer_at_hand = to;
    s.ui.offer_shown = to.has_value();
    s.ui.offer_kind = to ? std::optional<std::uint32_t>(1) : std::nullopt;
  }
  void says(std::uint32_t id, proto::ChrHandle by = kFerryman) {
    s.ui.talk_speaker = id != 0 ? std::optional(by) : std::nullopt;
    s.ui.talk_line = id != 0 ? std::optional(id) : std::nullopt;
  }

  const TakenOut& step(Mono ms = 33) {
    now += ms;
    aloud.lines = heard.states(now);
    TakenIn in;
    in.now = now;
    in.snapshot = &s;
    in.ui = ui ? &*ui : nullptr;
    in.llm = llm ? &*llm : nullptr;
    in.way = way;
    in.allowed = allowed;
    in.page_free = page_free;
    in.parts = &parts;
    in.voice = &aloud;
    in.hush = &hush;
    in.told = told;
    in.person = [&](proto::ChrHandle h) -> std::optional<TakenPerson> {
      if (h != kFerryman) return std::nullopt;
      return TakenPerson{3, &who, 0, "Ferryman", 30, voice};
    };
    in.prompt = [&](std::size_t, proto::ChrHandle, const TakenTask& t) -> std::optional<RenderedPrompt> {
      tasks.push_back(t);
      RenderedPrompt p;
      p.messages = {proto::Message::system("Invented.", true), proto::Message::user("Say anew: \"" + t.words + "\"")};
      return p;
    };
    last = lines.step(in);
    ui.reset();
    llm.reset();
    for (proto::LlmRequest& r : last.requests) requests.push_back(r);
    for (const proto::RequestId id : last.cancels) cancels.push_back(id);
    for (const TakenSaid& x : last.said) said.push_back(x.text);
    for (const TakenNote& n : last.notes) notes.push_back(n);
    for (const CallNote& n : last.calls) calls.push_back(n);
    told.insert(told.end(), last.told.begin(), last.told.end());
    hush.held = hidden();
    std::erase_if(hush.held, [&](std::uint32_t id) {
      return std::find(held_back.begin(), held_back.end(), id) != held_back.end();
    });
    heard.take(last.voice, now);
    if (last.page && (pages.empty() || pages.back() != last.page->text)) {
      pages.push_back(last.page->text);
      ui = proto::UiEvent{proto::UiEvent::PageShown{last.page->id, static_cast<std::uint64_t>(now)}};
    }
    return last;
  }
  void run(Mono ms) {
    for (const Mono until = now + ms; now < until;) step();
  }
  [[nodiscard]] std::vector<std::uint32_t> hidden() const {
    std::vector<std::uint32_t> out;
    for (const Hush& h : last.hide) out.push_back(h.line);
    return out;
  }
  [[nodiscard]] Mono silence(std::uint32_t id) const {
    for (const Hush& h : last.hide) {
      if (h.line == id) return h.ms;
    }
    return 0;
  }
  // The reader's answer to what stands wanted.
  void read(std::vector<GameLine> ahead, std::vector<TalkAhead::Answer> answers = {}) {
    const bool ends = answers.empty();
    REQUIRE(last.want);
    lines.known(TalkKnown{last.want->body, last.want->talk,
                          TalkAhead{static_cast<std::uint32_t>(last.want->chosen.size()), std::move(ahead),
                                    std::move(answers), ends}});
  }
  void answers(const std::string& text, std::size_t request) {
    llm.emplace();
    llm->id = requests.at(request).id;
    llm->text = text;
    step();
    llm.emplace();
    llm->id = requests.at(request).id;
    llm->kind = proto::EventKind::Ended;
    llm->chat = proto::ChatResult{};
    step();
  }
  [[nodiscard]] int count(TakenNote::What what, bool ok = true) const {
    return static_cast<int>(
        std::count_if(notes.begin(), notes.end(), [&](const TakenNote& n) { return n.what == what && n.ok == ok; }));
  }
  // Before the ferryman, his first passage known and made.
  void ready() {
    offer(kFerryman);
    step();
    read(kOpening, {{1, "What is the toll?", kToll}, {2, "Who are you?", kBrother}});
    step();
    REQUIRE(requests.size() == 1);
    answers(kTold, 0);
    run(100);  // a look or two, and the game's lines are hidden in truth
  }
  // The game says a line for as long as the silence that stands in for its voice lasts; `own`: as it was made.
  void plays(std::uint32_t id, Mono own = 1'500) {
    const Mono stands = silence(id);
    says(id);
    run(stands != 0 ? stands : own);
  }
};

}  // namespace

TEST_CASE("a talk is known without its subtitle: by the offer just gone, the record's speaker, and two seconds' rest") {
  Ferry f;
  TalkWatch w;
  const auto ours = [](proto::ChrHandle h) { return h == kFerryman; };
  Mono t = 1'000;
  const auto look = [&](Mono ms) { return w.look(f.s, t += ms, ours); };
  CHECK(look(33).with.raw == 0);
  f.offer(kFerryman);
  CHECK(look(33).with == kFerryman);
  // A line called out in passing, the offer still up: no talk.
  f.says(90);
  CHECK_FALSE(look(33).talking);
  f.says(0);
  look(33);
  // The key: the offer goes, and the first line is there within a look or two.
  f.offer({});
  CHECK(look(33).with == kFerryman);
  f.says(11);
  TalkWatch::Now n = look(33);
  CHECK(n.talking);
  CHECK(n.line == 11);
  // A gap of the record's, and its own menu: still the talk.
  f.says(0);
  CHECK(look(600).talking);
  CHECK(look(1).line == 0);
  f.says(12);
  look(33);
  f.says(0);
  f.s.ui.hud = proto::HudState::PopupMenu;
  CHECK(look(5'000).talking);
  f.s.ui.hud = proto::HudState::Default;
  CHECK(look(1'100).talking);  // the last words after a list come so late
  f.says(13);
  CHECK(look(33).line == 13);
  f.says(0);
  CHECK(look(1'900).talking);
  n = look(200);
  CHECK_FALSE(n.talking);
  CHECK(n.with == kFerryman);  // the Tarnished still stands there
  CHECK(n.talks == 1);
  // A line now, with no offer taken: called after them.
  f.says(91);
  CHECK_FALSE(look(33).talking);
  f.says(0);
  // The next one, and the offer is back before the rest is over: that talk has ended, and another may begin at once.
  f.offer(kFerryman);
  look(33);
  f.offer({});
  f.says(11);
  CHECK(look(33).talking);
  f.says(0);
  CHECK(look(500).talking);
  f.offer(kFerryman);
  n = look(33);
  CHECK_FALSE(n.talking);
  CHECK(n.talks == 2);
  f.offer({});
  f.says(11);
  CHECK(look(33).talking);
  f.says(0);
  look(2'100);
  f.s.chars[0].dist_m = 9.0f;
  CHECK(look(33).with.raw == 0);
  // Somebody EldenNet doesn't speak for.
  f.offer(kStranger);
  CHECK(look(33).with.raw == 0);
  f.offer({});
  f.says(92, kStranger);
  CHECK_FALSE(look(33).talking);
}

TEST_CASE("a talk may begin with its list, in the offer's place, and no other window is one") {
  Ferry f;
  TalkWatch w;
  const auto ours = [](proto::ChrHandle h) { return h == kFerryman; };
  Mono t = 1'000;
  const auto look = [&](Mono ms) { return w.look(f.s, t += ms, ours); };
  f.offer(kFerryman);
  f.s.ui.talk_window = true;
  CHECK_FALSE(look(33).talking);  // the offer still stands: another's
  f.s.ui.talk_window = false;
  look(33);
  f.offer({});
  f.s.ui.talk_window = true;
  TalkWatch::Now n = look(33);
  CHECK(n.talking);
  CHECK(n.with == kFerryman);
  CHECK(n.line == 0);
  f.s.ui.talk_window = false;
  f.says(12);
  CHECK(look(33).line == 12);
  f.says(0);
  CHECK_FALSE(look(2'100).talking);
  // Long after the offer went, with the Tarnished still by them: a grace's own list, say.
  f.offer(kFerryman);
  look(33);
  f.offer({});
  look(1'500);
  f.s.ui.talk_window = true;
  CHECK_FALSE(look(33).talking);
  // Another speaks as it comes: not theirs.
  f.s.ui.talk_window = false;
  f.offer(kFerryman);
  look(33);
  f.offer({});
  f.says(92, kStranger);
  f.s.ui.talk_window = true;
  CHECK_FALSE(look(33).talking);
}

TEST_CASE("a talk's end is no single look, no open window and no entry that is still being answered") {
  Ferry f;
  TalkWatch w;
  const auto ours = [](proto::ChrHandle h) { return h == kFerryman; };
  Mono t = 1'000;
  const auto look = [&](Mono ms) { return w.look(f.s, t += ms, ours); };
  const auto begins = [&] {
    f.offer(kFerryman);
    look(100);
    f.offer({});
    f.says(11);
    CHECK(look(100).line == 11);
  };
  begins();
  // Read as over for one look in its middle: the line goes on.
  f.says(0);
  CHECK(look(100).line == 11);
  f.says(11);
  CHECK(look(100).line == 11);
  f.says(0);
  look(100);
  CHECK(look(100).line == 0);
  f.says(12);
  CHECK(look(100).line == 12);
  // Another one speaks: at once.
  f.says(50, kStranger);
  CHECK(look(100).line == 0);
  f.says(0);
  // A list is up for as long as they like; then a shop, with no window of the talk's and the entry's number standing.
  f.s.ui.talk_window = true;
  f.s.ui.talk_entry = proto::Ui::kNoEntry;
  for (int i = 0; i < 100; ++i) CHECK(look(100).talking);
  f.s.ui.talk_entry = 3;
  f.s.ui.talk_window = false;
  for (int i = 0; i < 100; ++i) CHECK(look(100).talking);
  f.says(21);
  CHECK(look(100).line == 21);
  f.says(0);
  f.s.ui.talk_window = true;
  look(100);
  // The list is closed, the number is gone, and the last words come a second later.
  f.s.ui.talk_window = false;
  f.s.ui.talk_entry = 0;
  look(1'100);
  f.says(22);
  CHECK(look(100).line == 22);
  f.says(0);
  look(1'900);
  CHECK(look(50).talking);
  CHECK_FALSE(look(150).talking);
  // A question inside a talk leaves no entry behind: two seconds after the last words it is over all the same.
  begins();
  f.says(0);
  f.s.ui.talk_window = true;
  f.s.ui.talk_entry = proto::Ui::kNoEntry;
  look(9'000);
  f.s.ui.talk_window = false;
  f.says(31);
  look(100);
  f.says(0);
  look(1'900);
  CHECK_FALSE(look(200).talking);
  // Broken off with the number still standing: over as they have gone, or as the offer is back.
  begins();
  f.says(0);
  f.s.ui.talk_entry = 3;
  look(5'000);
  CHECK(look(5'000).talking);
  f.s.chars[0].dist_m = 12.0f;
  look(1'900);
  CHECK_FALSE(look(200).talking);
  f.s.chars[0].dist_m = 2.0f;
  f.s.ui.talk_entry = proto::Ui::kNoEntry;
  begins();
  f.says(0);
  f.s.ui.talk_entry = 3;
  CHECK(look(5'000).talking);
  f.offer(kStranger);
  CHECK_FALSE(look(100).talking);
}

TEST_CASE("a talk isn't held open by an entry that was chosen in another, nor for ever by its own") {
  Ferry f;
  TalkWatch w;
  const auto ours = [](proto::ChrHandle h) { return h == kFerryman; };
  Mono t = 1'000;
  const auto look = [&](Mono ms) { return w.look(f.s, t += ms, ours); };
  const auto begins = [&] {
    f.offer(kFerryman);
    look(100);
    f.offer({});
    f.says(11);
    CHECK(look(100).line == 11);
    f.says(0);
  };
  // A trader's list was left before, and its number stands (round 71): two seconds after the last words it is over.
  for (const bool read : {true, false}) {
    w.clear();
    if (read) f.s.ui.talk_entry = 99;
    else f.s.ui.talk_entry.reset();  // nobody had asked for it until this talk
    begins();
    f.s.ui.talk_entry = 99;
    CHECK(look(1'900).talking);
    CHECK_FALSE(look(200).talking);
  }
  // Left in this one: with a menu over the game for as long as that is there, and then for ten seconds.
  begins();
  f.s.ui.talk_window = true;
  f.s.ui.talk_entry = proto::Ui::kNoEntry;
  look(1'000);
  f.s.ui.talk_window = false;
  f.s.ui.talk_entry = 99;
  f.s.ui.hud = proto::HudState::HideAll;
  for (int i = 0; i < 60; ++i) CHECK(look(1'000).talking);
  f.s.ui.hud = proto::HudState::Default;
  for (int i = 0; i < 9; ++i) CHECK(look(1'000).talking);
  CHECK(look(900).talking);
  look(200);
  CHECK(look(1'700).talking);
  CHECK_FALSE(look(300).talking);
}

TEST_CASE("the first passage is made before the key, takes the game's place, and is shown and told") {
  Ferry f;
  f.step();
  CHECK_FALSE(f.last.want);
  f.offer(kFerryman);
  f.step();
  REQUIRE(f.last.want);
  CHECK(*f.last.want == TalkWant{kFerryman, 0, {}});
  CHECK(f.requests.empty());
  f.read(kOpening);
  f.step();
  REQUIRE(f.requests.size() == 1);
  CHECK(f.requests[0].id >= kTakenRequests);
  CHECK(f.requests[0].id < kTakenRequests + 10);
  CHECK(f.tasks[0].words == "The bridge at Harrow Ford is down. Go by the reeds, and go by day.");
  f.read(kOpening);  // the same again tells the log nothing
  f.step();
  CHECK(f.count(TakenNote::What::Known) == 1);
  CHECK(f.requests.size() == 1);
  CHECK(f.last.hide.empty());  // nothing of ours is there yet
  // Its row names whose it is, and the words that no file of ours may keep.
  REQUIRE(f.calls.size() == 1);
  CHECK(f.calls[0].what == CallNote::What::Sent);
  CHECK(f.calls[0].speaker == "Ferryman");
  CHECK(f.calls[0].text.find("Harrow Ford") != std::string::npos);
  f.answers(kTold, 0);
  CHECK(f.count(TakenNote::What::Answered) == 1);
  f.step();
  CHECK(f.hidden() == std::vector<std::uint32_t>{11, 12});
  CHECK(f.pages.empty());  // the key isn't pressed
  CHECK_FALSE(f.lines.covers());
  // The key.
  f.offer({});
  f.says(11);
  f.step();
  CHECK(f.lines.covers());
  REQUIRE(f.last.page);
  CHECK(f.last.page->speaker == "Ferryman");
  CHECK(f.last.page->text == "Harrow Ford has no bridge now, it is down.");
  CHECK(f.last.page->body == kFerryman);
  CHECK(f.last.page->count == 2);
  CHECK_FALSE(f.last.page->last);
  // The game goes on through its own, unheard, and is done; ours is said to its end.
  f.plays(11);
  CHECK(f.pages.size() == 1);
  f.plays(12);
  f.says(0);
  f.run(4'000);
  REQUIRE(f.pages.size() == 2);
  CHECK_FALSE(f.last.page);
  CHECK(f.said == std::vector<std::string>{kTold});
  CHECK(f.told == std::vector<std::uint32_t>{11, 12});
  CHECK(f.last.hide.empty());
  CHECK(f.count(TakenNote::What::Met) == 1);
  CHECK(f.count(TakenNote::What::Begun, false) == 1);
  CHECK(f.count(TakenNote::What::Ended, false) == 1);
  // The next talk may go another way: it is asked for anew.
  REQUIRE(f.last.want);
  CHECK(f.last.want->talk == 1);
}

TEST_CASE("a line of few words is told only where the version has a part of it") {
  const Passage p{kOpening};
  CHECK(lines_told(p, kTold) == std::vector<std::uint32_t>{11, 12});
  CHECK(lines_told(p, "The bridge at Harrow Ford is down, I fear.") == std::vector<std::uint32_t>{11});
  CHECK(lines_told(p, "Go by the reeds, and by day.").empty());
  // A greeting tells nothing, so nothing of it can be missing.
  const Passage hail{{line(1, "Ah."), line(2, "Harrow Ford is flooded.")}};
  CHECK(lines_told(hail, "Harrow Ford is flooded, friend.") == std::vector<std::uint32_t>{1, 2});
}

TEST_CASE("an answer that leaves something of the passage out is none, and a promise of the game's own is no fault") {
  Ferry f;
  f.offer(kFerryman);
  f.step();
  f.read(kOpening);
  f.step();
  f.answers("Mind your step out there, friend.", 0);
  CHECK(f.count(TakenNote::What::Answered, false) == 1);
  f.offer({});
  f.says(11);
  f.run(200);
  CHECK(f.last.hide.empty());  // the game's own line stands as it was made
  CHECK(f.pages.empty());
  CHECK_FALSE(f.lines.covers());
  CHECK(f.count(TakenNote::What::Met, false) == 1);
}

TEST_CASE("a choice is known by the line behind it, and what was made for the others goes") {
  Ferry f;
  f.ready();
  f.offer({});
  f.plays(11);
  f.says(12);
  f.step();
  // One behind each answer.
  REQUIRE(f.requests.size() == 3);
  CHECK(f.tasks[1].answered == "What is the toll?");
  CHECK(f.tasks[2].answered == "Who are you?");
  f.answers(kTollTold, 1);
  f.run(1'000);
  f.says(0);
  f.s.ui.hud = proto::HudState::PopupMenu;
  f.run(6'000);
  CHECK(f.pages.size() == 2);
  CHECK(f.last.want->chosen.empty());
  // They ask for the toll.
  f.s.ui.hud = proto::HudState::Default;
  f.says(21);
  f.step();
  CHECK(f.count(TakenNote::What::Chosen) == 1);
  REQUIRE(f.last.want);
  CHECK(f.last.want->chosen == std::vector<std::int64_t>{1});
  CHECK(f.cancels == std::vector<proto::RequestId>{f.requests[2].id});  // the brother was still being made
  f.step();
  REQUIRE(f.last.page);
  CHECK(f.last.page->text == kTollTold);
  f.read(kToll);
  f.run(3'000);
  CHECK(f.told == std::vector<std::uint32_t>{11, 12, 21});
}

TEST_CASE("two answers that begin alike and go on differently: nothing more is made in this talk") {
  Ferry f;
  f.offer(kFerryman);
  f.step();
  const std::vector<GameLine> one = {line(41, "Well."), line(42, "The reeds are deep by Osric's Weir.")};
  const std::vector<GameLine> two = {line(41, "Well."), line(43, "Three candles buy the crossing to Harrow.")};
  f.read(kOpening, {{1, "The way?", one}, {2, "The price?", two}});
  f.step();
  f.answers(kTold, 0);
  f.offer({});
  f.says(11);
  f.step();
  f.says(12);
  f.step();
  f.says(41);
  f.step();
  CHECK(f.count(TakenNote::What::Chosen, false) == 1);
  CHECK_FALSE(f.last.want);
  const std::size_t asked = f.requests.size();
  f.run(1'000);
  CHECK(f.requests.size() == asked);
  CHECK(f.last.hide.empty());
}

TEST_CASE("the dry way makes and counts everything, and shows, says and hides nothing") {
  Ferry f;
  f.way = TakenWay::Dry;
  f.voice = "ferryman_test";
  f.ready();
  f.offer({});
  f.says(11);
  f.run(500);
  f.says(12);
  f.run(6'000);
  f.says(0);
  f.run(2'000);
  CHECK(f.pages.empty());
  CHECK(f.said.empty());
  CHECK(f.told.empty());
  CHECK(f.heard.made.empty());
  CHECK_FALSE(f.lines.covers());
  CHECK(f.count(TakenNote::What::Answered) == 1);
  CHECK(f.count(TakenNote::What::Met) == 1);
  for (const TakenNote& n : f.notes) CHECK(n.what != TakenNote::What::Undrawn);
}

TEST_CASE("behind the game's own line, the version waits for its silence") {
  Ferry f;
  f.way = TakenWay::After;
  f.ready();
  CHECK(f.last.hide.empty());
  f.offer({});
  f.says(11);
  f.run(2'000);
  f.says(12);
  f.run(2'000);
  CHECK(f.pages.empty());
  f.says(0);
  f.run(200);
  CHECK(f.pages.size() == 1);
  CHECK(f.last.hide.empty());
  CHECK_FALSE(f.lines.covers());
}

TEST_CASE("a voice says it page by page, and a danger or the switch ends it at once") {
  Ferry f;
  f.voice = "ferryman_test";
  f.heard.make_ms = 1'800;  // a server at home
  f.ready();
  f.run(2'500);
  // Made before the key, and nothing of it is heard yet.
  CHECK(f.heard.who.front() == "ferryman_test");
  CHECK(f.heard.made.size() == 2);
  CHECK(f.heard.played.empty());
  f.offer({});
  f.says(11);
  f.step();
  REQUIRE(f.last.page);  // at once: its sound is there
  f.run(300);
  CHECK(f.heard.played.size() == 1);
  CHECK(f.heard.made.size() == 2);  // and not made again
  f.run(700);
  REQUIRE(f.last.page);
  f.allowed = false;
  f.step();
  CHECK_FALSE(f.last.page);
  CHECK(f.last.hide.empty());
  CHECK_FALSE(f.last.want);
  CHECK(f.heard.forgotten == 1);
  CHECK(f.said == std::vector<std::string>{"Harrow Ford has no bridge now, it is down."});
  CHECK(f.told == std::vector<std::uint32_t>{11});  // as much as was up
}

TEST_CASE("a voice made ahead is for the next passage alone, and goes with the talk") {
  Ferry f;
  f.voice = "ferryman_test";
  f.ready();
  f.offer({});
  f.plays(11);
  f.says(12);
  f.step();
  const std::size_t first = f.heard.made.size();
  f.answers(kTollTold, 1);
  f.answers("My brother Osric had the ferry, before it was mine.", 2);
  f.run(200);
  CHECK(f.heard.made.size() == first);  // which of the two will be asked for isn't known
  f.says(0);
  f.s.ui.hud = proto::HudState::PopupMenu;
  f.run(12'000);
  f.s.ui.hud = proto::HudState::Default;
  f.says(21);
  f.step();
  CHECK(f.heard.made.size() == first + 1);
  CHECK(f.heard.made.back() == kTollTold);

  Ferry g;  // the Tarnished walks off before the key
  g.voice = "ferryman_test";
  g.ready();
  g.run(500);
  CHECK(g.heard.made.size() == 2);
  g.offer({});
  g.s.chars[0].dist_m = 30.0f;
  g.run(100);
  CHECK(g.heard.forgotten == 1);
  CHECK(g.heard.played.empty());
}

TEST_CASE("a call that never ends is let go, and a load cancels what is asked for") {
  Ferry f;
  f.offer(kFerryman);
  f.step();
  f.read(kOpening);
  f.step();
  f.run(kOwnCallMs + 100);
  CHECK(f.cancels == std::vector<proto::RequestId>{f.requests[0].id});
  CHECK(f.count(TakenNote::What::Answered, false) == 1);

  Ferry g;
  g.offer(kFerryman);
  g.step();
  g.read(kOpening);
  g.step();
  g.lines.clear();
  g.offer({});
  g.step();
  CHECK(g.cancels == std::vector<proto::RequestId>{g.requests[0].id});
  CHECK_FALSE(g.last.want);
}

TEST_CASE("a page that never comes up ends the version, and the note says so") {
  Ferry f;
  f.ready();
  f.offer({});
  f.says(11);
  f.step();
  f.ui.reset();  // drawn nowhere
  f.pages = {f.last.page->text};
  f.run(kOwnDrawMs + 200);
  CHECK(f.count(TakenNote::What::Undrawn, false) == 1);
  CHECK(f.said.empty());
  CHECK(f.told.empty());
}

TEST_CASE("the game's hidden lines stand as long as ours takes, by its pages or by its voice") {
  Ferry f;
  SUBCASE("to be read") {}
  SUBCASE("to be heard, once its sound is made") { f.voice = "ferryman_test"; }
  f.offer(kFerryman);
  f.step();
  f.read(kOpening);
  f.step();
  f.answers(kTold, 0);
  f.run(1'500);
  REQUIRE(f.hidden() == std::vector<std::uint32_t>{11, 12});
  CHECK(f.silence(11) == 1'000);
  CHECK(f.silence(12) == 5'000);
  // The game goes through them, each as long as it was given at its beginning.
  f.offer({});
  const Mono began = f.now;
  for (const std::uint32_t id : {11u, 12u}) {
    f.says(id);
    const Mono stands = f.silence(id);
    f.step();
    CHECK(f.silence(id) == stands);
    f.run(stands - 33);
  }
  f.says(0);
  const Mono over = f.now;
  f.step();
  // Ours is over by then, or as good as; and it wasn't passed on.
  f.run(500);
  CHECK_FALSE(f.last.page);
  CHECK(f.said == std::vector<std::string>{kTold});
  CHECK(over - began < 6'200);
  CHECK(f.last.hide.empty());
}

TEST_CASE("the game's key for the next line goes on to our next page, and ours is still said to its end") {
  Ferry f;
  f.offer(kFerryman);
  f.step();
  f.read(kOpening);
  f.step();
  f.answers(kTold, 0);
  f.run(200);
  f.offer({});
  f.says(11);
  f.run(400);
  REQUIRE(f.pages.size() == 1);
  f.says(12);  // after 400 ms of a second: hurried on
  f.run(100);
  REQUIRE(f.pages.size() == 2);
  f.says(0);  // and again, and the game's talk is over
  f.run(TalkWatch::kGapMs + 100);
  CHECK_FALSE(f.last.page);
  CHECK(f.said == std::vector<std::string>{kTold});
  CHECK(f.told == std::vector<std::uint32_t>{11, 12});
}

TEST_CASE("a line that is held back stays the game's, and ours isn't said over it") {
  Ferry f;
  f.offer(kFerryman);
  f.step();
  f.read(kOpening);
  f.step();
  f.answers(kTold, 0);
  SUBCASE("one of the passage: all of it stays as made") {
    f.held_back = {12};
    f.run(200);
    CHECK(f.hidden() == std::vector<std::uint32_t>{11, 12});
    f.offer({});
    f.says(11);
    f.run(3'000);
    f.says(12);
    f.run(3'000);
    f.says(0);
    f.run(500);
    CHECK(f.pages.empty());
    CHECK(f.told.empty());
    CHECK(f.count(TakenNote::What::Met, false) == 2);
  }
  SUBCASE("written too late: the game had read its line by then") {
    f.offer({});
    f.says(11);
    f.held_back = {11, 12};
    f.hush.held.clear();
    f.step();
    f.held_back.clear();
    f.run(500);
    CHECK(f.pages.empty());
    CHECK(f.count(TakenNote::What::Met, false) == 1);
  }
  SUBCASE("lost in the middle of it: ours falls silent for the game's line") {
    f.run(200);
    f.offer({});
    f.says(11);
    f.run(500);
    REQUIRE(f.last.page);
    f.held_back = {12};
    f.run(100);
    f.says(12);
    f.step();
    CHECK_FALSE(f.last.page);
    f.run(5'000);
    CHECK(f.pages.size() == 1);
    CHECK(f.said == std::vector<std::string>{f.pages[0]});
  }
}

TEST_CASE("nobody hides, or there is no silent sound: every line is as it was made, and nothing is asked for") {
  Ferry f;
  f.hush.lengths_ms.clear();
  f.offer(kFerryman);
  f.run(200);
  CHECK_FALSE(f.last.want);
  f.offer({});
  f.says(11);
  f.run(1'000);
  CHECK(f.requests.empty());
  CHECK(f.last.hide.empty());
  CHECK(f.pages.empty());
  // Found later, for the first search takes a moment: the next talk is taken over.
  f.says(0);
  f.run(1'500);
  f.hush.lengths_ms = {1'000};
  f.offer(kFerryman);
  f.step();
  CHECK(f.last.want);
}

TEST_CASE("a talk that is cut off: ours ends with its sentence, and only what was said is told") {
  Ferry f;
  f.voice = "ferryman_test";
  f.offer(kFerryman);
  f.step();
  f.read(kOpening);
  f.step();
  f.answers(kTold, 0);
  f.run(1'500);
  f.offer({});
  f.says(11);
  f.run(900);
  REQUIRE(f.last.page);
  f.says(0);
  f.run(100);
  f.offer(kFerryman);  // the talk is over, and the game never came to its second line
  f.run(100);
  CHECK(f.last.hide.empty());
  f.run(8'000);
  CHECK(f.pages.size() == 1);
  CHECK(f.said == std::vector<std::string>{"Harrow Ford has no bridge now, it is down."});
  CHECK(f.told == std::vector<std::uint32_t>{11});
}
