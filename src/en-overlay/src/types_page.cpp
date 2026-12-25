// SPDX-License-Identifier: MIT
#include "en/overlay/types_page.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <utility>

#include "en/overlay/space.hpp"

namespace en::overlay {
namespace {

using json = nlohmann::json;

// The allowances in the page's words (drafts for the owner's review), in the order a row shows them: speech, unasked,
// a fight, awareness; then what a later version brings, locked (O41; PAGES §4.6.6's Acts).
struct Field {
  std::string_view id;
  std::string_view label;
  std::string_view help;
  std::string_view later = {};  // why it is locked in this version, as the words after GraceUI's "Locked: "
};
constexpr std::array<Field, 14> kFields = {{
    {"dialogue", "Speaks at all", "Off, they say nothing: no replies, no calls in a fight, no remarks."},
    {"greet_player", "Greets you", "They may greet you as you come near, never while they are hostile."},
    {"npc_to_npc", "Talks with others", "They may greet others and answer a line they heard."},
    {"autonomy", "Speaks their own thoughts", "They may say what is on their mind, with nobody asking."},
    {"news", "Brings up news", "They may raise what they have heard has happened."},
    {"stage_talk", "Has business with you", "They may bring up business of their own with you."},
    {"combat", "Speaks in a fight", "They may call out in a fight."},
    {"boss_fight", "Speaks in a great foe's fight", "They may call out while a great foe is fought."},
    {"status_reactions", "Speaks of statuses", "They may speak of poison, frost and the rest. Waits on a game check."},
    {"self_awareness", "Knows how they are", "They know when they are wounded or in a fight."},
    {"status_awareness", "Knows of statuses", "They know of the statuses they and others suffer. Waits on a game check."},
    {"tts", "Spoken voice", "", "for a later version: this one has no spoken voices."},
    {"actions", "Acts", "", "for a later version: in this one, they only speak."},
    {"gestures", "Gestures", "", "for a later version: in this one, they only speak."},
}};

// A kind with several types, by its rows' word: the list's heading over them, and one of them as a choice names it.
struct KindWords {
  std::string_view kind, heading, one;
};
constexpr std::array<KindWords, 5> kKinds = {{
    {"Named", "Named characters", "named character"},
    {"Merchant", "Merchants", "merchant"},
    {"Humanoid", "Humanoids", "humanoid"},
    {"Creature", "Creatures", "creature"},
    {"Summon", "Summons", "summon"},
}};

const KindWords* kind_of(std::string_view kind) noexcept {
  const auto it = std::find_if(kKinds.begin(), kKinds.end(), [&](const KindWords& k) { return k.kind == kind; });
  return it == kKinds.end() ? nullptr : &*it;
}

// A moment's field in its document, "reactions.low_hp": greet_player, stage_talk and news name an allowance too.
constexpr std::string_view kMoment = "reactions.";

const Field* field_of(std::string_view id) noexcept {
  const auto it = std::find_if(kFields.begin(), kFields.end(), [&](const Field& f) { return f.id == id; });
  return it == kFields.end() ? nullptr : &*it;
}

// Each reaction's label, from its own switch's row on Behaviour › Reactions: one wording for one moment.
const std::map<std::string, std::string, std::less<>>& reaction_labels() {
  static const auto* labels = [] {
    auto* m = new std::map<std::string, std::string, std::less<>>();
    const json described = json::parse(settings_description());
    for (const json& s : described.at("settings")) {
      const std::string key = s.at("key").get<std::string>();
      if (key.rfind("reactions.", 0) != 0 || !key.ends_with(".on")) continue;
      (*m)[key.substr(10, key.size() - 13)] = s.at("label").get<std::string>();
    }
    return m;
  }();
  return *labels;
}

const TypeRow* row_of(const TypeFacts* facts, std::string_view key) noexcept {
  if (facts == nullptr) return nullptr;
  const auto it = std::find_if(facts->rows.begin(), facts->rows.end(), [&](const TypeRow& r) { return r.key == key; });
  return it == facts->rows.end() ? nullptr : &*it;
}

// The revision of a row's own set: a hash of it, so a save knows whether the row changed since its editor opened, and
// another row's change is no conflict.
std::uint32_t rev_of(const TypeRow& r) noexcept {
  std::uint32_t h = 2166136261u;
  const auto put = [&](unsigned char c) { h = (h ^ c) * 16777619u; };
  for (const auto* values : {&r.may, &r.reactions}) {
    for (const TypeValue& v : *values) {
      for (const char c : v.id) put(static_cast<unsigned char>(c));
      put(static_cast<unsigned char>(v.own ? (*v.own ? 2 : 1) : 0));
    }
  }
  return h == 0 ? 1u : h;
}

std::size_t own_count(const TypeRow& r) noexcept {
  std::size_t n = 0;
  for (const auto* values : {&r.may, &r.reactions}) {
    n += static_cast<std::size_t>(std::count_if(values->begin(), values->end(),
                                                [](const TypeValue& v) { return v.shown && v.own.has_value(); }));
  }
  return n;
}

// Whether they speak at all, by what is set or inherited; nullopt when it differs by type.
std::optional<bool> speaks(const TypeRow& r) noexcept {
  for (const TypeValue& v : r.may) {
    if (v.id == "dialogue") return v.own ? v.own : v.inherited;
  }
  return false;
}

std::string_view speaks_words(const TypeRow& r) noexcept {
  if (r.locked) return "Never";
  const std::optional<bool> on = speaks(r);
  if (!on) return "Differs by type";
  if (!*on) return "Silent";
  return r.voiced ? "Speaks" : "No lines yet";
}

json on_off(std::optional<bool> v) { return v ? json(*v ? "on" : "off") : json(nullptr); }

}  // namespace

json types_list_body(const TypeFacts* facts) {
  json rows = json::array();
  json others = json::array();  // the kinds that are their one type, together at the end
  if (facts != nullptr) {
    const KindWords* kind = nullptr;  // the heading of the kind whose rows come now
    for (const TypeRow& r : facts->rows) {
      if (r.every) kind = kind_of(r.kind);
      const bool under = kind != nullptr && kind->kind == r.kind;
      const std::size_t own = own_count(r);
      // Read under the name, with no heading beside it (Grace's GR73).
      (under ? rows : others)
          .push_back(json{{"id", r.key},
                          {"name", r.every ? std::string("All of them") : r.name},
                          {"speaks", speaks_words(r)},
                          {"yours", own == 0 ? std::string() : std::to_string(own) + " set by you"},
                          {"kind", under ? kind->heading : std::string_view("Others")}});
    }
  }
  for (json& row : others) rows.push_back(std::move(row));
  return json{{"columns", json::array({json{{"id", "name"}, {"label", "Type"}},
                                       json{{"id", "speaks"}, {"label", "Speech"}},
                                       json{{"id", "yours"}, {"label", "Your changes"}},
                                       json{{"id", "kind"}, {"label", "Kind"}, {"drawer", true}}})},
              {"rows", std::move(rows)}};
}

namespace {

// Whom a choice here holds for, and what gives them lines.
std::string about_words(const TypeRow& r) {
  if (r.locked) return "EldenNet cannot tell who this is, so they never speak, and there is nothing to set.";
  if (r.every) {
    const KindWords* k = kind_of(r.kind);
    std::string out = "What you set here holds for every " +
                      (k != nullptr ? std::string(k->one) : std::string("one of them")) +
                      " you have not set by itself.";
    if (!r.voiced) out += " Nothing gives them a voice in this version.";
    return out;
  }
  if (r.profile) return "What you set here holds for this character alone. Their profile is on Named NPCs.";
  if (r.voiced) return "What you set here holds for this type alone. They say short lines, prepared or written ahead.";
  return "What you set here holds for this type alone. Nothing gives them a voice in this version.";
}

}  // namespace

json types_member_body(const TypeFacts* facts, std::string_view key, bool moments,
                       const std::vector<std::string>& off_for_all) {
  const TypeRow* r = row_of(facts, key);
  if (r == nullptr || (moments && r->locked)) return json::object();
  if (r->locked) return json{{"sentence", about_words(*r)}, {"target", r->key}, {"rev", 1}, {"fields", json::array()}};
  const json choices = json::array({json{{"value", "on"}, {"label", "On"}}, json{{"value", "off"}, {"label", "Off"}}});
  const std::optional<bool> says = speaks(*r);
  const bool silent = says && !*says;
  json fields = json::array();
  for (const TypeValue& v : moments ? r->reactions : r->may) {
    if (!v.shown) continue;
    std::string label, help, locked;
    if (moments) {
      const auto it = reaction_labels().find(v.id);
      if (it == reaction_labels().end()) continue;
      label = it->second;
      if (std::find(off_for_all.begin(), off_for_all.end(), v.id) != off_for_all.end()) {
        help = "Off for everyone on Behaviour › Reactions, whatever is set here.";
      }
    } else {
      const Field* f = field_of(v.id);
      if (f == nullptr) continue;
      label = std::string(f->label);
      help = std::string(f->help);
      locked = std::string(f->later);
    }
    json one{{"id", (moments ? std::string(kMoment) : std::string()) + v.id},
             {"label", std::move(label)},
             {"kind", "choice"},
             {"value", on_off(v.own)},
             {"choices", choices},
             {"reference", !v.inherited ? "Differs by type" : *v.inherited ? "On" : "Off"},
             {"reference_label", v.from.empty() ? std::string("As shipped") : "From " + v.from},
             {"nullable", true}};
    if (!help.empty()) one["help"] = std::move(help);
    // With speech off, nothing else has any effect: said, and held as it is.
    if (locked.empty() && silent && (moments || v.id != "dialogue")) locked = "no effect while they do not speak at all.";
    if (!locked.empty()) one["locked"] = std::move(locked);
    fields.push_back(std::move(one));
  }
  const std::size_t own = own_count(*r);
  json state{{"word", own == 0 ? "As shipped" : "Yours"}, {"tone", own == 0 ? "mute" : "ok"}};
  state["line"] = own == 0 ? "Nothing of yours is set here."
                           : std::to_string(own) + (own == 1 ? " choice of yours." : " choices of yours.");
  json body{{"target", r->key}, {"rev", rev_of(*r)}, {"state", std::move(state)}, {"fields", std::move(fields)}};
  if (!moments) body["sentence"] = about_words(*r);
  return body;
}

json types_no_notes_body(const TypeFacts* facts, std::string_view key) {
  const TypeRow* r = row_of(facts, key);
  if (r == nullptr) return json::object();
  // Draft words, for the owner's review.
  const std::string_view why = r->locked    ? "EldenNet cannot tell who this is, so there is nothing to write."
                               : r->profile ? "Their notes are on Named NPCs."
                               : r->every   ? "Notes are written for one type at a time: choose one of the types below."
                                            : "Nothing gives them lines in this version, so notes would change nothing.";
  return json{{"target", r->key},
              {"rev", 1},
              {"state", json{{"word", "No notes here"}, {"tone", "mute"}, {"line", why}}},
              {"fields", json::array()}};
}

bool types_owns_topic(std::string_view topic) noexcept {
  const auto member = [&](std::string_view family) {
    return topic.size() > family.size() + 1 && topic.substr(0, family.size()) == family && topic[family.size()] == '/';
  };
  return topic == kTypesList || member(kTypesFamily) || member(kMomentsFamily) || member(kNotesFamily);
}

bool types_owns_command(std::string_view name) noexcept { return name == "allow.save" || name == "allow.reset"; }

TypesResult types_command(std::string_view name, const json& args, const TypeFacts* facts) {
  const auto refuse = [](std::string_view code, std::string_view detail) {
    TypesResult out;
    out.error = std::string(code);
    out.detail = std::string(detail);
    return out;
  };
  if (!args.is_object()) return refuse("invalid_value", "");
  const auto target = args.find("target");
  if (target == args.end() || !target->is_string()) return refuse("invalid_value", "");
  const TypeRow* row = row_of(facts, target->get<std::string>());
  if (row == nullptr) return refuse("invalid_value", "That type is not one EldenNet knows.");
  if (row->locked) return refuse("not_now", "There is nothing to set for somebody EldenNet cannot tell.");
  struct Held {
    std::optional<bool> own;
    bool open = true;  // a field of the page's, neither hidden nor a later version's
  };
  std::map<std::string, Held, std::less<>> may, moments;
  for (const TypeValue& v : row->may) {
    const Field* f = field_of(v.id);
    may[v.id] = Held{v.own, v.shown && f != nullptr && f->later.empty()};
  }
  for (const TypeValue& v : row->reactions) moments[v.id] = Held{v.own, v.shown};
  if (name == "allow.reset") {
    const auto confirm = args.find("confirm");
    if (confirm == args.end() || !confirm->is_boolean() || !confirm->get<bool>()) return refuse("confirm_required", "");
    if (own_count(*row) == 0) return refuse("not_now", "There is nothing of yours to reset.");
    for (auto& [id, held] : may) held.own.reset();
    for (auto& [id, held] : moments) held.own.reset();
  } else {
    const auto rev = args.find("rev");
    const auto doc = args.find("doc");
    if (rev == args.end() || !rev->is_number_unsigned() || doc == args.end() || !doc->is_object()) {
      return refuse("invalid_value", "");
    }
    if (rev->get<std::uint64_t>() != rev_of(*row)) return refuse("conflict", "");
    // One document's fields, each null, "on" or "off"; anything else is refused whole.
    for (const auto& [id, v] : doc->items()) {
      const bool moment = id.rfind(kMoment, 0) == 0;
      auto& held = moment ? moments : may;
      const auto it = held.find(moment ? std::string_view(id).substr(kMoment.size()) : std::string_view(id));
      if (it == held.end() || !it->second.open) return refuse("invalid_value", "");
      if (v.is_null()) {
        it->second.own.reset();
      } else if (v == "on" || v == "off") {
        it->second.own = v == "on";
      } else {
        return refuse("invalid_value", "");
      }
    }
  }
  TypesResult out;
  out.slot = row->slot;
  for (const auto& [id, held] : may) {
    if (held.own) out.set[id] = *held.own;
  }
  json by_id = json::object();
  for (const auto& [id, held] : moments) {
    if (held.own) by_id[id] = *held.own;
  }
  // Every moment the row shows set alike is one switch in the file, `reactions = false`; otherwise a table by id.
  std::optional<bool> alike;
  bool mixed = by_id.empty();
  for (const auto& [id, held] : moments) {
    if (!held.own && !held.open) continue;
    if (!held.own || (alike && *alike != *held.own)) mixed = true;
    if (held.own) alike = held.own;
  }
  if (!mixed) {
    out.set["reactions"] = *alike;
  } else if (!by_id.empty()) {
    out.set["reactions"] = std::move(by_id);
  }
  return out;
}

}  // namespace en::overlay
