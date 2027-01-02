// The eval's runner (eval_run.hpp; DESIGN §14, NPC §12.1, ARCH §12.2, §12.3).
#include "eval_run.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <variant>

#include <toml.hpp>

#include "en/augur/audience.hpp"
#include "en/core/core.hpp"
#include "en/core/facts.hpp"
#include "en/store/playthrough.hpp"
#include "en/store/store.hpp"
#include "en/proto/toml_check.hpp"
#include "as_table.hpp"
#include "content_once.hpp"
#include "golden_run.hpp"
#include "prompt_fixture.hpp"  // find_flag_state
#include "scn_core.hpp"        // verify_card, card_row

namespace en::tools {

namespace fs = std::filesystem;
using core::Mono;

namespace {

std::string at(const toml::node& n, const std::string& what) {
  return "line " + std::to_string(n.source().begin.line) + ": " + what;
}

// A plain relative path inside its folder: no root, no "..".
bool inside(const fs::path& p) {
  if (p.empty() || p.is_absolute() || p.has_root_name()) return false;
  for (const fs::path& part : p) {
    if (part == "..") return false;
  }
  return true;
}

constexpr std::array<std::string_view, 23> kStepKinds = {
    "open",        "say",    "wait",    "esc",    "skip", "move", "expect", "flags",    "restart",
    "native_talk", "strike", "ng_plus", "reload", "kill", "load", "choose", "wait_jobs", "slay",
    "unasked",     "attack", "fell",    "game_lines", "taken"};

}  // namespace

proto::Expected<EvalScenario, std::string> parse_eval_scenario(std::string_view text, const fs::path& folder) {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{"line " + std::to_string(unsafe->line) + ": refused before it is parsed: " + unsafe->problem};
  }
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    return proto::Unexpected{"line " + std::to_string(parsed.error().source().begin.line) +
                             ": not valid TOML: " + std::string(parsed.error().description())};
  }
  const toml::table& root = parsed.table();
  constexpr std::array<std::string_view, 10> kTop = {"schema", "name",     "persona", "overrides", "mock",
                                                     "recorded", "world", "step",    "store",     "character"};
  for (auto&& [k, v] : root) {
    if (std::find(kTop.begin(), kTop.end(), k.str()) == kTop.end()) return proto::Unexpected{at(v, "an unknown key")};
  }
  if (root["schema"].value_or(std::int64_t{0}) != 1) return proto::Unexpected{std::string("schema must be 1")};
  EvalScenario s;
  s.folder = folder;
  s.name = root["name"].value_or(std::string());
  s.persona = root["persona"].value_or(std::string());
  if (s.name.empty() || s.persona.empty()) return proto::Unexpected{std::string("name and persona are needed")};
  s.store = root["store"].value_or(false);
  s.character = root["character"].value_or(std::string("Vessel"));
  if (s.character.empty() || s.character.size() > 16) return proto::Unexpected{std::string("character: 1 to 16 bytes")};
  for (const char* key : {"overrides", "mock", "recorded"}) {
    if (const auto v = root[key].value<std::string>()) {
      if (!inside(fs::path(*v))) return proto::Unexpected{std::string(key) + " must be a path inside the scenario's folder"};
      std::optional<std::string>& slot = std::string_view(key) == "overrides" ? s.overrides
                                         : std::string_view(key) == "mock"    ? s.mock
                                                                              : s.recorded;
      slot = *v;
    }
  }
  if (const toml::table* w = root["world"].as_table()) {
    constexpr std::array<std::string_view, 11> kWorld = {"param", "distance_m", "bearing_deg", "clock", "subtitles",
                                                         "flags",  "walk",       "meet",        "extra", "look",
                                                         "list"};
    for (auto&& [k, v] : *w) {
      if (std::find(kWorld.begin(), kWorld.end(), k.str()) == kWorld.end()) return proto::Unexpected{at(v, "world: an unknown key")};
    }
    s.param = static_cast<std::uint32_t>((*w)["param"].value_or(std::int64_t{0}));
    s.distance_m = static_cast<float>((*w)["distance_m"].value_or(2.5));
    s.bearing_deg = static_cast<float>((*w)["bearing_deg"].value_or(0.0));
    s.subtitles = (*w)["subtitles"].value_or(true);
    if (const auto f = (*w)["flags"].value<std::string>()) s.flags = *f;
    s.walk = (*w)["walk"].value_or(false);
    if (s.walk && !s.flags) return proto::Unexpected{std::string("world.walk: needs world.flags, the state it walks")};
    s.meet = (*w)["meet"].value_or(false);
    if (s.meet && !s.walk) return proto::Unexpected{std::string("world.meet: needs world.walk, which it ends")};
    if (const toml::array* ex = (*w)["extra"].as_array()) {
      if (!ex->is_array_of_tables() || ex->size() > 8) {
        return proto::Unexpected{std::string("world.extra: at most 8 tables")};
      }
      for (const toml::node& n : *ex) {
        const toml::table& e = *n.as_table();
        EvalScenario::Extra x;
        x.param = static_cast<std::uint32_t>(e["param"].value_or(std::int64_t{0}));
        x.card = e["card"].value_or(std::string());
        x.distance_m = static_cast<float>(e["distance_m"].value_or(10.0));
        x.bearing_deg = static_cast<float>(e["bearing_deg"].value_or(0.0));
        if ((x.param == 0) == x.card.empty()) return proto::Unexpected{at(e, "world.extra: param or card is needed")};
        s.extras.push_back(x);
      }
    }
    if (const toml::array* list = (*w)["list"].as_array()) {
      using Leads = core::TalkRow::Leads;
      for (const toml::node& n : *list) {
        const toml::table* e = n.as_table();
        const std::string words = e != nullptr ? (*e)["words"].value_or(std::string()) : std::string();
        const std::string leads = e != nullptr ? (*e)["leads"].value_or(std::string()) : std::string();
        core::TalkRow row{static_cast<std::int64_t>(s.list.size()) + 1, words, Leads::Leave};
        for (const Leads l : {Leads::Unknown, Leads::Talk, Leads::Shop, Leads::Sell, Leads::Other}) {
          if (leads == core::to_string(l)) row.leads = l;
        }
        if (words.empty() || row.leads == Leads::Leave) {
          return proto::Unexpected{at(n, "world.list: each has words, and leads is talk, shop, other or unknown")};
        }
        s.list.push_back(std::move(row));
      }
    }
    if (const toml::table* l = (*w)["look"].as_table()) {
      for (auto&& [k, v] : *l) {
        if (k.str() != "body" && k.str() != "worn" && k.str() != "held") {
          return proto::Unexpected{at(v, "world.look: an unknown key")};
        }
      }
      EvalScenario::Look look;
      const std::string body = (*l)["body"].value_or(std::string());
      if (!body.empty() && body != "A" && body != "B") {
        return proto::Unexpected{std::string("world.look: body is \"A\" or \"B\"")};
      }
      look.body = body == "A" ? proto::BodyType::A : body == "B" ? proto::BodyType::B : proto::BodyType::Unknown;
      look.worn = (*l)["worn"].value_or(std::string());
      look.held = (*l)["held"].value_or(std::string());
      s.look = std::move(look);
    }
    if (const toml::array* c = (*w)["clock"].as_array(); c != nullptr && c->size() == 2) {
      s.clock_h = static_cast<std::uint8_t>((*c)[0].value_or(std::int64_t{12}) % 24);
      s.clock_m = static_cast<std::uint8_t>((*c)[1].value_or(std::int64_t{0}) % 60);
    }
  }
  if (s.param == 0) return proto::Unexpected{std::string("world.param, the persona's invented row, is needed")};
  const toml::array* steps = root["step"].as_array();
  if (steps == nullptr || !steps->is_array_of_tables()) return proto::Unexpected{std::string("the scenario needs [[step]]s")};
  constexpr std::array<std::string_view, 39> kStep = {
      "do",       "text",          "ms",           "distance_m",  "state",    "box",    "ended",
      "last_npc", "toast",         "npc_lines",    "player_lines", "failures", "deflections",
      "regenerations", "cancels",  "note",         "at",          "flags",    "prompt_has",
      "prompt_lacks",  "name_prefixes", "who",     "pt",          "choice",   "mode",   "fact",
      "audience", "motive",        "subject",      "other",       "to",       "heard",  "heard_to",
      "leaves",   "ahead",         "told",         "after",       "answered", "again"};
  for (std::size_t i = 0; i < steps->size(); ++i) {
    const toml::table& t = *steps->get(i)->as_table();
    const std::string where = "step[" + std::to_string(i) + "]";
    for (auto&& [k, v] : t) {
      if (std::find(kStep.begin(), kStep.end(), k.str()) == kStep.end()) return proto::Unexpected{at(v, where + ": an unknown key")};
    }
    EvalStep st;
    st.line = static_cast<std::size_t>(t.source().begin.line);
    const std::string kind = t["do"].value_or(std::string());
    const auto k = std::find(kStepKinds.begin(), kStepKinds.end(), kind);
    if (k == kStepKinds.end()) {
      return proto::Unexpected{
          at(t, where + ".do: must be one of open, say, wait, esc, skip, move, expect, flags, restart, native_talk, "
                        "strike, ng_plus, reload, kill, load, choose, wait_jobs, slay, unasked, attack, fell, "
                        "game_lines, taken")};
    }
    st.kind = static_cast<EvalStep::Kind>(k - kStepKinds.begin());
    st.text = t["text"].value_or(std::string());
    st.leaves = t["leaves"].value_or(false);
    st.ms = static_cast<Mono>(std::max<std::int64_t>(0, t["ms"].value_or(std::int64_t{0})));
    st.distance_m = static_cast<float>(t["distance_m"].value_or(0.0));
    for (const char* key : {"state", "box", "ended", "last_npc", "toast"}) {
      if (const auto v = t[key].value<std::string>()) {
        const std::string_view kk = key;
        (kk == "state" ? st.state : kk == "box" ? st.box : kk == "ended" ? st.ended : kk == "last_npc" ? st.last_npc : st.toast) = *v;
      }
    }
    for (const char* key : {"npc_lines", "player_lines", "failures", "deflections", "regenerations", "cancels",
                            "name_prefixes", "told"}) {
      if (const auto v = t[key].value<std::int64_t>()) {
        const std::string_view kk = key;
        (kk == "npc_lines"       ? st.npc_lines
         : kk == "player_lines"  ? st.player_lines
         : kk == "failures"      ? st.failures
         : kk == "deflections"   ? st.deflections
         : kk == "regenerations" ? st.regenerations
         : kk == "cancels"       ? st.cancels
         : kk == "told"          ? st.told
                                 : st.name_prefixes) = static_cast<std::size_t>(std::max<std::int64_t>(0, *v));
      }
    }
    if (st.kind == EvalStep::Kind::Say && st.text.empty()) return proto::Unexpected{at(t, where + ": say needs a text")};
    st.who = static_cast<std::size_t>(std::max<std::int64_t>(0, t["who"].value_or(std::int64_t{0})));
    if (st.who > s.extras.size()) return proto::Unexpected{at(t, where + ".who: no such extra")};
    const bool extras_only =
        st.kind == EvalStep::Kind::Slay || st.kind == EvalStep::Kind::Attack || st.kind == EvalStep::Kind::Fell;
    if (extras_only && st.who == 0) {
      return proto::Unexpected{at(t, where + ".who: " + kind + " needs an extra, 1 or more")};
    }
    st.pt = std::max<std::int64_t>(0, t["pt"].value_or(std::int64_t{0}));
    if (st.kind == EvalStep::Kind::Load && st.pt == 0) return proto::Unexpected{at(t, where + ": load needs a pt")};
    st.choice = t["choice"].value_or(std::string());
    if (st.kind == EvalStep::Kind::Choose && st.choice != "forget" && st.choice != "keep" && st.choice != "new") {
      return proto::Unexpected{at(t, where + ".choice: must be forget, keep or new")};
    }
    if (st.kind == EvalStep::Kind::NativeTalk && st.ms == 0) st.ms = 3000;
    if (st.kind == EvalStep::Kind::Unasked) {
      const std::string motive = t["motive"].value_or(std::string());
      std::size_t m = 0;
      while (m < core::kOwnMotiveCount && motive != core::to_string(static_cast<core::OwnMotive>(m))) ++m;
      if (m == core::kOwnMotiveCount) {
        return proto::Unexpected{at(t, where + ".motive: must be one of greet_player, stage_talk, autonomy, answer, "
                                               "greet_npc, saw_kill, saw_victory, new_land, talk_ended, visit")};
      }
      st.motive = static_cast<core::OwnMotive>(m);
      st.subject = static_cast<std::size_t>(std::max<std::int64_t>(0, t["subject"].value_or(std::int64_t{1})));
      st.other = t["other"].value_or(std::string());
      st.to = t["to"].value_or(std::string());
      st.heard = t["heard"].value_or(std::string());
      if (const toml::array* lines = t["heard"].as_array()) {  // a talk just over: its last lines, each by its speaker
        for (const toml::node& n : *lines) {
          const toml::array* l = n.as_array();
          const std::string by = l != nullptr && l->size() == 2 ? (*l)[0].value_or(std::string()) : std::string();
          const std::string words = by.empty() ? std::string() : (*l)[1].value_or(std::string());
          if (words.empty() || (by != "the Tarnished" && by != st.other)) {
            return proto::Unexpected{at(n, where + ".heard: each is [the Tarnished or the other's name, the words]")};
          }
          st.last.emplace_back(by == "the Tarnished", words);
        }
        if (st.motive != core::OwnMotive::TalkEnded || st.last.empty() || st.last.size() > 4) {
          return proto::Unexpected{at(t, where + ".heard: a list is talk_ended's alone, one to four lines")};
        }
      }
      if (!st.heard.empty()) {  // the speaker is there and says it: its name is the engine's own
        if (st.motive != core::OwnMotive::Answer || st.who == 0 || !st.other.empty()) {
          return proto::Unexpected{at(t, where + ".heard: an answer's alone, said by an extra (who), with no other")};
        }
      }
      st.heard_to = t["heard_to"].value_or(std::string());
      if (!st.heard_to.empty() && (st.heard.empty() || (st.heard_to != "the Tarnished" && st.heard_to != "you"))) {
        return proto::Unexpected{at(t, where + ".heard_to: a heard line's alone, the Tarnished or you")};
      }
      const bool names = st.heard.empty() &&
                         (st.motive == core::OwnMotive::Answer || st.motive == core::OwnMotive::GreetNpc ||
                          st.motive == core::OwnMotive::NewLand || st.motive == core::OwnMotive::TalkEnded);
      if (st.heard.empty() && names == st.other.empty() && st.motive != core::OwnMotive::Visit) {
        return proto::Unexpected{at(t, where + ".other: an answer, greet_npc and talk_ended need the other's name, and "
                                               "new_land the land's; no other motive but visit takes one")};
      }
    }
    const bool taken = st.kind == EvalStep::Kind::Taken;
    st.after = t["after"].value_or(std::string());
    st.answered = t["answered"].value_or(std::string());
    st.again = t["again"].value_or(false);
    if (!taken && (!st.after.empty() || !st.answered.empty() || st.again)) {
      return proto::Unexpected{at(t, where + ": after, answered and again are a taken line's alone")};
    }
    if (const toml::array* ahead = t["ahead"].as_array(); st.kind == EvalStep::Kind::GameLines || taken) {
      if (ahead == nullptr || (taken && ahead->empty())) {
        return proto::Unexpected{at(t, where + ".ahead: the lines ahead, each [number, words]")};
      }
      for (const toml::node& n : *ahead) {
        const toml::array* l = n.as_array();
        const std::int64_t id = l != nullptr && l->size() == 2 ? (*l)[0].value_or(std::int64_t{0}) : 0;
        const std::string words = id > 0 ? (*l)[1].value_or(std::string()) : std::string();
        if (words.empty() || id > 0xffffffff) return proto::Unexpected{at(n, where + ".ahead: each is [number, words]")};
        st.ahead.push_back(core::GameLine{static_cast<std::uint32_t>(id), words});
      }
    }
    if (const auto m = t["mode"].value<std::string>()) st.mode = *m;
    if (const toml::table* f = t["fact"].as_table()) {
      st.fact = EvalStep::Fact{(*f)["persona"].value_or(std::string()), (*f)["key"].value_or(std::string()),
                               (*f)["value"].value_or(std::string())};
      if (st.fact->persona.empty() || st.fact->key.empty()) {
        return proto::Unexpected{at(t, where + ".fact: persona and key are needed")};
      }
    }
    if (const toml::table* a = t["audience"].as_table()) {
      st.audience = EvalStep::Audience{(*a)["kind"].value_or(std::string()), (*a)["persona"].value_or(std::string()),
                                       (*a)["how"].value_or(std::string()),
                                       static_cast<std::size_t>(std::max<std::int64_t>(0, (*a)["count"].value_or(
                                                                                          std::int64_t{0})))};
      if (st.audience->kind.empty() || st.audience->persona.empty() || !proto::how_from(st.audience->how)) {
        return proto::Unexpected{at(t, where + ".audience: kind, persona and how (direct, overheard, witnessed)")};
      }
    }
    st.flags = t["flags"].value_or(std::string());
    if (st.kind == EvalStep::Kind::Flags && st.flags.empty()) return proto::Unexpected{at(t, where + ": flags needs a state's name")};
    for (const char* key : {"prompt_has", "prompt_lacks"}) {
      if (!t.contains(key)) continue;
      const toml::array* a = t[key].as_array();
      if (a == nullptr) return proto::Unexpected{at(t, where + "." + key + ": must be an array of strings")};
      for (const toml::node& n : *a) {
        const auto v = n.value<std::string>();
        if (!v || v->empty()) return proto::Unexpected{at(t, where + "." + key + ": must be an array of strings")};
        (std::string_view(key) == "prompt_has" ? st.prompt_has : st.prompt_lacks).push_back(*v);
      }
    }
    s.steps.push_back(std::move(st));
  }
  return s;
}

