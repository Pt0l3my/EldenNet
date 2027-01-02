#pragma once
// The conversation's surfaces (NPC §5, §6, §8.6, §8.7, §10): what the core publishes for them after each step,
// UiModel, and what they send back, UiEvent (ARCH §1.3's C6 and C7). Since GraceUI's G15 both stay on T6, the core's
// thread: the core steps, and the overlay's part on T6 draws the newest model through GraceUI's ABI (at most ten times
// a second while GraceUI's ABI has no on_present, WHY§364) and hands the core what the player did. Plain data, with
// JSON forms (ui_json.cpp) for recordings, replays, the eval and the fake game's tests; each form carries a version.
//
// A model holds no model text that is not on display: the page is the one the surfaces show now (sealed for display,
// and acknowledged by PageShown on its first visible frame), the history strip holds committed lines and the player's
// own queued line, and nothing unsealed, held, dropped or captured as a trailer is in it (NPC §8.7). Names are the
// game's own, as the player's install shows them at run time; every other word a player reads (toasts, the card's
// "…") is ours. The surfaces own the layout, the fonts, the fades and the key glyphs (NPC §10.1).
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/snapshot.hpp"

namespace en::proto {

// The JSON forms' version: written in every UiModel and UiEvent, and the only one read.
inline constexpr std::uint32_t kUiVersion = 1;

// The caps the surfaces keep (NPC §8.5, §8.6).
inline constexpr std::size_t kLineMaxChars = 240;    // the player's line, as typed
inline constexpr std::size_t kLineMaxBytes = 720;
inline constexpr std::size_t kPageMaxChars = 116;    // two wrapped lines of 58
inline constexpr std::size_t kPageMaxBytes = 180;
inline constexpr std::size_t kSpeakerMaxBytes = 48;  // a name line
inline constexpr std::size_t kToastMaxBytes = 160;
inline constexpr std::size_t kCalloutMaxChars = 80;   // a call-out, as typed (NPC §9.7)
inline constexpr std::size_t kCalloutMaxBytes = 240;

using ConvId = std::uint32_t;   // a conversation's, from 1 in a session; 0 is none
using ReplyId = std::uint32_t;  // a reply's, from 1 within its conversation (a regeneration is the same reply)

// A page of a reply: what PageShown acknowledges, and what a commit names (NPC §8.7).
struct PageId {
  ConvId conv = 0;
  ReplyId reply = 0;
  std::uint8_t index = 0;  // from 0

  friend constexpr bool operator==(const PageId&, const PageId&) = default;
};

// The conversation's states (NPC §6.1): `ConvState` covers the reply; the box is the orthogonal flag (BoxView).
enum class ConvState : std::uint8_t {
  Closed,     // no conversation
  Open,       // open, nothing pending: the player may send a line
  Awaiting,   // a line sent, no page shown yet (the addressee decision, the request, the first page's sealing)
  Streaming,  // pages show while the reply still streams
  Paging,     // the stream is done; its pages are still showing
  Held,       // unshown pages held: native talk within 20 m, or the overlay hidden (NPC §5.8)
  Ending,     // an end trigger fired: the current page plays out (closed, retarget) or the end is at once
};

// ---- The lower third (NPC §8.6, §8.7, §10.1) ----

enum class PageKind : std::uint8_t {
  Speech,   // a page of the reply's text: PageShown on its first visible frame, and the core commits it
  Card,     // the speaker card, the name and "…" pulsing while a reply is awaited (NPC §6.2): never acknowledged
  Failure,  // the "…" page after no answer (NPC §6.2): shown, never acknowledged, never committed
};

enum class Surface : std::uint8_t {
  LowerThird,    // the conversation page above the native subtitle band
  HistoryStrip,  // the chat box's history strip, with the game's subtitles off (NPC §8.6)
};

struct PageView {
  PageId id;
  PageKind kind = PageKind::Speech;
  Surface surface = Surface::LowerThird;
  std::string speaker;        // the name line: the speaker's name as the game shows it (the surface sets its case)
  std::string text;           // the page's text, at most kPageMaxChars and kPageMaxBytes; empty for a card
  std::uint8_t count = 1;     // the reply's pages sealed so far: id.index < count
  bool last = false;          // the reply is complete and no page follows this one: it fades out after its hold
  std::uint32_t hold_ms = 0;  // how long it holds from its first visible frame (NPC §8.6); 0 for a card
  // Whose head it may stand over (Floating Text, O257); none (0) keeps it at the foot of the screen: the player has it
  // off, or the speaker has no body.
  ChrHandle body;

