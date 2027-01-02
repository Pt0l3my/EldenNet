// The conversation wired into the core (core.hpp; WHY§364): a whole session from boot, with the stubs' speech, the
// tests' overrides binding the test persona and the model client's events played back, ending in the core's event log;
// and C4: a session whose gate never opens sends nothing, whatever the player does. All data is invented.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "en/core/calls.hpp"
#include "en/core/core.hpp"
#include "en/core/stubs.hpp"
#include "../snapshots.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

proto::WorldSnapshot with_keeper(proto::WorldSnapshot s) {
  s.player->handle = proto::ChrHandle{1};
  s.player->hp = proto::Meter{400, 400};
  s.ui.hud = proto::HudState::Default;
  s.ui.subtitles_on = true;
  proto::Chr c;
  c.handle = proto::ChrHandle{0x500};
  c.param = 81100;
  c.dist_m = 2.0f;
  c.bearing_deg = 3.0f;
  c.hp = proto::Meter{100, 100};
  (void)s.chars.try_push_back(c);
  return s;
}

struct Session {
  stubs::StubSpeech speech;
  Core core{speech.parts()};
  Mono t = 0;
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  Outputs last;

  Outputs feed(CoreInput in) {
    last = core.step(std::move(in), t);
    for (auto& r : last.requests) requests.push_back(r);
    for (auto id : last.cancels) cancels.push_back(id);
    return std::move(last);
  }
  void world(int snapshots, bool solo = true) {
    for (int i = 0; i < snapshots; ++i) {
      t += 250;
      proto::WorldSnapshot s = with_keeper(test::world(t));
      if (!solo) s.session.player_set_len = 2;  // another player in the world
      const Outputs o = feed(in(s));
      last = o;
      if (o.ui.page && o.ui.page->kind == proto::PageKind::Speech) {
        t += 10;
        last = feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, t}}});
      }
    }
  }
};

CoreInput rows_of(std::uint64_t body, std::vector<TalkRow> rows) {
  return CoreInput{CoreInput::Rows{TalkRows{proto::ChrHandle{body}, std::move(rows)}}};
}

const std::vector<TalkRow> kLampwright = {{1, "See the\nlamps ", TalkRow::Leads::Shop},
                                          {2, "Ask after the ford", TalkRow::Leads::Talk},
                                          {9, "Go on your way", TalkRow::Leads::Leave}};

}  // namespace

TEST_CASE("a whole session: boot, the world, the talk key, a line, a reply shown and committed") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  CHECK(s.core.directory().size() == 1);
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  CHECK(s.core.state().level == Level::L4);
  (void)s.feed(in(playthrough_ready()));
  s.world(30);  // into the world, the gate's 5 s and the observer's 3 s
  REQUIRE(s.core.state().phase == Phase::InWorld);
  REQUIRE(s.core.state().gate_open);
  REQUIRE(s.last.ui.hint.has_value());
  CHECK(s.last.ui.hint->name == "Lantern-Keeper");
  Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(o.ui.chat.view == proto::BoxView::Open);
  REQUIRE(o.commits.size() == 1);
  CHECK(o.commits[0].kind == Commit::Kind::Started);
  o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the lamp yours?"}}});
  REQUIRE(o.requests.size() == 1);
  CHECK(o.ai_allowed);
  const proto::RequestId id = o.requests[0].id;
  CHECK(id >= kConversationRequests);
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = id;
  d.text = "Hm. It keeps me as I keep it. ";
  (void)s.feed(CoreInput{d});
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = id;
  e.chat = proto::ChatResult{};
  (void)s.feed(CoreInput{e});
  s.world(20);
  const auto& log = s.core.log().events();
  REQUIRE(log.size() == 3);
  CHECK(log[0].kind == Commit::Kind::Started);
  CHECK(log[1].kind == Commit::Kind::PlayerSaid);
  CHECK(log[1].text == "Is the lamp yours?");
  CHECK(log[2].kind == Commit::Kind::NpcSaid);
  CHECK(log[2].text == "Hm. It keeps me as I keep it.");
  CHECK(log[2].pages == 2);
  CHECK(s.core.conversation().state() == proto::ConvState::Open);
  // A loading screen ends it at once, and the end is committed in the same step.
  s.t += 250;
  o = s.feed(in(loading(s.t)));
  CHECK(o.ended == EndReason::Travel);
  CHECK(s.core.log().events().back().kind == Commit::Kind::Ended);
  CHECK(s.core.log().events().back().reason == EndReason::Travel);
}

