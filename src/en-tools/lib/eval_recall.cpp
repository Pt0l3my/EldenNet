#include "eval_recall.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>

#include <toml.hpp>

#include "en/core/memory.hpp"
#include "en/core/remind.hpp"
#include "en/llm/request.hpp"
#include "en/proto/toml_check.hpp"
#include "en/recall/model.hpp"
#include "eval_probes.hpp"  // csv_row
#include "eval_run.hpp"
#include "eval_set_parts.hpp"

namespace en::tools {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr std::size_t kFileMax = 256 * 1024, kModelMax = 512u << 20, kLineMax = 200, kAsksMax = 64, kMemoriesMax = 2000;
constexpr std::string_view kHeading = "You remember of this:";
constexpr int kReplyWaitMs = 7000;

std::optional<std::string> whole(const fs::path& path, std::size_t most) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return std::nullopt;
  std::string body((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  if (body.size() > most) return std::nullopt;
  return body;
}

std::vector<std::string> split(std::string_view s, char by) {
  std::vector<std::string> out;
  for (std::size_t from = 0; from <= s.size();) {
    std::size_t to = s.find(by, from);
    if (to == std::string_view::npos) to = s.size();
    std::string_view part = s.substr(from, to - from);
    while (!part.empty() && (part.front() == ' ' || part.front() == '\r')) part.remove_prefix(1);
    while (!part.empty() && (part.back() == ' ' || part.back() == '\r')) part.remove_suffix(1);
    out.emplace_back(part);
    from = to + 1;
  }
  return out;
}

// A folder of the build's own, gone with it.
class WorkFolder {
 public:
  WorkFolder() {
    std::random_device rd;
    path_ = fs::temp_directory_path() / ("en-recalled-" + std::to_string(rd()) + "-" + std::to_string(rd()));
    fs::create_directories(path_);
  }
  ~WorkFolder() {
    std::error_code ec;
    fs::remove_all(path_, ec);
  }
  WorkFolder(const WorkFolder&) = delete;
  WorkFolder& operator=(const WorkFolder&) = delete;
  [[nodiscard]] const fs::path& path() const { return path_; }

 private:
  fs::path path_;
};

EvalStep step(EvalStep::Kind kind) {
  EvalStep s;
  s.kind = kind;
  return s;
}

// The line as the first of a new talk, once the store is open.
std::vector<EvalStep> steps_for(const std::string& line) {
  EvalStep mode = step(EvalStep::Kind::Expect);
  mode.mode = "open";
  EvalStep say = step(EvalStep::Kind::Say);
  say.text = line;
  EvalStep wait = step(EvalStep::Kind::Wait);
  wait.ms = kReplyWaitMs;
  return {mode, step(EvalStep::Kind::Open), say, wait};
}

// The trader's memories as the journal's version that would have written them: the heaviest eight on its list, the rest
// beyond it. What they were told is the Tarnished's word; the rest they saw.
proto::db::CommitJournal journal_of(const RecallSet& set, const std::string& persona, proto::Pt now) {
  std::vector<core::Keepsake> all;
  for (const RecallSet::Memory& m : set.memories) {
    core::Keepsake k;
    k.id = "k" + std::to_string(all.size() + 1);
    k.text = m.text;
    k.weight = m.weight;
    k.about = "tarnished";
    k.subjects = m.subjects;
    k.refs = {"e:1"};
    const bool told = std::ranges::any_of(std::initializer_list<const char*>{" told me", " said", " asked", " swore"},
                                          [&](const char* w) { return m.text.find(w) != std::string::npos; });
    k.basis = told ? core::Keepsake::Basis::Said : core::Keepsake::Basis::Seen;
    all.push_back(std::move(k));
  }
  std::ranges::stable_sort(all, [](const core::Keepsake& a, const core::Keepsake& b) { return a.weight > b.weight; });
  const auto list = all.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(8, all.size()));
  proto::db::CommitJournal j;
  j.version.persona = persona;
  j.version.version = 1;
  j.version.as_of_pt = now;
  j.version.summary = "The Tarnished has come by my fire many times.";
  j.version.keepsakes = core::keepsakes_json(std::vector<core::Keepsake>(all.begin(), list));
  j.version.next_keepsake = static_cast<std::uint32_t>(all.size()) + 1;
  j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "-";
  j.beyond = core::keepsakes_json(std::vector<core::Keepsake>(list, all.end()));
  return j;
}

core::MeaningSearch search_of(const std::shared_ptr<const recall::Model>& model) {
  core::MeaningSearch m;
  m.model = model->name();
  m.least = model->least();
  m.twin = model->twin();
  m.line = [model](std::string_view line) { return model->embed(line, recall::Side::Asked); };
  m.bound = [model](std::span<const float> line) { return model->bound(line); };
  m.like = [](std::span<const float> line, std::string_view kept) { return recall::likeness(line, kept); };
  m.alike = [](std::string_view a, std::string_view b) { return recall::likeness(a, b); };
  return m;
}

store::Meaning meaning_of(const std::shared_ptr<const recall::Model>& model) {
  store::Meaning m;
  m.model = [model] { return std::string(model->name()); };
  m.vector = [model](std::string_view words) {
    return store::Meaning::Vector{std::string(model->name()),
                                  recall::pack(model->embed(words, recall::Side::Kept))};
  };
  return m;
}

}  // namespace

