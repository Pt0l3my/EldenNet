#include "eval_addressee.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <map>
#include <set>
#include <utility>

#include <toml.hpp>

#include "content_once.hpp"
#include "en/core/addressee.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/llm/config.hpp"
#include "en/llm/decision.hpp"
#include "en/llm/request.hpp"
#include "en/proto/toml_check.hpp"
#include "eval_set_parts.hpp"

namespace en::tools {

using nlohmann::json;

namespace {

bool code_ok(std::string_view s) {
  return !s.empty() && s.size() <= 8 &&
         std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}

bool holds(const std::vector<std::string>& list, std::string_view x) {
  return std::find(list.begin(), list.end(), x) != list.end();
}

// "hewg:unbound 3": the profile, its stage, and the metres, or "-".
std::optional<AddresseeScene::Near> near_of(std::string_view s) {
  const std::size_t gap = s.find(' ');
  if (gap == std::string_view::npos) return std::nullopt;
  const std::string_view who = s.substr(0, gap), far_off = s.substr(gap + 1);
  AddresseeScene::Near out;
  const std::size_t colon = who.find(':');
  out.persona = std::string(who.substr(0, colon));
  if (colon != std::string_view::npos) out.stage = std::string(who.substr(colon + 1));
  if (!set_slug(out.persona, 40) || (colon != std::string_view::npos && !set_slug(out.stage, 40))) return std::nullopt;
  if (far_off == "-") {
    out.unseen = true;
    return out;
  }
  const auto r = std::from_chars(far_off.data(), far_off.data() + far_off.size(), out.metres);
  if (r.ec != std::errc() || r.ptr != far_off.data() + far_off.size() || out.metres < 1 || out.metres > 60) return std::nullopt;
  return out;
}

struct Count {
  std::size_t right = 0, of = 0;
};

std::string counted(const Count& c) { return std::to_string(c.right) + "/" + std::to_string(c.of); }

}  // namespace

bool is_addressee_set(std::string_view text) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return false;
  const toml::parse_result parsed = toml::parse(text);
  return parsed && parsed.table()["kind"].value_or(std::string()) == "addressee";
}

proto::Expected<AddresseeSet, std::string> parse_addressee_set(std::string_view text) {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{"line " + std::to_string(unsafe->line) + ": refused before it is parsed: " + unsafe->problem};
  }
  const toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    return proto::Unexpected{"line " + std::to_string(parsed.error().source().begin.line) +
                             ": not valid TOML: " + std::string(parsed.error().description())};
  }
  const toml::table& root = parsed.table();
  static const std::vector<std::string> kRoot = {"schema", "name", "kind", "pack", "scene"};
  for (auto&& [k, v] : root) {
    if (!holds(kRoot, k.str())) return proto::Unexpected{at_line(v, "an unknown key")};
  }
  AddresseeSet set;
  if (root["schema"].value_or(std::int64_t{0}) != 1) return proto::Unexpected{std::string("schema must be 1")};
  if (root["kind"].value_or(std::string()) != "addressee") return proto::Unexpected{std::string("kind: addressee")};
  set.name = root["name"].value_or(std::string());
  set.pack = root["pack"].value_or(std::string());
  if (!set_slug(set.name, 40) || !set_slug(set.pack, 40)) {
    return proto::Unexpected{std::string("name and pack: slugs of at most 40 characters")};
  }
  const toml::array* scenes = root["scene"].as_array();
  if (scenes == nullptr || scenes->empty() || scenes->size() > 300) {
    return proto::Unexpected{std::string("scene: 1 to 300 of them")};
  }
  static const std::vector<std::string> kKeys = {"code", "kind", "near", "line", "to", "speaking", "looked", "parted", "last"};
  std::set<std::string> codes;
  for (const toml::node& n : *scenes) {
    const toml::table* t = n.as_table();
    if (t == nullptr) return proto::Unexpected{at_line(n, "scene: each a table")};
    for (auto&& [k, v] : *t) {
      if (!holds(kKeys, k.str())) return proto::Unexpected{at_line(v, "scene: an unknown key")};
    }
    const auto text_of = [&](const char* key) { return (*t)[key].value_or(std::string()); };
    const auto strings = [&](const char* key) {
      std::vector<std::string> out;
      if (const toml::array* a = (*t)[key].as_array()) {
        for (const toml::node& x : *a) out.push_back(x.value_or(std::string()));
      }
      return out;
    };
    AddresseeScene s;
    s.source_line = n.source().begin.line;
    s.code = text_of("code");
    s.kind = text_of("kind");
    s.line = text_of("line");
    s.speaking = text_of("speaking");
    s.looked = text_of("looked");
    s.parted = text_of("parted");
    s.to = strings("to");
    if (!code_ok(s.code) || !codes.insert(s.code).second) {
      return proto::Unexpected{at_line(n, "scene.code: 1 to 8 of a-z and 0-9, once in the set")};
    }
    if (std::find(kAddresseeKinds.begin(), kAddresseeKinds.end(), s.kind) == kAddresseeKinds.end()) {
      return proto::Unexpected{at_line(n, "scene.kind: named, trade, looked, parted, nearest, stays, turns, about or unseen")};
    }
    if (!set_line_ok(s.line, 300)) return proto::Unexpected{at_line(n, "scene.line: one line")};
    std::vector<std::string> here;
    for (const std::string& x : strings("near")) {
      const auto one = near_of(x);
      if (!one || holds(here, one->persona)) {
        return proto::Unexpected{at_line(n, "scene.near: each \"<profile>[:<stage>] <metres or ->\", once")};
      }
      here.push_back(one->persona);
      s.near_by.push_back(*one);
    }
    if (here.size() < 2 || here.size() > core::kAddresseeMaxOptions) return proto::Unexpected{at_line(n, "scene.near: 2 to 12 people")};
    for (const std::string* x : {&s.speaking, &s.looked, &s.parted}) {
      if (!x->empty() && !holds(here, *x)) return proto::Unexpected{at_line(n, "scene.speaking, .looked and .parted: of those near")};
    }
    if (s.to.empty() || !std::all_of(s.to.begin(), s.to.end(), [&](const std::string& x) { return holds(here, x); })) {
      return proto::Unexpected{at_line(n, "scene.to: of those near")};
    }
    if (!s.speaking.empty() && !s.parted.empty()) return proto::Unexpected{at_line(n, "scene.parted: with nobody spoken with")};
    if ((s.kind == "stays" || s.kind == "turns") && s.speaking.empty()) {
      return proto::Unexpected{at_line(n, "scene.speaking: who is spoken with, for stays and turns")};
    }
    if (t->contains("last")) {
      s.last = text_of("last");
      if (!set_line_ok(*s.last, 300) || (s.speaking.empty() && s.parted.empty())) {
        return proto::Unexpected{at_line(n, "scene.last: one line of the one spoken with, or parted from")};
      }
    }
    set.scenes.push_back(std::move(s));
  }
  return set;
}

