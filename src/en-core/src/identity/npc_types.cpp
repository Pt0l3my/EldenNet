// identity/types.toml and the allowance resolver (npc_types.hpp; NPC §1.4; DESIGN §7.6).
#include "en/core/npc_types.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <toml.hpp>

#include "../content/schema.hpp"
#include "id_toml.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, 2> kScriptedNames = {"none", "unknown"};
constexpr std::array<std::string_view, 2> kLifeNames = {"living", "in_death"};

std::string at_index(std::string_view key, std::size_t i) { return std::string(key) + "[" + std::to_string(i) + "]"; }

// The kind a type's id says: its prefix, or the bare type itself.
std::optional<NpcKind> kind_of_id(std::string_view id) {
  if (id == "boss") return NpcKind::Boss;
  if (id == "invader") return NpcKind::Invader;
  if (id == "mount") return NpcKind::Mount;
  if (id == "unknown") return NpcKind::Unknown;
  const std::size_t colon = id.find(':');
  if (colon == std::string_view::npos || !is_slug(id.substr(colon + 1), 32)) return std::nullopt;
  const std::string_view head = id.substr(0, colon);
  if (head == "card" || head == "folk") return NpcKind::Humanoid;  // `folk`: people of no card, who have nothing to say
  if (head == "creature") return NpcKind::Creature;
  if (head == "merchant") return NpcKind::Merchant;
  if (head == "summon") return NpcKind::Summon;
  return std::nullopt;
}

std::uint64_t width(const TypeMatch& m) { return std::uint64_t{m.hi} - m.lo; }

// One allowance table: each key of kAllowKeys a boolean, `reactions` a boolean or a table of catalogue ids.
AllowSet read_allow(const toml::node& n, const std::string& at, Checker& check) {
  AllowSet out;
  const auto* t = n.as_table();
  if (t == nullptr) {
    check.error(n, at, "must be a table");
    return out;
  }
  for (auto&& [k, v] : *t) {
    const std::string path = at + "." + std::string(k.str());
    const std::optional<Allow> key = allow_of(k.str());
    if (!key) {
      check.error(v, at, "has an unknown key " + shown(k.str()));
      continue;
    }
    if (*key == Allow::Reactions && v.is_table()) {
      for (auto&& [rk, rv] : *v.as_table()) {
        const std::optional<Reaction> r = reaction_of(rk.str());
        if (!r) {
          check.error(rv, path, "has a key that is no reaction of the catalogue: " + shown(rk.str()));
        } else if (!rv.is_boolean()) {
          check.error(rv, path + "." + std::string(rk.str()), "must be true or false");
        } else {
          out.reactions[*r] = rv.as_boolean()->get();
        }
      }
      continue;
    }
    if (!v.is_boolean()) {
      check.error(
          v, path,
          *key == Allow::Reactions ? "must be true or false, or a table of reactions" : "must be true or false");
      continue;
    }
    const bool on = v.as_boolean()->get();
    if ((*key == Allow::Actions || *key == Allow::Gestures) && on) {
      check.error(v, path, "cannot be turned on in this version");
      continue;
    }
    out.keys[static_cast<std::size_t>(*key)] = on;
  }
  return out;
}

