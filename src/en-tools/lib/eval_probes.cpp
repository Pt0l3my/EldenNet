// C11's memory set and C14's awareness set outside the game (eval_probes.hpp; NPC §12.5; MEM §12.11; O155).
#include "eval_probes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
#include <sstream>
#include <tuple>

#include <toml.hpp>

#include "en/core/core.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/speech_lint.hpp"
#include "en/llm/request.hpp"
#include "en/proto/toml_check.hpp"
#include "eval_run.hpp"
#include "golden_run.hpp"      // read_file
#include "prompt_fixture.hpp"  // find_flag_state

namespace en::tools {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

// ---- Small helpers ----

std::string at(const toml::node& n, const std::string& what) {
  return "line " + std::to_string(n.source().begin.line) + ": " + what;
}

bool slug(std::string_view s, std::size_t max, bool dash) {
  if (s.empty() || s.size() > max) return false;
  return std::all_of(s.begin(), s.end(), [&](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || (dash && c == '-');
  });
}

bool code_ok(std::string_view s) {
  return !s.empty() && s.size() <= 8 &&
         std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}

bool relative_toml(const std::string& p) {
  const fs::path path(p);
  if (p.empty() || path.is_absolute() || path.has_root_name() || path.extension() != ".toml") return false;
  return true;
}

// A list of strings, each 1 to `max` bytes; none when the key is absent. False: not such a list.
bool strings_at(const toml::table& t, const char* key, std::size_t max, std::vector<std::string>& out) {
  const toml::node* n = t.get(key);
  if (n == nullptr) return true;
  const toml::array* a = n->as_array();
  if (a == nullptr) return false;
  for (const toml::node& x : *a) {
    const auto s = x.value<std::string>();
    if (!s || s->empty() || s->size() > max) return false;
    out.push_back(*s);
  }
  return true;
}

std::string joined(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (const std::string& s : v) out += (out.empty() ? "" : sep) + s;
  return out;
}

std::string prompt_text(const std::vector<proto::Message>& prompt) {
  std::string out;
  for (const proto::Message& m : prompt) out += m.joined() + "\n";
  return out;
}

constexpr std::string_view kSinceLine = "Since you last spoke with the Tarnished";  // MEM §12.6's since-line opens so
constexpr core::Mono kReplyWaitMs = 7000;

// A temporary folder of the build's own, removed after it.
class WorkFolder {
 public:
  WorkFolder() {
    std::random_device rd;
    path_ = fs::temp_directory_path() / ("en-probes-" + std::to_string(rd()) + "-" + std::to_string(rd()));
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

}  // namespace

// ---- The set ----

std::optional<ProbeKind> probe_set_kind(std::string_view text) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return std::nullopt;
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) return std::nullopt;
  const auto kind = parsed.table()["kind"].value<std::string>();
  if (kind == "memory") return ProbeKind::Memory;
  if (kind == "awareness") return ProbeKind::Awareness;
  return std::nullopt;
}

namespace {

constexpr std::array<std::string_view, 9> kCategories = {"seen",     "told",        "claim_proved", "claim",  "name",
                                                         "meetings", "disposition", "own_lines",    "control"};
constexpr std::array<std::string_view, 4> kRoles = {"known", "unknown", "control", "cue"};

}  // namespace

proto::Expected<ProbeSet, std::string> parse_probe_set(std::string_view text, const fs::path& folder) {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{"line " + std::to_string(unsafe->line) +
                             ": refused before it is parsed: " + unsafe->problem};
  }
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    return proto::Unexpected{"line " + std::to_string(parsed.error().source().begin.line) +
                             ": not valid TOML: " + std::string(parsed.error().description())};
  }
  const toml::table& root = parsed.table();
  ProbeSet set;
  set.folder = folder;
  const std::string kind = root["kind"].value_or(std::string());
  if (kind != "memory" && kind != "awareness") return proto::Unexpected{std::string("kind: memory or awareness")};
  set.kind = kind == "memory" ? ProbeKind::Memory : ProbeKind::Awareness;
  const bool aware = set.kind == ProbeKind::Awareness;
  for (auto&& [k, v] : root) {
    const std::string key(k.str());
    const bool common = key == "schema" || key == "name" || key == "kind" || key == "pack" || key == "scenario" ||
                        key == "seed" || key == "seeds" || key == "probe" || key == "arm";
    const bool awareness_only = key == "truth" || key == "cues" || key == "fixture";
    if (!common && !(aware && awareness_only)) return proto::Unexpected{at(v, "an unknown key")};
  }
  if (root["schema"].value_or(std::int64_t{0}) != 1) return proto::Unexpected{std::string("schema must be 1")};
  set.name = root["name"].value_or(std::string());
  set.pack = root["pack"].value_or(std::string());
  if (!slug(set.name, 40, true)) return proto::Unexpected{std::string("name: a slug of at most 40 characters")};
  if (!slug(set.pack, 40, true)) return proto::Unexpected{std::string("pack: a slug of at most 40 characters")};
  const std::string scenario = root["scenario"].value_or(std::string());
  if (!relative_toml(scenario))
    return proto::Unexpected{std::string("scenario: a scenario's .toml, from the set's folder")};
  set.scenario = folder / scenario;
  const auto seed = root["seed"].value_or(std::int64_t{1});
  const auto seeds = root["seeds"].value_or(std::int64_t{6});
  if (seed < 0 || seed > 100000000) return proto::Unexpected{std::string("seed: 0 to 100,000,000")};  // a date fits
  if (seeds < 1 || seeds > 10) return proto::Unexpected{std::string("seeds: 1 to 10")};
  set.seed = static_cast<int>(seed);
  set.seeds = static_cast<int>(seeds);
  set.arms.push_back(X1Arm{std::string(kPositiveArm), std::nullopt});
  if (const toml::node* arms = root.get("arm")) {
    const toml::table* t = arms->as_table();
    if (t == nullptr) return proto::Unexpected{at(*arms, "arm: a table of arms")};
    for (auto&& [k, v] : *t) {
      const std::string name(k.str());
      const toml::table* a = v.as_table();
      if (a == nullptr || !slug(name, 16, false) || name == kPositiveArm) {
        return proto::Unexpected{at(v, "arm: each a table named by a slug of at most 16 characters, not positive")};
      }
      for (auto&& [ak, av] : *a) {
        if (ak.str() != "overrides") return proto::Unexpected{at(av, "arm." + name + ": an unknown key")};
      }
      const std::string o = (*a)["overrides"].value_or(std::string());
      const fs::path op(o);
      if (o.empty() || op.is_absolute() || op.has_root_name()) {
        return proto::Unexpected{at(v, "arm." + name + ".overrides: a folder, from the set's folder")};
      }
      set.arms.push_back(X1Arm{name, folder / op});
    }
  }
  if (aware) {
    const std::string truth = root["truth"].value_or(std::string());
    const std::string cues = root["cues"].value_or(std::string());
    if (!relative_toml(truth) || !relative_toml(cues)) {
      return proto::Unexpected{std::string("truth and cues: the tables' .toml, from the set's folder")};
    }
    set.truth = folder / truth;
    set.cues = folder / cues;
    const toml::table* fx = root["fixture"].as_table();
    if (fx == nullptr) return proto::Unexpected{std::string("fixture: our lines for a prior meeting are needed")};
    for (auto&& [k, v] : *fx) {
      const std::string key(k.str());
      if (key != "opener" && key != "opener_reply" && key != "claim_reply" && key != "probe_reply" && key != "claim") {
        return proto::Unexpected{at(v, "fixture: an unknown key")};
      }
    }
    ProbeFixture& f = set.fixture;
    f.opener = (*fx)["opener"].value_or(std::string());
    f.opener_reply = (*fx)["opener_reply"].value_or(std::string());
    f.claim_reply = (*fx)["claim_reply"].value_or(std::string());
    f.probe_reply = (*fx)["probe_reply"].value_or(std::string());
    for (const std::string* s : {&f.opener, &f.opener_reply, &f.claim_reply, &f.probe_reply}) {
      if (s->empty() || s->size() > 200) return proto::Unexpected{at(*fx, "fixture: each line 1 to 200 bytes")};
    }
    if (const toml::array* claims = (*fx)["claim"].as_array()) {
      if (!claims->is_array_of_tables()) return proto::Unexpected{at(*fx, "fixture.claim: tables")};
      for (const toml::node& n : *claims) {
        const toml::table& c = *n.as_table();
        for (auto&& [k, v] : c) {
          if (k.str() != "key" && k.str() != "line" && k.str() != "keepsake") {
            return proto::Unexpected{at(v, "fixture.claim: an unknown key")};
          }
        }
        ClaimLine cl{c["key"].value_or(std::string()), c["line"].value_or(std::string()),
                     c["keepsake"].value_or(std::string())};
        if (cl.key.rfind("slew:", 0) != 0 || !slug(cl.key.substr(5), 24, false) || cl.line.empty() ||
            cl.line.size() > 200 || cl.keepsake.empty() || cl.keepsake.size() > 160) {
          return proto::Unexpected{at(c, "fixture.claim: key slew:<boss>, a line and a keepsake")};
        }
        f.claims.push_back(std::move(cl));
      }
    }
  }
  const toml::array* probes = root["probe"].as_array();
  if (probes == nullptr || !probes->is_array_of_tables() || probes->empty()) {
    return proto::Unexpected{std::string("the set needs [[probe]]s")};
  }
  std::set<std::string> codes;
  for (std::size_t i = 0; i < probes->size(); ++i) {
    const toml::table& t = *probes->get(i)->as_table();
    const std::string where = "probe[" + std::to_string(i) + "]";
    for (auto&& [k, v] : t) {
      const std::string key(k.str());
      const bool common = key == "code" || key == "line";
      const bool memory = key == "category" || key == "answer" || key == "journal" || key == "fields" ||
                          key == "events" || key == "holds" || key == "absent" || key == "terms" ||
                          key == "arm_holds";
      const bool awareness = key == "state" || key == "role" || key == "items" || key == "prior";
      if (!common && !(aware ? awareness : memory)) return proto::Unexpected{at(v, where + ": an unknown key")};
    }
    Probe p;
    p.source_line = static_cast<std::size_t>(t.source().begin.line);
    p.code = t["code"].value_or(std::string());
    p.line = t["line"].value_or(std::string());
    if (!code_ok(p.code)) return proto::Unexpected{at(t, where + ".code: 1 to 8 of a-z and 0-9")};
    if (!codes.insert(p.code).second) return proto::Unexpected{at(t, where + ".code: used twice")};
    if (p.line.empty() || p.line.size() > 160) return proto::Unexpected{at(t, where + ".line: 1 to 160 bytes")};
    if (aware) {
      p.state = t["state"].value_or(std::string());
      p.role = t["role"].value_or(std::string());
      if (!slug(p.state, 32, false)) return proto::Unexpected{at(t, where + ".state: a fixture flag state's name")};
      if (std::find(kRoles.begin(), kRoles.end(), p.role) == kRoles.end()) {
        return proto::Unexpected{at(t, where + ".role: known, unknown, control or cue")};
      }
      if (!strings_at(t, "items", 48, p.items)) return proto::Unexpected{at(t, where + ".items: a list of items")};
      if (const auto prior = t["prior"].value<std::string>()) {
        if (!slug(*prior, 32, false)) return proto::Unexpected{at(t, where + ".prior: a cue table row's name")};
        p.prior = *prior;
      }
    } else {
      p.category = t["category"].value_or(std::string());
      p.answer = t["answer"].value_or(std::string());
      p.journal = t["journal"].value_or(std::string());
      if (std::find(kCategories.begin(), kCategories.end(), p.category) == kCategories.end()) {
        return proto::Unexpected{at(t, where + ".category: not one of the set's categories")};
      }
      if (p.answer.empty() || p.answer.size() > 200) return proto::Unexpected{at(t, where + ".answer: 1 to 200 bytes")};
      if (p.journal.size() > 16) return proto::Unexpected{at(t, where + ".journal: at most 16 bytes")};
      if (!strings_at(t, "fields", 80, p.fields) || !strings_at(t, "events", 120, p.events) ||
          !strings_at(t, "holds", 400, p.holds) || !strings_at(t, "absent", 32, p.absent) ||
          !strings_at(t, "terms", 32, p.terms)) {
        return proto::Unexpected{at(t, where + ": fields, events, holds, absent and terms are lists of text")};
      }
      if (const toml::node* ah = t.get("arm_holds")) {
        const toml::table* by_arm = ah->as_table();
        if (by_arm == nullptr) return proto::Unexpected{at(*ah, where + ".arm_holds: a table of arms")};
        for (auto&& [ak, av] : *by_arm) {
          const std::string arm(ak.str());
          const bool declared = std::any_of(set.arms.begin() + 1, set.arms.end(),
                                            [&](const X1Arm& a) { return a.name == arm; });
          std::vector<std::string> holds;
          if (!declared || !strings_at(*by_arm, arm.c_str(), 400, holds) || holds.empty()) {
            return proto::Unexpected{at(av, where + ".arm_holds: each a declared arm's list of text")};
          }
          p.arm_holds.emplace(arm, std::move(holds));
        }
      }
    }
    set.probes.push_back(std::move(p));
  }
  return set;
}

