// Block 8 and block 6 (a) from memory (memory.hpp; MEM §2.2, §2.3, §2.4, §4.2 to §4.4): the journal's form and its
// protected keepsake, MEM §4.3's example rendered on the shipped templates word for word, the facts' words, the first
// meeting's single line, the cap's trim order, block 6 (a)'s header when things have moved on, and T5: blocks 1 to 5
// byte for byte the same with block 8 or without. Invented data throughout.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/dialogue_prompt.hpp"
#include "en/core/facts.hpp"
#include "en/core/memory.hpp"
#include "en/core/speech_content.hpp"

using namespace en;
using namespace en::core;

namespace {

constexpr proto::Pt kMin = 60000;

proto::PersonaFacts facts(std::vector<std::pair<std::string, std::string>> kv) {
  proto::PersonaFacts f;
  f.persona = "kale";
  std::sort(kv.begin(), kv.end());
  for (auto& [k, v] : kv) f.facts.push_back(proto::FactRow{k, v, 1, 0});
  return f;
}

Keepsake keep(std::string id, std::string text, Keepsake::Basis basis, double weight, proto::Pt updated,
              std::optional<std::string> check = std::nullopt) {
  Keepsake k;
  k.id = std::move(id);
  k.text = std::move(text);
  k.basis = basis;
  k.weight = weight;
  k.check_key = std::move(check);
  k.since_pt = updated;
  k.updated_pt = updated;
  return k;
}

// MEM §4.3's example: Wren, three meetings, one blow a moment ago, wary, three keepsakes in their three groups.
Journal example() {
  Journal j;
  j.version = 3;
  j.summary = "The newcomer called Wren came in from the grassland and asked after the castle.";
  j.disposition = -1;
  j.told_name = "Wren";
  j.told_name_verified = true;
  j.keepsakes = {
      keep("k1", "They mean to take the castle on the cliffs, or so they say.", Keepsake::Basis::Said, 0.6, 20 * kMin),
      keep("k2", "They claim to have killed the lord of the castle.", Keepsake::Basis::Said, 0.6, 70 * kMin,
           "slew:godrick"),
      keep("k3", "The Tarnished struck me in my own shop and called it an accident.", Keepsake::Basis::Seen, 0.75,
           202 * kMin),
  };
  return j;
}

proto::PersonaFacts example_facts() {
  return facts({{"met_count", "3"},
                {"times_attacked", "1"},
                {"last_attacked_pt", std::to_string(200 * kMin)},
                {"last_met_pt", std::to_string(202 * kMin)},
                {"verified:slew:godrick", "1"}});
}

struct Shipped {
  ContentPack pack;
  std::shared_ptr<const DialoguePrompt> prompt;
  Shipped() {
    auto p = load_content(builtin_content());
    REQUIRE(p.has_value());
    pack = std::move(*p);
    auto speech = load_speech(pack);
    REQUIRE(speech.has_value());
    prompt = speech->prompt;
  }
  std::vector<proto::Message> render(const TarnishedBlock* block, std::span<const Turn> earlier = {},
                                     bool moved_on = false, std::span<const Turn> history = {}) {
    const auto idx =
        std::find_if(pack.personas.begin(), pack.personas.end(), [](const Persona& p) { return p.id == "kale"; });
    REQUIRE(idx != pack.personas.end());
    const nlohmann::json record = idx->resolved(0);
    const std::vector<std::string> recap = {"Anything new?"};
    DialogueContext c;
    c.persona = "kale";
    c.record = &record;
    c.name = "Kalé";
    c.recap = recap;
    c.earlier = earlier;
    c.earlier_moved_on = moved_on;
    c.history = history;
    c.tarnished = block;
    auto r = prompt->render(c);
    REQUIRE(r.has_value());
    return r->messages;
  }
};

std::string all_text(const std::vector<proto::Message>& m) {
  std::string out;
  for (const proto::Message& x : m) out += x.joined() + "\n";
  return out;
}

}  // namespace

