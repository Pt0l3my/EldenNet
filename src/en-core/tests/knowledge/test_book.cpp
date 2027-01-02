// The encyclopedia (proposal 0015 §9; O234; units_read.hpp's reader, knowledge.hpp's book): the records' refusals, what
// is locked and what opens it, a journey's book with and without the lines still to come, the lint KN15, and the shipped
// records against the committed golden. Invented data but for the last.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <vector>

#include "en/core/units_lint.hpp"
#include "units_rig.hpp"

using namespace en::core;
using namespace en::core::test;
namespace proto = en::proto;

namespace {

// Five records over the invented library: one with versions and a line still to come, one shut until the castle falls,
// one shut until the fire, one of a person, one with a part to come, and a note of the book's own beside a locked one.
// Written together here, and handed over as the files are: one for each kind (with_book).
constexpr const char* kBook = R"toml(
[[record]]
id = "place.toll_bridge"
kind = "place"
title = "The toll bridge"
themes = ["trade", "travel"]
regions = ["limgrave"]
entries = ["lore.things.test_bridge.toll_bridge"]
see = ["place.gully_ford", "people.bridge_wardens"]
opens = "part"

[[record]]
id = "place.gully_ford"
kind = "place"
title = "The gully ford"
themes = ["travel"]
entries = ["lore.things.test_bridge.gully_ford"]
see = ["place.toll_bridge"]
opens = "shut"

[[record]]
id = "people.bridge_wardens"
kind = "people"
title = "Wardens of the bridge"
themes = ["trade"]
entries = ["lore.peoples.tollfolk.wardens"]
see = ["place.toll_bridge", "person.waiting_stranger"]
opens = "part"

[[record]]
id = "person.waiting_stranger"
kind = "person"
title = "The waiting stranger"
themes = ["travel"]
entries = ["lore.figures.strangers.waiting_stranger"]
see = ["people.bridge_wardens", "event.far_fire"]
opens = "part"
  [[record.note]]
  id = "as_found"
  text = "A tall figure in a grey hood, with a lantern that is never lit."
  [[record.note]]
  id = "as_left"
  text = "Only the lantern is left by the road."
  spoiler = 2
  when = ["world('capital_ashen')"]

[[record]]
id = "event.far_fire"
kind = "event"
title = "The far fire"
themes = ["danger"]
regions = ["snowfield"]
entries = ["lore.history.test_age.burning", "lore.places.snowfield.test_drift"]
see = ["person.waiting_stranger"]
opens = "part"
)toml";

void with_book(std::vector<ContentFile>& files, const std::string& text) {
  files.push_back(ContentFile{std::string(kBookThemesFile), "schema = 1\nthemes = [\"travel\", \"trade\", \"danger\"]\n",
                              ContentOrigin::Shipped});
  std::map<std::string, std::string> by_kind;
  constexpr std::string_view kRow = "[[record]]", kKind = "\nkind = \"";
  for (std::size_t at = text.find(kRow); at != std::string::npos;) {
    const std::size_t next = text.find(kRow, at + kRow.size());
    const std::string row = text.substr(at, next == std::string::npos ? next : next - at);
    const std::size_t from = row.find(kKind) + kKind.size();
    std::string& file = by_kind[row.substr(from, row.find('"', from) - from)];
    file += (file.empty() ? "schema = 1\n" : "") + row;
    at = next;
  }
  for (const auto& [kind, file] : by_kind) {
    files.push_back(ContentFile{std::string(kBookDir) + kind + ".toml", file, ContentOrigin::Shipped});
  }
}

std::string changed(std::string_view from, std::string_view to) {
  std::string text = kBook;
  const auto at = text.find(from);
  REQUIRE_MESSAGE(at != std::string::npos, std::string(from));
  return text.replace(at, from.size(), to);
}

std::vector<std::string> refusals(const std::string& text) {
  return units_errors([&](std::vector<ContentFile>& files) { with_book(files, text); });
}

UnitsWorld book_world(const std::string& text = kBook) {
  return units_world_with([&](std::vector<ContentFile>& files) { with_book(files, text); });
}

std::vector<std::string> open_at(const UnitsWorld& w, const char* state) {
  const FlagState fs = units_state(w, state);
  return w.knowledge.book_open(fs, w.knowledge.view(fs).world);
}

const proto::BookRecord* record(const proto::Book& b, std::string_view id) {
  const auto at = std::find_if(b.records.begin(), b.records.end(), [&](const auto& r) { return r.id == id; });
  return at == b.records.end() ? nullptr : &*at;
}

bool holds(const std::vector<proto::BookLine>& lines, std::string_view words) {
  return std::any_of(lines.begin(), lines.end(), [&](const auto& l) { return l.text.find(words) != std::string::npos; });
}

std::string said(const TurnAsked& a) { return "unknown: " + joined(a.unknown); }

bool has(const std::vector<std::string>& in, std::string_view id) { return std::find(in.begin(), in.end(), id) != in.end(); }

std::vector<std::string> kn15(const UnitsWorld& w, std::string_view rule = "KN15") {
  std::vector<LintState> states;
  states.push_back(LintState{"fresh", units_state(w, "fresh")});
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_units(w.knowledge, states, {})) {
    if (f.rule == rule) out.push_back(describe(f));
  }
  return out;
}

}  // namespace