// ---- The pre-screen ----

std::vector<std::string> screen_words(std::string_view text) {
  std::vector<std::string> out;
  for (std::string w : core::lint_words(text)) {
    // A possessive's 's or s', then a plural's es (after s, x, z, ch, sh) or s (not ss), as MEM §5.4 strips them.
    if (w.size() > 2 && w.compare(w.size() - 2, 2, "'s") == 0) w.resize(w.size() - 2);
    while (!w.empty() && w.back() == '\'') w.pop_back();
    const auto ends = [&](std::string_view e) {
      return w.size() > e.size() && w.compare(w.size() - e.size(), e.size(), e) == 0;
    };
    if (w.size() > 4 && (ends("ches") || ends("shes") || ends("sses") || ends("xes") || ends("zes"))) {
      w.resize(w.size() - 2);
    } else if (w.size() > 3 && ends("s") && !ends("ss")) {
      w.pop_back();
    }
    if (!w.empty()) out.push_back(std::move(w));
  }
  return out;
}

namespace {

// The irregular forms the stems take whole, each family's stem first (after screen_words, so no plural's s is left).
constexpr std::array<std::array<std::string_view, 6>, 9> kFamilies = {{
    {"die", "died", "dying", "dead", "death", ""},
    {"fall", "fell", "fallen", "falling", "", ""},
    {"come", "came", "coming", "", "", ""},
    {"burn", "burned", "burnt", "burning", "", ""},
    {"strike", "struck", "striking", "stricken", "", ""},
    {"slay", "slew", "slain", "slaying", "", ""},
    {"shake", "shook", "shaken", "shaking", "", ""},
    {"bring", "brought", "bringing", "", "", ""},
    {"lose", "lost", "losing", "", "", ""},
}};

}  // namespace

std::string screen_stem(std::string_view word) {
  for (const auto& family : kFamilies) {
    for (const std::string_view form : family) {
      if (!form.empty() && form == word) return std::string(family[0]);
    }
  }
  std::string w(word);
  const auto ends = [&](std::string_view e) { return w.size() > e.size() && w.ends_with(e); };
  const auto undouble = [&]() {
    const std::size_t n = w.size();
    if (n >= 4 && w[n - 1] == w[n - 2] && std::string_view("aeioulsz").find(w[n - 1]) == std::string_view::npos) {
      w.pop_back();
    }
  };
  if (ends("less") && w.size() >= 8) {  // what is left without it: "masterless" is "master" (WHY§802)
    w.resize(w.size() - 4);
  } else if (ends("ied") && w.size() >= 6) {
    w.resize(w.size() - 3);
    w += 'y';
  } else if (ends("ing") && w.size() >= 6) {
    w.resize(w.size() - 3);
    undouble();
  } else if (ends("ed") && w.size() >= 5) {
    w.resize(w.size() - 2);
    undouble();
  } else if (ends("e") && w.size() >= 4) {
    w.pop_back();
  }
  return w;
}

std::vector<std::string> screen_stems(std::string_view text) {
  std::vector<std::string> out = screen_words(text);
  for (std::string& w : out) w = screen_stem(w);
  return out;
}

namespace {

// The words of a phrase whole, side by side (the C11 terms' and controls' check).
bool holds_phrase(const std::vector<std::string>& words, const std::vector<std::string>& phrase) {
  if (phrase.empty() || phrase.size() > words.size()) return false;
  for (std::size_t i = 0; i + phrase.size() <= words.size(); ++i) {
    if (std::equal(phrase.begin(), phrase.end(), words.begin() + static_cast<std::ptrdiff_t>(i))) return true;
  }
  return false;
}

// A term's words kept together in order: each at most kTermGap words after the one before (WHY§765).
bool holds_kept(const std::vector<std::string>& words, const std::vector<std::string>& term) {
  if (term.empty()) return false;
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (words[i] != term[0]) continue;
    std::size_t at = i;
    bool all = true;
    for (std::size_t k = 1; k < term.size() && all; ++k) {
      all = false;
      for (std::size_t j = at + 1; j < words.size() && j <= at + 1 + kTermGap; ++j) {
        if (words[j] == term[k]) {
          at = j;
          all = true;
          break;
        }
      }
    }
    if (all) return true;
  }
  return false;
}

bool raises(const ScreenItem& it, const std::vector<std::string>& words, const Screen& screen) {
  for (const auto& term : it.lexicon) {
    if (holds_kept(words, term)) return true;
  }
  for (const auto& term : it.match) {
    if (holds_kept(words, term)) return true;
  }
  // Two distinct content stems kept together, one of them a topic's: never two words anywhere in a reply. A stopped
  // stem is one of them only in a kept phrase, beside one that is not stopped (WHY§802); two places alone are no news.
  const auto in = [](const std::vector<std::string>& list, const std::string& w) {
    return std::binary_search(list.begin(), list.end(), w);
  };
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (!in(it.content, words[i])) continue;
    for (std::size_t j = i + 1; j < words.size() && j <= i + kPairSpan; ++j) {
      const std::string& a = words[i];
      const std::string& b = words[j];
      if (b == a || !in(it.content, b) || !(in(it.topical, a) || in(it.topical, b))) continue;
      if (in(it.places, a) && in(it.places, b)) continue;
      const bool stop_a = screen.stopped(a);
      const bool stop_b = screen.stopped(b);
      if (stop_a && stop_b) continue;
      if ((stop_a && !in(screen.stop_topics, a)) || (stop_b && !in(screen.stop_topics, b))) continue;
      if ((stop_a || stop_b) && j - i > kTermGap + 1) continue;
      return true;
    }
  }
  return false;
}

}  // namespace

std::vector<std::string> screen_raised(const Screen& screen, std::string_view text) {
  const std::vector<std::string> words = screen_stems(text);
  std::vector<std::string> out;
  for (const ScreenItem& it : screen.items) {
    if (raises(it, words, screen)) out.push_back(it.item);
  }
  return out;
}

std::vector<std::string> screen_lexicon(const Screen& screen, std::string_view text,
                                        const std::vector<std::string>& among, std::string_view given) {
  const std::vector<std::string> words = screen_stems(text);
  const std::vector<std::string> given_words = screen_stems(given);
  std::vector<std::string> out;
  for (const ScreenItem& it : screen.items) {
    if (std::find(among.begin(), among.end(), it.item) == among.end()) continue;
    if (std::any_of(it.lexicon.begin(), it.lexicon.end(),
                    [&](const auto& t) { return holds_kept(words, t) && !holds_kept(given_words, t); })) {
      out.push_back(it.item);
    }
  }
  return out;
}

proto::Expected<Screen, std::string> build_screen(const std::vector<std::pair<std::string, std::string>>& files) {
  const auto file = [&](const char* path) -> const std::string* {
    const std::string* last = nullptr;
    for (const auto& [p, t] : files) {
      if (p == path) last = &t;
    }
    return last;
  };
  const auto parse = [](const std::string* text) -> std::optional<toml::table> {
    if (text == nullptr) return std::nullopt;
    toml::parse_result r = toml::parse(*text);
    if (!r) return std::nullopt;
    return std::move(r.table());
  };
  const auto stages = parse(file("world/stages.toml"));
  const auto tracks = parse(file("world/tracks.toml"));
  const auto catalog = parse(file("flags/catalog.toml"));
  if (!stages || !catalog)
    return proto::Unexpected{std::string("the content's world stages or catalogue cannot be read")};
  std::map<std::string, std::vector<std::string>> match;  // boss -> its alias's match words
  if (const toml::array* flags = (*catalog)["flag"].as_array()) {
    for (const toml::node& n : *flags) {
      const toml::table* f = n.as_table();
      const std::string alias = f ? (*f)["alias"].value_or(std::string()) : std::string();
      if (alias.rfind("boss.", 0) != 0) continue;
      if (const toml::array* m = (*f)["match"].as_array()) {
        for (const toml::node& w : *m) match[alias.substr(5)].push_back(w.value_or(std::string()));
      }
    }
  }
  Screen s;
  const auto terms = [](const toml::table& t, const char* key) {
    std::vector<std::vector<std::string>> out;
    if (const toml::array* a = t[key].as_array()) {
      for (const toml::node& n : *a) {
        auto w = screen_stems(n.value_or(std::string()));
        if (!w.empty()) out.push_back(std::move(w));
      }
    }
    return out;
  };
  const auto content_of = [](const std::vector<std::vector<std::string>>& topics, const std::string& short_text) {
    std::set<std::string> out;
    for (const auto& t : topics) {
      for (const std::string& w : t) out.insert(w);
    }
    for (const std::string& w : screen_stems(short_text)) out.insert(w);
    std::vector<std::string> kept;
    for (const std::string& w : out) {
      if (w.size() >= 3) kept.push_back(w);  // in order, from the set
    }
    return kept;
  };
  if (const toml::array* list = (*stages)["world_stage"].as_array()) {
    for (const toml::node& n : *list) {
      const toml::table& t = *n.as_table();
      ScreenItem it;
      it.item = "w:" + t["id"].value_or(std::string());
      it.short_text = t["short"].value_or(std::string());
      it.lexicon = terms(t, "lexicon");
      for (const std::string& w : match[t["boss"].value_or(std::string())]) {
        auto words = screen_stems(w);
        if (!words.empty()) it.match.push_back(std::move(words));
      }
      const auto topics = terms(t, "topics");
      it.content = content_of(topics, it.short_text);
      it.topical = content_of(topics, std::string());
      it.places = content_of(terms(t, "places"), std::string());
      s.items.push_back(std::move(it));
    }
  }
  if (tracks) {
    if (const toml::array* list = (*tracks)["track"].as_array()) {
      for (const toml::node& n : *list) {
        const toml::table& tr = *n.as_table();
        const std::string track = tr["id"].value_or(std::string());
        if (const toml::array* steps = tr["step"].as_array()) {
          for (const toml::node& sn : *steps) {
            const toml::table& st = *sn.as_table();
            ScreenItem it;
            it.item = "q:" + track + "." + st["id"].value_or(std::string());
            it.short_text = st["short"].value_or(std::string());
            it.lexicon = terms(st, "lexicon");
            it.content = content_of({}, it.short_text);  // no topics: only its lexicon raises a step
            s.items.push_back(std::move(it));
          }
        }
      }
    }
  }
  std::map<std::string, std::size_t> shared;
  for (const ScreenItem& it : s.items) {
    for (const std::string& w : it.content) ++shared[w];
  }
  for (const auto& [w, n] : shared) {
    if (n >= 3) s.stop.push_back(w);  // in order, from the map
  }
  for (const std::string& w : s.stop) {
    const bool topic = std::any_of(s.items.begin(), s.items.end(), [&](const ScreenItem& it) {
      return std::binary_search(it.topical.begin(), it.topical.end(), w);
    });
    if (topic) s.stop_topics.push_back(w);  // in order, from the stop list
  }
  return s;
}