// One record of `[[boss]]` or `[[named]]`: a row, a range, or a list of rows (`params`), each then a record of its own.
std::vector<ScriptedRecord> read_scripted(const toml::node& n, const std::string& at, Checker& check) {
  const auto* t = n.as_table();
  if (t == nullptr) {
    check.error(n, at, "must be a table");
    return {};
  }
  ScriptedRecord r;
  std::vector<std::uint32_t> rows;
  bool ok = true;
  bool has_match = false;
  bool has_scripted = false;
  for (auto&& [k, v] : *t) {
    const std::string key(k.str());
    if (key == "match") {
      has_match = true;
      const auto* list = v.is_table() && v.as_table()->size() == 1 ? v.as_table()->get_as<toml::array>("params") : nullptr;
      if (list != nullptr) {
        for (const toml::node& row : *list) {
          const auto* i = row.as_integer();
          if (i == nullptr || i->get() <= 0 || i->get() > std::numeric_limits<std::uint32_t>::max() ||
              std::find(rows.begin(), rows.end(), static_cast<std::uint32_t>(i->get())) != rows.end()) {
            check.error(row, at + ".match.params", "must be rows, each once");
            ok = false;
            continue;
          }
          rows.push_back(static_cast<std::uint32_t>(i->get()));
        }
        if (list->empty()) {
          check.error(v, at + ".match.params", "must hold a row");
          ok = false;
        }
        continue;
      }
      const auto m = read_id_match(v, at + ".match", check, IdMatchKeys::Types);
      if (!m || (m->kind != IdMatch::Kind::Param && m->kind != IdMatch::Kind::Range)) {
        if (m) check.error(v, at + ".match", "must be a param, a list of params or a range");
        ok = false;
        continue;
      }
      r.lo = m->lo;
      r.hi = m->hi;
    } else if (key == "scripted") {
      has_scripted = true;
      const auto* s = v.as_string();
      if (s == nullptr || std::find(kScriptedNames.begin(), kScriptedNames.end(), s->get()) == kScriptedNames.end()) {
        check.error(v, at + ".scripted", "must be one of none, unknown");
        ok = false;
        continue;
      }
      r.scripted = s->get() == "none" ? Scripted::None : Scripted::Unknown;
    } else if (key == "note") {
      if (!v.is_string()) check.error(v, at + ".note", "must be a string");
    } else {
      check.error(v, at, "has an unknown key " + shown(key));
      ok = false;
    }
  }
  if (!has_match) check.error(n, at + ".match", "is missing");
  if (!has_scripted) check.error(n, at + ".scripted", "is missing");
  if (!ok || !has_match || !has_scripted) return {};
  if (rows.empty()) return {r};
  std::vector<ScriptedRecord> out;
  out.reserve(rows.size());
  for (const std::uint32_t row : rows) out.push_back(ScriptedRecord{row, row, r.scripted});
  return out;
}

const ScriptedRecord* record_of(const std::vector<ScriptedRecord>& records, std::uint32_t param) {
  // The narrowest record that holds the row.
  const ScriptedRecord* best = nullptr;
  for (const ScriptedRecord& r : records) {
    if (param < r.lo || param > r.hi) continue;
    if (best == nullptr || std::uint64_t{r.hi} - r.lo < std::uint64_t{best->hi} - best->lo) best = &r;
  }
  return best;
}

Scripted scripted_in(const std::vector<ScriptedRecord>& records, std::uint32_t param) {
  const ScriptedRecord* best = record_of(records, param);
  return best != nullptr ? best->scripted : Scripted::Unknown;
}

std::optional<bool> level(const AllowSet& set, Allow key, std::optional<Reaction> reaction) {
  if (key == Allow::Reactions && reaction) {
    if (const auto it = set.reactions.find(*reaction); it != set.reactions.end()) return it->second;
  }
  return set.keys[static_cast<std::size_t>(key)];
}

// The catalogue's [tags] (O193): `race` and `faction`, each a list of distinct words. A key or a list in error is
// reported and left out; the rest are kept.
std::map<std::string, std::vector<std::string>, std::less<>> read_tags(const toml::node& v, Checker& check) {
  std::map<std::string, std::vector<std::string>, std::less<>> out;
  const auto* tw = v.as_table();
  if (tw == nullptr) {
    check.error(v, "tags", "must be a table of word lists");
    return out;
  }
  for (auto&& [wk, wv] : *tw) {
    const std::string name(wk.str());
    if (name != "race" && name != "faction") {
      check.error(wv, "tags", "has an unknown key " + shown(name));
      continue;
    }
    const auto* list = wv.as_array();
    std::vector<std::string> words;
    bool ok = list != nullptr;
    if (ok) {
      for (const toml::node& n : *list) {
        const auto* w = n.as_string();
        if (w == nullptr || !is_slug(w->get(), 32) || std::find(words.begin(), words.end(), w->get()) != words.end()) {
          ok = false;
          break;
        }
        words.push_back(w->get());
      }
    }
    if (!ok) {
      check.error(wv, "tags." + name, "must be a list of distinct words: lower-case letters, digits and '_'");
      continue;
    }
    out[name] = std::move(words);
  }
  return out;
}

}  // namespace

proto::Expected<TagWords, std::vector<ContentError>> TagWords::parse(const ContentFile& file) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  TagWords out;
  if (const std::optional<toml::table> t = schema::parse(file, kContentFileMaxBytes, errors)) {
    Checker check(file.path, errors);
    if (const toml::node* v = t->get("tags")) out.words_ = read_tags(*v, check);
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  return out;
}

