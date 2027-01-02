#pragma once
// EldenNet's Characters pages, Named NPCs and its profile editor (PAGES §4.6.4; NPC §4.7; S7.2.b; GraceUI's D215 to
// D218): the roster as the page's master list, each profile's general profile and the player's own layer as an editor
// document, and the editor's five commands, validated here at the space's one entry point and handed to the DLL, which
// checks the text with en-core, writes the player's file and answers. Portable, on nlohmann/json: no Win32, no call to
// GraceUI, no en-core (ARCH §2.3). The space (space.hpp) registers them: its topics, its commands, its answers.
//
// - **Topics.** `named.list`, the master list: a table of every profile EldenNet voices, a row each, by its key
//   (WHY§387: `persona.<id>`, a slot's colon a dot), its name as the game shows it or its first-meeting name (SP3) and
//   its role, in groups, whoever was met on the journey in view in one of them; `named.journey/<journey>`, a family:
//   the same list as that journey has it. Somebody met whom no row is of has a line of their own there, `met.<id>`, by
//   the name the game shows: a row under another name must not say that the two are one person (SP5).
//   `met/<journey>.<key>`, a family (O239; Characters › Playthrough's before): how somebody met on that journey is, from
//   perception alone (SP7: Here now, Fell, Away, Alive when last met, in that precedence; memory.hpp), when and how
//   often they were met, how they stand to the player, and the land's news that has come to them. Nothing for anybody not
//   met on it (SP4, SP5), and never a stage, a story line or a count of what is left (SP1).
//   `named/<key>`, a family: the row's general profile, what a first meeting shows and nothing else (SP1:
//   the title, `public.what_they_are`, `public.summary`, `public.role` and `subjects`; our labels for its way of
//   speaking and its news temperament).
//   A character of the player's own (S15.1.c), `mine.<id>`, is there once somebody without a profile of EldenNet's was
//   met: what the player wrote of them, all of it theirs, and before that only that they were met.
//   `profiles/<key>`, a family: the editor's document over the player's own layer (GraceUI D217): the four fields a
//   layer may set (NPC §4.5), each with the shipped value beside it as its reference, null where the layer leaves it to
//   the shipped profile; a state line; the draft's help or why it cannot run now. Never a private field, a stage, a
//   road, a gist, knowledge, a tie, a stir, a seed or a forbid list (SP1; PAGES §3).
// - **Commands** (GraceUI D217, D216): `profile.check` and `profile.save` {target, rev, doc}, `profile.reset` {target,
//   all, confirm}, `profile.restore` {target} and `profile.draft` {target, notes}, the last a slow command. Each is
//   checked here (a row's key, the revision a number, the doc's known fields of their kinds, the notes within 400
//   characters, a reset confirmed) and, if it passes, handed to the DLL as a ProfileRequest; its answer comes back by
//   `answer`, when the DLL has it (a save once the file is written, a draft when the model answers), and goes to GraceUI
//   with the request's reply handle.
// - **Words.** Every word a player reads here is a draft for the owner's review (the slice's notes list them).
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace en::overlay {

struct MemoryFacts;  // memory.hpp's: who has been met
struct JourneyFacts;  // and on which journey

inline constexpr std::string_view kNamedList = "named.list";  // the master list
// The same list as one journey has it, who was met on it in a group: named.journey/<journey>. A page with a journey to
// choose draws this one, and `named.list` while there is none (over the title, before a playthrough).
inline constexpr std::string_view kNamedJourneyFamily = "named.journey";
inline constexpr std::string_view kNamedFamily = "named";     // its general profiles: named/<key>
// How somebody met is, on a journey: met/<journey>.<key>.
inline constexpr std::string_view kMetFamily = "met";
// The key of a line for somebody met whom no row of the list is of: met.<id>.
inline constexpr std::string_view kMetKey = "met.";
inline constexpr std::string_view kProfilesFamily = "profiles";  // the editor's documents: profiles/<key>

// A message about a field, an item or the whole file (GraceUI's {field, item, level, words}).
struct ProfileMessage {
  std::string field;  // empty: the whole file
  int item = -1;
  bool error = false;
  std::string words;

  bool operator==(const ProfileMessage&) const = default;
};

// One profile EldenNet voices, as the DLL knows it from the loaded content (en-core's), in en-overlay's own types.
struct ProfileRow {
  std::string key;      // "persona.kale"
  std::string name;     // the first-meeting name (the record's fallback; the runtime name once text is read, SP3)
  std::vector<std::string> also = {};  // what else they may be looked for by: the list's search alone (O278)
  // What a first meeting shows (SP1), reviewed when written (PL11):
  std::string title;    // the persona's title, apart from its name (O196); empty with none
  std::string what_they_are;  // public.what_they_are, as a stranger sees it (O193); empty with none
  std::string role;     // public.role
  std::string summary;  // public.summary
  std::vector<std::string> subjects;
  std::string register_id = "formal";  // the shipped way of speaking (NPC §3.3's register)
  std::string news;                    // awareness.news: close, plain or eager; empty when unset
  bool boss = false;                   // the index row's `boss`: the list tags it "Boss" (PAGES §4.6.4; D67)
  // An archetype card (NPC §4.5), on Characters › NPC types and in CharacterFacts::cards: its longest line stands in
  // the longest reply's place; its live lines turn to its `subjects` (NPC §9.9).
  bool card = false;
  int bark_words_max = 10;
  // A character of the player's own, "mine.<id>" (S15.1.c): somebody met whom no profile of EldenNet's binds. Its file is
  // the whole profile, so `fields` holds all of it (kOwnDocFields), and nothing above is EldenNet's.
  bool own = false;
  // The Tarnished, "tarnished", the list's first row: the player's own bio of them (NPC §4.7), its `fields`
  // kTarnishedDocFields. Nothing above but the name is there.
  bool tarnished = false;
  bool again = false;  // met since the last save where the file does not name them: a save adds that
  // One of the player's own: the turns of the land `later` may wait for, {id, words}, those this journey has seen and
  // any the file names already. No other is ever named (SP1); with none the document has no such field.
  std::vector<std::pair<std::string, std::string>> turns;
  // The player's own layer (NPC §4.7):
  bool layer = false;          // a layer file of the player's is loaded and merged
  std::uint32_t rev = 0;       // its revision; 0 with none
  nlohmann::json fields = nlohmann::json::object();  // what it sets, by field id (instructions, subjects, register,
                                                     // reply_words_max); for a refused file, what of it could be read
  bool refused = false;        // the player's file holds an error, so it is not loaded
  bool newer = false;          // written by a newer EldenNet: read-only here
  bool updated = false;        // the shipped profile changed since the layer was saved (its base_hash)
  std::uint32_t warnings = 0;  // the load's warnings about it
  // The numbers of the game's models that are this person's own from the first meeting on (devkit.hpp's
  // devkit_models_of), each once and in order: Tools › Game models lists them by name. Empty for all who have the
  // shared human body, at any time.
  std::vector<std::int32_t> models;

  bool operator==(const ProfileRow&) const = default;
};

struct CharacterFacts {
  std::uint64_t revision = 0;    // changes whenever a row does (a load, a save)
  std::vector<ProfileRow> rows;  // in the order the list shows them: the Tarnished's, then by name
  std::vector<ProfileRow> cards;  // the archetype cards, "card.<id>", in the set's order (Characters › NPC types)
  // The most words of a reply of anybody whose layer sets no limit of their own (the setting `replies.words_max`).
  std::uint32_t reply_words = 60;
  // The draft helper (NPC §4.7): the provider its requests go to, and why one cannot run now (empty: it can).
  std::string draft_provider;
  std::string draft_blocked;
};

// A command the space took and the DLL makes. Its reply handle and id answer it, once (GraceUI's invariant 3).
struct ProfileRequest {
  enum class Kind : std::uint8_t { Check, Save, Reset, Restore, Draft };
  Kind kind = Kind::Check;
  std::uint64_t reply = 0;  // GraceUI's handle for `answer`
  std::uint64_t id = 0;     // the command's id, which the result names
  std::string key;          // the row's key: "persona.kale"
  std::uint32_t rev = 0;    // check, save: the revision the player's first unsaved edit was made on
  // check, save: the document's fields, each null (left to the shipped profile) or of its kind: a string, a list of
  // strings (a list's items as their text), a choice's id, a whole number.
  nlohmann::json doc = nlohmann::json::object();
  std::string notes;        // draft: the player's rough notes, at most 400 characters

  bool operator==(const ProfileRequest&) const = default;
};

// What the DLL answers a request with: ok, or an error code with its words; a check's or a refused save's messages; a
// save's chosen row (GraceUI D218); a draft's proposals and notice.
struct ProfileAnswer {
  std::string error;   // "" for ok; else GraceUI's code: invalid_value, conflict, busy, not_now, internal
  std::string detail;  // the words under the control, with an error
  std::vector<ProfileMessage> messages;
  std::string chosen;  // an ok save: the row the list chooses next
  nlohmann::json draft = nlohmann::json::object();  // a draft: {field: value}
  std::string notice;  // a draft: what was left out, in words
};

// The switch of a limit of their own, before the longest reply on every document that has one. Off, as it is until the
// player turns it on (the owner, 2027-01-02), the number beside it is everybody's and a save keeps none. No field of a
// file's: one that sets `reply_words_max` has it on.
inline constexpr std::string_view kOwnLimit = "own_limit";

// The fields of the document of one of the player's own, in its order: en-core's kOwnFields, each once.
inline constexpr std::array<std::string_view, 13> kOwnDocFields = {
    "identity", "summary",      "brief", "pronouns", "personality", "cadence",        "diction",
    "register", "instructions", "knows", "later",    "subjects",    "reply_words_max"};

// The same of the Tarnished's own bio: en-core's kTarnishedFields.
inline constexpr std::array<std::string_view, 2> kTarnishedDocFields = {"summary", "appearance"};

class Characters {
 public:
  // The topics' bodies (null facts: the list is empty, and a member has no body).
  // The list's rows stand in their groups' order (GraceUI's [page.master] group): the Tarnished, the people met on the
  // journey `memory` is on, the player's own characters, and everyone else who can talk.
  [[nodiscard]] static nlohmann::json list_body(const CharacterFacts* facts, const MemoryFacts* memory = nullptr);
  // `named.journey`'s member: the same list with whoever was met on that journey; empty for no such journey.
  [[nodiscard]] static nlohmann::json journey_body(const CharacterFacts* facts, const MemoryFacts* memory,
                                                   std::string_view member);
  // `met`'s member, "<journey>.<key>": how they are and what they have heard; empty for anybody not met on it (SP5).
  [[nodiscard]] static nlohmann::json met_body(const CharacterFacts* facts, const MemoryFacts* memory,
                                               std::string_view member);
  [[nodiscard]] static nlohmann::json general_body(const CharacterFacts* facts, std::string_view key);
  [[nodiscard]] static nlohmann::json document_body(const CharacterFacts* facts, std::string_view key);
  // The same over an archetype card (types.notes/<key>); empty for a key that is no card's.
  [[nodiscard]] static nlohmann::json notes_body(const CharacterFacts* facts, std::string_view key);
  // Whether a topic is one of these pages' (the list, or a member of either family), and the member's key.
  [[nodiscard]] static bool owns_topic(std::string_view topic) noexcept;
  [[nodiscard]] static bool owns_command(std::string_view name) noexcept;

  // A view's command, checked at the entry point: the result frame to answer at once (a refusal), or empty when the
  // request went to the DLL, which answers it later through `answer`.
  [[nodiscard]] std::string command(std::string_view name, std::uint64_t id, const nlohmann::json& args,
                                    std::uint64_t reply, const CharacterFacts* facts, std::string& result_word);

  [[nodiscard]] std::vector<ProfileRequest> take_requests();
  // The DLL's answer to a request, queued as a result frame for its reply handle.
  void answer(const ProfileRequest& request, const ProfileAnswer& a);
  // The answers queued, each with its reply handle, for the Overlay to hand to GraceUI.
  [[nodiscard]] std::vector<std::pair<std::uint64_t, std::string>> take_answers();
  [[nodiscard]] bool answers_waiting() const noexcept { return !answers_.empty(); }

 private:
  [[nodiscard]] static nlohmann::json listed(const CharacterFacts* facts, const JourneyFacts* journey);

  std::vector<ProfileRequest> requests_;
  std::vector<std::pair<std::uint64_t, std::string>> answers_;
};

// An answer's error word as GraceUI passes it on: `error` itself, or "not_now" for a word of ours alone.
[[nodiscard]] std::string_view error_word(std::string_view error) noexcept;

// A result frame of EldenNet's space: ok with a body, or an error with its words and body.
[[nodiscard]] std::string result_frame(std::uint64_t id, std::string_view error, std::string_view detail,
                                       const nlohmann::json& body);

}  // namespace en::overlay