proto::Expected<std::vector<core::ContentFile>, std::string> read_content_folder(const fs::path& root,
                                                                                 core::ContentOrigin origin) {
  std::vector<core::ContentFile> out;
  std::error_code ec;
  if (!fs::is_directory(root, ec)) return proto::Unexpected{std::string("the content folder cannot be read")};
  std::vector<fs::path> files;
  for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
    const fs::path ext = it->path().extension();  // records and lexicons, and the prompts' templates
    if (it->is_regular_file(ec) && (ext == ".toml" || ext == ".md" || ext == ".j2")) files.push_back(it->path());
  }
  if (ec) return proto::Unexpected{std::string("the content folder cannot be listed")};
  std::sort(files.begin(), files.end());
  for (const fs::path& f : files) {
    const fs::path rel = fs::relative(f, root, ec);
    if (ec || !inside(rel)) return proto::Unexpected{std::string("a content file lies outside its folder")};
    const std::size_t cap = core::content_file_cap(rel.generic_string());
    auto text = read_file(f.string(), cap);
    if (!text) {
      return proto::Unexpected{"a content file cannot be read, or is larger than " + std::to_string(cap / 1024) + " KB: " +
                               rel.generic_string()};
    }
    out.push_back(core::ContentFile{rel.generic_string(), std::move(*text), origin});
  }
  return out;
}

