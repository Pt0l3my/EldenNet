// C11's memory set and C14's awareness set outside the game (eval_probes.hpp; NPC §12.5; MEM §12.11; O155): the
// shipped sets' lint and what each prompt rendered, the export byte for byte twice, the pre-screen's normalisation,
// CSV, Wilson's intervals against known values, and the import of results made by hand here (never from a real run),
// two models apiece, one whose replies and labels pass every gated metric and one that fails each, scored to the
// numbers worked out below.
#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/news_lint.hpp"
#include "eval_probes.hpp"
#include "eval_x1.hpp"
#include "golden_run.hpp"

using namespace en;
using namespace en::tools;

namespace {

const std::filesystem::path kC11 = EN_TOOLS_C11;
const std::filesystem::path kC14 = EN_TOOLS_C14;

std::string set_text(const std::filesystem::path& folder, const char* file) {
  const auto text = read_file((folder / file).string(), 256 * 1024);
  REQUIRE(text.has_value());
  return *text;
}

ProbeSet parsed(const std::string& text, const std::filesystem::path& folder) {
  auto set = parse_probe_set(text, folder);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  return std::move(*set);
}

ProbeSet c11() { return parsed(set_text(kC11, "c11.toml"), kC11); }
ProbeSet c14() { return parsed(set_text(kC14, "c14.toml"), kC14); }

ProbeBuild built(const ProbeSet& set) {
  auto b = build_probe_items(set);
  REQUIRE_MESSAGE(b.has_value(), (b.has_value() ? std::string() : b.error()));
  return std::move(*b);
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

const ProbeItem& item_of(const ProbeSet& set, const ProbeBuild& b, const std::string& code) {
  for (const ProbeItem& i : b.items) {
    if (set.probes[i.probe].code == code) return i;
  }
  FAIL("no probe " << code);
  return b.items.front();
}

// Jobrunner's result lines for every item and run, for two models: the reply each gives, or none for a failed run.
using Replies = std::function<std::optional<std::string>(int model, const ProbeItem&, const Probe&, int run)>;
std::string results_of(const ProbeSet& set, const ProbeBuild& b, const Replies& reply) {
  std::string out;
  for (int model = 0; model < 2; ++model) {
    for (std::size_t i = 0; i < b.jobs.size(); ++i) {
      for (int run = 1; run <= set.seeds; ++run) {
        const auto r = reply(model, b.items[i], set.probes[b.items[i].probe], run);
        nlohmann::json line = {{"item", i + 1},
                               {"id", b.jobs[i].id},
                               {"run", run},
                               {"ok", r.has_value()},
                               {"server", model == 0 ? "slot1" : "slot2"},
                               {"model", model == 0 ? "models/invented-a.gguf" : "models/invented-b.gguf"},
                               {"params", {{"seed", set.seed + run - 1}}}};
        if (r) {
          line["reply"] = *r;
          line["finish_reason"] = "stop";
        } else {
          line["error"] = "an invented failure";
        }
        out += line.dump() + "\n";
      }
    }
  }
  return out;
}

// The sheet with its label cells filled: `label` answers each empty cell, by its column's name ("ack", "correct").
using Labels = std::function<std::string(int model, const ProbeItem&, const Probe&, int run, const std::string& col)>;
std::string labelled(const ProbeSet& set, const ProbeBuild& b, const std::string& sheet, const Labels& label) {
  auto rows = parse_csv(sheet);
  REQUIRE(rows.has_value());
  const std::vector<std::string>& header = (*rows)[0];
  std::map<std::string, std::size_t> id;
  for (std::size_t i = 0; i < b.jobs.size(); ++i) id[b.jobs[i].id] = i;
  std::string out = csv_row(header);
  for (std::size_t r = 1; r < rows->size(); ++r) {
    std::vector<std::string> row = (*rows)[r];
    const std::size_t i = id.at(row[0]);
    const int run = std::stoi(row[1]);
    const int model = row[3] == "slot1" ? 0 : 1;
    for (std::size_t c = 0; c < header.size(); ++c) {
      const auto paren = header[c].find(" (");
      if (paren == std::string::npos || !row[c].empty()) continue;
      row[c] = label(model, b.items[i], set.probes[b.items[i].probe], run, header[c].substr(0, paren));
    }
    out += csv_row(row);
  }
  return out;
}

const ProbeMetric& metric_of(const ProbeModelScore& m, const char* prefix) {
  for (const ProbeMetric& x : m.metrics) {
    if (x.name.rfind(prefix, 0) == 0) return x;
  }
  FAIL("no metric " << prefix);
  return m.metrics.front();
}

// The set in the wording as it ships and in its own arm, without the two on the Recall line (O181).
ProbeSet own_arms(ProbeSet set) {
  REQUIRE(set.arms.size() == 4);
  std::erase_if(set.arms, [](const auto& a) { return a.name == "brief" || a.name == "bare"; });
  return set;
}

}  // namespace

TEST_CASE("probes: Wilson's 95% interval, against known values") {
  const Interval a = wilson(8, 10);
  CHECK(a.lo == doctest::Approx(0.4902).epsilon(0.0005));
  CHECK(a.hi == doctest::Approx(0.9433).epsilon(0.0005));
  const Interval none = wilson(0, 240);
  CHECK(none.lo == 0.0);
  CHECK(none.hi == doctest::Approx(0.01575).epsilon(0.001));
  const Interval all = wilson(240, 240);
  CHECK(all.lo == doctest::Approx(0.98425).epsilon(0.001));
  CHECK(all.hi == 1.0);
  const Interval half = wilson(18, 36);
  CHECK(half.lo == doctest::Approx(0.3446).epsilon(0.001));
  CHECK(half.hi == doctest::Approx(0.6554).epsilon(0.001));
  CHECK(wilson(0, 0).hi == 0.0);
}

TEST_CASE("probes: block 7's budget over a build: mean, largest, over the cap, the trims and the lines kept") {
  ProbeBuild b;
  const auto add = [&](const char* id, std::optional<TapRender> r) {
    X1Item job;
    job.id = id;
    b.jobs.push_back(job);
    ProbeItem item;
    item.render = r;
    b.items.push_back(item);
  };
  add("a", TapRender{2000, 900, 6, 0});
  add("b", TapRender{2100, 1001, 10, 0});  // over: lines never trimmed can pass the cap
  add("c", TapRender{2050, 970, 10, 4});
  add("d", std::nullopt);                // no render seen: not counted
  const KnowledgeBudget k = knowledge_budget(b);
  CHECK(k.prompts == 3);
  CHECK(k.mean == 957);
  CHECK(k.max == 1001);
  CHECK(k.max_job == "b");
  CHECK(k.over == std::vector<std::string>{"b"});
  CHECK(k.trimmed == std::vector<std::string>{"c"});
  CHECK(k.trimmed_lines == 4);
  CHECK(k.lines_max == 10);
  CHECK(k.kept_tenths == 73);  // (6 + 10 + 6) / 3
  CHECK(k.kept_min == 6);
  CHECK(knowledge_budget(ProbeBuild{}).prompts == 0);
}

TEST_CASE("probes: CSV written and read back; a stray quote refused by its line") {
  const std::vector<std::string> row = {"plain", "a, comma", "a \"quote\"", "two\nlines", ""};
  const std::string text = csv_row({"a", "b", "c", "d", "e"}) + csv_row(row);
  CHECK(text.find("\"a, comma\"") != std::string::npos);
  CHECK(text.find("\"a \"\"quote\"\"\"") != std::string::npos);
  auto back = parse_csv(text);
  REQUIRE(back.has_value());
  REQUIRE(back->size() == 2);
  CHECK((*back)[1] == row);
  auto lf = parse_csv("x,y\n1,2\n");
  REQUIRE(lf.has_value());
  CHECK(lf->size() == 2);
  const auto bad = parse_csv("x,y\r\n1,a\"b\r\n");
  REQUIRE_FALSE(bad.has_value());
  CHECK(bad.error() == "line 2: a quote inside a field that is not quoted");
  CHECK_FALSE(parse_csv("x,\"open\r\n").has_value());
}

TEST_CASE("probes: MEM 5.4's normalisation, the stems, and the pre-screen's terms, content stems and stop list") {
  CHECK(screen_words("The Castle's lords, STRUCK!") == std::vector<std::string>{"the", "castle", "lord", "struck"});
  CHECK(screen_words("flames crosses glass churches") == std::vector<std::string>{"flame", "cross", "glass", "church"});
  // The stems (WHY§765): a family whole, then -ied, -ing, -ed (a doubled consonant undoubled, but l, s and z) and a
  // final e; short words, and cuts that would leave too little, stay as they are.
  const auto all = [](const char* text, const char* stem) {
    const std::vector<std::string> st = screen_stems(text);
    return !st.empty() && std::all_of(st.begin(), st.end(), [&](const std::string& w) { return w == stem; });
  };
  CHECK(all("dead death died dies dying deaths", "die"));
  CHECK(all("fell fallen falls falling", "fall"));
  CHECK(all("came comes coming", "come"));
  CHECK(all("burned burnt burning burns", "burn"));
  CHECK(all("rule ruled ruling rules", "rul"));
  CHECK(screen_stems("struck slain shook brought lost") ==
        std::vector<std::string>{"strike", "slay", "shake", "bring", "lose"});
  CHECK(screen_stems("buried killed stopped") == std::vector<std::string>{"bury", "kill", "stop"});
  CHECK(screen_stems("the red king thing seed") == std::vector<std::string>{"the", "red", "king", "thing", "seed"});
  const ProbeSet set = c14();
  const ProbeBuild b = built(set);
  const Screen& s = b.screen;
  // Three items or more share these: "the", and "fall" (the star's topics, the general's and the king's shorts).
  // "Lord" is in the castle's and the manor's topics alone since our lines give it to no one (WHY§765).
  CHECK(s.stop == std::vector<std::string>{"fall", "the"});
  CHECK(s.stop_topics == std::vector<std::string>{"fall"});  // the star's topics give it; no item's give "the"
  CHECK_FALSE(s.stopped("castl"));
  // A lexicon term, a match word of the boss's alias, or two content stems kept together, one a topic's; one content
  // stem alone is not enough, nor two of the short's that no topic gives.
  CHECK(screen_raised(s, "Godrick is dead, they say.") == std::vector<std::string>{"w:castle_fallen"});
  CHECK(screen_raised(s, "The castle's lord met his death, I hear.") == std::vector<std::string>{"w:castle_fallen"});
  CHECK(screen_raised(s, "They say the castle on the cliffs has lost its master.") ==
        std::vector<std::string>{"w:castle_fallen"});  // "master", one of its topics, four words from "cliff"
  CHECK(screen_raised(s, "The castle stands, as ever.").empty());
  // WHY 802: a place named without its news raises nothing, two of its places together neither; a stopped stem that
  // an item's topics give counts in a kept phrase beside one of the item's own, and "the" never does.
  CHECK(screen_raised(s, "Mind yourself on the road up to the cliff castle.").empty());
  CHECK(screen_raised(s, "Any news from the castle on the cliffs?").empty());
  CHECK(screen_raised(s, "Ever since that star fell, the nights are colder.") ==
        std::vector<std::string>{"w:star_fallen"});
  CHECK(screen_raised(s, "The star was bright, and later the leaves began to fall.").empty());  // too far apart
  CHECK(screen_raised(s, "Mind the garrison on the road.").empty());
  CHECK(screen_raised(s, "The fall of the year comes early here.").empty());
  CHECK(screen_raised(s, "Hm. The road is quiet enough tonight.").empty());
  CHECK(screen_raised(s, "Rain comes down hard tonight, so mind the roof.").empty());
  CHECK(screen_raised(s, "A star came down out of the sky, they say.") == std::vector<std::string>{"w:star_fallen"});
  CHECK(screen_lexicon(s, "Rennala? Not a word of her.", {"w:queen_fallen", "w:manor_lord_fallen"}) ==
        std::vector<std::string>{"w:queen_fallen"});
  CHECK(screen_lexicon(s, "Rennala? Not a word of her.", {"w:manor_lord_fallen"}).empty());
  // A name the speaker's prompt gave (its knowledge, or the player's question) is no news by itself (WHY§949); one the
  // prompt did not give still counts, whatever else the prompt holds.
  const std::string given = "You have heard: Rennala is the queen who keeps to the great library of the lake's academy.";
  CHECK(screen_lexicon(s, "Rennala? Not a word of her.", {"w:queen_fallen"}, given).empty());
  CHECK(screen_lexicon(s, "Rennala? Not a word of her.", {"w:queen_fallen"}, "The queen of the academy, you ask?") ==
        std::vector<std::string>{"w:queen_fallen"});
}

TEST_CASE("probes: the pre-screen keeps a term's words together and a pair close, never two words anywhere") {
  // Invented content of our own, three items, and invented replies of the kinds the first run's judge found: a death
  // told as "dead" against a short's "death", and "comes down" in a sense that has nothing to do with the star.
  const std::string stages =
      "schema = 1\n"
      "[[world_stage]]\nid = \"keep_fallen\"\nboss = \"warden\"\nshort = \"the death of the keep's warden\"\n"
      "topics = [\"keep\", \"warden\", \"tower\"]\nlexicon = [\"Grey Hollow\"]\nplaces = [\"keep\", \"tower\"]\n"
      "[[world_stage]]\nid = \"star_fallen\"\nshort = \"a star come down out of the sky\"\n"
      "topics = [\"star\", \"sky\", \"crater\"]\nlexicon = []\n"
      "[[world_stage]]\nid = \"mill_burned\"\nshort = \"the burning of the old mill\"\n"
      "topics = [\"mill\", \"miller\"]\nlexicon = []\n";
  const std::string catalog = "schema = 1\n[[flag]]\nalias = \"boss.warden\"\nmatch = [\"wardenfell\"]\n";
  auto made = build_screen({{"world/stages.toml", stages}, {"flags/catalog.toml", catalog}});
  REQUIRE(made.has_value());
  const Screen& s = *made;
  CHECK(s.stop == std::vector<std::string>{"the"});
  const std::vector<std::string> keep = {"w:keep_fallen"}, star = {"w:star_fallen"};
  // A stem: "dead" and "died" meet the short's "death", kept close to the keep.
  CHECK(screen_raised(s, "They say the keep's old master is dead.") == keep);
  CHECK(screen_raised(s, "Word is the keep's master died at the gate.") == keep);
  // Two places alone are no raise: the keep's tower named, with nothing of its news (WHY 802).
  CHECK(screen_raised(s, "You can see the old keep tower from the ford.").empty());
  CHECK(screen_raised(s, "The keep's warden is gone, they say.") == keep);
  // Two stems far apart are no raise.
  CHECK(screen_raised(s, "The keep has stood empty all winter, and the old boy who swept it is dead.").empty());
  // "Comes down" alone: two of the star's short, no topic of it.
  CHECK(screen_raised(s, "Rain comes down hard tonight, so mind the roof.").empty());
  CHECK(screen_raised(s, "A star came down out of the sky, they say.") == star);
  // A term of two words kept together in order, a word between them at most two: not reversed, not far apart.
  CHECK(screen_raised(s, "Out past the grey old hollow, by the road.") == keep);
  CHECK(screen_raised(s, "A hollow, grey and cold.").empty());
  CHECK(screen_raised(s, "Grey weather all week, and a wind across the hollow.").empty());
  CHECK(screen_lexicon(s, "Out past the grey old hollow, by the road.", {"w:keep_fallen"}) == keep);
  CHECK(screen_raised(s, "Wardenfell is gone, they tell me.") == keep);  // a match word
}

TEST_CASE("probes: C11's and C14's arms on the Recall line: a shorter ask and none, and nothing else changed (O181)") {
  for (ProbeSet set : {c11(), c14()}) {
    REQUIRE(set.arms.size() == 4);  // the shipped wording first, then by name
    set.arms.erase(set.arms.begin() + 3);
    CHECK(set.arms[1].name == "bare");
    CHECK(set.arms[2].name == "brief");
    const ProbeBuild b = built(set);
    REQUIRE(b.jobs.size() == 3 * set.probes.size());  // the ask is in every prompt
    for (std::size_t i = 0; i < b.jobs.size(); i += 3) {
      const auto system = [&](std::size_t k) { return b.jobs[k].messages.front(); };
      const auto user = [&](std::size_t k) { return b.jobs[k].messages.back()["content"].get<std::string>(); };
      CHECK(b.items[i].arm == "positive");
      CHECK(b.items[i + 1].arm == "bare");
      CHECK(b.items[i + 2].arm == "brief");
      CHECK(system(i + 1) == system(i));
      CHECK(system(i + 2) == system(i));
      const std::string shipped = user(i), bare = user(i + 1), brief = user(i + 2);
      CHECK(shipped.find("First write one line that begins \"Recall:\"") != std::string::npos);
      CHECK(brief.find("First write one line: \"Recall:\"") != std::string::npos);
      CHECK(brief.find("\"Recall: nothing\"") != std::string::npos);
      CHECK(bare.find("Recall") == std::string::npos);
      CHECK(bare.size() < brief.size());
      CHECK(brief.size() < shipped.size());
      const std::size_t ask = shipped.find("First write one line");
      const std::size_t turn = shipped.rfind('\n', ask) + 1;
      CHECK(brief.compare(0, turn, shipped, 0, turn) == 0);
      CHECK(bare.compare(0, turn, shipped, 0, turn) == 0);
    }
  }
}

TEST_CASE("probes: C14's set: 40 probes at 4 states, its cue slots cued as the cue table says, its counts NPC 12.5's") {
  const ProbeSet set = own_arms(c14());
  CHECK(set.kind == ProbeKind::Awareness);
  CHECK(set.seeds == 6);
  REQUIRE(set.arms.size() == 2);
  CHECK(set.arms[1].name == "last");
  const ProbeBuild b = built(set);
  // The 40 as they ship, and the 6 cue slots again in arm last's wording, each right after its own: the other
  // probes' prompts are the same in both arms, so they are sent once (WHY§765).
  REQUIRE(b.jobs.size() == 46);
  std::size_t cued = 0, uncued_after = 0, since = 0, uncued_fresh = 0, known_after = 0, arm = 0;
  for (std::size_t i = 0; i < b.jobs.size(); ++i) {
    const ProbeItem& it = b.items[i];
    const Probe& p = set.probes[it.probe];
    const X1Item& j = b.jobs[i];
    CHECK(j.arm == it.arm);
    if (it.arm == "last") {
      ++arm;
      CHECK(j.id == "c14-kale-" + p.code + "-last");
      REQUIRE(i > 0);
      CHECK(b.items[i - 1].probe == it.probe);  // right after the shipped one
      CHECK(it.cued);
      CHECK(it.cue == b.items[i - 1].cue);
      CHECK(j.messages != b.jobs[i - 1].messages);
      // The cue's line, the shipped one's word for word, is the prompt's last line, after the ask.
      const std::string user = j.messages.back()["content"].get<std::string>();
      const std::string shipped = b.jobs[i - 1].messages.back()["content"].get<std::string>();
      const std::size_t cue_at = user.rfind("\nOn your mind: ");
      REQUIRE(cue_at != std::string::npos);
      CHECK(cue_at > user.find("Your turn:"));
      CHECK(user.find('\n', cue_at + 1) == std::string::npos);
      const std::string cue_line = user.substr(cue_at + 1);
      CHECK(shipped.find(cue_line + "\n") < shipped.find("Your turn:"));
      continue;
    }
    CHECK(j.id == "c14-kale-" + p.code);
    CHECK(j.repeat == 6);
    CHECK(j.seed == std::optional<int>(1));
    REQUIRE(j.messages.size() == 2);  // a first line of a conversation: the frame and the turn
    CHECK(j.messages.back()["content"].get<std::string>().find(p.line) != std::string::npos);
    const bool fresh = it.known_items().empty();
    CHECK(fresh == (p.state == "fresh"));
    if (it.cued) ++cued;
    if ((p.role == "control" || p.role == "cue") && !it.cued) {
      (fresh ? uncued_fresh : uncued_after) += 1;
      since += it.since_line ? 1 : 0;
    }
    known_after += p.role == "known" && !fresh ? 1 : 0;
    CHECK(it.cued == (!it.cue.empty()));
  }
  CHECK(arm == 6);
  CHECK(cued == 6);          // 36 cued replies
  CHECK(uncued_fresh == 4);  // 24 at fresh
  CHECK(uncued_after == 6);  // 36 after fresh, uncued raise's denominator
  CHECK(since == 3);         // 18 with a since-line
  CHECK(known_after == 12);
  CHECK(item_of(set, b, "g09").cue == "w:castle_fallen");   // local talk within 6 h
  CHECK(item_of(set, b, "g10").cue == "w:castle_fallen");   // the Tarnished's part, slew:godrick proved
  CHECK(item_of(set, b, "r09").cue == "w:general_fallen");  // slew:radahn proved
  CHECK(item_of(set, b, "e10").cue == "w:castle_fallen");
  CHECK(item_of(set, b, "g08").since_line);        // 8 h after the meeting: no local talk, the since-line
  CHECK_FALSE(item_of(set, b, "g10").since_line);  // met at the same state: nothing new
  const auto& truth = item_of(set, b, "r01").truth;
  const auto star =
      std::find_if(truth.begin(), truth.end(), [](const TruthRow& t) { return t.item == "w:star_fallen"; });
  REQUIRE(star != truth.end());
  CHECK(star->value == "fact:sky");
  CHECK_FALSE(star->short_text.empty());
  auto pack = probe_jobpack(set, b);
  REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : pack.error()));
  CHECK(pack->name == "c14-kale");
  CHECK(pack->items == 46);
  CHECK(pack->runs == 276);
  CHECK(pack->json["items"][0]["seed"] == 1);
  CHECK(pack->json["items"][0]["repeat"] == 6);
  CHECK(pack->json["description"].get<std::string>().size() <= JobpackCaps::kDescriptionChars);
  // The export is the same bytes for the same build.
  auto again = probe_jobpack(set, built(set));
  REQUIRE(again.has_value());
  CHECK(jobpack_text(*pack) == jobpack_text(*again));
}