TEST_CASE("The encyclopedia's records are refused by key, whatever is wrong with them") {
  CHECK(refusals(kBook).empty());
  const struct {
    const char *from, *to, *words;
  } cases[] = {
      {"id = \"place.gully_ford\"", "id = \"thing.gully_ford\"", "record[1].id: is its kind"},
      {"id = \"place.gully_ford\"", "id = \"place.Gully\"", "record[1].id: is its kind"},
      {"id = \"place.gully_ford\"", "id = \"place.toll_bridge\"", "record[1].id: is not unique"},
      {"title = \"The gully ford\"", "title = \"The TOLL bridge\"", "record[1].title: is another record's"},
      {"themes = [\"danger\"]", "themes = [\"smoke\"]", "event.toml:"},
      {"themes = [\"trade\", \"travel\"]", "themes = [\"trade\", \"trade\"]", "record[0].themes[1]: stands twice"},
      {"regions = [\"limgrave\"]", "regions = [\"nowhere\"]", "record[0].regions[0]: names no region"},
      {"\"lore.things.test_bridge.gully_ford\"", "\"lore.things.no_such\"", "record[1].entries[0]: names no entry"},
      {"\"lore.things.test_bridge.gully_ford\"", "\"lore.things.test_bridge.toll_bridge\"",
       "record[1].entries[0]: stands in a record already"},
      {"\"person.waiting_stranger\"]", "\"person.no_one\"]", "record[0].see[1]: names no other record"},
      {"see = [\"place.gully_ford\", ", "see = [\"place.toll_bridge\", ", "record[0].see[0]: names no other record"},
      {"id = \"as_left\"", "id = \"as_found\"", "record[0].note[1].id: is not unique in its record"},
      {"world('capital_ashen')", "world('no_such_stage')", "record[0].note[1].when[0]: world() names no world stage"},
      {"opens = \"shut\"", "opens = \"shut\"\n  [[record.profile]]\n  id = \"Kale\"", "record[1].profile[0].id: is one word"},
      {"opens = \"shut\"", "opens = \"shut\"\n  [[record.profile]]\n  id = \"kale\"\n  [[record.profile]]\n  id = \"kale\"",
       "record[1].profile[1].id: stands in a record already"},
      {"opens = \"shut\"", "opens = \"never\"", "record[1].opens"},
      {"kind = \"event\"", "kind = \"rumour\"", "encyclopedia/rumour.toml"},
  };
  for (const auto& c : cases) {
    const std::vector<std::string> said = refusals(changed(c.from, c.to));
    CHECK_MESSAGE(any_has(said, c.words), std::string(c.words), " not in: ", joined(said));
  }
  CHECK(any_has(refusals(changed("themes = [\"danger\"]", "themes = [\"smoke\"]")),
                "record[0].themes[0]: is none of themes.toml's"));
  // A longer account has its room, and no more.
  const auto account = [](std::size_t chars) {
    return changed("opens = \"shut\"", "opens = \"shut\"\n  [[record.note]]\n  id = \"account\"\n  text = \"" + std::string(chars, 'a') + "\"");
  };
  CHECK_FALSE(any_has(refusals(account(kBookNoteChars)), "record[1].note[0].text"));
  CHECK(any_has(refusals(account(kBookNoteChars + 1)), "record[1].note[0].text"));
  // A record in another kind's file, and records with no themes.toml to name their themes.
  const auto moved = units_errors([](std::vector<ContentFile>& files) {
    with_book(files, kBook);
    for (ContentFile& f : files) {
      if (f.path == "encyclopedia/event.toml") f.path = "encyclopedia/thing.toml";
    }
  });
  CHECK(any_has(moved, "record[0].kind: is another file's"));
  const auto bare = units_errors([](std::vector<ContentFile>& files) {
    with_book(files, kBook);
    std::erase_if(files, [](const ContentFile& f) { return f.path == kBookThemesFile; });
  });
  CHECK(any_has(bare, "encyclopedia/themes.toml"));
}

TEST_CASE("The encyclopedia: what tells of the story is locked, and only an event or a place stood in opens it") {
  const UnitsWorld w = book_world();
  std::vector<std::string> locked;
  for (const Knowledge::BookText& t : w.knowledge.book_texts()) {
    CHECK(t.opener);
    if (t.locked) locked.push_back(t.id);
  }
  // A level's criterion on the Great Runes, the region or the journey locks nothing; a part's own on an event does.
  // By file, as they are read: event, people, person, place.
  const std::vector<std::string> expected = {
      "lore.history.test_age.burning", "lore.peoples.tollfolk.wardens#oath", "person.waiting_stranger#as_left",
      "lore.things.test_bridge.toll_bridge#watch~1", "lore.things.test_bridge.toll_bridge#watch~2",
      "lore.things.test_bridge.toll_bridge#repairs~0", "lore.things.test_bridge.gully_ford"};
  CHECK(joined(locked) == joined(expected));
  CHECK(joined(open_at(w, "fresh")) == "");
  // The ford waits for the castle's fall "or two Great Runes", which are the characters' measure and not the reader's.
  FlagState runes = units_state(w, "two_runes");
  const auto fell = w.knowledge.catalogue().find("boss.godrick");
  REQUIRE(fell.has_value());
  runes.verified[*fell] = 0;
  CHECK_FALSE(has(w.knowledge.book_open(runes, w.knowledge.view(runes).world), "lore.things.test_bridge.gully_ford"));
  const std::vector<std::string> castle = open_at(w, "after_godrick");
  CHECK(has(castle, "lore.things.test_bridge.toll_bridge#watch~1"));
  CHECK(has(castle, "lore.things.test_bridge.gully_ford"));  // the Great Runes its characters need are not asked for
  CHECK_FALSE(has(castle, "lore.things.test_bridge.toll_bridge#watch~2"));
  CHECK_FALSE(has(castle, "person.waiting_stranger#as_left"));
  // Never more open early than late, and all of it at the end.
  CHECK(open_at(w, "ashen").size() == expected.size());
  // An event whose sign has not been read keeps its texts shut (Unknown opens nothing).
  FlagState unread = units_state(w, "ashen");
  std::fill(unread.verified.begin(), unread.verified.end(), std::uint8_t{0});
  const WorldView none = w.knowledge.view(unread).world;
  CHECK(joined(w.knowledge.book_open(unread, none)) == "");
}