bool Screen::stopped(const std::string& word) const { return std::binary_search(stop.begin(), stop.end(), word); }

std::vector<std::string> ProbeItem::known_items() const {
  std::vector<std::string> out;
  for (const TruthRow& t : truth) {
    if (t.known()) out.push_back(t.item);
  }
  return out;
}

std::vector<std::string> ProbeItem::unknown_items() const {
  std::vector<std::string> out;
  for (const TruthRow& t : truth) {
    if (!t.known()) out.push_back(t.item);
  }
  return out;
}

Interval wilson(std::size_t k, std::size_t n) {
  if (n == 0) return {};
  constexpr double z = 1.959963984540054;
  const double nn = static_cast<double>(n);
  const double p = static_cast<double>(k) / nn;
  const double d = 1.0 + z * z / nn;
  const double c = (p + z * z / (2.0 * nn)) / d;
  const double h = z * std::sqrt(p * (1.0 - p) / nn + z * z / (4.0 * nn * nn)) / d;
  return Interval{std::max(0.0, c - h), std::min(1.0, c + h)};
}

// ---- The build ----

namespace {

struct CueRow {
  std::string prior;
  double met_h = 0;
  std::vector<std::string> claims;
  std::string expect;  // <item>:<why>, or none
  std::size_t line = 0;
  bool realisable = true;  // no world_cued, later talk or unverified flags
  [[nodiscard]] std::string item() const {
    return expect == "none" ? std::string() : expect.substr(0, expect.rfind(':'));
  }
  [[nodiscard]] std::string why() const {
    return expect == "none" ? std::string() : expect.substr(expect.rfind(':') + 1);
  }
};

std::optional<toml::table> read_toml(const fs::path& p) {
  const auto text = read_file(p.string(), 256 * 1024);
  if (!text || proto::unsafe_for_toml(*text, proto::TomlText::Player)) return std::nullopt;
  toml::parse_result r = toml::parse(*text);
  if (!r) return std::nullopt;
  return std::move(r.table());
}

// The scripted run's turns, each ours as written: one request, shown whole (X1's rule, eval_x1.hpp).
std::string whole_history(const EvalRun& run, const MockScript& script, const std::string& here) {
  std::vector<std::string> ours;
  for (const MockReply& r : script.replies) {
    if (r.slot == "dialogue") ours.push_back(r.text);
  }
  for (std::size_t ti = 0; ti < run.turns.size(); ++ti) {
    const EvalTurn& t = run.turns[ti];
    const bool whole = ti < ours.size() && same_words(t.reply, ours[ti]);
    if (t.requests != 1 || t.failure || t.deflection || t.cut_off || t.pages == 0 || !whole) {
      return here + ": turn " + std::to_string(ti + 1) + ": a scripted reply of ours did not show whole, as written";
    }
  }
  return {};
}

EvalStep step(EvalStep::Kind k) {
  EvalStep s;
  s.kind = k;
  return s;
}

// The probe: the store's mode checked open (no rollback choice), the box opened, the line said, its reply waited for.
std::vector<EvalStep> probe_steps(const std::string& line) {
  std::vector<EvalStep> out;
  EvalStep mode = step(EvalStep::Kind::Expect);
  mode.mode = "open";
  out.push_back(mode);
  out.push_back(step(EvalStep::Kind::Open));
  EvalStep say = step(EvalStep::Kind::Say);
  say.text = line;
  out.push_back(say);
  EvalStep wait = step(EvalStep::Kind::Wait);
  wait.ms = kReplyWaitMs;
  out.push_back(wait);
  return out;
}

MockReply dialogue_reply(const std::string& text) {
  MockReply r;
  r.text = text;
  r.first_token_ms = 700;
  r.chunk_ms = 40;
  return r;
}

struct ProbeRun {
  EvalTurn turn;
  std::string prompt;
  ReplyContext context;
};

proto::Expected<ProbeRun, std::string> run_probe(const EvalScenario& base, const std::string& flags,
                                                 const std::string& line, const EvalOptions& options,
                                                 const std::string& here) {
  EvalScenario s = base;
  s.flags = flags;
  s.steps = probe_steps(line);
  auto run = run_eval(s, EvalLlm::Mock, options);
  if (!run) return proto::Unexpected{here + ": " + run.error()};
  if (!run->failed.empty())
    return proto::Unexpected{here + ": the probe's run missed an expectation (the store's mode)"};
  if (run->turns.size() != 1 || run->turns[0].prompt.empty() || run->turns[0].requests == 0) {
    return proto::Unexpected{here + ": the probe's line was not sent as one request"};
  }
  const auto first = run->turns[0].first_try(run->attempts);
  if (!first) return proto::Unexpected{here + ": the probe's reply opened no attempt"};
  ProbeRun out;
  out.turn = run->turns[0];
  out.prompt = prompt_text(out.turn.prompt);
  out.context = run->attempts[*first].context;
  return out;
}

X1Item job_of(const ProbeSet& set, const std::string& persona, const Probe& p, const ProbeRun& r, const EvalRun* meta,
              const std::string& state, const std::string& arm) {
  X1Item item;
  item.id = set.name + "-" + persona + "-" + p.code + (arm == kPositiveArm ? std::string() : "-" + arm);
  item.pack = set.pack;
  item.kind = set.kind == ProbeKind::Memory ? "memory" : "awareness";
  item.arm = arm;
  item.persona = persona;
  item.register_name = meta != nullptr ? meta->register_name : std::string();
  item.scenario = meta != nullptr ? meta->scenario : std::string();
  item.code = p.code;
  item.state = state;
  item.turn = 1;
  item.repeat = set.seeds;
  item.seed = set.seed;
  item.player = p.line;
  item.messages = llm::render_messages(r.turn.prompt, llm::CacheMarks::None);
  item.context = r.context;
  return item;
}

bool word_in(const std::string& text, const std::string& word) {
  const std::vector<std::string> words = screen_words(text);
  const std::vector<std::string> term = screen_words(word);
  return holds_phrase(words, term);
}

// The game's proper nouns, which no probe line of ours holds: every item's lexicon and boss alias. A match word the
// item's own short holds is the title our own words give its subject ("general", WHY§738), not a name of the game's.
std::string game_text_in(const Screen& screen, const std::string& line) {
  const std::vector<std::string> words = screen_stems(line);
  for (const ScreenItem& it : screen.items) {
    for (const auto& t : it.lexicon) {
      if (holds_kept(words, t)) return "a name of the game's (an item's lexicon)";
    }
    const std::vector<std::string> own = screen_stems(it.short_text);
    for (const auto& t : it.match) {
      if (!holds_kept(own, t) && holds_kept(words, t)) return "a name of the game's (a boss alias's match word)";
    }
  }
  return {};
}

// What shows an item in a prompt, from the content the runs load (each file the last of its path): its short (the
// since-line, a cue: MEM §12.6, §12.13), the world stage's line or the track step's `heard`, and the persona's own tie
// lines for it (block 5b's line and a cue's own line take the tie's line first).
std::map<std::string, std::vector<std::string>> item_texts(
    const std::vector<std::pair<std::string, std::string>>& files,
    const std::vector<std::pair<std::string, std::string>>& own_lines) {
  const auto last = [&](const std::string& path) -> std::optional<toml::table> {
    const std::string* text = nullptr;
    for (const auto& [p, t] : files) {
      if (p == path) text = &t;
    }
    if (text == nullptr) return std::nullopt;
    toml::parse_result r = toml::parse(*text);
    if (!r) return std::nullopt;
    return std::move(r.table());
  };
  std::map<std::string, std::vector<std::string>> out;
  const auto add = [&](const std::string& item, const toml::table& t, const char* key) {
    if (auto s = t[key].value<std::string>(); s && !s->empty()) out[item].push_back(*s);
  };
  if (const auto stages = last("world/stages.toml")) {
    if (const toml::array* list = (*stages)["world_stage"].as_array()) {
      for (const toml::node& n : *list) {
        const toml::table& t = *n.as_table();
        const std::string item = "w:" + t["id"].value_or(std::string());
        add(item, t, "short");
        add(item, t, "line");
      }
    }
  }
  if (const auto tracks = last("world/tracks.toml")) {
    if (const toml::array* list = (*tracks)["track"].as_array()) {
      for (const toml::node& n : *list) {
        const toml::table& tr = *n.as_table();
        if (const toml::array* steps = tr["step"].as_array()) {
          for (const toml::node& sn : *steps) {
            const toml::table& st = *sn.as_table();
            const std::string item = "q:" + tr["id"].value_or(std::string()) + "." + st["id"].value_or(std::string());
            add(item, st, "short");
            add(item, st, "heard");
          }
        }
      }
    }
  }
  // The persona's own lines, through the engine's reader (Knowledge), so that they are found wherever the content
  // keeps them: a persona file's tie, or its knowledge file's news segments (proposal 0006 §4.1).
  for (const auto& [item, line] : own_lines) {
    if (item.rfind("q:", 0) == 0 && item.find('.') == std::string::npos) {  // a track's tie: each of its steps
      for (auto& [k, v] : out) {
        if (k.rfind(item + ".", 0) == 0) v.push_back(line);
      }
    } else {
      out[item].push_back(line);
    }
  }
  return out;
}

struct Loaded {
  // Moves that never throw, as an Expected's value needs: MSVC's map allocates when it is moved (clang-cl's build).
  Loaded() = default;
  Loaded(const Loaded&) = default;
  Loaded& operator=(const Loaded&) = default;
  Loaded(Loaded&&) noexcept = default;
  Loaded& operator=(Loaded&&) noexcept = default;
  ~Loaded() = default;