  bool operator==(const PageView&) const = default;
};

// ---- The chat box (NPC §5.1, §5.4, §6.3, §10.1) ----

enum class BoxView : std::uint8_t {
  Closed,  // nothing drawn
  Open,    // the box: header, history strip and input; the overlay holds input (request_input) while it is open
  Strip,   // the history strip alone, unfocused and holding no input (subtitles off, the box hidden by danger)
};

// A line of the history strip, oldest first.
struct HistoryLine {
  enum class Who : std::uint8_t { Tarnished, Npc };
  HistoryLine() = default;
  HistoryLine(Who w, std::string s, std::string t, bool wait = false)
      : who(w), speaker(std::move(s)), text(std::move(t)), waiting(wait) {}
  Who who = Who::Tarnished;
  std::string speaker;   // an NPC line's speaker, as the game shows the name; empty for the Tarnished
  std::string text;      // committed text (NPC §8.7 item 6), or the player's queued line
  bool waiting = false;  // the queued line, greyed with "(waiting)" until it is dispatched (NPC §6.3)
  // Proposal 0012 §3.2: the one the line was for, who answers it ("Speaker › Listener"); none shows the speaker alone.
  std::optional<Who> to;
  std::string listener;          // an NPC listener's name, as the game shows it; empty for the Tarnished
  // The game's clock when the line was committed, or for a line sent with no one named, when it was sent (its picking
  // row's too); none before the first snapshot's.
  std::optional<Clock> time;
  bool earlier = false;          // an earlier session's line (the store's), above the "This session" hairline
  // NPC §5.1, O218 (g): the Tarnished's line sent with no one named, while the addressee decision (§9.2) runs: no
  // listener yet, and the overlay draws the dots in its place (proposal 0012 §3.5). Its pick ends it.
  bool picking = false;

  bool operator==(const HistoryLine&) const = default;
};

struct ChatBox {
  BoxView view = BoxView::Closed;
  ConvId conv = 0;
  ConvState state = ConvState::Closed;
  // The header's target, as the game shows the name ("Speak to …", O97). Empty: nobody has been addressed yet, and whom
  // the line is for is settled once it is sent (O255).
  std::string partner;
  std::vector<std::string> heard_by;  // the personas in the speech audience ("… heard by: …", NPC §5.1)
  // Proposal 0012 §3.5: each name in `heard_by`, in its order, as its persona's id: the `@` list's and a sent line's
  // addressee.
  std::vector<std::string> heard_keys;
  // What the partner's own list holds now, in the game's words and its order (O285): shown over the input, and one that
  // is clicked is said. Empty: nothing, or not known.
  std::vector<std::string> offers;
  std::vector<HistoryLine> history;
  // The text the input holds when the box opens (a kept draft, NPC §5.4): the overlay takes it each time the view
  // becomes Open or the conversation changes, and keeps its own text from then on.
  std::string draft;
  std::uint16_t max_chars = kLineMaxChars;  // the input's limits (NPC §8.5)
  std::uint16_t max_bytes = kLineMaxBytes;
  // Proposal 0012 §3.5: a line the core gave back, its addressee no longer hearing: the overlay puts `text` in the
  // input and shows `note` once for each new `serial` (0: none yet).
  std::uint32_t returned = 0;
  std::string returned_text;
  std::string returned_note;
  // NPC §9.7: the call-out box in the chat box's place (`conv` its own number, above every conversation's): one line to
  // a common character some way off, whose label is `partner`. No history, no names in hearing, no `@`; Enter closes it.
  bool callout = false;
  // O286: a list or a question of the game's own waits for the line; `offers` are its answers. The box opened by itself
  // and takes the mouse all the same: the game's lit line stands still while it is up, and an answer can be clicked.
  bool question = false;
  // A box that only holds the player's keys and pad away from the game's window while an entry they wished for is
  // chosen there: nothing of it is drawn, and the mouse stays the game's.
  bool unseen = false;
  // O243: the partner has no body near and this journey holds their portrait: whose (a persona's id), and the journey
  // it was taken on. Shown beside the box, where GraceUI can draw it. Empty: none.
  std::string portrait;
  std::uint16_t portrait_journey = 0;