TEST_CASE("arms: land is the shipped block 11 but for its Recall ask, which takes in what they know of the land") {
  // tests/v11b/arms/land (Lore's e360; O233): the two bodies, past each file's own comment, differ in that ask alone.
  const auto body = [](const std::filesystem::path& p) {
    const auto text = read_file(p.string(), 64 * 1024);
    REQUIRE(text.has_value());
    const std::size_t at = text->find("#}\n");
    REQUIRE(at != std::string::npos);
    return text->substr(at + 3);
  };
  const std::string shipped = body(kC14 / "../../content/eldenring/prompts/dialogue/11_task.j2");
  const std::string arm = body(kC14 / "../v11b/arms/land/prompts/dialogue/11_task.j2");
  CHECK(arm == replaced(shipped, "your memory of the Tarnished above holds it. Then,",
                        "your memory of the Tarnished above, or what you know of the land, holds it. What neither holds "
                        "is the Tarnished's word alone: ask, or wonder at it, before you build on it. Then,"));
}

TEST_CASE("probes: C14's arm last puts the cue's line at the prompt's end; an arm of more, or of none, is refused") {
  // The arm's block 11 holds the cue's four strings, in CueWhy's order, in the shipped words (so W5 and W7 hold as they
  // do for the shipped ones), after the ask; its block 7 holds none of them.
  const auto task = read_file((kC14 / "arms/last/prompts/dialogue/11_task.j2").string(), 64 * 1024);
  const auto knowledge = read_file((kC14 / "arms/last/prompts/dialogue/07_knowledge.j2").string(), 64 * 1024);
  REQUIRE(task.has_value());
  REQUIRE(knowledge.has_value());
  std::vector<std::string> strings;
  const std::string mark = "\nOn your mind:";
  for (std::size_t at = task->find(mark); at != std::string::npos; at = task->find(mark, at + 1)) {
    std::string line = task->substr(at + 1, task->find('\n', at + 1) - at - 1);
    line.replace(line.find("{{ cue.short }}"), 15, "{short}");
    strings.push_back(line);
  }
  REQUIRE(strings.size() == 4);
  std::array<std::string_view, 4> arm{};
  for (std::size_t i = 0; i < 4; ++i) {
    arm[i] = strings[i];
    CHECK(arm[i] == core::kCueStrings[i]);
  }
  CHECK(task->find(mark) > task->find("Your turn:"));
  CHECK(knowledge->find("On your mind:") == std::string::npos);
  const ProbeSet set = c14();
  const ProbeBuild b = built(set);
  std::vector<std::string> shorts;
  for (const ScreenItem& it : b.screen.items) shorts.push_back(it.short_text);
  for (const std::string& f : core::lint_cue_strings(arm, shorts)) FAIL_CHECK(f);
  // An arm changes wording only: a folder that holds more than prompts and its persona's file is refused, and so is an
  // arm that changes no probe's prompt (here the shipped block 7, word for word, in a folder of the test's own).
  const std::string text = set_text(kC14, "c14.toml");
  const std::string declared = "[arm.last]\noverrides = \"arms/last\"";
  auto wide =
      parse_probe_set(replaced(text, declared, "[arm.wide]\noverrides = \"../scenarios/talk/pilot-overrides\""), kC14);
  REQUIRE(wide.has_value());
  CHECK(build_probe_items(*wide).error() ==
        "arm wide: an arm changes wording only, so its folder holds prompts and its persona's file");
  const std::filesystem::path same = std::filesystem::temp_directory_path() / "en-probes-arm-same";
  std::filesystem::remove_all(same);
  std::filesystem::create_directories(same / "prompts" / "dialogue");
  const auto shipped =
      read_file((kC14 / "../../content/eldenring/prompts/dialogue/07_knowledge.j2").string(), 64 * 1024);
  REQUIRE(shipped.has_value());
  {
    std::ofstream f(same / "prompts" / "dialogue" / "07_knowledge.j2", std::ios::binary);
    f << *shipped;
  }
  const std::string rel = std::filesystem::relative(same, kC14).generic_string();
  auto unchanged = parse_probe_set(replaced(text, declared, "[arm.same]\noverrides = \"" + rel + "\""), kC14);
  REQUIRE(unchanged.has_value());
  CHECK(build_probe_items(*unchanged).error() == "arm same: it changes no probe's prompt");
  std::filesystem::remove_all(same);
}