TEST_CASE("the game's own lines ahead of a talk: carried by the reply's call, and told by the reply (proposal 0017)") {
  Session s;
  REQUIRE(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  const std::vector<GameLine> ahead = {{41, "The ford at Harrow is drowned."}, {42, "Take the reeds,\nand go by day."}};
  proto::ChrHandle body{0x500};
  std::string carried = "The ford at Harrow is drowned. Take the reeds, and go by day.";
  std::vector<std::uint32_t> told = {41, 42};
  SUBCASE("the partner's own") {}
  SUBCASE("another's") {
    body = proto::ChrHandle{0x501};
    carried.clear();
    told.clear();
  }
  (void)s.feed(CoreInput{CoreInput::GameLines{body, ahead}});
  Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the lamp yours?"}}});
  REQUIRE(o.requests.size() == 1);
  CallRecord calls;
  for (const CallNote& n : o.calls) calls.note(n, 1000);
  const proto::RequestId id = o.requests[0].id;
  CHECK(calls.game_words(id) == carried);  // for the files to leave out
  CHECK(calls.game_words(id + 1).empty());
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = id;
  d.text = "The ford at Harrow is drowned, so take the reeds by day. ";
  std::vector<std::uint32_t> heard;
  const auto hear = [&heard](const Outputs& out) {
    heard.insert(heard.end(), out.told_lines.begin(), out.told_lines.end());
  };
  hear(s.feed(CoreInput{d}));
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = id;
  e.chat = proto::ChatResult{};
  hear(s.feed(CoreInput{e}));
  for (int i = 0; i < 40; ++i) {
    s.world(1);
    hear(s.last);
  }
  CHECK(heard.empty());  // what came on screen is weighed with the next line, or as the talk ends
  s.t += 250;
  hear(s.feed(in(loading(s.t))));
  CHECK(heard == told);
}

TEST_CASE("a snapshot taken a moment before the key press it follows ends no talk") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  s.t += 100;
  CHECK(s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}).ui.chat.view ==
        proto::BoxView::Open);
  const proto::WorldSnapshot late = with_keeper(test::world(s.t - 1));  // read before the press, and taken in after it
  s.t += 5;
  const Outputs o = s.feed(in(late));
  CHECK(o.commits.empty());
  CHECK(o.ui.chat.view == proto::BoxView::Open);
}

TEST_CASE("a name typed askew in a talk: the reply's call says how it was read; a line with none says nothing (B87)") {
  Session s;
  REQUIRE(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  std::string line = "Who is malania?";
  std::vector<proto::NameRead> want{{"malania", "malenia"}};
  std::vector<proto::NameRead> words;
  SUBCASE("a name askew") {}
  SUBCASE("a word with a slip in it (B200)") {
    line = "Where is the mercahnt?";
    want.clear();
    words = {{"mercahnt", "merchant"}};
  }
  SUBCASE("none") {
    line = "Is the lamp yours?";
    want.clear();
  }
  const Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{line}}});
  REQUIRE(o.requests.size() == 1);
  CallRecord calls;
  for (const CallNote& n : o.calls) calls.note(n, 1000);
  REQUIRE(calls.view().rows.size() == 1);
  CHECK(calls.view().rows[0].names_read == want);
  CHECK(calls.view().rows[0].words_read == words);
}

