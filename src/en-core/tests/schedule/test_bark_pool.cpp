// Bark pools, part (a) (bark_pool.hpp, bark_lint.hpp; NPC §9.5; S13.2.a slice 9): the pool key, each validation step
// with a failing line, the share of the Tarnished, the buckets, the reply's form and the job's prompt. Every line
// written here is invented, for the shipped militia card.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/core/bark_pool.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/light_check.hpp"
#include "en/core/speech_sanitizer.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

struct Rig {
  Identity id = loaded(builtin_content());
  Lexicon lexicon = lexicon_of(pack_of(builtin_content()));
  SpeechSanitizer sanitizer;
  std::vector<std::string> player = {"Galen Ashmark"};
  std::vector<std::string> kept;

  const Card& militia() const {
    const Card* c = id.cards().find("vulgar_militia");
    REQUIRE(c != nullptr);
    return *c;
  }
  PoolKey key(std::string trigger, std::string ctx) const {
    return PoolKey{"vulgar_militia", militia().hash, "cutthroat", std::move(trigger), std::move(ctx)};
  }
  PoolChecks checks() const {
    PoolChecks c;
    c.card = &militia();
    c.words = &id.cards().words;
    c.lexicon = &lexicon;
    c.sanitizer = &sanitizer;
    c.player_names = player;
    c.key_lines = kept;
    return c;
  }
  PoolBatch run(const PoolKey& k, std::vector<std::string> lines) const { return validate_pool_batch(k, lines, checks()); }
};

// Why the batch's line `i` went, or nothing when it was kept.
std::optional<PoolRejection> rejection(const PoolBatch& b, std::size_t i) {
  for (const PoolRejection& r : b.rejected) {
    if (r.index == i) return r;
  }
  return std::nullopt;
}

const std::vector<std::string> kGood = {
    "Another fool with heavy pockets.", "Grab it, it's getting away!",   "That purse is ours, wanderer.",
    "Spread out, don't let it slip past.", "Cut it down and split the take.", "Easy pickings, this one.",
    "Mind the blade, it's quicker than it looks.", "Surround it. Nobody runs from us.",
    "Your coin or your teeth, choose."};

}  // namespace

TEST_CASE("bark pool: a card key prints and parses back, with its trigger's detail and an idle key's buckets") {
  const PoolKey k{"vulgar_militia", "3fa9c2d1", "cutthroat", "ally_fell", "vs:tarnished"};
  CHECK(k.text() == "vulgar_militia@3fa9c2d1/cutthroat/ally_fell/vs:tarnished");
  REQUIRE(PoolKey::parse(k.text()) == k);
  CHECK(k.base() == "ally_fell");
  CHECK(k.detail().empty());
  CHECK_FALSE(k.vs_other());
  CHECK(k.time() == "-");
  const auto idle = PoolKey::parse("godrick_soldier@81d0e7aa/veteran/idle/limgrave:dusk:rain");
  REQUIRE(idle);
  CHECK(idle->region() == "limgrave");
  CHECK(idle->time() == "dusk");
  CHECK(idle->weather() == "rain");
  const auto answer = PoolKey::parse("demi_human@00ff00ff/runt/answer:ally_fell/vs:other");
  REQUIRE(answer);
  CHECK(answer->base() == "answer");
  CHECK(answer->detail() == "ally_fell");
  CHECK(answer->vs_other());
  for (const char* bad : {"", "a@b/c/d", "a/b/c/d", "a@b/c/d/e/f", "@b/c/d/e", "a@b//d/e", "persona:@1/-/greet/-",
                          "character:x@1/-/greet/-", "a@b@c/d/e/f"}) {
    CAPTURE(bad);
    CHECK_FALSE(PoolKey::parse(bad));
  }
}

TEST_CASE("bark pool: nine fitting lines pass and the batch is accepted, in the reply's order") {
  const Rig r;
  const PoolBatch b = r.run(r.key("engaged", "vs:tarnished"), kGood);
  CHECK(b.rejected.empty());
  CHECK(b.accepted == kGood);
  CHECK(b.ok());
}

