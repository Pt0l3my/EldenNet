// The job files' reader (job_file.hpp): package 50's four jobs as files, a file that breaks each rule, and every cut
// and every changed byte of them. The files are the repository's own (tools/spikepkg/jobs), compiled in (gen/job_files_text.hpp),
// so that the Windows builds read the same ones under Wine.
#include <doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <string_view>

#include "en/gal/job_file.hpp"
#include "job_files_text.hpp"

using namespace en::gal;
using namespace en::gal::job;

namespace {

constexpr ReadOptions kWord{true};

constexpr std::string_view kSmall =
    "schema = 1\n"
    "id = \"place-2\"\n"
    "what = \"the place, again\"\n"
    "[[watch]]\n"
    "object = \"menus\"\n"
    "from = 0x40\n"
    "span = 0x100\n"
    "[[step]]\n"
    "do = \"Go\"\n"
    "detail = \"When you can move, press Pause.\"\n"
    "button = \"Here\"\n"
    "expect = [\"looks\", \"changed:1\"]\n"
    "[[step]]\n"
    "wait = 15\n"
    "title = \"Stand still\"\n";

std::string with(std::string_view from, std::string_view to) {
  std::string s(kSmall);
  const std::size_t at = s.find(from);
  REQUIRE(at != std::string::npos);
  return s.replace(at, from.size(), to);
}

// The one problem of a file, as the tester's chat would show it.
std::string refusal(const std::string& text, const ReadOptions& options = {}) {
  const auto r = read_job(text, options);
  if (r) return "accepted";
  std::string all;
  for (const SchemaError& e : r.error()) all += (all.empty() ? "" : " | ") + describe(e);
  return all;
}

// What holds of every file that is accepted, whatever it says.
void check_limits(const JobFile& job, bool word) {
  REQUIRE(is_job_id(job.id));
  REQUIRE(job.steps.size() <= kMaxSteps);
  REQUIRE(job.marks() >= 1);
  REQUIRE(job.marks() <= kMaxMarks);
  REQUIRE(job.watches.size() <= kMaxWatches);
  REQUIRE((word || !job.needs_word()));
  std::uint64_t look = 0;
  for (const Watch& w : job.watches) {
    REQUIRE(w.span >= kLeastSpan);
    REQUIRE(std::uint64_t{w.from} + w.span <= rule_of(w.object).extent);
    look += std::uint64_t{w.span} * rule_of(w.object).copies;
  }
  REQUIRE(look <= kMaxLookBytes);
  for (const Object o : job.small_numbers) REQUIRE(rule_of(o).small_span != 0);
  const auto plain = [](const std::string& s, std::size_t max) {
    return s.size() <= max && std::all_of(s.begin(), s.end(), [](char c) { return c >= 0x20 && c < 0x7F; });
  };
  for (const Step& s : job.steps) {
    REQUIRE(plain(s.title, kMaxTitle));
    REQUIRE(plain(s.detail, kMaxDetail));
    REQUIRE(plain(s.button, kMaxButton));
    REQUIRE(!s.title.empty());
    REQUIRE(s.wait == (s.seconds != 0));
    REQUIRE(s.seconds <= kMaxWaitS);
    REQUIRE((s.expect.empty() || s.mark));
    for (const Ask& a : s.expect) REQUIRE((a.what != Expect::Changed || a.watch < job.watches.size()));
  }
}

}  // namespace

TEST_CASE("job file: package 50's four jobs, each with its marks, its watches and its seeks") {
  const auto tables = read_job(kP50Tables);
  REQUIRE_MESSAGE(tables, refusal(std::string(kP50Tables)));
  CHECK(tables->marks() == 4);
  CHECK(tables->tables);
  CHECK(tables->watches.empty());
  const auto place = read_job(kP50Place);
  REQUIRE_MESSAGE(place, refusal(std::string(kP50Place)));
  CHECK(place->marks() == 11);
  CHECK(place->small_numbers == std::vector<Object>{Object::Menus, Object::Hud, Object::Loading});
  CHECK(place->watches.size() == 5);
  CHECK_FALSE(place->end_title.empty());
  const auto great = read_job(kP50Great);
  REQUIRE_MESSAGE(great, refusal(std::string(kP50Great)));
  CHECK(great->marks() == 5);
  CHECK(great->watches == std::vector<Watch>{{Object::Hud, 0, 0x10000}, {Object::Player, 0, 0x2000},
                                             {Object::Parts, 0, 0x1000}});
  CHECK(great->end_title.empty());
  const auto settings = read_job(kP50Settings, kWord);
  REQUIRE_MESSAGE(settings, refusal(std::string(kP50Settings), kWord));
  CHECK(settings->marks() == 7);
  CHECK(settings->needs_word());
  for (const auto* j : {&*tables, &*place, &*great}) {
    check_limits(*j, false);
    CHECK_FALSE(j->needs_word());
  }
  check_limits(*settings, true);
}

