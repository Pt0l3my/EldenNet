// SPDX-License-Identifier: MIT
#include "en/shell/types_facts.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace en::shell {
namespace {

using core::Allow;
using core::NpcKind;

// The kinds as the page names them (drafts for the owner's review), in DESIGN §7.6's order. A kind whose only type is
// itself has one row, the kind's, under that type's own label.
struct KindWords {
  NpcKind kind;
  std::string_view word;   // a row's kind
  std::string_view every;  // the kind's own row; empty: the kind is its one type
};
constexpr std::array<KindWords, 8> kKinds = {{
    {NpcKind::Named, "Named", "Named, every NPC"},
    {NpcKind::Merchant, "Merchant", "Merchant, every type"},
    {NpcKind::Humanoid, "Humanoid", "Humanoid, every type"},
    {NpcKind::Creature, "Creature", "Creature, every type"},
    {NpcKind::Boss, "Great foe", ""},
    {NpcKind::Invader, "Invader", ""},
    {NpcKind::Summon, "Summon", "Summon, every type"},
    {NpcKind::Mount, "Steed", ""},
}};

// The allowances of a row, in the page's order. News and business are named characters' alone (DESIGN §7.6): on another
// row they are held, so that a save keeps what the file has, and not shown. `reactions` is the second document's.
constexpr std::array<Allow, 14> kOrder = {
    Allow::Dialogue,        Allow::GreetPlayer,   Allow::NpcToNpc,        Allow::Autonomy, Allow::News,
    Allow::StageTalk,       Allow::Combat,        Allow::BossFight,       Allow::StatusReactions,
    Allow::SelfAwareness,   Allow::StatusAwareness, Allow::Tts,           Allow::Actions,  Allow::Gestures};
static_assert(kOrder.size() + 1 == core::kAllowCount);


// A topic's member for a slot: no colon.
std::string member_of(std::string slot) {
  std::replace(slot.begin(), slot.end(), ':', '.');
  return slot;
}

std::optional<bool> own_of(const core::AllowSet* set, Allow key, std::optional<core::Reaction> reaction) {
  if (set == nullptr) return std::nullopt;
  if (reaction) {
    if (const auto it = set->reactions.find(*reaction); it != set->reactions.end()) return it->second;
  }
  return set->keys[static_cast<std::size_t>(key)];
}

// What one row holds, and what it inherits: `whos` is the row itself, or, for a kind's row, each of its types, whose
// answers are shown when they agree. The row's own table is left out of `others`.
overlay::TypeValue value_of(const core::TypeTable& types, const core::AllowTable& others, const core::AllowSet* own,
                            std::span<const core::AllowSlots> whos, Allow key, std::optional<core::Reaction> reaction,
                            const auto& name_of) {
  overlay::TypeValue v;
  v.id = std::string(reaction ? core::to_string(*reaction) : core::to_string(key));
  v.own = own_of(own, key, reaction);
  for (std::size_t i = 0; i < whos.size(); ++i) {
    const core::AllowAnswer a = core::allow_answer(types, others, whos[i], key, reaction);
    if (i == 0) {
      v.inherited = a.on;
      if (!a.shipped && !a.by.empty()) v.from = name_of(a.by);
    } else if (!v.inherited || *v.inherited != a.on) {
      v.inherited.reset();
      v.from.clear();
      break;
    }
  }
  return v;
}

}  // namespace