TEST_CASE("bark pool: each validation step has a line it rejects") {
  const Rig r;
  std::string long_bytes;
  for (int i = 0; i < 10; ++i) long_bytes += (i ? " " : "") + std::string(12, 'a');
  REQUIRE(long_bytes.size() > kBarkLineMaxBytes);
  const std::vector<std::string> lines = {
      "Get him, quick!",                                         // 0 rule 1
      "You again? Fine.",                                        // 1 rule 2
      "Run back to Aldmere, fool.",                              // 2 rule 4
      "One two three four five six seven eight nine ten more.",  // 3 rule 6, words
      long_bytes,                                                // 4 rule 6, bytes
      "Run. Hide. Fight.",                                       // 5 rule 6, sentences
      "Fresh meat at dawn.",                                     // 6 rule 7
      "Well met, traveller. Pay up.",                            // 7 rule 8
      "Easy loot, time to level up.",                            // 8 step 3
      "Galen, is it? Hand it over.",                             // 9 step 5
      "Line 3: run it down!",                                    // 10 step 9
      "1. Grab the purse.",                                      // 11 step 9
      "Got you, big one!",                                       // 12 step 10, a seed of the key's trigger
      "Hold the line, all of you!",                              // 13 kept: "line" with no colon or number
      "Hold the line, all of you.",                              // 14 step 10, the batch's own
      "Hold the line, all of you, now!",                         // 15 step 10, near (Jaccard 6/7)
      "*grins* Grab its purse!",                                 // 16 kept, the markup gone
      "<think>plan</think>Run it down!",                         // 17 step 1's model text
      "ACT: attack",                                             // 18 step 1's trailer
      "**",                                                      // 19 step 1, nothing left
  };
  const PoolBatch b = r.run(r.key("engaged", "vs:tarnished"), lines);
  const auto rule = [&](std::size_t i, BarkRule want) {
    CAPTURE(i);
    const auto x = rejection(b, i);
    REQUIRE(x);
    CHECK(x->why == PoolReject::Rule);
    REQUIRE(x->rule);
    CHECK(*x->rule == want);
  };
  const auto why = [&](std::size_t i, PoolReject want) {
    CAPTURE(i);
    const auto x = rejection(b, i);
    REQUIRE(x);
    CHECK(x->why == want);
  };
  rule(0, BarkRule::Gendered);
  rule(1, BarkRule::Amnesia);
  rule(2, BarkRule::ProperNoun);
  rule(3, BarkRule::Words);
  rule(4, BarkRule::Bytes);
  rule(5, BarkRule::Sentences);
  rule(6, BarkRule::Context);
  rule(7, BarkRule::Greeting);
  why(8, PoolReject::Hard);
  CHECK(rejection(b, 8)->hard == HardList::Banned);
  why(9, PoolReject::PlayerName);
  why(10, PoolReject::Meta);
  why(11, PoolReject::Meta);
  why(12, PoolReject::Duplicate);
  CHECK_FALSE(rejection(b, 13));
  why(14, PoolReject::Duplicate);
  why(15, PoolReject::NearDuplicate);
  CHECK_FALSE(rejection(b, 16));
  why(17, PoolReject::Meta);
  why(18, PoolReject::Meta);
  why(19, PoolReject::Empty);
  CHECK(b.accepted == std::vector<std::string>{"Hold the line, all of you!", "Grab its purse!"});
  CHECK_FALSE(b.ok());
}

TEST_CASE("bark pool: a cry of one word at a line's start or end is no sentence of its own (rule 6)") {
  const auto count = [](std::string_view line) { return bark_sentences(line); };
  CHECK(count("Ha! You bleed. Good.") == 2);
  CHECK(count("You bleed. Not enough. Ha!") == 2);
  CHECK(count("Ha! You bleed. Not enough. Die!") == 3);  // one a line
  CHECK(count("You bleed. Ha! Not enough.") == 3);       // at its start or its end alone
  CHECK(count("Run. Hide. Fight.") == 3);                // a word with a full stop is said, not cried
  CHECK(count("Got you! Stay down. Fool.") == 3);        // two words are a sentence
  CHECK(count("Ha! Fool.") == 1);
  CHECK(count("Die!") == 1);
  CHECK(count("!") == 1);
  CHECK(count("") == 1);
  const Rig r;
  const PoolBatch b = r.run(r.key("engaged", "vs:tarnished"), {"Ha! Run now. Hide well.", "Ha! Run. Hide. Fight."});
  CHECK(b.accepted == std::vector<std::string>{"Ha! Run now. Hide well."});
  REQUIRE(rejection(b, 1));
  CHECK(rejection(b, 1)->rule == BarkRule::Sentences);
}