  bool operator==(const ChatBox&) const = default;
};

// ---- The talk hint and the target marker (NPC §5.1, §5.2) ----

enum class HintVerb : std::uint8_t {
  Speak,   // "[B] Speak — <name>" (the talk key as bound: B by default, O153)
  Answer,  // "[B] Answer — <name>": a persona's line addressed to the Tarnished showed within 10 s (NPC §5.9)
  Next,    // "Speak to <name> next": chat armed for the persona in a native talk (NPC §5.2, rule 1)
  CallOut, // "[B] Call out — <label>": no one to talk with, and a common character 10 to 20 m off (NPC §5.2, rule 6)
};

struct TalkHint {
  HintVerb verb = HintVerb::Speak;
  std::string name;  // the target's name as the game shows it
  // The marker's character: the overlay places the diamond over its head from the render feed (it is tracked), and
  // puts the hint at (0.50 W, 0.68 H) when the feed has no head for it or no camera.
  ChrHandle target;

  bool operator==(const TalkHint&) const = default;
};

// ---- What the one at hand can be asked, on a screen beside them in the world (proposal 0024 §4) ----

struct PersonMenu {
  ChrHandle body;                    // whom the screen stands beside: the render feed has their place
  std::string name;                  // as the game shows it
  std::vector<std::string> entries;  // as ChatBox::offers: never empty here
  bool at_hand = false;              // the game itself offers to talk with them now
  bool talking = false;              // the box is open on them
  // The entry whose goods the Tarnished asked to see, by the game's own number of it (proposal 0024 §6): the screen shows
  // them in the entries' place, once they are there, until the player puts them away.
  std::optional<std::int64_t> open = {};
  bool selling = false;  // what is open is the player's own goods, to sell to them
  bool way_in = false;   // EldenNet may open the game's own page of it for the player (way_in.hpp): "Buy" does that
  bool buys = false;     // and buys the good there as well, or sells theirs, in one go (purchase.hpp)
  bool covered = false;  // the game's own menu is up: nothing of it shows, and what the player asked for stands
  bool fight = false;    // the chat box's danger: nothing of it shows, and nothing stands that the player asked for
  bool turns = false;    // their body may turn to the Tarnished (turning.hpp): the screen beside them may too
  bool leads = false;    // the game's own page of it is being opened: the keys are ours until it is there

  bool operator==(const PersonMenu&) const = default;
};

// ---- Toasts (NPC §10.5): GraceUI notices ----

enum class ToastLevel : std::uint8_t { Info, Warning, Error };

struct Toast {
  std::uint32_t id = 0;  // the core's, unique in the session: a surface posts each id once
  ToastLevel level = ToastLevel::Info;
  std::string text;      // our own words, at most kToastMaxBytes

  bool operator==(const Toast&) const = default;
};

// ---- The rollback choice (MEM §9.1, O144; WHY§690): EldenNet's own panel, on GraceUI's modal layer ----

// A bullet's colour: the save's side, EldenNet's memory's side, what the cut would undo, a quest stage it would undo,
// and a note.
enum class ChoiceTone : std::uint8_t { Save, Memory, Undone, Stage, Note };
struct ChoiceBullet {
  ChoiceTone tone = ChoiceTone::Note;
  std::string text;  // our own words, names as the game shows them, or words such as "someone you know"

