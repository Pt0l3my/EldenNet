#pragma once
// The memory job (MEM §3; DESIGN §10.3; v0.3 commits 13 and 14): one job per persona per journey, created or merged at
// a conversation's end (≥ 2 lines of the Tarnished's and ≥ 4 committed: MEM §3.1), run one at a time on the `memory`
// slot when the moment is calm (MEM §3.2), from the store's evidence above the persona's watermark (MEM §3.3), with the
// prompt of prompts/memory/ (MEM §3.4, ours) and MEM §3.5's schema. Its reply is validated and committed by commit 14.
//
// The core never waits on it: the store answers the input, the model client the reply, each as an input of a later
// step. The prompt holds chat text and the journal: never logged or recorded (PV rules).
#include <cstdint>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/gate.hpp"  // Mono
#include "en/core/knowledge.hpp"
#include "en/core/memory.hpp"
#include "en/core/remind.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/store.hpp"

namespace en::core {

struct LightKeys;

// The memory job's own range of request ids (the conversation's starts at 2^48).
inline constexpr proto::RequestId kMemoryRequests = proto::RequestId{1} << 50;

// One numbered line of the job's evidence (MEM §3.3), with what validation reads of it (MEM §2.5, §3.6).
struct JobLine {
  enum class Kind : std::uint8_t { Talk, Note, Context };
  Kind kind = Kind::Talk;
  std::string id;          // L1…, N1…, C1…
  std::string who;         // Talk: "The Tarnished", or the persona's name
  std::string text;        // as shown
  std::string when;        // Note: its relative time
  bool player = false;     // a line the Tarnished spoke (a PlayerSaid, direct or overheard)
  bool own = false;        // a line the persona itself spoke
  bool overheard = false;  // perceived as overheard
  bool seen = false;       // a non-speech note perceived directly or witnessed
  bool world = false;      // a world C line (block 5b, the since-line, the cue: MEM §12.7)
  bool just_now = false;   // a "just now" context line
  bool exchange = false;   // a talk between NPCs, the Tarnished no part of it (MEM §3.1)
  bool took_part = false;  // an exchange the persona spoke in
  bool begins = false;     // Talk: the first line here of its conversation; it answers nothing said in another
  proto::EventId event = 0;
  // What a keepsake citing it takes (MEM §2.3; O202): the ref it stores (Keepsake::refs: "e:<event id>", "u:<unit>",
  // "i:<item>", "c:<conversation id>"), the kind it makes it, its events' subjects and objects (the keeper and `mute`
  // left out), its event's place, and its subject keys: a talk line's as its turn's pick resolved them, stored with its
  // event; a note's and a context line's from the knowledge model (InputCtx).
  std::string ref;
  std::string type = "talk";
  std::vector<std::string> actors;
  std::optional<std::int64_t> place;
  std::vector<std::string> keys;
  friend bool operator==(const JobLine&, const JobLine&) = default;
};

struct CheckOffer {
  std::string key;      // slew:<boss>, great_runes>=n, name
  std::string meaning;  // in the Tarnished's own terms (ours)
  friend bool operator==(const CheckOffer&, const CheckOffer&) = default;
};

// The job's input, assembled (MEM §3.3).
struct JobInput {
  std::string persona, name;
  std::string brief, honesty, gist, road;
  std::vector<std::string> new_world;  // "(heard) the fall of …": at most 3
  std::optional<Journal> journal;
  // Memories the talk touches that are no longer on the journal's short list (O283; proposal 0023 §5.3), the nearest
  // first: shown, so that one the talk changes is changed, not written a second time.
  std::vector<Keepsake> older;
  std::vector<JobLine> lines, notes, context;
  std::vector<CheckOffer> checks;
  // The other NPCs the evidence holds or the journal remembers, by profile id with the name the prompt gives each: a
  // keepsake about "other" is about one of them (MEM §3.6 step 6).
  std::vector<std::pair<std::string, std::string>> others;
  ByHand by_hand;         // what was changed by hand since the talk
  bool talk_cut = false;  // the oldest talk lines were left out (60 at most)
  proto::EventId upto = 0;
  proto::Pt as_of_pt = 0;  // the newest evidence's
  std::optional<proto::RowId> conv;
};

// MEM §2.6's relative time, by play time (ours): "a moment ago" within 10 min, "a little while ago" within an hour,
// "earlier today" within 6 h, "some time ago" beyond.
[[nodiscard]] std::string when_words(proto::Pt pt, proto::Pt now);

// What assembly reads besides the store's answer: the persona and its stage now, its facts, the news new at the
// conversation that queued the job, the boss aliases' match words (MEM §2.5) and the world's shorts.
struct InputCtx {
  const Persona* persona = nullptr;
  std::size_t stage = 0;
  bool left_its_place = false;  // Persona::may_have_left: the stage's road is not where things stand now, and stays out
  const proto::PersonaFacts* facts = nullptr;
  std::vector<std::string> new_world;  // already in words, at most 3
  const Knowledge* knowledge = nullptr;
  proto::Pt now = 0;
  // An NPC's name for a prompt, by its profile id: its record's own, never its runtime name (NPC §2.7 item 3). Unset,
  // or empty for an id the content does not hold, it is "someone you know", and its talk is left out.
  std::function<std::string(std::string_view persona)> name_of;
  // The knowledge model's keys for the evidence (O202; proposal 0010 §2.3: ids to keys are the model's): an event's
  // (a note's), and a shown unit's or news item's by its ref ("u:<unit>", "i:<item>"). Unset, those lines carry none.
  std::function<std::vector<std::string>(const proto::StoredEvent&)> event_keys;
  std::function<std::vector<std::string>(std::string_view persona, std::string_view ref)> context_keys;
  // The search by meaning (remind.hpp), for JobInput::older; null: words, people and subjects alone.
  const MeaningSearch* meaning = nullptr;
};
// Whether a sight of `ev` starts a memory job of the witness's own (MEM §3.1): another NPC struck by the Tarnished or
// dead, or a boss brought down. What it was part of itself waits for its next job: its facts say it at once (§2.2).
[[nodiscard]] bool starts_job(const proto::StoredEvent& ev, proto::How how);

[[nodiscard]] JobInput assemble_input(const proto::db::JobInputResult& r, const InputCtx& ctx);

// The job's messages from prompts/memory/01 to 06 (MEM §3.4), with a retry's reminder line; and MEM §3.5's schema.
[[nodiscard]] proto::Expected<std::vector<proto::Message>, std::string> memory_messages(
    std::span<const ContentFile> files, const JobInput& in, std::string_view reminder = {});
[[nodiscard]] nlohmann::json memory_schema();

// ---- The reply (commit 14; MEM §3.6, §3.7) ----

// Why a reply failed: each is retried twice (MEM §3.7) with its reminder line.
enum class JobFailure : std::uint8_t {
  None,
  Empty,
  Parse,
  Truncated,
  Summary,
  Provider,
  Name,  // the summary calls the Tarnished by a name they never gave as theirs (step 8), and holds little else
};
// "empty", "parse", "truncated", "summary", "provider", "name".
[[nodiscard]] const char* to_string(JobFailure f) noexcept;
// The failure of a request that ended without a reply to read: one cut short or empty is asked for again with its own
// reminder, any other as it was.
[[nodiscard]] JobFailure failure_of(proto::ErrorClass e) noexcept;
// The reminder appended on the retry after a failure of that class (ours).
[[nodiscard]] std::string_view retry_reminder(JobFailure f) noexcept;

// What validation reads besides the input: the character's name as the save holds it (for told_name's check and the
// name guard), the lexicon's banned words, the catalogue's aliases, and how each check key stands now.
struct ValidateCtx {
  std::string character;                         // PlaythroughReady's name; empty: none known
  std::function<bool(std::string_view)> banned;  // a banned or safety word in the text
  std::vector<std::string> aliases;              // the catalogue's, which never enter a journal (MEM §7.6)
  std::function<bool(std::string_view)> proved;  // a check key holds now (MEM §2.5), in Unlock mode
  proto::Pt now = 0;
  const LightKeys* light = nullptr;  // the persona's keys the job's prompt left live (O224): a sentence holding one is unfit
};

struct Validated {
  Journal journal;
  // What the answer wrote or changed that had no room on the journal's short list: kept beside it as any memory is
  // (proto::db::CommitJournal::beyond); and the ids of those it says are over (CommitJournal::over).
  std::vector<Keepsake> beyond;
  std::vector<std::string> over;
  std::vector<proto::FactRow> verified;  // verified:<key> facts that hold now
  std::uint32_t dropped = 0;             // sentences and keepsakes left out by hygiene
  std::uint32_t kept_by_world = 0;       // world keepsakes citing only world C lines (MEM §12.7)
  std::uint32_t same_moment = 0;         // new keepsakes whose event refs equal another new one's (MEM §2.3)
  std::uint32_t other_matter = 0;        // memories written under the id of another, which stayed (WHY§2121)
  std::uint32_t known_already = 0;       // new ones that say no more than an old one does
  std::uint32_t by_hand = 0;             // left out: they said again what the player had changed (WHY§2122)
  std::uint32_t off_list = 0;            // feelings off MEM §2.3's list made calm, tags off it or past two removed
  std::uint32_t unknown_keys = 0;
  std::uint32_t next_keepsake = 1;
  std::vector<std::string> light;        // per light check catch among the dropped (O224): its keys' short ids
};

// MEM §3.6's steps 1 to 9 over the model's text: the new journal, or the failure that asks for a retry.
[[nodiscard]] proto::Expected<Validated, JobFailure> validate_reply(std::string_view text, std::string_view finish,
                                                                    const JobInput& in, const ValidateCtx& ctx);

}  // namespace en::core