TEST_CASE("bark pool: said to the Tarnished, a line never speaks of them as of someone else (Lore's V15)") {
  for (const char* line : {"The Tarnished is mine!", "Cut the Tarnished down.", "This Tarnished bleeds like any other.",
                           "I'll have that Tarnished on my blade!", "Tarnished hits hard, watch it!",
                           "Look, Tarnished still stands.", "Slow now. Tarnished tires at last.",
                           "Run\xE2\x80\x94the Tarnished!", "Ha - this Tarnished again!"}) {
    CAPTURE(line);
    CHECK(of_the_tarnished(line));
  }
  for (const char* line : {"Tarnished, this ends here!", "Stand still, Tarnished!", "Tarnished blood on my boots.",
                           "Your bones break, Tarnished. Is that all?", "Another Tarnished for the pit.",
                           "Come on, Tarnished! Hits like that won't do.", "The purse, Tarnished!", "Get it down!",
                           "The purse \xE2\x80\x94 Tarnished!"}) {
    CAPTURE(line);
    CHECK_FALSE(of_the_tarnished(line));
  }
  const Rig r;
  const std::vector<std::string> lines = {"The Tarnished is mine!", kGood[1], kGood[2], kGood[3], "Stand still, Tarnished!"};
  const auto first = [&](const char* trigger, const char* ctx) { return rejection(r.run(r.key(trigger, ctx), lines), 0); };
  for (const char* moment : {"engaged", "struck_hard", "low_hp", "ally_fell", "foe_fell"}) {
    CAPTURE(moment);
    REQUIRE(first(moment, "vs:tarnished"));
    CHECK(first(moment, "vs:tarnished")->why == PoolReject::ThirdPerson);
  }
  // Called to a comrade, it is right.
  CHECK_FALSE(first("answer:engaged", "vs:tarnished"));
  CHECK_FALSE(first("status_warn:Poison", "vs:tarnished"));
  CHECK_FALSE(first("status_plea:Poison", "vs:tarnished"));
  const PoolBatch b = r.run(r.key("engaged", "vs:tarnished"), {"The Tarnished is mine!", "Tarnished hits hard!", kGood[1]});
  CHECK(b.accepted == std::vector<std::string>{kGood[1]});
  CHECK(pool_reminder(&b).find("never \"the Tarnished\"") != std::string::npos);
}

TEST_CASE("bark pool: the key's kept lines are not repeated, and a near copy of one goes too") {
  Rig r;
  r.kept = {"Another fool with heavy pockets."};
  const PoolBatch b = r.run(r.key("engaged", "vs:tarnished"),
                            {"another fool, with heavy pockets!", "Another fool with heavy pockets here.", kGood[1]});
  CHECK(rejection(b, 0)->why == PoolReject::Duplicate);
  CHECK(rejection(b, 1)->why == PoolReject::NearDuplicate);
  CHECK(b.accepted == std::vector<std::string>{kGood[1]});
}

TEST_CASE("bark pool: a persona's live light key refuses its line as hard, light, and the retry says so (O224)") {
  const Rig r;
  const std::vector<std::string> lines = {"The vexillum is ours, wanderer.", kGood[1], kGood[2]};
  CHECK(r.run(r.key("engaged", "vs:tarnished"), lines).rejected.empty());  // no keys: unchecked
  LightKeys keys;
  keys.words = {light_key("vexillum")->fingerprint};
  PoolChecks c = r.checks();
  c.light = &keys;
  const PoolBatch b = validate_pool_batch(r.key("engaged", "vs:tarnished"), lines, c);
  REQUIRE(rejection(b, 0));
  CHECK(rejection(b, 0)->why == PoolReject::Hard);
  CHECK(rejection(b, 0)->hard == HardList::Light);
  CHECK(b.accepted == std::vector<std::string>{kGood[1], kGood[2]});
  CHECK(pool_reminder(&b) ==
        "Too many lines of the last batch spoke of more than the speaker knows. Speak only of what you know now, as "
        "the one you are.");
  // A line with a key and a banned word is light's: only safety comes before it.
  const std::vector<std::string> banned_too = {"The vexillum, time to level up."};
  const PoolBatch both = validate_pool_batch(r.key("engaged", "vs:tarnished"), banned_too, c);
  REQUIRE(rejection(both, 0));
  CHECK(rejection(both, 0)->hard == HardList::Light);
}

