#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <nlohmann/json.hpp>

#include "en/core/facts.hpp"
#include "en/core/memory.hpp"
#include "en/core/remind.hpp"

using namespace en;
using namespace en::core;

namespace {

Keepsake keepsake(const std::string& id, const std::string& text, double weight = 0.5,
                  const std::string& about = "tarnished") {
  Keepsake k;
  k.id = id;
  k.text = text;
  k.weight = weight;
  k.about = about;
  return k;
}

// Numbers of a net that knows three things: the sea, bread and the dead. What it knows nothing of is like nothing else.
std::vector<float> felt(std::string_view text, bool asked = false) {
  const auto has = [&](std::initializer_list<const char*> words) {
    return std::ranges::any_of(words, [&](const char* w) { return text.find(w) != std::string_view::npos; }) ? 1.0f
                                                                                                             : 0.0f;
  };
  std::vector<float> v = {has({"sea", "ship", "sail"}), has({"bread", "bake", "oven"}),
                          has({"grave", "died", "buried"}), asked ? 0.0f : 0.2f, asked ? 0.2f : 0.0f};
  float n = 0;
  for (const float x : v) n += x * x;
  for (float& x : v) x /= std::sqrt(n);
  return v;
}
std::string packed(std::string_view text) {
  const std::vector<float> v = felt(text);
  std::string s(v.size() * sizeof(float), '\0');
  std::memcpy(s.data(), v.data(), s.size());
  return s;
}
float like(std::span<const float> a, std::string_view kept) {
  std::vector<float> b(kept.size() / sizeof(float));
  std::memcpy(b.data(), kept.data(), kept.size());
  float s = 0;
  for (std::size_t i = 0; i < b.size(); ++i) s += a[i] * b[i];
  return s;
}
MeaningSearch net() {
  MeaningSearch m;
  m.model = "tiny";
  m.least = 0.5f;
  m.twin = 0.999f;
  m.line = [](std::string_view line) { return felt(line, true); };
  m.like = like;
  m.alike = [](std::string_view a, std::string_view b) {
    std::vector<float> v(a.size() / sizeof(float));
    std::memcpy(v.data(), a.data(), a.size());
    return like(v, b);
  };
  return m;
}

std::vector<Memory> kept(const std::vector<Keepsake>& ks, bool numbers = true) {
  std::vector<proto::MemoryRow> rows;
  for (const Keepsake& k : ks) {
    proto::MemoryRow r;
    r.item = k.id;
    r.version = 1;
    r.body = nlohmann::json::parse(keepsakes_json({k})).at(0).dump();
    if (numbers) {
      r.model = "tiny";
      r.vec = packed(k.text);
    }
    rows.push_back(std::move(r));
  }
  return memories_of(rows);
}

std::vector<std::string> ids(std::span<const Memory> all, const std::vector<Reminded>& r) {
  std::vector<std::string> out;
  for (const Reminded& x : r) out.push_back(all[x.at].k.id);
  return out;
}

}  // namespace

TEST_CASE("remind: a text's words are its stems, plain and small, without the commonest") {
  CHECK(stems_of("The ferryman's boats, and the Boating!") == std::vector<std::string>{"ferryman", "boat", "boat"});
  CHECK(stems_of("Kal\xC3\xA9 sold it to \xC3\x89lan\xE2\x80\x94twice") ==
        std::vector<std::string>{"kal", "sold", "elan", "twic"});
  CHECK(stems_of("What did you say to me about it?").empty());
  CHECK(stems_of("the merchant\xE2\x80\x99s wares") == std::vector<std::string>{"merchant", "war"});
}

TEST_CASE("remind: a memory is read as the store wrote it, its subjects among its words") {
  Keepsake k = keepsake("k7", "They bake bread for the poor.", 0.65);
  k.subjects = {"the poor", "charity"};
  const std::vector<Memory> all = kept({k});
  REQUIRE(all.size() == 1);
  CHECK(all[0].k == k);
  CHECK(all[0].model == "tiny");
  const auto word = [&](const char* w) {
    const auto it = std::ranges::find(all[0].words, std::string(w), &std::pair<std::string, std::uint32_t>::first);
    return it == all[0].words.end() ? 0u : it->second;
  };
  CHECK(word("poor") == 2);
  CHECK(word("charity") == 1);
  CHECK(word("the") == 0);
  // What is no memory is left out, and nothing else with it.
  std::vector<proto::MemoryRow> rows(3);
  rows[0].body = "not json";
  rows[1].body = "{\"id\": \"k1\"}";
  rows[2].body = R"({"id": "k2", "text": "a word"})";
  REQUIRE(memories_of(rows).size() == 1);
  CHECK(memories_of(rows)[0].k.id == "k2");
}