  bool operator==(const ChoiceBullet&) const = default;
};
enum class ChoiceAnswer : std::uint8_t { Forget, Keep, NewCharacter };
inline constexpr std::size_t kChoiceAnswers = 3;
struct ChoicePanel {
  std::uint32_t id = 0;  // a new one each time it is asked: an answer or a close names it
  std::string title;
  std::string lead;
  std::vector<ChoiceBullet> bullets;
  std::vector<std::string> answers;  // in ChoiceAnswer's order; the first has the focus when it opens

  bool operator==(const ChoicePanel&) const = default;
};

// ---- Own-initiative lines: the feed and the labels (NPC §9.4, §10; DESIGN §9.5; v0.4) ----

enum class BarkSurface : std::uint8_t {
  Label,  // a floating label over the speaker once the camera group passes, with its feed line; the feed alone before
  Feed,   // the bottom-left feed alone
};

// One own-initiative line the core admitted (NPC §9.4 step 7). The overlay draws it from its first frame if that comes
// before `deadline_ms`, on the process-wide mono clock the core and the overlay share, and sends BarkShown on that
// frame; past the deadline it drops it and sends BarkDropped{Late}. Once shown it holds its full time: the core lists
// it until the feed's 4 s are over, and takes it out at once on an interrupt (a newer input epoch, a native talk within
// 20 m, a hidden HUD, a loading screen), which the overlay fades over 300 ms. The display caps (at most 2 labels, the feed's 3 lines)
// are the overlay's.
struct BarkView {
  std::uint32_t id = 0;  // the core's, unique in the session
  ChrHandle speaker;     // the label's head, from the render feed
  std::string name;      // the feed's name for a persona's line; empty for a card's (labels carry no name, ER03 §3.2)
  std::string text;      // the line, at most 120 bytes
  BarkSurface surface = BarkSurface::Label;
  std::uint64_t deadline_ms = 0;  // its event's time plus the type's expiry
  std::uint64_t epoch = 0;        // the input epoch it was admitted in
  std::uint32_t hold_ms = 0;      // the label's hold: clamp(1.0 s + 0.06 s a character, 1.8 s, 3.5 s)
  bool shown = false;             // BarkShown came back: it holds its full time

  bool operator==(const BarkView&) const = default;
};

// Why the overlay dropped a line it never showed.
enum class BarkDrop : std::uint8_t {
  Late,       // its first frame would come after its deadline
  Offscreen,  // its speaker is off screen beyond the edge chevron's 12 m
};

// ---- What the core publishes after each step (C6) ----

struct UiModel {
  std::optional<PageView> page;  // the lower third (or the strip's page), or nothing
  ChatBox chat;
  std::optional<TalkHint> hint;
  // The partner's or the hint's target's, while what they can be asked is known and no talk of the game's own is up.
  std::optional<PersonMenu> person;
  // The toasts up now, oldest first: the core keeps NPC §10.5's policy (at most two, six seconds each, the queue, the
  // rate limit, held during a boss fight), so a surface shows what is listed and lets go of what is no longer.
  std::vector<Toast> toasts;
  // The rollback choice, while it waits and the moment is safe (MEM §9.1); the surfaces hold input for it.
  std::optional<ChoicePanel> choice;
  // The own-initiative lines admitted and not yet let go, oldest first (v0.4).
  std::vector<BarkView> barks;

  bool operator==(const UiModel&) const = default;
};

// ---- What the surfaces send back (C7) ----

enum class OpenVia : std::uint8_t {
  TalkKey,   // the talk key (O94), on key-down
  PadChord,  // the pad's chord: D-pad Up, then View (GraceUI D204)
};

enum class CloseReason : std::uint8_t {
  Escape,     // Esc or the pad's B in the open box (NPC §5.7; WHY§461: none once the box has closed)
  FocusLost,  // the game's window lost focus (NPC §5.5)
  InputLost,  // GraceUI ended the hold: its watchdog (2 s without a frame), the player's exit, the hold lost (D77)
  Refused,    // request_input answered refused: `detail` names the holder; the box never opened
  NotNow,     // request_input answered not_now: `detail` is its reason; the box never opened
  Fault,      // the overlay's guard tripped (ffi_guard released input first)
  Shut,       // the model closed the box (danger, an ending): the overlay's answer, carrying its draft
  OpenPage,   // the box handed its input to GraceUI's menu on its settings' page (proposal 0012 §3.6; open_page, D375)
};

struct UiEvent {
  // The talk key or the chord went down (NPC §5.1): the core picks the target (NPC §5.2) and opens the box, the
  // conversation's or the call-out's (rule 6), or toasts.
  // It comes first and has no default member initializer, as Lifecycle's DataReady: the variant needs its default
  // constructor while this class is still being defined. The variant value-initialises it, so `via` is TalkKey.
  struct OpenChat {
    OpenVia via;