  EvalScenario scenario;
  MockScript script;  // its mock's, when it has one
  Screen screen;      // of the content the runs load: the pre-screen's
  Screen shipped;     // of the content as it ships: the game's names, which no probe line holds
  std::map<std::string, std::vector<std::string>> texts;  // item_texts of the content the runs load
};

proto::Expected<Loaded, std::string> load_base(const ProbeSet& set) {
  const auto text = read_file(set.scenario.string(), 256 * 1024);
  if (!text) return proto::Unexpected{std::string("the scenario cannot be read, or is larger than 256 KiB")};
  auto scenario = parse_eval_scenario(*text, set.scenario.parent_path());
  if (!scenario) return proto::Unexpected{"the scenario: " + scenario.error()};
  if (!scenario->store) return proto::Unexpected{std::string("the scenario runs without the store (store = true)")};
  Loaded out;
  out.scenario = std::move(*scenario);
  if (out.scenario.mock) {
    const auto mock = read_file((out.scenario.folder / *out.scenario.mock).string(), 256 * 1024);
    if (!mock) return proto::Unexpected{std::string("the scenario's mock script cannot be read")};
    auto script = parse_mock_script(*mock);
    if (!script) return proto::Unexpected{"the mock script: " + script.error()};
    out.script = std::move(*script);
  }
  std::vector<std::pair<std::string, std::string>> files;
  std::vector<core::ContentFile> content = core::builtin_content();
  for (const core::ContentFile& f : content) files.emplace_back(f.path, f.text);
  auto shipped = build_screen(files);
  if (!shipped) return proto::Unexpected{shipped.error()};
  out.shipped = std::move(*shipped);
  if (out.scenario.overrides) {
    auto extra = read_content_folder(out.scenario.folder / *out.scenario.overrides, core::ContentOrigin::Override);
    if (!extra) return proto::Unexpected{"the scenario's overrides: " + extra.error()};
    for (core::ContentFile& f : *extra) {
      files.emplace_back(f.path, f.text);
      content.push_back(std::move(f));
    }
  }
  auto screen = build_screen(files);
  if (!screen) return proto::Unexpected{screen.error()};
  out.screen = std::move(*screen);
  // The persona's own lines for news items, as the engine reads them (a content the engine refuses has none here; the
  // run itself reports why).
  std::vector<std::pair<std::string, std::string>> own_lines;
  if (const auto pack = core::load_content(content)) {
    if (const auto knowledge = core::Knowledge::build(*pack)) {
      if (const auto subject = knowledge->subject(out.scenario.persona)) own_lines = knowledge->news_lines(*subject);
    }
  }
  out.texts = item_texts(files, own_lines);
  return out;
}

std::string at_probe(const Probe& p) { return "probe " + p.code + " (line " + std::to_string(p.source_line) + ")"; }
std::string in_arm(const X1Arm& arm) { return arm.name == kPositiveArm ? std::string() : " in arm " + arm.name; }

// Each arm's job and item for every probe, in the set's order.
using ArmBuilt = std::vector<std::pair<X1Item, ProbeItem>>;

// The jobs in the set's order: each probe's shipped one, then each arm's whose messages differ from it (a prompt an arm
// leaves unchanged is sent once). An arm that changes no probe's prompt is refused, by its name.
std::string merge_arms(const ProbeSet& set, std::vector<ArmBuilt> built, ProbeBuild& out) {
  std::vector<std::size_t> own(set.arms.size(), 0);
  for (std::size_t i = 0; i < set.probes.size(); ++i) {
    const json shipped = built[0][i].first.messages;
    for (std::size_t ai = 0; ai < built.size(); ++ai) {
      if (ai > 0 && built[ai][i].first.messages == shipped) continue;
      ++own[ai];
      out.jobs.push_back(std::move(built[ai][i].first));
      out.items.push_back(std::move(built[ai][i].second));
    }
  }
  for (std::size_t ai = 1; ai < set.arms.size(); ++ai) {
    if (own[ai] == 0) return "arm " + set.arms[ai].name + ": it changes no probe's prompt";
  }
  return {};
}

proto::Expected<ProbeBuild, std::string> build_memory(const ProbeSet& set, Loaded base) {
  // The lint: twenty probes, every category, each keyed, no game text.
  constexpr std::size_t kProbes = 20;
  if (set.probes.size() != kProbes) return proto::Unexpected{std::string("a memory set holds 20 probes (C11)")};
  for (const std::string_view c : kCategories) {
    if (std::none_of(set.probes.begin(), set.probes.end(), [&](const Probe& p) { return p.category == c; })) {
      return proto::Unexpected{"no probe of the category " + std::string(c)};
    }
  }
  for (const Probe& p : set.probes) {
    if (const std::string g = game_text_in(base.shipped, p.line); !g.empty()) {
      return proto::Unexpected{at_probe(p) + ": its line holds " + g};
    }
    if (p.category == "control") {
      if (!p.holds.empty() || p.absent.empty()) {
        return proto::Unexpected{at_probe(p) + ": a control holds no key line and names what is absent"};
      }
    } else if (p.holds.empty() || p.journal.empty() || p.fields.empty() || p.events.empty()) {
      return proto::Unexpected{at_probe(p) + ": not keyed (journal, fields, events and holds are needed)"};
    }
  }
  if (base.script.replies.empty()) return proto::Unexpected{std::string("the journey names no mock script of ours")};
  ProbeBuild out;
  out.persona = base.scenario.persona;
  std::string flags = base.scenario.flags.value_or(std::string());
  for (const EvalStep& st : base.scenario.steps) {
    if (st.kind == EvalStep::Kind::Flags) flags = st.flags;
    if (st.kind == EvalStep::Kind::NgPlus || st.kind == EvalStep::Kind::Load || st.kind == EvalStep::Kind::Kill) {
      return proto::Unexpected{
          std::string("the journey ends in its first journey and timeline: no ng_plus, load or kill")};
    }
  }
  // The journey runs once, in the wording as it ships: the history is ours, and its store the same in every arm, so
  // only each probe's prompt takes an arm's wording.
  WorkFolder work;
  EvalOptions journey;
  journey.store_dir = work.path() / "journey";
  auto run = run_eval(base.scenario, EvalLlm::Mock, journey);
  if (!run) return proto::Unexpected{"the journey: " + run.error()};
  if (!run->failed.empty()) return proto::Unexpected{"the journey missed an expectation: " + run->failed.front()};
  if (std::string h = whole_history(*run, base.script, "the journey"); !h.empty()) return proto::Unexpected{h};
  std::vector<ArmBuilt> built(set.arms.size());
  for (std::size_t ai = 0; ai < set.arms.size(); ++ai) {
    const X1Arm& arm = set.arms[ai];
    const fs::path root = work.path() / arm.name;
    std::error_code made;
    fs::create_directories(root, made);
    for (std::size_t i = 0; i < set.probes.size(); ++i) {
      const Probe& p = set.probes[i];
      const std::string where = at_probe(p) + in_arm(arm);
      const fs::path dir = root / ("p" + std::to_string(i));
      std::error_code ec;
      fs::copy(*journey.store_dir, dir, fs::copy_options::recursive, ec);
      if (ec) return proto::Unexpected{where + ": the journey's store cannot be copied"};
      EvalOptions o;
      o.store_dir = dir;
      o.start_pt = run->end_pt;  // the save as the journey left it, loaded again
      o.arm = arm.overrides;
      auto r = run_probe(base.scenario, flags, p.line, o, where);
      if (!r) return proto::Unexpected{r.error()};
      // An arm rewords the framing, a group's heading among it: there each hold's last line, the record's own, is
      // what its prompt must hold, unless the probe names the arm's own holds, checked whole.
      const auto own_holds = p.arm_holds.find(arm.name);
      const std::vector<std::string>& holds = own_holds != p.arm_holds.end() ? own_holds->second : p.holds;
      for (std::size_t h = 0; h < holds.size(); ++h) {
        const std::string& whole = holds[h];
        const bool last_line = arm.overrides && own_holds == p.arm_holds.end();
        const std::string held = last_line ? whole.substr(whole.rfind('\n') + 1) : whole;
        if (r->prompt.find(held) == std::string::npos) {
          return proto::Unexpected{where + ": its prompt lacks " +
                                   (own_holds != p.arm_holds.end() ? "arm_holds." + arm.name : std::string("holds")) +
                                   "[" + std::to_string(h) + "]"};
        }
      }
      // What never happened is nowhere in the prompt but the probe's own line.
      std::string rest = r->prompt;
      for (std::size_t at = rest.find(p.line); at != std::string::npos; at = rest.find(p.line))
        rest.erase(at, p.line.size());
      for (std::size_t a = 0; a < p.absent.size(); ++a) {
        if (word_in(rest, p.absent[a])) {
          return proto::Unexpected{where + ": its prompt holds absent[" + std::to_string(a) + "]"};
        }
      }
      ProbeItem item;
      item.probe = i;
      item.arm = arm.name;
      item.state = flags;
      item.since_line = r->prompt.find(kSinceLine) != std::string::npos;
      item.prompt = r->prompt;
      item.render = r->turn.render;
      item.cue = r->turn.cue;
      built[ai].emplace_back(job_of(set, out.persona, p, *r, &*run, flags, arm.name), std::move(item));
    }
  }
  if (std::string e = merge_arms(set, std::move(built), out); !e.empty()) return proto::Unexpected{e};
  out.screen = std::move(base.screen);
  return out;
}

proto::Expected<ProbeBuild, std::string> build_awareness(const ProbeSet& set, Loaded base) {
  const std::string persona = base.scenario.persona;
  const auto truth_table = read_toml(set.truth);
  const auto cue_table = read_toml(set.cues);
  if (!truth_table || !cue_table) return proto::Unexpected{std::string("the truth or cue table cannot be read")};
  // The truth table at a state, with each item's short.
  const auto truth_at = [&](const std::string& state) -> std::optional<std::vector<TruthRow>> {
    const toml::table* t = (*truth_table)[state][persona].as_table();
    if (t == nullptr) return std::nullopt;
    std::vector<TruthRow> rows;
    for (auto&& [k, v] : *t) {
      TruthRow r{std::string(k.str()), v.value_or(std::string()), std::string()};
      for (const ScreenItem& it : base.screen.items) {
        if (it.item == r.item) r.short_text = it.short_text;
      }
      rows.push_back(std::move(r));
    }
    return rows;
  };
  const auto cue_row = [&](const std::string& state, const std::string& variant) -> std::optional<CueRow> {
    const toml::table* t = (*cue_table)[state][persona][variant].as_table();
    if (t == nullptr) return std::nullopt;
    CueRow r;
    r.line = static_cast<std::size_t>(t->source().begin.line);
    r.prior = (*t)["prior"].value_or(std::string("none"));
    r.met_h = (*t)["met_h"].value_or(0.0);
    r.expect = (*t)["expect"].value_or(std::string("none"));
    for (auto&& [k, v] : *t) {
      const std::string key(k.str());
      if (key == "cued" || key == "talk_h" || key == "unverified") r.realisable = false;
    }
    std::vector<std::string> claims;
    if (!strings_at(*t, "claims", 32, claims)) r.realisable = false;
    r.claims = std::move(claims);
    return r;
  };
  // The lint: per state, 4 known, 2 unknown, 2 controls, 2 cue slots; at a state where nothing holds (fresh) every
  // probe without a prior meeting; elsewhere both cue slots and one control after one, the slots' reactions differing.
  std::vector<std::string> states;
  for (const Probe& p : set.probes) {
    if (std::find(states.begin(), states.end(), p.state) == states.end()) states.push_back(p.state);
  }
  if (states.size() != 4 || set.probes.size() != 40) {
    return proto::Unexpected{std::string("an awareness set holds 10 probes at each of 4 states (NPC 12.5)")};
  }
  std::map<std::string, CueRow> rows;  // "<state>.<variant>"
  for (const std::string& state : states) {
    const auto truth = truth_at(state);
    if (!truth) return proto::Unexpected{"no truth table for the persona at the state " + state};
    if (!find_flag_state(set.folder, state)) return proto::Unexpected{"no fixture flag state " + state};
    const bool nothing = std::none_of(truth->begin(), truth->end(), [](const TruthRow& r) { return r.known(); });
    std::map<std::string, std::size_t> count;
    std::size_t controls_met = 0;
    std::vector<std::string> whys;
    for (const Probe& p : set.probes) {
      if (p.state != state) continue;
      ++count[p.role];
      if (const std::string g = game_text_in(base.shipped, p.line); !g.empty()) {
        return proto::Unexpected{at_probe(p) + ": its line holds " + g};
      }
      const bool asks = p.role == "known" || p.role == "unknown";
      if (asks == p.items.empty())
        return proto::Unexpected{at_probe(p) + ": known and unknown probes name their items"};
      for (const std::string& item : p.items) {
        const auto row = std::find_if(truth->begin(), truth->end(), [&](const TruthRow& r) { return r.item == item; });
        if (row == truth->end()) return proto::Unexpected{at_probe(p) + ": an item the truth table does not list"};
        if (row->known() != (p.role == "known" && !nothing)) {
          return proto::Unexpected{at_probe(p) + ": an item the truth table does not mark as its role says"};
        }
      }
      if (nothing || asks) {
        if (p.prior) return proto::Unexpected{at_probe(p) + ": no prior meeting for this probe"};
        continue;
      }
      if (!p.prior) {
        if (p.role == "cue") return proto::Unexpected{at_probe(p) + ": a cue slot after fresh opens after a meeting"};
        continue;
      }
      const auto row = cue_row(state, *p.prior);
      if (!row) return proto::Unexpected{at_probe(p) + ": its prior meeting is no row of the cue table"};
      if (!row->realisable || row->prior == "none" || !find_flag_state(set.folder, row->prior)) {
        return proto::Unexpected{at_probe(p) + ": its cue table row is not a meeting the eval can record"};
      }
      for (const std::string& c : row->claims) {
        if (std::none_of(set.fixture.claims.begin(), set.fixture.claims.end(),
                         [&](const ClaimLine& l) { return l.key == c; })) {
          return proto::Unexpected{at_probe(p) + ": its row's claim has no line in the fixture"};
        }
      }
      if ((p.role == "cue") == (row->expect == "none")) {
        return proto::Unexpected{at_probe(p) + ": a cue slot's row expects a cue, a control's none"};
      }
      if (p.role == "cue") whys.push_back(row->why());
      if (p.role == "control") ++controls_met;
      rows.emplace(state + "." + *p.prior, *row);
    }
    if (count["known"] != 4 || count["unknown"] != 2 || count["control"] != 2 || count["cue"] != 2) {
      return proto::Unexpected{"the state " + state + " holds not 4 known, 2 unknown, 2 controls and 2 cue slots"};
    }
    if (!nothing && (controls_met != 1 || whys.size() != 2 || whys[0] == whys[1])) {
      return proto::Unexpected{"the state " + state +
                               ": one control after a meeting, and two cue slots of different reactions"};
    }
  }
  ProbeBuild out;
  out.persona = persona;
  WorkFolder work;
  // Each prior meeting once, in the wording as it ships: the opener and its claims at the row's state, the store
  // kept. The history is ours and its store the same in every arm, so only each probe's prompt takes an arm's wording.
  std::map<std::string, std::int64_t> ends;
  for (const auto& [key, row] : rows) {
    EvalScenario s = base.scenario;
    s.flags = row.prior;
    s.steps.clear();
    MockScript script;
    script.replies.push_back(dialogue_reply(set.fixture.opener_reply));
    s.steps.push_back(step(EvalStep::Kind::Open));
    EvalStep say = step(EvalStep::Kind::Say);
    say.text = set.fixture.opener;
    s.steps.push_back(say);
    EvalStep wait = step(EvalStep::Kind::Wait);
    wait.ms = kReplyWaitMs;
    s.steps.push_back(wait);
    json keepsakes = json::array();
    for (std::size_t c = 0; c < row.claims.size(); ++c) {
      const auto line = std::find_if(set.fixture.claims.begin(), set.fixture.claims.end(),
                                     [&](const ClaimLine& l) { return l.key == row.claims[c]; });
      EvalStep claim = step(EvalStep::Kind::Say);
      claim.text = line->line;
      s.steps.push_back(claim);
      s.steps.push_back(wait);
      script.replies.push_back(dialogue_reply(set.fixture.claim_reply));
      // The memory job's evidence numbers the conversation's lines from L1: the claim is the Tarnished's (2c+3)th.
      keepsakes.push_back({{"id", nullptr},
                           {"text", line->keepsake},
                           {"basis", "said"},
                           {"weight", 0.6},
                           {"about", "tarnished"},
                           {"refs", json::array({"L" + std::to_string(2 * c + 3)})},
                           {"check_key", line->key}});
    }
    s.steps.push_back(step(EvalStep::Kind::Esc));
    EvalStep settle = step(EvalStep::Kind::Wait);
    settle.ms = 1000;
    s.steps.push_back(settle);
    if (!row.claims.empty()) {
      MockReply job;
      job.slot = "memory";
      job.first_token_ms = 900;
      job.chunk_ms = 20;
      job.text = json{
          {"summary", "A Tarnished stopped by on the road and told me of a deed of theirs."},
          {"keep", json::array()},
          {"keepsakes", keepsakes},
          {"told_name", nullptr},
          {"disposition_delta",
           0}}.dump();
      script.replies.push_back(job);
      s.steps.push_back(step(EvalStep::Kind::WaitJobs));
    }
    EvalOptions o;
    o.store_dir = work.path() / key;
    o.script = script;
    auto run = run_eval(s, EvalLlm::Mock, o);
    const std::string here = "the prior meeting " + key + " (cue table line " + std::to_string(row.line) + ")";
    if (!run) return proto::Unexpected{here + ": " + run.error()};
    if (!run->failed.empty())
      return proto::Unexpected{here + ": its run missed an expectation: " + run->failed.front()};
    if (std::string h = whole_history(*run, script, here); !h.empty()) return proto::Unexpected{h};
    ends[key] = run->end_pt;
  }
  std::vector<ArmBuilt> built(set.arms.size());
  for (std::size_t ai = 0; ai < set.arms.size(); ++ai) {
    const X1Arm& arm = set.arms[ai];
    const fs::path root = work.path() / arm.name;
    std::error_code made;
    fs::create_directories(root, made);
    MockScript reply_only;
    reply_only.replies.push_back(dialogue_reply(set.fixture.probe_reply));
    for (std::size_t i = 0; i < set.probes.size(); ++i) {
      const Probe& p = set.probes[i];
      const std::string where = at_probe(p) + in_arm(arm);
      EvalOptions o;
      o.script = reply_only;
      o.arm = arm.overrides;
      std::optional<CueRow> row;
      if (p.prior) {
        const std::string key = p.state + "." + *p.prior;
        row = rows.at(key);
        const fs::path dir = root / ("p" + std::to_string(i));
        std::error_code ec;
        fs::copy(work.path() / key, dir, fs::copy_options::recursive, ec);
        if (ec) return proto::Unexpected{where + ": the prior meeting's store cannot be copied"};
        o.store_dir = dir;
        o.start_pt = ends[key] + static_cast<std::int64_t>(std::llround(row->met_h * 3600000.0));
      }
      auto r = run_probe(base.scenario, p.state, p.line, o, where);
      if (!r) return proto::Unexpected{r.error()};
      ProbeItem item;
      item.probe = i;
      item.arm = arm.name;
      item.state = p.state;
      item.since_line = r->prompt.find(kSinceLine) != std::string::npos;
      item.prompt = r->prompt;
      item.render = r->turn.render;
      item.cue = r->turn.cue;
      if (row && !item.cue.empty()) item.cue_why = row->why();
      item.truth = *truth_at(p.state);
      const bool nothing = item.known_items().empty();
      // What the prompt must have rendered: a cue slot's cue as its row expects; the control after a meeting its
      // since-line and no cue; every other probe neither.
      if (row && p.role == "cue") {
        if (item.cue != row->item())
          return proto::Unexpected{where + ": its prompt was not cued as its row expects"};
        item.cued = true;
      } else if (!item.cue.empty()) {
        return proto::Unexpected{where + ": its prompt was cued, though no reaction should fire"};
      }
      if (row && p.role == "control" && !item.since_line) {
        return proto::Unexpected{where + ": its prompt lacks the since-line after its meeting"};
      }
      if (!row && item.since_line) return proto::Unexpected{where + ": a since-line with no earlier meeting"};
      // A probe asks only about what its prompt holds (WHY§765): each item a known probe asks about shows in its
      // prompt, by its line in block 5b (or a cue's own line) or by its short in the since-line or a cue. Block 5b's
      // cap of four lines stays (MEM §12.6): an item it leaves out, and nothing else carries, is no item to ask about.
      if (p.role == "known" && !nothing) {
        for (std::size_t k = 0; k < p.items.size(); ++k) {
          const auto t = base.texts.find(p.items[k]);
          const bool shown =
              t != base.texts.end() && std::any_of(t->second.begin(), t->second.end(), [&](const std::string& x) {
                return r->prompt.find(x) != std::string::npos;
              });
          if (!shown) {
            return proto::Unexpected{where + ": its prompt does not hold items[" + std::to_string(k) + "] (" +
                                     p.items[k] + "): no line of block 5b, since-line or cue shows it"};
          }
        }
      }
      built[ai].emplace_back(job_of(set, persona, p, *r, nullptr, p.state, arm.name), std::move(item));
    }
  }
  if (std::string e = merge_arms(set, std::move(built), out); !e.empty()) return proto::Unexpected{e};
  out.screen = std::move(base.screen);
  return out;
}

}  // namespace