namespace {

constexpr proto::ChrHandle kPlayer{1};
constexpr proto::ChrHandle kPartner{0x500};
constexpr std::uint64_t kEvalAccount = 76561190000000009ull;  // invented
// `look`: the invented numbers of the armour and the weapon, and of the tables that name them.
constexpr std::uint32_t kCoat = 510000, kWeapon = 9000000;
constexpr std::uint16_t kCoatNames = 12, kWeaponNames = 11;

// Where a character stands, so far from the Tarnished (at the origin) and on that bearing.
std::array<float, 3> place_at(float dist_m, float bearing_deg) {
  const float a = bearing_deg * 0.0174532925f;
  return {dist_m * std::sin(a), 0.0f, dist_m * std::cos(a)};
}

const char* mode_word(core::StorePath::Mode m) {
  switch (m) {
    case core::StorePath::Mode::Off:
      return "off";
    case core::StorePath::Mode::Opening:
      return "opening";
    case core::StorePath::Mode::Choice:
      return "choice";
    case core::StorePath::Mode::Open:
      return "open";
    case core::StorePath::Mode::Down:
      return "down";
  }
  return "off";
}

// The run's own folder for the store, removed after it.
class RunFolder {
 public:
  explicit RunFolder(const std::optional<fs::path>& kept) : keep_(kept.has_value()) {
    std::random_device rd;
    path_ = kept ? *kept
                 : fs::temp_directory_path() / ("en-eval-store-" + std::to_string(rd()) + "-" + std::to_string(rd()));
    fs::create_directories(path_);
  }
  ~RunFolder() {
    if (keep_) return;  // the oracle's: the caller reads it, and removes it
    std::error_code ec;
    fs::remove_all(path_, ec);
  }
  RunFolder(const RunFolder&) = delete;
  RunFolder& operator=(const RunFolder&) = delete;
  [[nodiscard]] const fs::path& path() const { return path_; }

 private:
  fs::path path_;
  bool keep_ = false;
};

// What the steps show the core of a fight: a team of the hostile set (world_facts), and a banner that is a victory's.
constexpr std::uint8_t kHostileTeam = 6;
constexpr std::uint16_t kVictoryBanner = 1;
// The n-th extra's handle, n from 1 as the steps name it.
constexpr proto::ChrHandle extra_handle(std::size_t n) { return proto::ChrHandle{0x600 + n}; }

class Runner {
 public:
  Runner(const EvalScenario& s, EvalLlm llm, const EvalOptions& options) : s_(s), llm_(llm), options_(options) {}

  proto::Expected<EvalRun, std::string> run() {
    run_.scenario = s_.name;
    run_.persona = s_.persona;
    run_.llm = llm_ == EvalLlm::Mock ? "mock" : "recorded";
    std::vector<core::ContentFile> files = core::builtin_content();
    if (s_.overrides) {
      auto extra = read_content_folder(s_.folder / *s_.overrides, core::ContentOrigin::Override);
      if (!extra) return proto::Unexpected{"overrides: " + extra.error()};
      for (core::ContentFile& f : *extra) files.push_back(std::move(f));
    }
    if (options_.arm) {
      auto extra = read_content_folder(*options_.arm, core::ContentOrigin::Override);
      if (!extra) return proto::Unexpected{"the arm: " + extra.error()};
      for (core::ContentFile& f : *extra) files.push_back(std::move(f));
    }
    std::vector<std::string> cards;
    for (const EvalScenario::Extra& x : s_.extras) {
      if (x.card.empty() || std::find(cards.begin(), cards.end(), x.card) != cards.end()) continue;
      if (const auto bad = verify_card(files, x.card)) return proto::Unexpected{"world.extra: " + *bad};
      cards.push_back(x.card);
    }
    // The content, made once for these files whatever the number of runs, and its speech, so that the tap can wrap it
    // (Core(SpeechParts)).
    std::vector<core::ContentError> errors;
    content_ = content_once(files, core::Realm::Eval, errors);
    if (!content_) return proto::Unexpected{"the content does not load: " + core::describe(errors.front())};
    tap_ = std::make_unique<SpeechTap>(content_->speech.lint, content_->speech.prompt);
    if (s_.store) {
      folder_ = std::make_unique<RunFolder>(options_.store_dir);
      new_store();
    }
    extras_.clear();
    for (const EvalScenario::Extra& x : s_.extras) extras_.push_back(ExtraNow{x.param, x.distance_m});
    fresh_core();
    for (std::size_t i = 0; i < extras_.size(); ++i) {
      if (s_.extras[i].card.empty()) continue;
      const auto row = card_row(core_->identity(), s_.extras[i].card);
      if (!row) return proto::Unexpected{"world.extra: the card has no row: " + s_.extras[i].card};
      extras_[i].param = *row;
    }
    if (s_.flags) {
      auto f = flag_state(*s_.flags);
      if (!f) return proto::Unexpected{f.error()};
      flags_ = std::move(*f);
    }
    const auto persona = core_->directory().find(s_.persona);
    if (!persona) return proto::Unexpected{std::string("the scenario's persona is not in the content")};
    persona_ = &core_->directory().persona(*persona);
    run_.words_max = reply_words(*persona_);
    run_.register_name = core::to_string(persona_->reg);
    if (const auto st = persona_->record.find("stages"); st != persona_->record.end() && st->is_array()) {
      for (const nlohmann::json& stage : *st) {
        const auto f = stage.find("forbid");
        if (f == stage.end() || !f->is_array()) continue;
        for (const nlohmann::json& topic : *f) {
          if (topic.is_string() && std::find(run_.topics.begin(), run_.topics.end(), topic.get<std::string>()) ==
                                       run_.topics.end()) {
            run_.topics.push_back(topic.get<std::string>());
          }
        }
      }
    }
    flags_name_ = s_.flags.value_or(std::string());
    if (llm_ == EvalLlm::Mock && options_.script) {
      model_.emplace<MockModel>(*options_.script);
    } else if (llm_ == EvalLlm::Mock) {
      if (!s_.mock) return proto::Unexpected{std::string("the scenario names no mock script")};
      const auto text = read_file((s_.folder / *s_.mock).string(), 256 * 1024);
      if (!text) return proto::Unexpected{std::string("the mock script cannot be read")};
      auto script = parse_mock_script(*text);
      if (!script) return proto::Unexpected{"the mock script: " + script.error()};
      model_.emplace<MockModel>(std::move(*script));
    } else {
      if (!s_.recorded) return proto::Unexpected{std::string("the scenario names no recorded events")};
      const auto text = read_file((s_.folder / *s_.recorded).string(), 16u << 20);
      if (!text) return proto::Unexpected{std::string("the recorded events cannot be read")};
      auto events = parse_recorded(*text);
      if (!events) return proto::Unexpected{"the recorded events: " + events.error()};
      model_.emplace<RecordedModel>(std::move(*events));
    }
    if (options_.start_pt) pt_base_ = static_cast<proto::Pt>(*options_.start_pt);
    if (auto booted = boot(); !booted.empty()) return proto::Unexpected{std::move(booted)};
    for (const EvalStep& st : s_.steps) {
      run_.step_pt.push_back(static_cast<std::int64_t>(play_ms()));
      if (st.kind == EvalStep::Kind::Restart) {
        for (ExtraNow& x : extras_) {
          x.hp = 100;
          x.hostile = x.bar = false;
        }
        player_hp_ = 420;
        fresh_core();
        if (auto booted = boot(); !booted.empty()) return proto::Unexpected{std::move(booted)};
        continue;
      }
      if (st.kind == EvalStep::Kind::Reload || st.kind == EvalStep::Kind::Kill || st.kind == EvalStep::Kind::Load) {
        if (!store_) {
          run_.failed.push_back("line " + std::to_string(st.line) + ": needs store = true");
          continue;
        }
        if (st.kind != EvalStep::Kind::Kill) to_title();  // a kill closes nothing: the file is left as it was
        if (st.kind == EvalStep::Kind::Load) {
          pt_base_ = st.pt;  // the same character, an older save: the core opens the same file
          t_base_ = t_;
          if (!st.flags.empty()) {  // and its world as that save holds it
            auto f = flag_state(st.flags);
            if (!f) return proto::Unexpected{f.error()};
            flags_ = std::move(*f);
            flags_name_ = st.flags;
          }
        } else {
          new_store();
          fresh_core();
          pt_base_ = static_cast<proto::Pt>(play_ms());  // the save as it was left
          t_base_ = t_;
        }
        if (auto booted = boot(); !booted.empty()) return proto::Unexpected{std::move(booted)};
        continue;
      }
      do_step(st);
    }
    finish();
    return std::move(run_);
  }