    friend bool operator==(const OpenChat&, const OpenChat&) = default;
  };
  // Enter with a line in the box (NPC §6.1, §6.3): the player's text as typed, which the core sanitizes and caps
  // (kLineMaxChars, kLineMaxBytes) before it commits it.
  struct Submit {
    std::string text;
    // Proposal 0012 §3.5: the persona the line was addressed to with `@` (its id, one of the box's `heard_keys`); none,
    // the rules' pick (O97). `text` holds the line without the `@Name` that named it. Its `{}` lets `Submit{text}` name
    // no addressee without a missing-initializer warning (clang-cl builds with /WX).
    std::string to{};
    // The box goes once the line is sent (chat.stay off, the default; the owner, 2026-12-25): the reply is read as
    // subtitles, and the talk key brings the box back. A line given back keeps it.
    bool leaves = false;

    friend bool operator==(const Submit&, const Submit&) = default;
  };
  // A Speech page's first frame drawn with non-zero opacity (NPC §8.7 item 1). `t_ms` is that frame's time on the
  // core's clock (T6's mono milliseconds); a duplicate is ignored.
  struct PageShown {
    PageId page;
    std::uint64_t t_ms = 0;

    friend bool operator==(const PageShown&, const PageShown&) = default;
  };
  // The box closed on the surfaces' side, or never opened.
  struct Close {
    CloseReason reason = CloseReason::Escape;
    std::string draft;   // what the input held, kept 60 s for its target (NPC §5.4); empty when it never opened
    std::string detail;  // Refused: the holder GraceUI named; NotNow: GraceUI's reason; empty otherwise

    friend bool operator==(const Close&, const Close&) = default;
  };
  // Tab while a page shows: end its hold, at least 300 ms after it showed (NPC §8.6). `page` is the page that showed
  // when Tab went down, so a skip never ends the page after it.
  struct Skip {
    PageId page;

    friend bool operator==(const Skip&, const Skip&) = default;
  };

  // The rollback choice's answer: Enter or A on a focused answer (there is no answer of EldenNet's own).
  struct Choose {
    std::uint32_t panel = 0;
    ChoiceAnswer answer = ChoiceAnswer::Forget;

    friend bool operator==(const Choose&, const Choose&) = default;
  };
  // The choice's panel closed with no answer (danger, a load, the player's exit) or never took input: the core asks
  // again at the next safe moment.
  struct ChoiceClosed {
    std::uint32_t panel = 0;
    CloseReason reason = CloseReason::InputLost;
    std::string detail;  // Refused: the holder GraceUI named; NotNow: GraceUI's reason

    friend bool operator==(const ChoiceClosed&, const ChoiceClosed&) = default;
  };

  // An own-initiative line's first frame drawn (NPC §9.4): `t_ms` that frame's time on the shared mono clock; a
  // duplicate is ignored (v0.4).
  struct BarkShown {
    std::uint32_t id = 0;
    std::uint64_t t_ms = 0;

    friend bool operator==(const BarkShown&, const BarkShown&) = default;
  };
  // A line the overlay dropped unshown (v0.4).
  struct BarkDropped {
    std::uint32_t id = 0;
    BarkDrop reason = BarkDrop::Late;

    friend bool operator==(const BarkDropped&, const BarkDropped&) = default;
  };

