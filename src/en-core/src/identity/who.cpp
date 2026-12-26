// Who may speak: the full resolution, the built-in rules and the cache (who.hpp; NPC §1.3, §1.4, §2.3).
#include "en/core/who.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#include "en/core/profile.hpp"

namespace en::core {

namespace {

const ContentFile* other(const ContentPack& pack, std::string_view path) {
  for (const ContentFile& f : pack.others) {
    if (f.path == path) return &f;
  }
  return nullptr;
}

void take(std::vector<ContentError>& into, std::vector<ContentError>&& from) {
  for (ContentError& e : from) into.push_back(std::move(e));
}

IdPath path_of(const Binding& b) noexcept {
  switch (b.path) {
    case Binding::Path::Param: return b.character ? IdPath::CharParam : IdPath::Param;
    case Binding::Path::Entity: return b.character ? IdPath::CharEntity : IdPath::Entity;
    case Binding::Path::Bar: return IdPath::CharBar;
    case Binding::Path::Presence: return IdPath::Presence;
  }
  return IdPath::None;
}

}  // namespace

const char* to_string(IdPath p) noexcept {
  switch (p) {
    case IdPath::None: return "none";
    case IdPath::Param: return "param";
    case IdPath::Entity: return "entity";
    case IdPath::CardParam: return "card_param";
    case IdPath::CardRange: return "card_range";
    case IdPath::CardModel: return "card_model";
    case IdPath::Fallback: return "fallback";
    case IdPath::CharParam: return "char_param";
    case IdPath::CharEntity: return "char_entity";
    case IdPath::CharBar: return "char_bar";
    case IdPath::Presence: return "presence";
  }
  return "none";
}

const char* to_string(Rule r) noexcept {
  switch (r) {
    case Rule::None: return "none";
    case Rule::BossBar: return "a";
    case Rule::Invader: return "b";
    case Rule::Summon: return "c";
    case Rule::SpiritOrMount: return "d";
    case Rule::NothingToSay: return "e";
  }
  return "none";
}

// ---- The cache ----

const Resolved* IdCache::get(proto::ChrHandle h, const IdKey& key) noexcept {
  for (Entry& e : entries_) {
    if (e.handle == h) {
      if (!(e.key == key)) return nullptr;
      e.used = ++tick_;
      return &e.resolved;
    }
  }
  return nullptr;
}

void IdCache::put(proto::ChrHandle h, const IdKey& key, Resolved r) {
  for (Entry& e : entries_) {
    if (e.handle == h) {
      e.key = key;
      e.resolved = std::move(r);
      e.used = ++tick_;
      return;
    }
  }
  if (entries_.size() < kCapacity) {
    entries_.push_back(Entry{h, key, std::move(r), ++tick_});
    return;
  }
  auto lru = std::min_element(entries_.begin(), entries_.end(),
                              [](const Entry& a, const Entry& b) { return a.used < b.used; });
  *lru = Entry{h, key, std::move(r), ++tick_};
}

// ---- Building ----

proto::Expected<Identity, std::vector<ContentError>> Identity::build(const ContentPack& pack, const Lexicon& lexicon,
                                                                     Realm realm,
                                                                     std::span<const std::uint8_t> hostile_teams,
                                                                     std::uint32_t gen,
                                                                     std::vector<ContentError>& warnings) {
  std::vector<ContentError> errors;
  Identity id;
  id.realm_ = realm;
  id.gen_ = gen;
  id.hostile_teams_.assign(hostile_teams.begin(), hostile_teams.end());
  id.personas_ = IdentityIndex::build(pack, realm);
  for (const Persona& p : pack.personas) {
    id.profiles_.push_back(Profile{p.id, p.character.has_value(),
                                   !p.character || p.character->speech == CharacterSpeech::Barks,
                                   p.character && p.character->own});
  }
  if (const ContentFile* f = other(pack, kSpeechTablePath)) {
    auto table = SpeechTable::parse(*f, pack.rows, warnings);
    if (table) {
      id.speech_ = std::move(*table);
    } else {
      take(errors, std::move(table.error()));
    }
  }
  // The cards and the types come together: a pack with cards has its types (and its context words and signature
  // list). A pack with neither (a test's own) resolves personas alone.
  if (other(pack, kArchetypesPath) != nullptr) {
    auto cards = load_cards(pack.others, lexicon, pack.rows, pack.disabled_cards, warnings);
    if (cards) {
      id.cards_ = std::move(*cards);
    } else {
      take(errors, std::move(cards.error()));
    }
  }
  bool types_read = false;
  if (const ContentFile* f = other(pack, kTypesPath)) {
    auto types = TypeTable::parse(*f, id.cards_);
    if (types) {
      id.types_ = std::move(*types);
      types_read = true;
    } else {
      take(errors, std::move(types.error()));
    }
  } else if (!id.cards_.cards.empty()) {
    errors.push_back(ContentError{std::string(kTypesPath), 0, "is missing"});
  }
  // A persona's two fields from the cards (O193) are held to the cards' seed rule 5, as the cards' own are: no coinage
  // of the signature list. Rule 1 (no gendered word) is not held to a persona's own file, since a persona has its
  // pronouns; the lines prepared for one are held to it as a card's are (NPC §9.5).
  if (!id.cards_.words.signature.empty()) {
    for (const Persona& p : pack.personas) {
      for (const auto& [table, key] : {std::pair{"public", "what_they_are"}, std::pair{"private", "allegiance"}}) {
        const auto t = p.record.find(table);
        if (t == p.record.end() || !t->is_object()) continue;
        const auto f = t->find(key);
        if (f == t->end() || !f->is_string()) continue;
        if (has_signature_word(f->get_ref<const std::string&>(), id.cards_.words.signature)) {
          errors.push_back(ContentError{p.file, 0,
                                        std::string(table) + "." + key +
                                            ": uses a coined word of the signature list (seed rule 5; O193)"});
        }
      }
      const auto rs = p.record.find("stages");
      if (rs == p.record.end() || !rs->is_array()) continue;
      for (std::size_t i = 0; i < rs->size(); ++i) {
        const auto me = (*rs)[i].find("self");
        if (me == (*rs)[i].end()) continue;
        for (const char* key : {"what_they_are", "allegiance"}) {
          if (!has_signature_word(me->value(key, std::string()), id.cards_.words.signature)) continue;
          errors.push_back(ContentError{p.file, 0, "stages[" + std::to_string(i) + "].self." + key +
                                                       ": uses a coined word of the signature list (seed rule 5; O193)"});
        }
      }
    }
  }
  // A character's base is a card of the pack (NPC §4.5).
  for (const Persona& p : pack.personas) {
    if (!p.character || p.character->base.empty()) continue;
    const auto is_base = [&](const Card& k) { return k.id == p.character->base; };
    if (std::none_of(id.cards_.cards.begin(), id.cards_.cards.end(), is_base)) {
      errors.push_back(ContentError{p.file, 0, "base: names no card of the pack"});
    }
  }
  // A persona's tags are words of the catalogue's [tags] (O193); a pack with no catalogue has no words to give, and
  // one whose catalogue failed has its own errors already.
  for (const Persona& p : pack.personas) {
    for (const auto& [k, w] : p.tags) {
      if (other(pack, kTypesPath) == nullptr) {
        errors.push_back(ContentError{p.file, 0, "tags." + k + ": " + std::string(kTypesPath) +
                                                     " is missing, so no tag can be checked (O193)"});
      } else if (types_read && !id.types_.tag_word(k, w)) {
        errors.push_back(ContentError{p.file, 0, "tags." + k + ": is no word of " + std::string(kTypesPath) +
                                                     "'s [tags]." + k + " (O193)"});
      }
    }
  }
  // The personas who fight (NPC §9.11): each a card for its combat lines' pools, its seeds held to the seed rules as a
  // card's are, with the pack's context words (none in a pack without cards).
  id.persona_card_of_.assign(pack.personas.size(), std::numeric_limits<std::size_t>::max());
  for (std::size_t i = 0; i < pack.personas.size(); ++i) {
    std::optional<Card> card = persona_bark_card(pack.personas[i]);
    if (!card) continue;
    take(errors, lint_persona_card(*card, lexicon, id.cards_.words));
    id.persona_card_of_[i] = id.persona_cards_.size();
    id.persona_cards_.push_back(std::move(*card));
  }
  auto checks = Checks::parse(pack.others);
  if (checks) {
    id.checks_ = std::move(*checks);
  } else {
    take(errors, std::move(checks.error()));
  }
  if (!errors.empty()) return proto::Unexpected{std::move(errors)};
  id.loaded_ = true;
  return id;
}

// ---- Resolving ----

void Identity::layer_cards(std::span<const PersonaLayer> layers, const Lexicon& lexicon,
                           std::vector<LayerFinding>& findings) {
  apply_card_layers(cards_, layers, lexicon, findings);
}

const Card* Identity::persona_card(std::size_t persona) const noexcept {
  if (persona >= persona_card_of_.size() || persona_card_of_[persona] >= persona_cards_.size()) return nullptr;
  return &persona_cards_[persona_card_of_[persona]];
}

bool Identity::hostile(std::uint8_t team) const noexcept {
  return std::find(hostile_teams_.begin(), hostile_teams_.end(), team) != hostile_teams_.end();
}

bool Identity::invader(const proto::Chr& c, std::string_view build) const noexcept {
  const ChecksRecord& r = checks_.record(build);
  return r.s1_invader.holds(realm_) &&
         std::find(r.invader_chr_types.begin(), r.invader_chr_types.end(), c.kind) != r.invader_chr_types.end();
}

bool Identity::spirit_summon(const proto::Chr& c, std::string_view build) const noexcept {
  const ChecksRecord& r = checks_.record(build);
  return r.s1_spirit_summon.holds(realm_) &&
         std::find(r.spirit_summon_chr_types.begin(), r.spirit_summon_chr_types.end(), c.kind) !=
             r.spirit_summon_chr_types.end();
}

bool Identity::may_bind_character(const proto::Chr& c, std::string_view build) const noexcept {
  return c.model != kMountModel && !spirit_summon(c, build);
}

IdKey Identity::key_of(const proto::Chr& c, const Sighting& seen) const noexcept {
  IdKey k;
  k.param = c.param;
  k.entity = c.entity;
  k.model = c.model;
  k.kind = c.kind;
  k.called = c.called;
  k.bar_holder = seen.bar_holder;
  k.bar = seen.bar_holder ? seen.bar_name_id : 0;
  const bool hostile_now = hostile(c.team);
  k.hostile_for_fallback = hostile_now && cards_.falls_back(c.param, c.model);
  k.named_friendly = seen.has_name && !hostile_now;
  k.gen = gen_;
  return k;
}

Resolved Identity::resolve(const proto::Chr& c, const Sighting& seen, std::string_view build, IdCache& cache) const {
  const IdKey key = key_of(c, seen);
  if (const Resolved* hit = cache.get(c.handle, key)) return *hit;
  Resolved r = resolve_now(c, seen, build);
  cache.put(c.handle, key, r);
  return r;
}

Resolved Identity::resolve_now(const proto::Chr& c, const Sighting& seen, std::string_view build) const {
  Resolved r;
  const bool hostile_now = hostile(c.team);
  std::string_view persona_id;
  std::string_view form;
  const Card* card = nullptr;
  const Profile* character = nullptr;
  // 1 and 2: a persona by its row, then by its entity id; then a character the same way, or by the bar it holds.
  auto b = personas_.resolve(c);
  if (b && b->character && !may_bind_character(c, build)) b.reset();  // rule (f)
  if (!b && seen.bar_holder && may_bind_character(c, build)) b = personas_.resolve_bar(c, seen.bar_name_id);
  if (b && b->persona < profiles_.size()) {
    r.target.v = Target::Persona{b->persona, b->form, b->character};
    r.path = path_of(*b);
    r.verified = b->verified;
    persona_id = profiles_[b->persona].id;
    form = std::get<Target::Persona>(r.target.v).form;
    if (b->character) character = &profiles_[b->persona];
  } else if (!personas_.silenced(c)) {  // one the pack's check silences is no card's either (NPC §2.6)
    // 3. A card's verified match: a param, then a range, then a model.
    std::optional<std::size_t> at;
    IdPath path = IdPath::None;
    const auto try_cards = [&](IdPath p, auto&& holds) {
      for (std::size_t i = 0; i < cards_.cards.size() && !at; ++i) {
        const Card& k = cards_.cards[i];
        if (!k.match.verification.holds(realm_)) continue;  // O162: a lead until S1
        if (holds(k.match)) {
          at = i;
          path = p;
        }
      }
    };
    if (c.param != 0) {
      try_cards(IdPath::CardParam, [&](const CardMatch& m) {
        return std::find(m.params.begin(), m.params.end(), c.param) != m.params.end();
      });
      try_cards(IdPath::CardRange, [&](const CardMatch& m) {
        return std::any_of(m.ranges.begin(), m.ranges.end(),
                           [&](const auto& rg) { return c.param >= rg.first && c.param <= rg.second; });
      });
    }
    try_cards(IdPath::CardModel, [&](const CardMatch& m) {
      return std::find(m.models.begin(), m.models.end(), c.model) != m.models.end();
    });
    // 4. The fallback card for a hostile character of a humanoid model, or of a card's match that is still a lead.
    if (!at && cards_.fallback && hostile_now && cards_.falls_back(c.param, c.model)) {
      at = *cards_.fallback;
      path = IdPath::Fallback;
    }
    if (at) {
      card = &cards_.cards[*at];
      const std::uint64_t who = c.entity != 0 ? std::uint64_t{c.entity} : c.handle.raw;
      r.target.v = Target::Card{*at, pick_variant(*card, who)};
      r.path = path;
      r.verified = path != IdPath::Fallback;
    }
  }
  const bool unresolved = std::holds_alternative<Target::Unresolved>(r.target.v);
  // speech.toml: the base values by what it resolved to, then the most specific entry.
  if (character != nullptr) {  // a verified binding is a voice source of its own (NPC §1.3, §4.5)
    r.perceivable = r.may_remember = true;
    r.may_speak = character->speaks;
  } else if (!persona_id.empty()) {
    r.perceivable = r.may_speak = r.may_remember = true;
  } else if (card != nullptr) {
    r.perceivable = true;
    r.may_speak = card->may_speak();
  } else {
    const SpeechEntry& d = speech_.fallback();
    r.perceivable = d.perceivable;
    r.may_speak = d.may_speak;
    r.may_remember = d.may_remember;
    r.hint = d.hint;
    r.brief = d.brief;
  }
  // A character's binding ranks with a persona_row entry for the NPCs it binds, so none stands over it but its form's.
  const SpeechEntry* e = character == nullptr ? speech_.find(SpeechKey{persona_id, form, c.param, c.model})
                                              : speech_.find_form(persona_id, form);
  if (e != nullptr) {
    r.perceivable = e->perceivable;
    r.may_speak = e->may_speak && (card == nullptr || card->may_speak());
    r.may_remember = card == nullptr && e->may_remember;  // never a card (DESIGN §10.2)
    r.hint = e->hint;
    r.brief = e->brief;
  }
  // The built-in rules, which no entry overrides.
  std::optional<NpcKind> live;
  const bool summon_npc = proto::is_called(c);
  if (!persona_id.empty() && form == "summon") {  // (c) a profile's summon row
    r.combat_only = true;
    r.rule = Rule::Summon;
    live = NpcKind::Summon;
  } else if (summon_npc && persona_id.empty()) {  // (c) any other summoned NPC: inert until a profile binds it
    r.may_speak = false;
    r.may_remember = false;
    r.rule = Rule::Summon;
    live = NpcKind::Summon;
  }
  const bool is_invader = invader(c, build);
  if (is_invader) {  // (b): a bound one speaks combat lines alone, any other is mute
    if (!persona_id.empty()) {
      r.combat_only = true;
    } else {
      r.may_speak = false;
      r.may_remember = false;
    }
    r.rule = Rule::Invader;
    live = NpcKind::Invader;
  }
  if (seen.bar_holder) {  // (a)
    r.combat_only = true;
    r.rule = Rule::BossBar;
    live = NpcKind::Boss;
  }
  const bool spirit = spirit_summon(c, build);
  const bool mount = c.model == kMountModel;
  if (spirit || mount) {  // (d)
    r.perceivable = true;
    r.may_speak = false;
    r.may_remember = false;
    r.rule = Rule::SpiritOrMount;
  }
  if (unresolved && !hostile_now && seen.has_name && r.rule == Rule::None) {  // (e)
    r.hint = Hint::NothingToSay;
    r.rule = Rule::NothingToSay;
  }
  // The allowances' slots and types (NPC §1.4).
  if (character != nullptr) {
    r.slots = character->own ? own_slots(persona_id) : character_slots(persona_id);
  } else if (!persona_id.empty()) {
    r.slots = persona_slots(persona_id);
  } else if (card != nullptr) {
    r.slots.type = "card:" + card->id;
    r.slots.kind = NpcKind::Humanoid;
  } else {
    std::vector<std::string_view> rules;
    if (seen.bar_holder) rules.push_back("boss");
    if (is_invader) rules.push_back("invader");
    if (spirit) rules.push_back("summon_spirit");
    if (summon_npc) rules.push_back("summon_npc");
    if (mount) rules.push_back("mount");
    if (const NpcType* t = types_.match(c.param, c.model, rules)) {
      r.slots.type = t->id;
      r.slots.kind = t->kind;
    } else {
      r.slots.type = "unknown";
      r.slots.kind = NpcKind::Unknown;
    }
  }
  r.slots.live = live;
  return r;
}

}  // namespace en::core
