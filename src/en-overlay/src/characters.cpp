// EldenNet's Characters pages and its profile editor (characters.hpp; PAGES §4.6.4; NPC §4.7; S7.2.b): the bodies its
// topics publish, projections of what a first meeting shows and of the player's own layer, and its commands checked at
// the space's one entry point.
#include "en/overlay/characters.hpp"

#include "en/overlay/encyclopedia.hpp"
#include "en/overlay/memory.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <span>
#include <system_error>
#include <utility>

namespace en::overlay {

namespace {

using nlohmann::json;

constexpr std::size_t kNotesMax = 400;  // NPC §4.7: the draft's notes, in characters
constexpr std::array<std::string_view, 4> kFields = {"instructions", "subjects", "register", "reply_words_max"};
constexpr std::array<std::string_view, 4> kCardFields = {"instructions", "subjects", "register", "bark_words_max"};

// ---- The words players read (drafts for the owner's review, British spelling).

struct RegisterWords {
  std::string_view id;
  std::string_view label;
};
// Our labels for NPC §3.3's registers, as behaviour.
constexpr std::array<RegisterWords, 5> kRegisters = {{
    {"archaic-regal", "Old and stately"},
    {"formal", "Formal and measured"},
    {"colloquial", "Everyday, old idiom"},
    {"broken", "Broken, in fragments"},
    {"chant", "Chanting, in refrains"},
}};

// A profile's phrase as a line of its own: "a ferryman" in the file, for a prompt's sentence, "A ferryman" on a page.
std::string as_line(std::string words) {
  if (!words.empty() && words[0] >= 'a' && words[0] <= 'z') words[0] = static_cast<char>(words[0] - 'a' + 'A');
  return words;
}

std::string_view register_label(std::string_view id) {
  for (const RegisterWords& r : kRegisters) {
    if (r.id == id) return r.label;
  }
  return {};
}

// How others speak of a character of the player's own.
constexpr std::array<std::pair<std::string_view, std::string_view>, 4> kPronouns = {{
    {"they", "They"}, {"she", "She"}, {"he", "He"}, {"it", "It"}}};

// Whether the player has written a file for the row, one that does not load among them.
bool written(const ProfileRow& r) { return r.layer || r.refused || r.newer; }

constexpr std::string_view kOwnRole = "A character of your own";

// awareness.news (O30): which news the character raises unasked, in words.
std::string_view news_words(std::string_view news) {
  if (news == "close") return "Speaks of news only where it touches them";
  if (news == "plain") return "Speaks of news that touches them or you";
  if (news == "eager") return "Passes on news and local talk readily";
  return {};
}

std::size_t chars_of(std::string_view s) {
  return static_cast<std::size_t>(
      std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0u) != 0x80u; }));
}

const ProfileRow* row_of(const CharacterFacts* facts, std::string_view key) {
  if (facts == nullptr) return nullptr;
  for (const auto* rows : {&facts->rows, &facts->cards}) {
    for (const ProfileRow& r : *rows) {
      if (r.key == key) return &r;
    }
  }
  return nullptr;
}

// A journey's number as a topic writes it, the family's member or the part before its first dot; its facts, or none.
const JourneyFacts* journey_of(const MemoryFacts* memory, std::string_view digits) {
  std::uint16_t n = 0;
  const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), n);
  if (error != std::errc{} || end != digits.data() + digits.size() || digits.front() == '0') return nullptr;
  return memory != nullptr && memory->loaded ? memory->journey(n) : nullptr;
}

// Whether a row's character is somebody met on a journey, to a player's eye. The list names them as a first meeting does
// (SP3), the journey as the game shows them by now. Where the two are different names, one page for both would tell that
// they are one person (SP5): then the row is nobody's here, and the one met stands on a line of their own (kMetKey).
bool is_row_of(const ProfileRow& r, const MemberFacts& m) {
  const std::size_t dot = r.key.find('.');
  if (r.card || dot == std::string::npos) return false;  // a kind, or the Tarnished: nobody to meet
  return m.met != 0 && std::string_view(r.key).substr(dot + 1) == m.persona &&
         (says_name(m.name, r.name) || says_name(r.name, m.name));
}