  // The line in the box changed under the player's hands: the overlay says so at most every 10 s, with nothing of what
  // was typed, so that a box being written in never closes as an idle one (NPC §5.7).
  struct Typing {
    friend bool operator==(const Typing&, const Typing&) = default;
  };

  // The goods on the screen beside somebody were put away (PersonMenu::open): by the player, or by what took the
  // screen's input from it, danger among that.
  struct PutAway {
    friend bool operator==(const PutAway&, const PutAway&) = default;
  };

  // "Buy" on a good of the open ones (PersonMenu::open), by its row's number: the game's own page opens for it, and it
  // is bought there where PersonMenu::buys says so.
  struct Buy {
    std::uint32_t ware = 0;

    friend bool operator==(const Buy&, const Buy&) = default;
  };

  // An entry pressed on the screen beside somebody (PersonMenu), by its words: said to them as the box's own button
  // says it, the talk begun for it where none is open. No box comes with it (the owner, 2027-01-01).
  struct Ask {
    ChrHandle body;
    std::string words;

    friend bool operator==(const Ask&, const Ask&) = default;
  };

  // A default UiEvent is an OpenChat by the talk key, as a default Lifecycle is a DataReady.
  std::variant<OpenChat, Submit, PageShown, Close, Skip, Choose, ChoiceClosed, BarkShown, BarkDropped, Typing, PutAway,
               Buy, Ask>
      event;