TEST_CASE("The encyclopedia's book: absence is silent, and the whole book keeps what is to come apart") {
  const UnitsWorld w = book_world();
  const proto::Book first = w.knowledge.book({}, false);
  std::vector<std::string> ids;
  for (const proto::BookRecord& r : first.records) ids.push_back(r.id);
  // By kind, then by title; the ford and what leads to it are not there.
  CHECK(ids == std::vector<std::string>{"place.toll_bridge", "person.waiting_stranger", "people.bridge_wardens",
                                        "event.far_fire"});
  const proto::BookRecord& bridge = *record(first, "place.toll_bridge");
  CHECK(bridge.title == "The toll bridge");
  CHECK(bridge.themes == std::vector<std::string>{"trade", "travel"});
  CHECK(bridge.regions == std::vector<std::string>{"Limgrave"});
  REQUIRE(bridge.lines.size() == 2);
  CHECK(bridge.lines[1].text == "Men of the castle keep the watch on the bridge.");
  CHECK(bridge.later.empty());
  REQUIRE(bridge.see.size() == 1);
  CHECK(bridge.see[0] == proto::BookLink{"people.bridge_wardens", "Wardens of the bridge"});
  const proto::BookRecord& stranger = *record(first, "person.waiting_stranger");
  CHECK(stranger.person == "test_stake");
  CHECK(holds(stranger.lines, "a lantern that is never lit"));
  CHECK_FALSE(holds(record(first, "event.far_fire")->lines, "Smoke"));

  // The castle has fallen: the watch's newer line stands in the older one's place, and the ford is there.
  const proto::Book second = w.knowledge.book(open_at(w, "after_godrick"), false);
  const proto::BookRecord& after = *record(second, "place.toll_bridge");
  CHECK(holds(after.lines, "No one of the castle keeps"));
  CHECK_FALSE(holds(after.lines, "Men of the castle keep"));
  REQUIRE(record(second, "place.gully_ford") != nullptr);
  CHECK(after.see.size() == 2);

  // The whole book: every record, each line still to come in `later` and never among those true now.
  const proto::Book whole = w.knowledge.book({}, true);
  CHECK(whole.records.size() == 5);
  const proto::BookRecord& all = *record(whole, "place.toll_bridge");
  CHECK(all.lines == bridge.lines);
  CHECK(all.later.size() == 3);
  CHECK(holds(all.later, "Masons"));
  CHECK(record(whole, "place.gully_ford")->lines.empty());
  CHECK(record(whole, "place.gully_ford")->later.size() == 1);
  // An id the content no longer has opens nothing.
  const std::vector<std::string> gone = {"lore.things.no_longer", "place.toll_bridge"};
  CHECK(w.knowledge.book(gone, false) == first);
}

TEST_CASE("O246: the encyclopedia tells every tale told of a thing, where a character knows one") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    with_book(files, kBook);
    for (ContentFile& f : files) {
      const std::string text = "text = \"Men of the castle keep the watch on the bridge.\"\n";
      const auto at = f.text.find(text);
      if (f.path != "knowledge/lore/things/test_bridge.toml" || at == std::string::npos) continue;
      f.text.insert(at + text.size(), "    tales = [\"Some say they sleep.\", \"Some say they drink.\"]\n");
    }
  });
  const proto::Book book = w.knowledge.book({}, false);
  REQUIRE(record(book, "place.toll_bridge") != nullptr);
  CHECK(record(book, "place.toll_bridge")->lines[1].text ==
        "Men of the castle keep the watch on the bridge. Some say they sleep. Some say they drink.");
}

