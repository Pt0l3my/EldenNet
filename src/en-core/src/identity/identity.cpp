// Identity: the persona index and the directory (identity.hpp; NPC §2.1, §2.3, §3.2; O45).
#include "en/core/identity.hpp"

#include <algorithm>
#include <iterator>

#include "en/core/companions.hpp"

namespace en::core {

namespace {
bool has(const std::vector<std::uint32_t>& sorted, std::uint32_t v) {
  return std::binary_search(sorted.begin(), sorted.end(), v);
}
}  // namespace

IdentityIndex IdentityIndex::build(const ContentPack& pack, Realm realm) {
  IdentityIndex ix;
  ix.realm_ = realm;
  for (const PersonaRow& row : pack.rows) {
    if (!row.enabled) continue;
    if (row.test_only && realm == Realm::Game) continue;  // never in the game's index (NPC §2.1)
    std::optional<std::size_t> at;
    for (std::size_t i = 0; i < pack.personas.size(); ++i) {
      if (pack.personas[i].id == row.id) at = i;
    }
    if (!at) continue;  // load_content refuses a pack where an enabled row has no record
    if (row.own) {
      for (const SeenRecord& s : row.seen) {
        const Binding::Path path = s.bar != 0 ? Binding::Path::Bar : Binding::Path::Param;
        ix.own_.push_back(Own{s, Binding{*at, s.bar != 0 ? "boss" : "default", true, path, true}});
        if (s.param != 0 && s.name_id != 0) ix.checks_.push_back(CheckedRow{s.param, s.name_id, true, true});
      }
      continue;
    }
    if (row.character) {  // verified bindings alone (NPC §4.5)
      const auto bind = [&](std::string form, Binding::Path path) { return Binding{*at, std::move(form), true, path, true}; };
      for (const NpcParamRow& p : row.npc_params) {
        if (!p.verified) continue;
        ix.character_by_param_.emplace(p.param, bind(p.form, Binding::Path::Param));
        if (p.expect_name_id != 0) ix.checks_.push_back(CheckedRow{p.param, p.expect_name_id, true});
      }
      for (const EntityRow& e : row.entity_ids) {
        if (e.verified) ix.character_by_entity_.emplace(e.id, bind("default", Binding::Path::Entity));
      }
      for (const BarRow& b : row.bars) {
        if (b.verified) ix.by_bar_.push_back(Bar{b.name_id, b.expect_param, bind("boss", Binding::Path::Bar)});
      }
      continue;
    }
    for (const NpcParamRow& p : row.npc_params) {
      ix.by_param_.emplace(p.param, Binding{*at, p.form, p.verified, Binding::Path::Param, false, p.pose});
      if (p.expect_name_id != 0) ix.checks_.push_back(CheckedRow{p.param, p.expect_name_id, false});
      if (p.from_stage.empty() && p.until_stage.empty()) continue;
      const std::vector<PersonaStage>& stages = pack.personas[*at].stages;
      const auto place = [&](const std::string& stage) {  // load_content refuses a row that names no stage of its own
        return static_cast<std::size_t>(std::distance(
            stages.begin(), std::find_if(stages.begin(), stages.end(), [&](const PersonaStage& x) { return x.id == stage; })));
      };
      const std::size_t from = p.from_stage.empty() ? 0 : place(p.from_stage);
      ix.staged_.push_back(Staged{p.param, *at, from, p.until_stage.empty() ? stages.size() : place(p.until_stage), from != 0});
    }
    for (const EntityRow& e : row.entity_ids) {
      ix.by_entity_.emplace(e.id, Binding{*at, "default", e.verified, Binding::Path::Entity});
    }
  }
  return ix;
}

void IdentityIndex::apply(const PackCheck& check) {
  refused_ = check.refused;
  held_ = check.held;
  own_refused_ = check.own_refused;
  std::sort(refused_.begin(), refused_.end());
  std::sort(held_.begin(), held_.end());
  personas_off_ = check.state == PackCheck::State::Failed;
}

bool IdentityIndex::silenced(const proto::Chr& chr) const {
  if (chr.param != 0 && has(held_, chr.param)) return true;
  if (std::any_of(staged_.begin(), staged_.end(), [&](const Staged& r) { return r.away && r.param == chr.param; })) {
    return true;
  }
  if (!personas_off_) return false;
  return (chr.param != 0 && by_param_.contains(chr.param)) || (chr.entity != 0 && by_entity_.contains(chr.entity));
}

const Binding* IdentityIndex::own_of(const proto::Chr& chr, std::uint32_t bar) const {
  for (const Own& o : own_) {
    const SeenRecord& s = o.seen;
    if (s.bar != bar || (s.param == 0 && s.bar == 0)) continue;
    if ((s.param != 0 && s.param != chr.param) || (s.entity != 0 && s.entity != chr.entity)) continue;
    const bool refused = std::any_of(own_refused_.begin(), own_refused_.end(), [&](const CheckedRow& r) {
      return r.param == s.param && r.expect_name_id == s.name_id;
    });
    if (!refused) return &o.binding;
  }
  return nullptr;
}

std::optional<Binding> IdentityIndex::resolve(const proto::Chr& chr) const {
  // One with no body, placed there by its own rule and never read from the game (companions.hpp).
  if (const auto who = companion_of(chr.handle)) return Binding{*who, "presence", true, Binding::Path::Presence, false};
  if (silenced(chr)) return std::nullopt;
  const bool row_ok = chr.param != 0 && !has(refused_, chr.param);
  std::optional<Binding> b;
  if (const auto it = by_param_.find(chr.param); row_ok && it != by_param_.end()) {
    b = it->second;
  } else if (const auto en = by_entity_.find(chr.entity); chr.entity != 0 && en != by_entity_.end()) {
    b = en->second;
  } else if (chr.model == kMountModel) {
    return std::nullopt;  // rule (f): no character profile binds the mount
  } else if (const Binding* own = own_of(chr, 0)) {
    b = *own;
  } else if (const auto c = character_by_param_.find(chr.param); row_ok && c != character_by_param_.end()) {
    b = c->second;
  } else if (const auto ce = character_by_entity_.find(chr.entity);
             chr.entity != 0 && ce != character_by_entity_.end()) {
    b = ce->second;
  }
  // Summoned, whatever its row's form: its summon form, which holds no conversation (built-in rule (c), who.hpp).
  if (b && chr.kind == kChrTypeWhiteSummonNpc) b->form = "summon";
  return b;
}

std::optional<Binding> IdentityIndex::resolve_bar(const proto::Chr& chr, std::int32_t name_id) const {
  if (name_id <= 0 || chr.model == kMountModel || silenced(chr)) return std::nullopt;
  if (const Binding* own = own_of(chr, static_cast<std::uint32_t>(name_id))) return *own;
  for (const Bar& b : by_bar_) {
    if (b.name_id != static_cast<std::uint32_t>(name_id)) continue;
    if (b.expect_param == 0 || b.expect_param == chr.param) return b.binding;
  }
  return std::nullopt;
}

Directory Directory::build(ContentPack pack, Realm realm, const Predicates& predicates) {
  Directory d;
  d.index_ = IdentityIndex::build(pack, realm);
  d.when_.reserve(pack.personas.size());
  for (const Persona& p : pack.personas) {
    std::vector<std::optional<augur::PredicateId>> stages;
    for (const PersonaStage& s : p.stages) {
      auto compiled = predicates.compile(s.when);
      if (compiled) {
        stages.emplace_back(*compiled);
      } else {
        stages.emplace_back(std::nullopt);
      }
    }
    d.when_.push_back(std::move(stages));
  }
  d.pack_ = std::move(pack);
  return d;
}

std::optional<std::size_t> Directory::find(std::string_view id) const noexcept {
  for (std::size_t i = 0; i < pack_.personas.size(); ++i) {
    if (pack_.personas[i].id == id) return i;
  }
  return std::nullopt;
}

std::size_t Directory::active_stage(std::size_t persona, const Predicates& predicates, const PredicateFacts& facts) const {
  const Persona& p = pack_.personas[persona];
  std::size_t active = 0;
  for (std::size_t i = 1; i < p.stages.size(); ++i) {
    const auto& when = when_[persona][i];
    if (when) {
      if (predicates.eval(*when, facts)) active = i;
    } else if (!p.stages[i].shows) {
      active = i;  // Unknown, and it only restricts: an unverified flag may hide, never reveal
    }
  }
  return active;
}

}  // namespace en::core