TEST_CASE("block 6 (a): the last talk's lines go once the journal holds them and half an hour of play has passed") {
  MemoryBundle b;
  CHECK(fresh_tail(b, 0).empty());
  for (int i = 0; i < 2; ++i) {
    proto::StoredEvent e;
    e.id = 40 + static_cast<proto::EventId>(i);
    e.t_play_ms = 100 * kMin + i * kMin;
    e.kind = i == 0 ? "PlayerSaid" : "NpcSaid";
    e.text = i == 0 ? "Is the road safe?" : "Safe enough by day.";
    b.prev_tail.push_back(std::move(e));
  }
  const proto::Pt old = 101 * kMin + kTailFreshMs;
  CHECK(fresh_tail(b, old).size() == 2);  // no journal yet: nothing else tells of that talk
  b.journal = example();
  b.journal->upto_event = 40;
  CHECK(fresh_tail(b, old).size() == 2);  // written before the talk's end
  b.journal->upto_event = 41;
  CHECK(fresh_tail(b, old - 1).size() == 2);
  CHECK(fresh_tail(b, old).empty());
  CHECK(fresh_tail(b, 50 * kMin).size() == 2);  // a save gone back to before it
  b.journal->summary.clear();
  CHECK(fresh_tail(b, old).size() == 2);
}

TEST_CASE("block 9: what the Tarnished had on them is read from the last talk's record, and from no other form") {
  CHECK(gear_seen(R"([{"gear":[510100,9000100]},{"unit":"bridge","certainty":"fact"}])") == GearSeen{510100, 9000100});
  CHECK(gear_seen(R"([{"line":"a bell rang"},{"gear":[0,9000100]}])") == GearSeen{0, 9000100});
  for (const char* other : {"", "[]", "{}", "[1]", R"([{"gear":510100}])", R"([{"gear":[1]}])", R"([{"gear":[-1,"x"]}])"}) {
    CAPTURE(other);
    CHECK_FALSE(gear_seen(other).any());
  }
}

TEST_CASE("block 8: a journal round-trips through the store's form; the protected keepsake is MEM §2.3's") {
  Journal j = example();
  proto::JournalVersion v;
  v.version = j.version;
  v.summary = j.summary;
  v.keepsakes = keepsakes_json(j.keepsakes);
  v.disposition = j.disposition;
  v.told_name = j.told_name;
  v.told_name_verified = true;
  const auto back = journal_of(v);
  REQUIRE(back.has_value());
  CHECK(back->keepsakes == j.keepsakes);
  CHECK(back->told_name == j.told_name);
  REQUIRE(protected_keepsake(j).has_value());
  CHECK(j.keepsakes[*protected_keepsake(j)].id == "k3");  // the heaviest about the Tarnished, at least 0.7
  j.keepsakes[2].weight = 0.65;
  CHECK_FALSE(protected_keepsake(j).has_value());
  j.keepsakes[0].weight = 0.8;
  j.keepsakes[1].weight = 0.8;
  CHECK(j.keepsakes[*protected_keepsake(j)].id == "k1");  // a tie: the older since_pt
  v.keepsakes = "not json";
  CHECK_FALSE(journal_of(v).has_value());
}

TEST_CASE("block 8: MEM §4.3's example, word for word on the shipped templates") {
  Shipped s;
  const proto::PersonaFacts f = example_facts();
  const Journal j = example();
  BlockNow now;
  now.pt = 205 * kMin;
  const TarnishedBlock b = tarnished_block(&f, &j, now);
  const std::string text = all_text(s.render(&b));
  CHECK(text.find("[The Tarnished, as you know them]\n"
                  "They told you their name is Wren. You have spoken with the Tarnished a few times. The Tarnished "
                  "struck you once, only a short while ago.\n"
                  "You are wary of the Tarnished.\n"
                  "In your own words: \"The newcomer called Wren came in from the grassland and asked after the "
                  "castle.\"\n"
                  "You saw for yourself:\n"
                  "- The Tarnished struck me in my own shop and called it an accident.\n"
                  "The Tarnished told you, and it has proved true:\n"
                  "- They claim to have killed the lord of the castle.\n"
                  "The Tarnished told you (their word only, not proof):\n"
                  "- They mean to take the castle on the cliffs, or so they say.") != std::string::npos);
}

