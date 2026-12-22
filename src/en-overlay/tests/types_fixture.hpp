// SPDX-License-Identifier: MIT
#pragma once
// Characters › NPC types' invented facts for the fixture states (PAGES §5; tests/pages/<state>/topics.json): the kinds
// with an invented type or name each. No game text: every name is ours, written for the tests.
#include <string>
#include <string_view>
#include <vector>

#include "en/overlay/types_page.hpp"

namespace en::overlay::test {

inline TypeRow type_row(std::string slot, std::string name, std::string kind, bool named) {
  TypeRow r;
  r.slot = slot;
  r.key = slot;
  if (const auto colon = r.key.find(':'); colon != std::string::npos) r.key[colon] = '.';
  r.name = std::move(name);
  r.kind = std::move(kind);
  for (const char* id : {"dialogue", "greet_player", "npc_to_npc", "autonomy", "news", "stage_talk", "combat", "boss_fight",
                         "status_reactions", "self_awareness", "status_awareness", "tts", "actions", "gestures"}) {
    const std::string_view v = id;
    const bool later = v == "tts" || v == "actions" || v == "gestures";
    r.may.push_back(TypeValue{id, std::nullopt, !later && (v != "autonomy" || named), ""});
    r.may.back().shown = named || (v != "news" && v != "stage_talk");
  }
  for (const char* id : {"engaged", "struck_hard", "low_hp", "ally_fell", "greet_player", "answer"}) {
    r.reactions.push_back(TypeValue{id, std::nullopt, true, ""});
  }
  return r;
}

// Before the content loads, none (starting); otherwise the same rows, and in the world two of the player's own choices:
// the wardens' greetings off for the whole kind, and the ferryman's calls in a fight off for him alone.
inline const TypeFacts* types_fixture(std::string_view state) {
  static const TypeFacts title = [] {
    TypeFacts f;
    TypeRow named = type_row("kind:named", "Named, every NPC", "Named", true);
    named.every = named.voiced = true;
    TypeRow ferryman = type_row("persona:ferryman", "Old Bram", "Named", true);
    ferryman.profile = ferryman.voiced = true;
    TypeRow weaver = type_row("persona:weaver", "Ysolde", "Named", true);
    weaver.profile = weaver.voiced = true;
    TypeRow humanoid = type_row("kind:humanoid", "Humanoid, every type", "Humanoid", false);
    humanoid.every = humanoid.voiced = true;
    TypeRow warden = type_row("card:river_warden", "River warden", "Humanoid", false);
    warden.tags = "Human, River wardens";
    warden.voiced = true;
    TypeRow summon = type_row("kind:summon", "Summon, every type", "Summon", false);
    summon.every = true;
    summon.may[0].inherited.reset();
    TypeRow spirit = type_row("summon:spirit", "Summoned spirit", "Summon", false);
    spirit.may[0].inherited = false;
    TypeRow unknown;
    unknown.key = unknown.slot = "unknown";
    unknown.name = unknown.kind = "Unknown";
    unknown.locked = true;
    f.rows = {named, ferryman, weaver, humanoid, warden, summon, spirit, unknown};
    return f;
  }();
  static const TypeFacts world = [] {
    TypeFacts f = title;
    f.rows[1].may[6].own = false;       // the ferryman's calls in a fight
    f.rows[1].reactions[0].own = false;  // and his word as one begins
    f.rows[3].may[1].own = false;       // greetings, for every humanoid type
    f.rows[4].may[1] = TypeValue{"greet_player", std::nullopt, false, "Humanoid, every type"};
    return f;
  }();
  if (state == "starting") return nullptr;
  return state == "world" || state == "multiplayer" ? &world : &title;
}

// Every topic of the page the fixtures hold, for a state's facts: the list, then each row's members.
inline std::vector<std::string> types_topics(const TypeFacts* f) {
  std::vector<std::string> out = {std::string(kTypesList)};
  if (f == nullptr) return out;
  for (const TypeRow& r : f->rows) {
    out.push_back(std::string(kTypesFamily) + "/" + r.key);
    if (!r.locked) out.push_back(std::string(kMomentsFamily) + "/" + r.key);
    out.push_back(std::string(kNotesFamily) + "/" + r.key);
  }
  return out;
}

}  // namespace en::overlay::test
