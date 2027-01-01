// The content pack: the persona index and the persona records, read and checked (content.hpp; NPC §2.1, §3.1, §3.2;
// DESIGN §11.4). Each file is checked as en-proto's unsafe_for_toml has it before toml++ reads it, then held to a
// schema of our own, written from NPC §3.1's table: types, the closed values, counts and caps in words and characters.
#include "en/core/content.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <string_view>
#include <type_traits>

#include <toml.hpp>

#include "en/core/asked_deed.hpp"  // kDeedNames
#include "en/core/cards.hpp"    // kPersonaCombatKeys
#include "en/core/knowledge.hpp"  // kWorldStagesPath
#include "en/core/profile.hpp"  // the player's layers
#include "en/core/prompt.hpp"   // kRecordFields
#include "belongs_read.hpp"  // proposal 0009 §2.1
#include "bio.hpp"
#include "character.hpp"
#include "own.hpp"
#include "schema.hpp"

namespace en::core {

namespace {

using namespace bio;
using namespace schema;

constexpr std::array<std::string_view, 3> kChat = {"allowed", "refuse", "mute"};
constexpr std::array<std::string_view, 4> kState = {"awake", "asleep", "senseless", "unknown"};
constexpr std::array<std::string_view, 3> kApproach = {"none", "native", "unknown"};
constexpr std::array<std::string_view, 2> kJourneyOn = {"seen", "event"};
constexpr std::array<std::string_view, 1> kFights = {"written"};  // beside a stage's `false`
// The four keys proposal 0006 moved out of the persona file (its §7; M3): each is refused, and says where it went.
constexpr std::string_view kMovedKnowledge =
    "is no key of a persona file since proposal 0006: what the NPC knows is its knowledge file's segments and links "
    "(knowledge/npcs/<id>.toml)";
constexpr std::string_view kMovedTie =
    "is no key of a persona file since proposal 0006: a tie is a segment of block \"news\" in the NPC's knowledge file "
    "(knowledge/npcs/<id>.toml)";
constexpr std::string_view kMovedKnows =
    "is no key of a stage since proposal 0006: write a segment of block \"news\" with by = \"own\", opened by "
    "since('<stage>'), in the NPC's knowledge file (knowledge/npcs/<id>.toml)";
constexpr std::string_view kMovedUnlock =
    "is no key of a stage since proposal 0006: write a segment of block \"self\", opened by since('<stage>'), in the "
    "NPC's knowledge file (knowledge/npcs/<id>.toml)";
// A list out of the four deeds that a line may ask for (asked_deed.hpp).
constexpr Field deeds(std::string_view key) {
  Field f = list(key, 0, 4);
  f.one_of = kDeedNames;
  return f;
}
constexpr std::array<Field, 7> kAwareness = {
    regions("home", 3),
    moved("tie", kMovedTie),
    list("skip", 0, 12, 0, 120),
    list("sleep_leads", 0, 20, 0, 8),
    choice("news", kNews),
    boolean("sight"),       // false: one who cannot see (Persona::sees)
    boolean("tells_dead"),  // true: one who tells the living from those who live in death (Persona::tells_dead)
};
// The persona's own [seed]: its greetings and, for a persona who fights, the combat keys of NPC §9.11 (cards.hpp's
// kPersonaCombatKeys, all of them or none; one breath each, held to the seed rules when the identity is built). And
// `lexicon`, the names such a one may call on in a fight beside their own, as a character's file lists them; and
// `asks_when_struck = false`, for one who asks the foe no question once the Tarnished struck first (struck_first.hpp).
constexpr std::array<Field, 12> kPersonaSeed = {
    list("greet", 3, 3, 20),       list("beckon", 3, 3, 20),     list("engaged", 3, 3, 10),
    list("struck_hard", 3, 3, 10), list("low_hp", 3, 3, 10),     list("ally_fell", 3, 3, 10),
    list("foe_fell", 3, 3, 10),    list("status_self", 3, 3, 10), list("status_warn", 3, 3, 10),
    list("answer", 3, 3, 10),      list("lexicon", 1, 4, 3),     boolean("asks_when_struck")};
constexpr Spec kPersonaSeedSpec{kPersonaSeed};
constexpr std::array<Field, 2> kWhereIn = {required(region("region")), required(text("where", 20))};
constexpr Spec kWhereInSpec{kWhereIn};
// `[stages.self]` (content.hpp's StageSelf): the persona's own fields that a stage may set anew, each held to its cap.
constexpr std::array<Field, 19> kSelf = {
    choice("register", kRegisters),
    text("what_they_are", 30),
    text("role", 20),
    text("appearance", 40),
    text("personality", 80),
    text("claims", 80),
    text("allegiance", 20),      // whom it serves from this stage on, as it would say it to a stranger
    list("seeks", 0, 2, 15),     // what it wants from this stage on, a next step in it, in the standing ones' stead
    text("style", 26),           // with `register` alone, the standing two go and the register's own sentence stands
    list("examples", 0, 4, 14),
    text("cadence", 60),
    text("diction", 40),
    text("deflection", 30),
    words1(list("openers", 0, 4)),
    tables("tics", 0, 3, &kTicSpec),
    list("deflections", 3, 5, 20),
    list("subjects", 3, 8, 10, 50),  // what it likes to talk of from here on (Persona::subjects_at)
    integer("reply_words_max", 10, 60),
    deeds("does"),  // the persona's own, set anew from this stage on; none: []
};
constexpr Spec kSelfSpec{kSelf};
// Where each of them stands in the record. The deflections and the subjects are never in a prompt's.
constexpr std::array<std::pair<std::string_view, std::string_view>, 17> kSelfAt = {{{"public", "what_they_are"},
                                                                                    {"public", "role"},
                                                                                    {"public", "appearance"},
                                                                                    {"private", "personality"},
                                                                                    {"private", "claims"},
                                                                                    {"private", "allegiance"},
                                                                                    {"private", "seeks"},
                                                                                    {"voice", "style"},
                                                                                    {"voice", "examples"},
                                                                                    {"voice", "cadence"},
                                                                                    {"voice", "diction"},
                                                                                    {"voice", "deflection"},
                                                                                    {"voice", "openers"},
                                                                                    {"voice", "tics"},
                                                                                    {"", "register"},
                                                                                    {"", "does"},
                                                                                    {"", "reply_words_max"}}};
constexpr std::array<Field, 34> kStage = {
    required(text("id", 0, 32)),
    required(text("when", 0, 200)),
    text("identity", 40),
    text("where", 20),
    // Where it is in one region, for a stage the Tarnished may meet it at in more than one (`at` is "here"): block 7's
    // place there, in `where`'s stead, which stays for any other region and an unknown one (Persona::resolved).
    tables("where_in", 1, 4, &kWhereInSpec),
    text("mood", 8),
    text("gist", 60),
    text("road", 30),
    region("at"),
    // What the speaker is called from this stage on, where it is another name than display_name_fallback, the one of the
    // first meeting; kept by the later stages until one sets its own (Persona::name_at).
    text("name", 0, 32),
    choice("hears", kHears),
    moved("knows", kMovedKnows),
    text("awaits", 0, 64),
    text("heard", 25),
    text("short", 8),
    moved("unlock", kMovedUnlock),
    list("forbid", 0, 6, 12),
    choice("chat", kChat),
    text("beckon", 20),
    text("beckon_src", 0, 64),
    text("talked", 0, 200),
    choice("state", kState),
    choice("approach", kApproach),
    number("approach_m"),
    text("approach_played", 0, 64),
    // The Journey's quest step (S14.3.d; O213): the line for the player as seen, and its title. Never rendered in a
    // prompt (kRecordFields holds neither); shown once the Tarnished met the NPC while the stage was its own.
    text("journey", 48),
    text("journey_title", 5),
    // When that step stands, if not at a meeting (`seen`, `event`); and the line on the chain's fell step for a death
    // at this stage (K72). Neither is rendered in a prompt.
    choice("journey_on", kJourneyOn),
    text("journey_fell", 48),
    // The stage's own fallback lines (P21 §3): `greet` and `beckon` as the persona's [seed] holds them, and for a
    // persona who fights its combat keys, all eight or none (NPC §9.11; Lore's S1, K278), each kept by the later
    // stages until one sets its own (Persona::seed_at). Never rendered in a prompt.
    table("seed", &kPersonaSeedSpec),
    // A stage at which a persona who fights cannot fight (a cell, a wound, a beaten maze): written only as false, it
    // bars the combat keys there, and no pool line is prepared for it (K278).
    boolean_or("fights", kFights),
    // Who the persona has become, for the two decisions that say who speaks or is spoken to (NPC §9.2): it stands in
    // for `public.summary`, the first meeting's, from this stage on (Persona::summary_at). Never in a prompt of dialogue.
    text("summary", 40),
    // What someone who doesn't know its name sees from this stage on, in the persona's own `seen_as`' stead.
    text("seen_as", 10),
    // What it is, how it looks and how it speaks from this stage on, in the persona's own fields' stead.
    table("self", &kSelfSpec),
};
constexpr Spec kStageSpec{kStage};
constexpr Spec kAwarenessSpec{kAwareness};
// The portrait beside the chat box (O243; content.hpp's Portrait).
constexpr std::array<Field, 3> kPortrait = {required(list("stages", 1, 16, 0, 32)), number("low_m"), number("high_m")};
constexpr Spec kPortraitSpec{kPortrait};
// `[presence]` (O242; companions.hpp): a persona who is there with no body, beside a lit grace or with the Tarnished.
constexpr std::array<std::string_view, 2> kPresenceBy = {"grace", "tarnished"};
constexpr std::array<std::string_view, 4> kPresenceSwitch = {"at_graces", "in_doll", "in_ashes", "in_stone"};
// `[presence.visits]` (O245; visits.hpp): one who comes to the Tarnished now and then, before it travels with them.
constexpr std::array<std::string_view, 4> kVisitOn = {"world", "land", "foe", "quiet"};
constexpr std::array<Field, 3> kVisitMoment = {
    required(choice("on", kVisitOn)),
    text("is", 0, 32),
    required(text("words", 40)),
};
constexpr Spec kVisitMomentSpec{kVisitMoment};
constexpr std::array<Field, 4> kVisits = {
    required(list("stages", 1, 16, 0, 32)),
    regions("not_in", 8),
    required(text("where", 40)),
    required(tables("moment", 1, 8, &kVisitMomentSpec)),
};
constexpr Spec kVisitsSpec{kVisits};
constexpr std::array<Field, 7> kPresence = {
    required(choice("by", kPresenceBy)),
    choice("switch", kPresenceSwitch),
    boolean("witnesses"),
    text("where", 40),
    required(list("stages", 1, 16, 0, 32)),
    regions("not_in", 8),
    table("visits", &kVisitsSpec),
};
constexpr Spec kPresenceSpec{kPresence};
// One other the character knows, by the id of its row, and what it calls them (Lore's e458; content.hpp's Call).
constexpr std::array<Field, 2> kCall = {required(text("who", 0, 32)), required(text("name", 0, 32))};
constexpr Spec kCallSpec{kCall};
constexpr std::array<Field, 31> kPersona = {
    required(text("id", 0, 32)),
    required(integer("schema", 1, 1)),
    choice("drafted", kDrafted),  // provenance, code only (PL12; NPC §4.5): how it was drafted
    text("review", 0, 64),        // and its review record: a review's id, or "pending" until the owner's review
    required(text("display_name_fallback", 0, 32)),
    text("title", 0, 48),  // O196: a title, never part of the name; block 2 tells the model which is which
    boolean("young"),      // a child, or one who speaks as a child: block 3 keeps courting out of its talk
    table("tags", &kTagsSpec),  // O193: race and faction, code only
    table("belongs", &kBelongsSpec),  // proposal 0009 §2.1: what the character is, for the deriver; code only
    required(choice("register", kRegisters)),
    integer("reply_words_max", 10, 60),
    list("address_forms", 0, 3, 3),
    required(choice("pronouns", kPronouns)),
    required(list("deflections", 3, 5, 20)),
    list("subjects", 0, 8, 10, 50),
    list("stirs", 0, 6, 12),
    text("instructions", 35, 210),
    table("public", &kPublicSpec),
    table("private", &kPrivateSpec),
    table("voice", &kVoiceSpec),
    moved("knowledge", kMovedKnowledge),
    table("awareness", &kAwarenessSpec),
    table("companion", &kCompanionSpec),
    table("portrait", &kPortraitSpec),
    table("presence", &kPresenceSpec),
    text("seen_as", 10),  // what someone who doesn't know its name sees: "an old smith in chains"
    tables("calls", 0, 48, &kCallSpec),
    table("seed", &kPersonaSeedSpec),
    choice("fights", kFights),
    deeds("does"),  // what the game itself has it do for the Tarnished (asked_deed.hpp)
    required(tables("stages", 1, 16, &kStageSpec)),  // NPC §3.2: 16 since WHY§1230 (the witch's track has 13)
};
constexpr Spec kPersonaSpec{kPersona};

// ---- identity/personas.toml ----

constexpr std::array<Field, 8> kNpcParam = {
    required(integer("param", 1, 0xFFFFFFFF)),
    required(text("form", 0, 32)),
    integer("expect_name_id", 0, 0xFFFFFFFF),
    boolean("verified"),
    text("reveal_stage", 0, 32),
    text("from_stage", 0, 32),
    text("until_stage", 0, 32),
    text("pose", 1, 8),
};
constexpr Spec kNpcParamSpec{kNpcParam};
constexpr std::array<Field, 3> kEntity = {required(integer("id", 1, 0xFFFFFFFF)), boolean("verified"), text("note", 0, 200)};
constexpr Spec kEntitySpec{kEntity};
constexpr std::array<Field, 3> kFlagBlock = {required(text("alias", 0, 32)), required(integer("base", 0, 0xFFFFFFFF)),
                                             boolean("verified")};
constexpr Spec kFlagBlockSpec{kFlagBlock};
constexpr std::array<Field, 9> kRow = {
    required(text("id", 0, 32)),
    required(text("file", 0, 96)),
    integer("talk_code", 0, 0xFFFF),
    table("flag_block", &kFlagBlockSpec),
    tables("npc_params", 0, 32, &kNpcParamSpec),
    tables("entity_ids", 0, 16, &kEntitySpec),
    boolean("enabled"),
    boolean("test_only"),
    boolean("boss"),
};
constexpr Spec kRowSpec{kRow};
constexpr std::array<Field, 3> kAlias = {required(text("old", 0, 32)), required(text("new", 0, 32)),
                                         required(text("since", 0, 16))};
constexpr Spec kAliasSpec{kAlias};
constexpr std::array<Field, 3> kIndex = {required(integer("schema", 1, 1)), tables("persona", 0, 0, &kRowSpec),
                                         tables("alias", 0, 0, &kAliasSpec)};
constexpr Spec kIndexSpec{kIndex};

// ---- overrides/disable.toml (ARCH §11.6; DESIGN §11.4) ----

constexpr std::array<Field, 6> kDisable = {
    list("personas", 0, 0, 0, 64), list("cards", 0, 0, 0, 64),    list("characters", 0, 0, 0, 64),
    list("kb", 0, 0, 0, 64),       list("triggers", 0, 0, 0, 64), list("rules", 0, 0, 0, 64),
};
constexpr Spec kDisableSpec{kDisable};

// Turns off the personas and characters the file names by id (their rows read as not enabled, so no record is read for
// them and no index, directory or knowledge holds them) and lists them in the pack. An id that names nothing is a
// warning, never an error (S11.3.g); a list not acted on yet (kb, triggers, rules) draws one warning. The file's schema is checked as any content's: an unknown key or a wrong
// type is an error. A warning names the key and the item's place, never the id.
void read_disable(const ContentFile& file, ContentPack& pack, const std::set<std::string>& card_files, Errors& errors) {
  const std::size_t before = errors.count();
  auto table = parse(file, kContentFileMaxBytes, errors);
  if (!table) return;
  Checker(file.path, errors).check(*table, kDisableSpec, "");
  if (errors.count() != before) return;
  const auto warn = [&](std::size_t line, std::string problem) {
    if (pack.warnings.size() < 64) pack.warnings.push_back(ContentError{file.path, line, std::move(problem)});
  };
  const auto profiles = [&](const char* key, const char* what, bool character, std::vector<std::string>& off) {
    const auto* list = (*table)[key].as_array();
    for (std::size_t i = 0; list != nullptr && i < list->size(); ++i) {
      const toml::node& n = *list->get(i);
      const std::string id = n.value_or(std::string());
      const auto row = std::find_if(pack.rows.begin(), pack.rows.end(),
                                    [&](const PersonaRow& r) { return r.id == id && r.character == character; });
      if (row == pack.rows.end()) {
        warn(line_of(n), std::string(key) + "[" + std::to_string(i) + "]: names no " + what +
                             " of the index, so nothing is turned off");
        continue;
      }
      row->enabled = false;
      if (std::find(off.begin(), off.end(), id) == off.end()) off.push_back(id);
    }
  };
  profiles("personas", "persona", false, pack.disabled_personas);
  profiles("characters", "character", true, pack.disabled_characters);
  if (const auto* list = (*table)["cards"].as_array()) {
    for (std::size_t i = 0; i < list->size(); ++i) {
      const toml::node& n = *list->get(i);
      const std::string id = n.value_or(std::string());
      if (!card_files.contains("archetypes/" + id + ".toml")) {
        warn(line_of(n), "cards[" + std::to_string(i) + "]: names no shipped card, so nothing is turned off");
        continue;
      }
      if (std::find(pack.disabled_cards.begin(), pack.disabled_cards.end(), id) == pack.disabled_cards.end()) {
        pack.disabled_cards.push_back(id);
      }
    }
  }
  for (const char* key : {"kb", "triggers", "rules"}) {
    if (const auto* list = (*table)[key].as_array(); list != nullptr && !list->empty()) {
      warn(line_of(*list), std::string(key) + ": not read in this version, so nothing is turned off");
    }
  }
}

bool is_persona_path(std::string_view p) {
  constexpr std::string_view prefix = "personas/";
  constexpr std::string_view suffix = ".toml";
  if (p.size() <= prefix.size() + suffix.size() || p.substr(0, prefix.size()) != prefix ||
      p.substr(p.size() - suffix.size()) != suffix) {
    return false;
  }
  return is_slug(p.substr(prefix.size(), p.size() - prefix.size() - suffix.size()), 32);
}

std::vector<PersonaRow> read_index(const ContentFile& file, Errors& errors) {
  std::vector<PersonaRow> rows;
  const std::size_t before = errors.count();
  auto table = parse(file, kContentFileMaxBytes, errors);
  if (!table) return rows;
  Checker(file.path, errors).check(*table, kIndexSpec, "");
  if (errors.count() != before) return rows;
  std::set<std::string> ids;
  std::map<std::uint32_t, std::string> params;
  std::map<std::uint32_t, std::string> entities;
  if (const auto* list = (*table)["persona"].as_array()) {
    for (const toml::node& n : *list) {
      const toml::table& t = *n.as_table();
      PersonaRow r;
      r.id = t["id"].value_or(std::string());
      r.file = t["file"].value_or(std::string());
      r.line = line_of(n);
      if (const auto tc = t["talk_code"].value<std::int64_t>()) r.talk_code = static_cast<std::uint16_t>(*tc);
      if (const auto* fb = t["flag_block"].as_table()) {
        r.flag_block = FlagBlockRef{(*fb)["alias"].value_or(std::string()),
                                    static_cast<std::uint32_t>((*fb)["base"].value_or(std::int64_t{0})),
                                    (*fb)["verified"].value_or(false)};
      }
      r.enabled = t["enabled"].value_or(true);
      r.test_only = t["test_only"].value_or(false);
      r.boss = t["boss"].value_or(false);
      if (!is_slug(r.id, 32)) errors.add(file.path, r.line, "persona.id: must be a slug of at most 32 characters");
      if (!ids.insert(r.id).second) errors.add(file.path, r.line, "persona.id: " + shown(r.id) + " is not unique");
      if (!is_persona_path(r.file)) errors.add(file.path, r.line, "persona.file: must be personas/<slug>.toml");
      if (const auto* a = t["npc_params"].as_array()) {
        for (const toml::node& p : *a) {
          const toml::table& pt = *p.as_table();
          NpcParamRow row;
          row.param = static_cast<std::uint32_t>(pt["param"].value_or(std::int64_t{0}));
          row.form = pt["form"].value_or(std::string());
          row.expect_name_id = static_cast<std::uint32_t>(pt["expect_name_id"].value_or(std::int64_t{0}));
          row.verified = pt["verified"].value_or(false);
          row.reveal_stage = pt["reveal_stage"].value_or(std::string());
          row.from_stage = pt["from_stage"].value_or(std::string());
          row.until_stage = pt["until_stage"].value_or(std::string());
          if (const auto word = pt["pose"].value<std::string>()) {
            if (const auto pose = read_pose(*word)) {
              row.pose = *pose;
            } else {
              errors.add(file.path, line_of(p), "persona.npc_params: pose is ground, seat, kneels, lies or free");
            }
          }
          const auto [it, fresh] = params.emplace(row.param, r.id);
          if (!fresh && it->second != r.id) {
            errors.add(file.path, line_of(p), "persona.npc_params: a param row is bound to two personas");
          }
          r.npc_params.push_back(std::move(row));
        }
      }
      if (const auto* a = t["entity_ids"].as_array()) {
        for (const toml::node& e : *a) {
          const toml::table& et = *e.as_table();
          EntityRow row;
          row.id = static_cast<std::uint32_t>(et["id"].value_or(std::int64_t{0}));
          row.verified = et["verified"].value_or(false);
          const auto [it, fresh] = entities.emplace(row.id, r.id);
          if (!fresh && it->second != r.id) {
            errors.add(file.path, line_of(e), "persona.entity_ids: an entity id is bound to two personas");
          }
          r.entity_ids.push_back(row);
        }
      }
      rows.push_back(std::move(r));
    }
  }
  return rows;
}

// ---- knowledge/npcs/<id>.toml, for the stages it names ----

// The stages a knowledge file's criteria name through during('s') and since('s') (proposal 0006 §4.4), from every
// `when` list of the file. Such a stage shows something of its own, as one that sets a field of the persona file
// does: the strict rule (NPC §3.2) then holds it inactive while its `when` is Unknown, so nothing a knowledge file
// opens rests on an unverified stage. A file that does not parse names none; units.cpp reports it.
// The stages one criterion names through during('s') and since('s').
void stages_named(std::string_view text, std::set<std::string>& out) {
  for (const std::string_view atom : {std::string_view("during"), std::string_view("since")}) {
    for (std::size_t at = text.find(atom); at != std::string_view::npos; at = text.find(atom, at + 1)) {
      std::size_t i = text.find_first_not_of(" \t", at + atom.size());
      if (i == std::string_view::npos || text[i] != '(') continue;
      i = text.find_first_not_of(" \t", i + 1);
      if (i == std::string_view::npos || text[i] != '\'') continue;
      const std::size_t end = text.find('\'', i + 1);
      if (end != std::string_view::npos) out.insert(std::string(text.substr(i + 1, end - i - 1)));
    }
  }
}

void stages_named(const toml::node& n, std::set<std::string>& out) {
  if (const toml::table* t = n.as_table()) {
    for (auto&& [k, v] : *t) {
      const toml::array* list = k.str() == "when" ? v.as_array() : nullptr;
      if (list == nullptr) {
        stages_named(v, out);
        continue;
      }
      for (const toml::node& item : *list) stages_named(item.value_or(std::string()), out);
    }
  } else if (const toml::array* a = n.as_array()) {
    for (const toml::node& item : *a) stages_named(item, out);
  }
}

// ---- personas/<id>.toml ----

std::optional<Persona> read_persona(const ContentFile& file, const PersonaRow& row, Errors& errors) {
  const std::size_t before = errors.count();
  auto table = parse(file, kPersonaFileMaxBytes, errors);
  if (!table) return std::nullopt;
  Checker checker(file.path, errors);
  checker.check(*table, kPersonaSpec, "");
  if (errors.count() != before) return std::nullopt;
  const toml::table& t = *table;
  Persona p;
  bio::read_shared(t, file, row, kPersonaIndexPath, p, errors);
  // NPC §9.11: a persona who fights seeds every combat key; one that does not, none.
  const auto combat_keys = [](const toml::table& seed) {
    std::size_t combat = 0;
    for (const std::string_view k : kPersonaCombatKeys) combat += seed.contains(k) ? 1 : 0;
    return combat;
  };
  bool fights = false;
  if (const auto* seed = t["seed"].as_table()) {
    const std::size_t combat = combat_keys(*seed);
    fights = combat == kPersonaCombatKeys.size();
    if (combat != 0 && combat != kPersonaCombatKeys.size()) {
      errors.add(file.path, line_of(*t.get("seed")),
                 "seed: a persona who fights seeds all eight combat keys (engaged, struck_hard, low_hp, ally_fell, "
                 "foe_fell, status_self, status_warn, answer), and one who does not, none (NPC §9.11)");
    }
    for (const char* key : {"lexicon", "asks_when_struck"}) {
      if (fights || !seed->contains(key)) continue;
      errors.add(file.path, line_of(*seed->get(key)),
                 std::string("seed.") + key + ": only a persona who fights, with combat keys in its [seed], has it");
    }
  }
  const bool written = t["fights"].as_string() != nullptr;  // at every stage where it fights
  if (written && !fights) {
    errors.add(file.path, line_of(*t.get("fights")), "fights: only a persona who fights, with combat keys in its [seed], has it");
  }
  std::set<std::string> stage_ids;
  const toml::array& stages = *t["stages"].as_array();
  for (std::size_t i = 0; i < stages.size(); ++i) {
    const toml::table& st = *stages.get(i)->as_table();
    PersonaStage s;
    s.id = st["id"].value_or(std::string());
    s.when = st["when"].value_or(std::string());
    s.line = line_of(*stages.get(i));
    const std::string at = "stages[" + std::to_string(i) + "]";
    if (!is_slug(s.id, 32)) errors.add(file.path, s.line, at + ".id: must be a slug of at most 32 characters");
    if (!stage_ids.insert(s.id).second) errors.add(file.path, s.line, at + ".id: " + shown(s.id) + " is not unique");
    if (const auto v = st["state"].value<std::string>()) s.state = enum_of<Conscious>(*v, kState, Conscious::Unknown);
    if (const auto v = st["approach"].value<std::string>()) s.approach = enum_of<Approach>(*v, kApproach, Approach::Unknown);
    if (const auto v = st["chat"].value<std::string>()) {
      s.chat = enum_of<ChatMode>(*v, kChat, ChatMode::Mute);
      s.own_chat = true;
    }
    // `state` is inherited and `chat` is not: without this, a stage after a sleep would let them talk and leave them
    // silent, with nothing to show for it (K799.3).
    if (i != 0 && !s.state && s.chat == ChatMode::Allowed) {
      if (const Conscious was = p.state_at(i - 1); was == Conscious::Asleep || was == Conscious::Senseless) {
        errors.add(file.path, s.line,
                   at + ".state: must be set, since talk is allowed here and the stage before leaves them " +
                       std::string(to_string(was)));
      }
    }
    if (const auto v = st["at"].value<std::string>()) {
      s.at = *v;
    } else if (!p.stages.empty()) {
      s.at = p.stages.back().at;
    }
    if (const auto v = st["name"].value<std::string>()) {
      s.name = *v;
    } else if (!p.stages.empty()) {
      s.name = p.stages.back().name;
    }
    // A stage also shows when the NPC's knowledge file names it (stages_named, below; proposal 0006 §4.4).
    // `journey` and `journey_fell` too (S14.3.d): a stage whose line the Journey would show is never active on an
    // Unknown `when`.
    constexpr std::array<std::string_view, 17> kShows = {"identity", "beckon", "gist",  "where",   "mood",
                                                         "road",     "at",     "hears", "heard",   "short",
                                                         "journey",  "journey_fell", "seed", "summary", "seen_as",
                                                         "name",     "self"};
    s.shows = std::any_of(kShows.begin(), kShows.end(), [&](std::string_view k) { return st.contains(k); }) ||
              (s.own_chat && s.chat == ChatMode::Allowed);
    if (i == 0) {
      if (s.when != "true") errors.add(file.path, s.line, at + ".when: the base stage's must be \"true\"");
      if (st.contains("seed")) errors.add(file.path, s.line, at + ".seed: the base stage's seed is the persona's [seed]");
      if (st.contains("summary")) errors.add(file.path, s.line, at + ".summary: the base stage's is public.summary");
      if (st.contains("seen_as")) errors.add(file.path, s.line, at + ".seen_as: the base stage's is the persona's own");
      if (st.contains("name")) errors.add(file.path, s.line, at + ".name: the base stage's is display_name_fallback");
      if (st.contains("self")) errors.add(file.path, s.line, at + ".self: the base stage's is the persona's own");
      for (const std::string_view k : {std::string_view("road"), std::string_view("at"), std::string_view("state")}) {
        if (!st.contains(k)) errors.add(file.path, s.line, at + "." + std::string(k) + ": the base stage must set it");
      }
    }
    if (const auto* me = st["self"].as_table()) {
      if (me->empty()) errors.add(file.path, s.line, at + ".self: must set one of its fields");
      s.self.emplace();
      if (const auto v = (*me)["register"].value<std::string>()) s.self->reg = enum_of<Register>(*v, kRegisters, p.reg);
      if (const auto v = (*me)["reply_words_max"].value<std::int64_t>()) s.self->reply_words_max = static_cast<std::uint8_t>(*v);
      if (me->contains("deflections")) s.self->deflections = strings_at(*me, "deflections");
      if (me->contains("subjects")) s.self->subjects = strings_at(*me, "subjects");
      if (me->contains("openers")) s.self->openers = strings_at(*me, "openers");
      if (const auto* tics = (*me)["tics"].as_array()) s.self->tics = bio::read_tics(*tics);
    }
    if (st.contains("beckon") != st.contains("beckon_src")) {
      errors.add(file.path, s.line, at + ".beckon: needs beckon_src, and beckon_src needs beckon");
    }
    if (const auto* in = st["where_in"].as_array()) {
      if (!st.contains("where")) errors.add(file.path, s.line, at + ".where_in: needs where, for any other region");
      if (s.at != "here") {
        errors.add(file.path, s.line, at + ".where_in: the stage stands in one place, so its `where` says it (at is not \"here\")");
      }
      std::set<std::string> regions_named;
      for (const toml::node& w : *in) {
        const toml::table* wt = w.as_table();
        if (wt != nullptr && !regions_named.insert((*wt)["region"].value_or(std::string())).second) {
          errors.add(file.path, line_of(w), at + ".where_in: names a region twice");
        }
      }
    }
    s.journey = st["journey"].value_or(std::string());
    s.journey_title = st["journey_title"].value_or(std::string());
    if (s.journey.empty() != s.journey_title.empty()) {
      errors.add(file.path, s.line, at + ".journey: needs journey_title, and journey_title needs journey");
    }
    if (const auto on = st["journey_on"].value<std::string>()) {
      s.journey_on = *on == "event" ? PersonaStage::JourneyOn::Event : PersonaStage::JourneyOn::Seen;
      if (i == 0 && !(*on == "seen" && s.own_chat && s.chat == ChatMode::Refuse)) {
        errors.add(file.path, s.line,
                   at + ".journey_on: never on the base stage, whose line is the first meeting's, but for \"seen\" where "
                        "it refuses talk");
      } else if (s.journey.empty()) {
        errors.add(file.path, s.line, at + ".journey_on: needs journey, the line it places");
      }
    }
    s.journey_fell = st["journey_fell"].value_or(std::string());
    for (const char* key : {"lexicon", "asks_when_struck"}) {
      if (st["seed"][key]) errors.add(file.path, s.line, at + ".seed." + key + ": only the persona's own [seed] has it");
    }
    // A stage's own combat set, all eight keys or none, only where the persona fights; or `fights = false` (K278). With
    // `fights = "written"` it says the written lines alone, its own set's or the persona's.
    const std::size_t stage_combat = st["seed"].as_table() != nullptr ? combat_keys(*st["seed"].as_table()) : 0;
    if (stage_combat != 0 && stage_combat != kPersonaCombatKeys.size()) {
      errors.add(file.path, s.line, at + ".seed: a stage's combat keys are all eight or none (NPC §9.11)");
    } else if (stage_combat != 0 && !fights) {
      errors.add(file.path, s.line, at + ".seed: combat keys at a stage need the persona's own, in its [seed], first");
    }
    s.written = written || st["fights"].as_string() != nullptr;
    if (st["fights"].as_string() != nullptr && !fights) {
      errors.add(file.path, s.line, at + ".fights: only a persona who fights, with combat keys in its [seed], has it");
    }
    if (const auto f = st["fights"].value<bool>()) {
      s.fights = *f;
      if (*f) {
        errors.add(file.path, s.line, at + ".fights: only false or \"written\"; a stage fights where its persona does");
      } else if (!fights) {
        errors.add(file.path, s.line, at + ".fights: only a persona who fights, with combat keys in its [seed], has it");
      } else if (stage_combat != 0) {
        errors.add(file.path, s.line, at + ".fights: a stage that bars the combat keys carries none of its own");
      }
    }
    if (const auto src = st["beckon_src"].value<std::string>(); src && src->rfind("ci:", 0) == 0 && !row.test_only) {
      errors.add(file.path, s.line, at + ".beckon_src: a ci: record only on a test_only persona");
    }
    p.stages.push_back(std::move(s));
  }
  p.seen_as = t["seen_as"].value_or(std::string());
  if (const auto* calls = t["calls"].as_array()) {
    for (const toml::node& n : *calls) {
      const toml::table& c = *n.as_table();
      Call call{c["who"].value_or(std::string()), c["name"].value_or(std::string())};
      if (call.who == p.id) {
        errors.add(file.path, line_of(n), "calls.who: is the persona itself");
      } else if (std::any_of(p.calls.begin(), p.calls.end(), [&](const Call& o) { return o.who == call.who; })) {
        errors.add(file.path, line_of(n), "calls.who: " + shown(call.who) + " is called by two names");
      }
      p.calls.push_back(std::move(call));
    }
  }
  if (const auto* pt = t["portrait"].as_table()) {
    const std::size_t line = line_of(*t.get("portrait"));
    Portrait v;
    for (const toml::node& n : *(*pt)["stages"].as_array()) {
      v.stages.push_back(n.value_or(std::string()));
      if (!stage_ids.contains(v.stages.back())) {
        errors.add(file.path, line, "portrait.stages: " + shown(v.stages.back()) + " is no stage of the persona's");
      }
    }
    v.low_m = (*pt)["low_m"].value_or(v.low_m);
    v.high_m = (*pt)["high_m"].value_or(v.high_m);
    // Half a metre at least: a crop of a face alone shows the frame's own grain; above any figure of a person's size,
    // there is nothing to show.
    if (!(v.low_m >= 0.0f) || !(v.high_m <= 4.0f) || !(v.high_m - v.low_m >= 0.5f)) {
      errors.add(file.path, line, "portrait: low_m and high_m are metres above the feet, within 0 to 4 and 0.5 apart at least");
    }
    if (p.id.size() > kPortraitIdMax) {
      errors.add(file.path, line, "portrait: the persona's id is at most " + std::to_string(kPortraitIdMax) + " characters");
    }
    p.portrait = std::move(v);
  }
  if (const auto* pr = t["presence"].as_table()) {
    Presence q;
    q.line = line_of(*pr);
    q.by = (*pr)["by"].value_or(std::string()) == "tarnished" ? Presence::By::Tarnished : Presence::By::Grace;
    q.off_by = q.by == Presence::By::Grace ? Presence::Switch::AtGraces : Presence::Switch::InDoll;
    if (const auto word = (*pr)["switch"].value<std::string>()) {
      const auto at = std::find(kPresenceSwitch.begin(), kPresenceSwitch.end(), *word);
      if (at != kPresenceSwitch.end()) q.off_by = static_cast<Presence::Switch>(at - kPresenceSwitch.begin());
    }
    q.witnesses = (*pr)["witnesses"].value_or(true);
    q.where = (*pr)["where"].value_or(std::string());
    const auto words = [](const toml::table& from, const char* key, std::vector<std::string>& to) {
      if (const auto* a = from[key].as_array()) {
        for (const toml::node& n : *a) to.push_back(n.value_or(std::string()));
      }
    };
    const auto stages = [&](const std::vector<std::string>& ids, std::size_t line_at, const std::string& key) {
      for (const std::string& id : ids) {
        const auto at = std::find_if(p.stages.begin(), p.stages.end(), [&](const PersonaStage& s) { return s.id == id; });
        if (at == p.stages.end()) {
          errors.add(file.path, line_at, key + ": names no stage of this file");
        } else if (at == p.stages.begin()) {
          errors.add(file.path, line_at, key + ": never the base stage, which stands while no flag is read");
        } else {
          at->shows = true;  // it is there at this stage alone: never on a flag that cannot be read
        }
      }
    };
    words(*pr, "stages", q.stages);
    words(*pr, "not_in", q.not_in);
    stages(q.stages, q.line, "presence.stages");
    if (const auto* vt = (*pr)["visits"].as_table()) {
      Visits v;
      v.line = line_of(*vt);
      words(*vt, "stages", v.stages);
      words(*vt, "not_in", v.not_in);
      v.where = (*vt)["where"].value_or(std::string());
      stages(v.stages, v.line, "presence.visits.stages");
      if (q.by != Presence::By::Tarnished) {
        errors.add(file.path, v.line, "presence.visits: only one who later travels with the Tarnished visits them");
      }
      if (!q.witnesses) errors.add(file.path, v.line, "presence.visits: one who takes nothing in has no moment to come at");
      if (std::any_of(v.stages.begin(), v.stages.end(), [&](const std::string& s) {
            return std::find(q.stages.begin(), q.stages.end(), s) != q.stages.end();
          })) {
        errors.add(file.path, v.line, "presence.visits.stages: one it is always there at needs no visit");
      }
      if (const auto* ms = (*vt)["moment"].as_array()) {
        for (const toml::node& n : *ms) {
          const toml::table* mt = n.as_table();
          if (mt == nullptr) continue;
          VisitMoment m;
          m.line = line_of(*mt);
          const std::string on = (*mt)["on"].value_or(std::string());
          m.on = on == "world"  ? VisitMoment::On::World
                 : on == "land" ? VisitMoment::On::Land
                 : on == "foe"  ? VisitMoment::On::Foe
                                : VisitMoment::On::Quiet;
          m.is = (*mt)["is"].value_or(std::string());
          m.words = (*mt)["words"].value_or(std::string());
          const std::string key = "presence.visits.moment[" + std::to_string(v.moments.size()) + "]";
          if (m.on == VisitMoment::On::World ? m.is.empty() : !m.is.empty() && m.on != VisitMoment::On::Land) {
            errors.add(file.path, m.line, key + ".is: a world stage for `world`, a region for `land` if only that one, else none");
          }
          if (m.words.find("{}") != std::string::npos && m.on != VisitMoment::On::Land) {
            errors.add(file.path, m.line, key + ".words: only a land has a name to stand for the braces");
          }
          v.moments.push_back(std::move(m));
        }
      }
      q.visits = std::move(v);
    }
    p.presence = std::move(q);
  }
  if (errors.count() != before) return std::nullopt;
  p.record = to_json_value(t);
  return p;
}

std::uint64_t fnv1a(std::string_view bytes, std::uint64_t h) {
  for (const char c : bytes) {
    h ^= static_cast<unsigned char>(c);
    h *= 0x100000001b3ull;
  }
  return h;
}

}  // namespace

std::optional<Pose> read_pose(std::string_view word) noexcept {
  if (word == "ground") return Pose::Ground;
  if (word == "seat") return Pose::Seat;
  if (word == "kneels") return Pose::Kneels;
  if (word == "lies") return Pose::Lies;
  if (word == "free") return Pose::Free;
  return std::nullopt;
}

std::string describe(const ContentError& e) {
  if (e.file.empty()) return e.problem;
  return e.file + ":" + std::to_string(e.line) + ": " + e.problem;
}

const char* to_string(Register v) noexcept {
  const auto i = static_cast<std::size_t>(v);
  return i < kRegisters.size() ? kRegisters[i].data() : "formal";
}
const char* to_string(ChatMode v) noexcept {
  const auto i = static_cast<std::size_t>(v);
  return i < kChat.size() ? kChat[i].data() : "mute";
}
const char* to_string(Conscious v) noexcept {
  const auto i = static_cast<std::size_t>(v);
  return i < kState.size() ? kState[i].data() : "unknown";
}

nlohmann::json Persona::resolved(std::size_t active, bool with_layer, std::string_view region) const {
  // The record with `stages` replaced by the active stage, §3.2's inheritance applied (`road`, `at`, `hears` and
  // `knows` from the last stage that set them), and the player's layer's fields over the shipped ones...
  nlohmann::json full = record;
  full.erase("stages");
  if (with_layer && layer) {
    for (const auto& [k, v] : layer->fields.items()) full[k] = v;
  }
  if (const auto rs = record.find("stages"); rs != record.end() && rs->is_array() && !rs->empty()) {
    const std::size_t last = std::min(active, rs->size() - 1);
    nlohmann::json stage = (*rs)[last];
    for (const char* k : {"road", "at", "hears"}) {
      if (stage.contains(k)) continue;
      for (std::size_t i = last; i-- > 0;) {
        if ((*rs)[i].contains(k)) {
          stage[k] = (*rs)[i][k];
          break;
        }
      }
    }
    if (const auto in = stage.find("where_in"); in != stage.end() && !region.empty()) {
      for (const nlohmann::json& w : *in) {
        if (w.at("region").get_ref<const std::string&>() == region) stage["where"] = w.at("where");
      }
    }
    full["stage"] = std::move(stage);
    // What a stage made of the persona itself (`[stages.self]`), each field from the latest stage that set it.
    for (const auto& [table, key] : kSelfAt) {
      for (std::size_t i = last; i > 0; --i) {
        const auto me = (*rs)[i].find("self");
        if (me == (*rs)[i].end()) continue;
        const bool has = me->contains(std::string(key));
        // A stage that names a register and no sentence or lines of its own speaks as that register does: the ones it
        // had belong to the voice it has left.
        const bool dropped = !has && (key == "style" || key == "examples") && me->contains("register");
        if (!has && !dropped) continue;
        if (has) {
          (table.empty() ? full : full[std::string(table)])[std::string(key)] = me->at(std::string(key));
        } else if (const auto in = full.find(std::string(table)); in != full.end()) {  // it may have no voice to leave
          in->erase(std::string(key));
        }
        break;
      }
    }
  }
  // ...then only the fields the dialogue prompt reads (kRecordFields), so nothing that is never rendered reaches the
  // renderer: the stages' `forbid` (eval-only, O36, O86), `when` and gate fields, the seed, the deflections, awareness.
  nlohmann::json out = nlohmann::json::object();
  for (const std::string_view path : kRecordFields) {
    const nlohmann::json* v = &full;
    std::string pointer;
    for (std::size_t start = 0; v != nullptr && start <= path.size();) {
      const std::size_t dot = std::min(path.find('.', start), path.size());
      const std::string key(path.substr(start, dot - start));
      const auto it = v->is_object() ? v->find(key) : v->end();
      v = v->is_object() && it != v->end() ? &*it : nullptr;
      pointer += "/" + key;
      start = dot + 1;
    }
    if (v != nullptr) out[nlohmann::json::json_pointer(pointer)] = *v;
  }
  return out;
}

std::string Persona::summary_at(std::size_t active) const {
  if (const auto rs = record.find("stages"); rs != record.end() && rs->is_array() && !rs->empty()) {
    for (std::size_t i = std::min(active, rs->size() - 1); i > 0; --i) {
      if (const auto s = (*rs)[i].find("summary"); s != (*rs)[i].end() && s->is_string()) return s->get<std::string>();
    }
  }
  const auto pub = record.find("public");
  return pub != record.end() && pub->is_object() ? pub->value("summary", std::string()) : std::string();
}

namespace {
// The latest stage up to `active` that sets `key`, a text; `own` when none does.
const std::string& latest_text(const nlohmann::json& record, std::size_t active, const char* key,
                               const std::string& own) {
  if (const auto rs = record.find("stages"); rs != record.end() && rs->is_array() && !rs->empty()) {
    for (std::size_t i = std::min(active, rs->size() - 1); i > 0; --i) {
      if (const auto s = (*rs)[i].find(key); s != (*rs)[i].end() && s->is_string()) return s->get_ref<const std::string&>();
    }
  }
  return own;
}

// The latest stage up to `active` whose `[stages.self]` sets `field`; `own` when none does.
template <typename T>
const T& latest_self(const std::vector<PersonaStage>& stages, std::size_t active, std::optional<T> StageSelf::*field,
                     const T& own) noexcept {
  for (std::size_t i = stages.empty() ? 0 : std::min(active, stages.size() - 1); i > 0; --i) {
    if (stages[i].self && ((*stages[i].self).*field)) return *((*stages[i].self).*field);
  }
  return own;
}
}  // namespace

const std::string& Persona::seen_as_at(std::size_t active) const {
  return latest_text(record, active, "seen_as", seen_as);
}

Register Persona::reg_at(std::size_t active) const noexcept { return latest_self(stages, active, &StageSelf::reg, reg); }

std::uint8_t Persona::words_at(std::size_t active) const noexcept {
  return latest_self(stages, active, &StageSelf::reply_words_max, reply_words_max);
}

const std::vector<std::string>& Persona::deflections_at(std::size_t active) const noexcept {
  return latest_self(stages, active, &StageSelf::deflections, deflections);
}

const std::vector<std::string>& Persona::openers_at(std::size_t active) const noexcept {
  return latest_self(stages, active, &StageSelf::openers, openers);
}

const std::vector<Tic>& Persona::tics_at(std::size_t active) const noexcept {
  return latest_self(stages, active, &StageSelf::tics, tics);
}

std::vector<std::string> Persona::subjects_at(std::size_t active) const {
  const auto listed = [](const nlohmann::json& of) {
    std::vector<std::string> out;
    if (const auto s = of.find("subjects"); s != of.end() && s->is_array()) {
      for (const auto& x : *s) {
        if (x.is_string()) out.push_back(x.get<std::string>());
      }
    }
    return out;
  };
  if (layer && layer->fields.contains("subjects")) return listed(layer->fields);
  return latest_self(stages, active, &StageSelf::subjects, listed(record));
}

std::vector<std::string> Persona::names() const {
  std::vector<std::string> all;
  const auto add = [&](const std::string& n) {
    if (!n.empty() && std::find(all.begin(), all.end(), n) == all.end()) all.push_back(n);
  };
  add(display_name_fallback);
  for (std::size_t i = 1; i < stages.size(); ++i) add(name_at(i));
  return all;
}

std::vector<std::string> Persona::seed_at(std::size_t active, std::string_view key) const {
  const std::string k(key);
  const auto lines_of = [](const nlohmann::json& holder) -> const nlohmann::json* {
    const auto s = holder.find("seed");
    return s != holder.end() && s->is_object() ? &*s : nullptr;
  };
  const nlohmann::json* found = nullptr;
  if (const auto rs = record.find("stages"); rs != record.end() && rs->is_array() && !rs->empty()) {
    for (std::size_t i = std::min(active, rs->size() - 1); i > 0 && found == nullptr; --i) {
      if (const nlohmann::json* s = lines_of((*rs)[i]); s != nullptr && s->contains(k)) found = &(*s)[k];
    }
  }
  if (found == nullptr) {
    if (const nlohmann::json* s = lines_of(record); s != nullptr && s->contains(k)) found = &(*s)[k];
  }
  std::vector<std::string> out;
  if (found != nullptr && found->is_array()) {
    for (const auto& x : *found) {
      if (x.is_string() && !x.get<std::string>().empty()) out.push_back(x.get<std::string>());
    }
  }
  return out;
}

namespace {
// The entry of a record's table that is of the kind asked for, null where there is none: never a throw.
template <typename T>
const T* entry(const nlohmann::json* table, const char* key) noexcept {
  const auto* of = table == nullptr ? nullptr : table->get_ptr<const nlohmann::json::object_t*>();
  if (of == nullptr) return nullptr;
  const auto it = of->find(key);
  if (it == of->end()) return nullptr;
  if constexpr (std::is_same_v<T, nlohmann::json>) return &it->second;
  else return it->second.template get_ptr<const T*>();
}
// A yes or no of `[awareness]`; `unset` where the record has none.
bool awareness_flag(const nlohmann::json& record, const char* key, bool unset) noexcept {
  const bool* is = entry<bool>(entry<nlohmann::json>(&record, "awareness"), key);
  return is == nullptr ? unset : *is;
}
}  // namespace

bool Persona::sees() const noexcept { return awareness_flag(record, "sight", true); }

bool Persona::shut_in(std::size_t stage) const noexcept {
  return presence && !presence->witnesses && presence->at(*this, stage);
}

bool Persona::tells_dead() const noexcept { return awareness_flag(record, "tells_dead", false); }

std::string visit_words(const VisitMoment& m, std::string_view land) {
  std::string out = m.words;
  if (const auto at = out.find("{}"); at != std::string::npos) out.replace(at, 2, land);
  return out;
}

bool Visits::at(const Persona& p, std::size_t stage) const noexcept {
  return stage < p.stages.size() && std::find(stages.begin(), stages.end(), p.stages[stage].id) != stages.end();
}

bool Presence::at(const Persona& p, std::size_t stage) const noexcept {
  return stage < p.stages.size() && std::find(stages.begin(), stages.end(), p.stages[stage].id) != stages.end();
}

Conscious Persona::state_at(std::size_t active) const noexcept {
  if (stages.empty()) return Conscious::Unknown;
  for (std::size_t i = std::min(active, stages.size() - 1) + 1; i-- > 0;) {
    if (stages[i].state) return *stages[i].state;
  }
  return Conscious::Unknown;
}

Approach Persona::approach_at(std::size_t active) const noexcept {
  if (stages.empty()) return Approach::Unknown;
  for (std::size_t i = std::min(active, stages.size() - 1) + 1; i-- > 0;) {
    if (stages[i].approach) return *stages[i].approach;
  }
  return Approach::Unknown;  // unset reads unknown (§3.1)
}

ChatMode Persona::chat_at(std::size_t active) const noexcept {
  if (stages.empty()) return ChatMode::Mute;
  return stages[std::min(active, stages.size() - 1)].chat;
}

const std::string& Persona::name_at(std::size_t active) const noexcept {
  if (stages.empty()) return display_name_fallback;
  const std::string& name = stages[std::min(active, stages.size() - 1)].name;
  return name.empty() ? display_name_fallback : name;
}

bool Persona::away_at(std::size_t active, std::string_view region, std::span<const std::string> beside) const noexcept {
  if (region.empty() || stages.empty()) return false;
  const std::string& at = stages[std::min(active, stages.size() - 1)].at;
  return !at.empty() && at != "here" && at != region && std::find(beside.begin(), beside.end(), at) == beside.end();
}

bool Persona::may_stand_in(std::string_view region, std::span<const std::size_t> unread,
                           std::span<const std::string> beside) const noexcept {
  return std::any_of(unread.begin(), unread.end(), [&](std::size_t i) {
    if (i >= stages.size() || away_at(i, region, beside) || chat_at(i) != ChatMode::Allowed) return false;
    const Conscious s = state_at(i);
    return s != Conscious::Asleep && s != Conscious::Senseless;
  });
}

std::vector<std::string> Persona::forbid_at(std::size_t active) const {
  std::vector<std::string> out;
  const auto rs = record.find("stages");
  if (rs == record.end() || !rs->is_array() || rs->empty()) return out;
  const nlohmann::json& stage = (*rs)[std::min(active, rs->size() - 1)];
  if (const auto f = stage.find("forbid"); f != stage.end() && f->is_array()) {
    for (const auto& v : *f) {
      if (v.is_string()) out.push_back(v.get<std::string>());
    }
  }
  return out;
}

const Persona* ContentPack::persona(std::string_view id) const noexcept {
  for (const Persona& p : personas) {
    if (p.id == id) return &p;
  }
  return nullptr;
}

const PersonaRow* ContentPack::row(std::string_view id) const noexcept {
  for (const PersonaRow& r : rows) {
    if (r.id == id) return &r;
  }
  return nullptr;
}

proto::Expected<ContentPack, std::vector<ContentError>> load_content(std::span<const ContentFile> files) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  // The overrides replace the shipped files of the same path whole (DESIGN §11.4).
  std::map<std::string, const ContentFile*> by_path;
  for (const ContentFile& f : files) {
    const auto it = by_path.find(f.path);
    if (it == by_path.end()) {
      by_path.emplace(f.path, &f);
    } else if (f.origin == ContentOrigin::Override || it->second->origin == f.origin) {
      if (it->second->origin == f.origin) errors.add(f.path, 0, "is given twice");
      it->second = &f;
    }
  }
  ContentPack pack;
  std::uint64_t h = 0xcbf29ce484222325ull;
  const auto hash_file = [&](const ContentFile& f) {
    h = fnv1a(f.path, h);
    h = fnv1a(std::string_view("\0", 1), h);
    h = fnv1a(f.text, h);
    h = fnv1a(std::string_view("\0", 1), h);
  };
  const auto index = by_path.find(std::string(kPersonaIndexPath));
  if (index == by_path.end()) {
    errors.add(std::string(kPersonaIndexPath), 0, "is missing");
    errors.finish();
    return proto::Unexpected{std::move(problems)};
  }
  hash_file(*index->second);
  pack.rows = read_index(*index->second, errors);
  const auto characters = by_path.find(std::string(kCharacterIndexPath));
  if (characters != by_path.end()) {
    hash_file(*characters->second);
    read_character_index(*characters->second, pack.rows, errors);
  }
  if (const auto disable = by_path.find(std::string(kDisablePath)); disable != by_path.end()) {
    hash_file(*disable->second);
    std::set<std::string> card_files;
    for (const auto& [path, f] : by_path) {
      if (path.rfind("archetypes/", 0) == 0) card_files.insert(path);
    }
    read_disable(*disable->second, pack, card_files, errors);
  }
  for (const PersonaRow& row : pack.rows) {
    if (!row.enabled) continue;
    const auto f = by_path.find(row.file);
    if (f == by_path.end()) {
      errors.add(row.character ? characters->second->path : index->second->path, row.line,
                 std::string(row.character ? "character" : "persona") + ".file: " + shown(row.file) + " is missing");
      continue;
    }
    hash_file(*f->second);
    auto p = row.character ? read_character(*f->second, row, errors) : read_persona(*f->second, row, errors);
    if (p && p->character && !p->character->base.empty()) {
      const auto card = by_path.find("archetypes/" + p->character->base + ".toml");
      if (card != by_path.end()) join_base(*p, *card->second);  // one that is no card fails with the cards (who.cpp)
    }
    if (!p) continue;
    for (const NpcParamRow& r : row.npc_params) {
      const auto at = [&](const std::string& stage) {
        std::size_t i = 0;
        while (i < p->stages.size() && p->stages[i].id != stage) ++i;
        if (i == p->stages.size()) {
          errors.add(index->second->path, row.line,
                     "persona.npc_params: row " + std::to_string(r.param) + " names no stage of its persona: " + shown(stage));
        }
        return i;
      };
      if (!r.reveal_stage.empty()) at(r.reveal_stage);
      const std::size_t from = r.from_stage.empty() ? 0 : at(r.from_stage);
      const std::size_t until = r.until_stage.empty() ? p->stages.size() : at(r.until_stage);
      if (from >= until && from < p->stages.size()) {
        errors.add(index->second->path, row.line,
                   "persona.npc_params: row " + std::to_string(r.param) + " is the persona's at no stage");
      }
    }
    pack.personas.push_back(std::move(*p));
  }
  // The player's own characters (profile.hpp; S15.1.c): the overrides' files of that name, each a row and a record of
  // its own. An error refuses that file alone.
  {
    const auto stock = by_path.find(std::string(kOwnDefaultsPath));
    std::optional<OwnDefaults> defaults;
    if (stock != by_path.end()) defaults = read_own_defaults(*stock->second, errors);
    const auto stages = by_path.find(std::string(kWorldStagesPath));
    const std::vector<OwnTurn> turns = stages == by_path.end() ? std::vector<OwnTurn>() : own_turns(*stages->second);
    std::size_t kept = 0;
    for (const auto& [path, f] : by_path) {
      const auto target = layer_target(path);
      if (!target || target->of != LayerOf::Own) continue;
      if (f->origin != ContentOrigin::Override) {
        errors.add(path, 0, "is a character of the player's own: only the overrides folder holds one");
        continue;
      }
      hash_file(*f);
      auto layer = read_layer(*f, pack.layer_findings);
      if (!layer) continue;
      std::optional<OwnCharacter> made;
      if (defaults && kept < kOwnFilesMax) made = own_character(*layer, *defaults, *f, turns);
      if (const auto later = layer->fields.find("later"); made && later != layer->fields.end()) {
        for (std::size_t i = 0; i < later->size(); ++i) {
          const std::string turn = (*later)[i]["choice"].get<std::string>();
          if (std::any_of(turns.begin(), turns.end(), [&](const OwnTurn& o) { return o.id == turn; })) continue;
          pack.layer_findings.push_back(
              LayerFinding{path, "later", static_cast<int>(i), false, LayerProblem::NotAChoice, 0, 0});
        }
      }
      if (!made) {
        const bool many = kept >= kOwnFilesMax;
        pack.layer_findings.push_back(
            LayerFinding{path, "", -1, true, many ? LayerProblem::TooManyItems : LayerProblem::ContentDown,
                         many ? static_cast<std::uint32_t>(kOwnFilesMax) : 0, 0});
        continue;
      }
      ++kept;
      pack.rows.push_back(std::move(made->row));
      pack.personas.push_back(std::move(made->persona));
      pack.layers.push_back(std::move(*layer));
    }
  }
  // A stage the persona's knowledge file names shows something of its own (stages_named), and so does one a
  // membership of its own [belongs] names (WHY§1091): what either opens waits for the stage's flags.
  for (Persona& p : pack.personas) {
    std::set<std::string> named;
    for (const std::vector<Belonging>* list : {&p.belongs.also, &p.belongs.ties}) {
      for (const Belonging& m : *list) {
        for (const std::string& c : m.when.source) stages_named(std::string_view(c), named);
      }
    }
    const auto f = by_path.find("knowledge/npcs/" + p.id + ".toml");
    const bool readable = f != by_path.end() && f->second->text.size() <= kContentFileMaxBytes &&
                          !proto::unsafe_for_toml(f->second->text, proto::TomlText::Player);
    if (readable) {
      const toml::parse_result parsed = toml::parse(f->second->text);
      if (parsed) stages_named(parsed.table(), named);
    }
    for (std::size_t i = 1; i < p.stages.size(); ++i) {
      if (named.contains(p.stages[i].id)) p.stages[i].shows = true;
    }
  }
  // The player's layers (profile.hpp): read and held to their schema here, merged by the core once the speech parts
  // are loaded. A layer's errors refuse that layer alone; only the overrides hold one.
  for (const auto& [path, f] : by_path) {
    if (path.rfind(kLayerFolder, 0) != 0 && path != kTarnishedPath) continue;
    if (f->origin != ContentOrigin::Override) {
      errors.add(path, 0, "is a player's layer: only the overrides folder holds one");
      continue;
    }
    hash_file(*f);
    if (auto layer = read_layer(*f, pack.layer_findings)) pack.layers.push_back(std::move(*layer));
  }
  for (const auto& [path, f] : by_path) {
    if (path.rfind(kLayerFolder, 0) == 0 || path == kTarnishedPath) continue;
    if (path != kPersonaIndexPath && path.rfind("personas/", 0) != 0 && path != kDisablePath &&
        path != kCharacterIndexPath && path.rfind(kCharacterFolder, 0) != 0) {
      // The knowledge files (units.hpp) change what a prompt holds, as a persona file does: in the hash, by path.
      if (path.rfind("knowledge/", 0) == 0) hash_file(*f);
      pack.others.push_back(ContentFile{path, f->text, f->origin});
    }
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  pack.hash = h;
  return pack;
}

std::vector<PersonaRow> shipped_index(std::span<const ContentFile> files) {
  const auto shipped = [&](std::string_view path) {
    const auto at = std::find_if(files.begin(), files.end(), [&](const ContentFile& f) {
      return f.origin == ContentOrigin::Shipped && f.path == path;
    });
    return at == files.end() ? nullptr : &*at;
  };
  std::vector<ContentError> problems;
  Errors errors(problems);
  std::vector<PersonaRow> rows;
  if (const ContentFile* f = shipped(kPersonaIndexPath)) rows = read_index(*f, errors);
  if (const ContentFile* f = shipped(kCharacterIndexPath)) read_character_index(*f, rows, errors);
  return errors.count() == 0 ? rows : std::vector<PersonaRow>{};
}

}  // namespace en::core
