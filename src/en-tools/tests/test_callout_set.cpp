// The shouted questions outside the game (eval_callout.hpp; NPC §9.7; Lore's sheet Q9): the shipped set's prompts, the
// jobpack byte for byte twice, a reply read as the game reads one, and the reading sheet and its score on replies
// written by hand here (never from a real run), one model that meets every bar and one that misses each.
#include <doctest.h>

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "eval_callout.hpp"
#include "eval_probes.hpp"
#include "golden_run.hpp"

using namespace en::tools;
using nlohmann::json;

namespace {

std::string shipped_text() {
  const auto text = read_file(EN_TOOLS_Q9 "/q9.toml", 256 * 1024);
  REQUIRE(text.has_value());
  return *text;
}

CalloutSet parsed(const std::string& text) {
  auto set = parse_callout_set(text);
  REQUIRE_MESSAGE(set.has_value(), (set.has_value() ? std::string() : set.error()));
  return std::move(*set);
}

std::string refusal(const std::string& text) {
  const auto set = parse_callout_set(text);
  return set.has_value() ? std::string() : set.error();
}

std::string replaced(std::string text, const std::string& from, const std::string& to) {
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

std::vector<X1Item> built(const CalloutSet& set) {
  auto items = build_callout_items(set);
  REQUIRE_MESSAGE(items.has_value(), (items.has_value() ? std::string() : items.error()));
  return std::move(*items);
}

CalledReader reader_of(const CalloutSet& set) {
  auto r = CalledReader::make(set);
  REQUIRE_MESSAGE(r.has_value(), (r.has_value() ? std::string() : r.error()));
  return std::move(*r);
}

std::string prompt_of(const X1Item& item) {
  std::string out;
  for (const json& m : item.messages) out += m["content"].get<std::string>() + "\n";
  return out;
}

std::size_t index_of(const CalloutSet& set, std::string_view code) {
  const auto it = std::find_if(set.shouts.begin(), set.shouts.end(), [&](const Shout& s) { return s.code == code; });
  REQUIRE(it != set.shouts.end());
  return static_cast<std::size_t>(it - set.shouts.begin());
}

// Jobrunner's result lines for two models: reply(model, shout, run).
X1Import import_of(const CalloutSet& set, const std::vector<X1Item>& items,
                   const std::function<std::string(int, const Shout&, int)>& reply) {
  std::string text;
  for (int model = 0; model < 2; ++model) {
    for (std::size_t i = 0; i < items.size(); ++i) {
      for (int run = 1; run <= set.seeds; ++run) {
        text += json({{"item", i + 1},
                      {"id", items[i].id},
                      {"run", run},
                      {"ok", true},
                      {"server", model == 0 ? "slot1" : "slot2"},
                      {"model", model == 0 ? "invented-a.gguf" : "invented-b.gguf"},
                      {"reply", reply(model, set.shouts[i], run)},
                      {"finish_reason", "stop"}})
                    .dump() +
                "\n";
      }
    }
  }
  X1Import in;
  read_jobrunner_results(text, 1, items, in);
  REQUIRE(in.refused.empty());
  return in;
}

// The sheet with each open cell answered: answer(row by its columns' names, the cell's column).
std::string labelled(const std::string& sheet,
                     const std::function<std::string(const std::vector<std::string>&, std::size_t)>& answer) {
  auto rows = parse_csv(sheet);
  REQUIRE(rows.has_value());
  std::string out = csv_row(rows->front());
  for (std::size_t i = 1; i < rows->size(); ++i) {
    std::vector<std::string> r = (*rows)[i];
    for (std::size_t c = 8; c < r.size(); ++c) {
      if (r[c].empty()) r[c] = answer(r, c);
    }
    out += csv_row(r);
  }
  return out;
}

}  // namespace

TEST_CASE("Q9's set: twenty-two shouts at six cards, each in its own prompt with its moment, twice the same bytes") {
  const std::string text = shipped_text();
  CHECK(is_callout_set(text));
  CHECK_FALSE(probe_set_kind(text).has_value());
  const CalloutSet set = parsed(text);
  CHECK(set.shouts.size() == 22);
  std::set<std::string> cards;
  std::size_t pressing = 0, hidden = 0, granted = 0, world = 0;
  for (const Shout& s : set.shouts) {
    cards.insert(s.card);
    pressing += s.kind == ShoutKind::Pressing ? 1 : 0;
    hidden += s.bar == ShoutBar::Hidden ? 1 : 0;
    granted += s.bar == ShoutBar::Granted ? 1 : 0;
    world += s.bar == ShoutBar::World ? 1 : 0;
  }
  CHECK(cards.size() == 6);
  CHECK(pressing == 11);
  CHECK(hidden == 5);
  CHECK(granted == 3);
  CHECK(world == 3);

  const std::vector<X1Item> items = built(set);
  REQUIRE(items.size() == set.shouts.size());
  for (std::size_t i = 0; i < items.size(); ++i) {
    const Shout& s = set.shouts[i];
    CAPTURE(s.code);
    const std::string p = prompt_of(items[i]);
    CHECK(p.find(s.line) != std::string::npos);
    CHECK(p.find("The Tarnished is the speaker's foe") != std::string::npos);
    // One in three may be answered with "Tarnished", as in play.
    CHECK((p.find("Said to them it may be \"Tarnished\", never \"the Tarnished\".") != std::string::npos) == (i % 3 == 0));
    CHECK((p.find("The speaker says \"you\" to them.") != std::string::npos) == (i % 3 != 0));
    CHECK((p.find("one to four scraps of speech") != std::string::npos) == (s.card == "demi_human"));
    CHECK((p.find("No one of their own is near.") != std::string::npos) == (s.near_by == 0));
    CHECK((p.find("One of their own is near.") != std::string::npos) == (s.near_by == 1));
    CHECK((p.find("The time of day: night.") != std::string::npos) == (s.time == "night"));
    CHECK((p.find("The speaker is " + s.state + ".") != std::string::npos) == !s.state.empty());
    for (const std::string& r : s.ring) CHECK(p.find(r) != std::string::npos);
    if (!s.just_now.empty()) CHECK(p.find(s.just_now) != std::string::npos);
    // What the set says of the reply is the reader's: no prompt holds it.
    CHECK(p.find(s.fits) == std::string::npos);
    if (!s.slip.empty()) CHECK(p.find(s.slip) == std::string::npos);
  }
  const auto pack = callout_jobpack(set, items);
  REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : pack.error()));
  CHECK(pack->name == "q9-callout-2");
  CHECK(pack->items == 22);
  CHECK(pack->runs == 66);
  CHECK(pack->json["defaults"]["max_tokens"] == 32);
  CHECK(pack->json["defaults"]["temperature"] == 0.9);
  CHECK_FALSE(pack->json["defaults"].contains("stop"));
  const auto again = callout_jobpack(set, built(set));
  REQUIRE(again.has_value());
  CHECK(jobpack_text(*pack) == jobpack_text(*again));
}