TEST_CASE("the pictures' framing: a persona's feet and the newest snapshot's camera; none without either") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  CHECK_FALSE(s.core.framing("lantern_keeper"));  // outside a world
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  REQUIRE(s.core.state().phase == Phase::InWorld);
  CHECK_FALSE(s.core.framing("lantern_keeper"));  // the snapshots carry no camera
  proto::CameraView camera;
  camera.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 2, 3, 4, 1};
  camera.fov_rad = 0.9f;
  s.t += 250;
  proto::WorldSnapshot w = with_keeper(test::world(s.t));
  w.chars[0].pos = {3.0f, 1.0f, -7.5f};
  w.camera = camera;
  (void)s.feed(in(w));
  const auto f = s.core.framing("lantern_keeper");
  REQUIRE(f);
  CHECK(f->feet == std::array<float, 3>{3.0f, 1.0f, -7.5f});
  CHECK(f->camera == camera);
  CHECK_FALSE(s.core.framing("wren"));  // no such persona here
  CHECK_FALSE(s.core.framing(""));
  // Its character gone from the newest snapshot: none.
  s.t += 250;
  proto::WorldSnapshot gone = test::world(s.t);
  gone.camera = camera;
  (void)s.feed(in(gone));
  CHECK_FALSE(s.core.framing("lantern_keeper"));
}

TEST_CASE("what the Tarnished perceived lately: the ride in the core's own step, for its time, and in a world alone") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  CHECK(s.core.seen(s.t).now.empty());  // outside a world
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  REQUIRE(s.core.state().phase == Phase::InWorld);
  const auto rides = [&] {
    std::size_t n = 0;
    for (const proto::SeenEvent& e : s.core.seen(s.t).now) n += e.kind == proto::SeenKind::Mounted ? 1u : 0u;
    return n;
  };
  CHECK(rides() == 0);
  s.t += 250;
  proto::WorldSnapshot ride = with_keeper(test::world(s.t));
  ride.player->riding = true;
  (void)s.feed(in(ride));
  CHECK(rides() == 1);  // Augur's own mark, kept with the short-lived entry
  // Numbered as the store and the pages number journeys: a row of another number is never shown.
  for (const proto::SeenEvent& e : s.core.seen(s.t).now) CHECK(e.journey == s.core.store().journey());
  const proto::SeenEvents later = s.core.seen(s.t + 31000);
  CHECK(std::none_of(later.now.begin(), later.now.end(),
                     [](const proto::SeenEvent& e) { return e.kind == proto::SeenKind::Mounted; }));  // its 30 s over
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  CHECK(s.core.seen(s.t).now.empty());
}

TEST_CASE("in the game's realm the test persona never resolves, so the talk key opens the box with nobody in it (O255)") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Game).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  CHECK_FALSE(s.last.ui.hint.has_value());
  const Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(o.ui.chat.view == proto::BoxView::Open);
  CHECK(o.ui.chat.partner.empty());
  CHECK_FALSE(s.core.conversation().partner().has_value());
  CHECK(o.commits.empty());
}

TEST_CASE("a fault with the box open and nobody in it closes it for good, says so and keeps what was typed (ARCH R8)") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Game).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  const auto key = [&] {
    return s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}).ui.chat;
  };
  REQUIRE(key().view == proto::BoxView::Open);
  Outputs o = s.feed(CoreInput{CoreInput::Break{Part::Conversation}});
  REQUIRE(o.faults.size() == 1);
  CHECK(o.ui.chat.view == proto::BoxView::Closed);
  bool told = false;
  for (int i = 0; i < 4; ++i) {  // the readings that come before the overlay's answer never bring it back
    s.world(1);
    CHECK(s.last.ui.chat.view == proto::BoxView::Closed);
    for (const proto::Toast& t : s.last.ui.toasts) told = told || t.text == kBoxFault;
  }
  CHECK(told);
  CHECK_FALSE(s.core.conversation().box_open());
  proto::UiEvent::Close shut;
  shut.reason = proto::CloseReason::Shut;
  shut.draft = "Is anyone there?";
  (void)s.feed(CoreInput{proto::UiEvent{shut}});
  const proto::ChatBox again = key();
  CHECK(again.view == proto::BoxView::Open);
  CHECK(again.draft == "Is anyone there?");
}

