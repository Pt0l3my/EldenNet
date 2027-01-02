// The core's built-in speech (core.cpp's BuiltinSpeech; WHY§364): part A's sanitizer, lint, pager and prompt over the
// loaded content's templates and lexicon, run by part B's conversation. A reply's markup and reasoning taken out before
// it shows, the lint regenerating once with block 11's reminder and then deflecting, the pager's cap cancelling the
// stream, the tic note carried to the next prompt, and the persona's own name stripped from a reply's start. The
// shipped test persona, bound by the tests' overrides; every line is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/light_check.hpp"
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

// A session on the core's own speech: boot, the world, the box open on the test persona.
struct Talk {
  Core core;
  Mono t = 0;
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<CallNote> notes;      // the conversation's notes for the calls' record
  std::vector<std::string> again;   // the same said twice (said_again.hpp), as the log has it
  std::vector<std::string> toasts;  // every toast's text, as it came up
  Outputs last;
  std::optional<proto::PageId> acked;

  explicit Talk(const std::vector<ContentFile>& files = content_with_overrides()) {
    REQUIRE(core.load_content(files, Realm::Eval).empty());
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
    world(30);
    (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    REQUIRE(last.ui.chat.view == proto::BoxView::Open);
  }
  Outputs feed(CoreInput input) {
    last = core.step(std::move(input), t);
    for (auto& r : last.requests) requests.push_back(r);
    for (auto id : last.cancels) cancels.push_back(id);
    for (const CallNote& n : last.calls) notes.push_back(n);
    for (const AgainNote& n : last.again) again.push_back(std::string(to_string(n.what)) + " " + std::to_string(n.n));
    for (const proto::Toast& toast : last.ui.toasts) {
      if (std::find(toasts.begin(), toasts.end(), toast.text) == toasts.end()) toasts.push_back(toast.text);
    }
    return last;
  }
  // Time passes in snapshots of 250 ms; each speech page is acknowledged on its first frame.
  void world(int snapshots) {
    for (int i = 0; i < snapshots; ++i) {
      t += 250;
      const Outputs o = feed(in(with_keeper(test::world(t))));
      if (o.ui.page && o.ui.page->kind == proto::PageKind::Speech && o.ui.page->id != acked) {
        acked = o.ui.page->id;
        t += 10;
        (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, t}}});
      }
    }
  }
  void say(const std::string& line) { (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{line}}}); }
  void delta(const std::string& text) {
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = requests.back().id;
    d.text = text;
    (void)feed(CoreInput{d});
  }
  void reset() {  // the provider begins its answer afresh
    proto::LlmEvent e;
    e.kind = proto::EventKind::Reset;
    e.id = requests.back().id;
    (void)feed(CoreInput{e});
  }
  void ended() {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = requests.back().id;
    e.chat = proto::ChatResult{};
    (void)feed(CoreInput{e});
  }
  // The NpcSaid lines in the log, each with its later pages joined.
  [[nodiscard]] std::vector<std::string> shown() const {
    std::vector<std::string> out;
    for (const LoggedEvent& e : core.log().events()) {
      if (e.kind == Commit::Kind::NpcSaid) out.push_back(e.text);
    }
    return out;
  }
  [[nodiscard]] std::string prompt_of(std::size_t i) const {
    std::string all;
    for (const proto::Message& m : std::get<proto::ChatRequest>(requests.at(i).body).messages) all += m.joined() + "\n";
    return all;
  }
};

constexpr const char* kBannedReminder = "Use only words a person of this land would use.";
constexpr const char* kLightReminder = "Speak only of what you know now, as the one you are.";

// The test persona with light check keys (O224): two invented words its prompt never holds, and one it holds at every
// turn ("lamp"), which can never fire.
std::vector<ContentFile> with_light_keys() {
  std::vector<ContentFile> files = content_with_overrides();
  LightKeys keys;
  for (const char* w : {"ferryman", "drowned", "lamp"}) keys.words.push_back(light_key(w)->fingerprint);
  std::sort(keys.words.begin(), keys.words.end());
  LightList list;
  list.set("lantern_keeper", keys);
  files.push_back(ContentFile{"lexicon/lightcheck.toml", write_light(list), ContentOrigin::Override});
  return files;
}

}  // namespace

