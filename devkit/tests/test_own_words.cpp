// `devkit words`: where six words on end of our own text are the game's too, and that nothing else of either is told.
#include <doctest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "devkit_cmd.hpp"
#include "invented_game.hpp"
#include "invented_map.hpp"
#include "own_words.hpp"

using namespace en::dk;
using cmd::OwnWords;
using cmd::Stretch;
using invented::Game;
namespace fs = std::filesystem;

namespace {

std::string joined(std::string_view text) {
  std::string out;
  for (const cmd::TextWord& w : cmd::words_of(text)) out += (out.empty() ? "" : " ") + w.word;
  return out;
}
std::vector<Stretch> met(std::string_view ours, const std::vector<std::string>& theirs) {
  OwnWords own;
  own.add(ours);
  for (std::size_t i = 0; i < theirs.size(); ++i) own.compare(theirs[i], i);
  return own.stretches();
}

struct Folder {
  fs::path path = fs::temp_directory_path() / "en_dk_own_words";
  Folder() {
    fs::remove_all(path);
    fs::create_directories(path / "People" / "far.away");
    fs::create_directories(path / ".hidden");
  }
  ~Folder() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
  void put(const char* name, std::string_view text) const { std::ofstream(path / name, std::ios::binary) << text; }
};

}  // namespace

TEST_CASE("own words: what a word is") {
  CHECK(joined("It isn't HERE, is it?") == "it isnt here is it");
  CHECK(joined("isn\u2019t \u2018so\u2019") == joined("isn't 'so'"));  // whichever mark it has
  CHECK(joined("one\u2014two\u2026three\u00a0four") == "one two three four");
  CHECK(joined("\u00c9T\u00c9 \u00e9t\u00e9") == "\u00e9t\u00e9 \u00e9t\u00e9");
  CHECK(joined("said \\\"no\\\"\\nthen 12") == "said no then 12");  // as a file of ours writes marks and lines
  CHECK(joined("over \\\nthe line") == "over the line");
  CHECK(joined("") == "");
  CHECK(joined("ends with \\") == "ends with");
  CHECK(joined("cut \xc3") == std::string("cut \xc3"));
  const auto words = cmd::words_of("a b\n\n c d");
  REQUIRE(words.size() == 4);
  CHECK((words[1].line == 1 && words[1].place == 2));
  CHECK((words[2].line == 3 && words[2].place == 1));
}

TEST_CASE("own words: six on end are told, five are not") {
  const std::string ours = "text = \"I sold the marrow lanterns by the ferry\"\nnote = \"nothing here\"";
  CHECK(met(ours, {"He sold the marrow lanterns by a well"}).empty());
  const auto six = met(ours, {"They sold the Marrow Lanterns, by the\nshore of it"});
  REQUIRE(six.size() == 1);
  CHECK((six[0].file == 0 && six[0].line == 1 && six[0].place == 3 && six[0].words == 6));
  CHECK((six[0].texts == 1 && !six[0].whole));
  // As many as there are; one that lies within it is not told again, and one that reaches past it is.
  const auto more = met(ours, {"the marrow lanterns by the ferry", "I sold the marrow lanterns by the way",
                               "oh I sold the marrow lanterns by the way"});
  REQUIRE(more.size() == 2);
  CHECK((more[0].place == 2 && more[0].words == 7 && more[0].texts == 2 && !more[0].whole));
  CHECK((more[1].place == 4 && more[1].words == 6 && more[1].whole && more[1].name));
}

TEST_CASE("own words: a whole text of the game's is a name only where it reads as one") {
  const auto one = [](std::string_view text) {
    const auto s = met("he said I sold the last marrow lantern today and went", {std::string(text)});
    REQUIRE(s.size() == 1);
    CHECK((s[0].words == 7 && s[0].whole));
    return s[0].name;
  };
  CHECK(one("I sold the last marrow lantern today") == true);
  CHECK(one("(I Sold the Last Marrow Lantern Today) ") == true);
  CHECK(one("I sold the last marrow lantern today.") == false);
  CHECK(one("\"I sold the last marrow lantern today!\"") == false);
  CHECK(one("\xe2\x80\x9cI sold the last marrow lantern today\xe2\x80\xa6\xe2\x80\x9d ") == false);
  CHECK(one("I sold the last marrow lantern today\xe2\x80\x94") == false);
  CHECK(one("I sold the last\nmarrow lantern today") == false);
  CHECK(one("I sold the last marrow lantern today<br>") == false);
  // The same words as a name and as a line that somebody says: a line.
  const auto both = met("a b c d e f", {"A B C D E F", "a b c d e f.", "A B C D E F"});
  REQUIRE(both.size() == 1);
  CHECK((both[0].whole && !both[0].name && both[0].texts == 3));
  // A longer text of the game's has more of our words than the line: what is told is the longer.
  const auto longer = met("a b c d e f g", {"a b c d e f.", "A B C D E F G"});
  REQUIRE(longer.size() == 1);
  CHECK((longer[0].words == 7 && longer[0].name));
  CHECK_FALSE(cmd::reads_as_name("a b c d e f g h i j k"));
  CHECK(cmd::reads_as_name("a b c d e f g h i j"));
}

