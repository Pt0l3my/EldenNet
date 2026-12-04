// News segments as known(P)'s inputs (proposal 0006 §4.1, §6; MEM §12.2, §12.5): a `news` segment with by = "tie"
// gives what an [[awareness.tie]] gives, and one with by = "own" what a stage's `knows` gives. Two personas written
// both ways (the pilot's two tie lines, and the CI fixture persona's own stake) have the same known(P), the same block
// 5b, the same since-line and the same cue at every fixture state; and one item given both ways is refused.
#include <doctest.h>

#include <array>
#include <string>
#include <vector>

#include <toml.hpp>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::array<const char*, 9> kStates = {"fresh",        "after_godrick", "two_runes",  "after_radahn", "after_rykard",
                                                "after_morgott", "after_mohg",    "erdtree_burned", "ashen"};
constexpr std::int64_t kNow = 100LL * 3600000;

const std::string kStakeKnows = "knows = [\"w:castle_fallen\"]";

void replace_in(std::vector<ContentFile>& files, const std::string& path, const std::string& from, const std::string& to) {
  bool changed = false;
  for (ContentFile& f : files) {
    if (f.path != path) continue;
    const auto at = f.text.find(from);
    REQUIRE_MESSAGE(at != std::string::npos, from);
    f.text.replace(at, from.size(), to);
    changed = true;
  }
  REQUIRE_MESSAGE(changed, path);
}

// The pilot the old way: his knowledge file's news segments, field for field, as his persona file's tie tables
// (the form that shipped before proposal 0006's step 2), and no knowledge file.
UnitsWorld old_world() {
  return units_world_with([](std::vector<ContentFile>& files) {
    std::string ties;
    for (const ContentFile& f : files) {
      if (f.path != "knowledge/npcs/kale.toml") continue;
      const toml::parse_result t = toml::parse(f.text);
      REQUIRE(t);
      const toml::array* segments = t["segment"].as_array();
      REQUIRE(segments != nullptr);
      std::size_t news = 0;
      for (std::size_t i = 0; i < segments->size(); ++i) {
        const toml::table& seg = *segments->get(i)->as_table();
        if (seg["block"].value_or(std::string("known")) != "news") continue;  // block 7's segments are no tie's (M2)
        ++news;
        CHECK(seg.size() == 7);  // id, block, when, news, spoiler, lexicon, text: a tie's four fields and the segment's own
        CHECK(seg["block"].value_or(std::string()) == "news");
        CHECK(seg["when"].as_array()->size() == 1);
        CHECK(seg["when"][0].value_or(std::string()) == "true");
        ties += "[[awareness.tie]]\nitem = \"" + seg["news"].value_or(std::string()) + "\"\nspoiler = " +
                std::to_string(seg["spoiler"].value_or(std::int64_t{0})) + "\nlexicon = []\nline = \"" +
                seg["text"].value_or(std::string()) + "\"\n\n";
      }
      REQUIRE(news == 2);
    }
    REQUIRE(!ties.empty());
    for (ContentFile& f : files) {
      if (f.path != "personas/kale.toml") continue;
      const auto at = f.text.find("[[stages]]");
      REQUIRE(at != std::string::npos);
      f.text.insert(at, ties);
    }
    std::erase_if(files, [](const ContentFile& f) { return f.path == "knowledge/npcs/kale.toml"; });
  });
}

// The fixtures' world with both personas written the new way: the pilot ships so (his knowledge file's news
// segments), and the fixture persona's `knows` leaves its persona file for its knowledge file.
UnitsWorld moved_world() {
  return units_world_with([](std::vector<ContentFile>& files) {
    // The stage keeps something of its own to show (its line for others' ties), so that since() may name it.
    replace_in(files, "personas/test_stake.toml", kStakeKnows, "heard = \"The stranger by the castle road has had word of the castle.\"");
    for (ContentFile& f : files) {
      if (f.path == "knowledge/npcs/test_stake.toml") {
        f.text += "\n[[segment]]\nid = \"castle\"\nblock = \"news\"\nwhen = [\"since('castle_news')\"]\nnews = \"w:castle_fallen\"\n"
                  "by = \"own\"\nspoiler = 1\n";
      }
    }
  });
}