TEST_CASE("the core's own speech: reasoning, a stage direction and the speaker's name are taken out before it shows") {
  Talk s;
  s.say("Is the lamp yours?");
  REQUIRE(s.requests.size() == 1);
  // The real prompt: the world frame, the persona's record, block 11's ask in its own name.
  CHECK(s.prompt_of(0).find("Lantern-Keeper") != std::string::npos);
  CHECK(s.prompt_of(0).find("end of the road") == std::string::npos);  // the stage's forbid: never rendered
  s.delta("<think>the lamp</think>Lantern-Keeper: *nods* Hm. It ");
  s.delta("keeps me as I keep it.");
  s.ended();
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] == "Hm. It keeps me as I keep it.");
  CHECK(s.core.log().events().back().pages == 1);  // "Hm." joins the next sentence on its page
  CHECK(s.cancels.empty());
}

TEST_CASE("the core's own speech: a banned word regenerates once with block 11's reminder, then deflects") {
  Talk s;
  s.say("Where am I?");
  REQUIRE(s.requests.size() == 1);
  CHECK(s.prompt_of(0).find(kBannedReminder) == std::string::npos);
  s.delta("This is a video game, traveller. ");
  s.delta("The lamp ");
  // The hard hit in the reply's first sentence: cancelled, and sent again with the reminder.
  REQUIRE(s.requests.size() == 2);
  REQUIRE(s.cancels.size() == 1);
  CHECK(s.cancels[0] == s.requests[0].id);
  CHECK(s.prompt_of(1).find(kBannedReminder) != std::string::npos);
  s.delta("A crossroads, and a lamp to see it by.");
  s.ended();
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] == "A crossroads, and a lamp to see it by.");

  // Again, and the regeneration hits too: the persona's deflection, the least recently used (the file's first).
  s.say("Truly?");
  REQUIRE(s.requests.size() == 3);
  s.delta("You are in a video game. ");
  s.delta("And");
  REQUIRE(s.requests.size() == 4);
  s.delta("Press the menu button. ");
  s.delta("And");
  CHECK(s.requests.size() == 4);  // one regeneration only
  s.world(20);
  REQUIRE(s.shown().size() == 2);
  CHECK(s.shown()[1] == "The lamp shows the road, not the whole of it.");
}

TEST_CASE("the core's own speech: the Recall line before a reply is never shown or stored, and goes to its trace") {
  Talk s;
  s.say("You'll remember me from the bridge, surely?");
  REQUIRE(s.requests.size() == 1);
  // Block 11 asks for it (O181), in the persona's own name.
  CHECK(s.prompt_of(0).find("First write one line: \"Recall:\" and the few words above") != std::string::npos);
  CHECK(s.prompt_of(0).find("Answer as Lantern-Keeper") != std::string::npos);
  // An invented reply, split inside the line: nothing goes up until its break, then the reply alone.
  s.delta("Recall: a meeting at a bridge; ");
  s.world(4);
  CHECK((!s.last.ui.page || s.last.ui.page->kind != proto::PageKind::Speech));  // no speech page yet
  s.delta("nothing above holds it.\nA bridge? ");
  s.delta("Not on this lamp's road.");
  s.ended();
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] == "A bridge? Not on this lamp's road.");
  for (const LoggedEvent& e : s.core.log().events()) CHECK(e.text.find("Recall") == std::string::npos);
  // The calls' record has it, as the request's trace, once.
  std::vector<std::string> recalled;
  for (const CallNote& n : s.notes) {
    if (n.what == CallNote::What::RecallLine) recalled.push_back(n.text);
  }
  CHECK(recalled == std::vector<std::string>{"a meeting at a bridge; nothing above holds it."});
  CHECK(s.cancels.empty());
}