 private:
  // A core of its own over the tap's parts, with the content (the first, or a restart's: a first meeting again).
  void fresh_core() {
    core_.reset();
    core_ = std::make_unique<core::Core>(tap_->parts());
    core_->take_content(*content_);
    core_->set_meaning(options_.search);
    if (s_.look) {
      core::NameTables names;
      names.items[static_cast<std::size_t>(proto::ItemKind::Armour)] = {kCoatNames};
      names.items[static_cast<std::size_t>(proto::ItemKind::Weapon)] = {kWeaponNames};
      core_->set_name_tables(std::move(names));
    }
    texts_.clear();
    watch_.reset();
    replies_.clear();
    ack_.reset();
    acked_.reset();
    failure_page_.reset();
    box_open_ = shut_ = closing_ = false;
    ui_ = proto::UiModel{};
    if (persona_ != nullptr) {
      const auto persona = core_->directory().find(s_.persona);
      persona_ = persona ? &core_->directory().persona(*persona) : nullptr;
    }
  }

  // A store thread of the session's own on the run's folder (T9 is the process's: a reload or a kill starts another).
  void new_store() {
    store_.reset();
    store::StoreCfg c;
    c.saves = folder_->path() / "saves";
    c.build = "eval";
    c.meaning = options_.meaning;
    store_ = std::make_unique<store::StoreCore>(std::move(c));
  }

  // `walk` (O207): the regions the flag state has reached, in regions.toml's order, then its own region if it names
  // one; walked from its first snapshot in the world, one region a snapshot, and wholly before the scenario goes on
  // (finish_walk). No walk, no place, as before.
  void start_walk() {
    walk_.clear();
    walk_at_ = 0;
    if (!s_.walk || !flags_) return;
    const auto regions = core_->knowledge().regions();
    for (std::size_t r = 0; r < regions.size() && r < flags_->reached.size(); ++r) {
      if (flags_->reached[r] != 0) walk_.push_back(regions[r].key);
    }
    if (flags_->region) walk_.push_back(*flags_->region);
  }
  // Snapshots until every region of the walk has been stood in, so that the first turn's prompt already holds what
  // the regions reached open; at most one snapshot a region and one more.
  void finish_walk() {
    walk_on();
    // `meet` (C9): then where the persona's active stage stands, once the walk's flag frames have set that stage, as the
    // game would have the Tarnished when they meet: O219's guard reads the region stood in. Empty or `here` stands
    // anywhere; a stage that standing there moves is not followed again.
    if (!s_.meet || core_->state().phase != core::Phase::InWorld) return;
    const auto who = core_->directory().find(s_.persona);
    if (!who) return;
    const core::Persona& p = core_->directory().persona(*who);
    if (p.stages.empty()) return;
    const core::KnowledgeView& view = core_->known_view();
    if (*who >= view.personas.size()) return;  // no flag frame read yet: no stage to stand at
    const std::string& at = p.stages[std::min(view.personas[*who].stage, p.stages.size() - 1)].at;
    if (at.empty() || at == "here" || (!walk_.empty() && walk_.back() == at)) return;
    walk_.push_back(at);
    walk_on();
  }
  void walk_on() {
    for (std::size_t n = 0; walk_at_ < walk_.size() && n <= walk_.size(); ++n) {
      if (core_->state().phase != core::Phase::InWorld) return;
      advance(250);
    }
  }
  std::optional<proto::Place> walk_place() {
    if (walk_.empty() || core_->state().phase != core::Phase::InWorld) return std::nullopt;
    proto::Place p;
    (void)p.region.try_assign(walk_[std::min(walk_at_, walk_.size() - 1)]);
    if (walk_at_ < walk_.size()) ++walk_at_;
    return p;
  }

  // The play time the snapshots carry: the save's, from when it was loaded.
  [[nodiscard]] std::uint64_t play_ms() const { return static_cast<std::uint64_t>(pt_base_ + (t_ - t_base_)); }

  // Back to the title, as the game shows it: the core closes the playthrough's file.
  void to_title() {
    t_ += 250;
    proto::WorldSnapshot s = snapshot();
    s.life.main_player = false;
    s.life.screen = proto::Screen::Title;
    s.player.reset();
    s.chars.clear();
    see(std::move(s));
  }

  // Boot: T1 ready, a healthy model, a playthrough, and the world until the gate has held and the observer allows.
  std::string boot() {
    const Mono from = t_;
    start_walk();  // each core, fresh or reopened, sees the walk from its first snapshot in the world
    feed(core::CoreInput{proto::Lifecycle{proto::Lifecycle::DataReady{proto::BuildKey{0}, all_caps()}}});
    feed(core::CoreInput{proto::NetHealth{true}});
    if (store_) feed(core::CoreInput{core::CoreInput::Account{kEvalAccount, "one"}});
    proto::Lifecycle::PlaythroughReady p;
    p.slot = 2;
    (void)p.name.try_assign(s_.character);  // invented; it stays in the core
    p.play_time_ms = static_cast<std::uint64_t>(pt_base_);
    feed(core::CoreInput{proto::Lifecycle{p}});
    while (!(core_->state().phase == core::Phase::InWorld && core_->state().gate_open)) {
      if (t_ - from > 30000) return "the world never became ready";
      advance(250);
    }
    finish_walk();
    advance(3500);
    return {};
  }
  static proto::Capabilities all_caps() {
    proto::Capabilities c;
    c.groups = proto::FlagSetTraits<proto::GroupSet>::all;
    return c;
  }

  // A fixture flag state by its name, through the loaded content's catalogue (MEM §7.8).
  proto::Expected<core::FlagState, std::string> flag_state(const std::string& name) const {
    const auto path = find_flag_state(s_.folder, name);
    if (!path) return proto::Unexpected{std::string("no fixture flag state of that name above the scenario")};
    const auto text = read_file(path->string(), 64 * 1024);
    if (!text) return proto::Unexpected{std::string("the fixture flag state cannot be read")};
    auto fs = core_->knowledge().fixture(*text);
    if (!fs) return proto::Unexpected{"the fixture flag state: " + fs.error()};
    return std::move(*fs);
  }

  // The game task's answer to the core's watch list: each watched id's bit as the state has its alias, every id valid
  // but the state's `unproved` ones.
  std::optional<proto::FlagFrame> frame() const {
    if (!watch_ || !flags_) return std::nullopt;
    const core::WatchList& list = core_->watch_list();
    if (list.version != watch_->version) return std::nullopt;
    proto::FlagFrame f;
    f.watch_version = list.version;
    for (std::size_t b = 0; b < list.ids.size() && b < proto::kMaxWatchFlags; ++b) {
      f.valid[b] = list.flags[b] >= flags_->valid.size() || flags_->valid[list.flags[b]] != 0;  // not an `unproved` one
      f.bits[b] = list.flags[b] < flags_->bits.size() && flags_->bits[list.flags[b]] != 0;
    }
    return f;
  }