TEST_CASE("block 8: how anyone sees the Tarnished stands first, never trimmed, and alone without a store") {
  Shipped s;
  const Journal j = example();
  BlockNow now;
  now.pt = 205 * kMin;
  now.looks = "A wanderer who pays in full. Tall, in a patched grey cloak.";
  const TarnishedBlock b = tarnished_block(nullptr, nullptr, now);
  CHECK(all_text(s.render(&b)).find("[The Tarnished, as you know them]\n"
                                    "As anyone sees them: A wanderer who pays in full. Tall, in a patched grey cloak.\n"
                                    "Until now you had never spoken with this Tarnished.") != std::string::npos);
  TarnishedBlock alone;
  alone.looks = now.looks;
  const std::string text = all_text(s.render(&alone));
  CHECK(text.find("As anyone sees them: A wanderer who pays in full.") != std::string::npos);
  CHECK(text.find("grey cloak.\n\n\n") == std::string::npos);
  // The player's words count towards the cap, and the lightest keepsakes give way to them.
  BlockNow plain = now;
  plain.looks.clear();
  CHECK(block_tokens(b) > block_tokens(tarnished_block(nullptr, nullptr, plain)));
  Journal full = j;
  for (int i = 0; i < 4; ++i) {
    full.keepsakes.push_back(keep(("x" + std::to_string(i)).c_str(), std::string(180, 'a').c_str(),
                                  Keepsake::Basis::Seen, 0.3 + 0.05 * i, 100 * kMin));
  }
  now.looks = std::string(560, 'b');
  const auto kept = [](const TarnishedBlock& t) { return t.seen.size() + t.proved.size() + t.said.size(); };
  const TarnishedBlock tight = tarnished_block(nullptr, &full, now);
  CHECK(tight.looks == now.looks);
  CHECK(block_tokens(tight) <= kBlock8Cap);
  CHECK(kept(tight) < kept(tarnished_block(nullptr, &full, plain)));
}

TEST_CASE("block 8: the facts' words, the first meeting's line and the sightings") {
  BlockNow now;
  now.pt = 10 * 3600000;
  const TarnishedBlock none = tarnished_block(nullptr, nullptr, now);
  CHECK(none.facts == std::vector<std::string>{"Until now you had never spoken with this Tarnished."});
  CHECK(none.disposition.empty());
  const proto::PersonaFacts seen = facts({{"seen_count", "2"}});
  CHECK(tarnished_block(&seen, nullptr, now).facts ==
        std::vector<std::string>{"Until now you had never spoken with this Tarnished.",
                                 "You have seen this Tarnished pass by, but you have never spoken."});
  // Past the road's first stage the stage tells what passed, and nothing here says otherwise (Lore's e457).
  BlockNow later = now;
  later.past_first_stage = true;
  const std::vector<std::string> told = {
      "What has passed between you and this Tarnished is told above, and you remember no earlier talk with them."};
  CHECK(tarnished_block(nullptr, nullptr, later).facts == told);
  CHECK(tarnished_block(&seen, nullptr, later).facts == told);
  const proto::PersonaFacts some = facts({{"met_count", "1"},
                                          {"last_met_pt", std::to_string(now.pt - 2 * 3600000)},
                                          {"times_attacked", "2"},
                                          {"last_attacked_pt", "0"},
                                          {"fought_beside", "2"},
                                          {"fought_last_boss", "904"},
                                          {"seen_player_die", "1"}});
  now.boss_names[904] = "an invented warden";
  CHECK(tarnished_block(&some, nullptr, now).facts ==
        std::vector<std::string>{"You have spoken with the Tarnished once before.",
                                 "The Tarnished struck you more than once.",
                                 "Some time has passed since you two last talked.",
                                 "You fought beside the Tarnished more than once, most recently against an invented "
                                 "warden.",
                                 "You have seen the Tarnished fall once, and come back."});
  const proto::PersonaFacts long_ago = facts({{"met_count", "6"}, {"last_met_pt", "0"}});
  CHECK(tarnished_block(&long_ago, nullptr, now).facts ==
        std::vector<std::string>{"You have spoken with the Tarnished many times.",
                                 "A long while has passed since you two last talked."});
  Journal j;
  j.told_name = "Wren";
  CHECK(tarnished_block(&long_ago, &j, now).facts.front() == "They asked you to call them Wren.");
  CHECK(tarnished_block(&long_ago, &j, now).disposition == "You have not made up your mind about the Tarnished.");
  j.disposition = 2;
  CHECK(tarnished_block(&long_ago, &j, now).disposition == "You trust the Tarnished, as far as you trust anyone.");
}