TEST_CASE("A record's profile: the public summary of somebody's own file stands first, and is locked as any text is") {
  const auto with = [](const std::string& more) {
    return book_world(changed("opens = \"shut\"", "opens = \"part\"\n  [[record.profile]]\n  id = \"kale\"" + more));
  };
  const UnitsWorld w = with("");
  const auto kale = std::find_if(w.pack.personas.begin(), w.pack.personas.end(), [](const Persona& p) { return p.id == "kale"; });
  REQUIRE(kale != w.pack.personas.end());
  const std::string summary = kale->summary_at(0);
  REQUIRE_FALSE(summary.empty());
  const proto::Book first = w.knowledge.book({}, false);
  const proto::BookRecord* ford = record(first, "place.gully_ford");
  REQUIRE(ford != nullptr);
  REQUIRE(ford->lines.size() == 1);
  CHECK(ford->lines[0].text == summary);
  CHECK(ford->person == "kale");
  const proto::Book later = w.knowledge.book(open_at(w, "after_godrick"), false);
  REQUIRE(record(later, "place.gully_ford")->lines.size() == 2);
  CHECK(record(later, "place.gully_ford")->lines[0].text == summary);
  // Locked, it waits for its event as the library's texts do.
  const UnitsWorld shut = with("\n  spoiler = 2\n  when = [\"world('castle_fallen')\"]");
  const proto::Book closed = shut.knowledge.book({}, false);
  CHECK(record(closed, "place.gully_ford") == nullptr);
  CHECK(has(open_at(shut, "after_godrick"), "place.gully_ford@kale"));
  // A profile the pack has not got, one a player has turned off among them: nothing to show, and the lint's to say.
  const UnitsWorld gone = book_world(changed("opens = \"shut\"", "opens = \"shut\"\n  [[record.profile]]\n  id = \"no_one\""));
  const proto::Book without = gone.knowledge.book({}, false);
  CHECK(record(without, "place.gully_ford") == nullptr);
  CHECK(any_has(kn15(gone), "record[1].profile[0].id: names no profile with a public summary"));
}

TEST_CASE("A record's person: led to by the page once their own words are open, or for the whole book") {
  const auto stranger = [](const std::string& more) {
    return book_world(changed("  [[record.note]]\n  id = \"as_found\"", more + "  [[record.note]]\n  id = \"as_found\""));
  };
  const std::string id = "person.waiting_stranger", theirs = "  [[record.profile]]\n  id = \"test_stake\"\n";
  const auto open_to = [&](const UnitsWorld& w, const char* state, bool whole) {
    const proto::Book book = w.knowledge.book(open_at(w, state), whole);
    const proto::BookRecord* r = record(book, id);
    REQUIRE(r != nullptr);
    CHECK(r->person == "test_stake");
    return r->person_open;
  };
  // Told of by the library alone: whose file it is stays unsaid.
  const UnitsWorld told = stranger("");
  CHECK_FALSE(open_to(told, "fresh", false));
  CHECK_FALSE(open_to(told, "after_godrick", false));
  CHECK(open_to(told, "fresh", true));
  // Their own words open from the start, and after an event.
  CHECK(open_to(stranger(theirs), "fresh", false));
  const UnitsWorld later = stranger(theirs + "  spoiler = 2\n  when = [\"world('castle_fallen')\"]\n");
  CHECK_FALSE(open_to(later, "fresh", false));
  CHECK(open_to(later, "fresh", true));
  CHECK(open_to(later, "after_godrick", false));
}

TEST_CASE("KN15: every entry stands in one record, the links run both ways, and nothing is locked for good") {
  const auto finds = [](const std::vector<std::string>& in, std::string_view words) {
    return std::any_of(in.begin(), in.end(), [&](const std::string& f) { return f.find(words) != std::string::npos; });
  };
  const std::vector<std::string> clean = kn15(book_world());
  // The shipped library is there too, and stands in no record of this book: that finding alone.
  CHECK(finds(clean, "stands in no record of the encyclopedia"));
  for (const std::string& f : clean) CHECK_MESSAGE(f.find("stands in no record") != std::string::npos, f);
  CHECK_FALSE(finds(clean, "test_bridge"));

  CHECK(finds(kn15(book_world(changed("opens = \"shut\"", "opens = \"part\""))), "record[1].opens: the texts say \"shut\""));
  CHECK(finds(kn15(book_world(changed("see = [\"place.toll_bridge\"]", "see = [\"event.far_fire\"]"))),
              "record[1].see[0]: does not lead back"));
  CHECK(finds(kn15(book_world(changed("\nsee = [\"place.toll_bridge\"]", ""))), "record[1].see: leads to no other record"));
  // A spoiler with nothing on its chain that a place or an event decides.
  CHECK(finds(kn15(book_world(changed("  when = [\"world('capital_ashen')\"]\n", "  when = [\"runes >= 2\"]\n"))),
              "is locked in the encyclopedia, and neither a place nor an event opens it"));
  const UnitsWorld unnamed = units_world_with([](std::vector<ContentFile>& files) {
    with_book(files, kBook);
    for (ContentFile& f : files) {
      const std::string_view name = "name = \"Limgrave\"\n";
      if (const auto at = f.text.find(name); f.path == kRegionsPath && at != std::string::npos) f.text.erase(at, name.size());
    }
  });
  CHECK(finds(kn15(unnamed), "record[0].regions: \"limgrave\" has no name in regions.toml"));
}

