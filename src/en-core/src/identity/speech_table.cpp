// identity/speech.toml (speech_table.hpp; NPC §1.3; DESIGN §7.5).
#include "en/core/speech_table.hpp"

#include <algorithm>
#include <array>
#include <toml.hpp>

#include "../content/schema.hpp"
#include "id_toml.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, 2> kHints = {"none", "nothing_to_say"};

constexpr std::array<Field, 6> kDefault = {boolean("perceivable"), boolean("may_speak"), boolean("may_remember"),
                                           choice("hint", kHints), text("brief", 0, 24), text("note", 0, 200)};
constexpr Spec kDefaultSpec{kDefault};

// `match` is checked by hand (an id, a table or an integer pair); the rest by the schema.
constexpr std::array<Field, 7> kEntry = {required(table("match", nullptr)),
                                         boolean("perceivable"),
                                         boolean("may_speak"),
                                         boolean("may_remember"),
                                         choice("hint", kHints),
                                         text("brief", 0, 24),
                                         text("note", 0, 200)};

constexpr std::array<Field, 3> kTop = {required(integer("schema", 1, 1)), table("default", &kDefaultSpec),
                                       tables("entry", 0, 255, nullptr)};

int rank(SpeechMatch::Kind k) { return static_cast<int>(k); }  // the enum's order is the precedence

std::uint64_t width(const SpeechMatch& m) { return std::uint64_t{m.hi} - m.lo; }

void read_flags(const toml::table& t, SpeechEntry& e) {
  e.perceivable = t["perceivable"].value_or(false);
  e.may_speak = t["may_speak"].value_or(false);
  e.may_remember = t["may_remember"].value_or(false);
  e.hint = t["hint"].value_or(std::string("none")) == "nothing_to_say" ? Hint::NothingToSay : Hint::None;
  e.brief = t["brief"].value_or(std::string());
}

}  // namespace

const char* to_string(Hint h) noexcept { return h == Hint::NothingToSay ? "nothing_to_say" : "none"; }