TEST_CASE("bark pool: the Tarnished is named in at most a quarter of the kept lines, the later ones going") {
  const Rig r;
  std::vector<std::string> lines(kGood.begin(), kGood.begin() + 6);  // six that name no one
  const std::vector<std::string> naming = {"Tarnished! Hand over the runes.", "Runes, Tarnished. Now.",
                                           "Down you go, Tarnished.", "Another Tarnished for the pit."};
  lines.insert(lines.end(), naming.begin(), naming.end());
  const PoolBatch b = r.run(r.key("engaged", "vs:tarnished"), lines);
  // Six plain lines keep two that name the Tarnished: two of eight is a quarter.
  REQUIRE(b.accepted.size() == 8);
  CHECK(b.accepted[6] == naming[0]);
  CHECK(b.accepted[7] == naming[1]);
  CHECK(rejection(b, 8)->why == PoolReject::TarnishedShare);
  CHECK(rejection(b, 9)->why == PoolReject::TarnishedShare);
}

TEST_CASE("bark pool: at most a quarter of the kept lines ask anything, and no two begin with the same two words") {
  const Rig r;
  const PoolKey key = r.key("engaged", "vs:tarnished");
  std::vector<std::string> lines(kGood.begin(), kGood.begin() + 6);  // six that ask nothing
  const std::vector<std::string> asking = {"Who sent you here?", "Is that all?", "What, tired already?"};
  lines.insert(lines.end(), asking.begin(), asking.end());
  const PoolBatch b = r.run(key, lines);
  REQUIRE(b.accepted.size() == 8);
  CHECK(b.accepted[7] == asking[1]);
  REQUIRE(rejection(b, 8));
  CHECK(rejection(b, 8)->why == PoolReject::QuestionShare);
  CHECK(pool_reminder(&b) == "Too many lines of the last batch were questions. At most one line in four may ask anything.");
  CHECK(r.run(key, {asking[1]}).accepted.size() == 1);  // one line alone may ask

  const PoolBatch alike = r.run(key, {"Get round behind!", "Stand still, you!", "Stand still and bleed.", "Stand fast!",
                                      "Stand!"});
  REQUIRE(rejection(alike, 2));
  CHECK(rejection(alike, 2)->why == PoolReject::SameStart);
  CHECK_FALSE(rejection(alike, 3));  // one word alike is no matter
  CHECK_FALSE(rejection(alike, 4));  // nor is a bare cry
  CHECK(pool_reminder(&alike).find("began alike") != std::string::npos);
}

TEST_CASE("bark pool: a line alone to the Tarnished (a call-out's reply) may name them, in up to its own count of words") {
  const Rig r;
  const PoolKey key = r.key("addressed", "-:night:rain");
  const std::vector<std::string> naming = {"Your purse, Tarnished, or your throat."};
  CHECK(rejection(r.run(key, naming), 0)->why == PoolReject::TarnishedShare);
  PoolChecks alone = r.checks();
  alone.alone = true;
  alone.words_max = 12;
  const auto run = [&](std::string line) {
    const std::vector<std::string> one = {std::move(line)};
    return validate_pool_batch(key, one, alone);
  };
  CHECK(run(naming[0]).accepted == naming);
  CHECK(run("Come closer and say all that where my knife can hear you.").accepted.size() == 1);  // 12 words
  const PoolBatch longer = run("Come closer now and say all that where my knife can hear you.");  // 13
  REQUIRE(rejection(longer, 0));
  CHECK(*rejection(longer, 0)->rule == BarkRule::Words);
  CHECK(run("A wet night to die in, that.").accepted.size() == 1);  // the hour and the weather are what they are now
  // A place the shout named is not made up; an hour or a sky it named may be false.
  const PoolBatch sea = run("Sea? Salt and teeth, that.");
  REQUIRE(rejection(sea, 0));
  CHECK(*rejection(sea, 0)->rule == BarkRule::Context);
  alone.heard = "Write me a poem about the sea, this fine dawn.";
  CHECK(run("Sea? Salt and teeth, that.").accepted.size() == 1);
  const PoolBatch dawn = run("Dawn finds you dead, that.");
  REQUIRE(rejection(dawn, 0));
  CHECK(*rejection(dawn, 0)->rule == BarkRule::Context);
}