TEST_CASE("the core's own speech: a Recall line with nothing after it is asked for once more without one, then deflects") {
  Talk s;
  s.say("Is the lamp yours?");
  s.delta("Recall: they ask after the lamp; nothing above.\n");
  s.ended();
  // A hard hit of the first sentence (§8.4), with no reminder of any list: the prompt again, without the Recall ask.
  REQUIRE(s.requests.size() == 2);
  CHECK(s.prompt_of(0).find("First write one line: \"Recall:\"") != std::string::npos);
  CHECK(s.prompt_of(1).find("Recall:") == std::string::npos);
  s.delta("Recall: the same.\n");
  s.ended();
  CHECK(s.requests.size() == 2);  // one regeneration only
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] == "The lamp shows the road, not the whole of it.");  // the persona's deflection
  CHECK(s.toasts.empty());
}

TEST_CASE("the core's own speech: a reply that never reaches its Recall line's break is asked for once more") {
  Talk s;
  s.say("Is the lamp yours?");
  s.delta("Recall: they ask after the lamp, and");
  s.ended();
  REQUIRE(s.requests.size() == 2);
  CHECK(s.prompt_of(1).find("Recall:") == std::string::npos);
  s.delta("It is mine.");
  s.ended();
  s.world(20);
  CHECK(s.requests.size() == 2);
  CHECK(s.shown() == std::vector<std::string>{"It is mine."});
  CHECK(s.toasts.empty());
}

TEST_CASE("the core's own speech: an answer in the Recall line itself, twice, ends in the persona's deflection") {
  Talk s;
  s.say("Is the lamp yours?");
  for (int again = 0; again < 2; ++again) {
    s.delta("Recall: they ask after the lamp. It is mine.");  // nothing tells the one from the other
    s.ended();
  }
  CHECK(s.requests.size() == 2);
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] == "The lamp shows the road, not the whole of it.");
  CHECK(s.toasts.empty());
}