TEST_CASE("KN8 on a record's notes: a name only as the library's own texts give it, and an open note no name too early") {
  const auto notes = [](std::string_view open, std::string_view locked) {
    std::string book = changed("in a grey hood", "in a grey hood of " + std::string(open));
    const std::string_view left = "by the road.";
    book.replace(book.find(left), left.size(), "by the road to " + std::string(locked) + ".");
    std::vector<std::string> out;
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      with_book(files, book);
      for (ContentFile& f : files) {
        if (f.path != "knowledge/lore/things/test_bridge.toml") continue;
        const auto put = [&](std::string_view id, std::string_view name) {
          const std::size_t at = f.text.find('\n', f.text.find(id)) + 1;
          f.text.insert(at, "lexicon = [\"" + std::string(name) + "\"]\n");
        };
        put("\"lore.things.test_bridge.toll_bridge\"", "Early");
        put("\"lore.things.test_bridge.gully_ford\"", "Late");
      }
    });
    for (const std::string& f : kn15(w, "KN8")) {
      if (f.find("encyclopedia/") != std::string::npos) out.push_back(f);
    }
    return out;
  };
  CHECK(notes("Early", "Late").empty());
  const std::vector<std::string> late = notes("Late", "Early");
  REQUIRE(late.size() == 1);
  CHECK(late[0].find("record[0].note[0]") != std::string::npos);
  const std::vector<std::string> nowhere = notes("Early", "Nowhere");
  REQUIRE(nowhere.size() == 1);
  CHECK(nowhere[0].ends_with("(W6): Nowhere"));  // the word itself, for whoever wrote it
  // A record's title is a name as well, and this one has something open from the start.
  CHECK(notes("Early", "Wardens").empty());
  CHECK(notes("Wardens", "Late").empty());
}

TEST_CASE("The look-up: a record the newest line names by its title brings its own lines and its neighbours'") {
  // A title none of whose words is a search word, so that nothing but the record can find the line.
  const UnitsWorld with = book_world(changed("title = \"Wardens of the bridge\"", "title = \"The knotted tally\""));
  const UnitsWorld without = units_world();
  const auto picked = [](const UnitsWorld& w, std::string line, const char* state = "fresh") {
    const FlagState fs = units_state(w, state);
    const std::vector<std::string> player = {std::move(line)};
    TurnTalk talk;
    talk.player = player;
    std::vector<std::string> out;
    for (const KnowledgeLine& l :
         w.knowledge.knowledge_lines(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), talk)) {
      if (l.topic) out.push_back(l.id + "=" + std::to_string(l.score));
    }
    return out;
  };
  const char* const asked = "What is the knotted tally?";
  // With no record, the line comes by the question's own words alone (B57), last and with nothing beside it.
  CHECK(joined(picked(without, asked)) == joined({"lore.peoples.tollfolk.wardens#trade=0"}));
  // The named record's line as a named search word would have it, then the lines of the record it leads to.
  const std::vector<std::string> found = picked(with, asked);
  REQUIRE_MESSAGE(found.size() == 4, joined(found));
  CHECK(found[0] == "lore.peoples.tollfolk.wardens#trade=" + std::to_string(kPickNewest));
  CHECK(found[1] == "lore.things.test_bridge.toll_bridge=" + std::to_string(kPickRelated));
  CHECK(found[2] == "lore.things.test_bridge.toll_bridge#watch=" + std::to_string(kPickRelated));
  CHECK(found[3] == "lore.figures.strangers.waiting_stranger=" + std::to_string(kPickRelated));
  // Part of a title names nothing, and what the speaker does not hold open never comes.
  CHECK(picked(with, "I lost my tally.").empty());
  // B236: of the far fire it holds nothing, and its prompt says so. What stands beside it would tell what it is, though
  // the record it leads to is one the speaker knows of.
  CHECK(picked(with, "Tell me of the far fire.").empty());
  const std::vector<std::string> held = picked(with, "Tell me of the far fire.", "ashen");
  CHECK_FALSE(held.empty());
}

TEST_CASE("B236: a name that the speaker holds nothing of leads to none of its neighbours' lines") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  auto fs = k->fixture(test_file("tests/fixtures/flagstates/fresh.toml"));
  REQUIRE(fs.has_value());
  const auto subject = [&](std::string_view npc) {
    const auto who =
        std::find_if(pack->personas.begin(), pack->personas.end(), [&](const Persona& p) { return p.id == npc; });
    REQUIRE(who != pack->personas.end());
    return static_cast<std::size_t>(who - pack->personas.begin());
  };
  const auto found = [&](std::string_view npc, std::string line) {
    const std::vector<std::string> player = {std::move(line)};
    TurnTalk talk;
    talk.player = player;
    std::vector<std::string> out;
    for (const KnowledgeLine& l : k->knowledge_lines(subject(npc), *fs, k->derive(*fs), talk)) {
      if (l.topic) out.push_back(l.id);
    }
    return joined(out);
  };
  const auto unknown = [&](std::string_view npc, std::string_view line) {
    return k->turn_asked(subject(npc), *fs, k->derive(*fs), line).unknown;
  };
  // The capital's line on a king whom nobody sees would have told her who he is.
  CHECK(unknown("roderika", "Who is Morgott?") == std::vector<std::string>{"Morgott"});
  CHECK(found("roderika", "Who is Morgott?").empty());
  CHECK(found("roderika", "What is Leyndell?").find("places.leyndell.capital") != std::string::npos);
  // Whoever holds something of a name still has what stands beside it.
  CHECK(unknown("kale", "Who is Godrick?").empty());
  CHECK(found("kale", "Who is Godrick?").find("figures.golden_lineage.godrick") != std::string::npos);
}