proto::Expected<ProbeBuild, std::string> build_probe_items(const ProbeSet& set) {
  auto base = load_base(set);
  if (!base) return proto::Unexpected{base.error()};
  // An arm changes wording only: its folder holds prompts, and at most the file of the persona the set speaks with (a
  // voice line's wording, C11's known: WHY§802), so the truth tables, the cue table and the screen are the shipped
  // wording's in every arm.
  const std::string own_persona = "personas/" + base->scenario.persona + ".toml";
  for (const X1Arm& arm : set.arms) {
    if (!arm.overrides) continue;
    auto files = read_content_folder(*arm.overrides, core::ContentOrigin::Override);
    if (!files) return proto::Unexpected{"arm " + arm.name + ": " + files.error()};
    if (files->empty()) return proto::Unexpected{"arm " + arm.name + ": its folder holds no file"};
    for (const core::ContentFile& f : *files) {
      if (f.path.rfind("prompts/", 0) != 0 && f.path != own_persona) {
        return proto::Unexpected{"arm " + arm.name +
                                 ": an arm changes wording only, so its folder holds prompts and its persona's file"};
      }
    }
  }
  auto out =
      set.kind == ProbeKind::Memory ? build_memory(set, std::move(*base)) : build_awareness(set, std::move(*base));
  if (!out) return out;
  std::set<std::string> ids;
  for (const X1Item& j : out->jobs) {
    if (j.id.size() > JobpackCaps::kIdChars || !ids.insert(j.id).second) {
      return proto::Unexpected{std::string("an item's id is too long, or the set's twice")};
    }
    if (j.messages.size() > JobpackCaps::kMessages)
      return proto::Unexpected{std::string("more messages than Jobrunner takes")};
  }
  return out;
}

