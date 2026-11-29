#pragma once
// The `match` forms the identity files share (NPC §1.3, §1.4): exactly one of `persona = id`, `persona_row = {persona,
// form}`, `param = u32`, `range = [lo, hi]` or `model = u32`, and in types.toml also `card = id` or `rule = <a kind
// rule in code>`; and the verification fields the checks record, the cards' ranges and types.toml's records share
// (`verified`, `evidence`, a `ci:` item verifying in the eval's realm alone, as the flag catalogue's aliases do).
// Internal to en-core.
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <toml.hpp>

#include "../content/schema.hpp"
#include "en/core/checks.hpp"

namespace en::core {

struct IdMatch {
  enum class Kind : std::uint8_t { PersonaRow, Persona, Param, Range, Model, Card, Rule };
  Kind kind = Kind::Param;
  std::string persona;   // PersonaRow, Persona
  std::string form;      // PersonaRow
  std::uint32_t lo = 0;  // Param (lo == hi), Range
  std::uint32_t hi = 0;
  std::uint32_t model = 0;
  std::string name;  // Card: the card's id; Rule: the rule's name
};

enum class IdMatchKeys : std::uint8_t { Speech, Types };

// The kind rules in code that types.toml's `match = { rule = ... }` may name (who.hpp applies them).
inline constexpr std::array<std::string_view, 5> kKindRules = {"boss", "invader", "summon_npc", "summon_spirit",
                                                               "mount"};

inline std::optional<std::uint32_t> u32_of(const toml::node& n) {
  const auto* i = n.as_integer();
  if (i == nullptr || i->get() < 0 || i->get() > 0xFFFFFFFFll) return std::nullopt;
  return static_cast<std::uint32_t>(i->get());
}

inline std::optional<IdMatch> read_id_match(const toml::node& node, const std::string& at, schema::Checker& check,
                                            IdMatchKeys keys) {
  const auto* t = node.as_table();
  if (t == nullptr) {
    check.error(node, at, "must be a table");
    return std::nullopt;
  }
  if (t->size() != 1) {
    check.error(node, at,
                keys == IdMatchKeys::Speech ? "must hold exactly one of persona, persona_row, param, range and model"
                                            : "must hold exactly one of persona, param, range, model, card and rule");
    return std::nullopt;
  }
  const auto first = t->begin();
  const std::string k(first->first.str());
  const toml::node& v = first->second;
  const std::string path = at + "." + k;
  IdMatch m;
  if (k == "persona" || (k == "card" && keys == IdMatchKeys::Types)) {
    const auto* s = v.as_string();
    if (s == nullptr || !schema::is_slug(s->get(), 32)) {
      check.error(v, path, "must be an id: lower-case letters, digits and '_'");
      return std::nullopt;
    }
    m.kind = k == "persona" ? IdMatch::Kind::Persona : IdMatch::Kind::Card;
    (k == "persona" ? m.persona : m.name) = s->get();
    return m;
  }
  if (k == "persona_row" && keys == IdMatchKeys::Speech) {
    const auto* pr = v.as_table();
    const auto* p = pr != nullptr ? (*pr)["persona"].as_string() : nullptr;
    const auto* f = pr != nullptr ? (*pr)["form"].as_string() : nullptr;
    if (pr == nullptr || pr->size() != 2 || p == nullptr || f == nullptr || !schema::is_slug(p->get(), 32) ||
        !schema::is_slug(f->get(), 32)) {
      check.error(v, path, "must be { persona = id, form = id }");
      return std::nullopt;
    }
    m.kind = IdMatch::Kind::PersonaRow;
    m.persona = p->get();
    m.form = f->get();
    return m;
  }
  if (k == "param" || k == "model") {
    const auto n = u32_of(v);
    if (!n || *n == 0) {
      check.error(v, path, "must be a whole number from 1 to 4294967295");
      return std::nullopt;
    }
    m.kind = k == "param" ? IdMatch::Kind::Param : IdMatch::Kind::Model;
    if (k == "param") {
      m.lo = m.hi = *n;
    } else {
      m.model = *n;
    }
    return m;
  }
  if (k == "range") {
    const auto* a = v.as_array();
    const auto lo = a != nullptr && a->size() == 2 ? u32_of(*a->get(0)) : std::nullopt;
    const auto hi = a != nullptr && a->size() == 2 ? u32_of(*a->get(1)) : std::nullopt;
    if (!lo || !hi || *lo == 0) {
      check.error(v, path, "must be [lo, hi], two whole numbers from 1 to 4294967295");
      return std::nullopt;
    }
    if (*lo > *hi) {
      check.error(v, path, "must not end before it begins");
      return std::nullopt;
    }
    m.kind = IdMatch::Kind::Range;
    m.lo = *lo;
    m.hi = *hi;
    return m;
  }
  if (k == "rule" && keys == IdMatchKeys::Types) {
    const auto* s = v.as_string();
    if (s == nullptr || std::find(kKindRules.begin(), kKindRules.end(), s->get()) == kKindRules.end()) {
      check.error(v, path, "must be one of boss, invader, summon_npc, summon_spirit, mount");
      return std::nullopt;
    }
    m.kind = IdMatch::Kind::Rule;
    m.name = s->get();
    return m;
  }
  check.error(v, at, "has an unknown key " + schema::shown(k));
  return std::nullopt;
}

// A record's verification (checks.hpp; MEM §6.3's form): `verified` needs its evidence; an item of evidence that starts
// "ci:" makes it the eval's alone (it holds in the Eval realm and never in the game's).
inline Verification read_verification(const toml::table& t, const std::string& at, schema::Checker& check) {
  Verification v;
  v.verified = t["verified"].value_or(false);
  const std::vector<std::string> evidence = schema::strings_at(t, "evidence");
  v.ci = std::any_of(evidence.begin(), evidence.end(), [](const std::string& e) { return e.rfind("ci:", 0) == 0; });
  if (v.verified && evidence.empty()) {
    if (const toml::node* n = t.get("verified")) check.error(*n, at + ".verified", "needs its evidence (MEM §6.3)");
  }
  return v;
}

}  // namespace en::core
