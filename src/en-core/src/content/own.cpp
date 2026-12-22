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
  enum class Kind : std::uint8_t { Text, List, Choice, Number };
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
    {"knows", "", "knows", K::List, 20, 0, 6},
    {"subjects", "", "subjects", K::List, static_cast<std::uint32_t>(kLayerSubjectWords),
     static_cast<std::uint32_t>(kLayerSubjectChars), static_cast<std::uint32_t>(kLayerSubjectsMax)},
    {"instructions", "", "instructions", K::Text, static_cast<std::uint32_t>(kLayerInstructionWords),
     static_cast<std::uint32_t>(kLayerInstructionChars)},
    {"register", "", "register", K::Choice, 0, 0, 0, layer_read::kRegisterNames},
    {"reply_words_max", "", "reply_words_max", K::Number},
}};
constexpr bool in_order() {
  for (std::size_t i = 0; i < kFields.size(); ++i) {
    if (kFields[i].id != kOwnFields[i]) return false;
  }
  return true;
}
static_assert(in_order(), "kFields follows profile.hpp's kOwnFields");
constexpr std::array<std::string_view, 3> kTables = {"public", "private", "voice"};
constexpr std::array<std::string_view, 5> kHead = {"schema", "id", "rev", "drafted", "seen"};
constexpr std::array<std::string_view, 4> kSeenKeys = {"param", "name_id", "entity", "bar"};

void caps(Findings& f, const OwnField& of, int item, std::string_view s) {
  if (s.empty()) return f.add(of.id, item, true, LayerProblem::Empty);
  if (of.words != 0 && schema::words_of(s) > of.words) f.add(of.id, item, true, LayerProblem::TooManyWords, of.words);
  if (of.chars != 0 && schema::chars_of(s) > of.chars) f.add(of.id, item, true, LayerProblem::TooManyChars, of.chars);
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

}  // namespace

OwnCaps own_caps(std::string_view id) noexcept {
  for (const OwnField& f : kFields) {
    if (f.id == id) return {f.words, f.chars, f.items};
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
  const auto field_at = [](std::string_view table, std::string_view key) {
    return std::find_if(kFields.begin(), kFields.end(),
                        [&](const OwnField& x) { return x.table == table && x.key == key; });
  };
  const auto read = [&](std::string_view table, std::string_view key, const toml::node& n) {
    const auto at = field_at(table, key);
    if (at == kFields.end()) {
      f.add("", -1, true, LayerProblem::UnknownKey);
    } else {
      read_field(f, *at, n, layer.fields);
    }
  };
  for (auto&& [key, node] : *t) {
    const std::string_view k = key.str();
    if (std::find(kHead.begin(), kHead.end(), k) != kHead.end()) continue;
    const toml::table* sub = node.as_table();
    if (sub == nullptr || std::find(kTables.begin(), kTables.end(), k) == kTables.end()) {
      read("", k, node);
      continue;
    }
    for (auto&& [inner, value] : *sub) read(k, inner.str(), value);
  }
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
  out += "rev = " + std::to_string(layer.rev) + "\n";
  if (layer.assisted) out += "drafted = \"assisted\"\n";
  out += "seen = [\n";
  for (const SeenRecord& s : layer.seen) {
    out += "  { param = " + std::to_string(s.param) + ", name_id = " + std::to_string(s.name_id) +
           ", entity = " + std::to_string(s.entity) + ", bar = " + std::to_string(s.bar) + " },\n";
  }
  out += "]\n";
  const auto fields_of = [&](std::string_view table) {
    std::string lines;
    for (const OwnField& f : kFields) {
      const auto it = layer.fields.find(std::string(f.id));
      if (f.table == table && it != layer.fields.end()) lines += std::string(f.key) + " = " + value_text(*it) + "\n";
    }
    return lines;
  };
  out += fields_of("");
  for (const std::string_view table : kTables) {
    if (const std::string lines = fields_of(table); !lines.empty()) out += "\n[" + std::string(table) + "]\n" + lines;
  }
  return out;
}

std::optional<OwnCharacter> own_character(const PersonaLayer& layer, const OwnDefaults& defaults,
                                          const ContentFile& file) {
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
