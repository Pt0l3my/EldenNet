// What the game says for a character with no key pressed, and what EldenNet does about it (DESIGN §8.9, NPC §5.8), with
// the shipped content in the game's own realm: a talk with one who calls out meanwhile goes on after the call; nothing
// is asked of a model for one who calls again and again; and with no step of the journey read, nobody whose stage hangs
// on one speaks first. A remark on a great foe's fall, by readings a little older than their steps, as in game. And
// another character loaded in the same session. Our own positions and times.
#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/core.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::uint64_t kThem = 0x600;
constexpr std::uint8_t kFriend = 1;             // a team that is no foe's
constexpr std::uint32_t kJar = 44909000;        // alexander, in the hole he calls from
constexpr std::uint32_t kTree = 41109010;       // boc, a bush by the road
constexpr std::uint32_t kSorcerer = 523250000;  // rogier
constexpr std::uint32_t kStands = 523200079;    // roderika, whose body of this row stands free

struct Meeting {
  Core core;
  Mono t = 0;
  std::uint32_t row = 0;  // who stands before the Tarnished; 0: nobody
  float dist = 3.0f;
  bool calls = false;      // the game speaks for them, unasked: its talk record names them, and its subtitle stands
  bool flags_read = true;  // every step read, and clear; else no frame comes
  // The character loaded: its save's slot, its play time when the clock stood at 0, and the game's count of loads.
  std::uint8_t slot = 3;
  std::uint64_t played = 600000;
  std::uint32_t loads = 7;
  std::size_t asked = 0;   // the model calls sent
  std::string words;       // the newest one's
  std::optional<proto::ChrHandle> turned;  // whom the newest step turns to the Tarnished
  std::vector<proto::RequestId> open;
  proto::PageId shown{};

  void feed(CoreInput in) {
    Outputs o = core.step(std::move(in), t);
    turned = o.turn.body;
    asked += o.requests.size();
    for (const proto::LlmRequest& r : o.requests) {
      open.push_back(r.id);
      const auto* chat = std::get_if<proto::ChatRequest>(&r.body);
      if (chat == nullptr) continue;
      words.clear();
      for (const auto& m : chat->messages) words += std::string(m.joined()) + "\n";
    }
    if (!o.ui.page || o.ui.page->id == shown) return;
    shown = o.ui.page->id;  // drawn at once
    feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{shown, t}}});
  }
  void start() {
    REQUIRE(core.load_content(builtin_content(), Realm::Game).empty());
    core.set_game_build("2.7.2.0-ww");
    feed(in(data_ready()));
    feed(CoreInput{proto::NetHealth{true}});
    enter();
  }
  void enter() {
    feed(in(playthrough_ready(slot)));
    run(6000);  // past the gate's hold
    REQUIRE_FALSE(core.state().dormant);
  }
  // Back to the title, and in again.
  void load(std::uint8_t of_slot, std::uint64_t with_played) {
    row = 0;
    run(1000);
    for (const Mono end = t + 3000; t < end;) {
      t += 250;
      feed(in(title(t)));
    }
    slot = of_slot;
    played = with_played;
    ++loads;
    enter();
  }
  void run(Mono ms) {
    for (const Mono end = t + ms; t < end;) {
      t += 250;
      proto::WorldSnapshot s = world(t, played + t, loads);
      s.player->save_slot = slot;
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      s.ui.subtitle = calls;
      if (calls) s.ui.talk_speaker = proto::ChrHandle{kThem};
      if (flags_read) {
        proto::FlagFrame frame;
        frame.watch_version = core.watch_list().version;
        frame.valid.set();
        s.flags = frame;
      }
      if (row != 0) {
        proto::Chr c;
        c.handle = proto::ChrHandle{kThem};
        c.param = row;
        c.team = kFriend;
        c.pos = {dist, 0, 0};
        c.dist_m = dist;
        c.hp = proto::Meter{100, 100};
        c.on_screen = true;
        c.kind = 5;
        (void)s.chars.try_push_back(c);
      }
      feed(in(s));
      answer();
    }
  }
  std::size_t said = 0;
  // Every call answered at once.
  void answer() {
    for (const proto::RequestId id : std::exchange(open, {})) {
      proto::LlmEvent d;
      d.kind = proto::EventKind::Delta;
      d.id = id;
      // Something else each time: the same words again are asked for once more (said_again.hpp).
      static constexpr const char* kSays[] = {
          "A quiet road, this one.",          "The rain will be here by nightfall.", "Nothing I would call company.",
          "Old stones, and older grudges.",   "I have seen worse mornings.",         "Keep your lamp trimmed, traveller.",
          "Somebody lost a boot over there.", "The birds left a week ago.",          "Ask me when the wind drops.",
          "My knees tell me it is autumn."};
      d.text = kSays[said++ % std::size(kSays)];
      feed(CoreInput{d});
      proto::LlmEvent e;
      e.kind = proto::EventKind::Ended;
      e.id = id;
      e.chat = proto::ChatResult{};
      feed(CoreInput{e});
    }
  }
  // The Tarnished says one thing to them, hears the answer, and goes.
  void talk() {
    row = kSorcerer;
    run(1000);
    feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    REQUIRE(talking());
    words.clear();
    feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"What brings you to this road?"}}});
    run(2000);
    REQUIRE(words.find("What brings you to this road?") != std::string::npos);
    feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}});
    run(5000);
    REQUIRE_FALSE(talking());
  }
  [[nodiscard]] bool talking() const { return core.conversation().state() != proto::ConvState::Closed; }
};

}  // namespace