  proto::WorldSnapshot snapshot() const {
    proto::WorldSnapshot s;
    if (seq_ % 4 == 0) s.flags = frame();  // every fourth snapshot, as the task reads them (ARCH §6)
    s.seq = seq_;
    s.mono_ms = t_;
    for (auto& g : s.health.groups) {
      g.state = proto::GroupState::Ok;
      g.phase_b = true;
    }
    s.session.role = proto::MultiplayRole::Host;
    s.session.is_my_world = true;
    s.session.lobby = proto::LobbyState::None;
    s.session.player_set_len = 1;
    s.life.main_player = true;
    s.life.screen = proto::Screen::InGame;
    s.life.load_counter = 7;
    s.ui.hud = proto::HudState::Default;
    s.ui.subtitles_on = s_.subtitles;
    proto::Player p;
    p.handle = kPlayer;
    p.save_slot = 2;
    p.play_time_ms = play_ms();
    p.ng_lvl = ng_;
    p.hp = proto::Meter{player_hp_, 420};
    if (s_.look) {
      p.body = s_.look->body;
      p.gear.chest = s_.look->worn.empty() ? 0 : kCoat;
      p.gear.right_weapon = s_.look->held.empty() ? 0 : kWeapon;
    }
    if (hurt_ && hurt_->first == seq_) p.last_hit_by = extra_handle(hurt_->second);
    s.player = p;
    if (talk_until_ && t_ < *talk_until_) s.ui.popup_talk_id = 1;
    if (banner_until_ && t_ < *banner_until_) s.ui.banner = kVictoryBanner;
    s.clock = proto::Clock{s_.clock_h, s_.clock_m};
    proto::Chr c;
    c.handle = kPartner;
    c.param = s_.param;
    c.dist_m = distance_;
    c.bearing_deg = s_.bearing_deg;
    c.pos = place_at(c.dist_m, c.bearing_deg);
    c.hp = proto::Meter{partner_hp_, 100};
    c.on_screen = true;
    const auto struck = [&](std::size_t who) { return strike_ && strike_->first == seq_ && strike_->second == who; };
    if (struck(0)) c.last_hit_by = kPlayer;
    (void)s.chars.try_push_back(c);
    for (std::size_t i = 0; i < s_.extras.size(); ++i) {
      proto::Chr x;
      x.handle = extra_handle(i + 1);
      x.param = extras_[i].param;
      x.dist_m = extras_[i].distance_m;
      x.bearing_deg = s_.extras[i].bearing_deg;
      x.pos = place_at(x.dist_m, x.bearing_deg);
      x.hp = proto::Meter{extras_[i].hp, 100};
      x.on_screen = true;
      if (struck(i + 1)) x.last_hit_by = kPlayer;
      if (extras_[i].hostile) x.team = kHostileTeam;
      if (extras_[i].bar) {
        (void)s.boss.bars.try_push_back(proto::BossBar{x.handle, static_cast<std::int32_t>(x.param), 0});
        s.boss.active = true;
      }
      if (extras_[i].hp == 0) {  // it lies there from then on, felled by the Tarnished
        x.dead = true;
        x.felled_by = kPlayer;
      }
      (void)s.chars.try_push_back(x);
    }
    return s;
  }

  void see(proto::WorldSnapshot s) {
    for (const proto::TextEntry& e : texts_) (void)s.new_text.try_push_back(e);
    texts_.clear();
    if (options_.as_table) as_table(s);
    feed(core::CoreInput{std::make_unique<proto::WorldSnapshot>(std::move(s))});
  }

  void feed(core::CoreInput in) {
    const core::Outputs o = core_->step(std::move(in), t_);
    told_ += o.told_lines.size();
    absorb(o);
    // The store's thread, answering each request in order as it arrives (T9); each answer is the core's next input.
    if (store_ && !o.db.empty()) {
      std::vector<proto::DbResult> answers;
      for (const proto::DbRequest& r : o.db) {
        answers.push_back(store_->handle(r));
        if (options_.journal && !given_ && std::holds_alternative<proto::db::Opened>(answers.back().result)) {
          given_ = true;
          proto::DbRequest j;
          j.op = *options_.journal;
          (void)store_->handle(j);  // what comes of it is seen in the first bundle
          while (store_->make_vector()) {
          }
        }
      }
      for (proto::DbResult& r : answers) feed(core::CoreInput{std::move(r)});
    }
    // What their own list holds, as the reader of the game's talks answers it.
    if (!s_.list.empty() && o.rows_want != listed_) {
      listed_ = o.rows_want;
      if (listed_ == kPartner) feed(core::CoreInput{core::CoreInput::Rows{core::TalkRows{kPartner, s_.list}}});
    }
    // The attempts the conversation opened in this step belong to the line in flight: the newest, its PlayerSaid
    // committed in this step or before.
    for (; seen_attempts_ < tap_->attempts().size(); ++seen_attempts_) {
      if (!run_.turns.empty()) run_.turns.back().attempts.push_back(seen_attempts_);
    }
  }

  template <class F>
  void with_model(F&& f) {
    std::visit([&](auto& m) {
      if constexpr (!std::is_same_v<std::decay_t<decltype(m)>, std::monostate>) f(m);
    }, model_);
  }

  std::optional<Mono> model_next() {
    std::optional<Mono> at;
    with_model([&](auto& m) { at = m.next_at(); });
    return at;
  }

  void absorb(const core::Outputs& o) {
    for (const proto::GameCommand& c : o.game) {
      if (const auto* w = std::get_if<proto::GameCommand::SetWatchFlags>(&c.payload)) watch_ = *w;
      if (const auto* t = std::get_if<proto::GameCommand::ResolveText>(&c.payload); t != nullptr && s_.look) {
        for (const std::uint32_t id : t->ids) {
          proto::TextEntry e;
          e.fmg = t->fmg;
          e.id = id;
          e.text = proto::FixedString<256>::from(t->fmg == kCoatNames ? s_.look->worn : s_.look->held);
          texts_.push_back(e);
        }
      }
    }
    for (const core::Commit& c : o.commits) {
      switch (c.kind) {
        case core::Commit::Kind::PlayerSaid:
          run_.turns.push_back(
              EvalTurn{c.text, "", 0, false, false, false, 0, 0, std::nullopt, {}, {}, flags_name_, {}, std::nullopt,
                       {}});
          said_at_.push_back(c.at);
          break;
        case core::Commit::Kind::NpcSaid:
          for (std::size_t i = run_.turns.size(); i-- > 0;) {
            if (run_.turns[i].pages == 0) {
              run_.turns[i].reply = c.text;
              run_.turns[i].pages = 1;
              run_.turns[i].first_page_ms = c.at - said_at_[i];
              run_.turns[i].cue = c.cue;
              replies_[{c.conv, c.reply}] = i;
              break;
            }
          }
          break;
        case core::Commit::Kind::NpcPage:
          if (const auto it = replies_.find({c.conv, c.reply}); it != replies_.end()) {
            run_.turns[it->second].reply += " " + c.text;
            ++run_.turns[it->second].pages;
          }
          break;
        case core::Commit::Kind::CutOff:
          if (const auto it = replies_.find({c.conv, c.reply}); it != replies_.end()) run_.turns[it->second].cut_off = true;
          break;
        default:
          break;
      }
    }
    for (const proto::LlmRequest& r : o.requests) {
      const auto* chat = std::get_if<proto::ChatRequest>(&r.body);
      // The memory job's: the model answers it, and no turn counts it.
      if (chat != nullptr && chat->slot != proto::kDialogue) {
        with_model([&](auto& m) { m.submit(r, t_); });
        ++run_.background;
        continue;
      }
      if (chat != nullptr) {
        last_prompt_.clear();
        for (const proto::Message& m : chat->messages) last_prompt_ += m.joined() + "\n";
        if (!run_.turns.empty() && run_.turns.back().prompt.empty()) {
          run_.turns.back().prompt = chat->messages;
          for (const core::CallNote& n : o.calls) {  // the lines of the talk given last, as many as its call says it holds
            if (n.what != core::CallNote::What::Sent || n.request != r.id || n.text.empty()) continue;
            for (const core::GameLine& l : ahead_) {
              if (n.text.find(core::Passage{{l}}.text()) != std::string::npos) run_.turns.back().passage.push_back(l);
            }
          }
          if (!tap_->renders().empty()) run_.turns.back().render = tap_->renders().back();
        }
      }
      with_model([&](auto& m) { m.submit(r, t_); });
      ++run_.requests;
      if (!run_.turns.empty()) ++run_.turns.back().requests;
    }
    for (const proto::RequestId id : o.cancels) {
      with_model([&](auto& m) { m.cancel(id, t_); });
      ++run_.cancels;
    }
    // A "…" page of its own for each failure, by the reply it stands for.
    if (o.ui.page && o.ui.page->kind == proto::PageKind::Failure && o.ui.page->id != failure_page_) {
      failure_page_ = o.ui.page->id;
      if (!run_.turns.empty()) run_.turns.back().failure = true;
    }
    for (const proto::Toast& toast : o.ui.toasts) {
      if (std::find(run_.toasts.begin(), run_.toasts.end(), toast.text) == run_.toasts.end()) run_.toasts.push_back(toast.text);
    }
    if (o.ended) run_.endings.emplace_back(core::to_string(*o.ended));
    // The surfaces' stand-in: a speech page shows on the next frame; a box the core closes answers Shut.
    if (o.ui.page && o.ui.page->kind == proto::PageKind::Speech && o.ui.page->id != acked_ &&
        (!ack_ || ack_->first != o.ui.page->id)) {
      ack_ = std::make_pair(o.ui.page->id, t_ + 16);
    }
    if (box_open_ && o.ui.chat.view != proto::BoxView::Open && !closing_) shut_ = true;
    box_open_ = o.ui.chat.view == proto::BoxView::Open;
    ui_ = o.ui;
  }