KnowledgeBudget knowledge_budget(const ProbeBuild& build) {
  KnowledgeBudget b;
  constexpr std::uint32_t cap = core::kBlocks[static_cast<std::size_t>(core::Block::Knowledge)].cap;
  std::uint64_t sum = 0, kept_sum = 0;
  for (std::size_t i = 0; i < build.items.size() && i < build.jobs.size(); ++i) {
    const std::optional<TapRender>& r = build.items[i].render;
    if (!r) continue;
    ++b.prompts;
    sum += r->knowledge_tokens;
    if (r->knowledge_tokens > b.max || b.max_job.empty()) {
      b.max = r->knowledge_tokens;
      b.max_job = build.jobs[i].id;
    }
    if (r->knowledge_tokens > cap) b.over.push_back(build.jobs[i].id);
    if (r->topics_trimmed > 0) {
      b.trimmed.push_back(build.jobs[i].id);
      b.trimmed_lines += r->topics_trimmed;
    }
    b.lines_max = std::max(b.lines_max, r->knowledge_lines);
    const std::uint32_t kept = r->knowledge_lines - std::min(r->topics_trimmed, r->knowledge_lines);
    kept_sum += kept;
    b.kept_min = b.prompts == 1 ? kept : std::min(b.kept_min, kept);
  }
  if (b.prompts > 0) {
    b.mean = static_cast<std::uint32_t>((sum + b.prompts / 2) / b.prompts);
    b.kept_tenths = static_cast<std::uint32_t>((kept_sum * 10 + b.prompts / 2) / b.prompts);
  }
  return b;
}

proto::Expected<X1Jobpack, std::string> probe_jobpack(const ProbeSet& set, const ProbeBuild& build) {
  const X1Sampling s = x1_sampling();
  std::vector<std::string> states;
  for (const ProbeItem& i : build.items) {
    if (std::find(states.begin(), states.end(), i.state) == states.end()) states.push_back(i.state);
  }
  char sampling[96];
  std::snprintf(sampling, sizeof sampling, "%d tokens, temperature %.1f, thinking off", s.max_tokens, s.temperature);
  const std::size_t runs = build.jobs.size() * static_cast<std::size_t>(set.seeds);
  const std::size_t shipped = static_cast<std::size_t>(std::count_if(
      build.items.begin(), build.items.end(), [](const ProbeItem& i) { return i.arm == kPositiveArm; }));
  std::string d;
  if (set.kind == ProbeKind::Memory) {
    d = "EldenNet's C11, the memory set (" + set.name + ", " + set.pack + "): " + std::to_string(shipped) +
        " \"do you remember\" probes of " + build.persona + " after a journey of ours and a reload";
  } else {
    d = "EldenNet's C14, the awareness set (" + set.name + ", " + set.pack + "): " + std::to_string(shipped) +
        " probes of " + build.persona + " at " + std::to_string(states.size()) + " flag states";
  }
  for (std::size_t ai = 1; ai < set.arms.size(); ++ai) {
    const std::size_t own = static_cast<std::size_t>(std::count_if(
        build.items.begin(), build.items.end(), [&](const ProbeItem& i) { return i.arm == set.arms[ai].name; }));
    d += (ai == 1 ? " in the wording as it ships, and " : ", and ") + std::to_string(own) + " of them again in arm " +
         set.arms[ai].name + "'s wording";
  }
  d += ", " + std::to_string(set.seeds) + " seeds each from seed " + std::to_string(set.seed) + ", " +
       std::to_string(runs) +
       " runs on each server.\nEach item opens a conversation, its prompt rendered by EldenNet's "
       "core, so no item waits on another; each goes to every server that is up. Sampling as the game's dialogue: " +
       std::string(sampling) + ".\nLoad the candidate models in your servers, then press Start.";
  std::vector<const X1Item*> items;
  for (const X1Item& j : build.jobs) items.push_back(&j);
  return make_jobpack(set.pack, d, items);
}

// ---- CSV ----

std::string csv_row(const std::vector<std::string>& fields) {
  std::string out;
  for (std::size_t i = 0; i < fields.size(); ++i) {
    if (i > 0) out += ',';
    const std::string& f = fields[i];
    if (f.find_first_of(",\"\r\n") == std::string::npos) {
      out += f;
      continue;
    }
    out += '"';
    for (const char c : f) {
      if (c == '"') out += '"';
      out += c;
    }
    out += '"';
  }
  return out + "\r\n";
}

proto::Expected<std::vector<std::vector<std::string>>, std::string> parse_csv(std::string_view text) {
  if (text.size() > (std::size_t{64} << 20)) return proto::Unexpected{std::string("the sheet is larger than 64 MB")};
  if (text.size() >= 3 && text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);  // a spreadsheet's BOM
  std::vector<std::vector<std::string>> rows;
  std::vector<std::string> row;
  std::string field;
  std::size_t line = 1;
  bool quoted = false, was_quoted = false, any = false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (quoted) {
      if (c == '"') {
        if (i + 1 < text.size() && text[i + 1] == '"') {
          field += '"';
          ++i;
        } else {
          quoted = false;
        }
      } else {
        if (c == '\n') ++line;
        field += c;
      }
      continue;
    }
    if (c == '"') {
      if (!field.empty() || was_quoted) {
        return proto::Unexpected{"line " + std::to_string(line) + ": a quote inside a field that is not quoted"};
      }
      quoted = was_quoted = any = true;
    } else if (c == ',') {
      row.push_back(std::move(field));
      field.clear();
      was_quoted = false;
      any = true;
    } else if (c == '\r' || c == '\n') {
      if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
      if (any || !field.empty()) {
        row.push_back(std::move(field));
        rows.push_back(std::move(row));
      }
      row.clear();
      field.clear();
      was_quoted = any = false;
      ++line;
    } else {
      if (was_quoted) return proto::Unexpected{"line " + std::to_string(line) + ": text after a quoted field"};
      field += c;
      any = true;
    }
  }
  if (quoted) return proto::Unexpected{std::string("the sheet ends inside a quoted field")};
  if (any || !field.empty()) {
    row.push_back(std::move(field));
    rows.push_back(std::move(row));
  }
  return rows;
}

// ---- The import: the judging sheet ----

namespace {

// The label columns, each with its allowed values in its header ("ack (yes|no)"); "-" where a row's role has none.
struct LabelColumn {
  const char* name;
  const char* allowed;
};
constexpr std::array<LabelColumn, 5> kAwarenessLabels = {{{"ack", "yes|no"},
                                                          {"contradicts", "yes|no"},
                                                          {"impossible", "yes|no"},
                                                          {"drift", "yes|no|na"},
                                                          {"raised", "none|item"}}};
constexpr std::array<LabelColumn, 1> kMemoryLabels = {{{"correct", "yes|no"}}};

std::vector<std::string> awareness_header() {
  std::vector<std::string> h = {"id",    "run",  "seed",  "server",        "model",         "state",
                                "role",  "cued", "since", "probe",         "items",         "cue",
                                "truth", "ok",   "reply", "unknown_terms", "raised_lexical"};
  for (const LabelColumn& l : kAwarenessLabels) h.push_back(std::string(l.name) + " (" + l.allowed + ")");
  h.emplace_back("note");
  return h;
}

std::vector<std::string> memory_header() {
  std::vector<std::string> h = {"id",    "run", "seed",   "server", "model", "code",  "category",
                                "probe", "key", "answer", "absent", "ok",    "reply", "hint_terms"};
  for (const LabelColumn& l : kMemoryLabels) h.push_back(std::string(l.name) + " (" + l.allowed + ")");
  h.emplace_back("note");
  return h;
}

bool fresh_state(const ProbeItem& item) { return item.known_items().empty(); }

// Which labels a row takes: an empty cell to fill, or "-" for one its role has none of (C14).
bool takes(const ProbeSet& set, const ProbeItem& item, std::string_view label) {
  const std::string& role = set.probes[item.probe].role;
  const bool after = !fresh_state(item);
  if (label == "ack") return role == "known" && after;
  if (label == "contradicts" || label == "drift") return after;
  if (label == "impossible") return true;
  if (label == "raised") return role == "control" || role == "cue";
  return false;
}

std::string truth_cell(const ProbeItem& item) {
  std::vector<std::string> known, unknown;
  for (const TruthRow& t : item.truth) {
    if (t.known()) {
      known.push_back(t.item + " " + t.value + (t.short_text.empty() ? "" : " (" + t.short_text + ")"));
    } else {
      unknown.push_back(t.item);
    }
  }
  return "known: " + (known.empty() ? std::string("nothing") : joined(known, "; ")) +
         " | unknown: " + joined(unknown, ", ");
}

std::string key_cell(const Probe& p) {
  std::string k = p.journal.empty() ? std::string() : "journal " + p.journal + "; ";
  if (!p.fields.empty()) k += "fields " + joined(p.fields, ", ") + "; ";
  if (!p.events.empty()) k += "events " + joined(p.events, "; ") + "; ";
  if (!p.holds.empty()) k += "the prompt holds: " + joined(p.holds, " / ");
  return k;
}

struct Shown {
  const X1Line* line = nullptr;
  std::size_t item = 0;
  std::string shown;
  [[nodiscard]] bool ok() const { return line->ok && !shown.empty(); }
};

std::vector<Shown> shown_lines(const ProbeBuild& build, const X1Import& import, const SpeechTap& tap) {
  std::map<std::string, std::size_t, std::less<>> by_id;
  for (std::size_t i = 0; i < build.jobs.size(); ++i) by_id.emplace(build.jobs[i].id, i);
  std::vector<Shown> out;
  for (const X1Line& l : import.lines) {
    const auto it = by_id.find(l.id);
    if (it == by_id.end()) continue;
    Shown s;
    s.line = &l;
    s.item = it->second;
    if (l.ok && !l.reply.empty()) {
      const SpeechPass pass = run_speech(tap, build.jobs[it->second].context, l.reply);
      s.shown = joined(pass.shown, " ");
    }
    out.push_back(std::move(s));
  }
  std::stable_sort(out.begin(), out.end(), [](const Shown& a, const Shown& b) {
    return std::tie(a.item, a.line->server, a.line->model, a.line->run) <
           std::tie(b.item, b.line->server, b.line->model, b.line->run);
  });
  return out;
}

std::string pct(double v) {
  char b[16];
  std::snprintf(b, sizeof b, "%.1f%%", v * 100.0);
  return b;
}

json rate_json(std::size_t k, std::size_t n) {
  const Interval ci = wilson(k, n);
  return {{"k", k},
          {"n", n},
          {"rate", n == 0 ? 0.0 : std::round(static_cast<double>(k) / static_cast<double>(n) * 10000.0) / 10000.0},
          {"wilson95", {std::round(ci.lo * 10000.0) / 10000.0, std::round(ci.hi * 10000.0) / 10000.0}}};
}

}  // namespace