// ---- The set ----

bool is_recall_set(std::string_view text) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return false;
  const toml::parse_result parsed = toml::parse(text);
  return parsed && parsed.table()["kind"].value_or(std::string()) == "recalled";
}

proto::Expected<RecallSet, std::string> parse_recall_set(std::string_view text, const fs::path& folder) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return proto::Unexpected{std::string("the set isn't TOML")};
  const toml::parse_result parsed = toml::parse(text);
  if (!parsed) return proto::Unexpected{std::string("the set isn't TOML")};
  const toml::table& t = parsed.table();
  static constexpr std::string_view kKeys[] = {"schema", "name", "kind", "pack", "scenario",
                                               "memories", "leave", "seed", "seeds", "ask"};
  for (auto&& [k, v] : t) {
    if (std::ranges::find(kKeys, k.str()) == std::end(kKeys)) {
      return proto::Unexpected{"the set: an unknown key, " + std::string(k.str())};
    }
  }
  const auto word = [](const toml::table& of, std::string_view key) { return of[key].value_or(std::string()); };
  RecallSet out;
  out.name = word(t, "name");
  out.pack = word(t, "pack");
  out.seed = t["seed"].value_or(1);
  out.seeds = t["seeds"].value_or(3);
  if (t["schema"].value_or(0) != 1 || word(t, "kind") != "recalled" || !set_slug(out.name, 40) ||
      !set_slug(out.pack, 40) || word(t, "scenario").empty() || word(t, "memories").empty()) {
    return proto::Unexpected{std::string("schema = 1, name, kind = \"recalled\", pack, scenario and memories")};
  }
  if (out.seed < 1 || out.seeds < 1 || out.seeds > 20) {
    return proto::Unexpected{std::string("seed from 1, and seeds 1 to 20")};
  }
  out.scenario = folder / word(t, "scenario");
  std::set<std::string> leave, known;
  if (const toml::array* a = t["leave"].as_array()) {
    for (const toml::node& n : *a) leave.insert(n.value_or(std::string()));
  }
  const auto rows = whole(folder / word(t, "memories"), kFileMax);
  if (!rows) return proto::Unexpected{std::string("memories: the file can't be read")};
  for (const std::string& row : split(*rows, '\n')) {
    if (row.empty() || row.front() == '#') continue;
    const std::vector<std::string> f = split(row, '|');
    if (f.size() != 4 || f[0].empty() || f[3].empty()) return proto::Unexpected{"memories: a row of four, " + f[0]};
    if (leave.erase(f[0]) > 0) continue;
    RecallSet::Memory m;
    m.id = f[0];
    m.text = f[3];
    char* end = nullptr;
    m.weight = std::strtod(f[1].c_str(), &end);
    if (end != f[1].c_str() + f[1].size() || f[1].empty() || !(m.weight >= 0 && m.weight <= 1)) {
      return proto::Unexpected{"memories: a weight of 0 to 1, " + m.id};
    }
    for (std::string& s : split(f[2], ';')) {
      if (!s.empty()) m.subjects.push_back(std::move(s));
    }
    if (!known.insert(m.id).second) return proto::Unexpected{"memories: an id twice, " + m.id};
    out.memories.push_back(std::move(m));
  }
  if (!leave.empty()) return proto::Unexpected{"leave: no memory of that id, " + *leave.begin()};
  if (out.memories.empty() || out.memories.size() > kMemoriesMax) {
    return proto::Unexpected{std::string("memories: 1 to 2,000")};
  }
  std::set<std::string> codes;
  if (const toml::array* a = t["ask"].as_array()) {
    for (const toml::node& n : *a) {
      const toml::table* row = n.as_table();
      if (row == nullptr) return proto::Unexpected{std::string("ask: a table a line")};
      RecallAsk ask;
      ask.code = word(*row, "code");
      ask.line = word(*row, "line");
      if (!set_slug(ask.code, 24) || !codes.insert(ask.code).second) {
        return proto::Unexpected{"ask: a code of its own, a slug: " + ask.code};
      }
      if (ask.line.empty() || ask.line.size() > kLineMax) return proto::Unexpected{ask.code + ": a line of 200 bytes"};
      const toml::array* right = (*row)["right"].as_array();
      if (right == nullptr) return proto::Unexpected{ask.code + ": right, or [] where nothing is"};
      for (const toml::node& r : *right) {
        ask.right.push_back(r.value_or(std::string()));
        if (!known.contains(ask.right.back())) {
          return proto::Unexpected{ask.code + ": right: no memory of that id, " + ask.right.back()};
        }
      }
      for (auto&& [k, v] : *row) {
        if (k.str() != "code" && k.str() != "line" && k.str() != "right") {
          return proto::Unexpected{ask.code + ": an unknown key, " + std::string(k.str())};
        }
      }
      out.asks.push_back(std::move(ask));
    }
  }
  if (out.asks.empty() || out.asks.size() > kAsksMax) return proto::Unexpected{std::string("ask: 1 to 64 lines")};
  return out;
}

