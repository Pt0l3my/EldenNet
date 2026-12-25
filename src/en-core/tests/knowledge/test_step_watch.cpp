// The steps' numbers borne out in play (step_watch.hpp; roadmap S14.1.a): what a first meeting says of a step's number,
// when it is said, the shipped table's rows and the loader's errors. Test data is invented but for the shipped table.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "en/core/knowledge.hpp"
#include "en/core/step_watch.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

using Reading = StepSeen::Reading;
using Numbers = std::vector<std::uint32_t>;

struct Flags {
  std::map<std::uint32_t, bool> is;  // a number in no row: not read
  ReadNumber read() const {
    return [this](std::uint32_t n) -> std::optional<bool> {
      const auto it = is.find(n);
      return it == is.end() ? std::nullopt : std::optional<bool>(it->second);
    };
  }
};

StepBodies row() {
  StepBodies r;
  r.number = 100, r.bodies = {900}, r.set = {101}, r.clear = {102}, r.other = {103, 104};
  return r;
}

// Every row at one body, stood near for the watch's two seconds.
std::vector<StepSeen> stand(StepWatch& w, const std::vector<StepBodies>& rows, std::uint32_t body, const Flags& flags,
                            Mono from, std::uint16_t journey = 1, Mono every = 250) {
  std::vector<StepSeen> out;
  for (Mono t = from; t <= from + MeetWatch::kStayMs; t += every) {
    w.stands(rows, proto::ChrHandle{7}, body, journey, t, flags.read(), out);
    w.swept(t);
  }
  return out;
}

}  // namespace

TEST_CASE("the step watch: what a meeting says of a step's number") {
  const auto of = [](std::map<std::uint32_t, bool> is) { return judge(row(), 900, Flags{std::move(is)}.read()); };
  const auto right = of({{100, true}, {101, true}, {102, false}, {103, false}, {104, false}});
  REQUIRE(right.has_value());
  CHECK(right->reading == Reading::Right);
  CHECK(right->number == 100);
  CHECK(right->body == 900);
  CHECK(right->against.empty());
  CHECK(right->unread.empty());
  // Neither its number nor another's that puts the body there: the reading of the files is wrong.
  const auto wrong = of({{100, false}, {101, true}, {102, false}, {103, false}, {104, false}});
  REQUIRE(wrong.has_value());
  CHECK(wrong->reading == Reading::Wrong);
  // Another step's number put the body there: that step's row is the one met.
  CHECK_FALSE(of({{100, false}, {101, true}, {102, false}, {103, false}, {104, true}}).has_value());
  // Set, and what stands beside it isn't as the files say.
  const auto mixed = of({{100, true}, {101, false}, {102, true}, {103, true}, {104, false}});
  REQUIRE(mixed.has_value());
  CHECK(mixed->reading == Reading::Mixed);
  CHECK(mixed->against == Numbers{103, 101, 102});
  // A number in no row of ours is told as unread, and blames nobody.
  const auto unsure = of({{100, false}, {103, false}});
  REQUIRE(unsure.has_value());
  CHECK(unsure->reading == Reading::Unsure);
  CHECK(unsure->unread == Numbers{104});
  const auto partly = of({{100, true}, {101, true}, {103, false}});
  REQUIRE(partly.has_value());
  CHECK(partly->reading == Reading::Right);
  CHECK(partly->unread == Numbers{104, 102});
  CHECK_FALSE(of({{101, true}}).has_value());  // its own number isn't read: nothing to say
}

TEST_CASE("the step watch: once near for two seconds without a gap, and once for each step, reading and journey") {
  const std::vector<StepBodies> rows = {row()};
  Flags set{{{100, true}, {101, true}, {102, false}, {103, false}, {104, false}}};
  StepWatch w;
  std::vector<StepSeen> out;
  w.stands(rows, proto::ChrHandle{7}, 900, 1, 1000, set.read(), out);
  w.swept(1000);
  w.stands(rows, proto::ChrHandle{7}, 900, 1, 2500, set.read(), out);
  w.swept(2500);
  CHECK(out.empty());
  w.swept(2600);  // gone for a snapshot: it begins again
  w.stands(rows, proto::ChrHandle{7}, 900, 1, 3100, set.read(), out);
  w.swept(3100);
  CHECK(out.empty());
  out = stand(w, rows, 900, set, 4000);
  REQUIRE(out.size() == 1);
  CHECK(out[0].what == StepSeen::What::Met);
  CHECK(out[0].reading == Reading::Right);
  CHECK(out[0].journey == 1);
  CHECK(stand(w, rows, 900, set, 9000).empty());
  CHECK(stand(w, rows, 900, set, 20000, 2).size() == 1);  // the next journey says it for itself
  set.is[100] = false;
  const auto wrong = stand(w, rows, 900, set, 30000, 2);
  REQUIRE(wrong.size() == 1);
  CHECK(wrong[0].reading == Reading::Wrong);
  CHECK(stand(w, rows, 901, set, 40000).empty());  // a body of no row
  CHECK(stand(w, rows, 0, set, 50000).empty());
  w.clear();  // another playthrough
  CHECK(stand(w, rows, 900, set, 60000, 2).size() == 1);
}