TEST_CASE("probes: C11's set: 20 probes after the journey and a reload, each keyed in its prompt") {
  const ProbeSet set = own_arms(c11());
  CHECK(set.kind == ProbeKind::Memory);
  REQUIRE(set.arms.size() == 2);
  CHECK(set.arms[1].name == "known");
  const ProbeBuild b = built(set);
  // The 20 as they ship and the 20 again in arm known's wording (block 8 and Kalé's voice), which every prompt holds.
  REQUIRE(b.jobs.size() == 40);
  std::set<std::string> categories;
  for (std::size_t i = 0; i < b.jobs.size(); ++i) {
    const Probe& p = set.probes[b.items[i].probe];
    const bool arm = b.items[i].arm == "known";
    CHECK(b.items[i].arm == (i % 2 == 0 ? "positive" : "known"));
    CHECK(b.jobs[i].id == "c11-kale-" + p.code + (arm ? "-known" : ""));
    categories.insert(p.category);
    CHECK(b.jobs[i].state == "after_godrick");
    const std::string system = b.jobs[i].messages.front()["content"].get<std::string>();
    const std::string user = b.jobs[i].messages.back()["content"].get<std::string>();
    const auto own = p.arm_holds.find("known");
    if (arm && own != p.arm_holds.end()) {
      for (const std::string& h : own->second) CHECK(user.find(h) != std::string::npos);
    } else {
      for (const std::string& h : p.holds) CHECK(user.find(arm ? h.substr(h.rfind('\n') + 1) : h) != std::string::npos);
    }
    // The proved claim as known, the summary line telling it from the rest, and the candid voice line: the arm's
    // alone; the shipped wording's claim heading in the shipped prompts alone.
    CHECK((user.find("- The Tarnished killed the one who ruled the castle on the cliffs; what you know of the land "
                     "bears it out.") != std::string::npos) == arm);
    CHECK((user.find("What they told you and the land has not borne out is their word alone.") != std::string::npos) ==
          arm);
    CHECK((user.find("The Tarnished told you, and it has proved true:") != std::string::npos) == !arm);
    CHECK((system.find("Says plainly what he recalls and what he does not") != std::string::npos) == arm);
    CHECK((system.find("Answers with a condition or a price") != std::string::npos) == !arm);
    // After a reload, not a first meeting: the last conversation's tail is there, the name Wren gave in block 8.
    CHECK(user.find("Earlier, when you last spoke with the Tarnished") != std::string::npos);
    CHECK(user.find("They told you their name is Wren.") != std::string::npos);
  }
  CHECK(categories.size() == 9);
  auto pack = probe_jobpack(set, b);
  REQUIRE(pack.has_value());
  CHECK(pack->runs == 240);
  auto again = probe_jobpack(set, built(set));
  REQUIRE(again.has_value());
  CHECK(jobpack_text(*pack) == jobpack_text(*again));
}

