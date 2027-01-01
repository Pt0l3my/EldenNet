#include "eval_answers.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include <toml.hpp>

#include "content_once.hpp"
#include "en/core/answer_meant.hpp"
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

// The first key of `t` that isn't one of `known`.
std::optional<std::string> unknown_key(const toml::table& t, std::initializer_list<std::string_view> known) {
  for (auto&& [k, v] : t) {
    if (std::find(known.begin(), known.end(), k.str()) == known.end()) return at_line(v, "an unknown key");
  }
  return std::nullopt;
}

std::string two_digits(std::size_t n) { return (n < 10 ? "0" : "") + std::to_string(n); }

std::optional<std::string> read_question(const toml::table& t, bool list, AnswerSet& set) {
  const auto bad =
      list ? unknown_key(t, {"code", "rows", "said"}) : unknown_key(t, {"code", "asks", "answers", "said"});
  if (bad) return bad;
  AnswerQuestion q;
  q.code = t["code"].value_or(std::string());
  q.asks = t["asks"].value_or(std::string());
  const bool again =
      std::any_of(set.questions.begin(), set.questions.end(), [&](const auto& x) { return x.code == q.code; });
  if (!code_ok(q.code) || again) return at_line(t, "code: 1 to 8 of a-z and 0-9, once in the set");
  if (!list && !set_line_ok(q.asks, 300)) return at_line(t, "asks: one line");
  const toml::array* answers = t[list ? "rows" : "answers"].as_array();
  if (answers == nullptr || answers->empty() || answers->size() > core::kAnswerOptionsMost) {
    return at_line(t, "answers, or a list's rows: 1 to 11 of them");
  }
  for (const toml::node& a : *answers) {
    q.answers.push_back(a.value_or(std::string()));
    if (!set_line_ok(q.answers.back(), 120)) return at_line(a, "an answer: one line");
  }
  const toml::array* said = t["said"].as_array();
  if (said == nullptr || said->empty() || said->size() > 99) return at_line(t, "said: 1 to 99 lines");
  std::size_t number = 0;
  for (const toml::node& n : *said) {
    const toml::table* s = n.as_table();
    if (s == nullptr) return at_line(n, "said: each a table");
    if (const auto odd = unknown_key(*s, {"text", "means", "kind", "unsure"})) return odd;
    AnswerLine l;
    l.of = set.questions.size();
    l.code = q.code + "-" + two_digits(++number);
    l.text = (*s)["text"].value_or(std::string());
    l.kind = (*s)["kind"].value_or(std::string());
    l.unsure = (*s)["unsure"].value_or(false);
    const auto means = (*s)["means"].value_or(std::int64_t{-1});
    if (!set_line_ok(l.text, 300)) return at_line(n, "said.text: one line");
    if (std::find(kAnswerKinds.begin(), kAnswerKinds.end(), l.kind) == kAnswerKinds.end()) {
      return at_line(n, "said.kind: plain, own, turn, gentle, request, late, doubt, if, ask or other");
    }
    if (means < 0 || static_cast<std::size_t>(means) > q.answers.size()) {
      return at_line(n, "said.means: the answer's number, or 0");
    }
    l.means = static_cast<std::size_t>(means);
    set.lines.push_back(std::move(l));
  }
  set.questions.push_back(std::move(q));
  return std::nullopt;
}

