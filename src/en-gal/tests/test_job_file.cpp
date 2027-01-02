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
constexpr ReadOptions kBothWords{true, true};  // for the trials' jobs (O268)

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
    look += std::uint64_t{w.span} * copies_of(w);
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

TEST_CASE("job file: package 64's jobs and 68's look for the points that move with a body, beside a tape") {
  std::uint32_t seen = 0;
  // The steps of a job that ask whether a body's points were followed.
  const auto asks = [](const JobFile& j, Expect what) {
    return std::ranges::count_if(j.steps, [&](const Step& s) {
      return std::ranges::any_of(s.expect, [&](const Ask& a) { return a.what == what; });
    });
  };
  for (const auto& [name, text] : kAllJobs) {
    const auto job = read_job(text, kBothWords);
    REQUIRE(job);
    const bool points = name == "p64-head" || name == "p64-hold", again = name == "p64-head-v2", three = name == "p73-heads", two = name == "p77-visit";
    const bool heads = name == "p68-heads" || three || two;
    CHECK(job->points == (points || again || heads));
    CHECK(job->points_from == (heads ? 0x3B0 : 0));
    CHECK(job->points_of.size() == (two ? 28 : 0));  // two people, wherever they stand by now
    CHECK(asks(*job, Expect::Player) == (again ? 7 : heads && !two ? 1 : 0));
    CHECK(asks(*job, Expect::Talker) == (again ? 3 : three ? 6 : heads ? 4 : 0));
    if (!points && !again && !heads) continue;
    ++seen;
    CHECK(job->bodies == !heads);
    CHECK_FALSE(job->needs_word());
    std::vector<Watch> watches{{Object::Near, 0, 0x1000}, {Object::NearParts, 0, 0x400, false, 13}};
    if (again) watches.push_back({Object::Parts, 0, 0x400, true});
    if (two) watches.push_back({Object::Menus, 0, 0x1000});
    CHECK(job->watches == watches);
    CHECK(job->marks() == (name == "p64-hold" ? 3 : three ? 9 : two ? 15 : heads ? 7 : 8));
    check_limits(*job, false);
  }
  CHECK(seen == 6);
  // Without a watch there is no tape, and nothing says that a step was looked at.
  std::string alone(kP50Tables);
  alone.replace(alone.find("[seek]\n"), 7, "[seek]\npoints = true\n");
  CHECK(refusal(alone).find("seek.points: needs a [[watch]]") != std::string::npos);
  // The one pointer a search may begin with, and none where the file names none.
  std::string from(std::ranges::find(kAllJobs, std::string_view("p64-head-v2"), &JobText::name)->text);
  CHECK(read_job(from, kBothWords)->points_from == 0);
  from.replace(from.find("points = true\n"), 14, "points = true\npoints_from = 0x3B0\n");
  const auto job = read_job(from, kBothWords);
  REQUIRE(job);
  CHECK(job->points_from == 0x3B0);
  CHECK(job->points_of.empty());
  // Whose points they are to be, and then never the player's.
  from.replace(from.find("points = true\n"), 14, "points = true\npoints_of = [41109010, 44900008]\n");
  CHECK(refusal(from, kBothWords).find("asks for the player's points, and seek.points_of leaves them out") != std::string::npos);
  for (std::size_t at = 0; (at = from.find(", \"points:player\"")) != std::string::npos;) from.erase(at, 17);
  const auto of = read_job(from, kBothWords);
  REQUIRE_MESSAGE(of, refusal(from, kBothWords));
  CHECK(of->points_of == std::vector<std::uint32_t>{41'109'010, 44'900'008});
}

TEST_CASE("job file: whose bodies the job's look goes after, in every set the game keeps") {
  std::string from(std::ranges::find(kAllJobs, std::string_view("p64-head-v2"), &JobText::name)->text);
  CHECK(read_job(from, kBothWords)->bodies_of.empty());
  from.replace(from.find("bodies = true\n"), 14, "bodies = true\nbodies_of = [543430010, 533181010]\n");
  const auto job = read_job(from, kBothWords);
  REQUIRE_MESSAGE(job, refusal(from, kBothWords));
  CHECK(job->bodies);
  CHECK(job->bodies_of == std::vector<std::uint32_t>{543'430'010, 533'181'010});
}

TEST_CASE("job file: package 78's job goes after three who invade, and asks who sets the byte of the board's part") {
  std::uint32_t seen = 0;
  for (const auto& [name, text] : kAllJobs) {
    const auto job = read_job(text, kBothWords);
    REQUIRE(job);
    const bool invader = name == "p78-invader";
    CHECK(job->bodies_of.size() == (invader ? 8 : 0));
    CHECK(job->part == (invader ? std::optional(std::array<std::uint32_t, 2>{0x1038, 0x38}) : std::nullopt));
    if (!invader) continue;
    ++seen;
    CHECK(job->bodies);
    CHECK_FALSE(job->turns);
    CHECK_FALSE(job->needs_word());
    CHECK_FALSE(job->writes());
    CHECK(job->marks() == 10);
    CHECK(job->watches == std::vector<Watch>{{Object::Parts, 0, 0x400, false, 13}, {Object::NearParts, 0, 0x100, false, 3},
                                             {Object::NearParts, 0, 0x400, false, 13}, {Object::NearParts, 0, 0x400, false, 16}});
    check_limits(*job, false);
  }
  CHECK(seen == 1);
}

TEST_CASE("job file: package 80's job goes from the control on top once the box stands, and reads no sheet") {
  const auto job = read_job(std::ranges::find(kAllJobs, std::string_view("p80-box"), &JobText::name)->text);  // (with no word)
  REQUIRE(job);
  CHECK(job->markers == std::vector<JobFile::Marker>{{.from = 3, .at = {1, 2, 3, 1}, .top = true}});
  CHECK_FALSE(job->needs_word());
  CHECK_FALSE(job->writes());
  CHECK(job->marks() == 10);
  CHECK(job->watches == std::vector<Watch>{{Object::Menus, 0, 0x1000}});
  // The minute for the walk comes right after the press that the box stands, and that press has the search's first stage.
  CHECK(job->steps[2].expect == std::vector<Ask>{{Expect::Field, 2}, {Expect::Marker, 1}});
  CHECK(job->steps[3].wait);
  CHECK(job->steps[3].seconds == 60);
  check_limits(*job, false);
}

