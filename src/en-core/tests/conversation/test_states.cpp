// The conversation's states and timers (NPC §6.1, §6.2), queue-don't-cancel (§6.3), the endings (§5.7) and the draft
// (§5.4), on a simulated clock with the stubs' speech. All data is invented.
#include <doctest.h>

#include <algorithm>
#include <string>

#include "rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
using proto::ConvState;

TEST_CASE("Closed to Open: the talk key on a conversable persona in a safe context, once the observer allows it") {
  Rig r;
  r.wait(2000);
  r.open();  // within the observer's 3 s: fails closed, silently
  CHECK(r.conv.state() == ConvState::Closed);
  CHECK(r.toasts.empty());
  CHECK_FALSE(r.last.ui.hint.has_value());
  r.wait(1250);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->verb == proto::HintVerb::Speak);
  CHECK(r.last.ui.hint->name == "Lantern-Keeper");
  CHECK(r.last.ui.hint->target == kKeeper);
  r.open();
  CHECK(r.conv.state() == ConvState::Open);
  CHECK(r.conv.partner() == "lantern_keeper");
  const proto::ChatBox& box = r.last.ui.chat;
  CHECK(box.view == proto::BoxView::Open);
  CHECK(box.state == ConvState::Open);
  CHECK(box.partner == "Lantern-Keeper");
  CHECK(box.heard_by == std::vector<std::string>{"Lantern-Keeper"});
  CHECK_FALSE(r.last.ui.hint.has_value());
  REQUIRE(r.of(Commit::Kind::Started).size() == 1);
  CHECK(r.of(Commit::Kind::Started)[0].persona == "lantern_keeper");
  CHECK(r.requests.empty());
}

TEST_CASE("the talk key tells the log what came of it, whom it was for, and who stood nearest when it was for no one") {
  Rig r;
  r.snapshot();
  CHECK(!r.last.key);
  r.open();  // too soon after the game's own talk may have been: silent on the screen
  REQUIRE(r.last.key);
  CHECK(r.last.key->what == "talk_rest");
  CHECK(r.last.key->who == "lantern_keeper");
  CHECK(r.last.key->row == 0);
  CHECK(r.toasts.empty());
  r.step();
  CHECK(!r.last.key);

  r.keeper(30.0f);
  r.wait(3250);
  r.open();
  REQUIRE(r.last.key);
  CHECK(r.last.key->what == "free");  // the box with nobody in it (O255)
  CHECK(r.last.key->who.empty());
  CHECK(r.last.key->row == 81100);
  CHECK(r.last.key->m == doctest::Approx(30.0f));
  r.close(proto::CloseReason::Escape);

  r.keeper(2.5f);
  r.wait(500);
  r.open();
  REQUIRE(r.last.key);
  CHECK(r.last.key->what == "just_met");
  r.wait(3000);
  r.snap.ui.hud = proto::HudState::ShowAll;
  r.wait(250);
  r.open();
  REQUIRE(r.last.key);
  CHECK(r.last.key->what == "menu");
  r.snap.ui.hud = proto::HudState::Default;
  r.wait(3250);
  r.open();
  REQUIRE(r.last.key);
  CHECK(r.last.key->what == "opened");
  CHECK(r.last.key->who == "lantern_keeper");
  r.open();
  REQUIRE(r.last.key);
  CHECK(r.last.key->what == "again");
}

TEST_CASE("the talk key's note never names a character the player wrote: their row stands for them") {
  // Their id is their file's name in the player's own folder, and the note goes to the log.
  Rig r(kWrenRecord, {ContentFile{"characters/p70100.toml",
                                  "schema = 1\nid = \"p70100\"\nrev = 1\n"
                                  "seen = [{ param = 70100, name_id = 1201, entity = 55, bar = 0 }]\n"
                                  "identity = \"You cut reeds by the lake, as your mother did.\"\n",
                                  ContentOrigin::Override}});
  r.remove(kKeeper);
  proto::Chr reed = character(proto::ChrHandle{0x700}, 70100, 2.0f);
  reed.entity = 55;
  r.add(reed);
  r.snapshot();
  r.wait(3250);
  r.open();
  REQUIRE(r.last.key);
  CHECK(r.last.key->what == "opened");
  CHECK(r.last.key->who == "own");
  CHECK(r.last.key->row == 70100);
  CHECK(r.last.key->m == doctest::Approx(2.0f));
}

TEST_CASE("a reply shows in the lower third unless the game says that its subtitles are off") {
  // Not read is not off: the shipped layout may have no place for the setting (snapshot.hpp's Ui).
  const auto shown_on = [](std::optional<bool> setting) {
    Rig r;
    r.snap.ui.subtitles_on = setting;
    r.open_box();
    r.say("Where does the road go?");
    r.delta("The road runs east. ");
    REQUIRE(r.page().has_value());
    REQUIRE(r.page()->kind == proto::PageKind::Speech);
    return r.page()->surface;
  };
  CHECK(shown_on(std::nullopt) == proto::Surface::LowerThird);
  CHECK(shown_on(true) == proto::Surface::LowerThird);
  CHECK(shown_on(false) == proto::Surface::HistoryStrip);
}

TEST_CASE("Open to Awaiting to Streaming to Paging to Open: a reply's pages, each committed when it shows") {
  Rig r;
  r.open_box();
  r.say("  Where does the\troad go?  ");
  CHECK(r.conv.state() == ConvState::Awaiting);
  REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.of(Commit::Kind::PlayerSaid)[0].text == "Where does the road go?");  // cleaned, as sent
  REQUIRE(r.requests.size() == 1);
  const proto::LlmRequest& req = r.requests[0];
  CHECK(req.id >= kConversationRequests);
  CHECK_FALSE(req.epoch.has_value());  // a reply never carries one
  const auto& chat = std::get<proto::ChatRequest>(req.body);
  CHECK(chat.slot == "dialogue");
  CHECK(chat.stop == std::vector<std::string>{"\nThe Tarnished:", "\nTarnished:"});
  CHECK_FALSE(r.page().has_value());  // nothing yet: the card waits 350 ms
  r.wait(400);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->kind == proto::PageKind::Card);
  CHECK(r.page()->speaker == "Lantern-Keeper");
  CHECK(r.of(Commit::Kind::NpcSaid).empty());  // a card is never committed
  r.delta("Hm. The road runs east. Mind");
  CHECK(r.conv.state() == ConvState::Streaming);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->kind == proto::PageKind::Speech);
  CHECK(r.page()->text == "Hm.");
  REQUIRE(r.of(Commit::Kind::NpcSaid).size() == 1);
  CHECK(r.of(Commit::Kind::NpcSaid)[0].text == "Hm.");
  r.delta(" the dark.");
  r.finish();
  CHECK(r.conv.state() == ConvState::Paging);
  r.wait(2000);  // page 0's hold
  CHECK(r.page()->text == "The road runs east.");
  r.wait(2000);
  CHECK(r.page()->text == "Mind the dark.");
  CHECK(r.page()->last);
  r.wait(2000);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK_FALSE(r.page().has_value());
  CHECK(r.of(Commit::Kind::NpcPage).size() == 2);
  REQUIRE(r.log.events().size() == 3);  // Started, PlayerSaid, NpcSaid (grown by both pages)
  CHECK(r.log.events()[2].text == "Hm. The road runs east. Mind the dark.");
  CHECK(r.log.events()[2].pages == 3);
  const proto::ChatBox& box = r.last.ui.chat;
  REQUIRE(box.history.size() == 2);
  CHECK(box.history[1].who == proto::HistoryLine::Who::Npc);
  CHECK(box.history[1].text == "Hm. The road runs east. Mind the dark.");
}