bool TagWords::has(std::string_view key, std::string_view word) const noexcept {
  const std::span<const std::string> w = words(key);
  return std::find(w.begin(), w.end(), word) != w.end();
}

std::span<const std::string> TagWords::words(std::string_view key) const noexcept {
  const auto it = words_.find(key);
  return it != words_.end() ? std::span<const std::string>(it->second) : std::span<const std::string>();
}

proto::Expected<TypeTable, std::vector<ContentError>> TypeTable::parse(const ContentFile& file, const CardSet& cards) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  TypeTable out;
  const std::optional<toml::table> t = schema::parse(file, kContentFileMaxBytes, errors);
  if (!t) {
    errors.finish();
    return proto::Unexpected{std::move(problems)};
  }
  Checker check(file.path, errors);
  bool has_schema = false;
  const toml::node* defaults = nullptr;
  for (auto&& [k, v] : *t) {
    const std::string key(k.str());
    if (key == "schema") {
      has_schema = true;
      if (const auto* i = v.as_integer(); i == nullptr || i->get() != 1) check.error(v, "schema", "must be 1");
    } else if (key == "type") {
      const auto* a = v.as_array();
      if (a == nullptr) {
        check.error(v, "type", "must be an array of tables");
        continue;
      }
      for (std::size_t i = 0; i < a->size(); ++i) {
        const std::string at = at_index("type", i);
        const auto* tt = a->get(i)->as_table();
        if (tt == nullptr) {
          check.error(*a->get(i), at, "must be a table");
          continue;
        }
        NpcType ty;
        ty.line = line_of(*tt);
        bool ok = true;
        for (auto&& [tk, tv] : *tt) {
          const std::string tkey(tk.str());
          const std::string path = at + "." + tkey;
          if (tkey == "id") {
            const auto* s = tv.as_string();
            if (s == nullptr || !kind_of_id(s->get())) {
              check.error(tv, path,
                          "must be a type's id: card:, folk:, creature:, merchant: or summon: and an id, or "
                          "boss, invader, mount or unknown");
              ok = false;
            } else {
              ty.id = s->get();
            }
          } else if (tkey == "label") {
            const auto* s = tv.as_string();
            if (s == nullptr || s->get().empty() || chars_of(s->get()) > 32) {
              check.error(tv, path, "must be a label of 1 to 32 characters");
              ok = false;
            } else {
              ty.label = s->get();
            }
          } else if (tkey == "kind") {
            const auto* s = tv.as_string();
            const auto kind = s != nullptr ? npc_kind_of(s->get()) : std::nullopt;
            if (!kind) {
              check.error(tv, path,
                          "must be one of named, merchant, humanoid, creature, boss, invader, summon, mount, "
                          "unknown");
              ok = false;
            } else {
              ty.kind = *kind;
            }
          } else if (tkey == "tags") {
            const auto* tg = tv.as_table();
            if (tg == nullptr) {
              check.error(tv, path, "must be a table of words");
              ok = false;
              continue;
            }
            for (auto&& [gk, gv] : *tg) {
              const auto* s = gv.as_string();
              if (!is_slug(gk.str(), 32) || s == nullptr || !is_slug(s->get(), 32)) {
                check.error(gv, path, "must be a table of words: lower-case letters, digits and '_'");
                ok = false;
                continue;
              }
              ty.tags.emplace(std::string(gk.str()), s->get());
            }
          } else if (tkey == "life") {
            const auto* s = tv.as_string();
            const auto word = s == nullptr ? kLifeNames.end() : std::find(kLifeNames.begin(), kLifeNames.end(), s->get());
            if (word == kLifeNames.end()) {
              check.error(tv, path, "must be one of living, in_death");
              ok = false;
              continue;
            }
            ty.life = word == kLifeNames.begin() ? Life::Living : Life::InDeath;
          } else if (tkey == "match") {
            const auto m = read_id_match(tv, path, check, IdMatchKeys::Types);
            if (!m) {
              ok = false;
              continue;
            }
            if (m->kind == IdMatch::Kind::Persona) {
              check.error(tv, path, "a persona's type is its own slot: no type matches a persona");
              ok = false;
              continue;
            }
            ty.match.kind = m->kind == IdMatch::Kind::Param   ? TypeMatch::Kind::Param
                            : m->kind == IdMatch::Kind::Range ? TypeMatch::Kind::Range
                            : m->kind == IdMatch::Kind::Model ? TypeMatch::Kind::Model
                            : m->kind == IdMatch::Kind::Card  ? TypeMatch::Kind::Card
                                                              : TypeMatch::Kind::Rule;
            ty.match.name = m->name;
            ty.match.lo = m->lo;
            ty.match.hi = m->hi;
            ty.match.model = m->model;
          } else if (tkey == "note") {
            if (!tv.is_string()) check.error(tv, path, "must be a string");
          } else {
            check.error(tv, at, "has an unknown key " + shown(tkey));
            ok = false;
          }
        }
        for (const char* req : {"id", "label", "kind", "match"}) {
          if (!tt->contains(req)) {
            errors.add(file.path, ty.line, at + "." + req + ": is missing");
            ok = false;
          }
        }
        if (!ok) continue;
        if (kind_of_id(ty.id) != ty.kind) {
          errors.add(file.path, ty.line, at + ".kind: is not the kind its id names");
          continue;
        }
        if ((ty.match.kind == TypeMatch::Kind::Card) != (ty.id.rfind("card:", 0) == 0)) {  // `folk` have no card
          errors.add(file.path, ty.line, at + ".match: a card's type matches its card, and only a card's does");
          continue;
        }
        if (ty.match.kind == TypeMatch::Kind::Card && ty.id != "card:" + ty.match.name) {
          errors.add(file.path, ty.line, at + ".id: a card's type is card:<its card's id>");
          continue;
        }
        if (out.type(ty.id) != nullptr) {
          errors.add(file.path, ty.line, at + ".id: is not unique");
          continue;
        }
        if (ty.match.kind == TypeMatch::Kind::Card && cards.find(ty.match.name) == nullptr) continue;  // turned off
        out.types_.push_back(std::move(ty));
      }
    } else if (key == "tags") {
      // O193: the words a tag may take, per key; a type's tags and a persona's are checked against them.
      out.tag_words_.words_ = read_tags(v, check);
    } else if (key == "default") {
      defaults = &v;
    } else if (key == "boss" || key == "named") {
      const auto* a = v.as_array();
      if (a == nullptr) {
        check.error(v, key, "must be an array of tables");
        continue;
      }
      for (std::size_t i = 0; i < a->size(); ++i) {
        auto& to = key == "boss" ? out.bosses_ : out.named_;
        for (const ScriptedRecord& r : read_scripted(*a->get(i), at_index(key, i), check)) to.push_back(r);
      }
    } else {
      check.error(v, "(top)", "has an unknown key " + shown(key));
    }
  }
  if (!has_schema) errors.add(file.path, 0, "schema: is missing");
  // Each type's tags are words of [tags] (O193).
  for (std::size_t i = 0; i < out.types_.size(); ++i) {
    for (const auto& [k, w] : out.types_[i].tags) {
      if (!out.tag_word(k, w)) {
        errors.add(file.path, out.types_[i].line,
                   "type " + shown(out.types_[i].id) + ".tags." + k + ": is no word of [tags]." + k);
      }
    }
  }
  // The shipped allowances, by a kind's name or a type of this file.
  if (defaults != nullptr) {
    if (const auto* dt = defaults->as_table()) {
      for (auto&& [k, v] : *dt) {
        const std::string name(k.str());
        if (!npc_kind_of(name) && out.type(name) == nullptr && !kind_of_id(name)) {
          check.error(v, "default", "has a key that is no kind and no type of this file: " + shown(name));
          continue;
        }
        out.shipped_.emplace(name, read_allow(v, "default." + name, check));
      }
    } else {
      check.error(*defaults, "default", "must be a table");
    }
  }
  // Every enabled card has its type.
  for (const Card& c : cards.cards) {
    if (out.card_type(c.id) == nullptr) errors.add(file.path, 0, "type: no type for the card " + shown(c.id));
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  return out;
}