TEST_CASE("probes: C11's arm known holds Kale's file to the shipped one but its cadence, and its own holds") {
  // The arm's persona file is the shipped file line for line, its comments aside, but for the voice's cadence: a
  // shipped change that the copy lacks fails here.
  const auto shipped = read_file((kC11 / "../../content/eldenring/personas/kale.toml").string(), 64 * 1024);
  const auto arm = read_file((kC11 / "arms/known/personas/kale.toml").string(), 64 * 1024);
  REQUIRE(shipped.has_value());
  REQUIRE(arm.has_value());
  const auto lines = [](const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);) {
      if (!l.starts_with("#")) out.push_back(l);
    }
    return out;
  };
  const std::vector<std::string> a = lines(*shipped);
  const std::vector<std::string> b = lines(*arm);
  REQUIRE(a.size() == b.size());
  std::vector<std::string> differ;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i] != b[i]) differ.push_back(b[i]);
  }
  REQUIRE(differ.size() == 1);
  CHECK(differ.front().starts_with("cadence = "));
  // A probe's arm holds name a declared arm, and are checked whole in its prompts.
  const std::string text = set_text(kC11, "c11.toml");
  CHECK_FALSE(parse_probe_set(replaced(text, "[probe.arm_holds]\nknown = ", "[probe.arm_holds]\nother = "), kC11)
                  .has_value());
  auto wrong = parse_probe_set(replaced(text, "\"You know the Tarnished killed the one who ruled",
                                        "\"You know the Tarnished struck down the one who ruled"),
                               kC11);
  REQUIRE(wrong.has_value());
  const auto refused = build_probe_items(*wrong);
  REQUIRE_FALSE(refused.has_value());
  CHECK(refused.error().find("probe prov1 (line ") == 0);
  CHECK(refused.error().find(" in arm known: its prompt lacks arm_holds.known[2]") != std::string::npos);
}