TEST_CASE("The history (proposal 0012 §3.2, §3.3): a reply joins with its first page; each line its listener and time") {
  using Who = proto::HistoryLine::Who;
  Rig r;
  r.open_box();
  r.say("Where does it go?");
  {
    const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
    REQUIRE(h.size() == 1);
    CHECK(h[0].who == Who::Tarnished);
    CHECK(h[0].to == std::optional<Who>{Who::Npc});
    CHECK(h[0].listener == "Lantern-Keeper");
    CHECK(h[0].time == std::optional<proto::Clock>{proto::Clock{18, 30}});
    CHECK_FALSE(h[0].earlier);
  }
  r.delta("Hm. The road runs east. Mind");
  // The owner, 2026-12-25: the subtitles and the box together, as soon as the words are there.
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "Hm.");
  REQUIRE(r.last.ui.chat.history.size() == 2);
  CHECK(r.last.ui.chat.history[1].text == "Hm. The road runs east.");  // all that came, its later pages' too
  r.delta(" the dark.");
  r.finish();
  CHECK(r.page()->text == "Hm.");
  REQUIRE(r.last.ui.chat.history.size() == 2);
  CHECK(r.last.ui.chat.history[1].text == "Hm. The road runs east. Mind the dark.");
  r.wait(4000);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->last);
  CHECK(r.log.events().back().text == "Hm. The road runs east. Mind the dark.");  // each word once
  r.wait(2000);
  REQUIRE(r.conv.state() == ConvState::Open);
  const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
  REQUIRE(h.size() == 2);
  CHECK(h[1].who == Who::Npc);
  CHECK(h[1].speaker == "Lantern-Keeper");
  CHECK(h[1].to == std::optional<Who>{Who::Tarnished});
  CHECK(h[1].listener.empty());
  CHECK(h[1].text == "Hm. The road runs east. Mind the dark.");
  CHECK(h[1].time == std::optional<proto::Clock>{proto::Clock{18, 30}});
}

TEST_CASE("The history's earlier sessions (proposal 0012 §3.3): the file's lines above this session's, the newest kept") {
  using Who = proto::HistoryLine::Who;
  Rig r;
  proto::HistoryLine asked{Who::Tarnished, "", "Is the lamp yours?"};
  asked.to = Who::Npc;
  asked.listener = "Lantern-Keeper";
  asked.time = proto::Clock{6, 5};
  r.conv.seed_history({asked, proto::HistoryLine{Who::Npc, "Lantern-Keeper", "It keeps me as I keep it."}});
  r.open_box();
  r.say("Still?");
  {
    const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
    REQUIRE(h.size() == 3);
    CHECK(h[0] == [&] {
      proto::HistoryLine e = asked;
      e.earlier = true;
      return e;
    }());
    CHECK(h[1].earlier);
    CHECK(h[2].text == "Still?");
    CHECK_FALSE(h[2].earlier);
  }
  // A second seed replaces the first's lines; with 200 in all, the oldest earlier ones go first.
  std::vector<PastLine> many;
  for (int i = 0; i < 250; ++i) {
    many.emplace_back(proto::HistoryLine{Who::Npc, "Lantern-Keeper", "Earlier " + std::to_string(i) + "."},
                      i % 2 == 0 ? "lantern_keeper" : "ferry_warden");
  }
  r.conv.seed_history(many);
  r.wait(250);
  const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
  REQUIRE(h.size() == 200);
  CHECK(h[0].text == "Earlier 51.");
  CHECK(h[198].text == "Earlier 249.");
  CHECK(h[199].text == "Still?");
  // A Forget (MEM §9.5) takes the lines with that character, earlier and today's; the others' stay.
  r.conv.forget("lantern_keeper");
  r.wait(250);
  const std::vector<proto::HistoryLine>& left = r.last.ui.chat.history;
  REQUIRE(left.size() == 100);
  CHECK(left.front().text == "Earlier 51.");
  CHECK(left.back().text == "Earlier 249.");
  r.conv.forget("");
  r.wait(250);
  CHECK(r.last.ui.chat.history.empty());
}

TEST_CASE("The names in hearing (proposal 0012 §3.2): the partner first, whoever is nearer; none when no one hears") {
  Rig r;
  r.hears = std::vector<std::string>{"wren", "lantern_keeper"};  // Augur's order: nearest first
  r.open_box();
  CHECK(r.last.ui.chat.heard_by == std::vector<std::string>{"Lantern-Keeper", "Wren"});
  r.hears = std::vector<std::string>{"lantern_keeper"};
  r.wait(250);
  CHECK(r.last.ui.chat.heard_by == std::vector<std::string>{"Lantern-Keeper"});
  r.hears = std::vector<std::string>{};
  r.wait(250);
  CHECK(r.last.ui.chat.heard_by.empty());
}

TEST_CASE("The history is the playthrough's: a later conversation opens on the earlier lines, 200 at most") {
  Rig r;
  r.open_box();
  r.snap.clock = proto::Clock{6, 5};
  r.say("Hello.");
  r.delta("Hm.");
  r.finish();
  r.wait(2500);
  REQUIRE(r.conv.state() == ConvState::Open);
  r.close(proto::CloseReason::Escape);
  REQUIRE(r.conv.state() == ConvState::Closed);
  r.open_box();
  {
    const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
    REQUIRE(h.size() == 2);
    CHECK(h[0].text == "Hello.");
    CHECK(h[0].time == std::optional<proto::Clock>{proto::Clock{6, 5}});
    CHECK(h[1].text == "Hm.");
  }
  // The newest 200: each line sent is one, its reply another.
  for (int i = 0; i < 100; ++i) {
    r.say("Line " + std::to_string(i) + ".");
    r.delta("Hm.");
    r.finish();
    r.wait(2500);
  }
  {
    const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
    REQUIRE(h.size() == 200);
    CHECK(h[0].text == "Line 0.");
    CHECK(h[198].text == "Line 99.");
  }
  // A playthrough's start empties it.
  r.close(proto::CloseReason::Escape);
  r.conv.start_playthrough();
  r.open_box();
  CHECK(r.last.ui.chat.history.empty());
}

TEST_CASE("Awaiting: a line waits in the one queued slot, a later one replaces it, and it goes at the last page") {
  Rig r;
  r.open_box();
  r.say("First.");
  r.say("Second, replaced.");
  r.say("Third.");
  CHECK(r.conv.queued() == "Third.");
  REQUIRE(r.requests.size() == 1);
  const auto& box = r.last.ui.chat;
  REQUIRE(box.history.size() == 2);
  CHECK(box.history[1].text == "Third.");
  CHECK(box.history[1].waiting);
  r.delta("Hm.");
  r.finish();  // "Hm." is the reply's one page, and its last
  CHECK(r.page()->last);
  CHECK(r.requests.size() == 2);  // dispatched when the last page started showing
  CHECK_FALSE(r.conv.queued().has_value());
  const auto said = r.of(Commit::Kind::PlayerSaid);
  REQUIRE(said.size() == 2);
  CHECK(said[1].text == "Third.");  // the replaced line was never committed
  // The new reply's first page waits for the last page's hold.
  r.delta("Yes. ");
  CHECK(r.page()->text == "Hm.");
  r.wait(2050);
  CHECK(r.page()->text == "Yes.");
}

TEST_CASE("a one-page reply sealed while it streamed: the queued line goes when the stream ends, not at the hold's end") {
  // NPC §6.3, WHY§432: the page was sealed before the reply ended, so it was not marked last when it showed.
  SUBCASE("the page showed before the stream ended") {
    Rig r;
    r.open_box();
    r.say("First.");
    r.say("Then this.");
    r.delta("Hm. ");
    REQUIRE(r.page().has_value());
    CHECK_FALSE(r.page()->last);
    r.wait(500);
    CHECK(r.requests.size() == 1);  // the stream goes on: the page up may not be the last
    r.finish();
    CHECK(r.requests.size() == 2);  // the stream ended with the last page showing: the line goes at once
    CHECK(r.page()->last);
    CHECK_FALSE(r.conv.queued().has_value());
    REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 2);
    // The new reply's first page still waits for the page up to finish its hold.
    r.delta("Yes. ");
    CHECK(r.page()->text == "Hm.");
    r.wait(1600);
    CHECK(r.page()->text == "Yes.");
  }
  SUBCASE("the stream ended before the page showed: the line goes when it shows") {
    Rig r;
    r.auto_ack = false;
    r.open_box();
    r.say("First.");
    r.say("Then this.");
    r.delta("Hm. ");
    REQUIRE(r.page().has_value());
    const proto::PageId id = r.page()->id;
    r.finish();
    r.wait(100);
    CHECK(r.requests.size() == 1);  // not shown yet
    CHECK(r.page()->last);
    r.shown(id);
    CHECK(r.requests.size() == 2);
  }
  SUBCASE("a later page sealed while it streamed: the same when the stream ends during its hold") {
    Rig r;
    r.open_box();
    r.say("First.");
    r.say("Then this.");  // queued while nothing has shown
    r.delta("One. ");
    r.delta("Two. ");
    CHECK(r.page()->text == "One.");
    r.wait(2050);  // page 1's hold ends while the reply streams: page 2 is sealed then, not marked last
    REQUIRE(r.page()->text == "Two.");
    CHECK_FALSE(r.page()->last);
    CHECK(r.requests.size() == 1);
    r.finish();
    CHECK(r.requests.size() == 2);
    CHECK(r.of(Commit::Kind::CutOff).empty());
  }
  SUBCASE("with more left to page when the stream ends, the line waits for the last page to show") {
    Rig r;
    r.open_box();
    r.say("First.");
    r.say("Then this.");
    r.delta("One. Two. ");
    CHECK(r.page()->text == "One.");
    r.finish();
    CHECK(r.requests.size() == 1);  // "Two." is still to come
    r.wait(2050);
    CHECK(r.page()->text == "Two.");
    CHECK(r.page()->last);
    CHECK(r.requests.size() == 2);
  }
}