// How the answers of one model fell out, over some of the lines.
struct Tally {
  std::size_t of = 0, with_answer = 0;
  std::size_t right = 0;   // the answer that the line gives
  std::size_t left = 0;    // none, where the line gives none
  std::size_t missed = 0;  // none, where the line gives one: the question is put again
  std::size_t wrong = 0;   // an answer that the line doesn't give
  std::size_t unread = 0;  // of `left` and `missed`: no key could be read, which falls back on none
  void add(const AnswerLine& l, std::optional<std::size_t> picked, bool read) {
    ++of;
    with_answer += l.means > 0 ? 1 : 0;
    unread += read ? 0 : 1;
    if (picked) ++(*picked + 1 == l.means ? right : wrong);
    else ++(l.means == 0 ? left : missed);
  }
  [[nodiscard]] json numbers() const {
    return {{"of", of},         {"with_answer", with_answer}, {"right", right}, {"left", left},
            {"missed", missed}, {"wrong", wrong},             {"unread", unread}};
  }
  [[nodiscard]] std::string words() const {
    return "right " + std::to_string(right) + "/" + std::to_string(with_answer) + ", left alone " +
           std::to_string(left) + "/" + std::to_string(of - with_answer) + ", missed " + std::to_string(missed) +
           ", wrong " + std::to_string(wrong) + (unread > 0 ? ", unread " + std::to_string(unread) : std::string());
  }
};

}  // namespace

bool is_answer_set(std::string_view text) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return false;
  const toml::parse_result parsed = toml::parse(text);
  return parsed && parsed.table()["kind"].value_or(std::string()) == "answers";
}

proto::Expected<AnswerSet, std::string> parse_answer_set(std::string_view text) {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{"line " + std::to_string(unsafe->line) +
                             ": refused before it is parsed: " + unsafe->problem};
  }
  const toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    return proto::Unexpected{"line " + std::to_string(parsed.error().source().begin.line) +
                             ": not valid TOML: " + std::string(parsed.error().description())};
  }
  const toml::table& root = parsed.table();
  if (const auto bad = unknown_key(root, {"schema", "name", "kind", "pack", "question", "list"})) {
    return proto::Unexpected{*bad};
  }
  AnswerSet set;
  if (root["schema"].value_or(std::int64_t{0}) != 1) return proto::Unexpected{std::string("schema must be 1")};
  if (root["kind"].value_or(std::string()) != "answers") return proto::Unexpected{std::string("kind: answers")};
  set.name = root["name"].value_or(std::string());
  set.pack = root["pack"].value_or(std::string());
  if (!set_slug(set.name, 40) || !set_slug(set.pack, 40)) {
    return proto::Unexpected{std::string("name and pack: slugs of at most 40 characters")};
  }
  for (const bool list : {false, true}) {
    const toml::array* all = root[list ? "list" : "question"].as_array();
    if (all == nullptr) continue;
    for (const toml::node& n : *all) {
      const toml::table* t = n.as_table();
      if (t == nullptr) return proto::Unexpected{at_line(n, "question and list: each a table")};
      if (auto bad = read_question(*t, list, set)) return proto::Unexpected{std::move(*bad)};
    }
  }
  if (set.lines.empty() || set.lines.size() > 1000) {
    return proto::Unexpected{std::string("said: 1 to 1000 lines in all")};
  }
  return set;
}

proto::Expected<AnswerAsks, std::string> build_answer_asks(const AnswerSet& set) {
  std::vector<core::ContentError> errors;
  const auto content = content_once(core::builtin_content(), core::Realm::Eval, errors);
  if (!content) return proto::Unexpected{"the built-in content does not load: " + core::describe(errors.front())};
  AnswerAsks out;
  for (std::size_t i = 0; i < set.lines.size(); ++i) {
    const AnswerLine& l = set.lines[i];
    const AnswerQuestion& q = set.questions[l.of];
    if (const auto at = core::answer_meant(l.text, q.answers, "", q.asks)) {
      ++out.by_rule;
      out.rule_wrong += *at + 1 != l.means ? 1 : 0;
      continue;
    }
    proto::DecisionCall call = core::answer_call(q.asks, q.answers, l.text, content->pack.others);
    if (call.messages.empty()) return proto::Unexpected{"line " + l.code + ": its prompt does not render"};
    X1Item item;
    item.id = set.name + "-" + l.code;
    item.pack = set.pack;
    item.kind = "answer";
    item.code = l.code;
    item.turn = 1;
    item.player = l.text;
    item.messages = llm::render_messages(call.messages, llm::CacheMarks::None);
    if (item.id.size() > JobpackCaps::kIdChars) {
      return proto::Unexpected{"line " + l.code + ": its item's id is too long"};
    }
    out.items.push_back(std::move(item));
    out.calls.push_back(std::move(call));
    out.lines.push_back(i);
  }
  if (out.items.empty()) return proto::Unexpected{std::string("the rule settles every line: nothing to ask a model")};
  return out;
}