TEST_CASE("job file: a small one, read whole") {
  const auto r = read_job(kSmall);
  REQUIRE_MESSAGE(r, refusal(std::string(kSmall)));
  CHECK(r->id == "place-2");
  CHECK(r->what == "the place, again");
  CHECK(r->watches == std::vector<Watch>{{Object::Menus, 0x40, 0x100}});
  REQUIRE(r->steps.size() == 2);
  CHECK(r->steps[0] == Step{false, 0, true, "Go", "When you can move, press Pause.", "Here",
                            {{Expect::Looks, 0}, {Expect::Changed, 0}}});
  CHECK(r->steps[1] == Step{true, 15, false, "Stand still", "", "", {}});
  CHECK(folder_of(r->id) == "job-place-2");
}

TEST_CASE("job file: the sheet and the save data need the owner's word") {
  CHECK(refusal(std::string(kP50Settings)).find("needs the owner's word") != std::string::npos);
  for (const char* label : {"sheet", "save_data"}) {
    const std::string text = with("\"menus\"", "\"" + std::string(label) + "\"");
    CHECK(refusal(text) == "job file: line 4: watch[1].object: needs the owner's word: the start file does not carry "
                           "--allow-sheet");
    // With the word, what is left to say is that an object reached by a pointer is read from its beginning.
    CHECK(refusal(text, kWord) == "job file: line 4: watch[1].from: must be 0: this object is read from its beginning");
    std::string whole = text;
    whole.erase(whole.find("from = 0x40\n"), 12);
    CHECK(read_job(whole, kWord).has_value());
  }
}