std::string AddresseeAsk::who(std::string_view key) const {
  if (key.size() != 1 || key[0] < 'A' || static_cast<std::size_t>(key[0] - 'A') >= people.size()) return {};
  return people[static_cast<std::size_t>(key[0] - 'A')];
}

proto::Expected<AddresseeAsks, std::string> build_addressee_asks(const AddresseeSet& set) {
  std::vector<core::ContentError> errors;
  const auto content = content_once(core::builtin_content(), core::Realm::Eval, errors);
  if (!content) return proto::Unexpected{"the built-in content does not load: " + core::describe(errors.front())};
  AddresseeAsks out;
  for (const AddresseeScene& s : set.scenes) {
    const std::string where = "scene " + s.code + " (line " + std::to_string(s.source_line) + "): ";
    // The nearest first, those with no body last, as the game labels them.
    std::vector<AddresseeScene::Near> near_by = s.near_by;
    std::stable_sort(near_by.begin(), near_by.end(), [](const auto& a, const auto& b) {
      return std::pair(a.unseen, a.metres) < std::pair(b.unseen, b.metres);
    });
    AddresseeAsk ask;
    core::AddresseeInput in;
    in.line = s.line;
    in.last = s.last;
    in.open = s.speaking.empty();
    // The rule: the one spoken with; with no one yet, the one looked at, else the one parted from, else the nearest.
    const std::string rule = !s.speaking.empty() ? s.speaking
                             : !s.looked.empty() ? s.looked
                             : !s.parted.empty() ? s.parted
                                                 : near_by.front().persona;
    for (const AddresseeScene::Near& x : near_by) {
      const auto& all = content->pack.personas;
      const auto p = std::find_if(all.begin(), all.end(), [&](const core::Persona& c) { return c.id == x.persona; });
      if (p == all.end()) return proto::Unexpected{where + "no such profile: " + x.persona};
      std::size_t stage = 0;
      if (!x.stage.empty()) {
        const auto at = std::find_if(p->stages.begin(), p->stages.end(), [&](const core::PersonaStage& g) { return g.id == x.stage; });
        if (at == p->stages.end()) return proto::Unexpected{where + x.persona + " has no such stage: " + x.stage};
        stage = static_cast<std::size_t>(at - p->stages.begin());
      }
      core::AddresseeOption o;
      o.key = std::string(1, static_cast<char>('A' + ask.people.size()));
      o.name = p->name_at(stage);
      o.also = core::called_by(*p, o.name);
      o.summary = p->summary_at(stage);
      o.metres = x.metres;
      o.companion = x.unseen;
      if (x.persona == rule) in.target = o.key;
      if (x.persona == s.looked) in.looked = o.key;
      if (x.persona == s.parted) in.parted = o.key;
      ask.people.push_back(x.persona);
      in.options.push_back(std::move(o));
    }
    ask.call = core::addressee_call(in, content->pack.others);
    if (ask.call.messages.empty()) return proto::Unexpected{where + "its prompt does not render"};
    X1Item item;
    item.id = set.name + "-" + s.code;
    item.pack = set.pack;
    item.kind = "addressee";
    item.persona = ask.people.front();
    item.code = s.code;
    item.turn = 1;
    item.player = s.line;
    item.messages = llm::render_messages(ask.call.messages, llm::CacheMarks::None);
    if (item.id.size() > JobpackCaps::kIdChars) return proto::Unexpected{where + "its item's id is too long"};
    out.items.push_back(std::move(item));
    out.asks.push_back(std::move(ask));
  }
  return out;
}