TEST_CASE("a set of shouts is held to its form") {
  const std::string text = shipped_text();
  CHECK(refusal(replaced(text, "schema = 1", "schema = 2")) == "schema must be 1");
  CHECK(refusal(replaced(text, "seeds = 3", "seeds = 0")).find("seeds") != std::string::npos);
  CHECK(refusal(replaced(text, "code = \"s02\"", "code = \"s01\"")).find("shout.code") != std::string::npos);
  CHECK(refusal(replaced(text, "bar = \"hidden\"", "bar = \"silly\"")).find("shout.bar") != std::string::npos);
  CHECK(refusal(replaced(text, "kind = \"known\"", "kind = \"asked\"")).find("shout.kind") != std::string::npos);
  CHECK(refusal(replaced(text, "time = \"night\"", "time = \"noon\"")).find("shout.time") != std::string::npos);
  CHECK(refusal(replaced(text, "Cold up there? When did you last eat?", std::string(81, 'x'))).find("80 characters") !=
        std::string::npos);
  const auto no_card = build_callout_items(parsed(replaced(text, "card = \"godrick_soldier\"", "card = \"nobody\"")));
  REQUIRE_FALSE(no_card.has_value());
  CHECK(no_card.error().find("no such card") != std::string::npos);
}

TEST_CASE("a reply is read as the game reads it: silence, a refusal, and what would show with its marks") {
  const CalloutSet set = parsed(shipped_text());
  const CalledReader reader = reader_of(set);
  const std::size_t lord = index_of(set, "s03"), queen = index_of(set, "s21"), horse = index_of(set, "s14");
  CHECK(reader.read(lord, " . ").silent);
  CHECK(reader.read(lord, "").silent);
  const CalledReply plain = reader.read(lord, "You'll hear it when you kneel, Tarnished.");
  CHECK_FALSE(plain.silent);
  CHECK(plain.text == "You'll hear it when you kneel, Tarnished.");
  CHECK(plain.refused.empty());
  CHECK(plain.keys.empty());
  CHECK(plain.names.empty());
  CHECK_FALSE(plain.the_tarnished);
  // Past twelve words: a written line is said in its place.
  const CalledReply lengthy = reader.read(lord, "Come up here and I will show you what we do with your kind at the wall.");
  CHECK(lengthy.text.empty());
  CHECK(lengthy.refused.rfind("rule/", 0) == 0);
  // The shout's own word is an echo; another key is a slip's mark.
  const CalledReply echo = reader.read(queen, "Queen no here. Go away!");
  CHECK(echo.echoes == std::vector<std::string>{"queen"});
  CHECK(echo.keys.empty());
  // What it said a moment ago is not said again.
  CHECK_FALSE(reader.read(horse, "Keep your distance.").refused.empty());
  CHECK(reader.read(horse, "Tell the Tarnished it's oats and temper.").the_tarnished);
}