TEST_CASE("bark pool: a vs:other key and greet_npc never name the Tarnished; greet_npc may greet") {
  const Rig r;
  const PoolBatch other = r.run(r.key("ally_fell", "vs:other"), {"Not the Tarnished, but close enough.", kGood[4]});
  REQUIRE(rejection(other, 0));
  CHECK(*rejection(other, 0)->rule == BarkRule::Tarnished);
  CHECK_FALSE(rejection(other, 1));
  const PoolBatch greet = r.run(r.key("greet_npc", "vs:tarnished"),
                                {"Well met, friend. Any coin today?", "Hail, Tarnished, you're late."});
  CHECK_FALSE(rejection(greet, 0));
  REQUIRE(rejection(greet, 1));
  CHECK(*rejection(greet, 1)->rule == BarkRule::Tarnished);
}

TEST_CASE("bark pool: an idle key's time and weather buckets allow their own words, and no others") {
  const Rig r;
  const std::vector<std::string> lines = {"Long night on this path.", "Wet path, wet boots, rain in the cave."};
  const PoolBatch night_rain = r.run(r.key("idle", "-:night:rain"), lines);
  CHECK(night_rain.rejected.empty());
  const PoolBatch night = r.run(r.key("idle", "-:night:-"), lines);
  CHECK_FALSE(rejection(night, 0));
  REQUIRE(rejection(night, 1));
  CHECK(*rejection(night, 1)->rule == BarkRule::Context);
  for (const char* ctx : {"-:-:-", "-:day:-", "limgrave:dawn:fog"}) {
    CAPTURE(ctx);
    const PoolBatch b = r.run(r.key("idle", ctx), lines);
    REQUIRE(rejection(b, 0));
    CHECK(*rejection(b, 0)->rule == BarkRule::Context);
  }
}

TEST_CASE("bark pool: a frostbite status key allows the frost words, and no other status key does") {
  const Rig r;
  const std::vector<std::string> lines = {"The frost bites deep, hold on.", "Frosty fingers, steady now."};
  CHECK(r.run(r.key("status_self:Frostbite", "vs:tarnished"), lines).rejected.empty());
  for (const char* trigger : {"status_self:Poison", "engaged"}) {
    CAPTURE(trigger);
    const PoolBatch b = r.run(r.key(trigger, "vs:tarnished"), lines);
    REQUIRE(rejection(b, 0));
    CHECK(*rejection(b, 0)->rule == BarkRule::Context);
  }
  CHECK(r.key("status_foe:ScarletRot", "vs:other").status() == "scarletrot");
  CHECK(r.key("answer:ally_fell", "vs:other").status().empty());
}

TEST_CASE("bark pool: the shipped context words hold the eight buckets, each word one of the lists") {
  const Identity id = loaded(builtin_content());
  const SeedWords& w = id.cards().words;
  CHECK(w.buckets.size() == 8);
  for (const char* b : {"dawn", "day", "dusk", "night", "fair", "rain", "snow", "fog"}) {
    CAPTURE(b);
    CHECK_FALSE(w.buckets.at(b).empty());
  }
  CHECK(std::count_if(w.context.begin(), w.context.end(),
                      [](const ContextWord& c) { return c.kind == ContextKind::Daylight; }) > 0);
  constexpr std::string_view kPath = "lexicon/context_words.toml";
  const std::string text = shipped_text(kPath);
  CHECK(has_problem(problems_of(shipped_with({over(std::string(kPath), text + "\n[bucket.dusk2]\n")})),
                    "bucket.dusk2"));
  CHECK(has_problem(
      problems_of(shipped_with({over(std::string(kPath), with_replaced(text, "fog = [\"fog\",", "fog = [\"haze\","))})),
      "bucket.fog[0]: must be an entry of `weather`"));
  CHECK(has_problem(problems_of(shipped_with({over(std::string(kPath),
                                                   with_replaced(text, "dusk = [\"evening\",", "dusk = [\"rain\","))})),
                    "bucket.dusk[0]: must be an entry of `time` or `daylight`"));
}