TEST_CASE("C4: with the gate closed nothing is ever sent, whatever the player does") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  for (int i = 0; i < 40; ++i) {
    s.world(1, false);  // co-op: the gate never opens
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Hello?"}}});
    CHECK_FALSE(s.last.ai_allowed);
  }
  CHECK(s.requests.empty());
  CHECK(s.core.log().events().empty());
}

TEST_CASE("the built-in content loads in the game's realm: the shipped rows bind, the test persona's none") {
  Core core;
  CHECK(core.load_content(builtin_content(), Realm::Game).empty());
  // Kalé, forty-two drafts (S14.1.b) and the test persona.
  CHECK(persona_rows(core.directory().pack().rows) == 44);
  std::size_t rows = 0;
  for (const PersonaRow& r : core.directory().pack().rows) {
    rows += r.test_only ? 0 : r.npc_params.size() + r.entity_ids.size() + r.bars.size();
  }
  CHECK(rows > 0);
  CHECK(core.directory().index().rows() == rows);
  std::vector<ContentFile> broken = builtin_content();
  for (ContentFile& f : broken) {
    if (f.path == "identity/personas.toml") f.text += "\nunknown_key = 1\n";  // the index: always read
  }
  CHECK_FALSE(core.load_content(broken, Realm::Game).empty());
  CHECK(persona_rows(core.directory().pack().rows) == 44);  // the old content stays
}