TEST_CASE("remind: what a line is about comes first, and what it is not about doesn't come") {
  const std::vector<Memory> all =
      kept({keepsake("k1", "They bake their own bread."), keepsake("k2", "Their ship was lost at sea."),
            keepsake("k3", "They buried a friend by the road."), keepsake("k4", "They laugh loudly.")});
  const MeaningSearch m = net();
  TalkMoment at;
  at.line = "Will you sail again?";
  std::vector<Reminded> r = reminded(all, at, &m, {}, 5);
  CHECK(ids(all, r) == std::vector<std::string>{"k2"});
  CHECK(r[0].by == RemindedBy::Meaning);
  // The talk before the line may be what it is about.
  at.line = "And then?";
  at.before = "I put it in the oven.";
  CHECK(ids(all, reminded(all, at, &m, {}, 5)) == std::vector<std::string>{"k1"});
  // Shown already, or no room: nothing.
  const std::vector<std::string> shown = {"k1"};
  CHECK(reminded(all, at, &m, shown, 5).empty());
  CHECK(reminded(all, at, &m, {}, 0).empty());
}

TEST_CASE("remind: each text has a bound of its own, where the net has a measure for it") {
  const std::vector<Memory> all =
      kept({keepsake("k1", "They bake their own bread."), keepsake("k2", "Their ship was lost at sea.")});
  MeaningSearch m = net();
  // "Good bread" is said to anybody, so a line with bread in it must be nearer than any memory is.
  const std::vector<float> bread = felt("bread", true);
  m.bound = [&](std::span<const float> of) { return std::ranges::equal(of, bread) ? 0.99f : 0.0f; };
  TalkMoment at;
  at.line = "Good bread.";
  CHECK(reminded(all, at, &m, {}, 5).empty());
  // The same line after one about the sea: the two together are held to their own bound, and that is never below the
  // net's.
  at.before = "My ship is out at sea.";
  CHECK(ids(all, reminded(all, at, &m, {}, 5)).size() == 2);
  at.before = "Do you laugh?";
  CHECK(reminded(all, at, &m, {}, 5).empty());
  at.line = "Will you sail again?";
  CHECK(ids(all, reminded(all, at, &m, {}, 5)) == std::vector<std::string>{"k2"});
}

TEST_CASE("remind: shared words bring back what the net holds for near enough, and a name also what it doesn't") {
  std::vector<Keepsake> ks = {keepsake("k1", "They bake their own bread."),
                              keepsake("k2", "They heard that Halvren waits at the harbour gate."),
                              keepsake("k3", "Orlaith never writes to them."),
                              keepsake("k4", "Morning bells wake them."),
                              keepsake("k5", "They walk by the wall every morning.")};
  for (int i = 6; i <= 45; ++i) {
    ks.push_back(keepsake("k" + std::to_string(i), "They laughed at story " + std::to_string(i)));
  }
  const std::vector<Memory> all = kept(ks);
  CHECK(all[1].names == std::vector<std::string>{"halvren"});
  CHECK(all[2].names == std::vector<std::string>{"orlaith"});
  CHECK(all[3].names.empty());  // another memory writes that word small
  MeaningSearch m = net();
  const auto brought = [&](const char* line) {
    TalkMoment at;
    at.line = line;
    std::vector<Reminded> r = reminded(all, at, &m, {}, 5);
    CHECK(std::ranges::all_of(r, [](const Reminded& x) { return x.by == RemindedBy::Words; }));
    return ids(all, r);
  };
  // The net places neither name: to it these lines are about nothing that is kept.
  CHECK(brought("Does Halvren still wait?") == std::vector<std::string>{"k2"});
  CHECK(brought("does halvren still wait") == std::vector<std::string>{"k2"});
  CHECK(brought("Does Orlaith write?") == std::vector<std::string>{"k3"});
  CHECK(brought("Is the harbour gate open?").empty());
  CHECK(brought("Good morning! What loud bells.").empty());
  // A line that is said to anybody: near enough for the net's one bound, not for its own.
  m.bound = [](std::span<const float>) { return 0.999f; };
  CHECK(brought("A fine oven.").empty());
  CHECK(brought("Did you bake that bread?") == std::vector<std::string>{"k1"});
}