// Whom a row's character was met as on a journey, or nobody.
const MemberFacts* met_as(const ProfileRow& r, const JourneyFacts& journey) {
  const auto m = std::find_if(journey.members.begin(), journey.members.end(),
                              [&](const MemberFacts& each) { return is_row_of(r, each); });
  return m == journey.members.end() ? nullptr : &*m;
}

// Whether somebody met on a journey stands on a row of the list.
bool on_a_row(const CharacterFacts* facts, const MemberFacts& m) {
  return facts != nullptr && std::any_of(facts->rows.begin(), facts->rows.end(),
                                         [&](const ProfileRow& r) { return is_row_of(r, m); });
}

std::string_view member_key(std::string_view topic, std::string_view family) {
  if (topic.size() <= family.size() + 1 || topic.substr(0, family.size()) != family || topic[family.size()] != '/') {
    return {};
  }
  return topic.substr(family.size() + 1);
}

json state_of(const ProfileRow& r) {
  // A persona's notes stand in its next prompt; a kind's in the lines a model prepares for it from now on.
  const std::string used = r.card        ? "Your notes shape the lines a model prepares for them from now on."
                           : r.own       ? "They talk with you by these words from their next line."
                           : r.tarnished ? "Everyone you talk with sees you so from their next line."
                                         : "Your notes are used from their next line.";
  if (r.newer) {
    return {{"word", "Newer file"},
            {"tone", "rot"},
            {"line", "Your file was written by a newer EldenNet, so it is shown here read-only."}};
  }
  if (r.refused) {
    return {{"word", "Not loaded"},
            {"tone", "rot"},
            {"line", r.own         ? "Your file holds a problem, so they have no profile for now. Check shows what to fix."
                     : r.tarnished ? "Your file holds a problem, so nobody reads it for now. Check shows what to fix."
                           : "Your file holds a problem, so EldenNet uses its own profile alone. Check shows what to "
                             "fix."}};
  }
  if (!r.layer && r.own) {
    return {{"word", "Not written yet"},
            {"tone", "glint"},
            {"line", "EldenNet has no profile for them. Write who they are and save, and you can talk with them."}};
  }
  if (!r.layer && r.tarnished) {
    return {{"word", "Not written yet"},
            {"tone", "glint"},
            {"line", "People know you by what you say and do. Write how you look to a stranger, and they see that too."}};
  }
  if (!r.layer) {
    return {{"word", "Not written yet"},
            {"tone", "glint"},
            {"line", "Your notes go in a file of your own; EldenNet's own profile is never changed."}};
  }
  if (r.updated) {
    return {{"word", "Updated since you wrote this"},
            {"tone", "ember"},
            {"line", "EldenNet's own profile changed in an update: compare yours with the shipped text beside it."}};
  }
  if (r.again) {
    return {{"word", "Met elsewhere"},
            {"tone", "ember"},
            {"line", "You have met them in another place since you saved: save again, and they keep this profile there."}};
  }
  if (r.warnings > 0) {
    return {{"word", "Saved, with warnings"},
            {"tone", "ember"},
            {"line", used + " Check shows the warnings."}};
  }
  return {{"word", "Saved"}, {"tone", "moss"}, {"line", used}};
}

// A field's value as the layer sets it, or null: left to the shipped profile.
json value_of(const ProfileRow& r, std::string_view id) {
  const auto it = r.fields.find(std::string(id));
  return it == r.fields.end() ? json(nullptr) : *it;
}

}  // namespace