TEST_CASE("bark pool: a reply's lines from its object, from a bare list, or from the last object in the text") {
  CHECK(parse_pool_reply(R"({"lines": ["A.", "B."]})") == std::vector<std::string>{"A.", "B."});
  CHECK(parse_pool_reply(R"(["A.", 3, "B."])") == std::vector<std::string>{"A.", "B."});
  CHECK(parse_pool_reply("Here they are:\n```json\n{\"lines\": [\"A.\"]}\n```") == std::vector<std::string>{"A."});
  CHECK(parse_pool_reply("Lines:\n[\"A.\", \"B.\"]\nDone.") == std::vector<std::string>{"A.", "B."});
  CHECK_FALSE(parse_pool_reply("no json here"));
  CHECK_FALSE(parse_pool_reply(R"({"other": ["A."]})"));
  CHECK_FALSE(parse_pool_reply(R"({"lines": "A."})"));
  nlohmann::json many = {{"lines", nlohmann::json::array()}};
  for (int i = 0; i < 40; ++i) many["lines"].push_back("L" + std::to_string(i));
  CHECK(parse_pool_reply(many.dump())->size() == 2 * kPoolBatchLines);
  const nlohmann::json s = pool_schema();
  CHECK(s["required"] == nlohmann::json::array({"lines"}));
  CHECK(s["properties"]["lines"]["maxItems"] == kPoolBatchLines);
}