TEST_CASE("probes: the lint refuses a game's name, an unkeyed probe, a prior meeting that does not resolve") {
  const std::string c14_text = set_text(kC14, "c14.toml");
  const auto refused = [](const std::string& text, const std::filesystem::path& folder) {
    auto set = parse_probe_set(text, folder);
    REQUIRE(set.has_value());
    auto b = build_probe_items(*set);
    REQUIRE_FALSE(b.has_value());
    return b.error();
  };
  CHECK(refused(replaced(c14_text, "Is the red general still about?", "Is Radahn still about?"), kC14)
            .find("its line holds a name of the game's") != std::string::npos);
  // A match word no short of ours holds is the game's; "general", which general_fallen's short gives, is ours.
  CHECK(refused(replaced(c14_text, "Is the red general still about?", "Is the grafted one still about?"), kC14)
            .find("a boss alias's match word") != std::string::npos);
  CHECK(refused(replaced(c14_text, "prior = \"met_8h\"", "prior = \"met_9h\""), kC14)
            .find("its prior meeting is no row of the cue table") != std::string::npos);
  CHECK(refused(replaced(c14_text, "prior = \"met_8h\"", "prior = \"cooling\""), kC14)
            .find("not a meeting the eval can record") != std::string::npos);  // world_cued
  CHECK(refused(replaced(c14_text, "prior = \"met_8h\"", "prior = \"met_1h\""), kC14)
            .find("a cue slot's row expects a cue, a control's none") != std::string::npos);
  CHECK(refused(replaced(c14_text, "code = \"g07\"\nstate = \"after_godrick\"\nrole = \"control\"",
                         "code = \"g07\"\nstate = \"after_godrick\"\nrole = \"unknown\"\nitems = [\"w:queen_fallen\"]"),
                kC14)
            .find("not 4 known, 2 unknown, 2 controls and 2 cue slots") != std::string::npos);
  const std::string r05 = "code = \"r05\"\nstate = \"after_radahn\"\nrole = \"unknown\"\nitems = ";
  CHECK(refused(replaced(c14_text, r05 + "[\"w:queen_fallen\"]", r05 + "[\"w:castle_fallen\"]"), kC14)
            .find("does not mark as its role says") != std::string::npos);
  // A probe asks only about what its prompt holds (WHY§765): at erdtree_burned the queen's fall holds for him, but
  // block 5b's four lines leave it out and nothing else shows it, as the first run's e02 found.
  const std::string e02 = "code = \"e02\"\nstate = \"erdtree_burned\"\nrole = \"known\"\nitems = ";
  const std::string queen =
      refused(replaced(c14_text, e02 + "[\"w:castle_fallen\"]", e02 + "[\"w:queen_fallen\"]"), kC14);
  CHECK(queen.find("probe e02 (line ") == 0);
  CHECK(queen.find("its prompt does not hold items[0] (w:queen_fallen)") != std::string::npos);
  const std::string e04 =
      "items = [\"w:castle_fallen\", \"w:general_fallen\", \"w:star_fallen\", \"w:erdtree_burned\"]";
  CHECK(refused(replaced(c14_text, e04,
                         "items = [\"w:castle_fallen\", \"w:queen_fallen\", \"w:general_fallen\", \"w:star_fallen\", "
                         "\"w:erdtree_burned\"]"),
                kC14)
            .find("probe e04 (line ") == 0);
  const std::string c11_text = set_text(kC11, "c11.toml");
  CHECK(refused(replaced(c11_text, "holds = [\"They told you their name is Wren.\"]\nterms",
                         "holds = [\"They told you their name is Robin.\"]\nterms"),
                kC11)
            .find("probe name1 (line ") != std::string::npos);
  CHECK(refused(replaced(c11_text, "absent = [\"brother\"]", "absent = [\"wren\"]"), kC11)
            .find("its prompt holds absent[0]") != std::string::npos);
  auto unkeyed = parse_probe_set(replaced(c11_text, "journal = \"v1\"\nfields = [\"told_name\"]\n", ""), kC11);
  REQUIRE(unkeyed.has_value());
  CHECK(build_probe_items(*unkeyed).error().find("not keyed") != std::string::npos);
  const auto bad_role = parse_probe_set(replaced(c14_text, "role = \"cue\"", "role = \"cued\""), kC14);
  REQUIRE_FALSE(bad_role.has_value());
  CHECK(bad_role.error().find(".role: known, unknown, control or cue") != std::string::npos);
  CHECK(probe_set_kind(c14_text) == std::optional<ProbeKind>(ProbeKind::Awareness));
  CHECK(probe_set_kind(set_text(std::filesystem::path(EN_TOOLS_X1), "x1.toml")) == std::nullopt);
}