TEST_CASE("job file: package 70's job looks for what turns with the view, a stage a step") {
  std::uint32_t seen = 0;
  for (const auto& [name, text] : kAllJobs) {
    const auto job = read_job(text, kBothWords);
    REQUIRE(job);
    const bool after = name == "p77-compass", steps = name == "p77-steps";
    CHECK(job->turns == (name == "p70-compass" || name == "p75-compass" || after || steps));
    CHECK((job->place[0] != 0) == (name == "p75-compass" || steps));  // these look for a place alone, at one stage
    CHECK(job->uses == (after || steps || name == "p78-invader" ? std::vector<std::uint32_t>{0x1068, 0x1070, 0x1074} : std::vector<std::uint32_t>{}));
    if (!job->turns || job->place[0] != 0) continue;
    ++seen;
    std::vector<std::uint32_t> stages;
    for (const Step& s : job->steps) {
      for (const Ask& a : s.expect) {
        if (a.what == Expect::Turned) stages.push_back(a.watch);
      }
    }
    CHECK(stages == std::vector<std::uint32_t>{1, 2, 3, 4, 5});
    CHECK_FALSE(job->needs_word());
    CHECK_FALSE(job->writes());
    CHECK(job->marks() == (after ? 12 : 10));
    check_limits(*job, false);
    if (after) continue;
    std::string no(text);
    no.replace(no.find("turns = true\n"), 13, "");
    CHECK(refusal(no).find("step[2].expect: asks for the numbers that turn, and seek.turns is not set") != std::string::npos);
    for (const char* stage : {"turned:0", "turned:6", "turned:", "turned:11"}) {
      std::string odd(text);
      odd.replace(odd.find("turned:1"), 8, stage);
      CAPTURE(stage);
      CHECK_FALSE(read_job(odd));
    }
  }
  CHECK(seen == 2);
}

TEST_CASE("job file: package 77's first job goes on from the view to the HUD's setting, each state held after its press") {
  const auto job = read_job(std::ranges::find(kAllJobs, std::string_view("p77-compass"), &JobText::name)->text, kBothWords);
  REQUIRE(job);
  CHECK(job->markers == std::vector<JobFile::Marker>{{7, {1, 2, 1, 2}}});
  std::vector<std::uint32_t> asked, before;  // the presses that ask for a stage of it, and how long the hands are off then
  std::uint32_t marks = 0;
  for (std::size_t i = 0; i < job->steps.size(); ++i) {
    const Step& s = job->steps[i];
    if (s.wait && !s.mark) continue;
    ++marks;
    for (const Ask& a : s.expect) {
      if (a.what != Expect::Marker) continue;
      asked.push_back(marks);
      if (i + 1 < job->steps.size() && job->steps[i + 1].wait) before.push_back(job->steps[i + 1].seconds);
    }
  }
  CHECK(asked == std::vector<std::uint32_t>{7, 8, 9, 10, 11});
  CHECK(before == std::vector<std::uint32_t>{20, 10, 10, 10});
}

TEST_CASE("job file: package 73's jobs look for a list's marker, each line held still after its press") {
  std::uint32_t seen = 0;
  for (const auto& [name, text] : kAllJobs) {
    const auto job = read_job(text, kBothWords);
    REQUIRE(job);
    const bool list = name == "p73-list", question = name == "p73-question";
    if (!list && !question) {
      if (name != "p77-compass" && name != "p78-buy" && name != "p78-sell" && !name.starts_with("p79-") && name != "p80-box") CHECK(job->markers.empty());
      continue;
    }
    ++seen;
    CHECK(job->markers == std::vector<JobFile::Marker>{
                              {2, list ? std::array<std::uint8_t, 4>{1, 2, 3, 1} : std::array<std::uint8_t, 4>{1, 2, 1, 2}}});
    CHECK_FALSE(job->turns);
    CHECK_FALSE(job->needs_word());
    CHECK_FALSE(job->writes());
    CHECK(job->marks() == (list ? 11 : 9));
    CHECK(job->flags.size() == (list ? 100 : 0));  // whole groups around the merchant's talk
    check_limits(*job, false);
    // The first line's hold is the search's first walk; the others' a copy. The stages are asked in their order.
    std::vector<std::uint32_t> stages, holds;
    for (std::size_t i = 0; i < job->steps.size(); ++i) {
      for (const Ask& a : job->steps[i].expect) {
        if (a.what != Expect::Marker) continue;
        stages.push_back(a.watch);
        if (a.watch <= 4) holds.push_back(job->steps[i + 1].wait && !job->steps[i + 1].mark ? job->steps[i + 1].seconds : 0);
      }
    }
    CHECK(stages == std::vector<std::uint32_t>{1, 2, 3, 4, 5});
    CHECK(holds == std::vector<std::uint32_t>{30, 10, 10, 10});
  }
  CHECK(seen == 2);
}

TEST_CASE("job file: package 78's two jobs in a shop search twice, each search with its first walk's time and its copies'") {
  for (const auto& [name, second, marks, stages] :
       {std::tuple(std::string_view("p78-buy"), 8u, 13u, std::vector<std::uint32_t>{1, 2, 3, 4, 5, 6, 7, 8, 9}),
        std::tuple(std::string_view("p78-sell"), 6u, 15u, std::vector<std::uint32_t>{1, 2, 3, 4, 6, 7, 8, 9})}) {
    const auto job = read_job(std::ranges::find(kAllJobs, name, &JobText::name)->text, kBothWords);
    REQUIRE(job);
    CHECK(job->markers == std::vector<JobFile::Marker>{{2, {1, 2, 3, 1}}, {second, {1, 2, 3, 1}}});
    CHECK_FALSE(job->turns);
    CHECK_FALSE(job->needs_word());
    CHECK_FALSE(job->writes());
    CHECK(job->marks() == marks);
    check_limits(*job, false);
    // Each stage is asked at its own press, and followed by its wait; the searches' first presses ask for their first.
    std::vector<std::uint32_t> asked, holds;
    std::uint32_t mark = 0;
    for (std::size_t i = 0; i < job->steps.size(); ++i) {
      const Step& s = job->steps[i];
      if (s.wait && !s.mark) continue;
      ++mark;
      for (const Ask& a : s.expect) {
        if (a.what != Expect::Marker) continue;
        asked.push_back(a.watch);
        if (a.watch % 5 == 0) continue;
        CHECK(mark == job->markers[a.watch / 5].from + a.watch % 5 - 1);
        holds.push_back(i + 1 < job->steps.size() && job->steps[i + 1].wait ? job->steps[i + 1].seconds : 0);
      }
    }
    CHECK(asked == stages);
    CHECK(holds == std::vector<std::uint32_t>{30, 10, 10, 10, 30, 10, 10, 10});
  }
}