overlay::TypeFacts type_facts(const core::TypeTable& types, const core::AllowTable& player,
                              std::span<const NamedSlot> named) {
  overlay::TypeFacts out;
  const auto name_of = [&](std::string_view slot) -> std::string {
    for (const KindWords& k : kKinds) {
      if (slot == "kind:" + std::string(core::to_string(k.kind))) return std::string(k.every.empty() ? k.word : k.every);
    }
    if (const core::NpcType* t = types.type(slot)) return t->label;
    return {};
  };
  // A row's values: its own set, and what it inherits from `others`.
  const auto fill = [&](overlay::TypeRow& row, std::span<const core::AllowSlots> whos, const core::AllowTable& others,
                        bool named_kind) {
    const auto held = player.find(row.slot);
    const core::AllowSet* own = held == player.end() ? nullptr : &held->second;
    for (const Allow key : kOrder) {
      row.may.push_back(value_of(types, others, own, whos, key, std::nullopt, name_of));
      row.may.back().shown = named_kind || (key != Allow::News && key != Allow::StageTalk);
    }
    for (std::size_t i = 0; i < core::kReactionCount; ++i) {
      const auto id = static_cast<core::Reaction>(i);
      row.reactions.push_back(value_of(types, others, own, whos, Allow::Reactions, id, name_of));
      row.reactions.back().shown = named_kind || (id != core::Reaction::News && id != core::Reaction::StageTalk);
    }
  };
  const auto without = [&](const std::string& slot) {
    core::AllowTable others = player;
    others.erase(slot);
    return others;
  };
  for (const KindWords& k : kKinds) {
    std::vector<const core::NpcType*> of_kind;
    for (const core::NpcType& t : types.types()) {
      if (t.kind == k.kind) of_kind.push_back(&t);
    }
    // The kind's own row.
    std::vector<core::AllowSlots> whos;
    for (const core::NpcType* t : of_kind) whos.push_back(core::AllowSlots{{}, {}, t->id, std::nullopt, k.kind});
    if (whos.empty()) whos.push_back(core::AllowSlots{{}, {}, {}, std::nullopt, k.kind});
    overlay::TypeRow every;
    every.slot = "kind:" + std::string(core::to_string(k.kind));
    every.key = member_of(every.slot);
    every.name = std::string(k.every.empty() ? (of_kind.empty() ? k.word : std::string_view(of_kind[0]->label)) : k.every);
    every.kind = std::string(k.word);
    every.every = !k.every.empty();
    every.voiced = k.kind == NpcKind::Named || k.kind == NpcKind::Humanoid;
    // It inherits the shipped defaults alone: a type's own table stands above the kind's, and is no source of it.
    fill(every, whos, core::AllowTable{}, k.kind == NpcKind::Named);
    out.rows.push_back(std::move(every));
    if (k.every.empty()) continue;
    if (k.kind == NpcKind::Named) {
      for (const NamedSlot& n : named) {
        const core::AllowSlots who = n.of == core::LayerOf::Own         ? core::own_slots(n.persona)
                                     : n.of == core::LayerOf::Character ? core::character_slots(n.persona)
                                                                        : core::persona_slots(n.persona);
        overlay::TypeRow row;
        row.slot = who.profile;
        row.key = member_of(row.slot);
        row.name = n.name;
        row.kind = std::string(k.word);
        row.profile = true;
        row.voiced = true;
        fill(row, std::span(&who, 1), without(row.slot), true);
        out.rows.push_back(std::move(row));
      }
    }
    for (const core::NpcType* t : of_kind) {
      const core::AllowSlots who{{}, {}, t->id, std::nullopt, k.kind};
      overlay::TypeRow row;
      row.slot = t->id;
      row.key = member_of(row.slot);
      row.name = t->label;
      row.kind = std::string(k.word);
      row.voiced = t->match.kind == core::TypeMatch::Kind::Card || t->id.rfind("card:", 0) == 0;
      fill(row, std::span(&who, 1), without(row.slot), false);
      out.rows.push_back(std::move(row));
    }
  }
  overlay::TypeRow unknown;
  unknown.key = "unknown";
  unknown.slot = "unknown";
  unknown.name = "Unknown";
  unknown.kind = "Unknown";
  unknown.locked = true;
  out.rows.push_back(std::move(unknown));
  return out;
}

std::vector<std::pair<std::string, std::string>> turns_for(std::span<const core::Knowledge::LandTurn> land,
                                                           const nlohmann::json& fields) {
  std::vector<std::string> named;
  if (const auto it = fields.find("later"); fields.is_object() && it != fields.end() && it->is_array()) {
    for (const auto& x : *it) {
      if (x.is_object() && x.contains("choice") && x["choice"].is_string()) named.push_back(x["choice"].get<std::string>());
    }
  }
  std::vector<std::pair<std::string, std::string>> out;
  for (const auto& t : land) {
    if (t.holds || std::find(named.begin(), named.end(), t.id) != named.end()) out.emplace_back(t.id, t.words);
  }
  return out;
}

std::optional<SettingsEdit> allow_edit(const std::string& key, const nlohmann::json& set) {
  if (!set.is_object()) return std::nullopt;
  SettingsEdit e;
  e.key = key;
  core::AllowSet out;
  for (const auto& [id, v] : set.items()) {
    const std::optional<Allow> a = core::allow_of(id);
    if (!a) return std::nullopt;
    if (v.is_boolean()) {
      out.keys[static_cast<std::size_t>(*a)] = v.get<bool>();
      continue;
    }
    if (*a != Allow::Reactions || !v.is_object()) return std::nullopt;
    for (const auto& [moment, on] : v.items()) {
      const std::optional<core::Reaction> r = core::reaction_of(moment);
      if (!r || !on.is_boolean()) return std::nullopt;
      out.reactions[*r] = on.get<bool>();
    }
  }
  e.allow = std::move(out);
  return e;
}

}  // namespace en::shell
