#include "eval_memory.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>

#include <toml.hpp>

#include "content_once.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/light_check.hpp"
#include "en/core/memory_hygiene.hpp"
#include "en/core/memory_job.hpp"
#include "en/llm/request.hpp"
#include "en/proto/toml_check.hpp"
#include "eval_probes.hpp"  // csv_row
#include "eval_set_parts.hpp"

namespace en::tools {

using nlohmann::json;

namespace {

constexpr std::size_t kTalkFileMax = 32 * 1024, kLineMax = 400, kTalksMax = 64;
constexpr proto::Pt kTalkAt = 3600000, kLineEvery = 20000;  // a talk an hour in, a line every 20 s

std::string word_of(const toml::table& t, std::string_view key) { return t[key].value_or(std::string()); }

std::string joined(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (const std::string& s : v) out += (out.empty() ? "" : sep) + s;
  return out;
}

struct Row {
  const X1Line* line = nullptr;
  std::size_t item = 0;
  std::string code;
  MemoryAsks::Read read;
};

std::vector<Row> rows_of(const MemoryAsks& asks, const X1Import& import) {
  std::map<std::string_view, std::size_t> at;
  for (std::size_t i = 0; i < asks.items().size(); ++i) at.emplace(asks.items()[i].id, i);
  std::vector<Row> out;
  for (const X1Line& l : import.lines) {
    const auto it = at.find(l.id);
    if (it == at.end()) continue;
    Row r;
    r.line = &l;
    r.item = it->second;
    r.code = reply_code(l);
    if (l.ok) r.read = asks.read(r.item, l.reply, l.finish_reason.value_or("stop"));
    out.push_back(std::move(r));
  }
  std::stable_sort(out.begin(), out.end(), [](const Row& a, const Row& b) {
    return std::tie(a.item, a.code) < std::tie(b.item, b.code);
  });
  return out;
}

}  // namespace

// ---- The set ----

bool is_memory_set(std::string_view text) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return false;
  const toml::parse_result parsed = toml::parse(text);
  // The probes of what a character remembers (C11) are of this kind too.
  return parsed && parsed.table()["kind"].value_or(std::string()) == "memory" && !parsed.table().contains("probe");
}

proto::Expected<MemoryTalk, std::string> parse_memory_talk(std::string id, std::string_view text) {
  const auto no = [&](const std::string& what) { return proto::Unexpected{id + ": " + what}; };
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return no("line " + std::to_string(unsafe->line) + ": refused before it is parsed: " + unsafe->problem);
  }
  const toml::parse_result parsed = toml::parse(text);
  if (!parsed) return no("line " + std::to_string(parsed.error().source().begin.line) + ": not valid TOML");
  const toml::table& t = parsed.table();
  for (const auto& [key, value] : t) {
    if (key != "who" && key != "before" && key != "line" && key != "after") {
      return no(at_line(value, "a key that isn't known"));
    }
  }
  MemoryTalk out;
  out.id = id;
  out.who = word_of(t, "who");
  if (!set_slug(out.who, 40)) return no("who: a character's id");
  if (const toml::array* a = t["before"].as_array()) {
    for (const toml::node& n : *a) {
      const toml::table* b = n.as_table();
      if (b == nullptr) return no(at_line(n, "before: a table"));
      MemoryTalk::Before k;
      k.id = word_of(*b, "id");
      k.text = word_of(*b, "text");
      k.basis = word_of(*b, "basis");
      k.about = word_of(*b, "about");
      const auto weight = core::weight_of(word_of(*b, "weight"));
      if (k.id.size() < 2 || k.id[0] != 'k' || !set_line_ok(k.text, 200) || !weight ||
          (k.basis != "said" && k.basis != "seen" && k.basis != "heard") ||
          (k.about != "tarnished" && k.about != "self" && k.about != "world")) {
        return no(at_line(n, "before: id (k1, ...), text, basis, weight and about"));
      }
      k.weight = *weight;
      out.before.push_back(std::move(k));
    }
  }
  if (const toml::array* a = t["line"].as_array()) {
    for (const toml::node& n : *a) {
      const toml::table* l = n.as_table();
      if (l == nullptr) return no(at_line(n, "line: a table"));
      const std::string who = word_of(*l, "who");
      MemoryTalk::Said s{who == "tarnished", word_of(*l, "text")};
      if ((!s.player && who != out.who) || !set_line_ok(s.text, kLineMax)) {
        return no(at_line(n, "line: who (tarnished, or the character) and one line of text"));
      }
      out.lines.push_back(std::move(s));
    }
  }
  if (out.lines.empty()) return no("no [[line]]");
  const toml::table* after = t["after"].as_table();
  if (after == nullptr) return no("no [after]");
  for (const char* key : {"new", "changed", "stays", "over", "wrong"}) {
    const toml::array* a = (*after)[key].as_array();
    if (a == nullptr) return no(std::string("after.") + key + ": a list");
    for (const toml::node& n : *a) out.after.emplace_back(key, n.value_or(std::string()));
  }
  return out;
}

