#pragma once
// The dialogue prompt, part A's (NPC §7.1 to §7.3; DESIGN §8.3): one exchange's messages, rendered by en-prompt from
// the content pack's templates (prompts/dialogue/, the registers, the world frame) and what the conversation hands
// over, with the cache marks on their parts (one after block 5, B after block 5b). A render resolves every name or
// fails, and a failed render sends nothing: the conversation takes the path of a failed request (NPC
// §7.1, the "…" page, §6.2). Records enter as quoted data, never as template source.
//
// Part A implements PromptRenderer in src/prompt/, on en-prompt's MemorySource over the templates the content loader
// read (en-core does no I/O; ARCH §2.3); stubs.hpp has a trivial stub. A context field may be added with a default that
// changes nothing; anything else is agreed between A and B (src/en-core/README.md).
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/game_lines.hpp"
#include "en/core/memory.hpp"
#include "en/core/speech.hpp"  // HardList, for the reminder
#include "en/core/question_task.hpp"
#include "en/core/taken_task.hpp"
#include "en/core/unasked.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/llm.hpp"

namespace en::core {

// Every dialogue request's stop sequences (NPC §7.3): the model starting the Tarnished's turn. The sanitizer's step 3
// cuts the same run-on where a provider takes none (a stripped retry, en-llm's request.hpp).
inline constexpr std::array<std::string_view, 2> kDialogueStops = {"\nThe Tarnished:", "\nTarnished:"};

// A line of a conversation, as it was committed: the Tarnished's as sent (sanitized and capped), the persona's as
// shown. A turn of the Tarnished's that no word goes with: they look at the speaker's goods, or show theirs to sell.
enum class Trade : std::uint8_t { None, Buy, Sell };
[[nodiscard]] std::string_view to_string(Trade t) noexcept;  // "" for none, as the templates have it

struct Turn {
  enum class Who : std::uint8_t { Tarnished, Persona };
  Who who = Who::Tarnished;
  std::string text;
  Trade trade{};

  friend bool operator==(const Turn&, const Turn&) = default;
};

// Block 9, here and now: words the conversation worked out from the newest snapshot (NPC §7.2's `observed` and `brief`
// modes, §7.3). An empty field leaves its clause out whole (§7.1).
struct Scene {
  std::string place;                  // the place's name as the game shows it
  std::string time_word;              // "at dusk"
  std::string weather_word;           // verified weather only
  std::vector<std::string> nearby;    // at most four others, a brief line each
  std::string tarnished;              // the Tarnished as observed: body pronoun, worn gear, condition band
  std::string before;                 // how they looked at the last meeting, where that was otherwise
  std::vector<std::string> just_now;  // at most three lines this persona saw or heard
  std::string you_now;                // the "you, now" line, when the persona is hurt, fighting or afflicted (O35)
  std::vector<std::string> offers;    // what the Tarnished can have of this persona here, as the game words it (O285)

  friend bool operator==(const Scene&, const Scene&) = default;
};

// Block 5b's lines in one part (the affairs tied to the persona's own road, or the land's), each grouped by certainty
// (MEM §12.6): at most four lines in the two parts together. Empty until the known set lands (S11.3.c).
struct Standing {
  std::vector<std::string> known;
  std::vector<std::string> heard;
  std::vector<std::string> believed;

  friend bool operator==(const Standing&, const Standing&) = default;
};

// The record's fields the dialogue prompt reads, as dotted paths (src/en-core/src/prompt/README.md's table): what
// Persona::resolved() gives (content.hpp), and nothing else. The stage's fields are the active stage's, inheritance
// applied. A field joins the list when a block renders it. What the NPC knows is no field of the record: block 7's
// knowledge lines and block 3's later truths come from its knowledge file (proposal 0006; `knowledge`, `self_lines`).
inline constexpr std::array<std::string_view, 30> kRecordFields = {
    "register",          "pronouns",          "instructions",        "address_forms",
    "title",             "public.role",       "public.summary",      "public.appearance", "public.what_they_are",
    "private.personality", "private.honesty", "private.claims",      "private.seeks",  "private.ties",
    "private.allegiance",  "private.ground",  "young",               "does",
    "voice.style",       "voice.examples",
    "voice.cadence",     "voice.diction",     "voice.deflection",    "voice.openers",  "voice.tics",
    "stage.identity",    "stage.road",        "stage.where",         "stage.mood",     "stage.gist",
};

// One knowledge line of block 7: how surely it is held ("fact", "rumour" or "belief": "You know:", "You have heard:",
// "You believe:"), its text, and whether the talk chose it.
struct KnowledgeText {
  std::string certainty;
  std::string text;
  bool topic = false;