proto::Expected<SpeechTable, std::vector<ContentError>> SpeechTable::parse(const ContentFile& file,
                                                                           std::span<const PersonaRow> rows,
                                                                           std::vector<ContentError>& warnings) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  SpeechTable out;
  const std::optional<toml::table> t = schema::parse(file, kContentFileMaxBytes, errors);
  if (!t) {
    errors.finish();
    return proto::Unexpected{std::move(problems)};
  }
  Checker check(file.path, errors);
  // The top level by hand for `entry`'s items (their `match` has no fixed shape), the rest by the schema.
  for (auto&& [k, v] : *t) {
    const auto f = std::find_if(kTop.begin(), kTop.end(), [&](const Field& x) { return x.key == k.str(); });
    if (f == kTop.end()) {
      check.error(v, "(top)", "has an unknown key " + shown(k.str()));
    } else if (f->key != "entry") {
      check.check_value(v, *f, std::string(f->key));
    }
  }
  if (!t->contains("schema")) errors.add(file.path, 0, "schema: is missing");
  if (const auto* d = (*t)["default"].as_table()) read_flags(*d, out.default_);
  if (const toml::node* entries = t->get("entry")) {
    const auto* a = entries->as_array();
    if (a == nullptr) {
      check.error(*entries, "entry", "must be an array of tables");
    } else {
      for (std::size_t i = 0; i < a->size(); ++i) {
        const std::string at = "entry[" + std::to_string(i) + "]";
        const auto* et = a->get(i)->as_table();
        if (et == nullptr) {
          check.error(*a->get(i), at, "must be a table");
          continue;
        }
        for (auto&& [k, v] : *et) {
          const auto f = std::find_if(kEntry.begin(), kEntry.end(), [&](const Field& x) { return x.key == k.str(); });
          if (f == kEntry.end()) {
            check.error(v, at, "has an unknown key " + shown(k.str()));
          } else if (f->key != "match") {
            check.check_value(v, *f, at + "." + std::string(f->key));
          }
        }
        SpeechEntry e;
        e.line = line_of(*et);
        read_flags(*et, e);
        const toml::node* m = et->get("match");
        if (m == nullptr) {
          errors.add(file.path, e.line, at + ".match: is missing");
          continue;
        }
        std::optional<IdMatch> im = read_id_match(*m, at + ".match", check, IdMatchKeys::Speech);
        if (!im) continue;
        e.match.kind = im->kind == IdMatch::Kind::PersonaRow ? SpeechMatch::Kind::PersonaRow
                       : im->kind == IdMatch::Kind::Persona  ? SpeechMatch::Kind::Persona
                       : im->kind == IdMatch::Kind::Param    ? SpeechMatch::Kind::Param
                       : im->kind == IdMatch::Kind::Range    ? SpeechMatch::Kind::Range
                                                             : SpeechMatch::Kind::Model;
        e.match.persona = im->persona;
        e.match.form = im->form;
        e.match.lo = im->lo;
        e.match.hi = im->hi;
        e.match.model = im->model;
        // A persona's or a persona row's entry names a persona of the pack, and a row it has. A character's voice is
        // its profile's (NPC §1.3), so only an entry for one of its forms names one.
        if (e.match.kind == SpeechMatch::Kind::Persona || e.match.kind == SpeechMatch::Kind::PersonaRow) {
          const auto row =
              std::find_if(rows.begin(), rows.end(), [&](const PersonaRow& r) {
                return r.id == e.match.persona && (!r.character || e.match.kind == SpeechMatch::Kind::PersonaRow);
              });
          if (row == rows.end() || !row->enabled) {
            warnings.push_back(
                ContentError{file.path, e.line, at + ".match.persona: names no enabled persona of the pack"});
          } else if (e.match.kind == SpeechMatch::Kind::PersonaRow &&
                     std::none_of(row->npc_params.begin(), row->npc_params.end(),
                                  [&](const NpcParamRow& p) { return p.form == e.match.form; }) &&
                     !(row->character && !row->bars.empty() && e.match.form == "boss")) {  // a bar's form is "boss"
            errors.add(file.path, e.line, at + ".match.persona_row.form: is no form of the persona's rows");
          }
        }
        out.entries_.push_back(std::move(e));
      }
    }
  }
  // Two entries of equal specificity for the same key.
  for (std::size_t i = 0; i < out.entries_.size(); ++i) {
    for (std::size_t j = i + 1; j < out.entries_.size(); ++j) {
      const SpeechMatch& a = out.entries_[i].match;
      const SpeechMatch& b = out.entries_[j].match;
      if (a.kind != b.kind) continue;
      bool clash = false;
      switch (a.kind) {
        case SpeechMatch::Kind::PersonaRow: clash = a.persona == b.persona && a.form == b.form; break;
        case SpeechMatch::Kind::Persona: clash = a.persona == b.persona; break;
        case SpeechMatch::Kind::Param: clash = a.lo == b.lo; break;
        case SpeechMatch::Kind::Range: clash = width(a) == width(b) && a.lo <= b.hi && b.lo <= a.hi; break;
        case SpeechMatch::Kind::Model: clash = a.model == b.model; break;
      }
      if (clash) {
        errors.add(file.path, out.entries_[j].line,
                   "entry[" + std::to_string(j) + "].match: has the same specificity as entry[" + std::to_string(i) +
                       "] for the same key");
      }
    }
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  std::stable_sort(out.entries_.begin(), out.entries_.end(), [](const SpeechEntry& a, const SpeechEntry& b) {
    if (a.match.kind != b.match.kind) return rank(a.match.kind) < rank(b.match.kind);
    if (a.match.kind == SpeechMatch::Kind::Range) return width(a.match) < width(b.match);
    return false;
  });
  return out;
}

const SpeechEntry* SpeechTable::find(const SpeechKey& key) const noexcept {
  for (const SpeechEntry& e : entries_) {
    const SpeechMatch& m = e.match;
    switch (m.kind) {
      case SpeechMatch::Kind::PersonaRow:
        if (!key.persona.empty() && key.persona == m.persona && key.form == m.form) return &e;
        break;
      case SpeechMatch::Kind::Persona:
        if (!key.persona.empty() && key.persona == m.persona) return &e;
        break;
      case SpeechMatch::Kind::Param:
      case SpeechMatch::Kind::Range:
        if (key.param != 0 && key.param >= m.lo && key.param <= m.hi) return &e;
        break;
      case SpeechMatch::Kind::Model:
        if (key.model == m.model) return &e;
        break;
    }
  }
  return nullptr;
}

const SpeechEntry* SpeechTable::find_form(std::string_view character, std::string_view form) const noexcept {
  for (const SpeechEntry& e : entries_) {
    if (e.match.kind != SpeechMatch::Kind::PersonaRow) break;  // the most specific come first
    if (e.match.persona == character && e.match.form == form) return &e;
  }
  return nullptr;
}

}  // namespace en::core