TEST_CASE("remind: a line in letters that the net doesn't know has no numbers, and shared words still count") {
  const std::vector<Memory> all =
      kept({keepsake("k1", "They bake their own bread."), keepsake("k2", "Their ship sank.")});
  MeaningSearch m = net();
  int asked = 0;
  m.line = [&](std::string_view) {
    ++asked;
    return felt("a ship at sea", true);  // near to a memory it has nothing to do with
  };
  TalkMoment at;
  at.line = "\xE3\x83\x91\xE3\x83\xB3\xE3\x81\xAF\xEF\xBC\x9F";  // bread, in Japanese
  CHECK(reminded(all, at, &m, {}, 5).empty());
  CHECK(asked == 0);
  // With the talk before it in English the two together are asked; and a net that knows the letters is asked for both.
  at.before = "The ship is late again, and the sea is rough.";
  CHECK(ids(all, reminded(all, at, &m, {}, 5)) == std::vector<std::string>{"k2"});
  CHECK(asked == 1);
  m.cjk = true;
  CHECK(reminded(all, at, &m, {}, 5).size() == 1);
  CHECK(asked == 3);
}

TEST_CASE("remind: a net's numbers are asked for once a line, also when a reply is asked for again") {
  std::vector<Keepsake> ks = {keepsake("k1", "They bake their own bread.")};
  for (int i = 2; i <= 9; ++i)
    ks.push_back(keepsake("k" + std::to_string(i), "They laughed at story " + std::to_string(i)));
  const std::vector<Memory> all = kept(ks);
  MeaningSearch m = net();
  int asked = 0;
  m.line = [&](std::string_view line) {
    ++asked;
    return felt(line, true);
  };
  TalkMoment at;
  at.line = "Is the oven warm?";
  at.before = "Hello.";
  TalkNumbers n;
  CHECK(reminded(all, at, &m, {}, 5, &n).size() == 1);
  CHECK(asked == 2);
  CHECK(reminded(all, at, &m, {}, 5, &n).size() == 1);
  CHECK(asked == 2);
  at.line = "Is the bread done?";
  CHECK(reminded(all, at, &m, {}, 5, &n).size() == 1);
  CHECK(asked == 4);
  // None of them has numbers of this net: it isn't asked.
  m.model = "another";
  CHECK(ids(all, reminded(all, at, &m, {}, 5, &n)) == std::vector<std::string>{"k1"});
  CHECK(asked == 4);
  // Once they have, the same line is asked for anew: the numbers in hand are the other net's, though as many.
  std::vector<Memory> anew = all;
  for (Memory& one : anew) one.model = "another";
  CHECK(reminded(anew, at, &m, {}, 5, &n).size() == 1);
  CHECK(asked == 6);
}

TEST_CASE("remind: without numbers a shared rare word brings a memory back, a common one doesn't") {
  std::vector<Keepsake> ks;
  for (int i = 1; i <= 40; ++i)
    ks.push_back(keepsake("k" + std::to_string(i), "They spoke of roads and weather, day " + std::to_string(i) + "."));
  ks.push_back(keepsake("k41", "They owe the ferryman a silver ring."));
  const std::vector<Memory> all = kept(ks, false);
  TalkMoment at;
  at.line = "I found the ferrymen's silver, at last.";
  const std::vector<Reminded> r = reminded(all, at, nullptr, {}, 5);
  CHECK(ids(all, r) == std::vector<std::string>{"k41"});
  CHECK(r[0].by == RemindedBy::Words);
  at.line = "What do you say to that?";
  CHECK(reminded(all, at, nullptr, {}, 5).empty());
}

TEST_CASE("remind: a memory whose numbers are still to come is found by its words beside those that have some") {
  std::vector<Memory> all =
      kept({keepsake("k1", "They bake their own bread."), keepsake("k2", "They owe the ferryman a silver ring.")});
  all[1].model.clear();
  all[1].vec.clear();
  const MeaningSearch m = net();
  TalkMoment at;
  at.line = "The ferryman wants his silver ring, and I have only bread.";
  CHECK(ids(all, reminded(all, at, &m, {}, 5)) == std::vector<std::string>{"k1", "k2"});
}