TEST_CASE("the step watch: once a step of theirs has moved, what is read of them is marked till the next load") {
  StepBodies here = row(), next;
  here.who = "a";
  next.number = 200, next.bodies = {901}, next.other = {100}, next.who = "a";
  const std::vector<StepBodies> rows = {here, next};
  Flags flags{{{100, true}, {101, true}, {102, false}, {103, false}, {104, false}, {200, false}}};
  StepWatch w;
  REQUIRE(stand(w, rows, 900, flags, 1000).size() == 1);
  // The talk moves them on, and they stand where the step before put them: it was borne out, so nothing is said of it.
  flags.is[100] = false, flags.is[200] = true;
  w.moved("a");
  CHECK(stand(w, rows, 900, flags, 5000).empty());
  // The next step's own body, met before a load: said, with the mark; and once more without it, after the load.
  const auto marked = stand(w, rows, 901, flags, 9000);
  REQUIRE(marked.size() == 1);
  CHECK(marked[0].reading == Reading::Right);
  CHECK(marked[0].moved);
  CHECK(stand(w, rows, 901, flags, 13000).empty());
  w.loading();
  const auto clean = stand(w, rows, 901, flags, 17000);
  REQUIRE(clean.size() == 1);
  CHECK(clean[0].reading == Reading::Right);
  CHECK_FALSE(clean[0].moved);
  // After a load the first body still stands there without its number: that is the finding.
  const auto wrong = stand(w, rows, 900, flags, 21000);
  REQUIRE(wrong.size() == 1);
  CHECK(wrong[0].reading == Reading::Wrong);
  CHECK_FALSE(wrong[0].moved);
  w.moved("b");  // another's step marks nothing of theirs
  CHECK(stand(w, rows, 901, flags, 25000, 2)[0].moved == false);
}

TEST_CASE("the step watch: of two steps that share a body, the one whose number is set is met") {
  StepBodies one, two;
  one.number = 100, one.bodies = {900}, one.other = {200};
  two.number = 200, two.bodies = {900}, two.other = {100};
  const std::vector<StepBodies> rows = {one, two};
  StepWatch w;
  const auto out = stand(w, rows, 900, Flags{{{100, false}, {200, true}}}, 1000);
  REQUIRE(out.size() == 1);
  CHECK(out[0].number == 200);
  CHECK(out[0].reading == Reading::Right);
  // Neither: both readings are wrong.
  CHECK(stand(w, rows, 900, Flags{{{100, false}, {200, false}}}, 9000).size() == 2);
}

TEST_CASE("the step watch: the shipped table names steps of the catalogue that have a number, each body in play") {
  const auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  const auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  REQUIRE_FALSE(k->step_bodies().empty());
  for (const StepBodies& s : k->step_bodies()) {
    CAPTURE(s.number);
    REQUIRE_FALSE(s.bodies.empty());
    for (const Numbers* list : {&s.set, &s.clear, &s.other}) {
      for (const std::uint32_t n : *list) CHECK(n != s.number);
    }
    for (const std::uint32_t n : s.set) {
      CHECK(std::find(s.clear.begin(), s.clear.end(), n) == s.clear.end());
      CHECK(std::find(s.other.begin(), s.other.end(), n) == s.other.end());
    }
    // Met as the files say, its own row is right, and another's that puts the same body there says nothing.
    const ReadNumber as_filed = [&](std::uint32_t n) -> std::optional<bool> {
      return n == s.number || std::find(s.set.begin(), s.set.end(), n) != s.set.end();
    };
    for (const std::uint32_t body : s.bodies) {
      for (const StepBodies& r : k->step_bodies()) {
        if (std::find(r.bodies.begin(), r.bodies.end(), body) == r.bodies.end()) continue;
        CAPTURE(body);
        CAPTURE(r.number);
        const auto seen = judge(r, body, as_filed);
        if (r.number != s.number) {
          CHECK_FALSE(seen.has_value());
        } else {
          REQUIRE(seen.has_value());
          CHECK(seen->reading == Reading::Right);
        }
      }
    }
  }
}

TEST_CASE("the step watch: a row that names no step, or one with no number, is refused at load") {
  std::string unnumbered;
  const auto errors = [&unnumbered](const std::string& rows) {
    std::vector<ContentFile> files = builtin_content();
    if (!unnumbered.empty()) {
      const auto catalogue =
          std::ranges::find_if(files, [](const ContentFile& f) { return f.path == "flags/catalog.toml"; });
      REQUIRE(catalogue != files.end());
      const std::size_t row = catalogue->text.find("alias = \"" + unnumbered + "\"\nid = ");
      REQUIRE(row != std::string::npos);
      const std::size_t id = catalogue->text.find("id = ", row);
      catalogue->text.replace(id, catalogue->text.find('\n', id) - id, "id = 0");
    }
    std::erase_if(files, [](const ContentFile& f) { return f.path == kBodiesPath; });
    files.push_back({std::string(kBodiesPath), "schema = 1\n" + rows, ContentOrigin::Shipped});
    const auto pack = load_content(files);
    REQUIRE(pack.has_value());
    const auto k = Knowledge::build(*pack);
    std::string all;
    if (!k) {
      for (const auto& e : k.error()) all += describe(e) + "\n";
    }
    return all;
  };
  CHECK(errors("[[step]]\nalias = \"blaidd.sworn\"\nbodies = [900]\n").empty());
  CHECK(errors("[[step]]\nalias = \"blaidd.no_such\"\nbodies = [900]\n").find("names no step of the catalogue") !=
        std::string::npos);
  const std::string once = "[[step]]\nalias = \"blaidd.sworn\"\nbodies = [900]\n";
  CHECK(errors(once + once).find("has a row already") != std::string::npos);
  CHECK(errors("[[step]]\nalias = \"blaidd.sworn\"\n").find("bodies") != std::string::npos);
  // Whichever step has its number still to come: the test takes one away, so that no research fills it in.
  unnumbered = "sellen.at_body";
  CHECK(errors("[[step]]\nalias = \"sellen.at_body\"\nbodies = [900]\n").find("has no number") != std::string::npos);
}