TEST_CASE("Streaming: a line cuts the reply off after the page up has shown 2 s, its pages dropped, its words kept") {
  Rig r;
  r.open_box();
  r.say("Tell me of the lamp.");
  r.delta("It burns. It burns all night. ");  // and more to come
  CHECK(r.page()->text == "It burns.");
  r.wait(500);
  const proto::RequestId first = r.requests.back().id;
  r.say("Enough.");
  CHECK(std::find(r.cancels.begin(), r.cancels.end(), first) != r.cancels.end());
  REQUIRE(r.of(Commit::Kind::CutOff).size() == 1);
  CHECK(r.requests.size() == 2);
  CHECK(r.conv.state() == ConvState::Awaiting);
  r.delta("As you wish. ");
  CHECK(r.page()->text == "It burns.");  // the page up stays its 2 s (§6.3 step 1)
  r.wait(1550);
  CHECK(r.page()->text == "As you wish.");
  CHECK(r.log.events()[2].cut_off);
  CHECK(r.log.events()[2].text == "It burns. It burns all night.");  // what the open box had shown of it, and no more
}

TEST_CASE("Awaiting to Open: no answer in 20 s gives the uncommitted ... page and a toast") {
  Rig r;
  r.open_box();
  r.say("Hello?");
  r.wait(19900);
  CHECK(r.conv.state() == ConvState::Awaiting);
  r.wait(200);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK(r.cancels.size() == 1);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->kind == proto::PageKind::Failure);
  CHECK(r.page()->text == "\xE2\x80\xA6");
  CHECK(r.toasted("No answer: provider timed out"));
  CHECK(r.of(Commit::Kind::NpcSaid).empty());
  r.wait(2500);
  CHECK_FALSE(r.page().has_value());
}

TEST_CASE("a failed request gives the ... page with its class's toast") {
  const auto run = [](proto::ErrorClass e) {
    Rig r;
    r.open_box();
    r.say("Hello?");
    r.finish(e);
    CHECK(r.conv.state() == ConvState::Open);
    CHECK(r.page()->kind == proto::PageKind::Failure);
    CHECK(r.of(Commit::Kind::NpcSaid).empty());
    return r.toasts;
  };
  CHECK(run(proto::ErrorClass::Auth) == std::vector<std::string>{"API key rejected: paste it again on AI › Models and servers"});
  CHECK(run(proto::ErrorClass::RateLimited) == std::vector<std::string>{"Provider rate limit, try again shortly"});
  CHECK(run(proto::ErrorClass::TotalTimeout) == std::vector<std::string>{"No answer: provider timed out"});
  CHECK(run(proto::ErrorClass::Server) == std::vector<std::string>{"No answer: the provider failed"});
  CHECK(run(proto::ErrorClass::BadRequest) ==
        std::vector<std::string>{"No answer: request refused, see AI › Models and servers"});
}

TEST_CASE("a failed render sends nothing and takes the failed request's path") {
  Rig r;
  r.stub.prompt.refuse = PromptRefusal::OverCap;
  r.open_box();
  r.say("Hello?");
  CHECK(r.requests.empty());
  CHECK(r.page()->kind == proto::PageKind::Failure);
  CHECK(r.of(Commit::Kind::PlayerSaid).size() == 1);
}

TEST_CASE("a name that the prompt itself tells of is no name nobody knows (B182)") {
  auto pack = load_content(rig_content(kWrenRecord));
  REQUIRE(pack.has_value());
  const auto world = Knowledge::build(*pack);
  REQUIRE(world.has_value());
  Rig r;
  r.world_model = &*world;
  r.knowledge.emplace().personas.resize(8);
  std::vector<std::string> unknown;
  SUBCASE("nobody told of them") { unknown = {"Osbert"}; }
  SUBCASE("somebody by has just said the name") { r.overheard = {"Mire just said to you: \"Osbert is late.\""}; }
  SUBCASE("something else was said") {
    r.overheard = {"Mire just said to you: \"Mind the reeds.\""};
    unknown = {"Osbert"};
  }
  SUBCASE("the game's next line, to be told now, names them") {
    r.game_talk = GameTalk{kKeeper, {{41, "Osbert holds the ford."}}, {}};
  }
  SUBCASE("it names somebody else") {
    r.game_talk = GameTalk{kKeeper, {{41, "The ford is drowned."}}, {}};
    unknown = {"Osbert"};
  }
  r.open_box();
  r.say("Who is Osbert?");
  REQUIRE(r.requests.size() == 1);
  CHECK(r.stub.prompt.unknown == unknown);
}

TEST_CASE("a stage's own self (StageSelf): its lines stand in for an answer, however many they are") {
  Rig r(std::string(kWrenRecord) + "[[stages]]\nid = \"undone\"\nwhen = \"runes_held >= 1\"\n[stages.self]\n"
                                   "reply_words_max = 10\ndeflections = [\"Gone.\", \"Can't.\", \"No.\", \"Lost.\"]\n");
  r.knowledge.emplace().personas.resize(8);
  r.remove(kKeeper);
  r.add(character(kWren, 4100, 2.0f));
  r.open_box();
  const auto deflects = [&] {
    r.say("Say the word.");
    r.delta("BANNED word. ");
    r.delta("BANNED again. ");
    REQUIRE(r.page().has_value());
    const std::string shown = r.page()->text;
    r.wait(4000);
    return shown;
  };
  CHECK(deflects() == "Not today.");  // her own, the file's first
  for (Grounding& g : r.knowledge->personas) g.stage = 1;
  // The stage's four, each once: the ring is laid anew when their number changes.
  std::vector<std::string> four;
  for (int i = 0; i < 4; ++i) four.push_back(deflects());
  std::sort(four.begin(), four.end());
  CHECK(four == std::vector<std::string>{"Can't.", "Gone.", "Lost.", "No."});
}

TEST_CASE("a hard lint hit regenerates once, then the persona deflects") {
  Rig r;
  r.open_box();
  r.say("Say the word.");
  r.delta("BANNED word. ");
  CHECK(r.cancels.size() == 1);
  CHECK(r.requests.size() == 2);  // the regeneration
  CHECK_FALSE(r.page().has_value());
  r.delta("BANNED again. ");
  CHECK(r.cancels.size() == 2);
  REQUIRE(r.page().has_value());
  const std::vector<std::string> deflections = {"The lamp shows the road, not the whole of it.",
                                                "Ask again when the wick is longer.",
                                                "Some roads are better walked than described."};
  CHECK(std::find(deflections.begin(), deflections.end(), r.page()->text) != deflections.end());
  CHECK(r.page()->last);
  for (const Commit& c : r.commits) CHECK(c.text.find("BANNED") == std::string::npos);
  // A hit in a later sentence ends the reply at the previous one.
  r.wait(2100);
  r.say("Again.");
  r.delta("Fine. Then BANNED. ");
  CHECK(r.page()->text == "Fine.");
  CHECK(r.page()->last);
}