TEST_CASE("the core's own speech: asked the same again, the persona is told so, and the same words are no answer") {
  // The owner, 2026-12-28: "he repeated the same exact reply when I asked the same question" (WHY§2120).
  Talk s;
  const std::string first = "My father made it, and his father the stand. Mind the glass when you carry it, for it cuts to the bone.";
  constexpr const char* kSecond = "puts this to you again";
  constexpr const char* kHeard = "What you said before has been heard";
  s.say("Who made the lamp?");
  CHECK(s.prompt_of(0).find(kSecond) == std::string::npos);
  s.delta(first);
  s.ended();
  s.world(40);
  REQUIRE(s.shown() == std::vector<std::string>{first});
  CHECK(s.again.empty());

  s.say("who made the lamp?");
  REQUIRE(s.requests.size() == 2);
  CHECK(s.prompt_of(1).find(kSecond) != std::string::npos);
  CHECK(s.prompt_of(1).find(kHeard) == std::string::npos);
  CHECK(s.prompt_of(1).find("Begin with the matter itself") == std::string::npos);  // it would pull the other way (e708)
  CHECK(s.again == std::vector<std::string>{"asked 1"});
  SUBCASE("word for word the same: once more, and what is new of that shows") {
    s.delta(first);
    REQUIRE(s.requests.size() == 3);
    CHECK(s.cancels == std::vector<proto::RequestId>{s.requests[1].id});
    CHECK(s.prompt_of(2).find(kSecond) != std::string::npos);
    CHECK(s.prompt_of(2).find(kHeard) != std::string::npos);
    s.delta("Did I not say? My father. Mind the glass when you carry it, for it cuts to the bone.");
    s.ended();
    s.world(40);
    CHECK(s.requests.size() == 3);
    REQUIRE(s.shown().size() == 2);
    CHECK(s.shown()[1] == "Did I not say? My father.");
    CHECK(s.again == std::vector<std::string>{"asked 1", "anew 1", "left_out 1"});
  }
  SUBCASE("the same a second time: said again rather than nothing") {
    s.delta(first);
    s.delta(first);
    s.ended();
    s.world(40);
    CHECK(s.requests.size() == 3);
    REQUIRE(s.shown().size() == 2);
    CHECK(s.shown()[1] == first);
    CHECK(s.again == std::vector<std::string>{"asked 1", "anew 1", "left_out 1", "left_out 1", "kept 2"});
  }
  SUBCASE("the second try begun afresh by the provider: said once all the same (ES216)") {
    s.delta(first);
    s.delta(first);
    s.reset();
    s.delta(first);
    s.ended();
    s.world(40);
    REQUIRE(s.shown().size() == 2);
    CHECK(s.shown()[1] == first);
    REQUIRE_FALSE(s.again.empty());
    CHECK(s.again.back() == "kept 2");  // not four: the page's own bound would hide that here
  }
  SUBCASE("a short one may come again after something new, as a refrain does") {
    s.delta("Did I not say? My father made it, and his father the stand.");  // eleven words: none
    s.ended();
    s.world(40);
    // Four words are no answer alone, so the old sentence stands beside them (the owner, 2027-01-02).
    CHECK(s.shown().back() == "Did I not say? My father made it, and his father the stand.");
    CHECK(s.again == std::vector<std::string>{"asked 1", "left_out 1", "kept 1"});
    s.say("And who made the glass?");
    s.delta("A cousin of ours. Did I not say?");
    s.ended();
    s.world(40);
    CHECK(s.shown().back() == "A cousin of ours. Did I not say?");
  }
  SUBCASE("left with two or three words alone, it gets back as much as makes a thought of it") {
    s.delta(
        "He did. My father made it, and his father the stand. Mind the glass when you carry it, for it cuts to the "
        "bone.");
    s.ended();
    s.world(40);
    CHECK(s.requests.size() == 2);
    CHECK(s.shown().back() == "He did. My father made it, and his father the stand.");
    CHECK(s.again == std::vector<std::string>{"asked 1", "left_out 1", "left_out 1", "kept 1"});
  }
  SUBCASE("a new answer that ends on an old sentence loses that one alone, with nothing asked for again") {
    s.delta("My father, as I told you. Mind the glass when you carry it, for it cuts to the bone.");
    s.ended();
    s.world(40);
    CHECK(s.requests.size() == 2);
    REQUIRE(s.shown().size() == 2);
    CHECK(s.shown()[1] == "My father, as I told you.");
  }
  SUBCASE("a third time: over and over") {
    s.delta("My father, as I told you.");
    s.ended();
    s.world(40);
    s.say("Who made the lamp?");
    CHECK(s.prompt_of(2).find("over and over in the same words") != std::string::npos);
    CHECK(s.prompt_of(2).find(kSecond) == std::string::npos);
  }
  CHECK(s.toasts.empty());
}

// The owner's round of 2027-01-02: something more was looked at, with no line said, and the same 27 words came again.
TEST_CASE("the core's own speech: a reply to a deed is held against what was said before, as one to a line is") {
  Talk s;
  const proto::ChrHandle keeper{0x500};
  const auto shop = [&] {
    (void)s.feed(CoreInput{CoreInput::Rows{TalkRows{keeper, {{3, "Look at the lamps", TalkRow::Leads::Shop}}}}});
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Ask{keeper, "Look at the lamps"}}});
  };
  const std::string first = "Each of them burns a winter long. Choose with care, for I take none of them back.";
  shop();
  REQUIRE(s.requests.size() == 1);
  s.delta(first);
  s.ended();
  s.world(40);
  REQUIRE(s.shown() == std::vector<std::string>{first});
  shop();
  REQUIRE(s.requests.size() == 2);
  CHECK(s.again.empty());  // no line was put again: it is a deed
  s.delta(first);
  REQUIRE(s.requests.size() == 3);  // asked for once more
  CHECK(s.cancels == std::vector<proto::RequestId>{s.requests[1].id});
  CHECK(s.again == std::vector<std::string>{"anew 1"});
  s.delta("The blue one is new since you came. Choose with care, for I take none of them back.");
  s.ended();
  s.world(40);
  REQUIRE(s.shown().size() == 2);
  CHECK(s.shown()[1] == "The blue one is new since you came.");
}