TEST_CASE("unasked: who speaks first turns to the Tarnished for it, and not before; and a little after, no more") {
  Meeting s;
  Behaviour b;
  b.features.turns = true;
  s.core.set_behaviour(b);
  s.start();
  s.row = kStands;
  Mono begun = 0, over = 0;
  for (const Mono end = s.t + 60'000; s.t < end && over == 0;) {
    s.run(250);
    if (begun == 0 && s.turned) {
      begun = s.t;
      CHECK(s.asked > 0);  // it is for the line, not for being near
      CHECK(s.shown != proto::PageId{});
    }
    if (begun != 0 && !s.turned) over = s.t;
  }
  CHECK(begun != 0);
  CHECK(over >= begun + 4'000);
  CHECK(over <= begun + 20'000);
  CHECK_FALSE(s.talking());
}

TEST_CASE("unasked: one who calls out while the Tarnished talks with them: the talk goes on after the call") {
  Meeting s;
  s.start();
  s.row = kJar;
  s.run(4000);
  s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(s.talking());
  s.run(1000);
  s.calls = true;  // the box holds the keyboard: no key of the game's was pressed for it
  s.run(3000);
  CHECK(s.talking());
  s.calls = false;
  s.run(2000);
  CHECK(s.talking());
}

TEST_CASE(
    "unasked: for one who calls again and again no line is asked of a model, until they have been silent for long") {
  Meeting s;
  s.start();
  s.row = kJar;
  s.dist = 5.0f;
  for (int i = 0; i < 2; ++i) {  // the first two calls: the second tells that more will come
    s.calls = true;
    s.run(4000);
    s.calls = false;
    s.run(14000);
  }
  const std::size_t before = s.asked;
  for (int i = 0; i < 30; ++i) {  // nine minutes of it: every line asked for now would go at the next call
    s.calls = true;
    s.run(4000);
    s.calls = false;
    s.run(14000);
  }
  CHECK(s.asked == before);
  s.run(150000);  // and then nothing more: their own time comes round
  CHECK(s.asked > before);
}

TEST_CASE("unasked: with no step of the journey read, one whose stage hangs on a step doesn't speak first") {
  Meeting s;
  s.flags_read = false;
  s.start();
  s.row = kSorcerer;
  s.dist = 5.0f;
  s.run(20000);
  CHECK(s.asked == 0);  // the first stage may be long past
  s.flags_read = true;
  s.run(130000);
  CHECK(s.asked > 0);
}

TEST_CASE("unasked: a talk with one who calls on and on lasts, and every line sent during a call is answered") {
  Meeting s;
  s.start();
  s.row = kTree;
  s.run(4000);
  s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(s.talking());
  for (int i = 0; i < 8; ++i) {
    s.calls = true;
    s.run(3000);
    const std::size_t before = s.asked;
    s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"What do they want with you?"}}});
    s.run(3000);
    CHECK(s.asked == before + 1);
    s.calls = false;
    s.run(7000);
    CHECK(s.talking());
  }
}