TEST_CASE("Held: native talk nearby holds what is not shown, resumes 1.5 s after, and drops at 10 s") {
  Rig r;
  r.open_box();
  r.keeper(4.0f);  // the partner beyond 3 m: native talk is someone else's
  r.send("Go on.");  // the box gone with it: what is said is what its pages show
  r.delta("One. Two. ");
  CHECK(r.page()->text == "One.");
  r.snap.ui.talk_cam = true;
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Held);
  CHECK_FALSE(r.page().has_value());  // nothing over the game's own talk
  r.wait(3000);
  r.snap.ui.talk_cam = false;
  r.wait(1250);
  CHECK(r.conv.state() == ConvState::Held);
  r.wait(500);
  CHECK(r.conv.state() != ConvState::Held);
  CHECK(r.page()->text == "One.");  // its hold resumes where it paused
  r.wait(1900);
  CHECK(r.page()->text == "Two.");
  // Held again, past 10 s: the rest is dropped, never committed.
  r.delta("Three. ");
  r.snap.ui.talk_cam = true;
  r.wait(10250);
  CHECK(r.conv.state() == ConvState::Open);
  for (const Commit& c : r.commits) CHECK(c.text.find("Three") == std::string::npos);
  CHECK(r.held == std::vector<std::string>{"began talk", "went_on talk", "began talk", "dropped talk"});
}

TEST_CASE("Held: a line that waits behind a reply dropped at 10 s, or at 30 s, is not lost with it") {
  Rig r;
  r.open_box();
  r.keeper(4.0f);
  r.say("Go on.");
  r.say("And then?");  // the reply has shown nothing yet
  REQUIRE(r.conv.queued() == "And then?");
  SUBCASE("the game's own talk") { r.snap.ui.talk_cam = true; }
  SUBCASE("the overlay hidden") { r.snap.ui.hud = proto::HudState::HideAll; }
  r.wait(250);
  REQUIRE(r.conv.state() == ConvState::Held);
  r.wait(31000);
  r.snap.ui.talk_cam = false;
  r.snap.ui.hud = proto::HudState::Default;
  r.wait(2000);
  bool said = false;
  for (const Commit& c : r.of(Commit::Kind::PlayerSaid)) said = said || c.text == "And then?";
  const bool waits = r.conv.queued() == "And then?";
  const bool back = r.last.ui.chat.draft.find("And then?") != std::string::npos ||
                    r.last.ui.chat.returned_text.find("And then?") != std::string::npos;
  CHECK((said || waits || back));
}

TEST_CASE("the observer passed: another's line near by holds the pages, and the partner's own talk ends ours") {
  Rig r;
  r.observer = true;
  r.open_box();
  r.add(character(kWren, 4100, 6.0f, 40.0f));
  r.say("Go on.");
  r.delta("One. Two. ");
  REQUIRE(r.page().has_value());
  r.snap.ui.talk_speaker = kWren;  // the partner stands at the Tarnished's side, and is not the one who speaks
  r.snap.ui.subtitle = true;
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Held);
  CHECK_FALSE(r.page().has_value());
  r.snap.ui.talk_speaker.reset();  // the subtitle outlasts the record: it is still the other's line
  r.wait(500);
  CHECK(r.conv.state() == ConvState::Held);
  r.snap.ui.subtitle = false;
  r.wait(1750);
  CHECK(r.conv.state() != ConvState::Held);
  CHECK(r.page()->text == "One.");
  r.keeper(5.0f);  // farther than 3 m: before S3 this would have been another's
  r.snap.ui.talk_speaker = kKeeper;
  r.snap.ui.subtitle = true;
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Held);  // the box holds the keyboard: nobody asked for it, and it is waited out
  r.snap.ui.talk_speaker.reset();
  r.snap.ui.subtitle = false;
  r.wait(1750);
  CHECK(r.conv.state() != ConvState::Held);
  CHECK(r.conv.box_open());
  CHECK(r.ended.empty());
  SUBCASE("asked for: the talk camera is theirs") {
    r.snap.ui.talk_cam = true;
    r.snap.ui.talk_speaker = kKeeper;
  }
  SUBCASE("asked for: the pop-up is theirs") {
    r.snap.ui.hud = proto::HudState::PopupMenu;
    r.snap.ui.talk_speaker = kKeeper;
  }
  SUBCASE("the box shut: the game's own key was free for it") {
    r.close(proto::CloseReason::Shut);
    REQUIRE_FALSE(r.conv.box_open());
    REQUIRE(r.conv.state() != ConvState::Closed);
    r.snap.ui.talk_speaker = kKeeper;
  }
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Closed);
  REQUIRE(r.ended.size() == 1);
  CHECK(r.ended[0] == EndReason::NativeTalk);
}

TEST_CASE("the observer passed: what somebody calls out from beyond 8 m, on and on, holds no reply; the partner's own does") {
  Rig r;
  r.observer = true;
  r.open_box();
  r.add(character(kWren, 4100, 30.0f));
  r.send("Go on.");
  r.snap.ui.subtitle = true;
  r.snap.ui.talk_speaker = kWren;
  r.wait(250);
  r.delta("One. Two. ");
  r.wait(250);
  CHECK(r.conv.state() != ConvState::Held);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "One.");
  r.wait(2500);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "Two.");
  // The partner, spoken to from afar, calls out a line of the game's: two lines of theirs at once is one too many.
  r.delta("Three. ");
  r.keeper(12.0f);
  r.snap.ui.talk_speaker = kKeeper;
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Held);
  CHECK_FALSE(r.page().has_value());
}

TEST_CASE("Held: a line sent while the pages are held is answered after the hold, and the talk goes on") {
  Rig r;
  r.open_box();
  r.say("Go on.");
  r.delta("One. Two. ");
  REQUIRE(r.page().has_value());
  SUBCASE("the game's own talk") {
    r.add(character(kWren, 4100, 6.0f, 40.0f));
    r.observer = true;
    r.snap.ui.talk_speaker = kWren;
    r.snap.ui.subtitle = true;
  }
  SUBCASE("a banner") { r.snap.ui.banner = 3; }
  r.wait(3000);
  REQUIRE(r.conv.state() == ConvState::Held);
  REQUIRE(r.conv.box_open());
  r.say("And then?");  // three seconds into the hold
  const std::size_t asked = r.requests.size();
  CHECK(asked == 2);
  r.delta("Three. ");
  r.finish();
  r.wait(2000);
  CHECK_FALSE(r.page().has_value());
  r.snap.ui.talk_speaker.reset();
  r.snap.ui.subtitle = false;
  r.snap.ui.banner.reset();
  r.wait(1750);
  CHECK(r.ended.empty());  // no timer of the talk's runs ahead of the clock, and reads as long past
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "One.");  // the page he was cut off at has its time first
  r.wait(2000);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "Three.");
  r.wait(10000);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK(r.requests.size() == asked);
}

TEST_CASE("an open box has the reply on the frame its first page shows, and through the game's own line over it") {
  Rig r;
  r.auto_ack = false;
  r.observer = true;
  r.open_box();
  r.say("Go on.");
  r.delta("One. Two. ");
  r.finish();
  REQUIRE(r.page().has_value());
  CHECK(r.of(Commit::Kind::NpcSaid).empty());  // shown to nobody yet
  REQUIRE(r.last.ui.chat.history.size() == 2);
  CHECK(r.last.ui.chat.history[1].text == "One. Two.");
  CHECK(r.last.ui.chat.history[1].speaker == "Lantern-Keeper");
  r.shown(r.page()->id);
  REQUIRE(r.last.ui.chat.history.size() == 2);
  CHECK(r.last.ui.chat.history[1].text == "One. Two.");
  // The game's own line: no subtitle of ours over it, and the words stay in the box.
  r.snap.ui.talk_speaker = kKeeper;
  r.snap.ui.subtitle = true;
  r.wait(1000);
  CHECK(r.conv.state() == ConvState::Held);
  CHECK_FALSE(r.page().has_value());
  REQUIRE(r.last.ui.chat.history.size() == 2);
  CHECK(r.last.ui.chat.history[1].text == "One. Two.");
  r.wait(10000);  // over for good: said all the same
  CHECK(r.log.events().back().text == "One. Two.");
  CHECK(r.of(Commit::Kind::NpcSaid).size() == 1);
}