// GraceUI's own words for a refusal (its protocol's table of codes), the only ones it takes: an answer with another is
// refused, and ten seconds later the player reads "Something went wrong" in place of the reason. So a word of ours alone,
// as "not_found", goes out as "not_now", and its reason says the rest.
std::string_view error_word(std::string_view error) noexcept {
  static constexpr auto k = std::to_array<std::string_view>(
      {"bad_message", "unknown_topic", "unknown_command", "unknown_key", "invalid_value", "locked", "not_now", "busy",
       "confirm_required", "unauthorised", "rate_limited", "version", "internal", "conflict"});
  return std::ranges::find(k, error) != k.end() ? error : std::string_view("not_now");
}

std::string result_frame(std::uint64_t id, std::string_view error, std::string_view detail, const json& body) {
  json r{{"v", 1}, {"t", "result"}, {"space", "eldennet"}, {"id", id}};
  if (error.empty()) {
    r["ok"] = true;
  } else {
    r["error"] = error_word(error);
    if (!detail.empty()) r["detail"] = detail;
  }
  if (body.is_object() && !body.empty()) r["body"] = body;
  return r.dump(-1, ' ', false, json::error_handler_t::replace);
}

bool Characters::owns_topic(std::string_view topic) noexcept {
  if (topic == kNamedList) return true;
  for (const std::string_view f : {kNamedFamily, kProfilesFamily, kNamedJourneyFamily, kMetFamily}) {
    if (!member_key(topic, f).empty()) return true;
  }
  return false;
}

bool Characters::owns_command(std::string_view name) noexcept {
  return name == "profile.check" || name == "profile.save" || name == "profile.reset" || name == "profile.restore" ||
         name == "profile.draft";
}

json Characters::list_body(const CharacterFacts* facts, const MemoryFacts* memory) {
  return listed(facts, memory != nullptr && memory->loaded ? memory->journey(memory->current) : nullptr);
}

json Characters::journey_body(const CharacterFacts* facts, const MemoryFacts* memory, std::string_view member) {
  const JourneyFacts* journey = journey_of(memory, member);
  return journey == nullptr ? json::object() : listed(facts, journey);  // no such journey: absence is silent
}

json Characters::met_body(const CharacterFacts* facts, const MemoryFacts* memory, std::string_view member) {
  const std::size_t dot = member.find('.');
  if (dot == std::string_view::npos) return json::object();
  const JourneyFacts* journey = journey_of(memory, member.substr(0, dot));
  if (journey == nullptr) return json::object();
  const std::string_view key = member.substr(dot + 1);
  if (key.substr(0, kMetKey.size()) == kMetKey) {  // a line of their own, only where the list gives them one
    for (const MemberFacts& m : journey->members) {
      if (m.persona != key.substr(kMetKey.size()) || on_a_row(facts, m)) continue;
      return how_they_are(*memory, *journey, m);
    }
    return json::object();
  }
  const ProfileRow* r = row_of(facts, key);
  const MemberFacts* m = r != nullptr ? met_as(*r, *journey) : nullptr;
  return m == nullptr ? json::object() : how_they_are(*memory, *journey, *m);
}