TEST_CASE("unasked: another character is greeted, though they have played for hours less than the last one") {
  constexpr std::uint64_t kHour = 3600000;
  Meeting s;
  s.played = 100 * kHour;
  s.start();
  s.row = kSorcerer;
  s.run(12000);
  REQUIRE(s.asked == 1);  // a greeting
  SUBCASE("another") {
    s.load(4, kHour);
    s.row = kSorcerer;
    s.run(12000);
    CHECK(s.asked == 2);
  }
  SUBCASE("the same one again: greeted a moment ago") {
    s.load(3, 100 * kHour);
    s.row = kSorcerer;
    s.run(12000);
    CHECK(s.asked == 1);
  }
}

TEST_CASE("unasked: what one character said to them is not remembered of another, loaded in the same session") {
  constexpr const char* kNever = "Until now you had never spoken with this Tarnished.";
  constexpr const char* kLast = "Earlier, when you last spoke with the Tarnished";
  Meeting s;
  s.start();
  s.talk();
  CHECK(s.words.find(kNever) != std::string::npos);
  CHECK(s.words.find(kLast) == std::string::npos);
  SUBCASE("another") {
    s.load(4, 3600000);
    s.talk();
    CHECK(s.words.find(kNever) != std::string::npos);
    CHECK(s.words.find(kLast) == std::string::npos);
  }
  SUBCASE("the same one again") {
    s.load(3, 900000);
    s.talk();
    CHECK(s.words.find(kNever) == std::string::npos);
    CHECK(s.words.find(kLast) != std::string::npos);
  }
}

namespace {

// The sorcerer's remark on the fall of a great foe the Tarnished has fought for three minutes before them: the words of
// its call. `late`: how much older than its step each snapshot is; `bar`: the name the foe's bar shows.
std::string remark_on_a_fall(Mono late, std::int32_t bar) {
  constexpr proto::ChrHandle kFoe{0x900};
  Core core;
  Mono t = 0;
  std::vector<proto::LlmRequest> asked;
  const auto feed = [&](CoreInput in) {
    Outputs o = core.step(std::move(in), t);
    asked.insert(asked.end(), o.requests.begin(), o.requests.end());
  };
  REQUIRE(core.load_content(builtin_content(), Realm::Game).empty());
  core.set_game_build("2.7.2.0-ww");
  feed(in(data_ready()));
  feed(CoreInput{proto::NetHealth{true}});
  feed(in(playthrough_ready()));
  bool fight = false, fallen = false;
  const auto run = [&](Mono ms) {
    for (const Mono end = t + ms; t < end && !(fallen && !asked.empty());) {
      t += 250;
      proto::WorldSnapshot s = world(t);
      s.mono_ms = t - late;
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::FlagFrame frame;
      frame.watch_version = core.watch_list().version;
      frame.valid.set();
      s.flags = frame;
      proto::Chr c;
      c.handle = proto::ChrHandle{kThem};
      c.param = kSorcerer;
      c.team = kFriend;
      c.pos = {3, 0, 0};
      c.dist_m = 3;
      c.hp = proto::Meter{100, 100};
      c.on_screen = true;
      c.kind = 5;
      if (t > 8000) (void)s.chars.try_push_back(c);
      if (fight) {
        c.handle = kFoe;
        c.param = 1;
        c.team = 6;
        c.pos = {8, 0, 0};
        c.dist_m = 8;
        c.hp = proto::Meter{fallen ? 0u : 500u, 500};
        c.dead = fallen;
        (void)s.chars.try_push_back(c);
        if (!fallen) {
          proto::BossBar b;
          b.handle = kFoe;
          b.name_id = bar;
          (void)s.boss.bars.try_push_back(b);
          s.boss.active = true;
        }
      }
      feed(in(s));
      feed(CoreInput{CoreInput::Tick{}});  // as the core's thread does, in the same turn
    }
  };
  run(35000);
  fight = true;
  run(180000);
  asked.clear();
  fallen = true;
  run(20000);
  REQUIRE(asked.size() == 1);
  std::string all;
  for (const auto& m : std::get<proto::ChatRequest>(asked[0].body).messages) all += m.joined() + "\n";
  return all;
}

}  // namespace

TEST_CASE("unasked: a remark on a great foe's fall has what they know of it, by readings older than their steps") {
  constexpr std::int32_t kLord = 904750000;  // the bar of the lord of the castle near which they stand
  const std::string told = remark_on_a_fall(0, kLord);
  CHECK(told.find("the Tarnished just brought down a great foe") != std::string::npos);
  CHECK(told != remark_on_a_fall(0, 7));  // a foe nobody has a word on
  CHECK(told == remark_on_a_fall(5, kLord));
}
