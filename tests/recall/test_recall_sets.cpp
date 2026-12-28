// What a line brings back out of five hundred memories (O283), by the search model that ships and the rules a reply's
// memories are picked by. The files beside this one are its data (README.md).
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "en/core/remind.hpp"
#include "en/recall/model.hpp"

using namespace en;

namespace {

std::vector<std::vector<std::string>> rows_of(const char* file, std::size_t members) {
  std::ifstream in(std::string(EN_RECALL_SETS "/") + file, std::ios::binary);
  REQUIRE(in.good());
  std::vector<std::vector<std::string>> out;
  for (std::string line; std::getline(in, line);) {
    if (line.empty() || line.front() == '#') continue;
    std::vector<std::string> row;
    std::size_t at = 0;
    for (std::size_t bar; (bar = line.find('|', at)) != std::string::npos; at = bar + 1) {
      row.push_back(line.substr(at, bar - at));
    }
    row.push_back(line.substr(at));
    CAPTURE(line);
    REQUIRE(row.size() == members);
    out.push_back(std::move(row));
  }
  return out;
}

std::vector<std::string> split(const std::string& text, char by) {
  std::vector<std::string> out;
  std::stringstream in(text);
  for (std::string part; std::getline(in, part, by);) {
    const std::size_t from = part.find_first_not_of(' ');
    if (from != std::string::npos) out.push_back(part.substr(from));
  }
  return out;
}

// EN_BIG_SEARCH_MODEL=<the player's bigger model as its author publishes it>, 137 MB that no build fetches: it is held
// to the same numbers in place of ours.
std::string big_model() {
#if defined(_MSC_VER)  // whose library marks getenv unsafe
  char* value = nullptr;
  std::size_t size = 0;
  if (_dupenv_s(&value, &size, "EN_BIG_SEARCH_MODEL") != 0 || value == nullptr) return {};
  const std::string out(value);
  std::free(value);
  return out;
#else
  const char* value = std::getenv("EN_BIG_SEARCH_MODEL");
  return value == nullptr ? std::string() : value;
#endif
}

std::shared_ptr<const recall::Model> shipped() {
  if (const std::string big = big_model(); !big.empty()) {
    auto model = recall::Model::open_file(big);
    REQUIRE(model.has_value());
    (*model)->learn_everyday();
    return *model;
  }
  std::ifstream in(EN_SEARCH_MODEL_FILE, std::ios::binary);
  if (std::string_view(EN_SEARCH_MODEL_FILE).empty() || !in.good()) return nullptr;
  auto model = recall::Model::open(std::string(std::istreambuf_iterator<char>(in), {}));
  REQUIRE(model.has_value());
  (*model)->learn_everyday();
  return *model;
}

core::MeaningSearch search_of(const std::shared_ptr<const recall::Model>& model) {
  core::MeaningSearch m;
  m.model = model->name();
  m.least = model->least();
  m.twin = model->twin();
  m.cjk = model->cjk();
  m.line = [model](std::string_view line) { return model->embed(line, recall::Side::Asked); };
  m.bound = [model](std::span<const float> line) { return model->bound(line); };
  m.like = [](std::span<const float> line, std::string_view kept) { return recall::likeness(line, kept); };
  m.alike = [](std::string_view a, std::string_view b) { return recall::likeness(a, b); };
  return m;
}

// The trader's memories as the store hands them over, their numbers made of the words the store makes them of
// (en-store's words_of).
std::vector<core::Memory> memories(const std::vector<std::vector<std::string>>& rows, const recall::Model* model) {
  std::vector<proto::MemoryRow> out;
  for (const auto& r : rows) {
    proto::MemoryRow m;
    m.item = "k" + std::to_string(out.size() + 1);
    m.version = 1;
    const std::vector<std::string> subjects = split(r[2], ';');
    m.body =
        nlohmann::json{{"id", m.item},         {"about", "tarnished"}, {"text", r[3]},    {"weight", std::stod(r[1])},
                       {"subjects", subjects}, {"since_pt", 0},        {"updated_pt", 0}, {"basis", "said"}}
            .dump();
    if (model != nullptr) {
      std::string words = r[3];
      for (std::size_t i = 0; i < subjects.size(); ++i) words += (i == 0 ? " (" : "; ") + subjects[i];
      if (!subjects.empty()) words += ")";
      m.model = model->name();
      m.vec = recall::pack(model->embed(words, recall::Side::Kept));
    }
    out.push_back(std::move(m));
  }
  return core::memories_of(out);
}

struct Found {
  int lines = 0, right = 0, idle = 0, brought = 0;  // brought: what the idle lines brought back in all
  [[nodiscard]] double share() const { return lines == 0 ? 0 : 100.0 * right / lines; }
};
Found ask(const char* whose, std::span<const core::Memory> all, const std::vector<std::vector<std::string>>& names,
          const core::MeaningSearch* search, std::size_t most) {
  Found f;
  for (const auto& r : rows_of("lines.txt", 5)) {
    if (r[0] != whose) continue;
    core::TalkMoment at;
    at.line = r[2];
    at.before = r[3];
    const auto found = core::reminded(all, at, search, {}, most);
    if (r[1] == "idle") {
      ++f.idle;
      f.brought += static_cast<int>(found.size());
      continue;
    }
    ++f.lines;
    const std::vector<std::string> right = split(r[4], ' ');
    f.right += std::ranges::any_of(
        found, [&](const core::Reminded& x) { return std::ranges::find(right, names[x.at][0]) != right.end(); });
  }
  return f;
}

}  // namespace

