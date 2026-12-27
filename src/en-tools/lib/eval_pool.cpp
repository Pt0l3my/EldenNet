#include "eval_pool.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>

#include <toml.hpp>

#include "content_once.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/pool_path.hpp"
#include "en/core/speech_sanitizer.hpp"
#include "en/llm/config.hpp"
#include "en/llm/request.hpp"
#include "en/proto/toml_check.hpp"
#include "eval_probes.hpp"  // csv_row, parse_csv
#include "eval_set_parts.hpp"

namespace en::tools {

using nlohmann::json;

namespace {

constexpr std::array<const char*, 9> kColumns = {"no",      "code",   "who",  "moment",         "against",
                                                 "note",    "line",   "kept", "right (yes|no)"};
constexpr std::size_t kCode = 1, kRight = 8;

std::string opponent_of(const core::PoolKey& key) {
  return key.ctx == core::kCalmCtx ? "own" : key.vs_other() ? "other" : "tarnished";
}
// As a refusal says it: "against another foe".
const char* against_in_words(std::string_view against) {
  return against == "own" ? "to its own side" : against == "other" ? "against another foe" : "against the Tarnished";
}

constexpr std::array kShapes = {core::FightShape::Cry, core::FightShape::Short, core::FightShape::Threat,
                                core::FightShape::Call, core::FightShape::Ask};

// One batch as read, in the sheet's order: by its key, then by its code.
struct Row {
  const X1Line* line = nullptr;
  std::size_t item = 0;
  std::string code;
  PoolAsks::Read read;
};

std::vector<Row> rows_of(const PoolAsks& asks, const X1Import& import) {
  const std::vector<X1Item>& items = asks.items();
  std::map<std::string_view, std::size_t> at;
  for (std::size_t i = 0; i < items.size(); ++i) at.emplace(items[i].id, i);
  std::vector<Row> out;
  for (const X1Line& l : import.lines) {
    const auto it = at.find(l.id);
    if (it == at.end()) continue;
    Row r;
    r.line = &l;
    r.item = it->second;
    r.code = reply_code(l);
    if (l.ok) r.read = asks.read(r.item, l.reply);
    out.push_back(std::move(r));
  }
  std::stable_sort(out.begin(), out.end(), [](const Row& a, const Row& b) {
    return std::tie(a.item, a.code) < std::tie(b.item, b.code);
  });
  return out;
}

PoolScore::Model count(const std::vector<Row>& rows, const std::pair<std::string, std::string>& model) {
  PoolScore::Model m;
  m.server = model.first;
  m.model = model.second;
  for (const Row& r : rows) {
    if (r.line->server != model.first || r.line->model != model.second) continue;
    ++m.batches;
    m.failed += r.line->ok ? 0 : 1;
    m.enough += r.read.enough() ? 1 : 0;
    m.lines += r.read.lines.size();
    m.kept += r.read.kept;
  }
  return m;
}

std::string counted(const PoolScore::Model& m, std::size_t expected, bool one) {
  std::ostringstream p;
  p << m.server << " / " << m.model << ": " << m.batches << (one ? " calls of " : " batches of ") << expected << ", "
    << m.failed << " failed, ";
  if (!one) p << m.enough << " with enough lines at once; ";
  p << m.kept << " lines kept of " << m.lines;
  return p.str();
}

}  // namespace

// ---- The set ----

bool is_pool_set(std::string_view text) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return false;
  const toml::parse_result parsed = toml::parse(text);
  return parsed && parsed.table()["kind"].value_or(std::string()) == "pool";
}

