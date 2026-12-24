// The player's own characters: read, written and made into a bio (own.hpp; profile.hpp; NPC §4.5, §4.7; S15.1.c).
// Every finding is in our own words and names a field and an item, never a value of the file.
#include "own.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include "bio.hpp"
#include "character.hpp"
#include "en/core/profile.hpp"
#include "layer_read.hpp"

namespace en::core {

namespace {

using layer_read::Findings;
using layer_read::toml_string;

// Where each of kOwnFields stands in the file, and its caps: the bio's own (character.cpp's kCharacter, bio.hpp), with
// the player's shorter notes and subjects as a layer's are.
struct OwnField {
  enum class Kind : std::uint8_t { Text, List, Later, Choice, Number };
  std::string_view id;
  std::string_view table;  // empty: at the top
  std::string_view key;
  Kind kind = Kind::Text;
  std::uint32_t words = 0;  // 0: no cap
  std::uint32_t chars = 0;
  std::uint32_t items = 0;
  std::span<const std::string_view> one_of = {};
};
using K = OwnField::Kind;
constexpr std::array<OwnField, kOwnFields.size()> kFields = {{
    {"pronouns", "", "pronouns", K::Choice, 0, 0, 0, bio::kPronouns},
    {"brief", "", "brief", K::Text, 0, 24},
    {"summary", "public", "summary", K::Text, 60},
    {"identity", "", "identity", K::Text, 40},
    {"personality", "private", "personality", K::Text, 80},
    {"cadence", "voice", "cadence", K::Text, 60},
    {"diction", "voice", "diction", K::Text, 40},
    {"knows", "", "knows", K::List, 20, 0, 6},
    {"later", "", "knows_when", K::Later, 20, 0, static_cast<std::uint32_t>(kOwnLaterMax)},
    {"subjects", "", "subjects", K::List, static_cast<std::uint32_t>(kLayerSubjectWords),
     static_cast<std::uint32_t>(kLayerSubjectChars), static_cast<std::uint32_t>(kLayerSubjectsMax)},
    {"instructions", "", "instructions", K::Text, static_cast<std::uint32_t>(kLayerInstructionWords),
     static_cast<std::uint32_t>(kLayerInstructionChars)},
    {"register", "", "register", K::Choice, 0, 0, 0, layer_read::kRegisterNames},
    {"reply_words_max", "", "reply_words_max", K::Number},
}};
// The Tarnished's own bio (profile.hpp's kTarnishedFields): what a stranger sees, by the bio's own caps.
constexpr std::array<OwnField, kTarnishedFields.size()> kTarnished = {{
    {"summary", "public", "summary", K::Text, 60},
    {"appearance", "public", "appearance", K::Text, 40},
}};
constexpr bool in_order(std::span<const OwnField> fields, std::span<const std::string_view> ids) {
  for (std::size_t i = 0; i < fields.size(); ++i) {
    if (fields[i].id != ids[i]) return false;
  }
  return true;
}
static_assert(in_order(kFields, kOwnFields) && in_order(kTarnished, kTarnishedFields), "in profile.hpp's orders");
constexpr std::array<std::string_view, 3> kTables = {"public", "private", "voice"};
constexpr std::array<std::string_view, 5> kHead = {"schema", "id", "rev", "drafted", "seen"};
constexpr std::array<std::string_view, 3> kTarnishedHead = {"schema", "rev", "drafted"};
constexpr std::array<std::string_view, 4> kSeenKeys = {"param", "name_id", "entity", "bar"};

void caps(Findings& f, const OwnField& of, int item, std::string_view s) {
  if (s.empty()) return f.add(of.id, item, true, LayerProblem::Empty);
  if (of.words != 0 && schema::words_of(s) > of.words) f.add(of.id, item, true, LayerProblem::TooManyWords, of.words);
  if (of.chars != 0 && schema::chars_of(s) > of.chars) f.add(of.id, item, true, LayerProblem::TooManyChars, of.chars);
}

// The turn a later truth waits for: `when` is knows('<a world stage>') and nothing else.
constexpr std::string_view kKnowsOpen = "knows('";
constexpr std::string_view kKnowsShut = "')";
std::string later_when(std::string_view turn) {
  return std::string(kKnowsOpen) + std::string(turn) + std::string(kKnowsShut);
}
std::optional<std::string> turn_of(std::string_view when) {
  if (!when.starts_with(kKnowsOpen) || !when.ends_with(kKnowsShut)) return std::nullopt;
  if (when.size() <= kKnowsOpen.size() + kKnowsShut.size()) return std::nullopt;
  when.remove_prefix(kKnowsOpen.size());
  when.remove_suffix(kKnowsShut.size());
  if (!schema::is_slug(when, 48)) return std::nullopt;
  return std::string(when);
}

void read_later(Findings& f, const OwnField& of, const toml::node& n, nlohmann::json& fields) {
  const auto* a = n.as_array();
  if (a == nullptr) return f.add(of.id, -1, true, LayerProblem::WrongType);
  if (a->size() > of.items) f.add(of.id, -1, true, LayerProblem::TooManyItems, of.items);
  nlohmann::json items = nlohmann::json::array();
  for (std::size_t i = 0; i < a->size(); ++i) {
    const int item = static_cast<int>(i);
    const auto* t = a->get(i)->as_table();
    const auto when = t == nullptr ? std::optional<std::string>() : (*t)["when"].value<std::string>();
    const auto text = t == nullptr ? std::optional<std::string>() : (*t)["text"].value<std::string>();
    if (!when || !text || t->size() != 2) return f.add(of.id, item, true, LayerProblem::WrongType);
    caps(f, of, item, *text);
    const auto turn = turn_of(*when);
    if (!turn) f.add(of.id, item, true, LayerProblem::NotAChoice);
    items.push_back({{"text", *text}, {"choice", turn.value_or(std::string())}});
  }
  fields[std::string(of.id)] = std::move(items);
}

void read_field(Findings& f, const OwnField& of, const toml::node& n, nlohmann::json& fields) {
  const auto wrong = [&](int item = -1) { f.add(of.id, item, true, LayerProblem::WrongType); };
  const std::string id(of.id);
  switch (of.kind) {
    case K::Text: {
      const auto* v = n.as_string();
      if (v == nullptr) return wrong();
      caps(f, of, -1, v->get());
      fields[id] = v->get();
      return;
    }
    case K::List: {
      const auto* a = n.as_array();
      if (a == nullptr) return wrong();
      if (a->size() > of.items) f.add(of.id, -1, true, LayerProblem::TooManyItems, of.items);
      nlohmann::json items = nlohmann::json::array();
      for (std::size_t i = 0; i < a->size(); ++i) {
        const auto* v = a->get(i)->as_string();
        if (v == nullptr) return wrong(static_cast<int>(i));
        caps(f, of, static_cast<int>(i), v->get());
        items.push_back(v->get());
      }
      fields[id] = std::move(items);
      return;
    }
    case K::Later: return read_later(f, of, n, fields);
    case K::Choice: {
      const auto* v = n.as_string();
      if (v == nullptr) return wrong();
      if (std::find(of.one_of.begin(), of.one_of.end(), v->get()) == of.one_of.end()) {
        return f.add(of.id, -1, true, LayerProblem::NotAChoice);
      }
      fields[id] = v->get();
      return;
    }
    case K::Number: {
      const auto* v = n.as_integer();
      if (v == nullptr) return wrong();
      if (v->get() < kLayerReplyWordsMin || v->get() > kLayerReplyWordsMax) {
        return f.add(of.id, -1, true, LayerProblem::OutOfRange);
      }
      fields[id] = v->get();
      return;
    }
  }
}

// `seen`: one to kOwnSeenMax records of whole numbers, each with a row or a bar.
bool read_seen(const toml::table& t, std::vector<SeenRecord>& out) {
  const auto* a = t["seen"].as_array();
  if (a == nullptr || a->empty() || a->size() > kOwnSeenMax) return false;
  for (const toml::node& n : *a) {
    const auto* r = n.as_table();
    if (r == nullptr) return false;
    std::array<std::uint32_t, kSeenKeys.size()> v{};
    for (auto&& [k, x] : *r) {
      const auto at = std::find(kSeenKeys.begin(), kSeenKeys.end(), k.str());
      const auto* i = x.as_integer();
      if (at == kSeenKeys.end() || i == nullptr || i->get() < 0 || i->get() > 0xFFFFFFFF) return false;
      v[static_cast<std::size_t>(at - kSeenKeys.begin())] = static_cast<std::uint32_t>(i->get());
    }
    const SeenRecord s{v[0], v[1], v[2], v[3]};
    if (s.param == 0 && s.bar == 0) return false;
    if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
  }
  return true;
}

constexpr std::array<std::string_view, 2> kDrafted = {"hand", "assisted"};
constexpr std::array<schema::Field, 5> kDefaults = {
    schema::required(schema::integer("schema", 1, 1)),
    schema::choice("drafted", kDrafted),
    schema::text("review", 0, 64),
    schema::required(schema::text("brief", 0, 24)),
    schema::required(schema::list("deflections", 3, 5, 20)),
};
constexpr schema::Spec kDefaultsSpec{kDefaults};

// A value as TOML: a string, a whole number or a list of strings, as the fields hold them.
std::string value_text(const nlohmann::json& v) {
  if (v.is_number_integer()) return std::to_string(v.get<std::int64_t>());
  if (!v.is_array()) return toml_string(v.is_string() ? v.get<std::string>() : std::string());
  std::string out = "[";
  for (const auto& x : v) {
    if (x.is_string()) out += (out.size() > 1 ? ", " : "") + toml_string(x.get<std::string>());
  }
  return out + "]";
}

// A file's fields: every key of `t` but its head's, each of `may` in its own table; any other is refused.
void read_fields(Findings& f, const toml::table& t, std::span<const OwnField> may,
                 std::span<const std::string_view> head, PersonaLayer& layer) {
  const auto read = [&](std::string_view table, std::string_view key, const toml::node& n) {
    const auto at =
        std::find_if(may.begin(), may.end(), [&](const OwnField& x) { return x.table == table && x.key == key; });
    if (at == may.end()) {
      f.add("", -1, true, LayerProblem::UnknownKey);
    } else {
      read_field(f, *at, n, layer.fields);
    }
  };
  for (auto&& [key, node] : t) {
    const std::string_view k = key.str();
    if (std::find(head.begin(), head.end(), k) != head.end()) continue;
    const toml::table* sub = node.as_table();
    if (sub == nullptr || std::none_of(may.begin(), may.end(), [&](const OwnField& x) { return x.table == k; })) {
      read("", k, node);
      continue;
    }
    for (auto&& [inner, value] : *sub) read(k, inner.str(), value);
  }
}

// The fields as the file has them: those at the top, then each table's.
std::string fields_text(const PersonaLayer& layer, std::span<const OwnField> may) {
  const auto fields_of = [&](std::string_view table) {
    std::string lines;
    for (const OwnField& f : may) {
      const auto it = layer.fields.find(std::string(f.id));
      if (f.table != table || f.kind == K::Later || it == layer.fields.end()) continue;
      lines += std::string(f.key) + " = " + value_text(*it) + "\n";
    }
    return lines;
  };
  std::string out = fields_of("");
  for (const std::string_view table : kTables) {
    if (const std::string lines = fields_of(table); !lines.empty()) out += "\n[" + std::string(table) + "]\n" + lines;
  }
  for (const OwnField& f : may) {
    const auto it = layer.fields.find(std::string(f.id));
    if (f.kind != K::Later || it == layer.fields.end() || !it->is_array()) continue;
    for (const auto& x : *it) {
      if (!x.is_object()) continue;  // never: the editor's glue writes objects
      out += "\n[[" + std::string(f.key) + "]]\nwhen = " + toml_string(later_when(x.value("choice", std::string()))) +
             "\ntext = " + toml_string(x.value("text", std::string())) + "\n";
    }
  }
  return out;
}

std::string head_text(const PersonaLayer& layer) {
  return "rev = " + std::to_string(layer.rev) + "\n" + (layer.assisted ? "drafted = \"assisted\"\n" : "");
}

}  // namespace

OwnCaps own_caps(std::string_view id) noexcept {
  using Fields = std::span<const OwnField>;
  for (const Fields fields : {Fields(kFields), Fields(kTarnished)}) {
    for (const OwnField& f : fields) {
      if (f.id == id) return {f.words, f.chars, f.items};
    }
  }
  return {};
}

std::string own_id(const SeenRecord& met) {
  if (met.param != 0) return "p" + std::to_string(met.param);
  return met.bar != 0 ? "b" + std::to_string(met.bar) : std::string();
}

bool is_own_id(std::string_view id) noexcept {
  return id.size() >= 2 && id.size() <= 11 && (id[0] == 'p' || id[0] == 'b') && id[1] != '0' &&
         std::all_of(id.begin() + 1, id.end(), [](char c) { return c >= '0' && c <= '9'; });
}

std::optional<OwnDefaults> read_own_defaults(const ContentFile& file, schema::Errors& errors) {
  const std::size_t before = errors.count();
  const auto t = schema::parse(file, kContentFileMaxBytes, errors);
  if (!t) return std::nullopt;
  schema::Checker(file.path, errors).check(*t, kDefaultsSpec, "");
  if (errors.count() != before) return std::nullopt;
  return OwnDefaults{(*t)["brief"].value_or(std::string()), schema::strings_at(*t, "deflections")};
}

std::vector<OwnTurn> own_turns(const ContentFile& stages) {
  std::vector<OwnTurn> out;
  if (stages.text.size() > kContentFileMaxBytes || proto::unsafe_for_toml(stages.text, proto::TomlText::Player)) {
    return out;
  }
  const toml::parse_result parsed = toml::parse(stages.text);
  const toml::array* all = parsed ? parsed.table()["world_stage"].as_array() : nullptr;
  if (all == nullptr) return out;
  for (const toml::node& n : *all) {
    const toml::table* t = n.as_table();
    if (t == nullptr) continue;
    const std::string id = (*t)["id"].value_or(std::string());
    if (!schema::is_slug(id, 48) || (*t)["reach"].value_or(std::string()) == "linked") continue;
    const std::int64_t spoiler = std::clamp<std::int64_t>((*t)["spoiler"].value_or(std::int64_t{0}), 0, 3);
    out.push_back({id, static_cast<std::uint8_t>(spoiler)});
  }
  return out;
}

std::optional<PersonaLayer> read_own(const ContentFile& file, const std::string& id,
                                     std::vector<LayerFinding>& findings) {
  Findings f(file.path, findings);
  const std::optional<toml::table> t = layer_read::table_of(f, file);
  if (!t) return std::nullopt;
  PersonaLayer layer;
  layer.file = file.path;
  layer.persona = id;
  layer.of = LayerOf::Own;
  layer_read::read_head(f, *t, layer);
  if (f.errors()) return std::nullopt;  // a newer format's other keys are its own to know
  if ((*t)["id"].value<std::string>() != id || !read_seen(*t, layer.seen)) f.add("", -1, true, LayerProblem::Seen);
  read_fields(f, *t, kFields, kHead, layer);
  if (!layer.fields.contains("identity") &&
      std::none_of(findings.begin(), findings.end(),
                   [&](const LayerFinding& x) { return x.file == file.path && x.field == "identity"; })) {
    f.add("identity", -1, true, LayerProblem::Empty);
  }
  if (f.errors()) return std::nullopt;
  return layer;
}

std::string own_text(const PersonaLayer& layer) {
  std::string out = "# A character of your own, for someone you have met, written by EldenNet's profile editor (NPC "
                    "§4.7).\n# `seen` holds the game's numbers for them: they get this profile only while all agree.\n";
  out += "schema = " + std::to_string(kLayerSchema) + "\n";
  out += "id = " + toml_string(layer.persona) + "\n";
  out += head_text(layer);
  out += "seen = [\n";
  for (const SeenRecord& s : layer.seen) {
    out += "  { param = " + std::to_string(s.param) + ", name_id = " + std::to_string(s.name_id) +
           ", entity = " + std::to_string(s.entity) + ", bar = " + std::to_string(s.bar) + " },\n";
  }
  out += "]\n";
  return out + fields_text(layer, kFields);
}

std::optional<PersonaLayer> read_tarnished(const ContentFile& file, std::vector<LayerFinding>& findings) {
  Findings f(file.path, findings);
  const std::optional<toml::table> t = layer_read::table_of(f, file);
  if (!t) return std::nullopt;
  PersonaLayer layer;
  layer.file = file.path;
  layer.persona = std::string(kTarnishedId);
  layer.of = LayerOf::Tarnished;
  layer_read::read_head(f, *t, layer);
  if (f.errors()) return std::nullopt;
  read_fields(f, *t, kTarnished, kTarnishedHead, layer);
  if (f.errors()) return std::nullopt;
  return layer;
}

std::string tarnished_text(const PersonaLayer& layer) {
  return "# You, as anyone sees you, written by EldenNet's profile editor (NPC §4.7). Every character you talk with reads "
         "it.\nschema = " +
         std::to_string(kLayerSchema) + "\n" + head_text(layer) + fields_text(layer, kTarnished);
}

std::optional<OwnCharacter> own_character(const PersonaLayer& layer, const OwnDefaults& defaults,
                                          const ContentFile& file, std::span<const OwnTurn> turns) {
  OwnCharacter out;
  out.row.id = layer.persona;
  out.row.file = file.path;
  out.row.character = out.row.own = true;
  out.row.seen = layer.seen;
  // The bio as EldenNet's own files hold one, what the player left out from the defaults.
  toml::table t;
  t.insert_or_assign("schema", 1);
  t.insert_or_assign("id", layer.persona);
  t.insert_or_assign("pronouns", "they");
  t.insert_or_assign("brief", defaults.brief);
  toml::array deflections;
  for (const std::string& d : defaults.deflections) deflections.push_back(d);
  t.insert_or_assign("deflections", std::move(deflections));
  for (const OwnField& f : kFields) {
    const auto it = layer.fields.find(std::string(f.id));
    if (it == layer.fields.end()) continue;
    if (f.kind == K::Later) {
      toml::array later;
      for (const auto& x : *it) {
        const std::string turn = x["choice"].get<std::string>();
        const auto known = std::find_if(turns.begin(), turns.end(), [&](const OwnTurn& o) { return o.id == turn; });
        if (known == turns.end()) continue;  // no turn this EldenNet has: left out, and said (content.cpp)
        later.push_back(toml::table{{"when", later_when(turn)},
                                    {"text", x["text"].get<std::string>()},
                                    {"spoiler", static_cast<std::int64_t>(known->spoiler)}});
      }
      if (!later.empty()) t.insert_or_assign(f.key, std::move(later));
      continue;
    }
    toml::table* at = &t;
    if (!f.table.empty()) {
      if (!t.contains(f.table)) t.insert(f.table, toml::table{});
      at = t.get(f.table)->as_table();
    }
    if (it->is_string()) {
      at->insert_or_assign(f.key, it->get<std::string>());
    } else if (it->is_number_integer()) {
      at->insert_or_assign(f.key, it->get<std::int64_t>());
    } else {
      toml::array list;
      for (const auto& x : *it) list.push_back(x.get<std::string>());
      at->insert_or_assign(f.key, std::move(list));
    }
  }
  std::vector<ContentError> problems;
  schema::Errors errors(problems);
  auto p = read_character(t, file, out.row, errors);
  if (!p) return std::nullopt;
  p->hash = record_hash(p->record.dump());  // its words', so a save that changes none retires no prepared line
  out.persona = std::move(*p);
  return out;
}

}  // namespace en::core