TEST_CASE("remind: people, subjects and the thread of the talk settle what lies close together") {
  std::vector<Keepsake> ks = {keepsake("k1", "The ship was old."), keepsake("k2", "The ship was new."),
                              keepsake("k3", "The ship was red."), keepsake("k4", "The ship was blue.")};
  ks[1].about = "npc:boc";
  ks[2].actors = {"persona:sellen"};
  ks[3].keys = {"places.sea", "region:limgrave"};
  const std::vector<Memory> all = kept(ks);
  MeaningSearch m = net();
  m.alike = nullptr;
  TalkMoment at;
  at.line = "Tell me of a ship.";
  CHECK(ids(all, reminded(all, at, &m, {}, 1)) == std::vector<std::string>{"k1"});
  at.people = {"boc"};
  CHECK(ids(all, reminded(all, at, &m, {}, 1)) == std::vector<std::string>{"k2"});
  at.people = {"sellen"};
  CHECK(ids(all, reminded(all, at, &m, {}, 1)) == std::vector<std::string>{"k3"});
  at.people.clear();
  at.keys = {"places.sea"};
  CHECK(ids(all, reminded(all, at, &m, {}, 1)) == std::vector<std::string>{"k4"});
  at.keys.clear();
  at.lately = {"k1"};
  CHECK(ids(all, reminded(all, at, &m, {}, 1)) == std::vector<std::string>{"k1"});
  // A subject that is talked of brings one back that nothing else would.
  at = TalkMoment{};
  at.line = "Good day.";
  CHECK(reminded(all, at, &m, {}, 5).empty());
  at.keys = {"places.sea"};
  const std::vector<Reminded> r = reminded(all, at, &m, {}, 5);
  CHECK(ids(all, r) == std::vector<std::string>{"k4"});
  CHECK(r[0].by == RemindedBy::Kin);
  // The land it was said in is no subject: everything told there would come back at every word.
  at.keys = {"region:limgrave"};
  CHECK(reminded(all, at, &m, {}, 5).empty());
}

TEST_CASE("remind: a memory as near to another as a second telling waits for the rest, and isn't dropped") {
  const std::vector<Memory> all =
      kept({keepsake("k1", "Their ship was lost at sea.", 0.3), keepsake("k2", "They lost a ship on the sea.", 0.65),
            keepsake("k3", "They bake bread on a ship.")});
  const MeaningSearch m = net();
  TalkMoment at;
  at.line = "Were you ever at sea?";
  CHECK(ids(all, reminded(all, at, &m, {}, 2)) == std::vector<std::string>{"k2", "k3"});
  // It may as well say the opposite ("I owe them", "They owe me"), so it comes where there is room.
  CHECK(ids(all, reminded(all, at, &m, {}, 5)) == std::vector<std::string>{"k2", "k3", "k1"});
  const std::vector<std::string> shown = {"k1"};
  CHECK(ids(all, reminded(all, at, &m, shown, 5)) == std::vector<std::string>{"k3", "k2"});
  // The very same words are told once.
  const std::vector<Memory> same =
      kept({keepsake("k1", "Their ship was lost at sea."), keepsake("k2", "Their ship was lost at sea.")});
  CHECK(reminded(same, at, &m, {}, 5).size() == 1);
  CHECK(reminded(same, at, &m, shown, 5).empty());
}