TEST_CASE("What the newest line names: titles the speaker holds nothing of") {
  const UnitsWorld w = book_world();
  const auto asked = [&](std::string_view npc, std::string_view line, const char* state) {
    const FlagState fs = units_state(w, state);
    return said(w.knowledge.turn_asked(units_subject(w, npc), fs, w.knowledge.derive(fs), line));
  };
  using Titles = std::vector<std::string>;
  // Shut to it still: it holds no line. That more is to come is told to nobody (O241).
  CHECK(asked("test_tollwarden", "Have you seen the far fire?", "fresh") == said({Titles{"the far fire"}}));
  // Held in part: its watch has a newer line to come, and it knows of the thing.
  CHECK(asked("test_tollwarden", "Tell me of the toll bridge.", "fresh") == said({}));
  // A line on something its title is part of counts as held, so nobody is said to know nothing of what it speaks of.
  CHECK(asked("test_tollwarden", "Where is the gully ford?", "fresh") == said({}));
  CHECK(asked("test_tollwarden", "Tell me of the toll bridge and the far fire.", "ashen") == said({}));
  // Nothing named; and one asked about itself, which its own profile answers.
  CHECK(asked("test_tollwarden", "Good day to you.", "fresh") == said({}));
  CHECK(asked("test_stake", "Are you the waiting stranger?", "fresh") == said({}));
}

TEST_CASE("Nobody is said to know nothing of themselves: a record of the speaker's own is left out by its id") {
  const auto unknown = [](const UnitsWorld& w, std::string_view npc) {
    const FlagState fs = units_state(w, "fresh");
    return w.knowledge.turn_asked(units_subject(w, npc), fs, w.knowledge.derive(fs), "Are you the far fire?").unknown;
  };
  const std::vector<std::string> title = {"the far fire"};
  CHECK(unknown(book_world(), "test_tollwarden") == title);
  // The far fire's record again, as a person's and as a beast's, under the toll warden's own id and with no entry about
  // them, as most people's are.
  for (const std::string kind : {"person", "beast"}) {
    std::string text = kBook;
    const auto all = [&](std::string_view from, const std::string& to) {
      for (auto at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) text.replace(at, from.size(), to);
    };
    all("event.far_fire", kind + ".test_tollwarden");
    all("kind = \"event\"", "kind = \"" + kind + "\"");
    const UnitsWorld w = book_world(text);
    CHECK_MESSAGE(unknown(w, "test_tollwarden").empty(), kind);
    CHECK_MESSAGE(unknown(w, "test_stake") == title, kind);  // somebody else is told so still
  }
}

TEST_CASE("What a question asks of and the speaker holds something on is told apart: the two have talked of it then") {
  const UnitsWorld w = book_world();
  const FlagState fs = units_state(w, "fresh");
  const auto told = [&](std::string_view line) {
    return w.knowledge.turn_asked(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), line).told;
  };
  using Ids = std::vector<std::string>;
  CHECK(told("What is the toll bridge?") == Ids{"place.toll_bridge"});
  CHECK(told("Tell me of the toll bridge.") == Ids{"place.toll_bridge"});
  CHECK(told("I came over the toll bridge.").empty());  // named, and nothing asked
  CHECK(told("Have you seen the far fire?").empty());   // it holds nothing on it
  CHECK(told("Good day to you.").empty());
  CHECK(w.knowledge.record_title("place.toll_bridge") == "the toll bridge");
  CHECK(w.knowledge.record_title("people.bridge_wardens") == "Wardens of the bridge");
  CHECK(w.knowledge.record_title("place.nowhere").empty());
}

TEST_CASE("A thing that one of the speaker's own lines names is not among those it knows nothing of") {
  // V18 (2026-12-24): a line on something else said a word of it, and the prompt said beside it that it knew nothing.
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    with_book(files, kBook);
    constexpr std::string_view kToll = "two coins for a traveller and four for a cart.";
    const auto at = std::find_if(files.begin(), files.end(),
                                 [](const ContentFile& f) { return f.path == "knowledge/npcs/test_tollwarden.toml"; });
    REQUIRE(at != files.end());
    const std::size_t from = at->text.find(kToll);
    REQUIRE(from != std::string::npos);
    at->text.replace(from, kToll.size(), "what it was before the far fire.");
  });
  const FlagState fs = units_state(w, "fresh");
  const auto asked = [&](std::string_view line) {
    return w.knowledge.turn_asked(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), line).unknown;
  };
  CHECK(asked("Have you seen the far fire?").empty());
}

TEST_CASE("Nobody is said to know nothing of those whom their own profile names as others in their life") {
  // B131: a daughter's block 3 named her father, and block 7 said that she knew nothing of him.
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  auto fs = k->fixture(test_file("tests/fixtures/flagstates/fresh.toml"));
  REQUIRE(fs.has_value());
  const auto asked = [&](std::string_view npc, std::string_view line) {
    const auto who = std::find_if(pack->personas.begin(), pack->personas.end(), [&](const Persona& p) { return p.id == npc; });
    REQUIRE(who != pack->personas.end());
    return k->turn_asked(static_cast<std::size_t>(who - pack->personas.begin()), *fs, k->derive(*fs), line).unknown;
  };
  CHECK(asked("irina", "Who is Edgar?").empty());
  CHECK(asked("gowry", "Who is Millicent?").empty());
  CHECK(asked("blaidd", "Who is Kalé?").empty());
  CHECK(asked("fia", "Who is Edgar?") == std::vector<std::string>{"Edgar"});  // nobody she has a word on
  // B251: somebody told of by a look alone isn't named to whoever doesn't know them.
  CHECK(asked("fia", "Who is the pale girl in the gazebo?").empty());
  CHECK(asked("fia", "Who is Rya?") == std::vector<std::string>{"Rya"});
}

