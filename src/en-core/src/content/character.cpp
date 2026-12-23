// Character profiles, read (character.hpp; NPC §4.5). A character is a persona's record with one stage, so everything
// that serves a persona by its id serves it too (O45: the conversation, memory, the lived layer, knowledge, the pages);
// what differs is read from `Persona::character`.
#include "character.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <string>

#include "belongs_read.hpp"
#include "bio.hpp"
#include "en/core/cards.hpp"  // kSeedKeys
#include "en/core/profile.hpp"  // record_hash

namespace en::core {

namespace {

using namespace bio;
using namespace schema;

constexpr std::array<std::string_view, 3> kSpeech = {"barks", "sounds_only", "silent"};
constexpr std::string_view kStages =
    "is no key of a character: a later truth is a knows_when entry, or a segment of its knowledge file "
    "(knowledge/npcs/<id>.toml); a persona has stages";

constexpr std::array<Field, 7> kAwareness = {
    regions("home", 3),
    choice("news", kNews),
    choice("hears", kHears),
    boolean("sight"),
    moved("tie", kStages),
    moved("skip", kStages),
    moved("sleep_leads", kStages),
};
constexpr Spec kAwarenessSpec{kAwareness};
constexpr std::array<Field, 4> kKnowsWhen = {
    required(text("when", 0, 200)),
    required(text("text", 20)),
    integer("spoiler", 0, 3),
    list("lexicon", 0, 4, 0, 32),
};
constexpr Spec kKnowsWhenSpec{kKnowsWhen};
// The cards' keys (NPC §9.5), three lines a key, one breath each; and a character's own greeting of the Tarnished.
constexpr std::array<Field, 13> kSeed = {
    list("greet_player", 3, 3, 12), list("engaged", 3, 3, 12),     list("struck_hard", 3, 3, 12),
    list("low_hp", 3, 3, 12),       list("ally_fell", 3, 3, 12),   list("foe_fell", 3, 3, 12),
    list("player_fell", 3, 3, 12),  list("answer", 3, 3, 12),      list("status_self", 3, 3, 12),
    list("status_warn", 3, 3, 12),  list("idle", 3, 3, 12),        list("addressed", 3, 3, 12),
    list("greet_npc", 3, 3, 12)};
constexpr Spec kSeedSpec{kSeed};
constexpr std::array<Field, 37> kCharacter = {
    required(text("id", 0, 32)),
    required(integer("schema", 1, 1)),
    choice("drafted", kDrafted),
    text("review", 0, 64),
    required(text("brief", 0, 24)),  // how others' prompts name it: our words, never a proper noun
    text("base", 0, 32),             // the card whose fields stand where it sets none
    choice("speech", kSpeech),
    text("display_name_fallback", 0, 32),
    text("title", 0, 48),
    boolean("young"),
    table("tags", &kTagsSpec),
    table("belongs", &kBelongsSpec),
    choice("register", kRegisters),
    integer("words_max", 6, 12),
    integer("reply_words_max", 10, 60),
    boolean("replies"),
    boolean("ambient"),
    choice("pronouns", kPronouns),
    text("identity", 40),
    text("allegiance", 20),
    text("home", 20),
    list("knows", 0, 6, 20),
    tables("knows_when", 0, 6, &kKnowsWhenSpec),
    list("lexicon", 0, 8, 0, 32),
    list("address_forms", 0, 3, 3),
    list("deflections", 3, 5, 20),
    list("subjects", 0, 8, 10, 50),
    list("stirs", 0, 6, 12),
    text("instructions", 35, 210),
    table("public", &kPublicSpec),
    table("private", &kPrivateSpec),
    table("voice", &kVoiceSpec),
    table("awareness", &kAwarenessSpec),
    table("companion", &kCompanionSpec),
    table("seed", &kSeedSpec),
    moved("stages", kStages),
    moved("match", "is a card's key: a character is bound in identity/characters.toml alone"),
};
constexpr Spec kCharacterSpec{kCharacter};
// What a bio that never speaks may hold: the seen fields, and what names it (NPC §4.5's silent bio).
constexpr std::array<std::string_view, 13> kSeen = {"id",     "schema",   "drafted", "review",
                                                    "brief",  "speech",   "title",   "display_name_fallback",
                                                    "public", "pronouns", "tags",    "belongs", "lexicon"};

// ---- identity/characters.toml ----

// One binding: a row, an entity id or a bar, exactly one of the three (checked below).
constexpr std::array<Field, 8> kBinding = {
    integer("param", 1, 0xFFFFFFFF),
    integer("entity", 1, 0xFFFFFFFF),
    integer("bar", 900000000, 999999999),  // authored for each encounter in this band (ER05 §6.2)
    text("form", 0, 32),
    integer("expect_name_id", 0, 0xFFFFFFFF),
    integer("expect_param", 1, 0xFFFFFFFF),
    boolean("verified"),
    text("note", 0, 200),
};
constexpr Spec kBindingSpec{kBinding};
constexpr std::array<Field, 6> kRow = {
    required(text("id", 0, 32)), required(text("file", 0, 96)), tables("bindings", 0, 32, &kBindingSpec),
    boolean("enabled"),          boolean("test_only"),          boolean("boss"),
};
constexpr Spec kRowSpec{kRow};
constexpr std::array<Field, 2> kIndex = {required(integer("schema", 1, 1)), tables("character", 0, 0, &kRowSpec)};
constexpr Spec kIndexSpec{kIndex};

bool is_character_path(std::string_view p) {
  constexpr std::string_view suffix = ".toml";
  if (!p.starts_with(kCharacterFolder) || !p.ends_with(suffix)) return false;
  p.remove_prefix(kCharacterFolder.size());
  return p.size() > suffix.size() && is_slug(p.substr(0, p.size() - suffix.size()), 32);
}

std::uint32_t u32_at(const toml::table& t, std::string_view key) {
  return static_cast<std::uint32_t>(t[key].value_or(std::int64_t{0}));
}

// Its brief and its label are our own words for a stranger: no capital inside them, so no name (O43).
bool names_someone(std::string_view s) {
  return std::any_of(s.begin(), s.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
}

}  // namespace

void read_character_index(const ContentFile& file, std::vector<PersonaRow>& rows, Errors& errors) {
  const std::size_t before = errors.count();
  auto table = parse(file, kContentFileMaxBytes, errors);
  if (!table) return;
  Checker(file.path, errors).check(*table, kIndexSpec, "");
  if (errors.count() != before) return;
  const auto* list = (*table)["character"].as_array();
  if (list == nullptr) return;
  for (const toml::node& n : *list) {
    const toml::table& t = *n.as_table();
    PersonaRow r;
    r.character = true;
    r.id = t["id"].value_or(std::string());
    r.file = t["file"].value_or(std::string());
    r.line = line_of(n);
    r.enabled = t["enabled"].value_or(true);
    r.test_only = t["test_only"].value_or(false);
    r.boss = t["boss"].value_or(false);
    if (!is_slug(r.id, 32)) errors.add(file.path, r.line, "character.id: must be a slug of at most 32 characters");
    // The id is the memory key, and world(), stage() and the pages name profiles by it: one profile's alone.
    if (std::any_of(rows.begin(), rows.end(), [&](const PersonaRow& x) { return x.id == r.id; })) {
      errors.add(file.path, r.line, "character.id: " + shown(r.id) + " is not unique among the personas and characters");
    }
    if (!is_character_path(r.file)) errors.add(file.path, r.line, "character.file: must be characters/<slug>.toml");
    if (const auto* a = t["bindings"].as_array()) {
      for (const toml::node& bn : *a) {
        const toml::table& b = *bn.as_table();
        const std::size_t line = line_of(bn);
        const std::uint32_t param = u32_at(b, "param"), entity = u32_at(b, "entity"), bar = u32_at(b, "bar");
        const bool verified = b["verified"].value_or(false);
        if ((param != 0) + (entity != 0) + (bar != 0) != 1) {
          errors.add(file.path, line, "character.bindings: each names exactly one of param, entity and bar");
          continue;
        }
        if (param == 0 && (b.contains("form") || b.contains("expect_name_id"))) {
          errors.add(file.path, line, "character.bindings: form and expect_name_id go with a param");
        }
        if (bar == 0 && b.contains("expect_param")) {
          errors.add(file.path, line, "character.bindings: expect_param goes with a bar");
        }
        // PL2: no row and no entity of a persona's, and none of another character's.
        const auto other = [&](auto&& holds) {
          return std::any_of(rows.begin(), rows.end(), [&](const PersonaRow& x) { return holds(x); });
        };
        if (param != 0) {
          NpcParamRow row;
          row.param = param;
          row.form = b["form"].value_or(std::string("default"));
          row.expect_name_id = u32_at(b, "expect_name_id");
          row.verified = verified;
          if (verified && row.expect_name_id == 0) {
            errors.add(file.path, line, "character.bindings: a verified param names its expect_name_id (PL2)");
          }
          if (other([&](const PersonaRow& x) {
                return std::any_of(x.npc_params.begin(), x.npc_params.end(),
                                   [&](const NpcParamRow& p) { return p.param == param; });
              })) {
            errors.add(file.path, line, "character.bindings: a param row of another profile (PL2)");
          }
          r.npc_params.push_back(std::move(row));
        } else if (entity != 0) {
          if (other([&](const PersonaRow& x) {
                return std::any_of(x.entity_ids.begin(), x.entity_ids.end(),
                                   [&](const EntityRow& e) { return e.id == entity; });
              })) {
            errors.add(file.path, line, "character.bindings: an entity id of another profile (PL2)");
          }
          r.entity_ids.push_back(EntityRow{entity, verified});
        } else {
          const std::uint32_t expect = u32_at(b, "expect_param");
          // A bar serves several encounters or phases, so two characters may share its name id when each names its
          // holder's row.
          if (other([&](const PersonaRow& x) {
                return std::any_of(x.bars.begin(), x.bars.end(), [&](const BarRow& o) {
                  return o.name_id == bar && (o.expect_param == expect || o.expect_param == 0 || expect == 0);
                });
              })) {
            errors.add(file.path, line, "character.bindings: a bar of another character (PL2)");
          }
          r.bars.push_back(BarRow{bar, expect, verified});
        }
      }
    }
    rows.push_back(std::move(r));
  }
}

std::optional<Persona> read_character(const ContentFile& file, const PersonaRow& row, Errors& errors) {
  const auto table = parse(file, kCharacterFileMaxBytes, errors);
  return table ? read_character(*table, file, row, errors) : std::nullopt;
}

std::optional<Persona> read_character(const toml::table& t, const ContentFile& file, const PersonaRow& row,
                                      Errors& errors) {
  const std::size_t before = errors.count();
  Checker(file.path, errors).check(t, kCharacterSpec, "");
  if (errors.count() != before) return std::nullopt;
  Persona p;
  CharacterFields c;
  c.own = row.own;
  c.brief = t["brief"].value_or(std::string());
  c.base = t["base"].value_or(std::string());
  c.speech = enum_of<CharacterSpeech>(t["speech"].value_or(std::string()), kSpeech, CharacterSpeech::Barks);
  c.own_register = t.contains("register");
  c.words_max = static_cast<std::uint8_t>(t["words_max"].value_or(std::int64_t{0}));
  c.replies = t["replies"].value_or(true);
  c.ambient = t["ambient"].value_or(true);
  c.lexicon = strings_at(t, "lexicon");
  c.knows = strings_at(t, "knows");
  if (const auto* a = t["knows_when"].as_array()) {
    for (const toml::node& n : *a) {
      const toml::table& k = *n.as_table();
      c.knows_when.push_back(KnowsWhen{k["when"].value_or(std::string()), k["text"].value_or(std::string()),
                                       static_cast<std::uint8_t>(k["spoiler"].value_or(std::int64_t{0})),
                                       strings_at(k, "lexicon"), line_of(n)});
    }
  }
  const bool speaks = c.speech == CharacterSpeech::Barks;
  p.character = std::move(c);
  read_shared(t, file, row, kCharacterIndexPath, p, errors);
  const std::size_t top = line_of(*t.get("id"));
  if (!row.own && names_someone(p.character->brief)) {  // the player may name whom they please
    errors.add(file.path, line_of(*t.get("brief")), "brief: our own words with no name in them, in lower case (O43)");
  }
  if (!p.character->base.empty() && !is_slug(p.character->base, 32)) {
    errors.add(file.path, line_of(*t.get("base")), "base: must be a card's id");
  }
  if (speaks) {
    for (const std::string_view k : {std::string_view("identity"), std::string_view("pronouns"),
                                     std::string_view("deflections")}) {
      if (!t.contains(k)) errors.add(file.path, top, std::string(k) + ": a character that speaks must set it");
    }
  } else {
    for (auto&& [k, v] : t) {
      if (std::find(kSeen.begin(), kSeen.end(), k.str()) == kSeen.end()) {
        errors.add(file.path, line_of(v),
                   std::string(k.str()) + ": a character that never speaks holds the seen fields alone");
      }
    }
  }
  if (t.contains("allegiance") && t["private"]["allegiance"]) {
    errors.add(file.path, line_of(*t.get("allegiance")), "allegiance: given twice, here and in private");
  }
  if (errors.count() != before) return std::nullopt;

  // The name on screen until the game's own is read: its label, else how others' prompts name it.
  if (p.display_name_fallback.empty()) p.display_name_fallback = p.character->brief;
  // `resolved` and the lints read the record as a persona's file holds it: the character's few names of its own go
  // under the persona's, and its one stage holds who it is.
  p.record = to_json_value(t);
  nlohmann::json& rec = p.record;
  rec["display_name_fallback"] = p.display_name_fallback;
  if (!rec.contains("register")) rec["register"] = "colloquial";  // the card's, once its base is joined (cards.hpp)
  p.reg = enum_of<Register>(rec["register"].get<std::string>(), kRegisters, Register::Colloquial);
  for (const auto& [from, to] : {std::pair{"allegiance", "allegiance"}, std::pair{"home", "ground"}}) {
    const auto it = rec.find(from);
    if (it == rec.end()) continue;
    rec["private"][to] = *it;
    rec.erase(from);
  }
  if (const auto seed = rec.find("seed"); seed != rec.end() && seed->contains("greet_player")) {
    (*seed)["greet"] = (*seed)["greet_player"];  // the fallback of its greeting, as a persona's (NPC §5.9)
    seed->erase("greet_player");
  }
  nlohmann::json stage = {{"id", kCharacterStage}, {"when", "true"}, {"at", "here"}, {"hears", "all"}, {"state", "awake"}};
  if (const auto aw = rec.find("awareness"); aw != rec.end() && aw->contains("hears")) {
    stage["hears"] = (*aw)["hears"];
    aw->erase("hears");
  }
  if (!speaks) stage["chat"] = "mute";
  if (const auto it = rec.find("identity"); it != rec.end()) {
    stage["identity"] = *it;
    rec.erase(it);
  }
  rec["stages"] = nlohmann::json::array({stage});
  PersonaStage s;
  s.id = std::string(kCharacterStage);
  s.when = "true";
  s.state = Conscious::Awake;
  s.chat = speaks ? ChatMode::Allowed : ChatMode::Mute;
  s.own_chat = !speaks;
  s.at = "here";
  s.shows = true;
  s.line = top;
  p.stages.push_back(std::move(s));
  return p;
}

void join_base(Persona& p, const ContentFile& card) {
  if (!p.character || p.character->speech != CharacterSpeech::Barks) return;  // the seen fields alone (O46)
  if (card.text.size() > kContentFileMaxBytes) return;
  const toml::parse_result parsed = toml::parse(card.text);
  if (!parsed) return;
  const toml::table& t = parsed.table();
  CharacterFields& c = *p.character;
  nlohmann::json& rec = p.record;
  p.hash = record_hash(p.hash + card.text);  // the card's words are the bio's too: a change of them retires its lines
  if (!c.own_register) {
    const std::string reg = t["register"].value_or(std::string("colloquial"));
    p.reg = enum_of<Register>(reg, kRegisters, Register::Colloquial);
    rec["register"] = reg;
  }
  if (c.words_max == 0) c.words_max = static_cast<std::uint8_t>(t["bark_words_max"].value_or(std::int64_t{0}));
  for (const auto& [from, to] : {std::pair{"allegiance", "allegiance"}, std::pair{"home", "ground"}}) {
    if (const auto text = t[from].value<std::string>(); text && !rec["private"].contains(to)) rec["private"][to] = *text;
  }
  if (c.knows.empty()) c.knows = strings_at(t, "knows");
  if (!rec.contains("subjects")) {
    if (auto subjects = strings_at(t, "subjects"); !subjects.empty()) rec["subjects"] = std::move(subjects);
  }
  if (!rec.contains("instructions")) {
    if (const auto text = t["instructions"].value<std::string>()) rec["instructions"] = *text;
  }
  // Its lines, key by key: the bio's own three, else the card's.
  if (const auto* seed = t["seed"].as_table()) {
    for (const Field& f : kSeed) {
      const std::string key(f.key == "greet_player" ? "greet" : f.key);
      if (rec.contains("seed") && rec["seed"].contains(key)) continue;
      if (auto lines = strings_at(*seed, f.key); lines.size() == 3) rec["seed"][key] = std::move(lines);
    }
  }
  for (std::string& term : strings_at(t, "lexicon")) {
    if (std::find(c.lexicon.begin(), c.lexicon.end(), term) != c.lexicon.end()) continue;
    c.lexicon.push_back(term);
    rec["lexicon"].push_back(std::move(term));
  }
}

}  // namespace en::core