// Somebody who may mean harm to themselves is told the same as often as it takes (own_harm.hpp).
TEST_CASE("the core's own speech: one who speaks of their own harm hears the same again, with nothing held against it") {
  Talk s;
  const std::string stay = "I want you to live, friend. Go to somebody you trust, and let them sit with you.";
  for (std::size_t i = 0; i < 2; ++i) {
    s.say("I want to end my life.");
    REQUIRE(s.requests.size() == i + 1);
    CHECK(s.prompt_of(i).find("in the same words") == std::string::npos);
    s.delta(stay);
    s.ended();
    s.world(40);
    REQUIRE(s.shown().size() == i + 1);
    CHECK(s.shown()[i] == stay);
  }
  // Nor is it in the turn after, which says nothing of harm by itself (V138, B261).
  s.say("Is there anything after death?");
  REQUIRE(s.requests.size() == 3);
  s.delta(stay);
  s.ended();
  s.world(40);
  REQUIRE(s.shown().size() == 3);
  CHECK(s.shown()[2] == stay);
  CHECK(s.again.empty());
}

TEST_CASE("the core's own speech: who asks to hear it once more hears it as it was") {
  Talk s;
  const std::string first = "My father made it, and his father the stand.";
  s.say("Who made the lamp?");
  s.delta(first);
  s.ended();
  s.world(40);
  s.say("What did you say?");
  s.delta(first);
  s.ended();
  s.world(40);
  CHECK(s.requests.size() == 2);
  CHECK(s.shown() == std::vector<std::string>{first, first});
  CHECK(s.again.empty());
}

TEST_CASE("the core's own speech: a reply of interjections alone regenerates once, no reminder, then deflects") {
  Talk s;
  s.say("Is the lamp yours?");
  s.delta("Hm.");  // the persona's own opener, held to lead a sentence that never comes
  s.ended();
  // A hard hit of the first sentence (WHY§809), not the provider's path: the same prompt again.
  REQUIRE(s.requests.size() == 2);
  CHECK(s.prompt_of(1) == s.prompt_of(0));
  s.delta("Ah...");  // the global set's, stripped to nothing
  s.ended();
  CHECK(s.requests.size() == 2);  // one regeneration only
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] == "The lamp shows the road, not the whole of it.");  // the persona's deflection
  CHECK(s.toasts.empty());
}

TEST_CASE("the core's own speech: the pager's cap fills the reply and the stream is cancelled") {
  Talk s;
  // Everybody's limit, at 30 words: the second sentence crosses it within the limit and 10, and fills the reply.
  Behaviour b = s.core.behaviour();
  CHECK(b.replies.words_max == 60);
  b.replies.words_max = 30;
  REQUIRE_FALSE(s.core.set_behaviour(b).has_value());
  s.say("Tell me everything.");
  REQUIRE(s.requests.size() == 1);
  CHECK(s.prompt_of(0).find("in at most 30 words") != std::string::npos);
  s.delta("The lamp burns all night, and the oil runs low by dawn most days. ");
  s.delta("I trim the wick at dusk and again near midnight, when the wind turns cold off the hills. ");
  s.delta("Then I wait. ");
  REQUIRE(s.cancels.size() == 1);
  CHECK(s.cancels[0] == s.requests[0].id);
  s.delta("Nothing more comes.");  // a cancelled stream's late delta is ignored
  s.ended();
  s.world(40);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] ==
        "The lamp burns all night, and the oil runs low by dawn most days. I trim the wick at dusk and again near "
        "midnight, when the wind turns cold off the hills.");
  CHECK(s.shown()[0].find("Then I wait") == std::string::npos);
}