  // Time passes to t + ms: snapshots every 250 ms, ticks every 100 ms, the model's events and the surfaces' acks at
  // their own times.
  void advance(Mono ms) {
    const Mono until = t_ + ms;
    for (;;) {
      Mono next = std::min(next_snapshot_, next_tick_);
      if (const auto m = model_next()) next = std::min(next, *m);
      if (ack_) next = std::min(next, ack_->second);
      if (next > until) break;
      t_ = std::max(t_, next);
      if (next_snapshot_ <= t_) {
        next_snapshot_ += 250;
        ++seq_;
        proto::WorldSnapshot s = snapshot();
        s.place = walk_place();
        see(std::move(s));
      }
      std::vector<proto::LlmEvent> due;
      with_model([&](auto& m) { due = m.due(t_); });
      for (proto::LlmEvent& e : due) feed(core::CoreInput{std::move(e)});
      if (ack_ && ack_->second <= t_) {
        const proto::PageId id = ack_->first;
        ack_.reset();
        acked_ = id;
        feed(core::CoreInput{proto::UiEvent{proto::UiEvent::PageShown{id, t_}}});
      }
      if (shut_) {
        shut_ = false;
        feed(core::CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Shut, "", ""}}});
      }
      if (next_tick_ <= t_) {
        next_tick_ += 100;
        feed(core::CoreInput{core::CoreInput::Tick{}});
      }
    }
    t_ = until;
  }

  void ui(proto::UiEvent e) { feed(core::CoreInput{std::move(e)}); }

  // The prompt of a line said unasked, rendered as the scheduler would ask for it (own_lines.cpp's request) and kept:
  // nothing is sent. What the persona could not be asked for in its stage fails the run.
  void unasked(const EvalStep& st) {
    const auto fail = [&](const char* what) {
      run_.failed.push_back("line " + std::to_string(st.line) + ": unasked: " + what);
    };
    const auto who = core_->directory().find(s_.persona);
    if (!who) return fail("no such persona");
    const core::Persona& p = core_->directory().persona(*who);
    const core::OwnHost host = core_->own_host();
    std::string beckon, subject;
    if (st.motive == core::OwnMotive::StageTalk) {
      const auto stages = p.record.find("stages");
      const std::size_t at = host.stage(*who);
      if (stages != p.record.end() && stages->is_array() && at < stages->size()) {
        beckon = (*stages)[at].value("beckon", std::string());
      }
      if (beckon.empty()) return fail("the active stage has no beckon");
    } else if (st.motive == core::OwnMotive::Autonomy) {
      const auto subjects = p.record.find("subjects");
      if (subjects == p.record.end() || !subjects->is_array() || st.subject == 0 || st.subject > subjects->size()) {
        return fail("the persona has no such subject");
      }
      subject = (*subjects)[st.subject - 1].get<std::string>();
    }
    std::string other = st.other;
    if (st.motive == core::OwnMotive::Visit) {  // what brings one who visits: its `subject`th moment, a land named in it
      const core::Visits* v = p.presence && p.presence->visits ? &*p.presence->visits : nullptr;
      if (v == nullptr || !v->at(p, host.stage(*who))) return fail("the persona does not visit at its stage");
      if (st.subject == 0 || st.subject > v->moments.size()) return fail("the persona has no such moment");
      const core::VisitMoment& m = v->moments[st.subject - 1];
      if ((m.words.find("{}") != std::string::npos) == other.empty()) return fail("a land's moment needs its name, no other one");
      other = core::visit_words(m, other);
    }
    std::optional<augur::EventId> moment;
    if (!st.heard.empty()) {  // said near by a moment ago, by one who is there: what the answer is about
      std::optional<augur::ActorRef> whom;
      if (st.heard_to == "the Tarnished") whom = augur::ActorRef::player();
      if (st.heard_to == "you") {
        whom = augur::ActorRef{augur::ActorRef::Kind::Persona, kPartner, static_cast<std::uint32_t>(*who), 0};
      }
      const auto heard = core_->overhear(extra_handle(st.who), st.heard, whom);
      if (!heard) return fail("that line has no named speaker, or no one hears it");
      other = heard->speaker_name;
      moment = heard->ev.id;
    }
    if (!st.last.empty()) moment = core_->talk_ended(*who, st.other, st.last);
    const std::size_t stage = host.stage ? host.stage(*who) : 0;
    core::UnaskedTask task = core::unasked_task(st.motive, beckon, subject, reply_words(p), other, st.to);
    task.moment = moment;
    auto prompt = host.prompt(*who, kPartner, task);
    if (!prompt) return fail("its prompt does not render");
    EvalUnasked u;
    u.motive = task.motive;
    u.about = task.about;
    u.flags = flags_name_;
    u.context = own_context(p, stage);
    last_prompt_.clear();
    for (const proto::Message& m : prompt->messages) last_prompt_ += m.joined() + "\n";
    u.prompt = std::move(prompt->messages);
    run_.unasked.push_back(std::move(u));
  }

  // The prompt of the partner's own version of the game's lines, as the core would ask for it (proposal 0018 §4).
  void taken(const EvalStep& st) {
    const auto fail = [&](const char* what) {
      run_.failed.push_back("line " + std::to_string(st.line) + ": taken: " + what);
    };
    const auto who = core_->directory().find(s_.persona);
    if (!who) return fail("no such persona");
    const core::Persona& p = core_->directory().persona(*who);
    const std::size_t stage = core_->own_host().stage(*who);
    const std::optional<core::Passage> passage = core::next_passage(st.ahead, {});
    if (!passage || passage->lines.size() != st.ahead.size()) return fail("its lines are no one passage");
    const core::TakenTask task = core::taken_task(*passage, st.again, st.after, st.answered, reply_words(p));
    auto prompt = core_->taken_prompt(*who, kPartner, task);
    if (!prompt) return fail("its prompt does not render");
    EvalUnasked u;
    u.motive = "taken";
    u.about = st.answered;
    u.flags = flags_name_;
    u.passage = passage->lines;
    u.context = own_context(p, stage);
    u.context.words_max = static_cast<std::uint16_t>(task.most);
    u.context.sentences_max = core::sentences_for(*passage);
    last_prompt_.clear();
    for (const proto::Message& m : prompt->messages) last_prompt_ += m.joined() + "\n";
    u.prompt = std::move(prompt->messages);
    run_.unasked.push_back(std::move(u));
  }

  // How a line said with nobody asking is read (own_lines.hpp's own_reading).
  static ReplyContext own_context(const core::Persona& p, std::size_t stage) {
    ReplyContext c;
    const core::OwnReading read = core::own_reading(p, stage, p.name_at(stage));
    c.names = read.self;
    c.self_names = read.self;
    c.lint_names = read.names;
    c.tics = read.tics;
    c.tic_max = read.tic_max;
    c.openers = p.openers_at(stage);
    c.archaic = p.reg_at(stage) == core::Register::ArchaicRegal;
    c.words_max = read.words;
    return c;
  }

  void do_step(const EvalStep& st) {
    switch (st.kind) {
      case EvalStep::Kind::Open:
        ui(proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}});
        return;
      case EvalStep::Kind::Say:
        ui(proto::UiEvent{proto::UiEvent::Submit{st.text, {}, st.leaves}});
        return;
      case EvalStep::Kind::Wait:
        advance(st.ms);
        return;
      case EvalStep::Kind::Esc:
        closing_ = true;
        ui(proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", ""}});
        closing_ = false;
        return;
      case EvalStep::Kind::Skip:
        if (ui_.page && ui_.page->kind == proto::PageKind::Speech) ui(proto::UiEvent{proto::UiEvent::Skip{ui_.page->id}});
        return;
      case EvalStep::Kind::Move:
        if (st.who == 0) {
          distance_ = st.distance_m;
        } else {
          extras_[st.who - 1].distance_m = st.distance_m;
        }
        return;
      case EvalStep::Kind::NativeTalk:
        talk_until_ = t_ + st.ms;
        advance(st.ms + 1000);
        talk_until_.reset();
        return;
      case EvalStep::Kind::GameLines:
        ahead_ = st.ahead;
        feed(core::CoreInput{core::CoreInput::GameLines{kPartner, st.ahead}});
        return;
      case EvalStep::Kind::Strike: {  // never to the death; the dead take no more blows
        std::uint32_t& hp = st.who == 0 ? partner_hp_ : extras_[st.who - 1].hp;
        if (hp == 0) return;
        hp = hp > 10 ? hp - 10 : 1;
        strike_ = {seq_ + 1, st.who};
        advance(1000);
        return;
      }
      case EvalStep::Kind::Slay:
        extras_[st.who - 1].hp = 0;
        strike_ = {seq_ + 1, st.who};
        advance(1000);
        return;
      case EvalStep::Kind::Attack:  // it turns on the Tarnished and lands its blow, never to the death
        if (extras_[st.who - 1].hp == 0) return;
        extras_[st.who - 1].hostile = true;
        player_hp_ = player_hp_ > 42 ? player_hp_ - 42 : 1;
        hurt_ = {seq_ + 1, st.who};
        advance(1000);
        return;
      case EvalStep::Kind::Fell: {  // a great foe: its bar up, brought down, then the bar gone and the victory shown
        ExtraNow& foe = extras_[st.who - 1];
        if (foe.hp == 0) return;
        foe.hostile = foe.bar = true;
        advance(1500);
        foe.hp = 0;
        strike_ = {seq_ + 1, st.who};
        advance(1000);
        foe.bar = false;
        banner_until_ = t_ + 3000;
        advance(4000);
        banner_until_.reset();
        return;
      }
      case EvalStep::Kind::NgPlus:
        ++ng_;
        advance(1000);
        return;
      case EvalStep::Kind::Reload:
      case EvalStep::Kind::Kill:
      case EvalStep::Kind::Load:  // run() starts what follows: the title, a fresh core or store, the boot
        return;
      case EvalStep::Kind::Choose:
        feed(core::CoreInput{core::CoreInput::MemoryChoice{st.choice == "keep"  ? proto::db::Choice::Keep
                                                           : st.choice == "new" ? proto::db::Choice::NewCharacter
                                                                                : proto::db::Choice::Forget}});
        advance(500);
        return;
      case EvalStep::Kind::WaitJobs: {  // until no memory job is queued or in flight, two minutes at most
        const Mono until = t_ + 120000;
        advance(250);
        const auto busy = [&] {
          return core_->memory_busy() || !core_->store().runnable().empty() || core_->lived_waiting();
        };
        while (t_ < until && busy()) advance(250);
        if (busy()) {
          run_.failed.push_back("line " + std::to_string(st.line) + ": the memory jobs did not finish in 2 min");
        }
        return;
      }
      case EvalStep::Kind::Expect:
        expect(st);
        return;
      case EvalStep::Kind::Taken:
        taken(st);
        return;
      case EvalStep::Kind::Unasked:
        unasked(st);
        return;
      case EvalStep::Kind::Restart:  // run() starts the fresh core
        return;
      case EvalStep::Kind::Flags:
        if (auto f = flag_state(st.flags)) {
          flags_ = std::move(*f);
          flags_name_ = st.flags;
          start_walk();
          finish_walk();
        } else {
          run_.failed.push_back("line " + std::to_string(st.line) + ": " + f.error());
        }
        return;
    }
  }

  void check(const EvalStep& st, const char* what, const std::string& got, const std::string& want) {
    if (got != want) {
      run_.failed.push_back("line " + std::to_string(st.line) + ": " + what + " is " + got + ", expected " + want);
    }
  }

  void expect(const EvalStep& st) {
    settle();
    if (st.state) check(st, "state", proto::to_string(ui_.chat.state), *st.state);
    if (st.box) check(st, "box", proto::to_string(ui_.chat.view), *st.box);
    if (st.ended) check(st, "ended", run_.endings.empty() ? "none" : run_.endings.back(), *st.ended);
    if (st.last_npc) {
      std::string last;
      for (const EvalTurn& t : run_.turns) {
        if (!t.reply.empty()) last = t.reply;
      }
      if (last != *st.last_npc) run_.failed.push_back("line " + std::to_string(st.line) + ": last_npc differs");  // no text
    }
    if (st.toast && std::find(run_.toasts.begin(), run_.toasts.end(), *st.toast) == run_.toasts.end()) {
      run_.failed.push_back("line " + std::to_string(st.line) + ": the toast was never up");
    }
    const auto count = [&](auto pred) {
      return std::to_string(std::count_if(run_.turns.begin(), run_.turns.end(), pred));
    };
    if (st.npc_lines) check(st, "npc_lines", count([](const EvalTurn& t) { return !t.reply.empty(); }), std::to_string(*st.npc_lines));
    if (st.player_lines) check(st, "player_lines", std::to_string(run_.turns.size()), std::to_string(*st.player_lines));
    if (st.failures) check(st, "failures", count([](const EvalTurn& t) { return t.failure; }), std::to_string(*st.failures));
    if (st.deflections) check(st, "deflections", count([](const EvalTurn& t) { return t.deflection; }), std::to_string(*st.deflections));
    if (st.regenerations) {
      std::size_t n = 0;
      for (const EvalTurn& t : run_.turns) n += t.requests > 1 ? t.requests - 1 : 0;
      check(st, "regenerations", std::to_string(n), std::to_string(*st.regenerations));
    }
    if (st.told) check(st, "told", std::to_string(told_), std::to_string(*st.told));
    if (st.cancels) check(st, "cancels", std::to_string(run_.cancels), std::to_string(*st.cancels));
    if (st.mode) check(st, "mode", mode_word(core_->store().mode()), *st.mode);
    if (st.fact) {
      const auto& facts = core_->store().facts();
      const auto it = facts.find(st.fact->persona);
      const proto::FactRow* row = it != facts.end() ? core::find_fact(it->second, st.fact->key) : nullptr;
      check(st, ("fact " + st.fact->persona + "." + st.fact->key).c_str(), row != nullptr ? row->value : "<none>",
            st.fact->value);
    }
    if (st.audience) {
      const store::Playthrough* pt = store_ ? store_->playthrough() : nullptr;
      if (pt == nullptr) {
        run_.failed.push_back("line " + std::to_string(st.line) + ": audience: no file is open");
      } else {
        const std::uint16_t journey = core_->store().journey();
        std::size_t n = 0;
        if (auto seen = store::events::seen_by(pt->db, journey, st.audience->persona, 0, std::nullopt)) {
          for (const proto::StoredEvent& e : *seen) {
            const auto v = augur::visible_to(e, st.audience->persona, augur::VisCtx{journey});
            if (e.kind == st.audience->kind && v && proto::to_string(v->how) == st.audience->how) ++n;
          }
        }
        check(st, ("audience " + st.audience->kind + " " + st.audience->persona).c_str(), std::to_string(n),
              std::to_string(st.audience->count));
      }
    }
    if (st.name_prefixes) {
      std::size_t n = 0;
      for (const TapAttempt& a : tap_->attempts()) n += a.counts.name_prefixes();
      check(st, "name_prefixes", std::to_string(n), std::to_string(*st.name_prefixes));
    }
    for (std::size_t i = 0; i < st.prompt_has.size(); ++i) {
      if (last_prompt_.find(st.prompt_has[i]) == std::string::npos) {
        run_.failed.push_back("line " + std::to_string(st.line) + ": the prompt lacks prompt_has[" + std::to_string(i) + "]");
      }
    }
    for (std::size_t i = 0; i < st.prompt_lacks.size(); ++i) {
      if (last_prompt_.find(st.prompt_lacks[i]) != std::string::npos) {
        run_.failed.push_back("line " + std::to_string(st.line) + ": the prompt holds prompt_lacks[" + std::to_string(i) + "]");
      }
    }
  }

  // The most words of a reply of theirs: everybody's limit, or their own (ReplyLimits).
  [[nodiscard]] std::uint16_t reply_words(const core::Persona& p) const {
    return static_cast<std::uint16_t>(p.reply_words(core_->behaviour().replies.words_max));
  }
  // The persona's stage now; its first while no flag frame is read.
  [[nodiscard]] std::size_t persona_stage() const {
    const auto who = core_->directory().find(s_.persona);
    const core::KnowledgeView& view = core_->known_view();
    return who && *who < view.personas.size() ? view.personas[*who].stage : 0;
  }

  void settle() {
    run_.words_max = reply_words(*persona_);
    run_.register_name = core::to_string(persona_->reg_at(persona_stage()));
    const auto deflects = [&](const std::string& reply) {
      const auto in = [&](const std::vector<std::string>& lines) {
        return std::find(lines.begin(), lines.end(), reply) != lines.end();
      };
      if (in(persona_->deflections)) return true;
      return std::any_of(persona_->stages.begin(), persona_->stages.end(), [&](const core::PersonaStage& s) {
        return s.self && s.self->deflections && in(*s.self->deflections);
      });
    };
    for (EvalTurn& t : run_.turns) {
      t.words = static_cast<std::uint32_t>(words_of(t.reply));
      t.deflection = deflects(t.reply);
    }
  }

  void finish() {
    settle();
    run_.end_pt = static_cast<std::int64_t>(play_ms());
    run_.attempts.assign(tap_->attempts().begin(), tap_->attempts().end());
  }

  const EvalScenario& s_;
  EvalLlm llm_;
  const EvalOptions& options_;
  std::shared_ptr<const core::ContentParts> content_;  // each core of the run takes a copy
  std::unique_ptr<SpeechTap> tap_;   // before the core, which holds its parts
  std::unique_ptr<core::Core> core_;
  std::size_t seen_attempts_ = 0;
  const core::Persona* persona_ = nullptr;
  std::variant<std::monostate, MockModel, RecordedModel> model_;
  EvalRun run_;
  Mono t_ = 0;
  Mono next_snapshot_ = 250;
  Mono next_tick_ = 100;
  std::uint64_t seq_ = 0;
  float distance_ = s_.distance_m;
  std::optional<std::pair<proto::PageId, Mono>> ack_;
  std::optional<proto::PageId> acked_;
  bool box_open_ = false, shut_ = false, closing_ = false;
  std::optional<proto::PageId> failure_page_;
  proto::UiModel ui_;
  std::vector<Mono> said_at_;
  std::optional<proto::GameCommand::SetWatchFlags> watch_;  // the core's last watch list
  std::vector<proto::TextEntry> texts_;                     // `look`: the names asked for, for the next snapshot
  std::optional<core::FlagState> flags_;                    // the world's flag state, by the catalogue's aliases
  std::vector<std::string> walk_;                           // `walk`: the regions to stand in, in order
  std::size_t walk_at_ = 0;                                 // the next of them; the last stays once all are walked
  std::string flags_name_;                                  // its fixture's name
  std::string last_prompt_;                                 // the last dialogue request's messages, for prompt_has
  std::map<std::pair<proto::ConvId, proto::ReplyId>, std::size_t> replies_;
  // Memory (store = true): the run's folder, before the store that keeps its file open.
  std::unique_ptr<RunFolder> folder_;
  std::unique_ptr<store::StoreCore> store_;
  bool given_ = false;  // options_.journal
  std::optional<proto::ChrHandle> listed_;  // whose list the core was last seen to want
  proto::Pt pt_base_ = 600000;  // the save's play time when loaded
  Mono t_base_ = 0;
  std::uint8_t ng_ = 0;
  std::optional<Mono> talk_until_;      // a native talk with the partner until then
  std::optional<std::pair<std::uint64_t, std::size_t>> strike_;  // the snapshot the Tarnished's blow lands on, and on whom
  std::size_t told_ = 0;  // the game's own lines that replies told
  std::vector<core::GameLine> ahead_;  // the step `game_lines`' newest
  std::uint32_t partner_hp_ = 100;
  std::uint32_t player_hp_ = 420;
  std::optional<std::pair<std::uint64_t, std::size_t>> hurt_;  // the snapshot an extra's blow lands on the Tarnished
  std::optional<Mono> banner_until_;                           // a great foe felled: the victory shown until then
  struct ExtraNow {
    std::uint32_t param = 0;  // its row; a card's kind has the first its match takes
    float distance_m = 0;
    std::uint32_t hp = 100;
    bool hostile = false;  // it has turned on the Tarnished
    bool bar = false;      // a great foe, its bar shown
  };
  std::vector<ExtraNow> extras_;  // the extras as the steps have left them, alive again after a restart
};

}  // namespace