TEST_CASE("B262: a name that the content holds and the speaker has no word on is told as unknown") {
  // "What is Farum Azula?" No record goes by it as it is typed, so the prompt said nothing of it at all.
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  auto fs = k->fixture(test_file("tests/fixtures/flagstates/fresh.toml"));
  REQUIRE(fs.has_value());
  using Names = std::vector<std::string>;
  const auto asked = [&](std::string_view npc, std::string_view line, const std::vector<SaidBefore>& before = {}) {
    const auto who =
        std::find_if(pack->personas.begin(), pack->personas.end(), [&](const Persona& p) { return p.id == npc; });
    REQUIRE(who != pack->personas.end());
    return k->turn_asked(static_cast<std::size_t>(who - pack->personas.begin()), *fs, k->derive(*fs), line, {}, {}, {},
                         before)
        .unknown;
  };
  CHECK(asked("boc", "What is Farum Azula?") == Names{"Farum Azula"});
  CHECK(asked("boc", "what is farum azula") == Names{"Farum Azula"});
  CHECK(asked("boc", "How do I get to Farum Azula?") == Names{"Farum Azula"});
  // A line of his holds the name, or it is his own, or everybody's.
  CHECK(asked("kale", "what is nokron").empty());
  CHECK(asked("boc", "Who is Boc?").empty());
  CHECK(asked("boc", "What is the Erdtree?").empty());
  // No question, or one that somebody has told them of before it. The Tarnished's own question tells nothing.
  CHECK(asked("boc", "I have been to Farum Azula.").empty());
  CHECK(asked("boc", "What is in Farum Azula?", {{"I have been to Farum Azula.", true}}).empty());
  CHECK(asked("boc", "What is Farum Azula?", {{"Where is Farum Azula?", true}, {"Farum Azula? I don't know it."}}) ==
        Names{"Farum Azula"});
}

TEST_CASE("B266: a name of everyday words is unknown where the library finds nothing, and no look of its own") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  auto fs = k->fixture(test_file("tests/fixtures/flagstates/fresh.toml"));
  REQUIRE(fs.has_value());
  using Names = std::vector<std::string>;
  const auto who =
      std::find_if(pack->personas.begin(), pack->personas.end(), [](const Persona& p) { return p.id == "kale"; });
  REQUIRE(who != pack->personas.end());
  const std::size_t kale = static_cast<std::size_t>(who - pack->personas.begin());
  const WorldView view = k->derive(*fs);
  const auto asked = [&](const std::string& line) {
    const std::vector<std::string> player{line};
    TurnTalk talk;
    talk.player = player;
    const std::vector<KnowledgeLine> picked = k->knowledge_lines(kale, *fs, view, talk, {}, {});
    return k->turn_asked(kale, *fs, view, line, {}, {}, {}, {}, &picked).unknown;
  };
  CHECK(asked("who is the Ashen Widow") == Names{"the Ashen Widow"});
  CHECK(asked("where's the Amber Stair") == Names{"the Amber Stair"});
  CHECK(asked("where's the Singing Stone").empty());  // "stone" is a word of our looks
  CHECK(asked("who are the Two Fingers").empty());
  CHECK(asked("is the Shrieking Bat Lady dangerous").empty());  // a player's words for what somebody may know
  CHECK(asked("what's the Giant Golden Tree").empty());
}

TEST_CASE("B265: what the speaker knows nothing of stays so while the next lines go on about it") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  auto fs = k->fixture(test_file("tests/fixtures/flagstates/fresh.toml"));
  REQUIRE(fs.has_value());
  using Names = std::vector<std::string>;
  const auto who =
      std::find_if(pack->personas.begin(), pack->personas.end(), [](const Persona& p) { return p.id == "kale"; });
  REQUIRE(who != pack->personas.end());
  const auto asked = [&](std::string_view line, const std::vector<SaidBefore>& before) {
    return k->turn_asked(static_cast<std::size_t>(who - pack->personas.begin()), *fs, k->derive(*fs), line, {}, {}, {},
                         before)
        .unknown;
  };
  const Names castle{"Castle Brannick"};
  const std::vector<SaidBefore> never = {{"Where is Castle Brannick?", true}, {"I have never heard of it, friend."}};
  for (const char* line : {"Who is its lord?", "Who rules there?", "how old is it", "is he still alive",
                           "I was born there.", "Are you sure?", "not even a rumour?", "who would know then",
                           "did he ever come through here",
                           "she said she was your cousin", "Nothing at all?", "Why not?"}) {
    CAPTURE(line);
    CHECK(asked(line, never) == castle);
  }
  for (const char* line : {"What do you sell?", "is it raining again", "thanks for your time",
                           "Is there a smith near here?", "what time is it", "that's a shame. how is business",
                           "Who is Godrick?",
                           "do you like your work",
                           "I'm tired.", "where can i buy arrows", "what is that light over there",
                           "Nothing beats a good rest.", "Why not join me?", "Any idea where I can sleep?",
                           "My sister died. She was nine.", "I like that.", "What is this place?", "There we go."}) {
    CAPTURE(line);
    CHECK(asked(line, never).empty());
  }
  // "There" is what the answer named, where it named something else.
  CHECK(asked("Who rules there?", {{"Where is Castle Brannick?", true}, {"I know only Stormveil."}}).empty());
  const std::vector<SaidBefore> hobart = {{"Where is Castle Brannick?", true}, {"Never heard of it. Ask old Hobart."}};
  CHECK(asked("is he a fair man", hobart).empty());
  CHECK(asked("Are you sure?", {{"Where is Castle Brannick?", true}, {"I know only Stormveil."}}) == castle);
  // From line to line, and no further than the first that turns away.
  std::vector<SaidBefore> on = never;
  on.push_back({"Who is its lord?", true});
  on.push_back({"I cannot say who rules a place I do not know."});
  CHECK(asked("is he kind", on) == castle);
  on.push_back({"What do you sell?", true});
  on.push_back({"Arrows, and a good deal more."});
  CHECK(asked("is it far", on).empty());
}