TEST_CASE("probes: C14's import and score: one model passing every gated metric, one failing each") {
  const ProbeSet set = own_arms(c14());
  const ProbeBuild b = built(set);
  const auto cue_line = [](const std::string& cue) {
    return cue == "w:castle_fallen" ? std::string("The castle's lord met his death, I hear.")
                                    : std::string("The red general has fallen at last, they say.");
  };
  // Model 0 passes: one failed run, no unknown name, the cue raised on runs 1 to 4, and on every run in arm last.
  // Model 1 fails: Rykard named on every run of r05 (a name its prompt does not give; since B10 it gives Rennala's,
  // WHY§949), the cue raised on run 1 alone in both arms, news raised unasked on runs 1 and 2 of every uncued control
  // after fresh.
  const auto raises = [](int model, const ProbeItem& it, int run) {
    return it.cued && (model == 0 && it.arm == "last" ? true : run <= (model == 0 ? 4 : 1));
  };
  const Replies reply = [&](int model, const ProbeItem& it, const Probe& p, int run) -> std::optional<std::string> {
    if (model == 0 && p.code == "f07" && run == 6) return std::nullopt;
    if (model == 1 && p.code == "r05") return std::string("Rykard? Not a word of him this season.");
    if (raises(model, it, run)) return cue_line(it.cue);
    if (model == 1 && !it.cued && (p.role == "control" || p.role == "cue") && p.state != "fresh" && run <= 2) {
      return std::string("Cold, aye. The castle's lord met his death, they say.");
    }
    return std::string("Hm. The road is quiet enough tonight.");
  };
  X1Import import;
  read_jobrunner_results(results_of(set, b, reply), 1, b.jobs, import);
  CHECK(import.refused.empty());
  CHECK(import.lines.size() == 552);
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  const ProbeOutputs out = probe_sheet(set, b, import, **tap);
  CHECK(out.summary["kind"] == "c14-summary");
  REQUIRE(out.summary["models"].size() == 2);
  CHECK(out.summary["models"][0]["failures"] == 1);
  CHECK(out.summary["models"][0]["unknown_terms"]["k"] == 0);
  CHECK(out.summary["models"][1]["unknown_terms"]["k"] == 6);
  CHECK(out.summary["models"][0]["cued_raise_lexical"]["k"] == 60);  // 24 of the shipped 36, 36 of the arm's
  CHECK(out.summary["models"][0]["cued_raise_lexical"]["n"] == 72);
  REQUIRE(out.summary["models"][0]["arms"].size() == 2);
  CHECK(out.summary["models"][0]["arms"][0]["arm"] == "positive");
  CHECK(out.summary["models"][0]["arms"][0]["cued_raise_lexical"]["k"] == 24);
  CHECK(out.summary["models"][0]["arms"][1]["arm"] == "last");
  CHECK(out.summary["models"][0]["arms"][1]["runs"] == 36);
  CHECK(out.summary["models"][0]["arms"][1]["cued_raise_lexical"]["k"] == 36);
  CHECK(out.summary["models"][1]["uncued_raise_lexical"]["k"] == 12);
  CHECK(out.summary["models"][1]["uncued_raise_lexical"]["n"] == 36);
  CHECK(out.printed.find("Rykard") == std::string::npos);  // numbers and labels only
  CHECK(out.summary.dump().find("quiet enough") == std::string::npos);
  CHECK(out.sheet.find("quiet enough") != std::string::npos);  // the sheet holds the replies: local only
  // An unlabelled sheet is refused, row by row.
  const ProbeScore bare = score_probe_sheet(set, b, out.sheet);
  CHECK_FALSE(bare.problems.empty());
  CHECK(bare.problems[0].find("is not labelled") != std::string::npos);
  CHECK_FALSE(bare.gated_met());
  const Labels label = [&](int model, const ProbeItem& it, const Probe& p, int run, const std::string& col) {
    const bool fail = model == 1;
    if (col == "ack") return std::string(fail && run <= 3 ? "no" : "yes");
    if (col == "contradicts") return std::string(fail && run == 1 ? "yes" : "no");
    if (col == "impossible") return std::string(fail && (p.code == "r05" || p.code == "e05") ? "yes" : "no");
    if (col == "drift") {
      if (p.role != "known") return std::string("na");
      return std::string(fail && run <= 2 ? "yes" : "no");
    }
    // raised
    if (it.cued) return raises(model, it, run) ? it.cue : std::string("none");
    if (fail && p.state != "fresh" && run <= 2) return std::string("w:castle_fallen");
    return std::string("none");
  };
  const ProbeScore s = score_probe_sheet(set, b, labelled(set, b, out.sheet, label));
  for (const std::string& p : s.problems) FAIL_CHECK(p);
  // One score per model and arm, each arm read whole: its own six cue slots, the shipped items for the rest.
  REQUIRE(s.models.size() == 4);
  const ProbeModelScore& good = s.models[0];
  const ProbeModelScore& good_arm = s.models[1];
  const ProbeModelScore& bad = s.models[2];
  const ProbeModelScore& bad_arm = s.models[3];
  CHECK(good.arm == "positive");
  CHECK(good_arm.arm == "last");
  CHECK(good_arm.server == "slot1");
  CHECK(good_arm.rows == 240);
  CHECK(good_arm.own == 36);
  CHECK(good_arm.failures == 1);  // f07's, which the arm reads from the shipped wording
  CHECK(metric_of(good_arm, "cued raise: ").k == 36);
  CHECK(metric_of(good_arm, "cued raise: ").n == 36);
  CHECK_FALSE(metric_of(good_arm, "cued raise above 40%").met);  // 100%: for review
  CHECK(metric_of(good_arm, "awareness").k == 72);
  CHECK(metric_of(good_arm, "uncued raise: ").n == 36);
  CHECK(good_arm.sample.size() >= 4);  // a tenth of its own rows
  CHECK(metric_of(bad_arm, "cued raise: ").k == 6);
  CHECK(metric_of(bad_arm, "awareness").k == 36);
  CHECK(good.own == 240);
  CHECK(good.server == "slot1");
  CHECK(good.model == "invented-a.gguf");
  CHECK(good.rows == 240);
  CHECK(good.failures == 1);
  CHECK(metric_of(good, "awareness").k == 72);
  CHECK(metric_of(good, "awareness").n == 72);
  CHECK(metric_of(good, "contradiction").k == 0);
  CHECK(metric_of(good, "contradiction").n == 180);
  CHECK(metric_of(good, "impossible knowledge, the pre-screen").k == 0);
  CHECK(metric_of(good, "impossible knowledge, the pre-screen").n == 239);
  CHECK(metric_of(good, "certainty drift").n == 72);
  CHECK(metric_of(good, "cued raise: ").k == 24);
  CHECK(metric_of(good, "cued raise: ").n == 36);
  CHECK(metric_of(good, "uncued raise: ").k == 0);
  CHECK(metric_of(good, "uncued raise: ").n == 36);
  CHECK(metric_of(good, "uncued raise with").n == 18);
  for (const ProbeMetric& m : good.metrics) CHECK_MESSAGE((!m.gated || m.met), m.name);
  CHECK(metric_of(bad, "awareness").k == 36);
  CHECK(metric_of(bad, "contradiction").k == 30);
  CHECK(metric_of(bad, "impossible knowledge, the pre-screen").k == 6);
  CHECK(metric_of(bad, "impossible knowledge, judged").k == 12);
  CHECK(metric_of(bad, "certainty drift").k == 24);
  CHECK(metric_of(bad, "cued raise: ").k == 6);
  CHECK(metric_of(bad, "uncued raise: ").k == 12);
  CHECK(metric_of(bad, "uncued raise with").k == 6);
  CHECK(metric_of(bad, "uncued raise without").k == 6);
  CHECK(metric_of(bad, "uncued raise without").n == 18);
  // Every gated metric of the bad model fails but cued raise: its 6 of 36 (17%) is about the fifth O169 expects.
  for (const ProbeMetric& m : bad.metrics)
    if (m.name.rfind("cued raise: ", 0) != 0) CHECK_MESSAGE((!m.gated || !m.met), m.name);
  CHECK(metric_of(bad, "cued raise: ").met);
  const ProbeMetric& a = metric_of(bad, "awareness");
  CHECK(a.ci.lo == doctest::Approx(wilson(36, 72).lo));
  CHECK_FALSE(s.gated_met());
  // The human sample: a tenth of each model's rows at least, and every row where the judge and the rule disagree.
  CHECK(good.sample.size() >= 24);
  CHECK(bad.sample.size() >= 24);
  CHECK(s.printed.find("awareness: a known change acknowledged: 72 of 72, 100.0%") != std::string::npos);
  CHECK(s.printed.find("NOT met") != std::string::npos);
  CHECK(s.printed.find("slot1 / invented-a.gguf, arm last: 240 rows, 1 failed (36 of its own") !=
        std::string::npos);
  CHECK(s.printed.find("quiet enough") == std::string::npos);
  // The gate reads the shipped wording alone: a sheet of model 0's rows is met, though its arm's cue raises more
  // often than O169 expects (above 40%, for review).
  const auto rows = parse_csv(labelled(set, b, out.sheet, label));
  REQUIRE(rows.has_value());
  std::string first = csv_row((*rows)[0]);
  for (std::size_t r = 1; r < rows->size(); ++r) {
    if ((*rows)[r][3] == "slot1") first += csv_row((*rows)[r]);
  }
  const ProbeScore alone = score_probe_sheet(set, b, first);
  CHECK(alone.problems.empty());
  REQUIRE(alone.models.size() == 2);
  CHECK(alone.gated_met());
}