TEST_CASE("recall sets: out of 510 memories the right one is among the first five nine times in ten") {
  const auto model = shipped();
  if (model == nullptr) {
    MESSAGE("no search model in this build: nothing is measured");
    return;
  }
  const auto rows = rows_of("memories.txt", 4);
  REQUIRE(rows.size() == 510);
  const std::vector<core::Memory> all = memories(rows, model.get());
  REQUIRE(all.size() == rows.size());
  const core::MeaningSearch search = search_of(model);
  for (const std::size_t many : {std::size_t{110}, std::size_t{510}}) {
    const std::span<const core::Memory> some(all.data(), many);
    int idle = 0, right = 0;
    for (const char* whose : {"own", "second"}) {
      for (const std::size_t most : {std::size_t{5}, std::size_t{8}}) {
        const Found by = ask(whose, some, rows, &search, most);
        const Found words = ask(whose, some, rows, nullptr, most);
        MESSAGE(many << " memories, " << std::string(whose) << ", first " << most << ": " << by.right << " of "
                     << by.lines << " (" << by.share() << " %), by words alone " << words.right << " (" << words.share()
                     << " %); idle " << by.idle << " lines brought " << by.brought << ", by words " << words.brought);
        CHECK(by.right > words.right);
        if (many == 510 && most == 5) CHECK(by.share() >= (std::string_view(whose) == "own" ? 80 : 86));
        idle += most == 8 ? by.brought : 0;
        right += most == 8 ? by.right : 0;
      }
    }
    // What holds the idle ones down is a line's own bound, and that shared words alone need the net's bound nearly
    // reached: without the two they brought 231 of 510 memories. A bound too high shows in the right ones.
    MESSAGE(many << " memories, first 8: right for " << right << " of 150 lines, and " << idle << " for 33 idle ones");
    CHECK(right >= (many == 110 ? 137 : 130));
    CHECK(idle <= (many == 110 ? 65 : 160));
  }
}

TEST_CASE("recall sets: a name that the search model has never met brings back what is kept of its bearer") {
  const auto model = shipped();
  if (model == nullptr) return;
  auto rows = rows_of("memories.txt", 4);
  const auto people = rows_of("names.txt", 2);
  REQUIRE(people.size() == 25);
  for (const auto& p : people) rows.push_back({p[0], "0.4", "a friend", p[1]});
  const std::vector<core::Memory> all = memories(rows, model.get());
  const core::MeaningSearch search = search_of(model);
  int found = 0, asked = 0;
  for (const auto& p : people) {
    for (const std::string_view line : {"Have you seen %?", "%?", "do you know where i can find %", "It's about %.",
                                        "You know who I mean. %!", "I'm tired. % kept me up all night."}) {
      core::TalkMoment at;
      at.line = std::string(line);
      at.line.replace(at.line.find('%'), 1, p[0]);
      const auto r = core::reminded(all, at, &search, {}, 8);
      ++asked;
      found += std::ranges::any_of(r, [&](const core::Reminded& x) { return rows[x.at][0] == p[0]; });
    }
  }
  MESSAGE("names: " << found << " of " << asked);
  CHECK(found >= 130);
}

TEST_CASE("recall sets: a memory's opposite is as near as its second telling, so nearness alone drops nothing") {
  const auto model = shipped();
  if (model == nullptr) return;
  int same = 0;
  int other = 0;
  const core::MeaningSearch search = search_of(model);
  for (const auto& r : rows_of("pairs.txt", 3)) {
    std::vector<std::string> vec;
    vec.reserve(r.size());
    for (const std::string& text : r) vec.push_back(recall::pack(model->embed(text, recall::Side::Kept)));
    same += recall::likeness(vec[0], vec[1]) >= model->twin() ? 1 : 0;
    other += recall::likeness(vec[0], vec[2]) >= model->twin() ? 1 : 0;
    // Whatever the numbers say, both halves of a pair come back where there is room.
    const std::vector<core::Memory> two = memories({{"a", "0.5", "", r[0]}, {"b", "0.5", "", r[2]}}, model.get());
    core::TalkMoment at;
    at.line = r[0];
    CAPTURE(r[0]);
    CHECK(core::reminded(two, at, &search, {}, 5).size() == 2);
  }
  MESSAGE("second tellings above the number: " << same << ", others: " << other);
  CHECK(other > 0);  // which is why
}