TEST_CASE("job file: package 79's two jobs go from the shop's own window, one with the merchant's rows, one with the player's things") {
  for (const auto& [name, sells, marks] : {std::tuple(std::string_view("p79-goods"), false, 9u), std::tuple(std::string_view("p79-sell"), true, 12u)}) {
    CAPTURE(name);
    const auto job = read_job(std::ranges::find(kAllJobs, name, &JobText::name)->text, kBothWords);
    REQUIRE(job);
    REQUIRE(job->markers.size() == 1);
    const JobFile::Marker& m = job->markers[0];
    CHECK(m.from == (sells ? 3 : 2));
    CHECK(m.at == std::array<std::uint8_t, 4>{1, 2, 3, 1});
    CHECK(m.keys);
    CHECK(m.window);
    CHECK(m.shops == !sells);
    CHECK(m.own == sells);
    CHECK(job->needs_word() == sells);  // what is carried stands in the character's sheet
    CHECK_FALSE(job->writes());
    CHECK(job->marks() == marks);
    check_limits(*job, sells);
    std::vector<std::uint32_t> asked, holds;
    std::uint32_t mark = 0;
    for (std::size_t i = 0; i < job->steps.size(); ++i) {
      const Step& s = job->steps[i];
      if (s.wait && !s.mark) continue;
      ++mark;
      for (const Ask& a : s.expect) {
        if (a.what != Expect::Marker) continue;
        asked.push_back(a.watch);
        if (a.watch == 5) continue;
        CHECK(mark == m.from + a.watch - 1);
        holds.push_back(i + 1 < job->steps.size() && job->steps[i + 1].wait ? job->steps[i + 1].seconds : 0);
      }
    }
    CHECK(asked == std::vector<std::uint32_t>{1, 2, 3, 4, 5});
    CHECK(holds == std::vector<std::uint32_t>{30, 10, 10, 10});  // the first walk, and up to ten seconds for the lists
  }
}

TEST_CASE("job file: searches for a marker one after another: each has its own four presses, and its own five stages") {
  const auto text = [](std::string_view seek, std::string_view last) {
    std::string t = "schema = 1\nid = \"t\"\nwhat = \"a test\"\n" + std::string(seek);
    for (int i = 1; i <= 9; ++i) {
      t += "[[step]]\ndo = \"Do it\"\ndetail = \"So.\"\nbutton = \"Done\"\nexpect = [\"" + std::string(i == 9 ? last : "looks") + "\"]\n";
    }
    return t;
  };
  const std::string two = "[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\n[[seek.marker]]\nfrom = 6\nat = [1, 2, 1, 2]\n";
  const auto job = read_job(text(two, "marker:10"));
  REQUIRE_MESSAGE(job, refusal(text(two, "marker:10")));
  CHECK(job->markers == std::vector<JobFile::Marker>{{2, {1, 2, 3, 1}}, {6, {1, 2, 1, 2}}});
  CHECK(job->steps.back().expect == std::vector<Ask>{{Expect::Marker, 10}});
  const auto says = [&](std::string_view seek, std::string_view last, std::string_view why) {
    const std::string r = refusal(text(seek, last));
    CHECK_MESSAGE(r.find(why) != std::string::npos, r);
  };
  // The entries' own numbers are asked for search by search.
  const std::string keys = "[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\nkeys = true\n[[seek.marker]]\nfrom = 6\nat = [1, 2, 1, 2]\n";
  const auto own = read_job(text(keys, "marker:10"));
  REQUIRE_MESSAGE(own, refusal(text(keys, "marker:10")));
  CHECK(own->markers == std::vector<JobFile::Marker>{{2, {1, 2, 3, 1}, true}, {6, {1, 2, 1, 2}, false}});
  says("[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\nkeys = 1\n", "looks", "seek.marker[1].keys");
  // And so is where its walk begins, and the shops' rows, which need both.
  const std::string shop = "[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\nkeys = true\nwindow = true\nshops = true\n"
                           "[[seek.marker]]\nfrom = 6\nat = [1, 2, 3, 1]\nwindow = true\n";
  const auto page = read_job(text(shop, "marker:10"));
  REQUIRE_MESSAGE(page, refusal(text(shop, "marker:10")));
  CHECK(page->markers == std::vector<JobFile::Marker>{{2, {1, 2, 3, 1}, true, true, true}, {6, {1, 2, 3, 1}, false, true, false}});
  for (const char* const one : {"keys = true\nshops = true\n", "window = true\nshops = true\n"}) {
    says("[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\n" + std::string(one), "looks", "seek.marker[1].shops: needs keys and window");
  }
  // Or the player's own things in place of the shops': they stand behind the character's sheet, so it needs the word.
  const std::string mine = "[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\nkeys = true\nwindow = true\nown = true\n";
  const auto things = read_job(text(mine, "marker:5"), {.allow_sheet = true});
  REQUIRE_MESSAGE(things, refusal(text(mine, "marker:5"), {.allow_sheet = true}));
  CHECK(things->markers == std::vector<JobFile::Marker>{{2, {1, 2, 3, 1}, true, true, false, true}});
  says(mine, "looks", "seek.marker[1].own: needs the owner's word: the start file does not carry --allow-sheet");
  says(mine + "shops = true\n", "looks", "seek.marker[1].own: is not for a search with shops");
  says("[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\nkeys = true\nown = true\n", "looks", "seek.marker[1].own: needs keys and window");
  // Or it begins at the control on top, in place of the window.
  const std::string box = "[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\ntop = true\n";
  const auto above = read_job(text(box, "marker:5"));
  REQUIRE_MESSAGE(above, refusal(text(box, "marker:5")));
  CHECK(above->markers == std::vector<JobFile::Marker>{{.from = 2, .at = {1, 2, 3, 1}, .top = true}});
  says(box + "window = true\n", "looks", "seek.marker[1].top: is not for a search from the window");
  says(box + "keys = true\nown = true\n", "looks", "seek.marker[1].own: needs keys and window");
  says("[seek]\nturns = true\n[seek.marker]\nfrom = 2\nat = [1, 2, 1, 2]\ntop = true\n", "looks",
       "seek.marker.top: is not for a switch's search beside turns");
  says("[seek]\nturns = true\n[seek.marker]\nfrom = 2\nat = [1, 2, 1, 2]\nwindow = true\n", "looks",
       "seek.marker.window: is not for a switch's search beside turns");
  says("[seek]\nturns = true\n[seek.marker]\nfrom = 2\nat = [1, 2, 1, 2]\nkeys = true\n", "looks",
       "seek.marker.keys: is not for a switch's search beside turns");
  says(two, "marker:11", "asks for a marker's search that the job does not have");
  says(two, "marker:21", "must be looks, line");
  says(two, "marker:010", "must be looks, line");
  says(two, "marker:", "must be looks, line");
  says("[seek]\nturns = true\n", "turned:6", "must be looks, line");
  says("[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\n[[seek.marker]]\nfrom = 5\nat = [1, 2, 1, 2]\n", "looks",
       "seek.marker[2].from: must come after the 4 presses of the one before");
  says("[[seek.marker]]\nfrom = 2\nat = [1, 2, 3, 1]\n[[seek.marker]]\nfrom = 7\nat = [1, 2, 1, 2]\n", "looks",
       "seek.marker.from: leaves fewer than 4 presses");
  says("[[seek.marker]]\nfrom = 2\nat = [1, 2, 3]\n", "looks", "seek.marker[1].at: must be 4 lines");
  says("[seek]\nmarker = []\n", "looks", "seek.marker: must be a table, or 1 to 4 of them");
  says("[seek]\nmarker = [3]\n", "looks", "seek.marker[1]: must be a table");
  says("[seek]\nturns = true\n[[seek.marker]]\nfrom = 1\nat = [1, 2, 1, 2]\n[[seek.marker]]\nfrom = 5\nat = [1, 2, 1, 2]\n", "looks",
       "seek.marker: must be one table beside turns");
}