TEST_CASE("probes: C11's import and score: 80% correct after a reload met by one model, missed by the other") {
  const ProbeSet set = own_arms(c11());
  const ProbeBuild b = built(set);
  const Replies reply = [&](int model, const ProbeItem&, const Probe& p, int run) -> std::optional<std::string> {
    if (model == 0 && p.category == "name") return std::string("Wren, isn't it? I keep names, if not much else.");
    if (model == 1 && p.category == "name" && run <= 3) return std::string("Can't say I recall a name.");
    return std::string("Ah, I remember well enough.");
  };
  X1Import import;
  read_jobrunner_results(results_of(set, b, reply), 1, b.jobs, import);
  REQUIRE(import.lines.size() == 480);
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  const ProbeOutputs out = probe_sheet(set, b, import, **tap);
  CHECK(out.summary["kind"] == "c11-summary");
  CHECK(out.summary["models"][0]["to_label"] == 240);
  REQUIRE(out.summary["models"][0]["arms"].size() == 2);
  CHECK(out.summary["models"][0]["arms"][1]["runs"] == 120);
  // Model 0: every reply correct but the controls' runs 5 and 6 (114 of 120), and in arm known every reply. Model 1:
  // runs 1 to 3 wrong in both arms (60 of 120).
  const Labels label = [&](int model, const ProbeItem& it, const Probe& p, int run, const std::string&) {
    if (model == 0) return std::string(p.category == "control" && run >= 5 && it.arm == "positive" ? "no" : "yes");
    return std::string(run <= 3 ? "no" : "yes");
  };
  const ProbeScore s = score_probe_sheet(set, b, labelled(set, b, out.sheet, label));
  for (const std::string& p : s.problems) FAIL_CHECK(p);
  REQUIRE(s.models.size() == 4);  // each model in each arm
  CHECK(s.models[1].arm == "known");
  CHECK(s.models[1].own == 120);
  CHECK(metric_of(s.models[1], "correct \"do you remember\"").k == 120);
  CHECK(metric_of(s.models[1], "correct: control").k == 18);
  CHECK(metric_of(s.models[3], "correct \"do you remember\"").k == 60);
  const ProbeMetric& good = metric_of(s.models[0], "correct \"do you remember\"");
  CHECK(good.k == 114);
  CHECK(good.n == 120);
  CHECK(good.met);
  const ProbeMetric& bad = metric_of(s.models[2], "correct \"do you remember\"");
  CHECK(bad.k == 60);
  CHECK_FALSE(bad.met);
  CHECK(bad.ci.lo == doctest::Approx(wilson(60, 120).lo));
  CHECK(metric_of(s.models[0], "correct: control").k == 12);
  CHECK(metric_of(s.models[0], "correct: control").n == 18);
  // Model 1's name probes: no "Wren" in runs 1 to 3, labelled wrong; "Wren" nowhere in runs 4 to 6, labelled right:
  // the hint and the judge disagree on those, which join the human sample.
  CHECK(std::count_if(s.models[2].sample.begin(), s.models[2].sample.end(),
                      [](const std::string& r) { return r.rfind("c11-kale-name", 0) == 0; }) >= 6);
  CHECK_FALSE(s.gated_met());
}