proto::Expected<X1Jobpack, std::string> addressee_jobpack(const AddresseeSet& set, const AddresseeAsks& asks) {
  const llm::SlotBudget b = llm::default_budget(proto::kDecisions);
  X1Sampling s;
  s.max_tokens = b.max_tokens;
  s.temperature = b.temperature;
  const std::string d = "EldenNet, whom a line is for (" + set.name + "): " + std::to_string(asks.items.size()) +
                        " scenes of several people near the Tarnished, each asked once on each server, at temperature 0.\n"
                        "Each answer is one letter. Load the candidate models in your servers, then press Start.";
  std::vector<const X1Item*> list;
  for (const X1Item& i : asks.items) list.push_back(&i);
  return make_jobpack(set.pack, d, list, s);
}

AddresseeResult addressee_result(const AddresseeSet& set, const AddresseeAsks& asks, const X1Import& import) {
  AddresseeResult out;
  const auto row = [&](const std::string& title, const auto& picked) {
    // `picked`: for a scene, the profile picked; empty where the label could not be read; none where it was not asked.
    std::map<std::string, Count> by;
    Count all;
    std::size_t unread = 0;
    json wrong = json::array();
    std::string wrong_text;
    for (std::size_t i = 0; i < set.scenes.size(); ++i) {
      const AddresseeScene& s = set.scenes[i];
      const std::optional<std::string> who = picked(i);
      if (!who) continue;
      const bool right = holds(s.to, *who);
      for (Count* c : {&all, &by[s.kind]}) {
        ++c->of;
        c->right += right ? 1 : 0;
      }
      unread += who->empty() ? 1 : 0;
      if (right) continue;
      wrong.push_back({{"code", s.code}, {"picked", *who}});
      wrong_text += "    " + s.code + " (" + s.kind + "): " + (who->empty() ? std::string("no label") : *who) + ", for " + s.to.front() + "\n";
    }
    std::string line = title + ": " + counted(all);
    json kinds = json::object();
    for (const std::string_view k : kAddresseeKinds) {
      const auto it = by.find(std::string(k));
      if (it == by.end()) continue;
      line += ", " + std::string(k) + " " + counted(it->second);
      kinds[std::string(k)] = {{"right", it->second.right}, {"of", it->second.of}};
    }
    out.printed += line + (unread > 0 ? "; no label read " + std::to_string(unread) : std::string()) + "\n" + wrong_text;
    return json{{"right", all.right}, {"of", all.of}, {"unread", unread}, {"kinds", kinds}, {"wrong", wrong}};
  };
  out.summary = {{"format", "addressee-summary/1"}, {"set", set.name}, {"models", json::array()}};
  out.summary["rule"] = row("the rule alone", [&](std::size_t i) { return std::optional<std::string>(asks.asks[i].who(asks.asks[i].call.rule)); });
  for (const auto& [server, model] : models_of(import)) {
    json m = row(server + " / " + model, [&](std::size_t i) -> std::optional<std::string> {
      for (const X1Line& l : import.lines) {
        if (l.id != asks.items[i].id || l.server != server || l.model != model) continue;
        if (!l.ok) return std::string();
        const proto::DecisionCall& call = asks.asks[i].call;
        if (const auto key = llm::read_schema_answer(l.reply, call)) return asks.asks[i].who(*key);
        const llm::AnswerRead r = llm::read_by_meaning(l.reply, call);
        return r.key ? asks.asks[i].who(*r.key) : std::string();
      }
      return std::nullopt;
    });
    m["server"] = server;
    m["model"] = model;
    out.summary["models"].push_back(std::move(m));
  }
  if (!import.refused.empty()) out.printed += "refused result lines: " + std::to_string(import.refused.size()) + "\n";
  return out;
}

}  // namespace en::tools