proto::Expected<PoolSet, std::string> parse_pool_set(std::string_view text) {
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
  static constexpr std::array<std::string_view, 8> kSetKeys = {"schema", "name",  "kind", "pack",
                                                               "seed",   "seeds", "one",  "ask"};
  for (auto&& [k, v] : root) {
    if (std::find(kSetKeys.begin(), kSetKeys.end(), k.str()) == kSetKeys.end()) {
      return proto::Unexpected{at_line(v, "an unknown key")};
    }
  }
  PoolSet set;
  if (root["schema"].value_or(std::int64_t{0}) != 1) return proto::Unexpected{std::string("schema must be 1")};
  if (root["kind"].value_or(std::string()) != "pool") return proto::Unexpected{std::string("kind: pool")};
  set.name = root["name"].value_or(std::string());
  set.pack = root["pack"].value_or(std::string());
  if (!set_slug(set.name, 16) || !set_slug(set.pack, 40)) {
    return proto::Unexpected{std::string("name and pack: slugs of at most 16 and 40 characters")};
  }
  const auto seed = root["seed"].value_or(std::int64_t{1});
  const auto seeds = root["seeds"].value_or(std::int64_t{2});
  if (seed < 0 || seed > 100000000) return proto::Unexpected{std::string("seed: 0 to 100,000,000")};  // a date fits
  if (seeds < 1 || seeds > 10) return proto::Unexpected{std::string("seeds: 1 to 10")};
  set.seed = static_cast<int>(seed);
  set.seeds = static_cast<int>(seeds);
  if (root.contains("one") && !root["one"].is_boolean()) return proto::Unexpected{std::string("one: true or false")};
  set.one = root["one"].value_or(false);
  const toml::array* asks = root["ask"].as_array();
  if (asks == nullptr || asks->empty() || asks->size() > 200) return proto::Unexpected{std::string("ask: 1 to 200")};
  static constexpr std::array<std::string_view, 8> kKeys = {"who",     "card",    "variant", "stage",
                                                            "moments", "against", "recent",  "note"};
  static constexpr std::array<std::string_view, 7> kOneKeys = {"shapes", "state",    "near",        "just_now",
                                                               "ring",   "may_name", "struck_first"};
  for (const toml::node& n : *asks) {
    const toml::table* t = n.as_table();
    if (t == nullptr) return proto::Unexpected{at_line(n, "ask: each a table")};
    for (auto&& [k, v] : *t) {
      if (std::find(kKeys.begin(), kKeys.end(), k.str()) != kKeys.end()) continue;
      if (std::find(kOneKeys.begin(), kOneKeys.end(), k.str()) == kOneKeys.end()) {
        return proto::Unexpected{at_line(v, "ask: an unknown key")};
      }
      if (!set.one) return proto::Unexpected{at_line(v, "ask: a key of a set with one = true")};
    }
    PoolAsk a;
    a.source_line = n.source().begin.line;
    // A list of short texts, absent or with one at least.
    const auto list = [&](const char* key, std::size_t most, auto&& ok, std::vector<std::string>& into) {
      const toml::node* node = t->get(key);
      if (node == nullptr) return true;
      const toml::array* values = node->as_array();
      if (values == nullptr || values->empty() || values->size() > most) return false;
      for (const toml::node& x : *values) {
        const auto v = x.value<std::string>();
        if (!v || !ok(*v) || std::find(into.begin(), into.end(), *v) != into.end()) return false;
        into.push_back(*v);
      }
      return true;
    };
    const auto id = [](const std::string& v) { return set_slug(v, 40); };
    const auto line = [](const std::string& v) { return set_line_ok(v, 200); };
    if (!list("who", 100, id, a.who)) return proto::Unexpected{at_line(n, "ask.who: a list of ids, each once")};
    a.card = (*t)["card"].value_or(std::string());
    a.variant = (*t)["variant"].value_or(std::string());
    a.stage = (*t)["stage"].value_or(std::string());
    a.note = (*t)["note"].value_or(std::string());
    const bool card = set_slug(a.card, 40) && set_slug(a.variant, 40);
    if (a.who.empty() ? !card : !a.card.empty() || !a.variant.empty()) {
      return proto::Unexpected{at_line(n, "ask: who, or a card and its variant")};
    }
    if (t->contains("stage") && (a.who.size() != 1 || !set_slug(a.stage, 40))) {
      return proto::Unexpected{at_line(n, "ask.stage: a stage's id, with one in who")};
    }
    if (t->contains("note") && !set_line_ok(a.note, 300)) {
      return proto::Unexpected{at_line(n, "ask.note: one line of at most 300 characters")};
    }
    if (!list("moments", 40, line, a.moments)) return proto::Unexpected{at_line(n, "ask.moments: a list, each once")};
    const auto side = [](const std::string& v) { return v == "tarnished" || v == "other" || v == "own"; };
    if (!list("against", 3, side, a.against)) {
      return proto::Unexpected{at_line(n, "ask.against: tarnished, other or own, each once")};
    }
    if (a.against.empty()) a.against = {"tarnished"};
    if (!list("recent", core::kPoolRecentLines, line, a.recent)) {
      return proto::Unexpected{at_line(n, "ask.recent: at most six lines, each once")};
    }
    std::vector<std::string> shapes;
    const auto shape = [](const std::string& v) {
      return std::any_of(kShapes.begin(), kShapes.end(), [&](core::FightShape s) { return v == core::to_string(s); });
    };
    if (!list("shapes", kShapes.size(), shape, shapes)) {
      return proto::Unexpected{at_line(n, "ask.shapes: cry, short, threat, call or ask, each once")};
    }
    if (shapes.empty()) shapes = {core::to_string(core::FightShape::Short)};
    for (const std::string& s : shapes) {
      const auto of = [&](core::FightShape x) { return s == core::to_string(x); };
      a.shapes.push_back(*std::find_if(kShapes.begin(), kShapes.end(), of));
    }
    a.moment.state = (*t)["state"].value_or(std::string());
    if (t->contains("state") && a.moment.state != "hurt" && a.moment.state != "badly hurt") {
      return proto::Unexpected{at_line(n, "ask.state: hurt or badly hurt")};
    }
    const auto mates = (*t)["near"].value_or(std::int64_t{t->contains("near") ? -1 : 0});
    if (mates < 0 || mates > 9) return proto::Unexpected{at_line(n, "ask.near: 0 to 9")};
    a.moment.mates = static_cast<std::size_t>(mates);
    a.moment.just_now = (*t)["just_now"].value_or(std::string());
    if (t->contains("just_now") && (!line(a.moment.just_now) || mates == 0)) {
      return proto::Unexpected{at_line(n, "ask.just_now: a line, with one of its own near to say it")};
    }
    if (!list("ring", core::kPoolRecentLines, line, a.moment.ring)) {
      return proto::Unexpected{at_line(n, "ask.ring: at most six lines, each once")};
    }
    if (t->contains("may_name") && !(*t)["may_name"].is_boolean()) {
      return proto::Unexpected{at_line(n, "ask.may_name: true or false")};
    }
    a.may_name = (*t)["may_name"].value_or(false);
    if (t->contains("struck_first")) {
      using When = core::StruckFirst::When;
      const auto said = (*t)["struck_first"].value_or(std::string());
      if (said != "now" && said != "earlier") return proto::Unexpected{at_line(n, "ask.struck_first: now or earlier")};
      a.struck_first = said == "now" ? When::Now : When::Earlier;
    }
    if (mates == 0 && std::find(a.shapes.begin(), a.shapes.end(), core::FightShape::Call) != a.shapes.end()) {
      return proto::Unexpected{at_line(n, "ask.shapes: a call only with one of its own near")};
    }
    set.asks.push_back(std::move(a));
  }
  return set;
}