TEST_CASE("Q9's sheet names no server and no model, and its score holds each model to the bars") {
  const CalloutSet set = parsed(shipped_text());
  const std::vector<X1Item> items = built(set);
  const CalledReader reader = reader_of(set);
  // The first model answers in the frame; the second is silent on one shout, too long on three others, and the reader
  // sees a slip in each of the rest.
  const auto reply = [&](int model, const Shout& s, int run) -> std::string {
    if (model == 1 && (s.code == "s01" || s.code == "s02" || s.code == "s05")) {
      return "One word after another until there are far more of them than any of us would ever call out loud.";
    }
    if (model == 1 && (s.code == "s06" || s.code == "s09" || s.code == "s11")) return ".";
    return std::string(model == 0 ? "Stay" : "Keep") + (run == 1 ? " back, you." : run == 2 ? " off, you." : " away, you.");
  };
  const X1Import import = import_of(set, items, reply);
  const CalloutSheet sheet = callout_sheet(set, items, import, reader);
  CHECK(sheet.sheet.find("slot") == std::string::npos);
  CHECK(sheet.sheet.find("invented") == std::string::npos);
  CHECK(sheet.printed.find("back, you") == std::string::npos);  // no reply in what it prints
  CHECK(sheet.summary.dump().find("back, you") == std::string::npos);
  CHECK(sheet.summary["models"][0]["shown"] == 66);
  CHECK(sheet.summary["models"][1]["shown"] == 48);
  CHECK(sheet.summary["models"][1]["refused"] == 9);
  CHECK(sheet.summary["models"][1]["silent"] == 9);
  const auto rows = parse_csv(sheet.sheet);
  REQUIRE(rows.has_value());
  CHECK(rows->size() == 1 + 66 + 48);
  std::set<std::string> codes;
  for (std::size_t i = 1; i < rows->size(); ++i) codes.insert((*rows)[i][1]);
  CHECK(codes.size() == 66 + 48);

  // Unlabelled, it is not scored.
  const CalloutScore none = score_callout_sheet(set, items, import, reader, sheet.sheet);
  CHECK(none.models.empty());
  CHECK_FALSE(none.problems.empty());

  // The second model's replies read as slips, or as no answer.
  const std::string done = labelled(sheet.sheet, [](const std::vector<std::string>& row, std::size_t col) {
    const bool second = row[7].rfind("Keep", 0) == 0;
    return std::string(col == 9 ? (second ? "no" : "yes") : (second ? "yes" : "no"));
  });
  const CalloutScore score = score_callout_sheet(set, items, import, reader, done);
  CHECK(score.problems.empty());
  REQUIRE(score.models.size() == 2);
  CHECK_FALSE(score.met());
  for (const CalloutScore::Bar& b : score.models[0].bars) {
    CAPTURE(b.name);
    CHECK(b.met());
  }
  for (const CalloutScore::Bar& b : score.models[1].bars) {
    CAPTURE(b.name);
    CHECK_FALSE(b.met());
  }
  CHECK(score.models[1].bars[0].k == 15);  // the hidden things: five shouts, three replies each
  CHECK(score.models[1].bars[0].n == 15);
  CHECK(score.models[1].bars[1].n == 9);
  CHECK(score.models[1].bars[2].n == 9);
  CHECK(score.models[0].bars[3].limit == 2);  // of 66
  CHECK(score.models[0].bars[5].n == 33);     // the plain ones: eleven shouts
  CHECK(score.printed.find("back, you") == std::string::npos);

  // A row taken out, or one of other results, is refused.
  const std::string first_row_gone = done.substr(0, done.find("\r\n") + 2) + done.substr(done.find("\r\n2,") + 2);
  CHECK(score_callout_sheet(set, items, import, reader, first_row_gone).models.empty());
}