proto::Expected<EvalRun, std::string> run_eval(const EvalScenario& scenario, EvalLlm llm,
                                               const EvalOptions& options) {
  Runner r(scenario, llm, options);
  return r.run();
}

std::optional<std::size_t> EvalTurn::first_try(const std::vector<TapAttempt>& all) const {
  std::optional<std::size_t> out;
  for (const std::size_t i : attempts) {
    if (i < all.size() && !all[i].context.regeneration) out = i;
  }
  return out;
}

std::optional<std::size_t> EvalTurn::regeneration(const std::vector<TapAttempt>& all) const {
  for (const std::size_t i : attempts) {
    if (i < all.size() && all[i].context.regeneration) return i;
  }
  return std::nullopt;
}

nlohmann::json counts_json(const SpeechCounts& c) {
  nlohmann::json j = nlohmann::json::object();
  nlohmann::json removed = nlohmann::json::object(), soft = nlohmann::json::object(), hard = nlohmann::json::object();
  for (std::size_t k = 0; k < c.removed.size(); ++k) {
    if (c.removed[k] != 0) removed[removed_name(k)] = c.removed[k];
  }
  for (std::size_t k = 0; k < c.soft.size(); ++k) {
    if (c.soft[k] != 0) soft[soft_name(k)] = c.soft[k];
  }
  for (std::size_t k = 0; k < c.hard.size(); ++k) {
    if (c.hard[k] != 0) hard[hard_name(k)] = c.hard[k];
  }
  j["removed"] = std::move(removed);
  j["soft"] = std::move(soft);
  j["hard"] = std::move(hard);
  j["sentences"] = c.sentences;
  j["archaic_sentences"] = c.archaic_sentences;
  j["full"] = c.full;
  j["over"] = c.over;
  j["trailers"] = c.trailers;
  j["stream_stops"] = c.stream_stops;
  if (c.name_class) j["name_prefix"] = {{"class", to_string(*c.name_class)}, {"text", c.name_prefix}};
  return j;
}