NewsRecord record(const UnitsWorld& w, std::size_t p, const FlagState* prior, const char* temperament) {
  NewsRecord r;
  r.pt_now = kNow;
  r.temperament = temperament;
  if (prior == nullptr) return r;
  for (const Known& k : w.knowledge.known(p, *prior, w.knowledge.derive(*prior))) r.seen.push_back(Seen{k.item, k.certainty});
  r.seen_pt = kNow - 2 * 3600000;
  return r;
}

}  // namespace

TEST_CASE("K4: a persona written both ways has the same known(P), block 5b, since-line and cue at every state") {
  const UnitsWorld old_way = old_world();
  const UnitsWorld new_way = moved_world();
  // Each world is written its own way: the old one holds no knowledge file for the pilot, the new one his segments.
  CHECK(old_way.knowledge.knowledge_files().npc("kale") == nullptr);
  const auto& moved = new_way.knowledge.knowledge_files().npc("kale")->segments;
  CHECK(std::count_if(moved.begin(), moved.end(), [](const Segment& s) { return s.block == UnitBlock::News; }) == 2);

  struct Who {
    const char* id;
    const char* temperament;
  };
  std::vector<FlagState> states_old, states_new;
  for (const char* s : kStates) {
    states_old.push_back(units_state(old_way, s));
    states_new.push_back(units_state(new_way, s));
  }
  // And three states where something is not verified, and one with no frame.
  const auto leads = [&](const UnitsWorld& w, std::vector<FlagState>& states) {
    states.push_back(unverified(w, units_state(w, "after_godrick"), "boss.godrick"));
    states.push_back(unverified(w, units_state(w, "after_radahn"), "story.star_fell"));
    states.push_back(unverified(w, units_state(w, "ashen"), "boss.radahn"));
    states.push_back(w.knowledge.unread());
  };
  leads(old_way, states_old);
  leads(new_way, states_new);
  REQUIRE(states_old == states_new);

  std::size_t compared = 0;
  for (const Who& who : {Who{"kale", "eager"}, Who{"test_stake", "close"}}) {
    const std::size_t a = units_subject(old_way, who.id);
    const std::size_t b = units_subject(new_way, who.id);
    for (std::size_t now = 0; now < states_old.size(); ++now) {
      CAPTURE(who.id);
      CAPTURE(now);
      const FlagState& fs = states_old[now];
      const WorldView va = old_way.knowledge.derive(fs);
      const WorldView vb = new_way.knowledge.derive(fs);
      CHECK(va == vb);
      // known(P), with its paths and certainties; block 5b, line for line.
      CHECK(old_way.knowledge.known(a, fs, va) == new_way.knowledge.known(b, fs, vb));
      CHECK(old_way.knowledge.ground(a, fs, va) == new_way.knowledge.ground(b, fs, vb));
      const std::vector<KnownLine> la = old_way.knowledge.known_lines(a, fs, va);
      const std::vector<KnownLine> lb = new_way.knowledge.known_lines(b, fs, vb);
      REQUIRE(la.size() == lb.size());
      for (std::size_t i = 0; i < la.size(); ++i) {
        CHECK(la[i].line == lb[i].line);
        CHECK(la[i].tied == lb[i].tied);
        CHECK(la[i].rank == lb[i].rank);
      }
      // The since-line and the cue, after a first meeting and after a meeting at every other state.
      for (std::size_t prior = 0; prior <= states_old.size(); ++prior) {
        CAPTURE(prior);
        const FlagState* before = prior < states_old.size() ? &states_old[prior] : nullptr;
        const NewsRecord ra = record(old_way, a, before, who.temperament);
        const NewsRecord rb = record(new_way, b, before, who.temperament);
        CHECK(old_way.knowledge.since_items(a, fs, va, ra) == new_way.knowledge.since_items(b, fs, vb, rb));
        CHECK(old_way.knowledge.since_line(a, fs, va, ra) == new_way.knowledge.since_line(b, fs, vb, rb));
        CHECK(old_way.knowledge.cue(a, fs, va, ra) == new_way.knowledge.cue(b, fs, vb, rb));
        ++compared;
      }
    }
  }
  CHECK(compared == 2 * 13 * 14);

  // The comparison bites: the pilot's own line for the star, and the fixture persona's own stake, are there.
  const FlagState radahn = units_state(new_way, "after_radahn");
  const std::size_t kale = units_subject(new_way, "kale");
  bool star = false;
  for (const KnownLine& l : new_way.knowledge.known_lines(kale, radahn, new_way.knowledge.derive(radahn))) {
    if (l.known.item != "w:star_fallen") continue;
    star = true;
    CHECK(l.tied);
    CHECK(l.line == "Something came down out of the sky and shook the land. Nobody on the road can say what it means.");
    CHECK(l.segments == std::vector<std::string>{"star"});
  }
  CHECK(star);
  const FlagState godrick = units_state(new_way, "after_godrick");
  const std::size_t stake = units_subject(new_way, "test_stake");
  const std::vector<Known> known = new_way.knowledge.known(stake, godrick, new_way.knowledge.derive(godrick));
  REQUIRE(!known.empty());
  CHECK(known[0] == Known{"w:castle_fallen", Certainty::Fact, Path::Own, true});
  const std::optional<Cue> cue = new_way.knowledge.cue(stake, godrick, new_way.knowledge.derive(godrick),
                                                       record(new_way, stake, &states_new[0], "close"));
  REQUIRE(cue.has_value());
  CHECK(cue->why == CueWhy::Own);
}