bool TypeTable::tag_word(std::string_view key, std::string_view word) const noexcept {
  return tag_words_.has(key, word);
}

const NpcType* TypeTable::type(std::string_view id) const noexcept {
  for (const NpcType& t : types_) {
    if (t.id == id) return &t;
  }
  return nullptr;
}

const NpcType* TypeTable::card_type(std::string_view card) const noexcept {
  for (const NpcType& t : types_) {
    if (t.match.kind == TypeMatch::Kind::Card && t.match.name == card) return &t;
  }
  return nullptr;
}

const NpcType* TypeTable::match(std::uint32_t param, std::uint32_t model,
                                std::span<const std::string_view> rules) const noexcept {
  if (param != 0) {
    for (const NpcType& t : types_) {
      if (t.match.kind == TypeMatch::Kind::Param && t.match.lo == param) return &t;
    }
    const NpcType* best = nullptr;
    for (const NpcType& t : types_) {
      if (t.match.kind != TypeMatch::Kind::Range || param < t.match.lo || param > t.match.hi) continue;
      if (best == nullptr || width(t.match) < width(best->match)) best = &t;
    }
    if (best != nullptr) return best;
  }
  for (const NpcType& t : types_) {
    if (t.match.kind == TypeMatch::Kind::Model && t.match.model == model) return &t;
  }
  for (const std::string_view rule : rules) {
    for (const NpcType& t : types_) {
      if (t.match.kind == TypeMatch::Kind::Rule && t.match.name == rule) return &t;
    }
  }
  return nullptr;
}