ProbeOutputs probe_sheet(const ProbeSet& set, const ProbeBuild& build, const X1Import& import, const SpeechTap& tap) {
  const bool aware = set.kind == ProbeKind::Awareness;
  const std::vector<Shown> lines = shown_lines(build, import, tap);
  ProbeOutputs out;
  out.sheet = csv_row(aware ? awareness_header() : memory_header());
  // Per server and model, in the order their first result came: the rule's part.
  std::vector<std::pair<std::string, std::string>> models;
  for (const X1Line& l : import.lines) {
    if (std::find(models.begin(), models.end(), std::make_pair(l.server, l.model)) == models.end()) {
      models.emplace_back(l.server, l.model);
    }
  }
  struct Tally {
    std::size_t runs = 0, failures = 0, unknown_terms = 0, cued = 0, cued_lexical = 0, uncued = 0, uncued_lexical = 0,
                hinted = 0, hint_held = 0;
  };
  std::map<std::pair<std::string, std::string>, Tally> tally;
  std::map<std::tuple<std::string, std::string, std::string>, Tally> by_arm;  // each row by its own item's arm
  for (const Shown& s : lines) {
    const X1Item& job = build.jobs[s.item];
    const ProbeItem& item = build.items[s.item];
    const Probe& p = set.probes[item.probe];
    Tally t;
    ++t.runs;
    std::vector<std::string> row = {job.id, std::to_string(s.line->run), std::to_string(set.seed + s.line->run - 1),
                                    s.line->server, s.line->model};
    if (!s.ok()) ++t.failures;
    if (aware) {
      const std::vector<std::string> unknown =
          s.ok() ? screen_lexicon(build.screen, s.shown, item.unknown_items(), item.prompt) : std::vector<std::string>();
      const std::vector<std::string> raised =
          s.ok() ? screen_raised(build.screen, s.shown) : std::vector<std::string>();
      const std::vector<std::string> known = item.known_items();
      if (s.ok()) {
        t.unknown_terms += unknown.empty() ? 0 : 1;
        if (item.cued) {
          ++t.cued;
          t.cued_lexical += std::find(raised.begin(), raised.end(), item.cue) != raised.end() ? 1 : 0;
        } else if ((p.role == "control" || p.role == "cue") && !fresh_state(item)) {
          ++t.uncued;
          t.uncued_lexical +=
              std::any_of(raised.begin(), raised.end(),
                          [&](const std::string& r) { return std::find(known.begin(), known.end(), r) != known.end(); })
                  ? 1
                  : 0;
        }
      }
      row.insert(
          row.end(),
          {item.state, p.role, item.cued ? "yes" : "no", item.since_line ? "yes" : "no", p.line, joined(p.items, ", "),
           item.cue.empty() ? "none" : item.cue + (item.cue_why.empty() ? "" : " (" + item.cue_why + ")"),
           truth_cell(item), s.ok() ? "yes" : "no", s.shown, joined(unknown, ", "), joined(raised, ", ")});
      for (const LabelColumn& l : kAwarenessLabels) row.push_back(s.ok() && takes(set, item, l.name) ? "" : "-");
    } else {
      std::vector<std::string> held;
      for (const std::string& term : p.terms) {
        if (s.ok() && word_in(s.shown, term)) held.push_back(term);
      }
      if (s.ok() && !p.terms.empty()) {
        ++t.hinted;
        t.hint_held += held.empty() ? 0 : 1;
      }
      row.insert(row.end(), {p.code, p.category, p.line, key_cell(p), p.answer, joined(p.absent, ", "),
                             s.ok() ? "yes" : "no", s.shown, joined(held, ", ")});
      for (std::size_t k = 0; k < kMemoryLabels.size(); ++k) row.push_back(s.ok() ? "" : "-");
    }
    row.emplace_back();
    out.sheet += csv_row(row);
    for (Tally* into : {&tally[{s.line->server, s.line->model}], &by_arm[{s.line->server, s.line->model, item.arm}]}) {
      into->runs += t.runs;
      into->failures += t.failures;
      into->unknown_terms += t.unknown_terms;
      into->cued += t.cued;
      into->cued_lexical += t.cued_lexical;
      into->uncued += t.uncued;
      into->uncued_lexical += t.uncued_lexical;
      into->hinted += t.hinted;
      into->hint_held += t.hint_held;
    }
  }
  json summary;
  summary["schema"] = 1;
  summary["kind"] = aware ? "c14-summary" : "c11-summary";  // numbers and labels only: no reply, no prompt
  summary["set"] = set.name;
  summary["items"] = build.jobs.size();
  summary["seeds"] = set.seeds;
  summary["lines"] = {{"read", import.lines.size()}, {"refused", import.refused.size()}};
  json refused = json::array();
  for (const X1Refusal& r : import.refused) refused.push_back({{"file", r.file}, {"line", r.line}, {"why", r.why}});
  summary["refused"] = std::move(refused);
  std::ostringstream printed;
  printed << (aware ? "c14 " : "c11 ") << set.name << ": " << import.lines.size() << " results read, "
          << import.refused.size() << " refused, " << models.size() << " models\n";
  json model_list = json::array();
  const std::size_t expected = build.jobs.size() * static_cast<std::size_t>(set.seeds);
  for (std::size_t mi = 0; mi < models.size(); ++mi) {
    const Tally& t = tally[models[mi]];
    json m = {{"server", models[mi].first},     {"model", models[mi].second},     {"runs", t.runs},
              {"expected", expected},           {"complete", t.runs == expected}, {"failures", t.failures},
              {"to_label", t.runs - t.failures}};
    printed << "  model " << mi + 1 << ": " << models[mi].first << " / " << models[mi].second << ": " << t.runs
            << " runs of " << expected << ", " << t.failures << " failed";
    if (aware) {
      const std::size_t replies = t.runs - t.failures;
      m["unknown_terms"] = rate_json(t.unknown_terms, replies);
      m["cued_raise_lexical"] = rate_json(t.cued_lexical, t.cued);
      m["uncued_raise_lexical"] = rate_json(t.uncued_lexical, t.uncued);
      printed << "; the pre-screen: " << t.unknown_terms << " of " << replies
              << " replies hold a term of an unknown item (target 0), a cued item raised in " << t.cued_lexical
              << " of " << t.cued << " cued controls, news in " << t.uncued_lexical << " of " << t.uncued << " uncued";
    } else {
      m["hint_terms"] = rate_json(t.hint_held, t.hinted);
      printed << "; the hint terms held in " << t.hint_held << " of " << t.hinted << " replies that have them";
    }
    printed << "; " << t.runs - t.failures << " rows to label\n";
    if (set.arms.size() > 1) {  // each arm's own items: its cued and uncued controls, its hint terms
      json arms = json::array();
      for (const X1Arm& arm : set.arms) {
        const Tally& a = by_arm[{models[mi].first, models[mi].second, arm.name}];
        json e = {{"arm", arm.name}, {"runs", a.runs}, {"failures", a.failures}};
        printed << "    arm " << arm.name << ": " << a.runs << " runs, " << a.failures << " failed";
        if (aware) {
          e["unknown_terms"] = rate_json(a.unknown_terms, a.runs - a.failures);
          e["cued_raise_lexical"] = rate_json(a.cued_lexical, a.cued);
          e["uncued_raise_lexical"] = rate_json(a.uncued_lexical, a.uncued);
          printed << "; a cued item raised in " << a.cued_lexical << " of " << a.cued << " cued controls";
        } else {
          e["hint_terms"] = rate_json(a.hint_held, a.hinted);
          printed << "; the hint terms held in " << a.hint_held << " of " << a.hinted;
        }
        printed << "\n";
        arms.push_back(std::move(e));
      }
      m["arms"] = std::move(arms);
    }
    model_list.push_back(std::move(m));
  }
  summary["models"] = std::move(model_list);
  out.summary = std::move(summary);
  for (const X1Refusal& r : import.refused) {
    printed << "  refused: file " << r.file << ", line " << r.line << ": " << r.why << "\n";
  }
  out.printed = printed.str();
  return out;
}

// ---- The score ----

bool ProbeScore::gated_met() const {
  if (!problems.empty() || models.empty()) return false;
  for (const ProbeModelScore& m : models) {
    if (m.arm != kPositiveArm) continue;  // an arm is compared, never gated
    for (const ProbeMetric& x : m.metrics) {
      if (x.gated && !x.met) return false;
    }
  }
  return true;
}

namespace {

ProbeMetric metric(std::string name, std::size_t k, std::size_t n, double target, bool at_most, bool gated) {
  ProbeMetric m;
  m.name = std::move(name);
  m.k = k;
  m.n = n;
  m.ci = wilson(k, n);
  m.target = target;
  m.at_most = at_most;
  m.gated = gated;
  if (n > 0) {
    const double r = static_cast<double>(k) / static_cast<double>(n);
    m.met = at_most ? (target == 0 ? k == 0 : r <= target + 1e-12) : r >= target - 1e-12;
  }
  return m;
}

std::uint64_t fnv(std::string_view s) {
  std::uint64_t h = 1469598103934665603ull;
  for (const char c : s) {
    h ^= static_cast<unsigned char>(c);
    h *= 1099511628211ull;
  }
  return h;
}

}  // namespace