TEST_CASE("block 8: what the last talk left it feeling stands in the first exchange, for six hours of play") {
  Shipped s;
  Journal j;
  j.summary = "The newcomer asked after the castle.";
  j.feeling = "I am uneasy, for they spoke of the old bell.";
  j.as_of_pt = 10 * kMin;
  const proto::PersonaFacts once = facts({{"met_count", "1"}});
  BlockNow now;
  now.pt = 20 * kMin;
  const TarnishedBlock b = tarnished_block(&once, &j, now);
  CHECK(b.feeling == j.feeling);
  CHECK(all_text(s.render(&b)).find("You have not made up your mind about the Tarnished.\n"
                                    "What your last talk left you with, in your own words: \"I am uneasy, for they "
                                    "spoke of the old bell.\"\n"
                                    "Let it show as strongly as it truly takes you, even where it breaks your "
                                    "manner.\n"
                                    "In your own words: \"The newcomer asked after the castle.\"") !=
        std::string::npos);
  // After the lived lines, whose "since then" is since the two first met.
  TarnishedBlock lived = b;
  lived.lived = {"I have grown used to them."};
  CHECK(all_text(s.render(&lived)).find("Since then, in your own words:\nI have grown used to them.\n"
                                        "What your last talk left you with") != std::string::npos);
  Journal none = j;
  none.feeling.clear();
  CHECK(block_tokens(b) > block_tokens(tarnished_block(&once, &none, now)) + 40);
  // From the second exchange on, what was said since moves it.
  const std::vector<Turn> said = {Turn{Turn::Who::Tarnished, "Evening."}, Turn{Turn::Who::Persona, "Evening."}};
  CHECK(all_text(s.render(&b, {}, false, said)).find("left you with") == std::string::npos);
  now.pt = j.as_of_pt + kFeelingMs + 1;
  CHECK(tarnished_block(&once, &j, now).feeling.empty());
}

TEST_CASE("the marks of the game's own lines told, as a talk's context carries them on (proposal 0017)") {
  CHECK(told_mark_text(0x00ab12cdu) == "00ab12cd");
  CHECK(told_marks(R"([{"talked":["a.one"]},{"told":["00ab12cd","ffffffff"]}])") ==
        std::vector<std::uint32_t>{0x00ab12cdu, 0xffffffffu});
  for (const char* none : {"", "null", "[]", R"([{"told":"00ab12cd"}])", R"([{"told":[7,"","ab12cd","00ab12cdee","-0ab12cd"]}])"}) {
    CHECK(told_marks(none).empty());
  }
  std::string many = R"([{"told":[)";
  for (std::uint32_t i = 0; i < 200; ++i) many += (i > 0 ? ",\"" : "\"") + told_mark_text(i) + "\"";
  const std::vector<std::uint32_t> kept = told_marks(many + "]}]");
  REQUIRE(kept.size() == kToldKept);
  CHECK(kept.back() == 199);  // the newest are kept
}

TEST_CASE("block 8: what the two have talked through before is named, the newest first, and yields its room") {
  // Each once, the newest last, and no more than are kept.
  std::vector<std::string> list = settled_of(R"([{"gear":[1,2]},{"talked":["a.one","a.two"]},{"unit":"moths"}])");
  CHECK(list == std::vector<std::string>{"a.one", "a.two"});
  settle(list, std::array<std::string, 2>{"a.three", "a.one"});
  CHECK(list == std::vector<std::string>{"a.two", "a.three", "a.one"});
  for (int i = 0; i < 20; ++i) settle(list, std::array<std::string, 1>{"b." + std::to_string(i)});
  CHECK(list.size() == kSettledKept);
  CHECK(list.back() == "b.19");
  for (const char* none : {"", "null", "{}", "[]", R"([{"talked":"a"}])", R"([{"talked":[1,""]}])"}) {
    CHECK(settled_of(none).empty());
  }

  Shipped s;
  Journal j;
  j.summary = "The newcomer asked after the castle.";
  const proto::PersonaFacts once = facts({{"met_count", "1"}});
  TarnishedBlock b = tarnished_block(&once, &j, BlockNow{});
  const std::uint32_t before = block_tokens(b);
  add_settled(b, std::array<std::string, 6>{"the old bell", "", "eel weirs", "the ferry", "rope", "tar"});
  CHECK(b.settled == std::vector<std::string>{"the old bell", "eel weirs", "the ferry", "rope"});
  CHECK(block_tokens(b) > before + 20);
  CHECK(all_text(s.render(&b)).find("In your own words: \"The newcomer asked after the castle.\"\n"
                                    "You two have already talked of these: the old bell, eel weirs, the ferry, rope. "
                                    "Don't bring them up again yourself unless something new has come of them.") != std::string::npos);
  add_settled(b, {});
  CHECK(all_text(s.render(&b)).find("already talked of") == std::string::npos);
  // A block that is full has no room for them.
  b.summary = std::string(kBlock8Cap * 4, 'x');
  add_settled(b, std::array<std::string, 1>{"the old bell"});
  CHECK(b.settled.empty());
}