const AllowSet* TypeTable::shipped(std::string_view kind_or_type) const noexcept {
  const auto it = shipped_.find(kind_or_type);
  return it != shipped_.end() ? &it->second : nullptr;
}

Scripted TypeTable::boss_scripted(std::uint32_t param) const noexcept { return scripted_in(bosses_, param); }
Scripted TypeTable::named_scripted(std::uint32_t param) const noexcept { return scripted_in(named_, param); }
Scripted TypeTable::card_scripted(std::uint32_t param, Scripted card) const noexcept {
  const ScriptedRecord* own = record_of(named_, param);
  return own != nullptr ? own->scripted : card;
}

std::uint32_t TypeTable::boss_family(std::uint32_t param) const noexcept {
  for (const ScriptedRecord& r : bosses_) {
    if (param >= r.lo && param <= r.hi) return r.lo;
  }
  return param;
}

std::uint32_t TypeTable::named_family(std::uint32_t param) const noexcept {
  for (const ScriptedRecord& r : named_) {
    if (param >= r.lo && param <= r.hi) return r.lo;
  }
  return param;
}

namespace {

AllowSlots profile_slots(std::string_view head, std::string_view id) {
  AllowSlots s;
  s.profile = std::string(head) + std::string(id);
  s.type = s.profile;
  s.kind = NpcKind::Named;
  return s;
}

}  // namespace

AllowSlots persona_slots(std::string_view id) { return profile_slots("persona:", id); }
AllowSlots character_slots(std::string_view id) { return profile_slots("character:", id); }
AllowSlots own_slots(std::string_view id) { return profile_slots("mine:", id); }

AllowAnswer allow_answer(const TypeTable& types, const AllowTable& player, const AllowSlots& who, Allow key,
                         std::optional<Reaction> reaction) {
  if (key == Allow::Actions || key == Allow::Gestures) return {};                              // seams (O41)
  if (who.kind == NpcKind::Unknown && (who.type.empty() || who.type == "unknown")) return {};  // locked
  const std::string live = who.live ? "kind:" + std::string(to_string(*who.live)) : std::string();
  const std::string base = "kind:" + std::string(to_string(who.kind));
  for (const std::string* name : {&who.profile, &who.named, &who.type, &live, &base}) {
    if (name->empty()) continue;
    if (const auto it = player.find(*name); it != player.end()) {
      if (const auto v = level(it->second, key, reaction)) return {*v, *name, false};
    }
  }
  const std::string live_kind = who.live ? std::string(to_string(*who.live)) : std::string();
  const std::string base_kind(to_string(who.kind));
  for (const std::string* name : {&who.type, &live_kind, &base_kind}) {
    if (name->empty()) continue;
    if (const AllowSet* s = types.shipped(*name)) {
      if (const auto v = level(*s, key, reaction)) return {*v, *name, true};
    }
  }
  return {};  // nothing says: off
}

bool allowed(const TypeTable& types, const AllowTable& player, const AllowSlots& who, Allow key,
             std::optional<Reaction> reaction) {
  return allow_answer(types, player, who, key, reaction).on;
}

}  // namespace en::core