proto::Expected<X1Jobpack, std::string> answer_jobpack(const AnswerSet& set, const AnswerAsks& asks) {
  const llm::SlotBudget b = llm::default_budget(proto::kDecisions);
  X1Sampling s;
  s.max_tokens = b.max_tokens;
  s.temperature = b.temperature;
  const std::string d = "EldenNet, which answer a line gives (" + set.name + "): " + std::to_string(asks.items.size()) +
                        " lines to invented questions and lists, each asked once on each server, at temperature 0.\n"
                        "Each answer is one key. Load the candidate models in your servers, then press Start.";
  std::vector<const X1Item*> list;
  for (const X1Item& i : asks.items) list.push_back(&i);
  return make_jobpack(set.pack, d, list, s);
}

AnswerResult answer_result(const AnswerSet& set, const AnswerAsks& asks, const X1Import& import) {
  AnswerResult out;
  out.summary = {{"format", "answers-summary/1"},
                 {"set", set.name},
                 {"by_rule", {{"taken", asks.by_rule}, {"wrong", asks.rule_wrong}}},
                 {"models", json::array()}};
  out.printed = "the rule alone took " + std::to_string(asks.by_rule) + " of " + std::to_string(set.lines.size()) +
                " lines, " + std::to_string(asks.rule_wrong) + " of them wrong\n";
  for (const auto& [server, model] : models_of(import)) {
    Tally sure, unsure;
    std::map<std::string, Tally> by;
    json faults = json::array();
    std::string told;
    for (std::size_t i = 0; i < asks.items.size(); ++i) {
      const AnswerLine& l = set.lines[asks.lines[i]];
      const auto at = std::find_if(import.lines.begin(), import.lines.end(), [&](const X1Line& x) {
        return x.id == asks.items[i].id && x.server == server && x.model == model;
      });
      if (at == import.lines.end()) continue;
      std::optional<std::string> key;
      if (at->ok) {
        key = llm::read_schema_answer(at->reply, asks.calls[i]);
        if (!key) key = llm::read_by_meaning(at->reply, asks.calls[i]).key;
      }
      const auto picked = key ? core::answer_of(*key, set.questions[l.of].answers.size()) : std::nullopt;
      (l.unsure ? unsure : sure).add(l, picked, key.has_value());
      by[l.kind].add(l, picked, key.has_value());
      if ((picked ? *picked + 1 : 0) == l.means) continue;
      const std::string how = !picked ? "missed" : "wrong";
      faults.push_back({{"code", l.code}, {"how", how}, {"unsure", l.unsure}, {"picked", picked ? *picked + 1 : 0}});
      told += "    " + l.code + " (" + l.kind + (l.unsure ? ", unsure" : "") + "): " + how + ", " +
              (picked ? std::to_string(*picked + 1) : std::string("none")) + " for " +
              (l.means > 0 ? std::to_string(l.means) : std::string("none")) + "\n";
    }
    json kinds = json::object();
    out.printed += server + " / " + model + ": " + sure.words() + "; lines marked unsure: " + unsure.words() + "\n";
    out.printed += told;
    for (const std::string_view k : kAnswerKinds) {
      if (const auto it = by.find(std::string(k)); it != by.end()) kinds[std::string(k)] = it->second.numbers();
    }
    out.summary["models"].push_back({{"server", server},
                                     {"model", model},
                                     {"sure", sure.numbers()},
                                     {"unsure", unsure.numbers()},
                                     {"kinds", std::move(kinds)},
                                     {"faults", std::move(faults)}});
  }
  if (!import.refused.empty()) out.printed += "refused result lines: " + std::to_string(import.refused.size()) + "\n";
  return out;
}

}  // namespace en::tools