TEST_CASE("K4: an own segment holds while its criteria hold, with its own line; a tie needs the NPC to hear") {
  // The fixture persona's own stake with a line of its own, and a tie to the far capital's king.
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    replace_in(files, "personas/test_stake.toml", kStakeKnows, "heard = \"The stranger has had word.\"");
    for (ContentFile& f : files) {
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      f.text += "\n[[segment]]\nid = \"castle\"\nblock = \"news\"\nwhen = [\"since('castle_news')\"]\nnews = \"w:castle_fallen\"\n"
                "by = \"own\"\nspoiler = 1\ntext = \"The castle has fallen, and the one you wait for was in it.\"\n"
                "\n[[segment]]\nid = \"king\"\nblock = \"news\"\nwhen = [\"true\"]\nnews = \"w:capital_king_fallen\"\nspoiler = 2\n"
                "text = \"They say the capital has no king.\"\n"
                "\n[[segment]]\nid = \"king_heard\"\nblock = \"news\"\nwhen = [\"boss('rykard') || boss('morgott')\"]\n"
                "news = \"w:manor_lord_fallen\"\ncertainty = \"rumour\"\nspoiler = 2\n";
    }
  });
  const std::size_t stake = units_subject(w, "test_stake");
  const auto lines = [&](const FlagState& fs) { return w.knowledge.known_lines(stake, fs, w.knowledge.derive(fs)); };
  const auto line_of = [&](const FlagState& fs, const std::string& item) -> std::optional<KnownLine> {
    for (const KnownLine& l : lines(fs)) {
      if (l.known.item == item) return l;
    }
    return std::nullopt;
  };
  CHECK_FALSE(line_of(units_state(w, "fresh"), "w:castle_fallen").has_value());
  const auto castle = line_of(units_state(w, "after_godrick"), "w:castle_fallen");
  REQUIRE(castle.has_value());
  CHECK(castle->known == Known{"w:castle_fallen", Certainty::Fact, Path::Own, true});
  CHECK_FALSE(castle->tied);  // its own, not a tie
  CHECK(castle->line == "The castle has fallen, and the one you wait for was in it.");
  CHECK(castle->segments == std::vector<std::string>{"castle"});
  // The castle's fall as an unverified lead: the stage is not settled, and nothing is its own.
  CHECK_FALSE(line_of(unverified(w, units_state(w, "after_godrick"), "boss.godrick"), "w:castle_fallen").has_value());

  // A tie with no certainty gives prominence and a line, never the news itself: the far king's fall reaches the
  // grassland by no path, so the persona does not know it, tie or no tie.
  CHECK_FALSE(line_of(units_state(w, "after_morgott"), "w:capital_king_fallen").has_value());
  // A tie with a certainty is a path of its own (the persona hears all): the manor lord's fall, as rumour.
  const auto manor = line_of(units_state(w, "after_rykard"), "w:manor_lord_fallen");
  REQUIRE(manor.has_value());
  CHECK(manor->known == Known{"w:manor_lord_fallen", Certainty::Rumour, Path::Tie, true});
  // At spoiler 2 its criterion is verified on its own: joined by ||, one unverified flag shuts it (O173).
  CHECK_FALSE(line_of(unverified(w, units_state(w, "ashen"), "boss.morgott"), "w:manor_lord_fallen").has_value());
  CHECK(line_of(units_state(w, "ashen"), "w:manor_lord_fallen").has_value());
}