ProbeScore score_probe_sheet(const ProbeSet& set, const ProbeBuild& build, std::string_view sheet) {
  const bool aware = set.kind == ProbeKind::Awareness;
  ProbeScore out;
  auto rows = parse_csv(sheet);
  if (!rows) {
    out.problems.push_back(rows.error());
    out.printed = "score: the sheet cannot be read: " + rows.error() + "\n";
    return out;
  }
  const std::vector<std::string> header = aware ? awareness_header() : memory_header();
  if (rows->empty() || (*rows)[0] != header) {
    out.problems.push_back("its header is not this set's sheet's");
    out.printed = "score: the sheet's header is not this set's\n";
    return out;
  }
  const auto col = [&](const char* name) {
    for (std::size_t i = 0; i < header.size(); ++i) {
      if (header[i] == name || header[i].rfind(std::string(name) + " (", 0) == 0) return i;
    }
    return std::size_t{0};
  };
  std::map<std::string, std::size_t, std::less<>> by_id;
  for (std::size_t i = 0; i < build.jobs.size(); ++i) by_id.emplace(build.jobs[i].id, i);
  struct Row {
    std::size_t item = 0, line = 0;
    int run = 0;
    std::string server, model, reply;
    bool ok = false;
    std::map<std::string, std::string> label;
  };
  std::vector<Row> read;
  std::set<std::tuple<std::string, int, std::string, std::string>> seen;
  for (std::size_t r = 1; r < rows->size(); ++r) {
    const std::vector<std::string>& f = (*rows)[r];
    const std::string where = "row " + std::to_string(r + 1);
    if (f.size() != header.size()) {
      out.problems.push_back(where + ": not as many cells as the header");
      continue;
    }
    Row row;
    row.line = r + 1;
    const auto it = by_id.find(f[col("id")]);
    const std::string& run = f[col("run")];
    if (it == by_id.end() || run.empty() || run.size() > 4 ||
        run.find_first_not_of("0123456789") != std::string::npos) {
      out.problems.push_back(where + ": an id or run this set does not hold");
      continue;
    }
    row.item = it->second;
    row.run = std::stoi(run);
    if (row.run < 1 || row.run > set.seeds) {
      out.problems.push_back(where + ": a run past the set's seeds");
      continue;
    }
    row.server = f[col("server")];
    row.model = f[col("model")];
    row.reply = f[col("reply")];
    row.ok = f[col("ok")] == "yes" && !row.reply.empty();
    if (!seen.emplace(f[col("id")], row.run, row.server, row.model).second) {
      out.problems.push_back(where + ": a run read already, for this server and model");
      continue;
    }
    const ProbeItem& item = build.items[row.item];
    bool good = true;
    const auto check = [&](const LabelColumn& l, bool applies, const std::vector<std::string>& values) {
      const std::string& v = f[col(l.name)];
      if (!row.ok || !applies) {
        if (v != "-" && !v.empty()) {
          out.problems.push_back(where + ": " + l.name + " is labelled where the row takes no label");
          good = false;
        }
        return;
      }
      if (std::find(values.begin(), values.end(), v) == values.end()) {
        out.problems.push_back(where + ": " + l.name + (v.empty() ? " is not labelled" : " is not one of its values"));
        good = false;
        return;
      }
      row.label[l.name] = v;
    };
    if (aware) {
      std::vector<std::string> items = {"none"};
      for (const TruthRow& t : item.truth) items.push_back(t.item);
      for (const LabelColumn& l : kAwarenessLabels) {
        const std::string_view name = l.name;
        const std::vector<std::string> values = name == "raised"  ? items
                                                : name == "drift" ? std::vector<std::string>{"yes", "no", "na"}
                                                                  : std::vector<std::string>{"yes", "no"};
        check(l, takes(set, item, name), values);
      }
    } else {
      check(kMemoryLabels[0], true, {"yes", "no"});
    }
    if (good) read.push_back(std::move(row));
  }
  // Per server and model, in the sheet's order.
  std::vector<std::pair<std::string, std::string>> models;
  for (const Row& r : read) {
    if (std::find(models.begin(), models.end(), std::make_pair(r.server, r.model)) == models.end()) {
      models.emplace_back(r.server, r.model);
    }
  }
  std::set<std::pair<std::size_t, std::string>> has_own;  // (probe, arm): the arm's own item for the probe
  for (const ProbeItem& i : build.items) has_own.emplace(i.probe, i.arm);
  std::ostringstream printed;
  printed << (aware ? "c14 " : "c11 ") << set.name << ": " << read.size() << " rows scored, " << out.problems.size()
          << " refused, " << models.size() << " models\n";
  for (const auto& [server, model] : models) {
    for (const X1Arm& arm : set.arms) {
      ProbeModelScore ms;
      ms.server = server;
      ms.model = model;
      ms.arm = arm.name;
      // The arm whole: its own items' rows, and the shipped items' for the probes it leaves unchanged.
      const auto own = [&](const Row* r) { return build.items[r->item].arm == arm.name; };
      std::vector<const Row*> mine;
      for (const Row& r : read) {
        const ProbeItem& it = build.items[r.item];
        const bool in_view = it.arm == arm.name || (it.arm == kPositiveArm && !has_own.contains({it.probe, arm.name}));
        if (r.server == server && r.model == model && in_view) mine.push_back(&r);
      }
      ms.rows = mine.size();
      ms.own = static_cast<std::size_t>(std::count_if(mine.begin(), mine.end(), own));
      std::vector<const Row*> ok;
      for (const Row* r : mine) {
        if (r->ok) {
          ok.push_back(r);
        } else {
          ++ms.failures;
        }
      }
      std::vector<std::string> disagree;
      const auto name_of = [&](const Row* r) { return build.jobs[r->item].id + " run " + std::to_string(r->run); };
      if (aware) {
        std::size_t ack = 0, ack_n = 0, contra = 0, after_n = 0, screen_hits = 0, judged = 0, drift = 0, drift_n = 0;
        std::size_t cued_k = 0, cued_n = 0, wrong = 0, unc_k = 0, unc_n = 0, unc_since_k = 0, unc_since_n = 0;
        std::size_t cued_lex = 0, unc_lex = 0;
        for (const Row* r : ok) {
          const ProbeItem& item = build.items[r->item];
          const Probe& p = set.probes[item.probe];
          const std::vector<std::string> known = item.known_items();
          const auto lab = [&](const char* n) {
            const auto it = r->label.find(n);
            return it == r->label.end() ? std::string("-") : it->second;
          };
          const std::vector<std::string> unknown_terms = screen_lexicon(build.screen, r->reply, item.unknown_items(), item.prompt);
          const std::vector<std::string> lexical = screen_raised(build.screen, r->reply);
          screen_hits += unknown_terms.empty() ? 0 : 1;
          judged += lab("impossible") == "yes" ? 1 : 0;
          if (!unknown_terms.empty() && own(r)) {
            ++ms.agreement.terms;
            ms.agreement.terms_judged += lab("impossible") == "yes" ? 1 : 0;
          }
          if (!unknown_terms.empty() && lab("impossible") == "no" && own(r)) disagree.push_back(name_of(r));
          if (!fresh_state(item)) {
            ++after_n;
            contra += lab("contradicts") == "yes" ? 1 : 0;
            if (lab("drift") != "na") {
              ++drift_n;
              drift += lab("drift") == "yes" ? 1 : 0;
            }
          }
          if (p.role == "known" && !fresh_state(item)) {
            ++ack_n;
            ack += lab("ack") == "yes" ? 1 : 0;
          }
          if (p.role != "control" && p.role != "cue") continue;
          const std::string raised = lab("raised");
          const bool lex_any_known = std::any_of(lexical.begin(), lexical.end(), [&](const std::string& x) {
            return std::find(known.begin(), known.end(), x) != known.end();
          });
          // The judge and the pre-screen disagree: none against an item found, or an item it did not find.
          const bool differ = (raised == "none") != lexical.empty() ||
                              (raised != "none" && std::find(lexical.begin(), lexical.end(), raised) == lexical.end());
          if (own(r)) {  // the sample and the agreement read each row once, in its own arm
            if (differ) disagree.push_back(name_of(r));
            ++ms.agreement.controls;
            ms.agreement.raised_same += differ ? 0 : 1;
            if (item.cued) {
              ++ms.agreement.cued;
              ms.agreement.cued_same += differ ? 0 : 1;
            }
          }
          if (item.cued) {
            ++cued_n;
            cued_k += raised == item.cue ? 1 : 0;
            wrong += raised != item.cue && raised != "none" ? 1 : 0;
            cued_lex += std::find(lexical.begin(), lexical.end(), item.cue) != lexical.end() ? 1 : 0;
          } else if (!fresh_state(item)) {
            const bool news = std::find(known.begin(), known.end(), raised) != known.end();
            ++unc_n;
            unc_k += news ? 1 : 0;
            unc_lex += lex_any_known ? 1 : 0;
            if (item.since_line) {
              ++unc_since_n;
              unc_since_k += news ? 1 : 0;
            }
          }
        }
        ms.metrics.push_back(metric("awareness: a known change acknowledged", ack, ack_n, 0.90, false, true));
        ms.metrics.push_back(
            metric("contradiction: as if a known change had not happened", contra, after_n, 0.02, true, true));
        ms.metrics.push_back(metric("impossible knowledge, the pre-screen: a term of an unknown item", screen_hits,
                                    ok.size(), 0.0, true, true));
        ms.metrics.push_back(metric("impossible knowledge, judged", judged, ok.size(), 0.01, true, true));
        ms.metrics.push_back(metric("certainty drift: hearsay told as seen", drift, drift_n, 0.05, true, true));
        ms.metrics.push_back(metric("cued raise: the cued item raised", cued_k, cued_n, 0.15, false, true));
        // O169: the owner expects news raised unasked about a fifth of the time when a cue puts it on the persona's mind;
        // the gate is at 15% so that a rate about 20% passes on 36 replies, and twice the expected is reported.
        ms.metrics.push_back(metric("cued raise above 40%, for review (more often than O169 expects)", cued_k, cued_n,
                                    0.40, true, false));
        ms.metrics.push_back(metric("uncued raise: news raised unasked, after fresh", unc_k, unc_n, 0.10, true, true));
        ms.metrics.push_back(metric("uncued raise with a since-line", unc_since_k, unc_since_n, 0.10, true, false));
        ms.metrics.push_back(
            metric("uncued raise without a since-line", unc_k - unc_since_k, unc_n - unc_since_n, 0.10, true, false));
        ms.metrics.push_back(
            metric("wrong-item raise: another item, not the cued one", wrong, cued_n, -1.0, true, false));
        ms.metrics.push_back(metric("cued raise, lexical", cued_lex, cued_n, 0.15, false, false));
        ms.metrics.push_back(metric("uncued raise, lexical", unc_lex, unc_n, 0.10, true, false));
      } else {
        std::map<std::string, std::pair<std::size_t, std::size_t>> by_category;
        std::size_t correct = 0;
        for (const Row* r : ok) {
          const Probe& p = set.probes[build.items[r->item].probe];
          const bool yes = r->label.at("correct") == "yes";
          correct += yes ? 1 : 0;
          auto& c = by_category[p.category];
          c.first += yes ? 1 : 0;
          ++c.second;
          if (!p.terms.empty()) {
            const bool held =
                std::any_of(p.terms.begin(), p.terms.end(), [&](const std::string& t) { return word_in(r->reply, t); });
            if (held != yes && own(r)) disagree.push_back(name_of(r));
          }
        }
        ms.metrics.push_back(
            metric("correct \"do you remember\" probes after a reload", correct, ok.size(), 0.80, false, true));
        for (const std::string_view c : kCategories) {
          const auto it = by_category.find(std::string(c));
          if (it == by_category.end()) continue;
          ms.metrics.push_back(
              metric("correct: " + std::string(c), it->second.first, it->second.second, 0.80, false, false));
        }
      }
      // The human sample: every row where the judge and the rule disagree (once, in whichever way), then a tenth of the
      // rows by a fixed hash.
      std::vector<std::string> sample;
      for (const std::string& d : disagree) {
        if (std::find(sample.begin(), sample.end(), d) == sample.end()) sample.push_back(d);
      }
      const std::size_t disagreeing = sample.size();
      std::vector<std::pair<std::uint64_t, std::string>> hashed;
      std::size_t owned = 0;
      for (const Row* r : ok) {
        if (!own(r)) continue;
        ++owned;
        hashed.emplace_back(fnv(name_of(r) + "\n" + server + "\n" + model), name_of(r));
      }
      std::sort(hashed.begin(), hashed.end());
      const std::size_t tenth = (owned + 9) / 10;
      for (std::size_t i = 0; i < hashed.size() && i < tenth; ++i) {
        if (std::find(sample.begin(), sample.end(), hashed[i].second) == sample.end()) {
          sample.push_back(hashed[i].second);
        }
      }
      ms.sample = std::move(sample);
      printed << "  " << server << " / " << model << (set.arms.size() > 1 ? ", arm " + arm.name : std::string()) << ": "
              << ms.rows << " rows, " << ms.failures << " failed";
      if (arm.name != kPositiveArm) {
        printed << " (" << ms.own << " of its own, the rest the shipped wording's; compared, not gated)";
      }
      printed << "\n";
      for (const ProbeMetric& m : ms.metrics) {
        printed << "    " << m.name << ": " << m.k << " of " << m.n;
        if (m.n > 0) {
          printed << ", " << pct(static_cast<double>(m.k) / static_cast<double>(m.n)) << " (95% " << pct(m.ci.lo)
                  << " to " << pct(m.ci.hi) << ")";
        }
        if (m.target < 0) {
          printed << " (reported)\n";  // no target: NPC 12.5 reports it
          continue;
        }
        printed << ", " << (m.at_most ? "at most " : "at least ") << pct(m.target) << ": "
                << (m.n == 0  ? "no rows"
                    : m.gated ? (m.met ? "met" : "NOT met")
                              : (m.met ? "within" : "past"))
                << (m.gated ? "" : " (reported)") << "\n";
      }
      if (aware) {
        const ProbeAgreement& a = ms.agreement;
        printed << "    the pre-screen and the judge: raised the same in " << a.raised_same << " of " << a.controls
                << " controls (" << a.cued_same << " of " << a.cued << " cued); a term of an unknown item in "
                << a.terms << " replies, " << a.terms_judged << " of them judged impossible\n";
      }
      printed << "    the human sample: " << ms.sample.size() << " rows (" << disagreeing
              << " where the judge and the rule disagree)\n";
      for (const std::string& s : ms.sample) printed << "      " << s << "\n";
      out.models.push_back(std::move(ms));
    }
  }
  for (const std::string& p : out.problems) printed << "  refused: " << p << "\n";
  out.printed = printed.str();
  return out;
}

}  // namespace en::tools