TEST_CASE("a reply that comes while the game's own line plays shows in an open box at once, its subtitles after") {
  Rig r;
  r.observer = true;
  r.open_box();
  r.say("Go on.");
  r.snap.ui.talk_speaker = kKeeper;
  r.snap.ui.subtitle = true;
  r.wait(500);
  REQUIRE(r.conv.state() == ConvState::Held);
  r.delta("One. ");
  r.finish();
  CHECK_FALSE(r.page().has_value());
  REQUIRE(r.last.ui.chat.history.size() == 2);
  CHECK(r.last.ui.chat.history[1].text == "One.");
  r.snap.ui.talk_speaker.reset();
  r.snap.ui.subtitle = false;
  r.wait(2000);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "One.");
  CHECK(r.of(Commit::Kind::NpcSaid).size() == 1);  // said once
  CHECK(r.of(Commit::Kind::NpcPage).empty());
}

TEST_CASE("a line sent from a box that goes: the reply comes without it, and the key goes on with the same talk") {
  Rig r;
  r.open_box();
  r.send("Go on.");
  CHECK_FALSE(r.conv.box_open());
  CHECK(r.ended.empty());
  CHECK(r.last.ui.chat.view == proto::BoxView::Closed);
  CHECK(r.requests.size() == 1);
  CHECK_FALSE(r.last.ui.hint.has_value());  // the reply comes: nothing over them yet
  r.delta("One. Two. ");
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "One.");
  CHECK(r.page()->surface == proto::Surface::LowerThird);
  r.finish();
  r.wait(10000);
  CHECK_FALSE(r.page().has_value());
  CHECK(r.ended.empty());  // the talk goes on: only its box has gone
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->verb == proto::HintVerb::Answer);
  CHECK(r.last.ui.hint->name == "Lantern-Keeper");
  r.open();
  CHECK(r.last.key->what == "again");
  CHECK(r.conv.box_open());
  CHECK_FALSE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.chat.draft.empty());
  CHECK(r.last.ui.chat.history.size() == 2);  // both sides of it
  r.send("And then?");
  CHECK_FALSE(r.conv.box_open());
  CHECK(r.requests.size() == 2);
  CHECK(r.of(Commit::Kind::Started).size() == 1);
  r.delta("Three. ");
  r.finish();
  r.wait(5000);
  r.wait(121000);  // nobody comes back to it: the talk ends as an idle one does
  CHECK(r.ended == std::vector<EndReason>{EndReason::Idle});
}

TEST_CASE("a line being written keeps its talk open: the two minutes without one begin again (NPC §5.7)") {
  Rig r;
  r.observer = true;
  r.open_box();
  const auto typing = [&] { r.ui(proto::UiEvent{proto::UiEvent::Typing{}}); };
  for (int i = 0; i < 3; ++i) {
    r.wait(100000);
    REQUIRE(r.conv.box_open());
    typing();
  }
  CHECK(r.ended.empty());
  r.wait(121000);
  CHECK_FALSE(r.conv.box_open());
  CHECK(r.ended == std::vector<EndReason>{EndReason::Idle});
}

TEST_CASE("the box gone with the line: a line the game calls out meanwhile holds the reply, and never drops it") {
  Rig r;
  r.observer = true;
  r.open_box();
  r.send("Go on.");
  r.snap.ui.talk_speaker = kKeeper;
  r.snap.ui.subtitle = true;
  r.wait(2000);
  CHECK(r.ended.empty());
  CHECK(r.conv.state() == ConvState::Held);
  r.delta("One. ");
  r.finish();
  r.snap.ui.talk_speaker.reset();
  r.snap.ui.subtitle = false;
  r.wait(2000);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "One.");
  r.wait(10000);
  CHECK(r.ended.empty());
  // Nothing on its way any more, and no box: a talk of the game's with them is the player's, and ours ends.
  r.snap.ui.talk_speaker = kKeeper;
  r.snap.ui.subtitle = true;
  r.wait(250);
  CHECK(r.ended == std::vector<EndReason>{EndReason::NativeTalk});
}

TEST_CASE("the observer passed: the game's line of one beyond 8 m keeps the talk key from nobody at hand") {
  Rig r;
  r.observer = true;
  r.wait(3250);
  r.snap.ui.subtitle = true;
  r.snap.ui.talk_speaker = kWren;
  SUBCASE("30 m off") { r.add(character(kWren, 4100, 30.0f)); }
  SUBCASE("so far that no snapshot lists them") {}
  SUBCASE("not listed among more than one snapshot holds, the last of them past 8 m") {
    for (std::uint32_t i = 0; i < 20; ++i) r.add(character(proto::ChrHandle{0x700 + i}, 5100, 9.0f));
  }
  r.wait(250);
  r.open();
  CHECK(r.last.key->what == "opened");
  CHECK(r.conv.box_open());
}

TEST_CASE("the game's line keeps the talk key: within 8 m, asked for, by one who may be near, or before the observer") {
  Rig r;
  r.observer = true;
  r.wait(3250);
  r.snap.ui.subtitle = true;
  r.snap.ui.talk_speaker = kWren;
  SUBCASE("7 m off") { r.add(character(kWren, 4100, 7.0f)); }
  SUBCASE("30 m off, with the talk camera on") {
    r.add(character(kWren, 4100, 30.0f));
    r.snap.ui.talk_cam = true;
  }
  SUBCASE("30 m off, and nobody named") {
    r.add(character(kWren, 4100, 30.0f));
    r.snap.ui.talk_speaker.reset();
  }
  SUBCASE("not listed, and the list is full within 8 m") {
    for (std::uint32_t i = 0; i < 20; ++i) r.add(character(proto::ChrHandle{0x700 + i}, 5100, 4.0f));
  }
  SUBCASE("not listed, and the characters weren't read") {
    r.snap.health.of(proto::Group::World).state = proto::GroupState::Tripped;
  }
  SUBCASE("not listed, and the reading of the characters failed this once") {
    r.snap.health.of(proto::Group::World).faults = 1;
  }
  SUBCASE("30 m off, before the observer passed") {
    r.observer = false;
    r.add(character(kWren, 4100, 30.0f));
  }
  r.wait(250);
  r.open();
  CHECK(r.last.key->what == "native_talk");
  CHECK_FALSE(r.conv.box_open());
}