TEST_CASE("K4: a news segment's item is checked, and one item is given one way") {
  const std::string stake = "knowledge/npcs/test_stake.toml";
  const std::string warden = "knowledge/npcs/test_tollwarden.toml";
  const auto adding = [&](const std::string& path, const std::string& segment) {
    return units_errors([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == path) f.text += "\n[[segment]]\nid = \"added\"\nblock = \"news\"\nwhen = [\"true\"]\n" + segment;
      }
    });
  };
  struct Row {
    std::string path, segment;
    const char* words;
  };
  const std::vector<Row> rows = {
      {warden, "news = \"w:castle_risen\"\n", "segment[7].news: names no world stage"},
      {warden, "news = \"q:nobody\"\ncertainty = \"rumour\"\n", "segment[7].news: names no track"},
      {warden, "news = \"q:test_tollwarden\"\ncertainty = \"rumour\"\n", "segment[7].news: never the NPC's own track (W8)"},
      {stake, "news = \"q:test_stake\"\ncertainty = \"rumour\"\n", "segment[4].news: never the NPC's own track (W8)"},
      {warden, "news = \"q:tanith\"\nfrom = \"feasting\"\ncertainty = \"rumour\"\n", "segment[7].from: names no step of its track"},
      {warden, "news = \"w:capital_ashen\"\nspoiler = 2\n", "segment[7].spoiler: at least its item's"},
      {warden, "news = \"w:star_fallen\"\nspoiler = 1\n", "segment[7].news: another news segment of this file names the same item"},
      // The fixture persona's stage already knows the castle's fall: its own segment for it is the same item twice.
      {stake, "news = \"w:castle_fallen\"\nby = \"own\"\nspoiler = 1\n",
       "segment[4].news: a stage of its persona file knows the same item: give it one way"},
  };
  for (const Row& r : rows) {
    CAPTURE(r.segment);
    const auto errors = adding(r.path, r.segment);
    CHECK_MESSAGE(any_has(errors, r.words), joined(errors));
  }
  // A track of the world files, and a step of it, are fine.
  CHECK(adding(warden, "news = \"q:tanith\"\nfrom = \"vigil\"\ncertainty = \"rumour\"\nspoiler = 2\n").empty());

  // The pilot's knowledge file gives the star as a news segment; a tie for the star in his persona file gives it twice.
  const auto errors = units_errors([](std::vector<ContentFile>& files) {
    replace_in(files, "personas/kale.toml", "[[stages]]",
               "[[awareness.tie]]\nitem = \"w:star_fallen\"\nspoiler = 1\nlexicon = []\nline = \"A star fell.\"\n\n[[stages]]");
  });
  CHECK_MESSAGE(any_has(errors, "segment[0].news: its persona file ties the same item: give it one way"), joined(errors));
}