TEST_CASE("job file: each rule has a file that breaks it, refused with its line and the rule") {
  struct Broken {
    const char *from, *to, *problem;
  };
  const Broken all[] = {
      {"schema = 1", "schema = 2", "schema: must be between 1 and 1"},
      {"schema = 1\n", "", "schema: is missing"},
      {"id = \"place-2\"", "id = \"Place\"", "id: must be 1 to 24"},
      {"id = \"place-2\"", "id = \"-place\"", "id: must be 1 to 24"},
      {"id = \"place-2\"", "id = \"../up\"", "id: must be 1 to 24"},
      {"id = \"place-2\"", "id = \"aaaaaaaaaaaaaaaaaaaaaaaaa\"", "id: must be 1 to 24"},
      {"what = \"the place, again\"\n", "", "what: is missing"},
      {"what = \"the place, again\"", "what = \" the place\"", "what: must be plain printable text"},
      {"what = \"the place, again\"", "what = \"a\\tb\"", "what: must be plain printable text"},
      {"what = \"the place, again\"", "write = 1\nwhat = \"x\"", "has an unknown key \"write\""},
      {"object = \"menus\"", "object = \"stack\"", "line 4: watch[1].object: is no object a job may name"},
      {"object = \"menus\"", "object = \"menus\"\naddress = 0x140000000", "has an unknown key \"address\""},
      {"object = \"menus\"\n", "", "line 4: watch[1].object: is missing"},
      {"span = 0x100\n", "", "line 4: watch[1].span: is missing"},
      {"span = 0x100", "span = 0x104", "must begin and end at a multiple of 8"},
      {"from = 0x40", "from = 0x44", "must begin and end at a multiple of 8"},
      {"from = 0x40", "from = -8", "line 4: watch[1].from: must be between 0"},
      {"span = 0x100", "span = 0x38", "watch[1].span: must be at least 64"},
      {"span = 0x100", "span = 0x3FC8", "goes past what may be read of this object, 16384 bytes"},
      {"from = 0x40", "from = 0xFFFFFFF8", "goes past what may be read of this object"},
      {"[[step]]\ndo", "[[watch]]\nobject = \"menus\"\nfrom = 0x138\nspan = 0x40\n[[step]]\ndo",
       "line 8: watch[2]: overlaps another watch of the same object"},
      {"do = \"Go\"\n", "", "line 8: step[1]: must have one of do and wait"},
      {"do = \"Go\"\n", "do = \"Go\"\nwait = 3\n", "line 8: step[1]: must have one of do and wait"},
      {"do = \"Go\"", "do = \"" "0123456789012345678901234567890123456789012345678901234567" "\"",
       "step[1].do: must be 1 to 56 characters"},
      {"button = \"Here\"\n", "", "line 8: step[1].button: is missing"},
      {"button = \"Here\"", "button = \"Here\"\nmark = false", "line 8: step[1]: has an unknown key \"mark\""},
      {"button = \"Here\"", "button = \"Here\"\nrun = \"x\"", "has an unknown key \"run\""},
      {"[\"looks\", \"changed:1\"]", "[\"looks\", \"dance\"]", "step[1].expect[1]: must be looks, line, bar"},
      {"[\"looks\", \"changed:1\"]", "[\"changed:2\"]", "step[1].expect: names a watch the job does not have"},
      {"[\"looks\", \"changed:1\"]", "[\"changed:0\"]", "must be looks, line, bar or changed:N"},
      {"[\"looks\", \"changed:1\"]", "[\"changed:01\"]", "must be looks, line, bar or changed:N"},
      {"[\"looks\", \"changed:1\"]", "[\"changed:\"]", "must be looks, line, bar or changed:N"},
      {"[\"looks\", \"changed:1\"]", "[\"changed:99999999\"]", "names a watch the job does not have"},
      {"[\"looks\", \"changed:1\"]", "[\"looks\", \"looks\"]", "is asked twice"},
      {"wait = 15", "wait = 601", "line 13: step[2].wait: must be between 1 and 600"},
      {"wait = 15", "wait = 0", "step[2].wait: must be between 1 and 600"},
      {"wait = 15", "wait = 15\nbutton = \"x\"", "has an unknown key \"button\""},
      {"wait = 15", "wait = 15\nexpect = [\"looks\"]", "is only for a step that ends with a mark"},
      {"title = \"Stand still\"\n", "", "step[2].title: is missing"},
      {"[[watch]]", "[seek]\nsmall = [\"player\"]\n[[watch]]", "seek.small[0]: is not an object whose small numbers"},
      {"[[watch]]", "[seek]\nsmall = [\"hud\", \"hud\"]\n[[watch]]", "seek.small[1]: is named twice"},
      {"[[watch]]", "[seek]\nsmall = [\"x\"]\n[[watch]]", "seek.small[0]: is no object a job may name"},
      {"[[watch]]", "[seek]\ntables = 1\n[[watch]]", "seek.tables: must be true or false"},
      {"[[watch]]", "[seek]\ntables = true\nnames = []\n[[watch]]", "seek.names: must be 1 to 8 numbers"},
      {"[[watch]]", "[seek]\ntables = true\nnames = [1, 2, 3, 4, 5, 6, 7, 8, 9]\n[[watch]]", "seek.names: must be 1 to 8 numbers"},
      {"[[watch]]", "[seek]\ntables = true\nnames = [7, 7]\n[[watch]]", "seek.names[1]: is named twice"},
      {"[[watch]]", "[seek]\ntables = true\nnames = [7, 4096]\n[[watch]]", "seek.names[1]: must be between 0 and 4095"},
      {"[[watch]]", "[seek]\ntables = true\nnames = [\"x\"]\n[[watch]]", "seek.names[0]: must be a"},
      {"[[watch]]", "[seek]\nnames = [7]\n[[watch]]", "seek.names: needs tables = true"},
      {"[[watch]]", "[seek]\npattern = \"48 8B\"\n[[watch]]", "has an unknown key \"pattern\""},
      {"[[watch]]", "[end]\ntitle = \"x\"\n[[watch]]", "end.detail: is missing"},
      {"[[watch]]", "[[watch\n", "job file"},
      {"the place, again", "the pl\xC3\xA5" "ce", "line 3: holds a byte that is not printable ASCII"},
      {"the place, again", std::string_view("the\x01place").data(), "line 3: holds a byte that is not printable ASCII"},
  };
  std::set<std::string> seen;
  for (const Broken& b : all) {
    const std::string why = refusal(with(b.from, b.to));
    CAPTURE(b.to);
    CHECK_MESSAGE(why.find(b.problem) != std::string::npos, why);
    CHECK(why.rfind("job file", 0) == 0);
  }
}