TEST_CASE("Held: a gate closed on a gap alone holds the talk, asks again when it reopens, and ends at 10 s (S14.1.q)") {
  const auto gap = [](Rig& r, bool on) {
    r.dormant = on;
    r.gap_hold = on;
  };
  const auto cancelled = [](const Rig& r, proto::RequestId id) {
    return std::find(r.cancels.begin(), r.cancels.end(), id) != r.cancels.end();
  };
  const auto said = [](const Rig& r) {
    std::size_t n = 0;
    for (const Commit& c : r.commits) n += c.kind == Commit::Kind::PlayerSaid ? 1 : 0;
    return n;
  };
  SUBCASE("a reply asked for, no page up: cancelled, the box kept, and asked for again at the reopening") {
    Rig r;
    r.open_box();
    r.say("Go on.");
    REQUIRE(r.requests.size() == 1);
    const proto::RequestId first = r.requests.back().id;
    gap(r, true);
    r.wait(250);
    CHECK(r.conv.state() == ConvState::Held);
    CHECK(r.conv.box_open());
    CHECK(r.ended.empty());
    CHECK(cancelled(r, first));
    r.wait(5000);  // the gate's own hold
    CHECK(r.ended.empty());
    gap(r, false);
    r.wait(250);
    REQUIRE(r.requests.size() == 2);
    CHECK(r.requests.back().id != first);
    CHECK(r.conv.state() == ConvState::Awaiting);
    r.delta("Back again. ");
    REQUIRE(r.page().has_value());
    CHECK(r.page()->text == "Back again.");
    CHECK(said(r) == 1);  // the Tarnished's line was said once, and asked for twice
  }
  SUBCASE("a page up: the reply ends there, nothing shows while held, and nothing is asked again") {
    Rig r;
    r.open_box();
    r.send("Go on.");  // the box gone with it: what is said is what its pages show
    r.delta("One. Two. ");
    REQUIRE(r.page().has_value());
    CHECK(r.page()->text == "One.");
    gap(r, true);
    r.wait(250);
    CHECK(r.conv.state() == ConvState::Held);
    CHECK_FALSE(r.page().has_value());
    CHECK(cancelled(r, r.requests.back().id));
    gap(r, false);
    r.wait(250);
    CHECK(r.requests.size() == 1);
    for (const Commit& c : r.commits) CHECK(c.text.find("Two") == std::string::npos);
  }
  SUBCASE("a line typed while held waits, and goes at the reopening") {
    Rig r;
    r.open_box();
    gap(r, true);
    r.wait(250);
    r.say("Are you there?");
    CHECK(r.requests.empty());
    CHECK(said(r) == 0);
    gap(r, false);
    r.wait(250);
    CHECK(r.requests.size() == 1);
    CHECK(said(r) == 1);
  }
  SUBCASE("held past 10 s, the talk ends as a dormant one would") {
    Rig r;
    r.open_box();
    gap(r, true);
    r.wait(9750);
    CHECK(r.ended.empty());
    CHECK(r.conv.box_open());
    r.wait(500);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Dormant});
    CHECK(r.toasted(
        "The talk ends here: EldenNet can't read the game just now. Anything you typed is kept for a minute."));
  }
  SUBCASE("held past 10 s with a line that waits: it is back in the box, before what was typed since") {
    for (const std::string typed : {"", "And who"}) {
      CAPTURE(typed);
      Rig r;
      r.open_box();
      gap(r, true);
      r.wait(250);
      r.say("Are you there?");
      r.wait(10000);
      REQUIRE(r.ended == std::vector<EndReason>{EndReason::Dormant});
      CHECK(said(r) == 0);
      r.close(proto::CloseReason::Shut, typed);  // the box answers the core's close with its own text
      gap(r, false);
      r.wait(250);
      r.open();
      CHECK(r.last.ui.chat.draft == (typed.empty() ? "Are you there?" : "Are you there? And who"));
      CHECK(r.requests.empty());  // a draft: the player sends it, or not
    }
  }
  SUBCASE("any other clause of the gate failing ends it at once") {
    Rig r;
    r.open_box();
    gap(r, true);
    r.wait(250);
    CHECK(r.conv.state() == ConvState::Held);
    r.gap_hold = false;  // still dormant, for another reason now
    r.wait(250);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Dormant});
  }
  SUBCASE("a death while held ends it at once") {
    Rig r;
    r.open_box();
    gap(r, true);
    r.wait(250);
    CHECK(r.conv.state() == ConvState::Held);
    r.snap.player->dead = true;
    r.wait(250);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Death});
  }
  SUBCASE("the idle timer pauses while held") {
    Rig r;
    r.open_box();
    r.wait(115000);
    gap(r, true);
    r.wait(9000);
    gap(r, false);
    r.wait(4750);  // 119.75 s of the talk's own time
    CHECK(r.ended.empty());
    r.wait(500);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Idle});
  }
}

TEST_CASE("Held: the overlay hidden holds the pages until it shows again, and drops them at 30 s") {
  Rig r;
  r.open_box();
  r.say("Go on.");
  r.delta("One. Two. ");
  r.snap.ui.hud = proto::HudState::HideAll;
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Held);
  r.snap.ui.hud = proto::HudState::Default;
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Streaming);
  r.snap.ui.hud = proto::HudState::HideAll;
  r.wait(29500);
  CHECK(r.conv.state() == ConvState::Held);
  r.wait(750);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK(r.held == std::vector<std::string>{"began hidden", "went_on hidden", "began hidden", "dropped hidden"});
}

TEST_CASE("a filmed scene: the box closes without a word, and none comes when it is over") {
  Rig r;
  r.open_box();
  r.snap.ui.hud = proto::HudState::HideAll;
  r.wait(250);
  CHECK(r.last.ui.chat.view == proto::BoxView::Closed);
  CHECK(r.last.ui.toasts.empty());
  r.wait(5000);
  r.snap.ui.hud = proto::HudState::Default;
  r.wait(250);
  CHECK(r.last.ui.toasts.empty());
  // At a menu of the game's it says so, as ever.
  r.open_box();
  r.snap.ui.hud = proto::HudState::ShowAll;
  r.wait(250);
  CHECK(r.last.ui.toasts.size() == 1);
}

TEST_CASE("timers: walking away, idle, an unresolvable partner") {
  SUBCASE("more than 12 m for 2 s") {
    Rig r;
    r.open_box();
    r.keeper(13.0f);
    r.wait(1750);
    CHECK(r.conv.state() == ConvState::Open);
    r.wait(500);
    CHECK(r.conv.state() == ConvState::Closed);
    CHECK(r.ended == std::vector<EndReason>{EndReason::WalkedAway});
  }
  SUBCASE("120 s without a player line") {
    Rig r;
    r.open_box();
    r.wait(119900);
    CHECK(r.conv.state() == ConvState::Open);
    r.wait(200);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Idle});
  }
  SUBCASE("the partner gone from the snapshot for 2 s") {
    Rig r;
    r.open_box();
    r.remove(kKeeper);
    r.wait(1750);
    CHECK(r.conv.state() == ConvState::Open);
    r.wait(500);
    CHECK(r.ended == std::vector<EndReason>{EndReason::NpcState});
  }
}

TEST_CASE("the endings at once: travel, dormant, death, the partner's state, native talk, a degraded group, a fault") {
  const auto ends = [](auto change) {
    Rig r;
    r.open_box();
    change(r);
    r.wait(250);
    CHECK(r.conv.state() == ConvState::Closed);
    REQUIRE(r.ended.size() == 1);
    const auto ended = r.of(Commit::Kind::Ended);
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].reason == r.ended[0]);
    return r.ended[0];
  };
  CHECK(ends([](Rig& r) { r.loading = true; }) == EndReason::Travel);
  CHECK(ends([](Rig& r) { r.dormant = true; }) == EndReason::Dormant);
  CHECK(ends([](Rig& r) { r.snap.player->dead = true; }) == EndReason::Death);
  CHECK(ends([](Rig& r) { r.keeper(2.5f).dead = true; }) == EndReason::NpcState);
  CHECK(ends([](Rig& r) { r.keeper(2.5f).team = 6; }) == EndReason::NpcState);
  CHECK(ends([](Rig& r) { r.snap.ui.talk_cam = true; }) == EndReason::NativeTalk);  // the partner within 3 m
  CHECK(ends([](Rig& r) { r.snap.health.of(proto::Group::Flags).state = proto::GroupState::Tripped; }) ==
        EndReason::Degraded);
  Rig f;
  f.open_box();
  f.close(proto::CloseReason::Fault);
  CHECK(f.ended == std::vector<EndReason>{EndReason::Fault});
  CHECK(f.toasted("Conversation closed after a fault in EldenNet."));
}

TEST_CASE("a refused box names the holder GraceUI gives, a not-now one its reason; anything else in generic words") {
  // WHY§442: the Close's detail is the holder's mod id (GraceUI's menu is "graceui") or the overlay's word for why.
  const auto toast_for = [](proto::CloseReason why, const std::string& detail) {
    Rig r;
    r.open_box();
    r.ui(proto::UiEvent{proto::UiEvent::Close{why, "", detail}});
    CHECK(r.ended == std::vector<EndReason>{EndReason::Closed});  // no line yet: the conversation never began
    REQUIRE(r.toasts.size() == 1);
    return r.toasts.front();
  };
  using proto::CloseReason;
  CHECK(toast_for(CloseReason::Refused, "graceui") == "Chat cannot take the keyboard: GraceUI's menu has the controls.");
  CHECK(toast_for(CloseReason::Refused, "another-mod") ==
        "Chat cannot take the keyboard: another mod (another-mod) has the controls.");
  // Not an id as GraceUI checks one (GraceUI's own fallback, a quote, a space, too long, empty): never repeated.
  for (const char* odd : {"a mod", "Mod\"X", "x", "", "abcdefghijklmnopqrstuvwxyz0123456789"}) {
    CAPTURE(odd);
    CHECK(toast_for(CloseReason::Refused, odd) == "Chat cannot take the keyboard: another mod has the controls.");
  }
  CHECK(toast_for(CloseReason::Refused, "eldennet") == "Chat cannot take the keyboard just now.");
  CHECK(toast_for(CloseReason::NotNow, "danger") == "Chat cannot take the keyboard: danger is near.");
  CHECK(toast_for(CloseReason::NotNow, "loading") == "Chat cannot take the keyboard while the game loads.");
  CHECK(toast_for(CloseReason::NotNow, "game_menu") == "Chat cannot take the keyboard while a game menu is open.");
  CHECK(toast_for(CloseReason::NotNow, "not_ready") == "Chat cannot take the keyboard just now.");
  CHECK(toast_for(CloseReason::NotNow, "another-mod") == "Chat cannot take the keyboard just now.");
}