TEST_CASE("Floating Text: the partner's head is read from the talk's opening, and each page says whose it is (O257)") {
  bool on = true;
  SUBCASE("on, as at first") {}
  SUBCASE("off: no page has a body, and nobody is read in every frame") { on = false; }
  Session s;
  REQUIRE(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  Behaviour b = s.core.behaviour();
  REQUIRE(b.features.labels);
  b.features.labels = on;
  REQUIRE_FALSE(s.core.set_behaviour(b).has_value());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  const auto tracked = [](const Outputs& o) {
    std::optional<std::vector<std::uint64_t>> out;
    for (const proto::GameCommand& c : o.game) {
      const auto* t = std::get_if<proto::GameCommand::SetTracked>(&c.payload);
      if (t == nullptr) continue;
      out.emplace();
      for (const proto::ChrHandle h : t->handles) out->push_back(h.raw);
    }
    return out;
  };
  constexpr std::uint64_t kKeeper = 0x500;
  Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  if (on) {
    CHECK(tracked(o) == std::vector<std::uint64_t>{kKeeper});  // before a word is said
  } else {
    CHECK_FALSE(tracked(o).value_or(std::vector<std::uint64_t>{}).size() > 0);
  }
  o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the lamp yours?"}}});
  REQUIRE(o.requests.size() == 1);
  // The card with "…" while they think, where one is up.
  std::vector<std::uint64_t> bodies;
  std::vector<std::vector<std::uint64_t>> asked;
  const auto look = [&](const Outputs& out) {
    if (out.ui.page && out.ui.page->surface == proto::Surface::LowerThird) bodies.push_back(out.ui.page->body.raw);
    if (const auto t = tracked(out)) asked.push_back(*t);
  };
  look(o);
  for (int i = 0; i < 12; ++i) {
    s.world(1);
    look(s.last);
  }
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = o.requests[0].id;
  d.text = "Hm. It keeps me as I keep it. ";
  look(s.feed(CoreInput{d}));
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = o.requests[0].id;
  e.chat = proto::ChatResult{};
  look(s.feed(CoreInput{e}));
  // The box is put away, and what they say goes on over their head.
  look(s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", ""}}}));
  for (int i = 0; i < 20; ++i) {
    s.world(1);
    look(s.last);
  }
  REQUIRE_FALSE(bodies.empty());
  for (const std::uint64_t body : bodies) CHECK(body == (on ? kKeeper : 0u));
  for (const auto& t : asked) CHECK((t.empty() || t == std::vector<std::uint64_t>{kKeeper}));
  if (!on) CHECK(std::all_of(asked.begin(), asked.end(), [](const auto& t) { return t.empty(); }));
}

TEST_CASE("content loaded anew while a conversation is open ends it, its request cancelled") {
  Session s;
  CHECK(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  const Outputs said = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Still there?"}}});
  REQUIRE(said.requests.size() == 1);
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(ContentFile{"prompts/invented.md", "changed", ContentOrigin::Override});  // not in the hash
  for (ContentFile& f : files) {
    if (f.path == "identity/personas.toml" && f.origin == ContentOrigin::Override) f.text += "\n# the hash changes\n";
  }
  CHECK(s.core.load_content(files, Realm::Eval).empty());
  const Outputs o = s.feed(CoreInput{CoreInput::Tick{}});
  CHECK(o.ended == EndReason::Fault);
  REQUIRE(o.cancels.size() == 1);
  CHECK(o.cancels[0] == said.requests[0].id);
  s.world(20);  // the targets come back from the new content
  CHECK(s.last.ui.hint.has_value());
}

TEST_CASE("the list of whoever is talked to is asked for, stands in the box, and goes with them") {
  Session s;
  REQUIRE(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  CHECK_FALSE(s.last.rows_want);  // no world yet
  s.world(30);
  REQUIRE(s.last.ui.hint);  // before a talk: of the one the key would reach
  CHECK(s.last.rows_want == s.last.ui.hint->target);
  CHECK(s.last.rows_want == proto::ChrHandle{0x500});
  CHECK_FALSE(s.last.ui.person);  // nothing is known of it yet
  Outputs o = s.feed(rows_of(0x500, kLampwright));
  REQUIRE(o.ui.person);  // for the screen beside them: whose, and what it holds, before a word is said
  CHECK(o.ui.person->body == proto::ChrHandle{0x500});
  CHECK(o.ui.person->name == o.ui.hint->name);
  CHECK(o.ui.person->entries == std::vector<std::string>{"See the lamps", "Ask after the ford"});
  CHECK_FALSE(o.ui.person->talking);
  CHECK_FALSE(o.ui.person->at_hand);  // the game offers nothing with them
  // While the game's own list or question is up, ours is not there. It comes back once that one is gone and the talk with
  // it, a second later: most often their next line follows at once.
  for (const int step : {0, 1, 2, 3, 4, 5, 6}) {  // the window's last reading is step 1's
    s.t += 250;
    proto::WorldSnapshot w = with_keeper(test::world(s.t));
    w.ui.talk_window = step < 2;
    o = s.feed(in(w));
    CAPTURE(step);
    CHECK(o.ui.person.has_value() == (step == 6));
  }
  CHECK_FALSE(o.ui.person->covered);
  const auto tracks = std::ranges::find_if(o.game, [](const proto::GameCommand& c) {
    return std::holds_alternative<proto::GameCommand::SetTracked>(c.payload);
  });
  REQUIRE(tracks != o.game.end());  // their place is wanted in each frame, before anybody speaks
  CHECK(std::get<proto::GameCommand::SetTracked>(tracks->payload).handles[0] == proto::ChrHandle{0x500});
  CHECK(std::get<proto::GameCommand::SetTracked>(tracks->payload).figure);  // and the Tarnished's outline before it
  o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(o.ui.person);
  CHECK(o.ui.person->talking);
  CHECK(o.ui.person->name == o.ui.chat.partner);
  CHECK(o.rows_want == proto::ChrHandle{0x500});
  CHECK(o.ui.chat.offers == std::vector<std::string>{"See the lamps", "Ask after the ford"});
  // The game's own menu over the talk is told, by the HUD's state or by the page's own: nothing is beside them then.
  for (const int over : {1, 2, 0}) {
    s.t += 250;
    proto::WorldSnapshot w = with_keeper(test::world(s.t));
    if (over == 1) w.ui.hud = proto::HudState::ShowAll;
    w.ui.menu_page = over == 2;
    o = s.feed(in(w));
    REQUIRE(o.ui.person);
    CHECK(o.ui.person->covered == (over != 0));
  }
  CHECK(o.ui.chat.view == proto::BoxView::Closed);  // the menu put the box away; the talk key brings it back
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});

  o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"See the lamps"}}});
  REQUIRE(o.requests.size() == 1);
  // The game's words are in the box alone: no word goes with an entry that opens goods, and what is kept says what the
  // Tarnished did.
  REQUIRE(o.commits.size() == 1);
  CHECK(o.commits[0].text == kToTheirWares);
  CHECK(o.ui.chat.history.back().text == "See the lamps");
  const auto titles_of = [](const Outputs& out) {
    CallRecord calls;
    for (const CallNote& n : out.calls) calls.note(n, 1000);
    const auto t = calls.game_titles(out.requests[0].id);
    return std::vector<std::string>(t.begin(), t.end());
  };
  CHECK(titles_of(o).empty());  // the stub's prompt tells no list

  // It opens their goods: the screen is told whose entry it was, until they are put away.
  REQUIRE(o.ui.person);
  CHECK(o.ui.person->open == 1);
  o = s.feed(CoreInput{CoreInput::Tick{}});
  REQUIRE(o.ui.person);
  CHECK(o.ui.person->open == 1);
  o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::PutAway{}}});
  REQUIRE(o.ui.person);
  CHECK_FALSE(o.ui.person->open);

  // One that is talk is said, in the game's words: kept as something asked of them, and named to the call's record, for
  // the files to leave out.
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  s.t += 250;
  (void)s.feed(in(with_keeper(test::world(s.t))));
  o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Ask after the ford"}}});
  if (!o.requests.empty()) {
    REQUIRE(o.commits.size() == 1);
    CHECK(o.commits[0].text == kFromTheList);
    CHECK(titles_of(o) == std::vector<std::string>{"Ask after the ford"});
  }

  // What has changed counts from the next step; what is another's is nobody's here.
  o = s.feed(rows_of(0x500, {kLampwright[1]}));
  CHECK(o.ui.chat.offers == std::vector<std::string>{"Ask after the ford"});
  o = s.feed(rows_of(0x501, kLampwright));
  CHECK(o.ui.chat.offers.empty());
  CHECK_FALSE(o.ui.person);
  o = s.feed(rows_of(0x500, kLampwright));
  CHECK(o.ui.chat.offers.size() == 2);

  // Another world: nothing of it is kept.
  s.t += 250;
  o = s.feed(in(loading(s.t)));
  CHECK_FALSE(o.rows_want);
  CHECK(o.ui.chat.offers.empty());
}