TEST_CASE("block 8: one who only overheard the Tarnished was told nothing: the name and the words say so") {
  Shipped s;
  Journal j;
  j.told_name = "Wren";
  j.told_name_verified = true;
  j.told_name_heard = true;
  j.keepsakes = {keep("k1", "I overheard the newcomer tell Kalé of the castle.", Keepsake::Basis::Said, 0.4, kMin),
                 keep("k2", "They claim to have crossed the bridge.", Keepsake::Basis::Said, 0.4, 2 * kMin)};
  j.keepsakes[1].check_key = "ever:invented";
  BlockNow now;
  now.pt = 10 * kMin;
  now.proved = [](std::string_view k) { return k == "ever:invented"; };
  const proto::PersonaFacts none = facts({});
  const TarnishedBlock b = tarnished_block(&none, &j, now);
  CHECK_FALSE(b.spoken);
  const std::string text = all_text(s.render(&b));
  CHECK(text.find("You heard them give their name as Wren. Until now you had never spoken with this Tarnished.") !=
        std::string::npos);
  CHECK(text.find("You overheard the Tarnished say, and it has proved true:\n- They claim to have crossed the "
                  "bridge.\n"
                  "You overheard the Tarnished say (their word only, not proof):\n"
                  "- I overheard the newcomer tell Kalé of the castle.\n") != std::string::npos);
  CHECK(text.find("told you") == std::string::npos);
  // Once the two have talked, it is told as ever; the name stays heard until the Tarnished gives it to the persona.
  const proto::PersonaFacts once = facts({{"met_count", "1"}});
  const TarnishedBlock two = tarnished_block(&once, &j, now);
  const std::string later = all_text(s.render(&two));
  CHECK(later.find("You heard them give their name as Wren. You have spoken with the Tarnished once before.") !=
        std::string::npos);
  CHECK(later.find("The Tarnished told you (their word only, not proof):") != std::string::npos);
}

TEST_CASE("block 8: within 450 tokens, the lightest keepsakes go first, the protected one never, then the facts") {
  Journal j;
  const std::string long_text(190, 'x');
  for (int i = 0; i < 8; ++i) {
    j.keepsakes.push_back(keep("k" + std::to_string(i + 1), long_text + std::to_string(i), Keepsake::Basis::Said,
                               0.1 * (i + 1) > 1.0 ? 1.0 : 0.05 * (i + 4), i * kMin));
  }
  j.keepsakes[0].weight = 0.95;  // the protected one: about the Tarnished, the heaviest
  j.keepsakes[0].basis = Keepsake::Basis::Seen;
  j.summary = std::string(600, 's');
  const proto::PersonaFacts f = facts({{"met_count", "2"}, {"seen_player_die", "3"}, {"last_met_pt", "0"}});
  BlockNow now;
  now.pt = 20 * 3600000;
  const TarnishedBlock b = tarnished_block(&f, &j, now);
  CHECK(block_tokens(b) <= kBlock8Cap);
  REQUIRE(b.seen.size() == 1);
  CHECK(b.seen[0].protect);
  // At most 7 kept; those left are the heaviest.
  CHECK(b.seen.size() + b.said.size() <= 7);
  for (const auto& l : b.said) CHECK(l.weight >= b.said.back().weight);
  // The name, the meetings and the attacks are never trimmed.
  CHECK(b.facts.front() == "You have spoken with the Tarnished a few times.");
}