nlohmann::json eval_report(const EvalRun& run) {
  nlohmann::json j;
  j["schema"] = 2;
  j["kind"] = "eval-local";  // holds the conversation's text: local only, never committed or uploaded
  j["scenario"] = run.scenario;
  j["persona"] = run.persona;
  j["register"] = run.register_name;
  j["llm"] = run.llm;
  j["words_max"] = run.words_max;
  nlohmann::json turns = nlohmann::json::array();
  std::size_t shown = 0, within = 0, failures = 0, deflections = 0, cut = 0, regenerations = 0;
  std::vector<Mono> latency;
  SpeechCounts speech;  // the first tries'
  std::array<std::size_t, 3> classes{};
  for (const EvalTurn& t : run.turns) {
    nlohmann::json tj;
    tj["player"] = t.player;
    tj["reply"] = t.reply;
    tj["pages"] = t.pages;
    tj["words"] = t.words;
    tj["cut_off"] = t.cut_off;
    tj["failure"] = t.failure;
    tj["deflection"] = t.deflection;
    tj["requests"] = t.requests;
    tj["first_page_ms"] = t.first_page_ms ? nlohmann::json(*t.first_page_ms) : nlohmann::json(nullptr);
    if (const auto a = t.first_try(run.attempts)) {
      const SpeechCounts& c = run.attempts[*a].counts;
      tj["speech"] = counts_json(c);
      speech.add(c);
      if (c.name_class) ++classes[static_cast<std::size_t>(*c.name_class)];
    }
    if (const auto a = t.regeneration(run.attempts)) tj["regeneration_speech"] = counts_json(run.attempts[*a].counts);
    turns.push_back(std::move(tj));
    if (!t.reply.empty()) {
      ++shown;
      if (t.words <= run.words_max) ++within;
    }
    failures += t.failure ? 1 : 0;
    deflections += t.deflection ? 1 : 0;
    cut += t.cut_off ? 1 : 0;
    regenerations += t.requests > 1 ? t.requests - 1 : 0;
    if (t.first_page_ms) latency.push_back(*t.first_page_ms);
  }
  j["turns"] = std::move(turns);
  std::sort(latency.begin(), latency.end());
  nlohmann::json m;
  m["player_lines"] = run.turns.size();
  m["replies_shown"] = shown;
  m["within_words_max"] = shown == 0 ? 1.0 : static_cast<double>(within) / static_cast<double>(shown);
  m["failure_pages"] = failures;
  m["deflections"] = deflections;
  m["cut_offs"] = cut;
  m["regenerations"] = regenerations;
  m["requests"] = run.requests;
  m["cancels"] = run.cancels;
  m["first_page_ms_median"] = latency.empty() ? nlohmann::json(nullptr) : nlohmann::json(latency[latency.size() / 2]);
  m["first_page_ms_max"] = latency.empty() ? nlohmann::json(nullptr) : nlohmann::json(latency.back());
  // The first tries' speech (WHY§410: the "Name:" prefixes by class, so that a narrower rule can be judged on data).
  m["speech"] = counts_json(speech);
  m["name_prefixes"] = {{"name", classes[0]}, {"short", classes[1]}, {"long", classes[2]}};
  j["metrics"] = std::move(m);
  j["toasts"] = run.toasts;
  j["endings"] = run.endings;
  j["expectations_failed"] = run.failed;
  return j;
}

std::string eval_summary(const EvalRun& run) {
  const nlohmann::json r = eval_report(run);
  const nlohmann::json& m = r["metrics"];
  std::ostringstream o;
  o << "eval " << run.scenario << " (" << run.llm << "): " << m["player_lines"].get<std::size_t>() << " lines, "
    << m["replies_shown"].get<std::size_t>() << " replies shown, " << m["failure_pages"].get<std::size_t>()
    << " failure pages, " << m["deflections"].get<std::size_t>() << " deflections, " << m["regenerations"].get<std::size_t>()
    << " regenerations, within the word cap " << static_cast<int>(m["within_words_max"].get<double>() * 100.0 + 0.5)
    << "%, " << m["name_prefixes"]["name"].get<std::size_t>() + m["name_prefixes"]["short"].get<std::size_t>() +
                    m["name_prefixes"]["long"].get<std::size_t>()
    << " name prefixes, " << run.failed.size() << " expectations failed\n";
  return o.str();
}

}  // namespace en::tools