// ---- The batches ----

struct PoolAsks::Impl {
  std::shared_ptr<const core::ContentParts> content;
  core::SpeechSanitizer sanitizer;
  struct One {
    const core::Card* card = nullptr;
    core::PoolKey key;
    std::vector<std::string> recent;
    std::string note;
    bool alone = false;  // one line, as the fight goes
  };
  std::vector<One> keys;
  std::vector<X1Item> items;
};

PoolAsks::PoolAsks(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
PoolAsks::PoolAsks(PoolAsks&&) noexcept = default;
PoolAsks& PoolAsks::operator=(PoolAsks&&) noexcept = default;
PoolAsks::~PoolAsks() = default;

const std::vector<X1Item>& PoolAsks::items() const noexcept { return impl_->items; }
const std::string& PoolAsks::note(std::size_t item) const { return impl_->keys.at(item).note; }

proto::Expected<PoolAsks, std::string> PoolAsks::make(const PoolSet& set) {
  std::vector<core::ContentError> errors;
  auto impl = std::make_unique<Impl>();
  impl->content = content_once(core::builtin_content(), core::Realm::Eval, errors);
  if (!impl->content) {
    return proto::Unexpected{"the built-in content does not load: " + core::describe(errors.front())};
  }
  const core::ContentParts& content = *impl->content;
  std::set<std::string> ids;
  for (const PoolAsk& a : set.asks) {
    const std::string where = "ask (line " + std::to_string(a.source_line) + "): ";
    struct Speaker {
      const core::Card* card = nullptr;
      const core::Persona* persona = nullptr;
      std::string id, variant;
    };
    std::vector<Speaker> speakers;
    for (const std::string& id : a.who) {
      const core::Persona* persona = content.pack.persona(id);
      if (persona == nullptr) return proto::Unexpected{where + "nobody has the id " + id};
      const auto cards = content.identity.persona_cards();
      const auto card = std::find_if(cards.begin(), cards.end(), [&](const auto& c) { return persona_of(c) == id; });
      if (card == cards.end() || card->variants.empty()) return proto::Unexpected{where + id + " does not fight"};
      speakers.push_back({&*card, persona, id, a.stage.empty() ? card->variants.front().id : a.stage});
    }
    if (a.who.empty()) {
      const core::Card* card = content.identity.cards().find(a.card);
      if (card == nullptr) return proto::Unexpected{where + "no such card"};
      speakers.push_back({card, nullptr, a.card, a.variant});
    }
    for (const Speaker& s : speakers) {
      const auto& variants = s.card->variants;
      const auto v = std::find_if(variants.begin(), variants.end(), [&](const auto& x) { return x.id == s.variant; });
      if (v == variants.end()) {
        return proto::Unexpected{where + s.id + (s.persona != nullptr ? " has no such stage to fight at"
                                                                      : " has no such variant")};
      }
      if (set.one && s.persona != nullptr) {
        const auto& stages = s.persona->stages;
        const auto st = std::find_if(stages.begin(), stages.end(), [&](const auto& x) { return x.id == s.variant; });
        if (st != stages.end() && st->written) {
          return proto::Unexpected{where + s.id + " says the written lines alone at that stage"};
        }
      }
      std::vector<core::PoolKey> keys = core::pool_keys(*s.card, s.variant, content.triggers, {}, s.persona);
      if (s.persona == nullptr && !set.one) {
        for (core::PoolKey& k : core::calm_keys(*s.card, s.variant, content.triggers)) keys.push_back(std::move(k));
      }
      std::vector<std::string> moments = a.moments;
      for (const core::PoolKey& k : keys) {
        if (a.moments.empty() && std::find(moments.begin(), moments.end(), k.trigger) == moments.end()) {
          moments.push_back(k.trigger);
        }
      }
      for (const std::string& moment : moments) {
        for (const std::string& against : a.against) {
          const auto k = std::find_if(keys.begin(), keys.end(), [&](const core::PoolKey& x) {
            return x.trigger == moment && opponent_of(x) == against;
          });
          if (k == keys.end()) {
            if (a.moments.empty()) continue;  // every key there is: one met by the Tarnished alone has no other
            return proto::Unexpected{where + s.id + ": no lines are prepared for " + moment + " " +
                                     against_in_words(against)};
          }
          const auto variant = static_cast<std::uint8_t>(v - variants.begin());
          const auto add = [&](const proto::Expected<std::vector<proto::Message>, std::string>& messages,
                               const char* shape) -> std::string {
            if (!messages) return where + messages.error();
            X1Item item;
            item.id = set.name + "-" + s.id + (a.stage.empty() && s.persona != nullptr ? "" : "-" + s.variant) + "-" +
                      moment + (against == "own" ? "-n" : against == "other" ? "-o" : "-t") +
                      (shape != nullptr ? std::string("-") + shape : std::string());
            std::replace(item.id.begin(), item.id.end(), ':', '_');
            item.pack = set.pack;
            item.kind = "pool";
            item.persona = s.id;
            item.register_name = s.variant;
            item.code = shape != nullptr ? moment + ", " + shape : moment;
            item.state = against;
            item.turn = 1;
            item.repeat = set.seeds;
            item.seed = set.seed;
            item.messages = llm::render_messages(*messages, llm::CacheMarks::None);
            if (item.id.size() > JobpackCaps::kIdChars) return where + "an item's id is too long";
            if (!ids.insert(item.id).second) {
              return where + (shape != nullptr ? "the same call twice: " : "the same batch twice: ") + item.id;
            }
            impl->items.push_back(std::move(item));
            impl->keys.push_back({s.card, *k, a.recent, a.note, shape != nullptr});
            return {};
          };
          std::string problem;
          if (set.one) {
            // The program's choices for the moment (barks.cpp's ask), which the set makes here.
            for (const core::FightShape shape : a.shapes) {
              core::FightAsk ask;
              ask.card = s.card;
              ask.variant = variant;
              ask.persona = s.persona;
              ask.key = *k;
              ask.shape = shape;
              ask.may_name = a.may_name && against == "tarnished" && shape != core::FightShape::Call;
              ask.moment = a.moment;
              if (against == "tarnished") ask.struck_first = a.struck_first;
              ask.said = a.recent;
              problem = add(core::fight_messages(content.pack.others, ask), core::to_string(shape));
              if (!problem.empty()) break;
            }
          } else {
            core::PoolPromptInput in;
            in.card = s.card;
            in.variant = variant;
            in.persona = s.persona;
            in.key = *k;
            in.recent = a.recent;
            problem = add(core::pool_messages(content.pack.others, in), nullptr);
          }
          if (!problem.empty()) return proto::Unexpected{problem};
        }
      }
    }
  }
  return PoolAsks(std::move(impl));
}

PoolAsks::Read PoolAsks::read(std::size_t item, std::string_view reply) const {
  Read out;
  const Impl::One& one = impl_->keys.at(item);
  std::optional<std::vector<std::string>> lines;
  if (!one.alone) {
    lines = core::parse_pool_reply(reply);
  } else if (out.needed = 1; !trimmed(reply).empty()) {
    lines = {std::string(reply)};  // the whole answer is the line, as the game takes it
  }
  if (!lines) return out;
  out.readable = true;
  core::PoolChecks checks;
  checks.card = one.card;
  checks.words = &impl_->content->identity.cards().words;
  checks.lexicon = &impl_->content->speech.lint->lexicon();
  checks.sanitizer = &impl_->sanitizer;
  checks.key_lines = one.recent;
  checks.alone = one.alone;
  core::PoolBatch batch = core::validate_pool_batch(one.key, *lines, checks);
  out.kept = batch.accepted.size();
  std::map<std::size_t, std::string> why;
  for (const core::PoolRejection& r : batch.rejected) {
    std::string w = core::to_string(r.why);
    if (r.rule) w += std::string("/") + core::to_string(*r.rule);
    if (r.hard) w += std::string("/") + hard_name(static_cast<std::size_t>(*r.hard));
    why.emplace(r.index, std::move(w));
  }
  std::size_t next = 0;
  for (std::size_t i = 0; i < lines->size(); ++i) {
    const auto no = why.find(i);
    if (no != why.end()) {
      out.lines.push_back({trimmed((*lines)[i]), no->second});
    } else if (next < batch.accepted.size()) {
      out.lines.push_back({std::move(batch.accepted[next++]), {}});
    }
  }
  return out;
}

PoolAsks::Written PoolAsks::written(std::size_t item) const {
  const Impl::One& one = impl_->keys.at(item);
  Written out;
  out.label = one.card->label_fallback;
  for (const core::CardVariant& v : one.card->variants) {
    if (v.id == one.key.variant) out.manner = v.temperament;
  }
  if (const auto* seeds = one.card->seed_of(one.key.variant, one.key.base())) {
    out.lines.assign(seeds->begin(), seeds->end());
  }
  return out;
}

proto::Expected<X1Jobpack, std::string> pool_jobpack(const PoolSet& set, const PoolAsks& asks) {
  const llm::SlotBudget b = llm::default_budget(set.one ? proto::kBarkFight : proto::kBarkPool);
  X1Sampling s;
  s.max_tokens = b.max_tokens;
  s.temperature = b.temperature;
  if (!set.one) s.response_format = llm::schema_format(core::pool_schema());
  std::set<std::string> who;
  std::vector<const X1Item*> list;
  for (const X1Item& i : asks.items()) {
    who.insert(i.persona);
    list.push_back(&i);
  }
  char sampling[96];
  std::snprintf(sampling, sizeof sampling, "%d tokens, temperature %.1f, thinking off", s.max_tokens, s.temperature);
  const std::string d =
      (set.one ? "EldenNet's lines as a fight goes (" : "EldenNet's prepared lines (") + set.name + "): " +
      std::to_string(list.size()) + (set.one ? " calls for one line each, by " : " batches of shouts for ") +
      std::to_string(who.size()) + " fighters, " + std::to_string(set.seeds) + " replies each from seed " +
      std::to_string(set.seed) + ", " + std::to_string(list.size() * static_cast<std::size_t>(set.seeds)) +
      " runs on each server.\nEach item is one prompt made by EldenNet's core, so no item waits on another; each goes "
      "to every server that is up. Sampling as the game's own: " +
      sampling + ".\nLoad the candidate models in your servers, then press Start.";
  return make_jobpack(set.pack, d, list, s);
}

// ---- The taste test's lines ----

json pool_taste(const PoolSet& set, const PoolAsks& asks, const X1Import& import) {
  json keys = json::array();
  std::map<std::size_t, std::size_t> at;  // the item, and its place in `keys`
  std::set<std::tuple<std::size_t, std::string, std::string, std::string>> seen;
  for (std::size_t i = 0; i < asks.items().size(); ++i) {
    const X1Item& item = asks.items()[i];
    PoolAsks::Written w = asks.written(i);
    at.emplace(i, keys.size());
    keys.push_back({{"id", item.id},
                    {"who", item.persona},
                    {"variant", item.register_name},
                    {"label", w.label},
                    {"manner", w.manner},
                    {"moment", item.code},
                    {"against", item.state},
                    {"written", std::move(w.lines)},
                    {"prepared", json::array()}});
  }
  for (const Row& r : rows_of(asks, import)) {
    for (const PoolAsks::Read::Line& l : r.read.lines) {
      if (!l.refused.empty() || !seen.emplace(r.item, r.line->server, r.line->model, l.text).second) continue;
      keys[at.at(r.item)]["prepared"].push_back(
          {{"server", r.line->server}, {"model", r.line->model}, {"line", l.text}});
    }
  }
  return {{"schema", 1}, {"set", set.name}, {"keys", std::move(keys)}};
}

// ---- The sheet ----

PoolSheet pool_sheet(const PoolSet& set, const PoolAsks& asks, const X1Import& import) {
  PoolSheet out;
  const std::vector<Row> rows = rows_of(asks, import);
  out.sheet = csv_row(std::vector<std::string>(kColumns.begin(), kColumns.end()));
  std::size_t number = 0, unreadable = 0;
  std::map<std::string, std::size_t> why;
  for (const Row& r : rows) {
    const X1Item& i = asks.items()[r.item];
    unreadable += r.line->ok && !r.read.readable ? 1 : 0;
    for (std::size_t n = 0; n < r.read.lines.size(); ++n) {
      const PoolAsks::Read::Line& l = r.read.lines[n];
      const bool kept = l.refused.empty();
      if (!kept) ++why[l.refused];
      out.sheet += csv_row({std::to_string(++number), r.code + "-" + std::to_string(n + 1),
                            i.persona + ", " + i.register_name, i.code, i.state, asks.note(r.item), l.text,
                            kept ? "yes" : l.refused, kept ? "" : "-"});
    }
  }
  const std::size_t expected = asks.items().size() * static_cast<std::size_t>(set.seeds);
  std::ostringstream printed;
  const auto models = models_of(import);
  printed << "pool " << set.name << ": " << import.lines.size() << " results read, " << import.refused.size()
          << " refused, " << models.size() << " models, " << number << " lines, " << unreadable
          << (set.one ? " replies with no word\n" : " replies with no list\n");
  json list = json::array();
  for (std::size_t i = 0; i < models.size(); ++i) {
    const PoolScore::Model m = count(rows, models[i]);
    list.push_back({{"server", m.server},
                    {"model", m.model},
                    {"batches", m.batches},
                    {"expected", expected},
                    {"failures", m.failed},
                    {"enough", m.enough},
                    {"lines", m.lines},
                    {"kept", m.kept}});
    printed << "  model " << i + 1 << ": " << counted(m, expected, set.one) << "\n";
  }
  json reasons = json::object();
  for (const auto& [w, n] : why) {
    reasons[w] = n;
    printed << "  refused by " << w << ": " << n << "\n";
  }
  json refused = json::array();
  for (const X1Refusal& r : import.refused) {
    refused.push_back({{"file", r.file}, {"line", r.line}, {"why", r.why}});
    printed << "  refused: file " << r.file << ", line " << r.line << ": " << r.why << "\n";
  }
  out.summary = {{"schema", 1},
                 {"kind", "pool-summary"},
                 {"set", set.name},
                 {"items", asks.items().size()},
                 {"seeds", set.seeds},
                 {"unreadable", unreadable},
                 {"models", std::move(list)},
                 {"refused_by", std::move(reasons)},
                 {"refused", std::move(refused)}};
  out.printed = printed.str();
  return out;
}

// ---- The score ----

PoolScore score_pool_sheet(const PoolSet& set, const PoolAsks& asks, const X1Import& import, std::string_view sheet) {
  PoolScore out;
  const std::vector<Row> rows = rows_of(asks, import);
  const auto fail = [&](std::string why) {
    out.printed = "pool " + set.name + ": the sheet is not scored\n  " + why + "\n";
    out.problems.push_back(std::move(why));
    return out;
  };
  const auto cells = parse_csv(sheet);
  if (!cells) return fail(cells.error());
  if (cells->empty() || !std::equal(cells->front().begin(), cells->front().end(), kColumns.begin(), kColumns.end())) {
    return fail("the first row is not this sheet's header");
  }
  std::map<std::string, bool, std::less<>> kept;  // each line's code: whether the reader is asked about it
  for (const Row& r : rows) {
    for (std::size_t n = 0; n < r.read.lines.size(); ++n) {
      kept.emplace(r.code + "-" + std::to_string(n + 1), r.read.lines[n].refused.empty());
    }
  }
  std::map<std::string, bool, std::less<>> right;
  for (std::size_t i = 1; i < cells->size(); ++i) {
    const std::vector<std::string>& c = (*cells)[i];
    const std::string where = "row " + std::to_string(i + 1) + ": ";
    if (c.size() != kColumns.size()) return fail(where + "not nine cells");
    const auto it = kept.find(c[kCode]);
    if (it == kept.end()) return fail(where + "its code is no line's of these results");
    if (it->second ? c[kRight] != "yes" && c[kRight] != "no" : c[kRight] != "-") {
      return fail(where + "a kept line is answered yes or no, a refused one keeps its dash");
    }
    if (!right.emplace(c[kCode], c[kRight] == "yes").second) return fail(where + "its code twice");
  }
  if (right.size() != kept.size()) return fail("a line of these results has no row in the sheet");
  const std::size_t expected = asks.items().size() * static_cast<std::size_t>(set.seeds);
  std::ostringstream printed;
  printed << "pool " << set.name << ": " << right.size() << " lines in the sheet\n";
  for (const auto& model : models_of(import)) {
    PoolScore::Model m = count(rows, model);
    for (const Row& r : rows) {
      if (r.line->server != model.first || r.line->model != model.second) continue;
      for (std::size_t n = 0; n < r.read.lines.size(); ++n) {
        m.right += right.at(r.code + "-" + std::to_string(n + 1)) ? 1 : 0;
      }
    }
    printed << "  " << counted(m, expected, set.one) << "; " << m.right << " of those right\n";
    out.models.push_back(std::move(m));
  }
  out.printed = printed.str();
  return out;
}

}  // namespace en::tools