TEST_CASE("block 6 (a): the header says things have moved on; T5: blocks 1 to 5 the same with block 8 or without") {
  Shipped s;
  const std::vector<Turn> earlier = {Turn{Turn::Who::Tarnished, "What do you sell?"},
                                     Turn{Turn::Who::Persona, "Rope and lamp oil."}};
  const std::string plain = all_text(s.render(nullptr, earlier));
  CHECK(plain.find("Earlier, when you last spoke with the Tarnished:\n") != std::string::npos);
  CHECK(plain.find("[The Tarnished, as you know them]") == std::string::npos);
  const std::string moved = all_text(s.render(nullptr, earlier, true));
  CHECK(moved.find("Earlier, when you last spoke with the Tarnished (things have moved on since):\n") !=
        std::string::npos);
  const proto::PersonaFacts f = example_facts();
  const Journal j = example();
  BlockNow now;
  now.pt = 205 * kMin;
  const TarnishedBlock b = tarnished_block(&f, &j, now);
  const std::vector<proto::Message> with = s.render(&b, earlier);
  const std::vector<proto::Message> without = s.render(nullptr, earlier);
  std::size_t systems = 0;
  for (std::size_t i = 0; i < without.size() && without[i].role == proto::Role::System; ++i) {
    REQUIRE(i < with.size());
    CHECK(with[i] == without[i]);  // the cached prefix: every system part, byte for byte
    ++systems;
  }
  CHECK(systems >= 1);
}

TEST_CASE("block 8: what others said stands apart, and what the NPC remembers of those near comes last (MEM §4.3)") {
  Shipped s;
  Journal j = example();
  using Basis = Keepsake::Basis;
  j.keepsakes.push_back(keep("k4", "Oda says the Tarnished mended a lamp.", Basis::Heard, 0.5, 210 * kMin));
  Keepsake oda = keep("k5", "Oda grumbles about the bridge.", Basis::Heard, 0.4, 211 * kMin);
  oda.about = "npc:oda";
  Keepsake bram = keep("k6", "Bram let his forge go cold.", Basis::Heard, 0.9, 212 * kMin);
  bram.about = "npc:bram";
  j.keepsakes.push_back(oda);
  j.keepsakes.push_back(bram);
  proto::JournalVersion v;
  v.version = j.version;
  v.keepsakes = keepsakes_json(j.keepsakes);
  REQUIRE(journal_of(v).has_value());
  CHECK(journal_of(v)->keepsakes == j.keepsakes);  // "heard" and "npc:" round-trip
  CHECK(j.keepsakes[*protected_keepsake(j)].id == "k3");  // never one about another NPC, however heavy
  const proto::PersonaFacts f = example_facts();
  BlockNow now;
  now.pt = 202 * kMin;
  TarnishedBlock b = tarnished_block(&f, &j, now);
  REQUIRE(b.heard.size() == 1);
  CHECK(b.others.empty());
  const std::string alone = all_text(s.render(&b));
  CHECK(alone.find("Others told you of the Tarnished (their word only, not proof):\n"
                   "- Oda says the Tarnished mended a lamp.") != std::string::npos);
  CHECK(alone.find("grumbles") == std::string::npos);  // nobody it remembers is near
  const std::vector<std::string> near = {"oda"};
  const std::vector<std::string> towards = {"Of Oda, in your own words: \"She has a dry tongue.\""};
  add_others(b, j, near, towards);
  const std::string with = all_text(s.render(&b));
  CHECK(with.find("[Others, as you remember them]\n- Of Oda, in your own words: \"She has a dry tongue.\"\n"
                  "- Oda grumbles about the bridge.") != std::string::npos);
  CHECK(with.find("forge") == std::string::npos);
  // Only in the room left: a full block takes none, and four at most.
  for (int i = 0; i < 6; ++i) {
    Keepsake k = keep("k" + std::to_string(20 + i), "Oda, once more.", Basis::Heard, 0.3, 0);
    k.about = "npc:oda";
    j.keepsakes.push_back(k);
  }
  add_others(b, j, near);
  CHECK(b.others.size() == kOthersShown);
  b.disposition = std::string(4 * 450, 'x');
  add_others(b, j, near);
  CHECK(b.others.empty());
}