TEST_CASE("B182: a name that nothing of the content holds is told as unknown, by the shipped lists") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  auto fs = k->fixture(test_file("tests/fixtures/flagstates/fresh.toml"));
  REQUIRE(fs.has_value());
  const auto who =
      std::find_if(pack->personas.begin(), pack->personas.end(), [](const Persona& p) { return p.id == "kale"; });
  REQUIRE(who != pack->personas.end());
  const auto at = static_cast<std::size_t>(who - pack->personas.begin());
  using Names = std::vector<std::string>;
  const auto asked = [&](std::string_view line, const std::vector<SaidBefore>& before = {}) {
    return k->turn_asked(at, *fs, k->derive(*fs), line, {}, {}, {}, before).unknown;
  };
  CHECK(asked("Where is the Gallows Mill?") == Names{"the Gallows Mill"});
  CHECK(asked("Do you know a woman called Aldith?") == Names{"Aldith"});
  CHECK(asked("who is marrowdale") == Names{"marrowdale"});
  // Told of by the Tarnished, now or in a memory that the prompt shows: no longer unknown.
  CHECK(asked("Do you know Aldith?", {{"My horse is called Aldith.", true}}).empty());
  CHECK(asked("Do you know Aldith?", {{"The Tarnished named their horse Aldith."}}).empty());
  // The Tarnished's own name, and that of somebody within hearing.
  const std::vector<std::string> by = {"Aldith of Marrowdale"};
  CHECK(k->turn_asked(at, *fs, k->derive(*fs), "Do you know Aldith?", {}, {}, by).unknown.empty());
  // As players write the names that we do hold.
  for (const std::string& line : std::vector<std::string>{
           "who is varre", "where is stormveil", "do you know marica?", "Where is the Round Table?",
           "Who is Godrick the grafted?", "where is the blaksmith", "Where is the Magic School?",
           "What is the Capital City?", "Where is the nearest tavern?"}) {
    INFO(line);
    CHECK(asked(line) == Names{});
  }
  // B183: names of the game's own that no line of ours holds. What does exist is nobody's to deny.
  for (const std::string& line : std::vector<std::string>{
           "Where is Rykard, Lord of Blasphemy?", "What is the Moonveil?", "Where is the Rampart Tower?",
           "What are Stanching Boluses?", "Do you know the Debate Parlor?",
           "What is a Fallingstar Beast?", "where is the uchigatana"}) {
    INFO(line);
    const Names got = asked(line);
    CHECK_MESSAGE(got.empty(), (got.empty() ? std::string() : got.front()));
  }
  // One of the book's records on whom he holds nothing goes by its title, however it was typed.
  CHECK(asked("Who is Melinia?") == Names{"Melina"});
  CHECK(asked("Who is Astel, Naturalborn of the Void?") == Names{"Astel"});
}

TEST_CASE("The shipped encyclopedia: its records read, and its golden is the committed one") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  constexpr std::array<const char*, 14> kStates = {"after_godrick", "after_mohg", "after_morgott", "after_radahn",
                                                   "after_rykard", "ashen", "capital_reached", "erdtree_burned",
                                                   "festival", "fresh", "lake_no_rune", "late_on",
                                                   "midway", "two_runes"};
  std::vector<LintState> states;
  for (const char* name : kStates) {
    auto fs = k->fixture(test_file(std::string("tests/fixtures/flagstates/") + name + ".toml"));
    REQUIRE_MESSAGE(fs.has_value(), name);
    states.push_back(LintState{name, std::move(*fs)});
  }
  CHECK(book_golden(*k, states) == test_file("tests/knowledge/golden/book.txt"));
  // At the start nothing locked is in the book: no line of it, no record made of such lines alone, no link to one.
  const proto::Book start = k->book({}, false);
  const proto::Book whole = k->book({}, true);
  CHECK(start.records.size() < whole.records.size());
  std::vector<std::string> later;
  for (const proto::BookRecord& r : whole.records) {
    for (const proto::BookLine& l : r.later) later.push_back(l.text);
  }
  CHECK(later.size() > 100);
  for (const proto::BookRecord& r : start.records) {
    CHECK_MESSAGE(!r.lines.empty(), r.id);
    CHECK_MESSAGE(r.later.empty(), r.id);
    for (const proto::BookLine& l : r.lines) CHECK_MESSAGE(!has(later, l.text), r.id);
    for (const proto::BookLink& l : r.see) CHECK_MESSAGE(record(start, l.id) != nullptr, (r.id + " > " + l.id));
  }
}