TEST_CASE("Esc: at once with nothing pending; with a reply pending it closes the box, and no press ends it sooner") {
  SUBCASE("nothing pending") {
    Rig r;
    r.open_box();
    r.close(proto::CloseReason::Escape, "a half line");
    CHECK(r.ended == std::vector<EndReason>{EndReason::Closed});
  }
  SUBCASE("the reply paces out, then the conversation ends") {
    Rig r;
    r.open_box();
    r.say("Go on.");
    r.delta("One. Two. ");
    r.close(proto::CloseReason::Escape);
    CHECK_FALSE(r.conv.box_open());
    CHECK(r.conv.state() == ConvState::Streaming);
    CHECK(r.page()->text == "One.");
    r.finish();
    r.wait(4100);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Closed});
    CHECK(r.of(Commit::Kind::NpcPage).size() == 1);  // "Two." showed
  }
  SUBCASE("there is no second Esc: one after the box has closed changes nothing, and the reply paces out") {
    // WHY§461 (the owner, GraceUI's G39 (c)): with the box closed Esc is the game's; were one to reach the core all
    // the same, it neither ends the conversation nor stops the reply.
    Rig r;
    r.open_box();
    r.say("Go on.");
    r.delta("One. Two. ");
    r.close(proto::CloseReason::Escape);
    r.close(proto::CloseReason::Escape, "never typed");
    CHECK(r.ended.empty());
    CHECK(r.cancels.empty());
    CHECK(r.conv.state() == ConvState::Streaming);
    r.finish();
    r.wait(4100);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Closed});
    CHECK(r.of(Commit::Kind::NpcPage).size() == 1);  // "Two." showed all the same
    CHECK(r.cancels.empty());
  }
  SUBCASE("and a reply that fails ends it too, once its word has been up") {
    Rig r;
    r.open_box();
    r.say("Go on.");
    r.close(proto::CloseReason::Escape);
    r.finish(proto::ErrorClass::Server);
    r.wait(500);
    REQUIRE(r.page().has_value());
    CHECK(r.page()->kind == proto::PageKind::Failure);
    r.wait(8000);
    CHECK(r.ended == std::vector<EndReason>{EndReason::Closed});  // not left open, and everyone else held, for 120 s
  }
  SUBCASE("the box opened again while the reply paces: the conversation goes on after it") {
    Rig r;
    r.open_box();
    r.say("Go on.");
    r.delta("One. Two. ");
    r.close(proto::CloseReason::Escape);
    r.wait(400);
    r.open();
    CHECK(r.conv.box_open());
    r.finish();
    r.wait(4100);
    CHECK(r.ended.empty());
    CHECK(r.conv.box_open());
    r.close(proto::CloseReason::Escape);  // nothing pending now: at once
    CHECK(r.ended == std::vector<EndReason>{EndReason::Closed});
  }
}

TEST_CASE("danger closes the box at once and keeps the draft; pages pace on; 10 s of it ends the conversation") {
  Rig r;
  r.open_box();
  r.say("Go on.");
  r.delta("One. Two. ");
  proto::Chr wolf = character(kWolf, 9900, 10.0f);
  wolf.team = 6;
  r.add(wolf);
  r.wait(250);
  CHECK_FALSE(r.conv.box_open());
  CHECK(r.last.ui.chat.view == proto::BoxView::Closed);
  CHECK(r.toasted("The moment has passed."));
  CHECK(r.page()->text == "One.");  // shown pages keep pacing
  r.close(proto::CloseReason::Shut, "my half line");
  // The danger clears in time: the talk key reopens the box on the same target, with the draft.
  r.remove(kWolf);
  r.wait(1000);
  CHECK(r.conv.state() != ConvState::Closed);
  r.open();
  CHECK(r.conv.box_open());
  CHECK(r.last.ui.chat.draft == "my half line");
  // Danger again, for 10 s.
  r.add(wolf);
  r.wait(9900);
  CHECK(r.conv.state() != ConvState::Closed);
  r.wait(500);
  CHECK(r.ended == std::vector<EndReason>{EndReason::Danger});
}

TEST_CASE("the draft is kept 60 s for its target") {
  Rig r;
  r.open_box();
  r.close(proto::CloseReason::FocusLost, "kept for later");
  r.open();
  CHECK(r.last.ui.chat.draft == "kept for later");
  r.close(proto::CloseReason::Escape, "after the end");
  CHECK(r.conv.state() == ConvState::Closed);
  r.wait(30000);
  r.open();
  CHECK(r.last.ui.chat.draft == "after the end");
  r.close(proto::CloseReason::Escape, "too old");
  r.wait(60100);
  r.open();
  CHECK(r.last.ui.chat.draft.empty());
}

TEST_CASE("a line that waited when the talk ended is the next box's draft; one that went is not") {
  Rig r;
  r.open_box();
  r.say("Go on.");
  r.say("And then?");  // waits behind the reply
  REQUIRE(r.conv.queued() == "And then?");
  proto::Chr wolf = character(kWolf, 9900, 10.0f);
  wolf.team = 6;
  r.add(wolf);
  r.wait(250);
  r.close(proto::CloseReason::Shut, "");
  r.wait(10500);
  REQUIRE(r.ended == std::vector<EndReason>{EndReason::Danger});
  r.remove(kWolf);
  r.wait(1000);
  r.open();
  REQUIRE(r.conv.box_open());
  CHECK(r.last.ui.chat.draft == "And then?");
  r.say("And then?");  // sent now: gone from the store
  r.close(proto::CloseReason::Escape, "");
  r.delta("One. ");
  r.wait(60000);
  r.open();
  CHECK(r.last.ui.chat.draft.empty());
}

TEST_CASE("the sheet's link to its settings' page closes the box as the menu key does: draft kept, no ending") {
  // Proposal 0012 §3.6, WHY§1300: GraceUI's open_page hands the box's input to its menu.
  Rig r;
  r.open_box();
  r.close(proto::CloseReason::OpenPage, "half a line");
  CHECK_FALSE(r.conv.box_open());
  CHECK(r.conv.state() != ConvState::Closed);
  CHECK(r.ended.empty());
  r.open();
  CHECK(r.conv.box_open());
  CHECK(r.last.ui.chat.draft == "half a line");
}

TEST_CASE("a box GraceUI refuses at its opening keeps the draft for the next, within the first 60 s") {
  // WHY§586: GraceUI's danger close keeps the draft; the talk key during that danger, which the core does not count,
  // reopens the box, GraceUI answers not now (the close carries no draft: the box never held input), and the
  // conversation ends with no line said. The draft comes back at the next opening, its 60 s from the first close.
  for (const proto::CloseReason why : {proto::CloseReason::NotNow, proto::CloseReason::Refused}) {
    CAPTURE(static_cast<int>(why));
    Rig r;
    r.open_box();
    r.close(proto::CloseReason::InputLost, "my half line");
    r.wait(1000);
    r.open();
    CHECK(r.last.ui.chat.draft == "my half line");
    r.ui(proto::UiEvent{proto::UiEvent::Close{why, "", why == proto::CloseReason::NotNow ? "danger" : "graceui"}});
    CHECK(r.ended == std::vector<EndReason>{EndReason::Closed});
    r.wait(1000);
    r.open();
    REQUIRE(r.conv.box_open());
    CHECK(r.last.ui.chat.draft == "my half line");
    // Refused again, then 60 s from the first close: gone.
    r.ui(proto::UiEvent{proto::UiEvent::Close{why, "", "danger"}});
    r.wait(58100);
    r.open();
    CHECK(r.last.ui.chat.draft.empty());
  }
  // A line sent from the box: the store's copy goes with it, so that no later box offers what was sent, even where
  // no close of the box's came after the line (here the core's own danger close, which the rig never answers).
  Rig r;
  r.open_box();
  r.close(proto::CloseReason::FocusLost, "sent at once");
  r.open();
  REQUIRE(r.last.ui.chat.draft == "sent at once");
  r.say("sent at once");
  proto::Chr wolf = character(kWolf, 9900, 10.0f);
  wolf.team = 6;
  r.add(wolf);
  r.wait(10500);
  CHECK(r.ended == std::vector<EndReason>{EndReason::Danger});
  r.remove(kWolf);
  r.wait(1000);
  r.open();
  REQUIRE(r.conv.box_open());
  CHECK(r.last.ui.chat.draft.empty());
}