json Characters::listed(const CharacterFacts* facts, const JourneyFacts* journey) {
  // In the order they stand in the list. Somebody met is in the second whoever wrote their profile, and one of the
  // player's own whom they have not met on the journey is in the third.
  static constexpr std::array<std::string_view, 4> kGroups = {"You", "People you have met", "Your own characters",
                                                              "Others who can talk"};
  std::array<json, kGroups.size()> groups;
  groups.fill(json::array());
  bool tagged = false;
  const auto met = [&](const ProfileRow& r) {
    if (r.own && !written(r)) return true;  // listed because they were met
    return journey != nullptr && met_as(r, *journey) != nullptr;
  };
  if (facts != nullptr) {
    for (const ProfileRow& r : facts->rows) {
      const std::size_t group = r.tarnished ? 0 : met(r) ? 1 : r.own ? 2 : 3;
      json row{{"id", r.key}, {"name", r.name}, {"role", r.tarnished ? "What any stranger sees of you" : as_line(r.role)}};
      if (!r.also.empty()) row["also"] = r.also;  // for the search alone: no column names it (O278)
      // One of the player's own, by what its heading does not say already.
      if (r.own && group == 1) {
        row["role"] = written(r) ? kOwnRole : std::string_view("Not written yet");
        if (written(r)) {
          row["tag"] = "Yours";
          tagged = true;
        }
      }
      // A boss the game never shows calm before its fight (D67), by its name as the rows give it (SP3).
      if (r.boss) {
        row["tag"] = "Boss";
        tagged = true;
      }
      row["group"] = kGroups[group];
      groups[group].push_back(std::move(row));
    }
  }
  // Whom no row is of: somebody met on a journey before this session with no profile written, or by another name than
  // their row's. They have a line by the name the game shows, and on their page how they are, nothing else.
  if (journey != nullptr) {
    for (const MemberFacts& m : journey->members) {
      if (m.met == 0 || on_a_row(facts, m)) continue;
      groups[1].push_back(json{{"id", std::string(kMetKey) + m.persona}, {"name", m.name}, {"group", kGroups[1]}});
    }
    std::stable_sort(groups[1].begin(), groups[1].end(), [](const json& a, const json& b) {
      return a["name"].get_ref<const std::string&>() < b["name"].get_ref<const std::string&>();
    });
  }
  json rows = json::array();
  for (json& g : groups) {
    for (json& row : g) rows.push_back(std::move(row));
  }
  // The tag shows as a chip after the name (GraceUI 0.2.130, D360; eldennet-changes §160), and stays a column in the
  // row's drawer so that a filter can name it. Neither is there with no boss row: absence is silent. A GraceUI older
  // than 0.2.130 leaves the chip out without a word, and still shows the drawer's column.
  json name{{"id", "name"}, {"label", "Name"}};
  if (tagged) name["tag"] = "tag";
  json columns = json::array({std::move(name), json{{"id", "role"}, {"label", "What they do"}}});
  if (tagged) columns.push_back(json{{"id", "tag"}, {"label", "Tag"}, {"drawer", true}});
  return json{{"columns", std::move(columns)}, {"rows", std::move(rows)}};
}

json Characters::general_body(const CharacterFacts* facts, std::string_view key) {
  const ProfileRow* r = row_of(facts, key);
  if (r == nullptr) return json::object();
  // What a first meeting shows (SP1), and our labels; a field the profile lacks is left out (absence is silent).
  json items = json::array();
  const auto item = [&](std::string_view label, const std::string& value) {
    if (!value.empty()) items.push_back(json{{"label", label}, {"value", value}});
  };
  if (r->tarnished) {
    const auto words = [&](std::string_view id) {
      const json v = value_of(*r, id);
      return v.is_string() ? v.get<std::string>() : std::string();
    };
    item("Who you appear to be", words("summary"));
    item("How you look", words("appearance"));
    return json{{"items", std::move(items)}};
  }
  // Somebody met whom nobody has written has no profile to show, and no tab for one (shown_with): the page opens on
  // Your notes, where the player writes who they are.
  if (r->own && written(*r)) item("Profile", std::string(kOwnRole));
  item("Title", r->title);  // O196: shown apart from the name, as the prompt keeps it
  item("What they are", as_line(r->what_they_are));  // O193: as a stranger sees it; whom they serve is private, never here
  item("What anyone sees of them", r->summary);
  item("What they do", as_line(r->role));
  std::string subjects;
  for (const std::string& s : r->subjects) subjects += (subjects.empty() ? "" : "; ") + s;
  item("What they like to talk about", subjects);
  item("How they speak", std::string(register_label(r->register_id)));
  item("News", std::string(news_words(r->news)));
  return json{{"items", std::move(items)}};
}

json Characters::notes_body(const CharacterFacts* facts, std::string_view key) {
  const ProfileRow* r = row_of(facts, key);
  return r != nullptr && r->card ? document_body(facts, key) : json::object();
}