TEST_CASE("M1: a tie to the track of a persona the player turned off is inert, with a note, written either way") {
  const std::string segment = "\n[[segment]]\nid = \"stranger\"\nblock = \"news\"\nwhen = [\"true\"]\nnews = \"q:test_stake\"\n"
                              "from = \"castle_news\"\ncertainty = \"rumour\"\nspoiler = 1\n";
  const std::string tie = "[[awareness.tie]]\nitem = \"q:test_stake\"\nfrom = \"castle_news\"\ncertainty = \"rumour\"\nspoiler = 1\n\n[[stages]]";
  const auto stake_off = [](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == "identity/personas.toml" && f.origin == ContentOrigin::Override) f.text += "enabled = false\n";
    }
  };
  const auto notes_of = [](const UnitsWorld& w) {
    std::vector<std::string> out;
    for (const Knowledge::Note& n : w.knowledge.notes()) out.push_back((n.unheld ? "unheld " : "off ") + describe(n.at));
    return out;
  };
  const auto knows_stake = [](const UnitsWorld& w, const char* state) {
    const FlagState fs = units_state(w, state);
    for (const Known& k : w.knowledge.known(units_subject(w, "kale"), fs, w.knowledge.derive(fs))) {
      if (k.item.rfind("q:test_stake", 0) == 0) return true;
    }
    return false;
  };

  SUBCASE("a news segment") {
    // On: the tie reaches the pilot once the stranger's track has moved.
    const UnitsWorld on = units_world_with([&](std::vector<ContentFile>& files) {
      replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", segment + "\n# His own line for the castle's fall");
    });
    CHECK(on.knowledge.notes().empty());
    CHECK_FALSE(knows_stake(on, "fresh"));
    CHECK(knows_stake(on, "after_godrick"));
    // Off: the content still loads, the tie is silent, and a note says so (twice: the toll-warden's own tie too).
    const UnitsWorld off = units_world_with([&](std::vector<ContentFile>& files) {
      replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", segment + "\n# His own line for the castle's fall");
      stake_off(files);
    });
    CHECK_FALSE(knows_stake(off, "after_godrick"));
    const std::vector<std::string> notes = notes_of(off);
    REQUIRE(notes.size() == 2);
    CHECK(notes[0].rfind("off knowledge/npcs/kale.toml:", 0) == 0);
    CHECK(notes[0].find(": segment[1].news: its persona is turned off: the tie is inert") != std::string::npos);
    CHECK(notes[1].rfind("off knowledge/npcs/test_tollwarden.toml:", 0) == 0);
  }

  SUBCASE("a persona file's tie, the older form") {
    const UnitsWorld on = units_world_with([&](std::vector<ContentFile>& files) { replace_in(files, "personas/kale.toml", "[[stages]]", tie); });
    CHECK(on.knowledge.notes().empty());
    CHECK(knows_stake(on, "after_godrick"));
    const UnitsWorld off = units_world_with([&](std::vector<ContentFile>& files) {
      replace_in(files, "personas/kale.toml", "[[stages]]", tie);
      stake_off(files);
    });
    CHECK_FALSE(knows_stake(off, "after_godrick"));
    const std::vector<std::string> notes = notes_of(off);
    REQUIRE(notes.size() == 2);
    CHECK(notes[0] == "off personas/kale.toml:0: awareness.tie[0].item: its persona is turned off: the tie is inert");
  }

  SUBCASE("a track no row of the index holds is still the author's error, either way") {
    std::string nobody_segment = segment, nobody_tie = tie;
    nobody_segment.replace(nobody_segment.find("q:test_stake"), 12, "q:test_nobody");
    nobody_tie.replace(nobody_tie.find("q:test_stake"), 12, "q:test_nobody");
    auto errors = units_errors([&](std::vector<ContentFile>& files) {
      replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", nobody_segment + "\n# His own line");
    });
    CHECK_MESSAGE(any_has(errors, "segment[1].news: names no track"), joined(errors));
    errors = units_errors([&](std::vector<ContentFile>& files) { replace_in(files, "personas/kale.toml", "[[stages]]", nobody_tie); });
    CHECK_MESSAGE(any_has(errors, "awareness.tie[0].item: names no track"), joined(errors));
  }

  SUBCASE("the core loads, and warns once") {
    std::vector<ContentFile> files = units_files();
    Core before;
    REQUIRE(before.load_content(files, Realm::Eval).empty());
    const std::size_t quiet = before.content_warnings().size();
    replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", segment + "\n# His own line for the castle's fall");
    stake_off(files);
    Core core;
    REQUIRE(core.load_content(files, Realm::Eval).empty());
    REQUIRE(core.content_warnings().size() == quiet + 1);
    const ContentError& w = core.content_warnings().back();
    CHECK(w.file == "knowledge/npcs/kale.toml");
    CHECK(w.problem == "segment[1].news: its persona is turned off: the tie is inert");
  }
}