proto::Expected<MemorySet, std::string> parse_memory_set(std::string_view text, const std::filesystem::path& folder) {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{"line " + std::to_string(unsafe->line) +
                             ": refused before it is parsed: " + unsafe->problem};
  }
  const toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    return proto::Unexpected{"line " + std::to_string(parsed.error().source().begin.line) + ": not valid TOML"};
  }
  const toml::table& t = parsed.table();
  MemorySet out;
  out.name = word_of(t, "name");
  out.pack = word_of(t, "pack");
  out.seed = t["seed"].value_or(1);
  out.seeds = t["seeds"].value_or(3);
  const std::string talks = word_of(t, "talks");
  if (t["schema"].value_or(0) != 1 || word_of(t, "kind") != "memory" || !set_slug(out.name, 40) ||
      !set_slug(out.pack, 40) || !set_slug(talks, 40)) {
    return proto::Unexpected{std::string("schema = 1, name, kind = \"memory\", pack and talks, each a slug")};
  }
  if (out.seed < 1 || out.seeds < 1 || out.seeds > 20) {
    return proto::Unexpected{std::string("seed from 1, and seeds 1 to 20")};
  }
  std::vector<std::filesystem::path> files;
  std::error_code ec;
  for (std::filesystem::directory_iterator it(folder / talks, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->path().extension() == ".toml") files.push_back(it->path());
  }
  if (ec || files.empty() || files.size() > kTalksMax) {
    return proto::Unexpected{std::string("talks: a folder beside the set, with 1 to 64 talks")};
  }
  std::sort(files.begin(), files.end());
  for (const std::filesystem::path& p : files) {
    std::ifstream f(p, std::ios::binary);
    std::string body((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (!f || body.size() > kTalkFileMax) return proto::Unexpected{std::string("a talk can't be read")};
    auto talk = parse_memory_talk(p.stem().string(), body);
    if (!talk) return proto::Unexpected{std::move(talk.error())};
    if (!set_slug(talk->id, 40)) return proto::Unexpected{std::string("a talk's file is named by a slug")};
    out.talks.push_back(std::move(*talk));
  }
  return out;
}

// ---- The requests, and their replies as the job takes them ----

struct MemoryAsks::Impl {
  std::shared_ptr<const core::ContentParts> content;
  std::vector<core::JobInput> inputs;
  std::vector<std::string> aliases;
  std::vector<X1Item> items;
  std::vector<std::shared_ptr<const core::LightKeys>> light;  // beside `items`: what a reply is checked for (O224)
};

MemoryAsks::MemoryAsks(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
MemoryAsks::MemoryAsks(MemoryAsks&&) noexcept = default;
MemoryAsks& MemoryAsks::operator=(MemoryAsks&&) noexcept = default;
MemoryAsks::~MemoryAsks() = default;
const std::vector<X1Item>& MemoryAsks::items() const noexcept { return impl_->items; }

proto::Expected<MemoryAsks, std::string> MemoryAsks::make(const MemorySet& set) {
  auto impl = std::make_unique<Impl>();
  std::vector<core::ContentError> errors;
  impl->content = content_once(core::builtin_content(), core::Realm::Game, errors);
  if (!impl->content) return proto::Unexpected{std::string("the content does not load")};
  const core::ContentParts& parts = *impl->content;
  for (const core::CatalogueFlag& f : parts.knowledge.catalogue().flags) impl->aliases.push_back(f.alias);
  std::vector<core::ContentFile> prompts;
  for (const core::ContentFile& f : parts.pack.others) {
    if (f.path.rfind("prompts/memory/", 0) == 0) prompts.push_back(f);
  }
  for (const MemoryTalk& talk : set.talks) {
    const auto who = std::find_if(parts.pack.personas.begin(), parts.pack.personas.end(),
                                  [&](const core::Persona& p) { return p.id == talk.who; });
    if (who == parts.pack.personas.end()) return proto::Unexpected{talk.id + ": who: nobody of that id"};
    proto::db::JobInputResult r;
    r.job.id = 1;
    r.job.persona = talk.who;
    r.job.conv_id = 1;
    r.job.upto_event_id = talk.lines.size();
    if (!talk.before.empty()) {
      std::vector<core::Keepsake> kept;
      std::vector<std::string> summary;
      for (const MemoryTalk::Before& b : talk.before) {
        core::Keepsake k;
        k.id = b.id;
        k.text = b.text;
        k.basis = b.basis == "seen"    ? core::Keepsake::Basis::Seen
                  : b.basis == "heard" ? core::Keepsake::Basis::Heard
                                       : core::Keepsake::Basis::Said;
        k.weight = b.weight;
        k.about = b.about;
        k.refs = {"e:1"};
        summary.push_back(b.text);  // what the summary of that talk told too
        kept.push_back(std::move(k));
      }
      proto::JournalVersion v;
      v.persona = talk.who;
      v.version = 1;
      v.summary = joined(summary, " ");
      v.keepsakes = core::keepsakes_json(kept);
      v.next_keepsake = static_cast<std::uint32_t>(kept.size()) + 1;
      r.journal = std::move(v);
    }
    proto::ConversationRow c;
    c.id = 1;
    c.persona = talk.who;
    c.shown_context = "[]";
    r.conversations.push_back(std::move(c));
    for (std::size_t i = 0; i < talk.lines.size(); ++i) {
      proto::StoredEvent e;
      e.id = static_cast<proto::EventId>(i) + 1;
      e.kind = talk.lines[i].player ? "PlayerSaid" : "NpcSaid";
      e.t_play_ms = kTalkAt + static_cast<proto::Pt>(i) * kLineEvery;
      e.text = talk.lines[i].text;
      e.conv_id = 1;
      e.subject = talk.lines[i].player ? "player" : "persona:" + talk.who;
      e.audience = {proto::AudienceRow{talk.who, proto::How::Direct}};
      r.evidence.push_back(std::move(e));
    }
    core::InputCtx ctx;
    ctx.persona = &*who;
    ctx.knowledge = &parts.knowledge;
    ctx.now = kTalkAt + static_cast<proto::Pt>(talk.lines.size() + 3) * kLineEvery;
    core::JobInput in = core::assemble_input(r, ctx);
    auto messages = core::memory_messages(prompts, in);
    if (!messages) return proto::Unexpected{talk.id + ": the prompt: " + messages.error()};
    X1Item item;
    item.id = set.name + "-" + talk.id;
    item.pack = set.pack;
    item.kind = "memory";
    item.persona = talk.who;
    item.code = talk.id;
    item.repeat = set.seeds;
    item.seed = set.seed;
    item.messages = llm::render_messages(*messages, llm::CacheMarks::None);
    impl->items.push_back(std::move(item));
    impl->light.push_back(parts.speech.light ? core::light_for(*parts.speech.light, talk.who, *messages) : nullptr);
    impl->inputs.push_back(std::move(in));
  }
  return MemoryAsks(std::move(impl));
}

MemoryAsks::Read MemoryAsks::read(std::size_t item, std::string_view reply, std::string_view finish) const {
  const core::JobInput& in = impl_->inputs.at(item);
  core::ValidateCtx ctx;
  ctx.aliases = impl_->aliases;
  ctx.now = in.as_of_pt;
  ctx.light = impl_->light.at(item).get();
  if (const core::SpeechLint* lint = impl_->content->speech.lint.get()) {
    ctx.banned = [lint](std::string_view s) { return core::holds_banned_word(lint->lexicon(), s); };
  }
  const auto v = core::validate_reply(reply, finish, in, ctx);
  Read out;
  if (!v) {
    out.failure = core::to_string(v.error());
    return out;
  }
  out.summary = v->journal.summary;
  out.feeling = v->journal.feeling;
  out.dropped = v->dropped + v->same_moment;
  const auto was = [&](const std::string& id) -> const core::Keepsake* {
    if (!in.journal) return nullptr;
    for (const core::Keepsake& k : in.journal->keepsakes) {
      if (k.id == id) return &k;
    }
    return nullptr;
  };
  const auto one = [&](const core::Keepsake& k, const char* what) {
    out.memories.push_back({what, k.id, k.text, core::to_string(k.basis), std::string(core::weight_word(k.weight)),
                            k.about, joined(k.subjects, "; ")});
  };
  std::set<std::string> there;
  const auto each = [&](const core::Keepsake& k) {
    there.insert(k.id);
    const core::Keepsake* before = was(k.id);
    one(k, before == nullptr ? "new" : before->text == k.text && before->weight == k.weight ? "as it was" : "changed");
  };
  for (const core::Keepsake& k : v->journal.keepsakes) each(k);
  for (const core::Keepsake& k : v->beyond) each(k);
  if (in.journal) {
    for (const core::Keepsake& k : in.journal->keepsakes) {
      if (std::find(v->over.begin(), v->over.end(), k.id) != v->over.end()) {
        one(k, "over");
      } else if (!there.contains(k.id)) {
        one(k, "off the list");
      }
    }
  }
  return out;
}

proto::Expected<X1Jobpack, std::string> memory_jobpack(const MemorySet& set, const MemoryAsks& asks) {
  const llm::SlotBudget b = llm::default_budget(proto::kMemory);
  X1Sampling s;
  s.max_tokens = b.max_tokens;
  s.temperature = b.temperature;
  s.response_format = llm::schema_format(core::memory_schema());
  std::vector<const X1Item*> list;
  for (const X1Item& i : asks.items()) list.push_back(&i);
  char sampling[96];
  std::snprintf(sampling, sizeof sampling, "%d tokens, temperature %.1f, thinking off", s.max_tokens, s.temperature);
  const std::string d =
      "EldenNet's memories (" + set.name + "): " + std::to_string(list.size()) +
      " short talks, and what the character keeps of each; " + std::to_string(set.seeds) + " replies each from seed " +
      std::to_string(set.seed) + ", " + std::to_string(list.size() * static_cast<std::size_t>(set.seeds)) +
      " runs on each server.\nEach item is one prompt made by EldenNet's core, so no item waits on another; each goes "
      "to every server that is up. Sampling as the game's own: " +
      sampling + ".\nLoad the model you use for memories in your servers, then press Start.";
  return make_jobpack(set.pack, d, list, s);
}

// ---- The sheet ----

MemorySheet memory_sheet(const MemorySet& set, const MemoryAsks& asks, const X1Import& import) {
  MemorySheet out;
  const std::vector<Row> rows = rows_of(asks, import);
  out.sheet = csv_row({"talk", "code", "what", "text", "whose word", "matters", "about", "subjects"});
  std::map<std::string, std::size_t> failures, whats;
  std::size_t at = asks.items().size();  // whose [after] stands above
  std::size_t dropped = 0;
  for (const Row& r : rows) {
    const std::string& talk = asks.items()[r.item].code;
    if (r.item != at) {
      at = r.item;
      for (const auto& [key, text] : set.talks[r.item].after) {
        out.sheet += csv_row({talk, "", "should: " + key, text, "", "", "", ""});
      }
    }
    if (!r.line->ok) {
      ++failures["no reply"];
      continue;
    }
    if (!r.read.failure.empty()) {
      ++failures[r.read.failure];
      out.sheet += csv_row({talk, r.code, "asked again: " + r.read.failure, "", "", "", "", ""});
      continue;
    }
    dropped += r.read.dropped;
    out.sheet += csv_row({talk, r.code, "summary", r.read.summary, "", "", "", ""});
    if (!r.read.feeling.empty()) out.sheet += csv_row({talk, r.code, "feeling", r.read.feeling, "", "", "", ""});
    for (const MemoryAsks::Read::One& m : r.read.memories) {
      ++whats[m.what];
      out.sheet += csv_row({talk, r.code, m.what, m.text, m.basis, m.weight, m.about, m.subjects});
    }
  }
  std::ostringstream printed;
  const auto models = models_of(import);
  printed << "memories " << set.name << ": " << import.lines.size() << " results read, " << import.refused.size()
          << " refused, " << models.size() << " models, " << dropped << " sentences left out by the job's rules\n";
  json by_model = json::array();
  for (std::size_t i = 0; i < models.size(); ++i) {
    std::map<std::string, std::size_t> n;
    std::size_t replies = 0, taken = 0;
    for (const Row& r : rows) {
      if (r.line->server != models[i].first || r.line->model != models[i].second) continue;
      ++replies;
      taken += r.line->ok && r.read.failure.empty() ? 1 : 0;
      for (const MemoryAsks::Read::One& m : r.read.memories) ++n[m.what];
    }
    printed << "  model " << i + 1 << ": " << taken << " of " << replies << " replies taken at once";
    json counts = json::object();
    for (const auto& [what, count] : n) {
      printed << ", " << what << " " << count;
      counts[what] = count;
    }
    printed << "\n";
    by_model.push_back({{"server", models[i].first},
                        {"model", models[i].second},
                        {"replies", replies},
                        {"taken", taken},
                        {"memories", std::move(counts)}});
  }
  json fails = json::object();
  for (const auto& [why, count] : failures) {
    fails[why] = count;
    printed << "  asked again for " << why << ": " << count << "\n";
  }
  json refused = json::array();
  for (const X1Refusal& r : import.refused) {
    refused.push_back({{"file", r.file}, {"line", r.line}, {"why", r.why}});
    printed << "  refused: file " << r.file << ", line " << r.line << ": " << r.why << "\n";
  }
  out.summary = {{"schema", 1},          {"kind", "memory-summary"},      {"set", set.name},
                 {"items", asks.items().size()}, {"seeds", set.seeds},    {"dropped", dropped},
                 {"models", std::move(by_model)}, {"asked_again", std::move(fails)}, {"refused", std::move(refused)}};
  out.printed = printed.str();
  return out;
}

}  // namespace en::tools