namespace {

json register_choices() {
  json choices = json::array();
  for (const RegisterWords& w : kRegisters) choices.push_back(json{{"value", w.id}, {"label", w.label}});
  return choices;
}

json prose_field(const ProfileRow& r, std::string_view id, std::string_view label, std::string_view help, int words,
                 int chars) {
  return json{{"id", id},       {"label", label},     {"kind", "prose"},     {"help", help}, {"value", value_of(r, id)},
              {"max_words", words}, {"max_chars", chars}, {"nullable", true}};
}

// How long their replies may be: everybody's limit, or one of their own where the player turned it on.
void add_limit(json& fields, const ProfileRow& r, std::uint32_t everybodys) {
  const json own = value_of(r, "reply_words_max");
  const std::string words = std::to_string(everybodys) + " words";
  fields.push_back(json{{"id", kOwnLimit},
                        {"label", "A limit of their own"},
                        {"kind", "switch"},
                        {"help", "Off, their longest reply is everybody's, now " + words +
                                     " (Behaviour \u203a Conversation). On, it is the number below."},
                        {"value", !own.is_null()}});
  fields.push_back(json{{"id", "reply_words_max"},
                        {"label", "Longest reply, in words"},
                        {"kind", "number"},
                        {"help", "The most words a reply of theirs may have. It counts only with the switch above on."},
                        {"value", own.is_null() ? json(everybodys) : own},
                        {"min", 10},
                        {"max", 80},
                        {"reference", words},
                        {"reference_label", "Everybody's"}});
}

// The document of the Tarnished's own bio, in kTarnishedDocFields' order. Its caps are en-core's.
json tarnished_fields(const ProfileRow& r) {
  return json::array({
      prose_field(r, "summary", "Who you appear to be",
                  "As a stranger would tell it: \"A wanderer who talks little and pays in full.\" Everyone you talk with "
                  "reads it.",
                  60, 420),
      prose_field(r, "appearance", "How you look",
                  "Your build, your face and what you wear, in the same manner: \"Tall, in a patched grey cloak.\"", 40,
                  280),
  });
}

// The document of a character of the player's own: the whole of it, in kOwnDocFields' order. Its caps are en-core's.
json own_fields(const ProfileRow& r, std::uint32_t everybodys) {
  const auto prose = [&](std::string_view id, std::string_view label, std::string_view help, int words, int chars) {
    return prose_field(r, id, label, help, words, chars);
  };
  const auto list = [&](std::string_view id, std::string_view label, std::string_view help, int items, int words,
                        int chars) {
    json f = prose(id, label, help, words, chars);
    f["kind"] = "list";
    f["max_items"] = items;
    return f;
  };
  json identity = prose("identity", "Who they are",
                        "Said to them, in one paragraph: \"You cut reeds by the lake, as your mother did.\" The one "
                        "field that must be there; only they are told it.",
                        40, 280);
  identity["nullable"] = false;
  if (identity["value"].is_null()) identity["value"] = "";
  json brief = prose("brief", "What others call them",
                     "A few plain words, as someone who does not know their name would say: the reed-cutter.", 0, 24);
  brief["kind"] = "line";
  brief.erase("max_words");
  json pronouns = json::array();
  for (const auto& [value, label] : kPronouns) pronouns.push_back(json{{"value", value}, {"label", label}});
  json fields = json::array({
      std::move(identity),
      prose("summary", "What anyone sees of them", "Their looks and bearing at a first meeting.", 60, 420),
      std::move(brief),
      json{{"id", "pronouns"},
           {"label", "How others speak of them"},
           {"kind", "choice"},
           {"help", "Left unset, others say \"they\"."},
           {"value", value_of(r, "pronouns")},
           {"choices", std::move(pronouns)},
           {"nullable", true}},
      prose("personality", "What they are like", "Their temper, what they care for and what they cannot abide.", 80,
            560),
      prose("cadence", "The rhythm of their speech",
            "How their words sound: long or short sentences, quick or slow. Leave gestures out: a bow written here is "
            "acted out in most replies.",
            60, 420),
      prose("diction", "The words they choose", "Plain or learned, a trade's own words, what they swear by.", 40, 280),
      json{{"id", "register"},
           {"label", "How they speak"},
           {"kind", "choice"},
           {"help", "The manner of their speech. Leave it unset to let the rest decide."},
           {"value", value_of(r, "register")},
           {"choices", register_choices()},
           {"nullable", true}},
      prose("instructions", "Your notes on how they speak",
            "Anything more on how they speak and carry themselves. It joins the end of their voice in every "
            "conversation.",
            35, 210),
      list("knows", "What they know",
           "One truth each, in a sentence. They hold to these in every conversation. They may tell you any of them.", 6,
           20, 140),
      list("subjects", "What they like to talk about", "Short phrases, not sentences or questions.", 8, 10, 50),
  });
  add_limit(fields, r, everybodys);
  if (r.turns.empty()) return fields;
  json later = list("later", "What they learn later",
                    "One truth each, in a sentence, and the turn of the land it waits for. They know it once they have "
                    "heard of that turn. The list holds the turns your journey has seen.",
                    4, 20, 140);
  json turns = json::array();
  for (const auto& [id, words] : r.turns) turns.push_back(json{{"value", id}, {"label", as_line(words)}});
  later["choices"] = std::move(turns);
  const auto at = std::find_if(fields.begin(), fields.end(), [](const json& f) { return f["id"] == "knows"; });
  fields.insert(at + 1, std::move(later));
  return fields;
}

}  // namespace