  friend bool operator==(const KnowledgeText&, const KnowledgeText&) = default;
};

// What one exchange's prompt is rendered from. The pointers and spans are the caller's, read during render() only.
struct DialogueContext {
  std::string_view persona;                // the profile's id, for errors and the cache key: never its name
  // Its record as the content pack holds it (NPC §3.1), with its stage resolved (§3.2): blocks 2 to 5b and block 7's
  // stage fields. Null refuses (NoRecord).
  const nlohmann::json* record = nullptr;
  std::string_view name;                   // its name as the game shows it, for block 11
  std::span<const Turn> earlier;           // block 6 (a): the previous conversation's last six shown lines at most
  std::span<const Turn> history;           // block 6 (b): this conversation's completed exchanges, oldest first
  Scene scene;                             // block 9
  std::span<const std::string> recap;      // block 10: the newest three player lines at most since the persona last
                                           // spoke, oldest first; the last is the line just sent
  Trade trade = Trade::None;               // and what they did last, in the place of a line
  // The most words of the reply: everybody's limit, or the speaker's own (ReplyLimits). 0: as shipped.
  std::uint32_t words_max = 0;
  // Block 11's matter to be told on this turn, the game's own next lines (game_lines.hpp; proposal 0017); null: none.
  const Passage* passage = nullptr;
  std::optional<HardList> reminder;        // block 11's note after a hard lint hit (§8.4), never the word that hit
  bool plainly = false;                    // block 11 asks for no Recall line: the last try's held no answer
  bool repeated = false;                   // the last try said again what the persona had said before (said_again.hpp)
  // Part A's additions, each defaulting to what changes nothing:
  LintTally tally;  // the last reply's: block 11's note for each tic at its max_per_conversation (§3.3)
  // The talk's number: with the replies so far it settles on which turns block 11 lends the persona one of its openers
  // or sayings (the standing blocks show neither, since a model says what stands there in nearly every reply).
  std::uint32_t talk = 0;
  // Met where its stage does not stand, a later one not being readable yet (Persona::may_have_left): block 5b gives the
  // stage's road as what it was until lately, and block 7 leaves out where the persona is.
  bool left_its_place = false;
  // One who visits the Tarnished with no body (O245; visits.hpp), or is with them with none where its stage says another
  // place (Presence::where): this whole sentence in block 7 in the place of the stage's `where`. Empty: none.
  std::string_view visiting;
  Standing tied;    // block 5b: tied to the persona's own road
  Standing land;    // block 5b: the land's
  // Block 8 from the store (memory.hpp; MEM §4.3), composed by the core; null leaves it empty. Block 6 (a)'s header
  // says things have moved on when the persona's stage at that conversation differs from now, or the since-line names
  // something (MEM §4.3, §12.6).
  const TarnishedBlock* tarnished = nullptr;
  bool earlier_moved_on = false;
  // Block 7's first lines (MEM §12.6, §12.13): the since-line, then the reaction cue (its reason's word and the item's
  // short), then the cued item's own line under its certainty label when block 5b does not show it.
  std::string since_line;
  std::string cue_why;  // "own", "told", "local_here", "local_home"; empty: no cue
  std::string cue_short;
  std::string cue_label;  // "You know:", "You have heard:", "You believe:"
  std::string cue_line;
  // Block 7's knowledge lines (MEM §5.5; proposal 0006 §5), in the selection's order: the `always` lines, then the
  // lines chosen by topic, the best first. They render grouped by certainty. The trim takes the topic lines, the last
  // first, and never an `always` line.
  std::span<const KnowledgeText> knowledge;
  // What the newest line names that the speaker holds nothing of (knowledge.hpp's TurnAsked; proposal 0015 §6): the
  // templates' `asked.unknown`.
  std::span<const std::string> asked_unknown;
  // Block 3's later truths (0006 §5): the open `self` units' texts, after the first-meeting self. Part of cache B.
  std::span<const std::string> self_lines;
  // An own-initiative line (unasked.hpp; NPC §7.8, v0.4): its task block renders in place of blocks 10 and 11, from
  // prompts/dialogue/11_unasked.j2. Null: a reply.
  const UnaskedTask* unasked = nullptr;
  // A line of the game's own talk in the person's own words (taken_task.hpp; proposal 0018 §4), in the place of blocks
  // 10 and 11 too, from prompts/dialogue/11_taken.j2. Null: none. It goes before `unasked`.
  const TakenTask* taken = nullptr;
  // Their question of the game's, or their open list, that waits for the Tarnished's answer (question_task.hpp; O286),
  // likewise, from prompts/dialogue/11_question.j2. Null: none. It goes before both.
  const QuestionTask* question = nullptr;
};

// Whether the line to be answered, or one sent with it, speaks of the Tarnished's own harm, or goes on with one of this
// talk that did (own_harm.hpp's OwnHarm): block 11 has a task of its own for it, and the same may be said again. Never
// by what the persona has said, and never where nothing new was said.
[[nodiscard]] bool in_earnest(const DialogueContext& context);

struct RenderedPrompt {
  std::vector<proto::Message> messages;  // in order, consecutive roles merged, the cache marks on their parts
  std::uint32_t tokens = 0;              // the estimate, ceil(bytes / 3.6 × 1.15) (§7.1), after any trim
  std::uint32_t topics_trimmed = 0;      // block 7's topic lines the trim left out, the last first
  std::vector<std::string> titles{};     // the entries of the persona's own list it tells (O285), for the call's note

  friend bool operator==(const RenderedPrompt&, const RenderedPrompt&) = default;
};

enum class PromptRefusal : std::uint8_t {
  NoRecord,  // the context holds no record
  Template,  // a template failed: an unknown name, a null printed, a condition that is no boolean, a missing part
  OverCap,   // past the hard cap (4,220 tokens since O204) after every trim (§7.3)
};

struct PromptError {
  PromptRefusal why = PromptRefusal::Template;
  std::string detail;  // the template's name, line and column and the problem: never a field's value or a record's text

  friend bool operator==(const PromptError&, const PromptError&) = default;
};

class PromptRenderer {
 public:
  virtual ~PromptRenderer() = default;
  [[nodiscard]] virtual proto::Expected<RenderedPrompt, PromptError> render(const DialogueContext& context) const = 0;
};

// The chat request for a rendered dialogue prompt: the dialogue slot, a reply, the two stop sequences; max_tokens (180)
// and the temperature (0.8) are left to the slot's budget (en-llm's config.hpp).
[[nodiscard]] inline proto::ChatRequest dialogue_request(RenderedPrompt prompt) {
  proto::ChatRequest request;
  request.slot = std::string(proto::kDialogue);
  request.purpose = proto::Purpose::Reply;
  request.messages = std::move(prompt.messages);
  for (const std::string_view stop : kDialogueStops) request.stop.emplace_back(stop);
  return request;
}

}  // namespace en::core