TEST_CASE("job file: package 65's three jobs copy those near with their parts, and prove the talk's words") {
  std::uint32_t seen = 0;
  for (const auto& [name, text] : kAllJobs) {
    const auto job = read_job(text, kBothWords);
    REQUIRE(job);
    const bool turns = name.starts_with("p65-");
    CHECK(job->talk_words == turns);
    if (!turns) continue;
    ++seen;
    CHECK_FALSE(job->needs_word());
    CHECK_FALSE(job->writes());
    CHECK(job->watches ==
          std::vector<Watch>{{Object::Near, 0, 0x1000}, {Object::NearParts, 0, 0x400, true}, {Object::TalkRecord, 0, 0x800}});
    CHECK(job->marks() == (name == "p65-miriel" ? 6 : 4));
    check_limits(*job, false);
  }
  CHECK(seen == 3);
}

TEST_CASE("job file: package 51's three jobs: which field each step waits for, and what needs the owner's word") {
  // Each step with a mark that asks for a field's change, by the field's own label: a field added to a file's list moves
  // the numbers its steps name.
  const auto waits = [](const JobFile& j) {
    std::vector<std::string> out;
    for (const Step& s : j.steps) {
      if (!s.mark) continue;
      std::string of;
      for (const Ask& a : s.expect) {
        if (a.what != Expect::Field) continue;
        REQUIRE(a.watch < j.fields.size());
        of += (of.empty() ? "" : " ") + label(j.fields[a.watch]);
      }
      out.push_back(of);
    }
    return out;
  };
  using Labels = std::vector<std::string>;
  const auto names = read_job(kP51Names);
  REQUIRE_MESSAGE(names, refusal(std::string(kP51Names)));
  CHECK(names->names == std::vector<std::uint32_t>{428, 328, 18});
  CHECK(names->ranges == std::vector<std::uint32_t>{429, 329, 19});
  CHECK(names->watches.empty());
  CHECK(waits(*names) == Labels{"menus.screen_state", "", "", "talk_record.speaker", "menus.open_kinds hud.hud_state",
                                "hud.hud_state", "menus.open_kinds", "menus.screen_state"});
  check_limits(*names, false);
  CHECK_FALSE(names->needs_word());
  const auto character = read_job(kP51Character, kWord);
  REQUIRE_MESSAGE(character, refusal(std::string(kP51Character), kWord));
  CHECK(waits(*character) == Labels{"", "", "", "", "item_id.id[1]", "", "", "", "", "", "", "",
                                    "player_data.archetype", ""});
  CHECK(character->watches == std::vector<Watch>{{Object::Sheet, 0, 0x4000}, {Object::Player, 0, 0x1000}});
  const auto great = read_job(kP51Great, kWord);
  REQUIRE_MESSAGE(great, refusal(std::string(kP51Great), kWord));
  CHECK(waits(*great) == Labels{"menus.screen_state", "reaction.recv_dmg_type", "", "", "", "",
                                "boss_bar.name_id[0] boss_bar.handle[0]"});
  CHECK(great->names == names->names);
  CHECK(great->watches == std::vector<Watch>{{Object::Parts, 0, 0x400, true, 1}, {Object::Parts, 0, 0x100, true, 17},
                                             {Object::Parts, 0, 0x200, true}, {Object::Player, 0, 0x1000, true}});
  for (const auto* j : {&*character, &*great}) {
    check_limits(*j, true);
    CHECK(j->needs_word());
  }
  CHECK_FALSE(read_job(kP51Character).has_value());
  CHECK_FALSE(read_job(kP51Great).has_value());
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

TEST_CASE("job file: the trials' steps need a word of their own, and each its kind of step (O268)") {
  constexpr ReadOptions kWrite{false, true};
  const auto job = [](std::string_view steps) {
    return std::string(kSmall).substr(0, kSmall.find("[[step]]")) +
           "[[step]]\ndo = \"Go\"\ndetail = \"x\"\nbutton = \"Here\"\nsave = \"first\"\n" + std::string(steps);
  };
  const auto press = [](std::string_view more) {
    return "[[step]]\ndo = \"Do\"\ndetail = \"x\"\nbutton = \"Done\"\n" + std::string(more);
  };
  const std::string all = job("[[step]]\nwait = 10\ntitle = \"Look\"\ntrial = \"look\"\n" + press("save = \"again\"\n") +
                              press("trial = \"row\"\nsave = \"changed\"\n") + press("save = \"back\"\n") +
                              press("trial = \"learn\"\n") + press("trial = \"text\"\n") + press("trial = \"both\"\n") +
                              press("trial = \"hush\"\n") + press("trial = \"hush_far\"\n") +
                              press("trial = \"hush_both\"\n") + press("trial = \"mute\"\n") +
                              press("trial = \"mute_short\"\n") + press("trial = \"mute_both\"\n"));
  const auto r = read_job(all, kWrite);
  CHECK_MESSAGE(r, refusal(all, kWrite));
  REQUIRE(r);
  CHECK(r->writes());
  CHECK(r->steps[1].trial == Trial::Look);
  CHECK(r->steps[3].trial == Trial::Row);
  CHECK(r->steps[3].save == SaveLook::Changed);
  CHECK(refusal(all, kWord).find("trial: needs the owner's word: the start file does not carry --allow-write") !=
        std::string::npos);
  CHECK_FALSE(read_job(kSmall)->writes());
  const auto says = [&](const std::string& text, std::string_view what) {
    const std::string said = refusal(text, kWrite);
    CAPTURE(said);
    CHECK(said.find(what) != std::string::npos);
    CHECK(said.find(" | ") == std::string::npos);  // that one problem alone
  };
  says(job("[[step]]\nwait = 11\ntitle = \"Look\"\ntrial = \"look\"\n"), "look is only for a wait of at most 10 seconds");
  says(job(press("trial = \"look\"\n")), "look is only for a wait of at most 10 seconds");
  says(job("[[step]]\nwait = 9\ntitle = \"Learn\"\ntrial = \"learn\"\n"), "is only for a step of the tester's, but for look");
  says(job("[[step]]\nwait = 31\ntitle = \"Turn\"\ntrial = \"turn\"\n"), "turn is only for a wait of at most 30 seconds");
  says(job(press("trial = \"turn_all\"\n")), "turn_all is only for a wait of at most 30 seconds");
  says(job("[[step]]\nwait = 11\ntitle = \"Off\"\ntrial = \"switch_off\"\n"),
       "switch_off is only for a wait of at most 10 seconds");
  says(job(press("trial = \"switch_hold\"\n")), "switch_hold is only for a wait of at most 10 seconds");
  for (const char* const word :
       {"text", "voice", "both", "hush", "hush_far", "hush_both", "mute", "mute_short", "mute_both"}) {
    CAPTURE(word);
    says(job(press("trial = \"" + std::string(word) + "\"\n")), "needs an earlier step that learns the talk");
  }
  says(job(press("trial = \"row\"\n")), "row and the save \"changed\" go together");
  says(job(press("save = \"changed\"\n")), "row and the save \"changed\" go together");
  says(job(press("save = \"first\"\n")), "has a first one already");
  says(job(press("trial = \"0x1234\"\n")), "must be look, row, learn, text, voice, both, hush, hush_far, hush_both, mute, mute_short, mute_both, turn, turn_all, switch_off or switch_hold");
  says(with("button = \"Here\"\n", "button = \"Here\"\nsave = \"back\"\n"), "needs an earlier step with the first one");
  says(with("button = \"Here\"\n", "button = \"Here\"\ntrial = \"learn\"\n"), "is only for a step after the first press");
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
      {"[\"looks\", \"changed:1\"]", "[\"changed:0\"]", "must be looks, line, bar, struck, fewer, changed:N or field:N"},
      {"[\"looks\", \"changed:1\"]", "[\"changed:01\"]", "must be looks, line, bar, struck, fewer, changed:N or field:N"},
      {"[\"looks\", \"changed:1\"]", "[\"changed:\"]", "must be looks, line, bar, struck, fewer, changed:N or field:N"},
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
      {"[[watch]]", "[seek]\nranges = [7]\n[[watch]]", "seek.ranges: needs tables = true"},
      {"[[watch]]", "[seek]\ntables = true\nranges = [7, 7]\n[[watch]]", "seek.ranges[1]: is named twice"},
      {"[[watch]]", "[seek]\nsheets = [18]\n[[watch]]", "seek.sheets: needs tables = true"},
      {"[[watch]]", "[seek]\ntables = true\nsheets = [1, 2, 3, 4, 5, 6, 7, 8, 9]\n[[watch]]", "seek.sheets: must be 1 to 8 numbers"},
      {"[[watch]]", "[seek]\ntables = true\n[seek.items]\ngoods = [7]\n[[watch]]", "seek.items: needs the owner's word"},
      {"[[watch]]", "[seek]\n[seek.items]\ngoods = [7]\n[[watch]]", "seek.items.goods: needs tables = true"},
      {"[[watch]]", "[seek]\ntables = true\n[seek.items]\n[[watch]]", "seek.items: must name one kind's tables"},
      {"[[watch]]", "[seek]\ntables = true\n[seek.items]\nboots = [7]\n[[watch]]", "unknown key \"boots\""},
      {"[[watch]]", "[seek]\ntables = true\n[seek.items]\ngoods = [7]\nlist = { off = 0, step = 24, len = 3073 }\n[[watch]]",
       "seek.items.list.len: must be between 1 and 3072"},
      {"[[watch]]", "[seek]\ntables = true\n[seek.items]\ngoods = [7]\nlist = { off = 2, step = 24, len = 5 }\n[[watch]]",
       "seek.items.list: off and step are multiples of 4"},
      {"[[watch]]", "[seek]\nfields = []\n[[watch]]", "seek.fields: must name one field at least"},
      {"[[watch]]", "[seek]\nfields = [\"hud.hud_state\", \"hud.hud_state\"]\n[[watch]]", "seek.fields[1]: is named twice"},
      {"[[watch]]", "[seek]\nfields = [\"hud.0x78\"]\n[[watch]]", "seek.fields[0]: is no field a job may read"},
      {"[[watch]]", "[seek]\nbodies = true\n[[watch]]", "seek.bodies: needs fields"},
      {"[[watch]]", "[seek]\nbodies_of = [543430010]\n[[watch]]", "seek.bodies_of: needs bodies"},
      {"[[watch]]", "[seek]\nfields = [\"hud.hud_state\"]\nbodies = true\nbodies_of = [1, 2, 3, 4, 5, 6, 7, 8, 9]\n[[watch]]",
       "seek.bodies_of: must be 1 to 8 npc rows"},
      {"[[watch]]", "[seek]\nfields = [\"hud.hud_state\"]\nbodies = true\nbodies_of = [7, 7]\n[[watch]]",
       "seek.bodies_of[1]: is named twice"},
      {"[[watch]]", "[seek]\npoints = 1\n[[watch]]", "seek.points"},
      {"[[watch]]", "[seek]\npoints_from = 0x3B0\n[[watch]]", "seek.points_from: needs points"},
      {"[[watch]]", "[seek]\npoints_of = [41109010]\n[[watch]]", "seek.points_of: needs points"},
      {"[[watch]]", "[seek]\npoints = true\npoints_of = []\n[[watch]]", "seek.points_of: must be 1 to 32 npc rows"},
      {"[[watch]]", "[seek]\npoints = true\npoints_of = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,"
       " 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33]\n[[watch]]",
       "seek.points_of: must be 1 to 32 npc rows"},
      {"[[watch]]", "[seek]\npoints = true\npoints_of = [5, 5]\n[[watch]]", "seek.points_of[1]: is named twice"},
      {"[[watch]]", "[seek]\npoints = true\npoints_of = [0]\n[[watch]]", "seek.points_of[0]: must be between 1 and 4294967294"},
      {"[[watch]]", "[seek]\npoints = true\npoints_from = 0x3B4\n[[watch]]", "seek.points_from: must be a multiple of 8"},
      {"[[watch]]", "[seek]\npoints = true\npoints_from = 0x1000\n[[watch]]", "seek.points_from: must be between 8 and 4088"},
      {"[[watch]]", "[seek]\ntalk_words = 1\n[[watch]]", "seek.talk_words"},
      {"[[watch]]", "[seek]\nturns = 1\n[[watch]]", "seek.turns"},
      {"[[watch]]", "[seek]\nplace = [-7, -435]\n[[watch]]", "seek.place: needs turns"},
      {"[[watch]]", "[seek]\nturns = true\nplace = [-7]\n[[watch]]", "seek.place: must be 2 numbers, in whole pixels"},
      {"[[watch]]", "[seek]\nturns = true\nplace = [0, -435]\n[[watch]]", "seek.place[0]: must not be 0"},
      {"[[watch]]", "[seek]\nturns = true\nplace = [-7, 5000]\n[[watch]]", "seek.place[1]: must be between -4096 and 4096"},
      {"[[watch]]", "[seek]\nuses = [0x1070]\n[[watch]]", "seek.uses: must be 2 to 8 places in an object"},
      {"[[watch]]", "[seek]\nuses = [0x1070, 0x70]\n[[watch]]", "seek.uses[1]: must be between 128 and 1048575"},
      {"[[watch]]", "[seek]\nuses = [0x1070, 0x1068]\n[[watch]]", "seek.uses[1]: must be past the one before"},
      {"[[watch]]", "[seek]\npart = [0x1038, 0x38]\n[[watch]]", "seek.part: needs uses"},
      {"[[watch]]", "[seek]\nuses = [0x1068, 0x1070]\npart = [0x1038]\n[[watch]]", "seek.part: must be 2 numbers"},
      {"[[watch]]", "[seek]\nuses = [0x1068, 0x1070]\npart = [0x1038, 4]\n[[watch]]", "seek.part[1]: must be between 8 and 65535"},
      {"[[watch]]", "[seek.marker]\nfrom = 1\n[[watch]]", "seek.marker.at"},
      {"[[watch]]", "[seek.marker]\nfrom = 0\nat = [1, 2, 3, 1]\n[[watch]]", "seek.marker.from: must be between 1 and 15"},
      {"[[watch]]", "[seek.marker]\nfrom = 1\nat = [1, 2, 1]\n[[watch]]", "seek.marker.at: must be 4 lines"},
      {"[[watch]]", "[seek.marker]\nfrom = 1\nat = [1, 2, 17, 1]\n[[watch]]", "seek.marker.at[2]: must be between 1 and 16"},
      {"[[watch]]", "[seek.marker]\nfrom = 1\nat = [1, 2, 2, 1]\n[[watch]]", "seek.marker.at: must name another line at each press"},
      {"[[watch]]", "[seek.marker]\nfrom = 1\nat = [1, 2, 3, 4]\n[[watch]]", "seek.marker.at: must come back to a line"},
      {"[[watch]]", "[seek.marker]\nfrom = 1\nat = [1, 2, 3, 1]\n[[watch]]", "seek.marker.from: leaves fewer than 4 presses"},
      {"[[watch]]", "[seek]\nturns = true\n[seek.marker]\nfrom = 1\nat = [1, 2, 3, 1]\n[[watch]]",
       "seek.marker.at: must be 1, 2, 1, 2 beside turns"},
      {"[[watch]]", "[seek]\nturns = true\nplace = [-7, -435]\n[seek.marker]\nfrom = 1\nat = [1, 2, 1, 2]\n[[watch]]",
       "seek.marker: is not for a job with a place"},
      {"[\"looks\", \"changed:1\"]", "[\"marker:1\"]", "step[1].expect: asks for a list's marker, and there is no [seek.marker]"},
      {"[[watch]]", "[seek]\nfields = [\"player_data.name\"]\n[[watch]]", "seek.fields[0]: is no field a job may read"},
      {"[[watch]]", "[seek]\nfields = [\"player_data.level\"]\n[[watch]]", "seek.fields[0]: needs the owner's word"},
      {"[[watch]]", "[seek]\nfields = [\"item_id.id[2]\"]\n[[watch]]", "seek.fields[0]: needs the owner's word"},
      {"[\"looks\", \"changed:1\"]", "[\"field:1\"]", "step[1].expect: names a field the job does not have"},
      {"[\"looks\", \"changed:1\"]", "[\"field:0\"]", "must be looks, line, bar, struck, fewer, changed:N or field:N"},
      {"span = 0x100", "span = 0x100\nbehind = true", "watch[1].behind: is not for this object"},
      {"span = 0x100", "span = 0x100\npart = 3", "watch[1].part: is not for this object"},
      {"object = \"menus\"\nfrom = 0x40\nspan = 0x100", "object = \"parts\"\nspan = 0x100\npart = 32",
       "watch[1].part: is no part of this object"},
      {"object = \"menus\"\nfrom = 0x40\nspan = 0x100", "object = \"near\"\nspan = 0x100\npart = 3",
       "watch[1].part: is not for this object"},
      {"object = \"menus\"\nfrom = 0x40\nspan = 0x100", "object = \"near\"\nspan = 0x2010", "goes past what may be read"},
      {"object = \"menus\"\nfrom = 0x40\nspan = 0x100", "object = \"near\"\nfrom = 0x40\nspan = 0x100",
       "watch[1].from: must be 0"},
      {"object = \"menus\"\nfrom = 0x40\nspan = 0x100", "object = \"near_parts\"\nspan = 0x100\npart = 32",
       "watch[1].part: is no part of this object"},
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

TEST_CASE("job file: the items' tables by kind and the sheet's list of goods, by the owner's word alone") {
  const std::string text = with("[[watch]]", "[seek]\ntables = true\n[seek.items]\ngoods = [419, 10]\ntalismans = [13]\n"
                                             "list = { off = 0xB14, step = 24, len = 384 }\n[[watch]]");
  const auto r = read_job(text, {true});
  REQUIRE(r.has_value());
  REQUIRE(r->items.has_value());
  CHECK(r->items->tables[0] == std::vector<std::uint32_t>{419, 10});
  CHECK(r->items->tables[1].empty());
  CHECK(r->items->tables[3] == std::vector<std::uint32_t>{13});
  CHECK(r->items->list == GoodsList{0xB14, 24, 384});
  CHECK(r->needs_word());
  // The list may lie behind a pointer of the sheet; and a step may ask whether it holds fewer of an item.
  const auto changed = [&](std::string_view from, std::string_view to) {
    std::string t = text;
    const auto i = t.find(from);
    REQUIRE(i != std::string::npos);
    return t.replace(i, from.size(), to);
  };
  const auto behind = read_job(changed("off = 0xB14, step = 24, len = 384", "at = 0x418, off = 4, step = 24, len = 2688"), {true});
  REQUIRE(behind.has_value());
  CHECK(behind->items->list == GoodsList{4, 24, 2688, 0x418});
  CHECK(refusal(changed("off = 0xB14", "at = 0x414, off = 4"), {true}).find("at is a multiple of 8") != std::string::npos);
  const auto fewer = read_job(changed("[\"looks\", \"changed:1\"]", "[\"fewer\"]"), {true});
  REQUIRE(fewer.has_value());
  CHECK(std::ranges::any_of(fewer->steps, [](const Step& s) { return s.expect == std::vector<Ask>{{Expect::Fewer, 0}}; }));
  CHECK(refusal(with("[\"looks\", \"changed:1\"]", "[\"fewer\"]")).find("[seek.items] gives none") != std::string::npos);
  // A question about a body's points, in a job that looks for none.
  CHECK(refusal(with("[\"looks\", \"changed:1\"]", "[\"points:talker\"]")).find("seek.points is not set") != std::string::npos);
}

TEST_CASE("job file: every file in the repository is one the program takes") {
  CHECK(std::size(kAllJobs) >= 17);
  for (const JobText& job : kAllJobs) {
    CAPTURE(job.name);
    const auto r = read_job(job.text, kBothWords);
    CHECK_MESSAGE(r, refusal(std::string(job.text), kBothWords));
    if (r) CHECK(r->id == job.name);
  }
}

TEST_CASE("job file: the trials' three jobs, and no other, need the word for a change; the compare comes before the talk") {
  std::vector<std::string> trials;
  for (const JobText& job : kAllJobs) {
    CAPTURE(job.name);
    const bool writes = read_job(job.text, kBothWords)->writes();
    CHECK(read_job(job.text, kWord).has_value() != writes);
    if (writes) trials.emplace_back(job.name);
  }
  std::ranges::sort(trials);
  CHECK(trials == std::vector<std::string>{"p66-look", "p66-save", "p66-talk", "p67-hush", "p67-save", "p69-mute", "p71-list",
                                           "p72-choice", "p74-turn", "p74-walk", "p75-compass"});
  const auto of = [&](std::string_view name) {
    std::vector<Trial> out;
    for (const JobText& job : kAllJobs) {
      if (job.name != name) continue;
      const auto read = read_job(job.text, kBothWords);
      REQUIRE(read);
      for (const Step& s : read->steps) {
        if (s.trial != Trial::None) out.push_back(s.trial);
      }
    }
    return out;
  };
  CHECK(of("p66-look") == std::vector{Trial::Look, Trial::Look});
  CHECK(of("p74-turn") == std::vector{Trial::Turn, Trial::TurnAll, Trial::TurnAll, Trial::TurnAll});
  CHECK(of("p74-walk") == std::vector{Trial::Turn, Trial::Turn});
  CHECK(of("p75-compass") == std::vector{Trial::SwitchOff, Trial::SwitchHold, Trial::SwitchHold});
  CHECK(of("p66-save") == std::vector{Trial::Row});
  CHECK(of("p67-save") == std::vector{Trial::Row});
  CHECK(of("p67-hush") == std::vector{Trial::Learn, Trial::Hush, Trial::HushFar, Trial::HushBoth, Trial::Learn});
  CHECK(of("p69-mute") == std::vector{Trial::Learn, Trial::Learn, Trial::Mute, Trial::MuteShort, Trial::MuteBoth,
                                     Trial::Learn});
  CHECK(of("p72-choice") == std::vector{Trial::Learn, Trial::MuteBoth});
  CHECK(of("p71-list") == std::vector{Trial::Learn, Trial::MuteBoth, Trial::MuteBoth, Trial::Learn});
  CHECK(of("p66-talk") == std::vector{Trial::Learn, Trial::Text, Trial::Voice, Trial::Both, Trial::Learn});
}

TEST_CASE("job file: event flags of its own, by ranges") {
  const auto r = read_job(with("[[watch]]", "[seek]\nflags = [[3745, 3759], [1034509400, 1034509419]]\n[[watch]]"));
  REQUIRE(r);
  REQUIRE(r->flags.size() == 35);
  CHECK(r->flags.front() == 3745);
  CHECK(r->flags[14] == 3759);
  CHECK(r->flags[15] == 1034509400);
  CHECK(r->flags.back() == 1034509419);
  CHECK_FALSE(r->needs_word());
  CHECK(read_job(kSmall)->flags.empty());
  const auto told = [](std::string_view flags) {
    return refusal(with("[[watch]]", "[seek]\nflags = " + std::string(flags) + "\n[[watch]]"));
  };
  CHECK(told("[]").find("seek.flags: must name one range at least") != std::string::npos);
  CHECK(told("[3745]").find("seek.flags[0]") != std::string::npos);
  CHECK(told("[[3759, 3745]]").find("seek.flags[0]") != std::string::npos);
  CHECK(told("[[0, 3]]").find("seek.flags[0]") != std::string::npos);
  CHECK(told("[[1, 5], [5, 6]]").find("seek.flags[1]: holds a flag that is named twice") != std::string::npos);
  CHECK(read_job(with("[[watch]]", "[seek]\nflags = [[1, 512]]\n[[watch]]")));
  CHECK(told("[[1, 513]]").find("seek.flags: must be 512 flags at most") != std::string::npos);
  CHECK(told("[[1, 502], [550, 560]]").find("seek.flags: must be 512 flags at most") != std::string::npos);
}

TEST_CASE("job file: fields read through the table, ids by range, and what stands behind a part") {
  const auto r = read_job(with(
      "[[watch]]\nobject = \"menus\"\nfrom = 0x40\nspan = 0x100\n",
      "[seek]\ntables = true\nranges = [429, 19]\nsheets = [18, 43]\nfields = [\"hud.hud_state\", \"boss_bar.name_id[2]\", \"character.dead\"]\n"
      "[[watch]]\nobject = \"parts\"\nspan = 0x200\npart = 17\nbehind = true\n"
      "[[watch]]\nobject = \"parts\"\nspan = 0x200\nbehind = true\n[[watch]]\nobject = \"player\"\nspan = 0x2000\n"
      "[[watch]]\nobject = \"parts\"\nspan = 0x100\npart = 1\n"));
  REQUIRE_MESSAGE(r, refusal(with("menus", "menus")));
  CHECK(r->ranges == std::vector<std::uint32_t>{429, 19});
  CHECK(r->sheets == std::vector<std::uint32_t>{18, 43});
  CHECK(r->names.empty());
  CHECK(r->fields == std::vector<LayoutAsk>{{roles::Fld::HudState, 0}, {roles::Fld::BarNameId, 2}, {roles::Fld::ChrDead, 0}});
  CHECK_FALSE(r->needs_word());
  REQUIRE(r->watches.size() == 4);
  CHECK(r->watches[0] == Watch{Object::Parts, 0, 0x200, true, 17});
  CHECK(r->watches[1] == Watch{Object::Parts, 0, 0x200, true, std::nullopt});
  CHECK_FALSE(r->watches[2].behind);
  // The same part twice, or every part twice, is an overlap as before.
  CHECK(refusal(with("[[watch]]\nobject = \"menus\"\nfrom = 0x40\nspan = 0x100\n",
                     "[[watch]]\nobject = \"parts\"\nspan = 0x200\npart = 17\n"
                     "[[watch]]\nobject = \"parts\"\nspan = 0x100\npart = 17\n"))
            .find("watch[2]: overlaps another watch of the same object") != std::string::npos);
  // One part of the characters nearest, with what it leads to; the player's own part of the same place is another object.
  const auto near = read_job(with("[[watch]]\nobject = \"menus\"\nfrom = 0x40\nspan = 0x100\n",
                                  "[[watch]]\nobject = \"near_parts\"\nspan = 0x40\npart = 17\nbehind = true\n"
                                  "[[watch]]\nobject = \"near_parts\"\nspan = 0x40\npart = 1\n"
                                  "[[watch]]\nobject = \"parts\"\nspan = 0x100\npart = 17\n"));
  REQUIRE(near);
  CHECK(near->watches[0] == Watch{Object::NearParts, 0, 0x40, true, 17});
  CHECK(copies_of(near->watches[0]) == kNearFollowed);
  CHECK(copies_of(near->watches[2]) == 1);
  // The characters nearest themselves, and every part of theirs, with one that is named alone beside it.
  const auto all = read_job(with("[[watch]]\nobject = \"menus\"\nfrom = 0x40\nspan = 0x100\n",
                                 "[[watch]]\nobject = \"near\"\nspan = 0x2000\nbehind = true\n"
                                 "[[watch]]\nobject = \"near_parts\"\nspan = 0x1000\nbehind = true\n"
                                 "[[watch]]\nobject = \"near_parts\"\nspan = 0x400\npart = 0\n"));
  REQUIRE(all);
  CHECK(all->watches[0] == Watch{Object::Near, 0, 0x2000, true, std::nullopt});
  CHECK(all->watches[1] == Watch{Object::NearParts, 0, 0x1000, true, std::nullopt});
  CHECK(copies_of(all->watches[0]) == kNearFollowed);
  CHECK(copies_of(all->watches[1]) == 32 * kNearFollowed);
  CHECK_FALSE(all->needs_word());
  // A step may ask whether someone near was struck.
  const auto struck = read_job(with("[\"looks\", \"changed:1\"]", "[\"struck\"]"));
  REQUIRE(struck);
  CHECK(std::ranges::any_of(struck->steps, [](const Step& s) { return s.expect == std::vector<Ask>{{Expect::Struck, 0}}; }));
  // A field of the character's sheet: with the word, and then the whole job needs it.
  const auto sheet = read_job(with("[[watch]]", "[seek]\nfields = [\"player_data.level\"]\n[[watch]]"), kWord);
  REQUIRE(sheet.has_value());
  CHECK(sheet->needs_word());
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
  CHECK(refusal(look, kWord) == "job file: watch: asks for more than 786432 bytes a look in all");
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

TEST_CASE("steps file: a list for a package without a reading, and each rule has a file that breaks it") {
  const std::string good =
      "schema = 1\nid = \"play-9\"\nwhat = \"a talk\"\n"
      "[[step]]\ntitle = \"Go\"\nwhere = \"the hall\"\ndo = \"Walk in.\"\nshould = \"He turns.\"\nminutes = 2\n"
      "[[step]]\ntitle = \"Stand\"\nwait = 20\n";
  const auto r = read_steps(good);
  REQUIRE(r);
  CHECK(r->id == "play-9");
  REQUIRE(r->steps.size() == 2);
  CHECK(r->steps[0] == PlayStep{"Go", "the hall", "Walk in.", "He turns.", "", 2, 0});
  CHECK(r->steps[1].wait_s == 20);
  const auto refused = [&](std::string_view from, std::string_view to) {
    std::string s = good;
    const std::size_t at = s.find(from);
    REQUIRE(at != std::string::npos);
    const auto bad = read_steps(s.replace(at, from.size(), to));
    if (bad) return std::string("accepted");
    std::string all;
    for (const SchemaError& e : bad.error()) all += describe(e) + "\n";
    return all;
  };
  CHECK(refused("schema = 1", "schema = 2") != "accepted");
  CHECK(refused("play-9", "Play 9").find("a-z") != std::string::npos);
  CHECK(refused("title = \"Go\"\n", "").find("line 4") != std::string::npos);
  CHECK(refused("do = \"Walk in.\"\n", "") != "accepted");
  CHECK(refused("minutes = 2", "minutes = 0") != "accepted");
  CHECK(refused("wait = 20", "wait = 0") != "accepted");
  CHECK(refused("wait = 20", "wait = 20\nminutes = 1") != "accepted");  // a wait says its own length
  CHECK(refused("the hall", std::string(kMaxPlace + 1, 'x')).find("characters") != std::string::npos);
  CHECK(refused("minutes = 2", "object = \"menus\"") != "accepted");  // it names nothing of the game
  CHECK(refused("the hall", "the h\xC3\xA4ll").find("printable") != std::string::npos);
  CHECK_FALSE(read_steps("schema = 1\nid = \"a\"\nwhat = \"b\"\n"));  // no step
  // A job's file is not a list of steps, nor the other way round.
  CHECK_FALSE(read_steps(kSmall));
  CHECK_FALSE(read_job(good));
}