json Characters::document_body(const CharacterFacts* facts, std::string_view key) {
  const ProfileRow* r = row_of(facts, key);
  if (r == nullptr) return json::object();
  json fields =
      r->tarnished ? tarnished_fields(*r)
      : r->own
          ? own_fields(*r, facts->reply_words)
          : json::array({
                json{
                    {"id", "instructions"},
                    {"label", "Your notes on how they speak"},
                    {"kind", "prose"},
                    {"help",
                     r->card ? "One paragraph in your own words: how they speak and carry themselves. A model reads it "
                               "when it prepares lines for them; their shipped lines stay as they are."
                             : "One paragraph in your own words: how they speak and carry themselves. It joins the end "
                               "of their voice in every conversation."},
                    {"value", value_of(*r, "instructions")},
                    {"max_words", 35},
                    {"max_chars", 210},
                    {"nullable", true}},
                json{{"id", "subjects"},
                     {"label", "What they like to talk about"},
                     {"kind", "list"},
                     {"help",
                      r->card ? "Short phrases, not sentences or questions: what a quiet moment may turn them to. "
                                "Yours take the place of the shipped list."
                              : "Short phrases, not sentences or questions. Yours take the place of the shipped list."},
                     {"value", value_of(*r, "subjects")},
                     {"reference", r->subjects},
                     {"reference_label", "As shipped"},
                     {"max_items", 8},
                     {"max_words", 10},
                     {"max_chars", 50},
                     {"nullable", true}},
                json{{"id", "register"},
                     {"label", "How they speak"},
                     {"kind", "choice"},
                     {"help", "The manner of their speech. Left unset, they keep their own."},
                     {"value", value_of(*r, "register")},
                     {"choices", register_choices()},
                     {"reference", std::string(register_label(r->register_id))},
                     {"reference_label", "As shipped"},
                     {"nullable", true}},
            });
  if (r->card) {
    fields.push_back(json{{"id", "bark_words_max"},
                          {"label", "Longest line, in words"},
                          {"kind", "number"},
                          {"help", "The most words a prepared line of theirs may have."},
                          {"value", value_of(*r, "bark_words_max")},
                          {"min", 6},
                          {"max", 12},
                          {"reference", std::to_string(r->bark_words_max)},
                          {"reference_label", "As shipped"},
                          {"nullable", true}});
  } else if (!r->own && !r->tarnished) {
    add_limit(fields, *r, facts->reply_words);
  }
  if (r->newer) {
    for (json& f : fields) f["locked"] = "Written by a newer EldenNet: change it in its own file.";
  }
  json doc{{"target", r->key}, {"rev", r->rev}, {"state", state_of(*r)}, {"fields", std::move(fields)}};
  // No file of the player's yet, so nothing to restore or reset (GraceUI's GS8): the revision can't say so, as a file
  // written by hand may have none.
  if (!r->layer && !r->refused && !r->newer) doc["saved"] = false;
  if (facts != nullptr && !facts->draft_blocked.empty()) {
    doc["draft_blocked"] = facts->draft_blocked;
  } else if (facts != nullptr && !facts->draft_provider.empty()) {
    // The rough notes, and at a revision the notes too, whoever they are of. Short: it stands on one line, which the
    // Steam Deck's screen at the menu's largest size has little room for.
    doc["draft_help"] = "Sends what you have written here to " + facts->draft_provider + ", and nothing of the game.";
  }
  return doc;
}