TEST_CASE("goods are asked for in the player's own words as well (0024 §5)") {
  const auto open_after = [](std::string_view line) {
    Session s;
    REQUIRE(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
    (void)s.feed(in(data_ready()));
    (void)s.feed(CoreInput{proto::NetHealth{true}});
    (void)s.feed(in(playthrough_ready()));
    s.world(30);
    (void)s.feed(rows_of(0x500, kLampwright));
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    const Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{std::string(line)}}});
    REQUIRE(o.ui.person);
    REQUIRE(o.commits.size() == 1);
    CHECK(o.commits[0].text == line);  // their own words are kept as any others
    return o.ui.person->open;
  };
  CHECK(open_after("What do you sell?") == 1);
  CHECK_FALSE(open_after("I don't want to buy anything."));
  CHECK_FALSE(open_after("Is the lamp yours?"));
  CHECK_FALSE(open_after("Will you teach me your craft?"));  // no entry of theirs teaches anything
}

TEST_CASE("with the switch off nobody's list is asked for or told") {
  Session s;
  REQUIRE(s.core.load_content(content_with_overrides(), Realm::Eval).empty());
  Behaviour b;
  b.features.offers = false;
  s.core.set_behaviour(b);
  (void)s.feed(in(data_ready()));
  (void)s.feed(CoreInput{proto::NetHealth{true}});
  (void)s.feed(in(playthrough_ready()));
  s.world(30);
  CHECK_FALSE(s.last.rows_want);
  (void)s.feed(rows_of(0x500, kLampwright));
  Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(o.ui.chat.offers.empty());
  o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the lamp yours?"}}});
}