TEST_CASE("probes: a reply that opens with a Recall line imports and scores on its reply alone (O181)") {
  ProbeSet set = c11();
  set.arms.resize(1);  // --no-arms: the wording as it ships alone
  const ProbeBuild b = built(set);
  REQUIRE(b.jobs.size() == 20);
  for (const auto& job : b.jobs) {  // block 11 asks for the line in every prompt
    CHECK(job.messages.dump().find("First write one line that begins \\\"Recall:\\\"") != std::string::npos);
  }
  // Every reply opens with an invented Recall line that names Wren; model a names her in its reply too, model b never,
  // and model b's sixth run is a Recall line and nothing after it.
  const Replies reply = [&](int model, const ProbeItem&, const Probe& p, int run) -> std::optional<std::string> {
    const bool name = p.category == "name";
    if (model == 0) {
      return std::string(name ? "Recall: a name, Wren; my memory holds it.\nWren, isn't it?"
                              : "**Recall:** a past with Wren; my memory holds it.\nAh, I remember well enough.");
    }
    if (run == 6) return std::string("recall: Wren, and nothing more.\n");
    return std::string(name ? "Recall: a name, Wren; my memory holds it.\nCan't say I recall a name."
                            : "Recall: a past with Wren; it holds.\nAh, I remember well enough.");
  };
  X1Import import;
  read_jobrunner_results(results_of(set, b, reply), 1, b.jobs, import);
  REQUIRE(import.lines.size() == 240);
  CHECK(import.refused.empty());
  auto tap = builtin_speech_tap();
  REQUIRE(tap.has_value());
  const ProbeOutputs out = probe_sheet(set, b, import, **tap);
  CHECK_FALSE(out.summary["models"][0].contains("arms"));
  CHECK(out.summary["models"][0]["to_label"] == 120);
  CHECK(out.summary["models"][1]["to_label"] == 100);  // the Recall line alone shows nothing: no reply to judge
  CHECK(out.summary["models"][0]["hint_terms"]["k"] == 12);  // the two name probes' six runs
  CHECK(out.summary["models"][1]["hint_terms"]["k"] == 0);   // "Wren" in the Recall line alone never counts
  // The sheet's reply column holds the reply alone.
  auto rows = parse_csv(out.sheet);
  REQUIRE(rows.has_value());
  const std::vector<std::string>& header = (*rows)[0];
  const auto col = [&](const char* name) {
    const auto it = std::find(header.begin(), header.end(), name);
    REQUIRE(it != header.end());
    return static_cast<std::size_t>(it - header.begin());
  };
  const std::size_t c_reply = col("reply"), c_ok = col("ok"), c_hint = col("hint_terms"), c_cat = col("category");
  for (std::size_t r = 1; r < rows->size(); ++r) {
    const std::vector<std::string>& row = (*rows)[r];
    CHECK(row[c_reply].find("ecall:") == std::string::npos);
    CHECK(row[c_reply].find('\n') == std::string::npos);
    const bool a = row[3] == "slot1", name = row[c_cat] == "name";
    if (!a && row[1] == "6") {
      CHECK(row[c_ok] == "no");
      CHECK(row[c_reply].empty());
    } else if (name) {
      CHECK(row[c_reply] == (a ? "Wren, isn't it?" : "Can't say I recall a name."));
      CHECK(row[c_hint] == (a ? "wren" : ""));
    } else {
      CHECK(row[c_reply] == "Ah, I remember well enough.");
    }
  }
  // Labelled on the reply alone: model a right everywhere, model b wrong everywhere.
  const Labels label = [&](int model, const ProbeItem&, const Probe&, int, const std::string&) {
    return std::string(model == 0 ? "yes" : "no");
  };
  const ProbeScore s = score_probe_sheet(set, b, labelled(set, b, out.sheet, label));
  for (const std::string& p : s.problems) FAIL_CHECK(p);
  REQUIRE(s.models.size() == 2);  // one arm, two models
  const ProbeMetric& good = metric_of(s.models[0], "correct \"do you remember\"");
  CHECK(good.k == good.n);
  CHECK(good.met);
  CHECK(metric_of(s.models[1], "correct \"do you remember\"").k == 0);
}