TEST_CASE("own words: a stretch never reaches from one file into the next, nor over a word that is not ours") {
  OwnWords own;
  own.add("one two three");
  own.add("");
  own.add("four five six\nseven eight nine one two three");
  own.compare("one two three four five six", 1);
  CHECK(own.stretches().empty());
  own.compare("four five six other eight nine one two three", 2);
  CHECK(own.stretches().empty());
  own.compare("so: four five six seven eight nine", 3);
  own.compare("so: four five six seven eight nine", 3);  // the same text again, out of another binder
  const auto s = own.stretches();
  REQUIRE(s.size() == 1);
  CHECK((s[0].file == 2 && s[0].line == 1 && s[0].words == 6 && s[0].texts == 1));
  CHECK(own.files() == 3);
  CHECK(own.words() == 12);
  // A file added after a comparison is compared from then on.
  own.add("so four five six seven eight nine");
  own.compare("so: four five six seven eight nine", 4);
  CHECK(own.stretches().size() == 2);
}

TEST_CASE("own words: every place of ours that has it, and the longest text that does") {
  const auto s = met("a b c d e f x a b c d e f g", {"a b c d e f", "z a b c d e f g"});
  REQUIRE(s.size() == 2);
  CHECK((s[0].place == 1 && s[0].words == 6 && s[0].whole && s[0].texts == 2));
  CHECK((s[1].place == 8 && s[1].words == 7 && !s[1].whole && s[1].texts == 2));
}

TEST_CASE("own words: the check over an invented game, whose report names our files and no word") {
  const std::u16string line = u"The Quillonberry bridge was never built by hands";
  Game g;
  invented::BinderSpec items;
  items.form = 0x2e;  // with numbers
  items.files = {{10, "a.fmg", invented::text_table({{5, {line, std::nullopt, u""}}}), false}};
  invented::BinderSpec menus = items;
  menus.files.push_back({11, "b.fmg", invented::text_table({{7, {u"Lord of the Long Marrow Fen"}}}), false});
  g.put(text_path("engus", TextBinder::Items, TextLayer::Base), invented::binder(items));
  g.put(text_path("engus", TextBinder::Menus, TextLayer::Base), invented::binder(menus));
  g.put(text_path("engus", TextBinder::Menus, TextLayer::First), invented::binder(menus));
  const GameFiles files = g.open();

  const Folder ours;
  ours.put("People/far.away/Odd-One.toml", "# a note\ntext = \"Say the Quillonberry bridge was never built so.\"\n");
  ours.put("People/lord.md", "He is Lord of the Long Marrow Fen.\n");
  ours.put("People/plain.toml", "text = \"nothing of anyone else's at all, not a thing\"\n");
  ours.put("People/picture.png", "the Quillonberry bridge was never built");
  ours.put(".hidden/a.toml", "the Quillonberry bridge was never built");
  ours.put(".b.toml", "the Quillonberry bridge was never built");
  const cmd::WordsCheck c = cmd::check_words(files, {ours.path});
  CHECK(c.complete());
  CHECK(c.ours.size() == 3);
  CHECK((c.binders == 3 && c.not_there == 3 && c.tables == 5 && c.texts == 5));
  REQUIRE(c.stretches.size() == 2);
  CHECK((c.stretches[0].line == 2 && c.stretches[0].place == 3 && c.stretches[0].words == 6));
  CHECK((c.stretches[0].texts == 2 && !c.stretches[0].whole));  // the items' and the menus', however many layers
  CHECK((c.stretches[1].line == 1 && c.stretches[1].place == 3 && c.stretches[1].words == 6));
  CHECK((c.stretches[1].texts == 1 && c.stretches[1].whole));
  const auto report = cmd::write_report(c);
  REQUIRE(report);
  const en::gal::report::Vocabulary* known[] = {&cmd::words_vocabulary()};
  CHECK(en::gal::report::lint(*report, known));
  for (const char* part : {"people", "far_away", "odd_one_toml", "lord_md"}) {
    CHECK(report->find(part) != std::string::npos);
  }
  for (const char* part : {"uillon", "bridge", "arrow", "engus", "fmg", "plain", "en_dk_own_words"}) {
    CHECK(report->find(part) == std::string::npos);
  }

  // One file alone, and a place that holds none.
  CHECK(cmd::check_words(files, {ours.path / "People" / "lord.md"}).stretches.size() == 1);
  CHECK_FALSE(cmd::check_words(files, {ours.path / "nowhere"}).complete());
}

TEST_CASE("own words: a game whose text can't be read is told") {
  Game g;
  g.put(text_path("engus", TextBinder::Items, TextLayer::Base), invented::Bytes(40));
  const GameFiles files = g.open();
  const Folder ours;
  ours.put("People/a.toml", "text = \"a\"");
  const cmd::WordsCheck c = cmd::check_words(files, {ours.path});
  CHECK_FALSE(c.complete());
  REQUIRE(c.fault);
  const auto report = cmd::write_report(c);
  REQUIRE(report);
  const en::gal::report::Vocabulary* known[] = {&cmd::words_vocabulary()};
  CHECK(en::gal::report::lint(*report, known));
}