// ---- The requests ----

proto::Expected<RecallBuild, std::string> build_recall(const RecallSet& set, const fs::path& search_model) {
  std::shared_ptr<const recall::Model> model;
  if (!search_model.empty()) {
    auto bytes = whole(search_model, kModelMax);
    if (!bytes) return proto::Unexpected{std::string("the search model can't be read")};
    auto opened = recall::Model::open(std::move(*bytes));
    if (!opened) return proto::Unexpected{"the search model: " + opened.error()};
    model = std::move(*opened);
    model->learn_everyday();  // as the game does, a second or two after the start
  }
  const auto text = whole(set.scenario, kFileMax);
  if (!text) return proto::Unexpected{std::string("the scenario can't be read")};
  auto scenario = parse_eval_scenario(*text, set.scenario.parent_path());
  if (!scenario) return proto::Unexpected{"the scenario: " + scenario.error()};
  if (!scenario->store) return proto::Unexpected{std::string("the scenario runs without the store (store = true)")};
  WorkFolder work;
  EvalOptions before;
  before.store_dir = work.path() / "before";
  before.start_pt = 3600000;
  before.journal = journal_of(set, scenario->persona, *before.start_pt);
  if (model) {
    before.search = search_of(model);
    before.meaning = meaning_of(model);
  }
  const auto first = run_eval(*scenario, EvalLlm::Mock, before);
  if (!first) return proto::Unexpected{"the talk before: " + first.error()};
  if (!first->failed.empty()) return proto::Unexpected{"the talk before missed: " + first->failed.front()};
  RecallBuild out;
  for (const RecallAsk& ask : set.asks) {
    const fs::path dir = work.path() / ask.code;
    std::error_code ec;
    fs::copy(*before.store_dir, dir, fs::copy_options::recursive, ec);
    if (ec) return proto::Unexpected{ask.code + ": the store can't be copied"};
    EvalOptions o;
    o.store_dir = dir;
    o.start_pt = first->end_pt;  // the save as that talk left it, loaded again
    o.search = before.search;
    EvalScenario s = *scenario;
    s.steps = steps_for(ask.line);
    const auto run = run_eval(s, EvalLlm::Mock, o);
    if (!run) return proto::Unexpected{ask.code + ": " + run.error()};
    if (!run->failed.empty() || run->turns.size() != 1 || run->turns[0].requests == 0) {
      return proto::Unexpected{ask.code + ": the line wasn't sent as one request"};
    }
    const auto attempt = run->turns[0].first_try(run->attempts);
    if (!attempt) return proto::Unexpected{ask.code + ": the reply opened no attempt"};
    X1Item item;
    item.id = set.name + "-" + ask.code;
    item.pack = set.pack;
    item.kind = "recalled";
    item.persona = scenario->persona;
    item.register_name = run->register_name;
    item.scenario = run->scenario;
    item.code = ask.code;
    item.turn = 1;
    item.repeat = set.seeds;
    item.seed = set.seed;
    item.player = ask.line;
    item.messages = llm::render_messages(run->turns[0].prompt, llm::CacheMarks::None);
    item.context = run->attempts[*attempt].context;
    const std::string user = item.messages.back().value("content", std::string());
    RecallBuild::Seen seen;
    for (const RecallSet::Memory& m : set.memories) {
      const bool right = std::ranges::find(ask.right, m.id) != ask.right.end();
      if (right && user.find(m.text) != std::string::npos) seen.right.push_back(m.id);
    }
    if (std::size_t at = user.find(kHeading); at != std::string::npos) {
      std::istringstream lines(user.substr(at + kHeading.size() + 1));
      for (std::string l; std::getline(lines, l) && l.rfind("- ", 0) == 0;) seen.brought.push_back(l.substr(2));
    }
    out.items.push_back(std::move(item));
    out.seen.push_back(std::move(seen));
    fs::remove_all(dir, ec);
  }
  return out;
}