TEST_CASE("job file: the totals, which no single part breaks") {
  std::string many(kSmall);
  for (int i = 0; i < 15; ++i) many += "[[step]]\ndo = \"Go\"\ndetail = \"x\"\nbutton = \"y\"\n";
  CHECK(refusal(many) == "job file: step: must have 1 to 15 steps that end with a mark");
  std::string none(kSmall.substr(0, kSmall.find("[[step]]")));
  CHECK(refusal(none).find("step: is missing") != std::string::npos);
  none += "[[step]]\nwait = 5\ntitle = \"Stand still\"\n";
  CHECK(refusal(none) == "job file: step: must have 1 to 15 steps that end with a mark");
  std::string steps(kSmall);
  for (int i = 0; i < 39; ++i) steps += "[[step]]\nwait = 5\ntitle = \"Stand still\"\n";
  CHECK(refusal(steps) == "job file: step: must be 1 to 40 tables");
  // Every object at its whole extent at once is more than a look may cost.
  std::string look(kSmall.substr(0, kSmall.find("[[watch]]")));
  for (const ObjectRule& r : object_rules()) {
    look += "[[watch]]\nobject = \"" + std::string(r.label) + "\"\nspan = " + std::to_string(r.extent) + "\n";
  }
  look += "[[step]]\ndo = \"Go\"\ndetail = \"x\"\nbutton = \"y\"\n";
  CHECK(refusal(look, kWord) == "job file: watch: asks for more than 262144 bytes a look in all");
  CHECK(refusal(std::string(kMaxFileBytes + 1, '#')) == "job file: is larger than 32 KiB");
  CHECK(refusal("").find("schema: is missing") != std::string::npos);
}

TEST_CASE("job file: the table of objects: one row each, in the order of the list, names only where a word is needed") {
  const auto rules = object_rules();
  REQUIRE(rules.size() == kObjects);
  for (std::size_t i = 0; i < rules.size(); ++i) {
    CHECK(static_cast<std::size_t>(rules[i].object) == i);
    CHECK(rules[i].extent % kSpanStep == 0);
    CHECK(rules[i].small_span <= rules[i].extent);
    CHECK((!rules[i].holds_name || rules[i].needs_word));
    CHECK((!rules[i].from_start || rules[i].extent <= 0x4000));  // one root of the tape: no way further in
    CHECK(&rule_of(rules[i].object) == &rules[i]);
  }
}

TEST_CASE("job file: a folder's name comes from a good id and from nothing else") {
  for (const char* bad : {"", "-", "a-", "-a", "A", "a_b", "a/b", "a\\b", "..", "a.b", "con:", "a b"}) {
    CHECK_FALSE(is_job_id(bad));
    CHECK(folder_of(bad).empty());
  }
  CHECK(folder_of("a") == "job-a");
  CHECK(folder_of("a-1--b") == "job-a-1--b");
}

TEST_CASE("job file: every cut and every changed byte: refused or within the limits, never anything else") {
  for (const std::string_view whole : {kSmall, std::string_view(kP50Tables)}) {
    std::size_t accepted = 0;
    for (std::size_t n = 0; n <= whole.size(); ++n) {
      if (const auto r = read_job(whole.substr(0, n), kWord)) {
        check_limits(*r, true);
        ++accepted;
      } else {
        REQUIRE_FALSE(r.error().empty());
      }
    }
    CHECK(accepted >= 1);
    std::string text(whole);
    for (std::size_t i = 0; i < text.size(); ++i) {
      const char was = text[i];
      for (const char c : {'\0', '\n', '"', '0', '9', '[', ']', '{', '}', '=', '#', '-', '\\', 'a', '\x7F', '\xFF'}) {
        text[i] = c;
        if (const auto r = read_job(text)) check_limits(*r, false);
      }
      text[i] = was;
    }
  }
}