TEST_CASE("remind: the block gets what is brought back in the room of the lightest, the nearest last") {
  Journal j;
  std::vector<Keepsake> ks;
  for (int i = 1; i <= 7; ++i)
    ks.push_back(keepsake("k" + std::to_string(i), "They laughed at story " + std::to_string(i) + ".", 0.1 * i));
  ks[6].basis = Keepsake::Basis::Seen;
  j.keepsakes = ks;
  std::vector<Keepsake> every = ks;
  every.push_back(keepsake("k20", "Their ship was lost at sea."));
  every.back().basis = Keepsake::Basis::Seen;
  every.push_back(keepsake("k21", "They bake bread on a ship."));
  every.back().check_key = "slew:x";
  every.push_back(keepsake("k22", "They sail past an old grave.", 0.3));
  every.back().basis = Keepsake::Basis::Heard;
  const std::vector<Memory> all = kept(every);
  BlockNow now;
  const proto::PersonaFacts met{"keeper", {proto::FactRow{std::string(fact::kMetCount), "1", std::nullopt, 0}}};
  TarnishedBlock b = tarnished_block(&met, &j, now);
  REQUIRE(b.seen.size() + b.proved.size() + b.said.size() + b.heard.size() == 7);
  const MeaningSearch m = net();
  TalkMoment at;
  at.line = "I sail the sea again.";
  const RemindNote n = remind(b, all, at, &m, 8, [](std::string_view key) { return key == "slew:x"; });
  CHECK(n.all == 10);
  REQUIRE(b.reminded.size() == 3);
  CHECK(b.reminded.back().text == "Their ship was lost at sea.");
  CHECK(b.reminded.back().whose.empty());
  CHECK(b.reminded.front().id == "k22");  // as near as the next, and it matters less
  CHECK(b.reminded.front().whose == "so others told you");
  CHECK(b.reminded[1].whose == "their word, and it proved true");
  CHECK(n.ids.size() == 3);
  CHECK(n.by[static_cast<std::size_t>(RemindedBy::Meaning)] == 3);
  // Eight in all: the five heaviest beside them.
  CHECK(n.weighty == 5);
  std::vector<std::string> left;
  for (const auto* g : {&b.seen, &b.proved, &b.said, &b.heard}) {
    for (const auto& l : *g) left.push_back(l.id);
  }
  std::ranges::sort(left);
  CHECK(left == std::vector<std::string>{"k3", "k4", "k5", "k6", "k7"});
  CHECK(b.cap == kBlock8Cap + 3 * kRemindedRoom);
  CHECK(block_tokens(b) <= b.cap);
  // Three at most: the heaviest one for its weight, and the two that the line brings back.
  b = tarnished_block(&met, &j, now);
  CHECK(remind(b, all, at, &m, 3, nullptr).ids.size() == 2);
  CHECK(b.reminded.back().id == "k20");
  CHECK(b.seen.size() + b.said.size() == 1);
  CHECK(b.seen[0].id == "k7");
  CHECK(always_shown(5) == 2);
  CHECK(always_shown(6) == 3);
  CHECK(always_shown(16) == 3);
  // One on the list that the line is about moves over, and isn't told twice.
  j.keepsakes[3].text = "They were born on a ship, bake bread and buried two brothers.";
  every[3].text = j.keepsakes[3].text;
  const std::vector<Memory> moved = kept(every);
  b = tarnished_block(&met, &j, now);
  (void)remind(b, moved, at, &m, 8, nullptr);
  CHECK(std::ranges::count(b.said, std::string("k4"), &TarnishedBlock::Line::id) == 0);
  CHECK(std::ranges::count(b.reminded, std::string("k4"), &TarnishedBlock::Line::id) == 1);
}

TEST_CASE("remind: a talk that brings nothing back leaves the block as it was, within the setting") {
  Journal j;
  for (int i = 1; i <= 7; ++i)
    j.keepsakes.push_back(
        keepsake("k" + std::to_string(i), "They laughed at story " + std::to_string(i) + ".", 0.1 * i));
  const std::vector<Memory> all = kept(j.keepsakes);
  BlockNow now;
  const proto::PersonaFacts met{"keeper", {proto::FactRow{std::string(fact::kMetCount), "1", std::nullopt, 0}}};
  const TarnishedBlock before = tarnished_block(&met, &j, now);
  TarnishedBlock b = before;
  const MeaningSearch m = net();
  TalkMoment at;
  at.line = "Good day.";
  CHECK(remind(b, all, at, &m, 8, nullptr).weighty == 7);
  CHECK(b.said == before.said);
  CHECK(b.reminded.empty());
  CHECK(remind(b, all, at, &m, 5, nullptr).weighty == 5);
}

TEST_CASE("remind: the others' memories are drawn from all there are, and none that came back already") {
  Journal j;
  j.keepsakes = {keepsake("k1", "Boc sews well.", 0.5, "npc:boc")};
  std::vector<Keepsake> every = j.keepsakes;
  every.push_back(keepsake("k2", "Boc was afraid of the sea.", 0.3, "npc:boc"));
  every.push_back(keepsake("k3", "Boc wept at a grave.", 0.65, "npc:boc"));
  const std::vector<Memory> all = kept(every);
  TarnishedBlock b;
  b.reminded.push_back({"Boc was afraid of the sea.", 0.3, false, {}, {}, "k2", {}});
  const std::vector<std::string> people = {"boc"};
  add_others(b, j, people, {}, all);
  REQUIRE(b.others.size() == 2);
  CHECK(b.others[0].id == "k3");
  CHECK(b.others[1].id == "k1");
  add_others(b, j, people);
  CHECK(b.others.size() == 1);
}