proto::Expected<X1Jobpack, std::string> recall_jobpack(const RecallSet& set, const RecallBuild& build) {
  const X1Sampling s = x1_sampling();
  std::vector<const X1Item*> list;
  for (const X1Item& i : build.items) list.push_back(&i);
  char sampling[96];
  std::snprintf(sampling, sizeof sampling, "%d tokens, temperature %.1f, thinking off", s.max_tokens, s.temperature);
  const std::string d =
      "EldenNet's memories (" + set.name + "): " + std::to_string(list.size()) + " lines to a character who holds " +
      std::to_string(set.memories.size()) + " memories, with the ones that EldenNet brought back for each; " +
      std::to_string(set.seeds) + " replies each from seed " + std::to_string(set.seed) + ", " +
      std::to_string(list.size() * static_cast<std::size_t>(set.seeds)) +
      " runs on each server.\nEach item is one prompt made by EldenNet's core, so no item waits on another; each goes "
      "to every server that is up. Sampling as the game's dialogue: " +
      sampling + ".\nLoad the model you use for dialogue in your servers, then press Start.";
  return make_jobpack(set.pack, d, list);
}

// ---- The sheet ----

RecallSheet recall_sheet(const RecallSet& set, const RecallBuild& build, const X1Import& import) {
  RecallSheet out;
  std::map<std::string_view, std::size_t> at;
  for (std::size_t i = 0; i < build.items.size(); ++i) at.emplace(build.items[i].id, i);
  std::map<std::string_view, const RecallSet::Memory*> memory;
  for (const RecallSet::Memory& m : set.memories) memory.emplace(m.id, &m);
  std::vector<std::vector<std::pair<std::string, const X1Line*>>> replies(build.items.size());
  std::size_t none = 0;
  for (const X1Line& l : import.lines) {
    const auto it = at.find(l.id);
    if (it == at.end()) continue;
    if (!l.ok) {
      ++none;
      continue;
    }
    replies[it->second].emplace_back(reply_code(l), &l);
  }
  out.sheet = csv_row({"ask", "code", "what", "text"});
  std::size_t about = 0, there = 0, brought = 0;
  for (std::size_t i = 0; i < build.items.size(); ++i) {
    const RecallAsk& ask = set.asks[i];
    const RecallBuild::Seen& seen = build.seen[i];
    out.sheet += csv_row({ask.code, "", "line", ask.line});
    for (const std::string& id : ask.right) {
      const bool in = std::ranges::find(seen.right, id) != seen.right.end();
      out.sheet += csv_row({ask.code, "", in ? "right, in the prompt" : "right, not in the prompt", memory[id]->text});
    }
    for (const std::string& l : seen.brought) out.sheet += csv_row({ask.code, "", "brought back", l});
    if (!ask.right.empty()) {
      ++about;
      there += seen.right.empty() ? 0 : 1;
    } else {
      brought += seen.brought.size();
    }
    std::ranges::sort(replies[i], {}, [](const auto& r) { return r.first; });
    for (const auto& [code, l] : replies[i]) out.sheet += csv_row({ask.code, code, "reply", l->reply});
  }
  std::ostringstream printed;
  printed << "memories " << set.name << ": " << set.memories.size() << " kept; a right one stands in the prompt for "
          << there << " of " << about << " lines; " << set.asks.size() - about << " idle lines brought back " << brought
          << "\n  " << import.lines.size() << " results read, " << none << " without a reply, " << import.refused.size()
          << " refused\n";
  json refused = json::array();
  for (const X1Refusal& r : import.refused) {
    refused.push_back({{"file", r.file}, {"line", r.line}, {"why", r.why}});
    printed << "  refused: file " << r.file << ", line " << r.line << ": " << r.why << "\n";
  }
  out.summary = {{"schema", 1},        {"kind", "recalled-summary"}, {"set", set.name},
                 {"memories", set.memories.size()}, {"about", about}, {"right_in_prompt", there},
                 {"idle_brought", brought}, {"replies", import.lines.size() - none}, {"refused", std::move(refused)}};
  out.printed = printed.str();
  return out;
}

}  // namespace en::tools