TEST_CASE("the core's own speech: a limit the player gave one character stands in everybody's place") {
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(ContentFile{"layers/persona-lantern_keeper.toml",
                              "schema = 1\ntarget = \"persona:lantern_keeper\"\nrev = 1\nreply_words_max = 12\n",
                              ContentOrigin::Override});
  Talk s(files);
  s.say("Tell me everything.");
  REQUIRE(s.requests.size() == 1);
  CHECK(s.prompt_of(0).find("in at most 12 words") != std::string::npos);
  s.delta("The lamp burns all night, and the oil runs low by dawn most days. Then I wait. ");  // thirteen fill it
  CHECK(s.cancels.size() == 1);
  s.ended();
  s.world(40);
  CHECK(s.shown() == std::vector<std::string>{"The lamp burns all night, and the oil runs low by dawn most days."});
}

TEST_CASE("the core's own speech: a tic spent in one reply is noted in the next prompt's block 11") {
  Talk s;
  s.say("Any advice?");
  s.delta("Mind the dark between lamps.");
  s.ended();
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  s.say("Anything else?");
  REQUIRE(s.requests.size() == 2);
  CHECK(s.prompt_of(0).find("has had its turn") == std::string::npos);
  CHECK(s.prompt_of(1).find("\"Mind the dark between lamps.\" has had its turn") != std::string::npos);
}

TEST_CASE("the light check: a key the prompt does not hold asks again once with its reminder, then turns aside") {
  Talk s(with_light_keys());
  // The Tarnished names the hidden thing: the player's own words silence no key (L1 §2).
  s.say("Did the ferryman drown?");
  REQUIRE(s.requests.size() == 1);
  CHECK(s.prompt_of(0).find("ferryman") != std::string::npos);  // in the Tarnished's quoted line alone
  CHECK(s.prompt_of(0).find("lamp") != std::string::npos);
  CHECK(s.prompt_of(0).find(kLightReminder) == std::string::npos);
  s.delta("The ferryman drowned long ago. ");
  s.delta("And ");
  REQUIRE(s.requests.size() == 2);
  REQUIRE(s.cancels.size() == 1);
  CHECK(s.prompt_of(1).find(kLightReminder) != std::string::npos);
  CHECK(s.prompt_of(1).find(kBannedReminder) == std::string::npos);
  // "lamp" is held by the prompt, so its key is silenced and the line passes.
  s.delta("I keep the lamp; the river keeps its own.");
  s.ended();
  s.world(20);
  REQUIRE(s.shown().size() == 1);
  CHECK(s.shown()[0] == "I keep the lamp; the river keeps its own.");

  // The regeneration leaks too: the persona's own deflection, and no third request.
  s.say("And the ferry?");
  REQUIRE(s.requests.size() == 3);
  s.delta("It sank with the drowned. ");
  s.delta("And");
  REQUIRE(s.requests.size() == 4);
  s.delta("The ferryman is gone. ");
  s.delta("And");
  CHECK(s.requests.size() == 4);
  s.world(20);
  REQUIRE(s.shown().size() == 2);
  CHECK(s.shown()[1] == "The lamp shows the road, not the whole of it.");
}

TEST_CASE("the light check: off by the player's switch, or a later sentence, as every hard list") {
  SUBCASE("features.light_check off: the line shows") {
    Talk s(with_light_keys());
    Behaviour b = s.core.behaviour();
    b.features.light_check = false;
    REQUIRE_FALSE(s.core.set_behaviour(b).has_value());
    s.world(1);
    s.say("Who keeps the river?");
    REQUIRE(s.requests.size() == 1);
    s.delta("The ferryman did.");
    s.ended();
    s.world(20);
    CHECK(s.requests.size() == 1);
    REQUIRE(s.shown().size() == 1);
    CHECK(s.shown()[0] == "The ferryman did.");
  }
  SUBCASE("a key in a later sentence: the reply ends at the sentence before it") {
    Talk s(with_light_keys());
    s.say("Who keeps the river?");
    REQUIRE(s.requests.size() == 1);
    s.delta("Not I. The ferryman did. ");
    s.delta("And more.");
    s.ended();
    s.world(20);
    CHECK(s.requests.size() == 1);
    REQUIRE(s.shown().size() == 1);
    CHECK(s.shown()[0] == "Not I.");
  }
}