std::string Characters::command(std::string_view name, std::uint64_t id, const json& args, std::uint64_t reply,
                                const CharacterFacts* facts, std::string& result_word) {
  const auto refuse = [&](std::string_view code, std::string_view detail) {
    result_word = std::string(code);
    return result_frame(id, code, detail, json::object());
  };
  if (!args.is_object()) return refuse("invalid_value", "");
  const auto target = args.find("target");
  if (target == args.end() || !target->is_string()) return refuse("invalid_value", "");
  const std::string key = target->get<std::string>();
  const ProfileRow* row = row_of(facts, key);
  if (row == nullptr) return refuse("invalid_value", "That character has no profile here.");
  const std::span<const std::string_view> may = row->own         ? std::span<const std::string_view>(kOwnDocFields)
                                                : row->tarnished ? std::span<const std::string_view>(kTarnishedDocFields)
                                                : row->card      ? std::span<const std::string_view>(kCardFields)
                                                                 : std::span<const std::string_view>(kFields);
  if (reply == 0) return refuse("internal", "");  // never: GraceUI gives every command its handle
  ProfileRequest r;
  r.reply = reply;
  r.id = id;
  r.key = key;
  if (name == "profile.check" || name == "profile.save") {
    r.kind = name == "profile.check" ? ProfileRequest::Kind::Check : ProfileRequest::Kind::Save;
    const auto rev = args.find("rev");
    const auto doc = args.find("doc");
    if (rev == args.end() || !rev->is_number_unsigned() || rev->get<std::uint64_t>() > 0xFFFFFFFFull) {
      return refuse("invalid_value", "");
    }
    if (doc == args.end() || !doc->is_object()) return refuse("invalid_value", "");
    r.rev = static_cast<std::uint32_t>(rev->get<std::uint64_t>());
    // The doc's fields: those the document shows, each null or of its kind; anything else is refused whole.
    const bool limited = std::find(may.begin(), may.end(), "reply_words_max") != may.end();
    bool everybodys = false;
    for (const auto& [k, v] : doc->items()) {
      if (limited && k == kOwnLimit) {  // off: no number is kept, whatever stands beside it
        if (!v.is_boolean()) return refuse("invalid_value", "");
        everybodys = !v.get<bool>();
        continue;
      }
      if (std::find(may.begin(), may.end(), k) == may.end()) return refuse("invalid_value", "");
      if (v.is_null()) {
        r.doc[k] = nullptr;
      } else if (k == "reply_words_max" || k == "bark_words_max") {
        if (!v.is_number()) return refuse("invalid_value", "");
        r.doc[k] = v;
      } else if (k == "later") {  // {text, choice, ...}: a truth and the turn it waits for
        if (!v.is_array()) return refuse("invalid_value", "");
        json items = json::array();
        for (const json& item : v) {
          const auto held = [&](const char* m) { return item.is_object() && item.contains(m) && item[m].is_string(); };
          if (!held("text") || !held("choice")) return refuse("invalid_value", "");
          items.push_back(json{{"text", item["text"]}, {"choice", item["choice"]}});
        }
        r.doc[k] = std::move(items);
      } else if (k != "subjects" && k != "knows") {  // words, or a choice's id
        if (!v.is_string()) return refuse("invalid_value", "");
        r.doc[k] = v;
      } else {  // items of words, or {text, key, ...} with their text
        if (!v.is_array()) return refuse("invalid_value", "");
        json items = json::array();
        for (const json& item : v) {
          if (item.is_string()) {
            items.push_back(item);
          } else if (item.is_object() && item.contains("text") && item["text"].is_string()) {
            items.push_back(item["text"]);
          } else {
            return refuse("invalid_value", "");
          }
        }
        r.doc[k] = std::move(items);
      }
    }
    if (everybodys) r.doc["reply_words_max"] = nullptr;
    if (row->newer) return refuse("not_now", "This file was written by a newer EldenNet: change it in its own file.");
  } else if (name == "profile.reset") {
    r.kind = ProfileRequest::Kind::Reset;
    const auto all = args.find("all");
    const auto confirm = args.find("confirm");
    if (all == args.end() || !all->is_boolean() || !all->get<bool>()) return refuse("invalid_value", "");
    if (confirm == args.end() || !confirm->is_boolean() || !confirm->get<bool>()) return refuse("confirm_required", "");
    // Nothing of the player's to take away: done, so that the view lets go of what was typed (GraceUI's D436).
    if (!written(*row)) {
      result_word = "ok";
      return result_frame(id, "", "", json::object());
    }
  } else if (name == "profile.restore") {
    r.kind = ProfileRequest::Kind::Restore;
  } else {
    r.kind = ProfileRequest::Kind::Draft;
    const auto notes = args.find("notes");
    if (notes == args.end() || !notes->is_string()) return refuse("invalid_value", "");
    r.notes = notes->get<std::string>();
    if (chars_of(r.notes) > kNotesMax) return refuse("invalid_value", "At most 400 characters of notes.");
    if (r.notes.find_first_not_of(" \t\r\n") == std::string::npos) {
      return refuse("invalid_value", "Write a few rough notes first.");
    }
    if (facts != nullptr && !facts->draft_blocked.empty()) return refuse("not_now", facts->draft_blocked);
  }
  result_word = "taken";
  requests_.push_back(std::move(r));
  return {};
}

std::vector<ProfileRequest> Characters::take_requests() { return std::exchange(requests_, {}); }

void Characters::answer(const ProfileRequest& request, const ProfileAnswer& a) {
  json body = json::object();
  if (!a.messages.empty()) {
    json messages = json::array();
    for (const ProfileMessage& m : a.messages) {
      json one{{"level", m.error ? "error" : "warning"}, {"words", m.words}};
      if (!m.field.empty()) one["field"] = m.field;
      if (m.item >= 0) one["item"] = m.item;
      messages.push_back(std::move(one));
    }
    body["messages"] = std::move(messages);
  }
  if (a.error.empty() && request.kind == ProfileRequest::Kind::Save && !a.chosen.empty()) body["chosen"] = a.chosen;
  if (a.error.empty() && request.kind == ProfileRequest::Kind::Draft) {
    body["draft"] = a.draft.is_object() ? a.draft : json::object();
    if (!a.notice.empty()) body["notice"] = a.notice;
  }
  answers_.emplace_back(request.reply, result_frame(request.id, a.error, a.detail, body));
}

std::vector<std::pair<std::uint64_t, std::string>> Characters::take_answers() { return std::exchange(answers_, {}); }

}  // namespace en::overlay