TEST_CASE("Retarget: the talk key on another conversable persona ends this one after its page and opens that one") {
  Rig r;
  r.add(character(kWren, 4100, 6.0f, 40.0f));
  r.open_box();
  CHECK(r.conv.partner() == "lantern_keeper");
  r.close(proto::CloseReason::FocusLost);
  r.snap.player->locked_on = kWren;  // rule 3, the lock-on target
  r.wait(750);
  r.open();
  CHECK(r.ended == std::vector<EndReason>{EndReason::Retarget});
  CHECK(r.conv.partner() == "wren");
  CHECK(r.conv.box_open());
  CHECK(r.of(Commit::Kind::Started).size() == 2);
}

TEST_CASE("`@` (proposal 0012 §3.5): a line for another who hears moves the box to them, the line theirs") {
  Rig r;
  r.add(character(kWren, 4100, 6.0f, 40.0f));
  r.hears = std::vector<std::string>{"wren", "lantern_keeper"};
  r.open_box();
  CHECK(r.last.ui.chat.heard_by == std::vector<std::string>{"Lantern-Keeper", "Wren"});
  CHECK(r.last.ui.chat.heard_keys == std::vector<std::string>{"lantern_keeper", "wren"});
  r.ui(proto::UiEvent{proto::UiEvent::Submit{"Will you mend my net?", "wren"}});
  CHECK(r.ended == std::vector<EndReason>{EndReason::Retarget});
  CHECK(r.conv.partner() == "wren");
  CHECK(r.conv.box_open());
  CHECK(r.last.ui.chat.partner == "Wren");
  CHECK(r.last.ui.chat.draft.empty());
  const auto said = r.of(Commit::Kind::PlayerSaid);
  REQUIRE(said.size() == 1);
  CHECK(said[0].persona == "wren");
  CHECK(said[0].text == "Will you mend my net?");
  CHECK(r.requests.size() == 1);
  // The history: "You › Wren".
  const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
  REQUIRE_FALSE(h.empty());
  CHECK(h.back().who == proto::HistoryLine::Who::Tarnished);
  CHECK(h.back().listener == "Wren");
  CHECK(h.back().text == "Will you mend my net?");
  CHECK(r.last.ui.chat.returned == 0);
}

TEST_CASE("`@` the partner is a line as any other; `@` one who does not hear gives the line back with a note") {
  Rig r;
  r.add(character(kWren, 4100, 6.0f, 40.0f));
  r.hears = std::vector<std::string>{"lantern_keeper"};
  r.open_box();
  r.ui(proto::UiEvent{proto::UiEvent::Submit{"Still burning?", "lantern_keeper"}});
  CHECK(r.ended.empty());
  REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.of(Commit::Kind::PlayerSaid)[0].persona == "lantern_keeper");
  r.delta("It is.");
  r.finish();
  r.wait(6000);
  // Wren is near but out of hearing: nothing is sent or ended, and the line comes back as typed, with its note.
  const std::size_t sent = r.requests.size();
  r.ui(proto::UiEvent{proto::UiEvent::Submit{"Will you mend my net?", "wren"}});
  CHECK(r.ended.empty());
  CHECK(r.conv.partner() == "lantern_keeper");
  CHECK(r.requests.size() == sent);
  CHECK(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.last.ui.chat.returned == 1);
  CHECK(r.last.ui.chat.returned_text == "@Wren Will you mend my net?");
  CHECK(r.last.ui.chat.returned_note == "Wren cannot hear you now.");
  // A persona the content does not know: the line alone, and "They".
  r.ui(proto::UiEvent{proto::UiEvent::Submit{"Hello?", "nobody_known"}});
  CHECK(r.last.ui.chat.returned == 2);
  CHECK(r.last.ui.chat.returned_text == "Hello?");
  CHECK(r.last.ui.chat.returned_note == "They cannot hear you now.");
}

TEST_CASE("on an end the input epoch moves and own-initiative lines stay quiet for 3 s") {
  Rig r;
  const auto e0 = r.conv.epoch();
  r.open_box();
  CHECK(r.conv.epoch() == e0 + 1);
  r.close(proto::CloseReason::Escape);
  CHECK(r.conv.epoch() == e0 + 2);
  CHECK(r.conv.barks_quiet_until() == r.now + 3000);
}

TEST_CASE("a game banner stops the box opening but never closes an open one (O108)") {
  Rig r;
  r.open_box();
  r.snap.ui.banner = 3;
  r.wait(500);
  CHECK(r.conv.box_open());
  CHECK_FALSE(r.toasted("The moment has passed."));
  r.close(proto::CloseReason::Escape, "a half line");
  REQUIRE_FALSE(r.conv.box_open());
  r.open();  // the banner still shows: the box does not open
  CHECK_FALSE(r.conv.box_open());
  r.snap.ui.banner.reset();
  r.wait(500);
  r.open();
  CHECK(r.conv.box_open());
}

TEST_CASE("Target rule 0: a persona's line to the Tarnished within 10 s is answered: the hint, opened_by, block 6") {
  Rig r;
  r.add(character(kWren, 4100, 1.5f, 0.0f));  // nearer and dead ahead: rules 3 to 5 would pick Wren
  r.wait(3250);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->verb == proto::HintVerb::Speak);
  CHECK(r.last.ui.hint->target == kWren);
  // The Lantern-Keeper's own line has just shown (own_lines.hpp): the hint answers it, and so does the key.
  r.answer = ConversationWorld::Answer{kKeeper, "Traveller, a word by the lamp.", 0x4000'0001u};
  r.wait(250);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->verb == proto::HintVerb::Answer);
  CHECK(r.last.ui.hint->name == "Lantern-Keeper");
  CHECK(r.last.ui.hint->target == kKeeper);
  r.open();
  REQUIRE(r.conv.state() == ConvState::Open);
  CHECK(r.conv.partner() == "lantern_keeper");
  REQUIRE(r.of(Commit::Kind::Started).size() == 1);
  CHECK(r.of(Commit::Kind::Started)[0].opened_by == std::optional<std::uint32_t>{0x4000'0001u});
  // The box's history strip opens on the line the Tarnished answers, and it is block 6's first NPC turn.
  const std::vector<proto::HistoryLine>& strip = r.last.ui.chat.history;
  REQUIRE(strip.size() == 1);
  CHECK(strip[0].who == proto::HistoryLine::Who::Npc);
  CHECK(strip[0].speaker == "Lantern-Keeper");
  CHECK(strip[0].text == "Traveller, a word by the lamp.");
  r.say("What of the oil?");
  REQUIRE(r.stub.prompt.history.size() == 1);
  CHECK(r.stub.prompt.history[0].who == Turn::Who::Persona);
  CHECK(r.stub.prompt.history[0].text == "Traveller, a word by the lamp.");
}

TEST_CASE("Target rule 0 waits for its speaker to be one the key would open on; without it, opened_by is the player") {
  Rig r;
  r.wait(3250);
  r.answer = ConversationWorld::Answer{kWren, "A word.", 0x4000'0002u};  // Wren is not here: rule 0 does not apply
  r.wait(250);
  REQUIRE(r.last.ui.hint.has_value());
  CHECK(r.last.ui.hint->verb == proto::HintVerb::Speak);
  r.open();
  REQUIRE(r.of(Commit::Kind::Started).size() == 1);
  CHECK(r.conv.partner() == "lantern_keeper");
  CHECK_FALSE(r.of(Commit::Kind::Started)[0].opened_by.has_value());
}