  bool operator==(const UiEvent&) const = default;
};

// ---- Names: the JSON forms' words for each enum, in snake_case ----

const char* to_string(ConvState v);    // closed, open, awaiting, streaming, paging, held, ending
const char* to_string(PageKind v);     // speech, card, failure
const char* to_string(Surface v);      // lower_third, history_strip
const char* to_string(BoxView v);      // closed, open, strip
const char* to_string(HistoryLine::Who v);  // tarnished, npc
const char* to_string(HintVerb v);     // speak, answer, next, call_out
const char* to_string(ToastLevel v);   // info, warning, error
const char* to_string(OpenVia v);      // talk_key, pad_chord
const char* to_string(CloseReason v);  // escape, focus_lost, input_lost, refused, not_now, fault, shut, open_page
const char* to_string(ChoiceTone v);   // save, memory, undone, stage, note
const char* to_string(ChoiceAnswer v);  // forget, keep, new_character
const char* to_string(BarkSurface v);   // label, feed
const char* to_string(BarkDrop v);      // late, offscreen

// ---- JSON forms (ui_json.cpp) ----
//
// As the model client's messages (llm.hpp): every field under its own name, an absent optional as null; read strictly,
// with a field left out keeping its default and anything else refused with ProtoError, naming the path and the
// problem. A UiModel and a UiEvent also carry "version", which must be there and be kUiVersion; a UiEvent holds
// exactly one of "open_chat", "submit", "page_shown", "close", "skip", "choose", "choice_closed", "bark_shown",
// "bark_dropped" and "typing". A handle is an integer.
//
//   {"version": 1, "page_shown": {"page": {"conv": 3, "reply": 2, "index": 0}, "t_ms": 81234}}

void to_json(nlohmann::json& j, ConvState v);
void from_json(const nlohmann::json& j, ConvState& v);
void to_json(nlohmann::json& j, PageKind v);
void from_json(const nlohmann::json& j, PageKind& v);
void to_json(nlohmann::json& j, Surface v);
void from_json(const nlohmann::json& j, Surface& v);
void to_json(nlohmann::json& j, BoxView v);
void from_json(const nlohmann::json& j, BoxView& v);
void to_json(nlohmann::json& j, HistoryLine::Who v);
void from_json(const nlohmann::json& j, HistoryLine::Who& v);
void to_json(nlohmann::json& j, HintVerb v);
void from_json(const nlohmann::json& j, HintVerb& v);
void to_json(nlohmann::json& j, ToastLevel v);
void from_json(const nlohmann::json& j, ToastLevel& v);
void to_json(nlohmann::json& j, OpenVia v);
void from_json(const nlohmann::json& j, OpenVia& v);
void to_json(nlohmann::json& j, CloseReason v);
void from_json(const nlohmann::json& j, CloseReason& v);
void to_json(nlohmann::json& j, ChoiceTone v);
void from_json(const nlohmann::json& j, ChoiceTone& v);
void to_json(nlohmann::json& j, ChoiceAnswer v);
void from_json(const nlohmann::json& j, ChoiceAnswer& v);
void to_json(nlohmann::json& j, BarkSurface v);
void from_json(const nlohmann::json& j, BarkSurface& v);
void to_json(nlohmann::json& j, BarkDrop v);
void from_json(const nlohmann::json& j, BarkDrop& v);

void to_json(nlohmann::json& j, const PageId& v);
void from_json(const nlohmann::json& j, PageId& v);
void to_json(nlohmann::json& j, const PageView& v);
void from_json(const nlohmann::json& j, PageView& v);
void to_json(nlohmann::json& j, const HistoryLine& v);
void from_json(const nlohmann::json& j, HistoryLine& v);
void to_json(nlohmann::json& j, const ChatBox& v);
void from_json(const nlohmann::json& j, ChatBox& v);
void to_json(nlohmann::json& j, const TalkHint& v);
void from_json(const nlohmann::json& j, TalkHint& v);
void to_json(nlohmann::json& j, const Toast& v);
void from_json(const nlohmann::json& j, Toast& v);
void to_json(nlohmann::json& j, const ChoiceBullet& v);
void from_json(const nlohmann::json& j, ChoiceBullet& v);
void to_json(nlohmann::json& j, const ChoicePanel& v);
void from_json(const nlohmann::json& j, ChoicePanel& v);
void to_json(nlohmann::json& j, const BarkView& v);
void from_json(const nlohmann::json& j, BarkView& v);
void to_json(nlohmann::json& j, const UiModel& v);
void from_json(const nlohmann::json& j, UiModel& v);
void to_json(nlohmann::json& j, const UiEvent::OpenChat& v);
void from_json(const nlohmann::json& j, UiEvent::OpenChat& v);
void to_json(nlohmann::json& j, const UiEvent::Submit& v);
void from_json(const nlohmann::json& j, UiEvent::Submit& v);
void to_json(nlohmann::json& j, const UiEvent::PageShown& v);
void from_json(const nlohmann::json& j, UiEvent::PageShown& v);
void to_json(nlohmann::json& j, const UiEvent::Close& v);
void from_json(const nlohmann::json& j, UiEvent::Close& v);
void to_json(nlohmann::json& j, const UiEvent::Skip& v);
void from_json(const nlohmann::json& j, UiEvent::Skip& v);
void to_json(nlohmann::json& j, const UiEvent::Choose& v);
void from_json(const nlohmann::json& j, UiEvent::Choose& v);
void to_json(nlohmann::json& j, const UiEvent::ChoiceClosed& v);
void from_json(const nlohmann::json& j, UiEvent::ChoiceClosed& v);
void to_json(nlohmann::json& j, const UiEvent::BarkShown& v);
void from_json(const nlohmann::json& j, UiEvent::BarkShown& v);
void to_json(nlohmann::json& j, const UiEvent::BarkDropped& v);
void from_json(const nlohmann::json& j, UiEvent::BarkDropped& v);
void to_json(nlohmann::json& j, const UiEvent::Typing& v);
void from_json(const nlohmann::json& j, UiEvent::Typing& v);
void to_json(nlohmann::json& j, const UiEvent::PutAway& v);
void from_json(const nlohmann::json& j, UiEvent::PutAway& v);
void to_json(nlohmann::json& j, const UiEvent::Buy& v);
void from_json(const nlohmann::json& j, UiEvent::Buy& v);
void to_json(nlohmann::json& j, const UiEvent::Ask& v);
void from_json(const nlohmann::json& j, UiEvent::Ask& v);
void to_json(nlohmann::json& j, const UiEvent& v);
void from_json(const nlohmann::json& j, UiEvent& v);

}  // namespace en::proto