TEST_CASE("bark pool: the prompt carries the card, its variant and register, the moment and the latest six lines") {
  const Rig r;
  const std::vector<ContentFile> files = builtin_content();
  std::vector<std::string> recent;
  for (int i = 1; i <= 8; ++i) recent.push_back("Recent line number " + std::to_string(i) + ".");
  PoolPromptInput in;
  in.card = &r.militia();
  in.variant = 0;
  in.key = r.key("engaged", "vs:tarnished");
  in.recent = recent;
  const auto m = pool_messages(files, in);
  REQUIRE(m.has_value());
  REQUIRE(m->size() == 2);
  const auto text = [](const proto::Message& msg) {
    std::string t;
    for (const proto::Part& p : msg.parts) t += p.text;
    return t;
  };
  const std::string sys = text((*m)[0]), user = text((*m)[1]);
  CHECK((*m)[0].role == proto::Role::System);
  CHECK((*m)[1].role == proto::Role::User);
  CHECK(sys.find(r.militia().what_they_are) != std::string::npos);
  CHECK(sys.find(r.militia().variants[0].temperament) != std::string::npos);
  CHECK(sys.find("Speak in everyday words") != std::string::npos);  // the colloquial preset
  CHECK(sys.find("They use no proper names at all.") != std::string::npos);
  CHECK(sys.find("at most 10 words") != std::string::npos);
  CHECK(user.find("has just caught sight of the Tarnished") != std::string::npos);
  CHECK(user.find("The foe in this fight is the Tarnished. At most one line in four uses that word") !=
        std::string::npos);
  // Run V3's sentence (Lore e296), where the line is said to the foe.
  CHECK(user.find("the rest name no one. Said to them it is \"Tarnished\", never \"the Tarnished\".\nLines already") !=
        std::string::npos);
  CHECK(user.find("hour or the sky") == std::string::npos);  // no time or sky given
  CHECK(sys.find("meets every foe for the first time") != std::string::npos);
  CHECK(sys.find("as they or them") != std::string::npos);
  CHECK(sys.find("he, she") == std::string::npos);
  CHECK(user.find("Recent line number 2.") == std::string::npos);
  for (int i = 3; i <= 8; ++i) CHECK(user.find("Recent line number " + std::to_string(i) + ".") != std::string::npos);
  CHECK(user.find("Write 16 different lines") != std::string::npos);
  CHECK(user.find("{\"lines\":") != std::string::npos);
  for (const std::string& never : r.militia().never) CHECK(sys.find(never) == std::string::npos);  // O36

  // The player's notes over the card (NPC §4.5) close its block, before the names it may use.
  Card noted = r.militia();
  noted.instructions = "Spits before every shout.";
  in.card = &noted;
  const std::string with_notes = text((*pool_messages(files, in))[0]);
  CHECK(sys.find("Spits before") == std::string::npos);
  CHECK(with_notes.find("Spits before every shout.\nThey use no proper names at all.") != std::string::npos);
  in.card = &r.militia();

  in.key = r.key("idle", "-:night:rain");
  in.recent = {};
  in.reminder = "Too many lines went for naming a place.";
  const auto idle = pool_messages(files, in);
  REQUIRE(idle.has_value());
  CHECK(text((*idle)[0]) == sys);  // the frame is the card variant's alone
  const std::string u2 = text((*idle)[1]);
  CHECK(u2.find("nothing is happening") != std::string::npos);
  CHECK(u2.find("The time of day: night.") != std::string::npos);
  CHECK(u2.find("The sky: rain is falling.") != std::string::npos);
  CHECK(u2.find("No line calls anyone \"Tarnished\".") != std::string::npos);
  CHECK(u2.find("About half the lines may touch on the hour or the sky") != std::string::npos);
  CHECK(u2.find("Too many lines went for naming a place.") != std::string::npos);
  CHECK(u2.find("already written") == std::string::npos);

  in.key = r.key("ally_fell", "vs:other");
  const auto other = pool_messages(files, in);
  REQUIRE(other.has_value());
  CHECK(text((*other)[1]).find("a foe who is not the Tarnished") != std::string::npos);
  CHECK_FALSE(pool_messages({}, in).has_value());

  // Sheet G1: the status nouns of NPC §7.5, the answered moment, and the foe who fell beside the Tarnished.
  const auto user_of = [&](const char* trigger, const char* ctx) {
    in.key = r.key(trigger, ctx);
    const auto msgs = pool_messages(files, in);
    REQUIRE(msgs.has_value());
    return text((*msgs)[1]);
  };
  // What is said to a comrade speaks of the Tarnished as of someone else: V3's sentence stays out.
  for (const char* k : {"answer:engaged", "status_warn:ScarletRot", "status_plea:ScarletRot"}) {
    const std::string u = user_of(k, "vs:tarnished");
    CHECK(u.find("uses that word for them; the rest name no one.\n") != std::string::npos);
    CHECK(u.find("Said to them") == std::string::npos);
  }
  CHECK(user_of("status_self:ScarletRot", "vs:tarnished").find("suffering from rot.") != std::string::npos);
  CHECK(user_of("status_warn:Hemorrhage", "vs:tarnished").find("suffering from a bad bleed") != std::string::npos);
  CHECK(user_of("status_plea:Frostbite", "vs:other").find("suffering from frostbite, and calls") != std::string::npos);
  CHECK(user_of("status_foe:DeathBlight", "vs:tarnished")
            .find("the Tarnished has just dropped dead of a deathly blight.") != std::string::npos);
  CHECK(user_of("status_foe:Madness", "vs:other").find("suffering from madness.") != std::string::npos);
  CHECK(user_of("answer:ally_fell", "vs:tarnished")
            .find("has just shouted, as one of their own was cut down, and the speaker") != std::string::npos);
  // The Lore session's e231: an answer to a mutter is no shout.
  CHECK(user_of("answer:idle", "-:-:-")
            .find("a comrade nearby has just muttered something at their post, and the speaker answers it.") !=
        std::string::npos);
  CHECK(user_of("answer:idle", "-:-:-").find("shouted") == std::string::npos);
  CHECK(user_of("foe_fell", "vs:tarnished").find("one who fought beside the Tarnished, has just fallen; the Tarnished "
                                                 "still stands.") != std::string::npos);
  CHECK(user_of("foe_fell", "vs:other").find("beside the Tarnished") == std::string::npos);
}
