// The conversation's state machine (conversation.hpp; NPC §5, §6, §8.4, §8.7, §10.5; DESIGN §8, §11.1, §11.2).
#include "en/core/conversation.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <deque>
#include <iterator>
#include <map>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>

#include "en/core/addressee.hpp"
#include "en/core/companions.hpp"
#include "en/core/courtesy.hpp"
#include "en/core/facts.hpp"
#include "en/core/here.hpp"  // weapon_shown
#include "en/core/lived.hpp"
#include "en/core/own_harm.hpp"
#include "en/core/said_again.hpp"
#include "en/core/speech_lint.hpp"   // DeflectionRing
#include "en/core/speech_pager.hpp"  // reply_words
#include "en/core/toasts.hpp"
#include "en/core/voiced.hpp"
#include "en/core/witnessed.hpp"  // aged_line

namespace en::core {

namespace {

using T = ConversationTimes;
constexpr Mono kStruckMs = 8000;  // the "you, now" line's fight: struck in the last 8 s (NPC §7.3)

// ---- Words a player reads (our own; DESIGN §2.7's where it has them). Drafts until the owner approves them. ----
constexpr std::string_view kNothingToSay = "They have nothing to say to you.";
constexpr std::string_view kNoOneHears = "No one is near enough to hear you.";
constexpr std::string_view kLineKept = "Not sent: your line waits in the chat box.";
constexpr std::string_view kTimedOut = "No answer: provider timed out";
constexpr std::string_view kKeyRejected = "API key rejected: paste it again on AI › Models and servers";
constexpr std::string_view kRateLimited = "Provider rate limit, try again shortly";
constexpr std::string_view kProviderFailed = "No answer: the provider failed";
constexpr std::string_view kRequestRefused = "No answer: request refused, see AI › Models and servers";
constexpr std::string_view kNoPrompt = "No answer: the conversation's prompt could not be made";
constexpr std::string_view kNoModel = "No answer: no model is ready";
constexpr std::string_view kInputBusy = "Chat cannot take the keyboard just now.";
// A refused box names the holder by the id GraceUI gives (its own menu: "graceui"), and a not-now one its reason
// (WHY§442); anything else is told in the generic words above.
constexpr std::string_view kInputMenu = "Chat cannot take the keyboard: GraceUI's menu has the controls.";
constexpr std::string_view kInputModBefore = "Chat cannot take the keyboard: another mod (";
constexpr std::string_view kInputModAfter = ") has the controls.";
constexpr std::string_view kInputMod = "Chat cannot take the keyboard: another mod has the controls.";
constexpr std::string_view kInputDanger = "Chat cannot take the keyboard: danger is near.";
constexpr std::string_view kInputLoading = "Chat cannot take the keyboard while the game loads.";
constexpr std::string_view kInputGameMenu = "Chat cannot take the keyboard while a game menu is open.";
constexpr std::string_view kDegraded = "Conversation paused: part of the game EldenNet reads stopped working.";
constexpr std::string_view kOutOfSight =
    "The talk ends here: EldenNet can't read the game just now. Anything you typed is kept for a minute.";
constexpr std::string_view kEllipsis = "\xE2\x80\xA6";  // the "…" page and card

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// A mod's id as GraceUI checks it at connect (3 to 32 of a-z, 0-9 and '-'): only such an id is ever put in a toast.
bool is_mod_id(std::string_view id) {
  if (id.size() < 3 || id.size() > 32) return false;
  return std::all_of(id.begin(), id.end(),
                     [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

}  // namespace

std::string input_refusal(proto::CloseReason why, std::string_view detail) {
  if (why == proto::CloseReason::Refused) {
    if (detail == "graceui") return std::string(kInputMenu);
    if (detail == "eldennet") return std::string(kInputBusy);  // EldenNet's own: nothing to name
    if (!is_mod_id(detail)) return std::string(kInputMod);
    std::string text(kInputModBefore);
    text.append(detail).append(kInputModAfter);
    return text;
  }
  if (detail == "danger") return std::string(kInputDanger);
  if (detail == "loading") return std::string(kInputLoading);
  if (detail == "game_menu") return std::string(kInputGameMenu);
  return std::string(kInputBusy);
}

std::string clean_line(std::string_view typed, std::size_t max_chars, std::size_t max_bytes) {
  std::string out;
  out.reserve(std::min(typed.size(), max_bytes));
  std::size_t chars = 0;
  bool space = false;
  for (std::size_t i = 0; i < typed.size();) {
    const auto c = static_cast<unsigned char>(typed[i]);
    std::size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
    if (len == 0 || i + len > typed.size()) {  // a broken byte: dropped
      ++i;
      continue;
    }
    bool valid = true;
    for (std::size_t k = 1; k < len; ++k) valid = valid && (static_cast<unsigned char>(typed[i + k]) & 0xC0) == 0x80;
    if (!valid) {
      ++i;
      continue;
    }
    const bool control = (len == 1 && (c < 0x20 || c == 0x7F)) ||
                         (len == 2 && c == 0xC2 && static_cast<unsigned char>(typed[i + 1]) < 0xA0);
    const bool blank = len == 1 && is_space(static_cast<char>(c));
    if (blank || control) {
      space = !out.empty();
      i += len;
      continue;
    }
    const std::size_t extra = space ? 1 : 0;
    if (chars + extra + 1 > max_chars || out.size() + extra + len > max_bytes) break;
    if (space) {
      out += ' ';
      ++chars;
      space = false;
    }
    out.append(typed.substr(i, len));
    ++chars;
    i += len;
  }
  return out;
}

std::string_view to_string(AgainNote::What w) noexcept {
  switch (w) {
    case AgainNote::What::Asked: return "asked";
    case AgainNote::What::Anew: return "anew";
    case AgainNote::What::LeftOut: return "left_out";
    case AgainNote::What::Kept: return "kept";
  }
  return "";
}

namespace {

bool group_ok(const proto::WorldSnapshot& s, proto::Group g) {
  return s.health.of(g).state == proto::GroupState::Ok;
}

struct Candidate {
  std::size_t chr = 0;  // index in the snapshot's chars
  Binding binding;
};

struct Tail {
  proto::PageView view;  // a page of a reply that is no longer the current one
  std::string unsaid;    // what of it is committed once it shows
  bool first = false;    // the reply's first words: its NpcSaid
  std::optional<Mono> shown_at;
  Mono stay_ms = 0;      // how long it stays from its first visible frame
  Mono created = 0;
  std::unique_ptr<Voiced> voiced;  // what of the reply is still being said (SN09 V3), and the page's part of it
  Voiced::Share share;
};

// Fewer words than this are no thought by themselves: a reply left with them gets back some of what was said before.
constexpr std::size_t kThoughtWords = 5;

struct ReplyRun {
  proto::ReplyId id = 0;
  proto::RequestId request = 0;
  bool live = false;
  Mono submitted = 0;  // the line's Submit: the 20 s total, shared with the regeneration
  Mono waited_to = 0;  // its first page was there and waited for the player's own line to end, last so then
  bool regenerated = false;
  std::optional<HardList> reminder;
  bool plainly = false;  // the second try after a Recall line with no answer: it isn't asked for again
  // What the persona has said to them before, as this reply's prompt shows it (said_again.hpp); empty where the newest
  // line asks to hear something once more. And the sentences left out of this try for saying it again all the same,
  // with the words of those that were not.
  std::vector<Turn> own_said;
  std::vector<Sentence> held;
  std::size_t kept_words = 0;
  bool repeated = false;  // the first try said again what was said before: block 11 tells the second so
  std::shared_ptr<const LightKeys> light;  // the light check's keys this request's prompt left (O224); none: unchecked
  std::unique_ptr<SentenceStream> stream;
  std::unique_ptr<ReplyLint> lint;
  std::unique_ptr<ReplyPager> pager;
  bool sentences_done = false;  // the pager was told no sentence follows
  bool kept_any = false;        // a sentence went into the pager
  bool recall_noted = false;    // this request's Recall line went to the calls' record (O181)
  std::vector<Page> pages;      // sealed, by index
  std::optional<std::uint8_t> on_screen;
  Mono published_at = 0;
  std::optional<Mono> shown_at;  // the on-screen page's PageShown
  std::uint8_t acked = 0;        // pages shown
  std::size_t said = 0;          // how much of its text is committed (solid): the pages shown, or all an open box shows
  std::unique_ptr<Voiced> voiced;  // the reply said aloud beside its pages; none for one without a voice
  std::optional<Passage> passage;  // the game's own lines it was given to tell (proposal 0017), its regeneration too
  std::uint8_t commits = 0;
};

enum class Hold : std::uint8_t { None, Native, Hidden };

struct Active {
  proto::ConvId id = 0;
  std::size_t persona = 0;
  std::string persona_id;
  std::string name;
  proto::ChrHandle handle;
  bool box_open = false;
  bool gone = false;  // the box went with the line sent from it (chat.stay off), and has not come back since
  bool spoke_up = false;  // begun by a line sent from a box with nobody in it (Free): no one had been addressed
  float leave_m = ConversationTimes::kWalkAwayM;  // this far off they part: more for one spoken to from afar
  std::optional<proto::ChrHandle> aim;  // whom the talk key would have spoken to as it went, for its next press
  std::string box_draft;
  std::optional<std::string> queued;
  std::optional<ReplyRun> reply;
  std::optional<Tail> tail;
  std::optional<Mono> failure_until;
  proto::ReplyId failure_reply = 0;  // the reply the "…" page stands for: each failure a page of its own
  std::vector<Turn> turns;                  // committed, oldest first
  // Proposal 0012 §3.2: who hears the Tarnished besides the partner, in the order they came within hearing (never
  // by distance, so a name does not move under the pointer); and whether the partner hears.
  std::vector<std::size_t> hearing;
  bool partner_hears = true;
  LintTally tally;
  proto::ReplyId next_reply = 1;
  std::uint16_t player_lines = 0, committed = 0;
  Mono idle_from = 0;  // the last player line, the opening or the last typing; moved on by the time held
  std::optional<Mono> danger_since, far_since, missing_since;
  Hold hold = Hold::None;
  Mono held_since = 0;
  std::optional<Mono> native_ended_at;
  // S14.1.q: the gate closed on a gap alone, since this time. The reply to ask for again once it reopens (its request
  // was cancelled before a page showed), or the line whose pick was cancelled, for the header's target to answer then.
  std::optional<Mono> gap_since;
  bool gap_resend = false;
  std::optional<std::string> gap_line;
  std::optional<proto::Clock> gap_line_time;
  bool ending = false;  // after the current page
  EndReason end_reason = EndReason::Closed;
  bool esc_closed = false;  // Esc closed the box while a reply paces: end when it is done (NPC §5.7)
  std::optional<proto::ChrHandle> retarget;  // open on this one once ended
  std::optional<std::string> retarget_line;  // proposal 0012 §3.5: the line `@` addressed to it, sent at its opening
  std::optional<proto::Clock> retarget_time;  // a picked line's: the game's clock when it was sent (O218 (g))
  bool retarget_aloud = false;                // and it was said aloud then, for the pick it waited for (O277)
  // NPC §9.2 (O97): the addressee decision for a line sent with no one named, while it runs; the queued line's own
  // naming (sent to the header's target by name: no decision); and a line queued while a pick moved the box, which
  // the new box's input takes back.
  struct Picking {
    proto::RequestId request = 0;
    std::string line;
    Mono sent = 0;      // dispatch: C5's first page and the speaker card count from here
    Mono deadline = 0;  // the slot's first-token bound from dispatch: then the header's target answers
    std::string rule;   // the header's target's key
    std::optional<proto::Clock> time;  // the game's clock at the send: the row's time from the start, and the line's
    std::vector<std::pair<std::string, std::string>> keys;  // each option's key and persona id
  };
  std::optional<Picking> picking;
  bool queued_addressed = false;
  std::optional<std::string> retarget_draft;
  // Memory (MEM §12.6, §12.7, §12.13): the since-line, fixed at the first framed turn; each reply's cued item; what
  // the persona was shown (world items by id, "just now" lines by text) for the memory job; whether a frame was there.
  bool since_done = false;
  std::string since;
  std::vector<std::string> since_items;  // the affairs the since-line tells: newly learned, for the pick (0010 §2.2)
  std::map<proto::ReplyId, std::string> reply_cue;
  std::map<proto::ReplyId, std::vector<std::string>> reply_keys;  // what each reply's talk is about (O202)
  std::map<proto::ReplyId, std::vector<std::string>> reply_told;  // what its line asks of (TurnAsked::told)
  std::vector<std::string> settled;                               // those of the replies shown (MemoryBundle::settled)
  // The game's own lines in this talk (proposal 0017): what was given and told, and the last reply given some, with
  // its words as they came on screen.
  GameTelling telling;
  std::vector<std::uint32_t> told_lines;
  struct Given {
    proto::ReplyId reply = 0;
    Passage passage;
    std::string said;
  };
  std::optional<Given> given;
  std::vector<std::pair<std::string, std::string>> shown_items;  // item, certainty word ("cue" marks a cued item)
  std::vector<std::string> cued_items;
  std::vector<std::string> shown_lines;
  // The entries of the partner's own list that this talk has shown (O285), and those that the Tarnished has chosen: the
  // game's words, which no file of ours takes (kFromTheList stands in the store, the requests' notes name them).
  struct Title {
    std::string words;
    TalkRow::Leads leads = TalkRow::Leads::Unknown;
  };
  std::vector<Title> titles;
  std::vector<std::string> titles_said;
  GearSeen gear;  // what the Tarnished had on them, as the partner last saw it
  // Block 7's knowledge units shown in this conversation (proposal 0006 §5: by id, never by text): id, version and
  // certainty word; and the ids of the last reply's lines, which the next turn's selection reads (MEM §5.4).
  struct ShownUnit {
    std::string id;
    int version = -1;
    std::string certainty;
  };
  std::vector<ShownUnit> shown_units;
  std::vector<std::string> knowledge_last;
  // The memories the last replies brought back, by reply (O283), so that a talk keeps its thread; and the numbers of
  // what is being asked about now, for a reply that is asked for again.
  std::map<proto::ReplyId, std::vector<std::string>> reminded;
  TalkNumbers moment_numbers;
  // What the persona remembers of the Tarnished, for its file's memory criteria (proposal 0008 §3 rule 4): the four
  // counts as the store held them when the conversation opened, the same to its last line.
  Recall recall;
  bool framed = false;
};

// The chat box with nobody in it (O255; the owner, 2026-12-25): the talk key opens it wherever a talk could be had, and
// whom the line is for is settled once it is sent, among those who hear it then.
struct Free {
  proto::ConvId id = 0;  // the box's number, and the conversation's its line begins
  std::string box_draft;
  std::vector<std::size_t> hearing;  // as Active's
  Mono since = 0;
};

struct Grace {
  proto::ConvId conv = 0;
  proto::ReplyId reply = 0;
  std::string persona;
  std::uint8_t index = 0;
  bool first = false;  // the reply's first words: its NpcSaid
  std::string text;    // what of the page is not committed yet
  Mono until = 0;
  std::string cue;                // the reply's cued item, carried by its NpcSaid
  std::vector<std::string> keys;  // the reply's turn keys, carried by its NpcSaid (O202)
};

struct KeptDraft {
  std::string persona;
  std::string text;
  Mono until = 0;
  // At its head, what no box holds: lines that were sent and never went (keep_waiting), and a text from before a talk
  // that a line began, whose box never showed it (unshown). `line`: one that was sent is among it.
  std::string sent;
  bool line = false;
};

}  // namespace

struct Conversation::Impl {
  explicit Impl(const SpeechParts& p) : parts(p) {}

  const SpeechParts& parts;
  proto::RequestId next_request = kConversationRequests;
  // The decision calls sent and not ended yet (ARCH §11.8), for their rows; the oldest go first if a gate dropped some.
  static constexpr std::size_t kDecisionCallsKept = 16;
  std::deque<proto::RequestId> decision_calls;
  proto::ConvId next_conv = 1;
  std::uint64_t epoch = 0;
  VoiceBook voices;  // the replies' voices, each ended once its reply is gone
  std::optional<Mono> quiet_until;
  Toasts toasts;
  std::vector<KeptDraft> drafts;
  std::vector<Active::Title> past_titles;       // the last talk's Active::titles
  std::map<std::string, DeflectionRing> rings;  // each persona's deflections, least recently used first (§8.4)
  std::optional<std::pair<std::string, Mono>> shut_for;  // the persona a Close{Shut} after an end belongs to

  // What the snapshots showed.
  Surroundings around;
  std::optional<Mono> native_free_since;
  std::optional<Mono> native_ended_at;  // the first step free of native talk while the offer is awaited
  bool awaiting_offer = false;          // a native talk was seen where the build reads the offer
  std::optional<proto::ChrHandle> native_by;  // Surroundings::native_by, kept while the talk lasts
  std::optional<Mono> offered_at;             // the last step the game offered an act with somebody
  bool offer_gone = false;              // the offer was absent at some step since that talk began
  std::unordered_map<std::uint64_t, Mono> approached_at;
  std::unordered_map<std::uint64_t, Mono> attacked_at;
  std::optional<std::uint32_t> last_hp;
  bool hp_dropped = false;
  bool locked = false;                // the Tarnished locked on to a target, in the newest snapshot
  std::optional<Mono> blow_at;        // when health was last seen to drop
  bool danger = false;                // Conversation::danger
  std::vector<Candidate> candidates;  // valid for the newest snapshot
  std::optional<proto::ChrHandle> best, stable;
  Mono best_since = 0;

  std::optional<Active> conv;
  std::optional<Free> free;  // never beside a conversation
  // Whom the Tarnished last spoke with, and when they parted: a line sent to nobody may go on with them.
  struct Parted {
    std::string persona;
    Mono at = 0;
  };
  std::optional<Parted> parted;
  // How the line on its way found its listener (Commit::chosen), kept while the box moves to another with it.
  struct Chosen {
    std::string_view how;
    std::size_t of = 0;
  };
  Chosen chosen;
  // The player's own line said aloud (O277, proposal 0022 §5): from the moment it is sent, whoever is to answer. It is a
  // page of its own that nobody sees; the answer's first page waits for its end.
  struct Mine {
    Mono since = 0;
    Voiced::Share share;
    std::unique_ptr<Voiced> voiced;
  };
  std::optional<Mine> mine;
  // Proposal 0012 §3.5: the last line given back to the box, its addressee no longer hearing, by serial.
  std::uint32_t returned = 0;
  std::string returned_text, returned_note;
  std::vector<Grace> grace;
  // Proposal 0012 §3.3: the playthrough's history, every conversation's committed lines, oldest first, the newest 200;
  // a playthrough's start empties it. A reply's line is kept from its first page; the box leaves it out while a page
  // of it is up, so it joins when its pages end.
  struct Said {
    proto::HistoryLine line;
    std::string persona;  // whom it was with, by id
    proto::ConvId conv = 0;
    proto::ReplyId reply = 0;  // a reply's line; 0 for the Tarnished's and rule 0's
  };
  static constexpr std::size_t kHistoryCap = 200;
  std::deque<Said> history;
  std::optional<std::uint64_t> cast_hash;  // the content the candidates and the conversation were read from

  bool calm = false;  // the last step's moment (Conversation::calm)

  // The step's.
  const ConversationInput* in = nullptr;
  ConversationOutput* out = nullptr;
  Mono now = 0;

  // ---- The world ----

  [[nodiscard]] const proto::WorldSnapshot* snap() const { return in->world.snapshot; }
  [[nodiscard]] const Directory* cast() const { return in->world.cast; }

  bool hostile(const proto::Chr& c) const { return in->world.hostile && in->world.hostile(c); }

  void observe(const proto::WorldSnapshot& s) {
    Surroundings w;
    const proto::ChrHandle player = s.player ? s.player->handle : proto::ChrHandle{};
    if (s.player) {
      w.player_dead = s.player->dead;
      w.riding = s.player->riding;
      w.sheltered = s.player->roundtable;
      hp_dropped = last_hp && s.player->hp.cur < *last_hp;
      last_hp = s.player->hp.cur;
      locked = s.player->locked_on.has_value();
    } else {
      hp_dropped = false;
      last_hp.reset();
      locked = false;
    }
    w.boss = s.boss.active;
    w.caps_combat = group_ok(s, proto::Group::Combat);
    w.camera = group_ok(s, proto::Group::Camera);
    w.menu = s.ui.hud != proto::HudState::Default;
    w.banner = s.ui.banner.has_value();
    w.native = s.ui.hud == proto::HudState::PopupMenu || s.ui.talk_cam || s.ui.popup_talk_id.has_value() ||
               s.ui.talk_speaker.has_value() || s.ui.subtitle;  // the game's talk record, as Augur's world reads it
    if (!w.native) {
      native_by.reset();
    } else if (in->world.observer && s.ui.talk_speaker) {
      native_by = s.ui.talk_speaker;
    }
    w.native_by = native_by;
    // A line alone: no pop-up, no talk camera, no menu. While our box holds the keyboard, nobody asked for it.
    w.native_called = in->world.observer && w.native && s.ui.hud == proto::HudState::Default && !s.ui.talk_cam &&
                      !s.ui.popup_talk_id;
    // Such a line, called out by one beyond the design's 8 m, keeps the key from nobody at hand (NPC §5.8).
    w.native_near = w.native && !(w.native_called && native_by && beyond_reach(*native_by));
    w.hud_off = s.ui.hud == proto::HudState::HideAll && s.ui.talk_window != true;
    w.hidden = s.ui.hud == proto::HudState::HideAll || s.ui.hud == proto::HudState::Unknown || s.ui.banner.has_value();
    w.caps_conversation = true;
    if (const FlagState* fs = in->world.flags; fs != nullptr && fs->region) {  // O219's guard
      w.region = *fs->region;
      w.beside = fs->beside;
    }
    for (const proto::Group g : {proto::Group::Session, proto::Group::World, proto::Group::Player, proto::Group::Flags,
                                 proto::Group::Ui, proto::Group::Place, proto::Group::Params}) {
      w.caps_conversation = w.caps_conversation && group_ok(s, g);
    }
    for (const proto::Group g : {proto::Group::Flags, proto::Group::Ui, proto::Group::Params}) {
      w.degraded = w.degraded || s.health.of(g).state == proto::GroupState::Tripped;
    }
    for (const proto::Chr& c : s.chars) {
      if (c.dead || c.off == true || !hostile(c)) continue;
      w.hostile_m = std::min(w.hostile_m, c.dist_m);
      const bool engaged = (c.last_hit_by && *c.last_hit_by == player) ||
                           (s.player && s.player->last_hit_by && *s.player->last_hit_by == c.handle);
      if (engaged) w.engaged_hostile_m = std::min(w.engaged_hostile_m, c.dist_m);
    }
    around = w;
    // The observer, failing closed (§5.8): free of native talk since when. Where the build reads the game's offer, a
    // talk is over only when the offer comes back (WHY§1340): the record rests when the lines end, the NPC's own menu
    // follows, and the offer returns once the player may act again (1.3 to 2.2 s after the rest in round 34). The
    // offer must have been gone at some step since the talk began; if it has not come back within kOfferWaitMs (the
    // Tarnished walked off, or no one is at hand), the talk counts as over then.
    // Once S3's observer has passed, a line nobody asked for, called out with no offer at hand or with the offer up
    // all through it, has no such rest: only a talk that took an offer away waits for it.
    const bool offer_read = s.ui.offer_shown.has_value();
    const bool offered = s.ui.offer_kind.has_value();
    const bool asked = !in->world.observer || (offered_at && now - *offered_at <= T::kOfferBeforeMs);
    if (offered) offered_at = now;
    if (w.native_near) {
      native_free_since.reset();
      native_ended_at.reset();
      if (!awaiting_offer) {
        awaiting_offer = offer_read && asked;
        offer_gone = false;
      }
      offer_gone = offer_gone || !offered;
    } else if (awaiting_offer) {
      if (!native_ended_at) native_ended_at = now;
      offer_gone = offer_gone || !offered;
      const bool stayed = in->world.observer && !offer_gone;
      if (!offer_read || stayed || (offer_gone && offered) || now - *native_ended_at >= T::kOfferWaitMs) {
        awaiting_offer = false;
        native_free_since = now;
      }
    } else if (!native_free_since) {
      native_free_since = now;
    }
    // The personas present, when each came within reach, and when the Tarnished last struck each.
    candidates.clear();
    std::unordered_map<std::uint64_t, Mono> approached;
    if (cast() != nullptr) {
      for (std::size_t i = 0; i < s.chars.size(); ++i) {
        const proto::Chr& c = s.chars[i];
        if ((s.player && c.handle == player) || c.off == true) continue;
        const auto b = cast()->index().resolve(c);
        if (!b) continue;
        candidates.push_back(Candidate{i, *b});
        if (c.dist_m <= T::kReachM) {
          const auto it = approached_at.find(c.handle.raw);
          approached.emplace(c.handle.raw, it != approached_at.end() ? it->second : now);
        }
        if (s.player && c.last_hit_by && *c.last_hit_by == player) attacked_at[c.handle.raw] = now;
      }
    }
    std::erase_if(attacked_at, [&](const auto& kv) { return now - kv.second >= T::kAttackedMs; });
    approached_at = std::move(approached);
    // The hint's target: a new best leads for 500 ms before it replaces another (§5.1).
    const auto b = choose(s);
    if (b != best) {
      best = b;
      best_since = now;
    }
    if (!best || !stable || now - best_since >= T::kHintLeadMs) stable = best;
  }

  void refresh_flags() {
    around.active = in->world.speech && in->world.in_world && !in->world.dormant;
    around.combat = in->world.combat;
  }

  [[nodiscard]] const proto::Chr* chr_of(proto::ChrHandle h) const {
    if (snap() == nullptr) return nullptr;
    for (const proto::Chr& c : snap()->chars) {
      if (c.handle == h) return &c;
    }
    return nullptr;
  }

  [[nodiscard]] const Candidate* candidate_of(proto::ChrHandle h) const {
    if (snap() == nullptr) return nullptr;
    for (const Candidate& c : candidates) {
      if (c.chr < snap()->chars.size() && snap()->chars[c.chr].handle == h) return &c;
    }
    return nullptr;
  }

  // Where a companion with no body is (O242; companions.hpp); none for a candidate the game has a character for.
  [[nodiscard]] std::optional<Presence::By> presence_of(const Candidate& c) const {
    if (!companion_of(snap()->chars[c.chr].handle)) return std::nullopt;
    const std::optional<Presence>& p = cast()->persona(c.binding.persona).presence;
    return p ? std::optional<Presence::By>(p->by) : std::nullopt;
  }

  // Whom the Tarnished would speak to where they stand: a person first, then a companion at a lit grace by the same
  // reach (O242). One who travels with them is never here: the talk key comes to them last (key_target).
  [[nodiscard]] std::optional<proto::ChrHandle> choose(const proto::WorldSnapshot& s) const {
    if (const auto person = choose(s, std::nullopt)) return person;
    return choose(s, Presence::By::Grace);
  }

  // NPC §5.2, rules 3 to 5 with the game's offer between 3 and 4 (rule 0 is `answerable`, v0.4 slice 4; 1 and 2 wait
  // for S3's observer; 6, the call-out, for v0.6), among those there by `by` (none: those with a body).
  [[nodiscard]] std::optional<proto::ChrHandle> choose(const proto::WorldSnapshot& s,
                                                       std::optional<Presence::By> by) const {
    const auto eligible = [&](const Candidate& c) {
      return c.binding.form != "summon" && !s.chars[c.chr].dead && presence_of(c) == by;
    };
    const auto among = [&](proto::ChrHandle h) -> std::optional<proto::ChrHandle> {
      for (const Candidate& c : candidates) {
        if (eligible(c) && s.chars[c.chr].handle == h) return h;
      }
      return std::nullopt;
    };
    if (s.player && s.player->locked_on) {
      if (const auto h = among(*s.player->locked_on)) return h;
    }
    // Rule 3a (WHY§1350): the character the game's own offer to act is with, while the offer is on screen or its
    // showing was not read: the talk key speaks to whom the game's prompt is at.
    if (s.ui.offer_at_hand && s.ui.offer_shown.value_or(true)) {
      if (const auto h = among(*s.ui.offer_at_hand)) return h;
    }
    if (around.camera) {
      std::optional<proto::ChrHandle> pick;
      float score = 0;
      for (const Candidate& c : candidates) {
        const proto::Chr& ch = s.chars[c.chr];
        if (!eligible(c) || !std::isfinite(ch.bearing_deg)) continue;
        const float angle = std::fabs(ch.bearing_deg);
        if (angle > T::kConeDeg || ch.dist_m > T::kReachM) continue;
        const float sc = angle / T::kConeDeg + ch.dist_m / T::kReachM;
        if (!pick || sc < score || (sc == score && ch.handle < *pick)) {
          pick = ch.handle;
          score = sc;
        }
      }
      if (pick) return pick;
    }
    const float reach = around.sheltered ? T::kReachM : T::kNearestM;
    std::optional<proto::ChrHandle> pick;
    float dist = 0;
    for (const Candidate& c : candidates) {
      const proto::Chr& ch = s.chars[c.chr];
      if (!eligible(c) || ch.dist_m > reach) continue;
      if (!pick || ch.dist_m < dist || (ch.dist_m == dist && ch.handle < *pick)) {
        pick = ch.handle;
        dist = ch.dist_m;
      }
    }
    return pick;
  }

  [[nodiscard]] std::size_t stage_of(std::size_t persona) const {
    if (const KnowledgeView* k = in->world.knowledge; k != nullptr && persona < k->personas.size()) {
      return k->personas[persona].stage;  // the catalogue's flags, in three values (knowledge.hpp; NPC §3.2)
    }
    if (cast() == nullptr || in->world.predicates == nullptr) return 0;
    return cast()->active_stage(persona, *in->world.predicates, in->world.facts);
  }

  [[nodiscard]] bool allows(std::size_t persona, Allow key) const {
    return !in->world.allows || in->world.allows(persona, key);
  }

  [[nodiscard]] PartnerFacts facts_of(const Candidate& c) const {
    PartnerFacts f;
    f.persona = &cast()->persona(c.binding.persona);
    f.stage = stage_of(c.binding.persona);
    if (const KnowledgeView* k = in->world.knowledge; k != nullptr && c.binding.persona < k->personas.size()) {
      f.unread = k->personas[c.binding.persona].unread;
    }
    f.chr = &snap()->chars[c.chr];
    f.summon = c.binding.form == "summon";
    f.hostile = hostile(*f.chr);
    f.companion = companion_of(f.chr->handle).has_value();
    f.muted = !allows(c.binding.persona, Allow::Dialogue);
    for (const proto::BossBar& bar : snap()->boss.bars) f.holds_boss_bar = f.holds_boss_bar || bar.handle == f.chr->handle;
    if (const auto it = attacked_at.find(f.chr->handle.raw); it != attacked_at.end()) f.attacked_at = it->second;
    return f;
  }

  // Farther off than native talk counts for the key. The snapshot lists the nearest, and nobody past some 40 m: one it
  // doesn't list stands beyond them, unless the list was cut short within those 8 m, or wasn't read.
  [[nodiscard]] bool beyond_reach(proto::ChrHandle h) const {
    const auto& chars = snap()->chars;
    for (const proto::Chr& c : chars) {
      if (c.handle == h) return c.dist_m > T::kNativeKeyM;
    }
    if (!group_ok(*snap(), proto::Group::World) || snap()->health.of(proto::Group::World).faults > 0) return false;
    return chars.size() < T::kListWhole || chars[chars.size() - 1].dist_m > T::kNativeKeyM;
  }

  // What of the observer's asks nothing of anybody in particular: a box with nobody in it waits for it too.
  [[nodiscard]] std::string_view talk_holds() const {
    if (snap() == nullptr || snap()->ui.hud != proto::HudState::Default) return "hud";
    const Mono rest = in->world.observer ? T::kTalkRestMs : T::kObserverMs;
    if (!native_free_since || now - *native_free_since < rest) return "talk_rest";
    return {};
  }

  // The observer (DESIGN §8.7, NPC §5.8): the HUD at Default and no talk of the game's own. Before S3 it fails closed:
  // 3 s free of the pop-up and the talk camera, and 3 s since the persona came within reach (time for a greeting without
  // a menu to play). After it, the record tells of every line, so the talk need only have been over for a moment.
  [[nodiscard]] bool observer_allows(proto::ChrHandle h) const { return observer_holds(h).empty(); }
  // What holds it, as KeyNote names it; empty: nothing does.
  [[nodiscard]] std::string_view observer_holds(proto::ChrHandle h) const {
    if (const std::string_view holds = talk_holds(); !holds.empty() || in->world.observer) return holds;
    const auto it = approached_at.find(h.raw);
    if (it != approached_at.end()) return now - it->second >= T::kObserverMs ? std::string_view() : "just_met";
    // Someone who hears from farther off has not come near, and has no greeting of the game's to give (O255).
    const Candidate* c = candidate_of(h);
    return c != nullptr && snap()->chars[c->chr].dist_m > T::kReachM ? std::string_view() : "just_met";
  }

  // The press's word for the log (KeyNote), with whom it was for, or who stood nearest when it was for no one.
  void note_key(std::string_view what, const Candidate* c = nullptr) {
    KeyNote k{what, c != nullptr ? cast()->persona(c->binding.persona).id : std::string()};
    if (const PersonaRow* row = c != nullptr ? cast()->pack().row(k.who) : nullptr; row != nullptr && row->own) {
      k.who = "own";
      if (snap() != nullptr && c->chr < snap()->chars.size()) {
        const proto::Chr& ch = snap()->chars[c->chr];
        k.row = ch.param, k.model = ch.model, k.m = ch.dist_m;
      }
    }
    if (c == nullptr && snap() != nullptr) {
      const proto::Chr* near = nullptr;
      for (const proto::Chr& ch : snap()->chars) {
        if (ch.dead || ch.off == true || (snap()->player && ch.handle == snap()->player->handle)) continue;
        if (near == nullptr || ch.dist_m < near->dist_m) near = &ch;
      }
      if (near != nullptr) k.row = near->param, k.model = near->model, k.m = near->dist_m;
    }
    out->key = std::move(k);
  }

  [[nodiscard]] bool would_open(const Candidate& c) const {
    return !conversable(facts_of(c), around, now) && !safe_context(around) && observer_allows(snap()->chars[c.chr].handle);
  }

  // ---- News (MEM §12.6, §12.7, §12.13) ----

  // The since-line (fixed at the conversation's first framed turn) and this reply's cue, from what the store holds of
  // the persona; and what the reply's prompt shows of the world, for the memory job's `shown_context`.
  void news(DialogueContext& ctx, ReplyRun& r, const TarnishedBlock* block) {
    const KnowledgeView* k = in->world.knowledge;
    const Knowledge* model = in->world.world_model;
    const FlagState* fs = in->world.flags;
    const StorePath* st = in->world.store;
    if (k == nullptr || conv->persona >= k->personas.size()) return;
    const Grounding& g = k->personas[conv->persona];
    if (k->world.have_frame) conv->framed = true;
    for (const std::string& item : g.shown) {
      const auto known = std::find_if(g.known.begin(), g.known.end(), [&](const Known& x) { return x.item == item; });
      note_item(item, known != g.known.end() ? to_string(known->certainty) : "rumour");
    }
    for (const std::string& line : ctx.scene.just_now) note_line(line);
    if (st == nullptr || model == nullptr || fs == nullptr || !k->world.have_frame) return;
    NewsRecord rec;
    if (const auto f = st->facts().find(conv->persona_id); f != st->facts().end()) {
      for (const auto& [item, word] : fact_pairs(f->second, fact::kWorldSeen)) {
        const Certainty c = word == "fact" ? Certainty::Fact : word == "belief" ? Certainty::Belief : Certainty::Rumour;
        rec.seen.push_back(Seen{item, c});
      }
      rec.seen_pt = fact_number(f->second, fact::kWorldSeenPt);
      for (const auto& [item, pt] : fact_pairs(f->second, fact::kWorldCued)) {
        std::int64_t v = 0;
        std::from_chars(pt.data(), pt.data() + pt.size(), v);
        rec.cued.emplace_back(item, v);
      }
    }
    if (block != nullptr) {
      for (const auto& l : block->proved) {
        if (l.check_key.rfind("slew:", 0) == 0) rec.told_bosses.push_back(l.check_key.substr(5));
      }
    }
    rec.pt_now = snap() != nullptr && snap()->player ? static_cast<std::int64_t>(snap()->player->play_time_ms) : 0;
    rec.on = in->world.news && allows(conv->persona, Allow::News);
    rec.cooldown_ms = in->world.news_cooldown_ms;
    const Persona& p = cast()->persona(conv->persona);
    if (const auto aw = p.record.find("awareness"); aw != p.record.end() && aw->is_object()) {
      rec.temperament = aw->value("news", std::string("plain"));
    }
    if (!conv->since_done) {
      conv->since_done = true;
      conv->since = model->since_line(conv->persona, *fs, k->world, rec);
      if (!conv->since.empty()) {
        conv->since_items = model->since_items(conv->persona, *fs, k->world, rec);
        for (const std::string& item : conv->since_items) note_item(item, "rumour");
      }
    }
    ctx.since_line = conv->since;
    const std::optional<Cue> cue = model->cue(conv->persona, *fs, k->world, rec);
    if (!cue) return;
    ctx.cue_why = to_string(cue->why);
    ctx.cue_short = model->short_of(cue->item);
    conv->reply_cue[r.id] = cue->item;
    if (std::find(conv->cued_items.begin(), conv->cued_items.end(), cue->item) == conv->cued_items.end()) {
      conv->cued_items.push_back(cue->item);
    }
    // The item's own line in block 7 when block 5b does not show it (MEM §12.13).
    if (std::find(g.shown.begin(), g.shown.end(), cue->item) == g.shown.end()) {
      for (const KnownLine& l : model->known_lines(conv->persona, *fs, k->world, rec.seen)) {
        if (l.known.item != cue->item || l.line.empty()) continue;
        ctx.cue_line = l.line;
        ctx.cue_label = l.known.certainty == Certainty::Fact     ? "You know:"
                        : l.known.certainty == Certainty::Belief ? "You believe:"
                                                                 : "You have heard:";
      }
    }
  }

  // What the store holds the persona to have been told (MEM §12.7's world_seen): knows() reads it.
  [[nodiscard]] std::vector<Seen> seen_of() const {
    std::vector<Seen> seen;
    const StorePath* st = in->world.store;
    if (st == nullptr) return seen;
    if (const auto f = st->facts().find(conv->persona_id); f != st->facts().end()) {
      for (const auto& [item, word] : fact_pairs(f->second, fact::kWorldSeen)) {
        const Certainty c = word == "fact" ? Certainty::Fact : word == "belief" ? Certainty::Belief : Certainty::Rumour;
        seen.push_back(Seen{item, c});
      }
    }
    return seen;
  }

  // ---- Knowledge (MEM §5.4, §5.5; proposal 0006 §5) ----

  // Block 7's knowledge lines for this reply, and block 3's later truths: what is open for the persona at the flag
  // state (with no frame, what holds at every state), chosen by MEM §5.4 against the talk. The cue's own line takes
  // the first topic slot (MEM §12.13).
  struct KnowledgeTurn {
    std::vector<KnowledgeLine> lines;
    std::vector<KnowledgeText> texts;
    std::vector<std::string> self;
    std::vector<std::string> keys;    // the turn's resolved subject keys (O202), when the world gives them
    std::vector<std::string> spoken;  // of these, what the talk itself is about
    // The NPCs the moment is about, by profile id: those near, then those the turn's keys name. What the speaker
    // remembers of them is block 8's last part (add_others).
    std::vector<std::string> people;
    TurnAsked asked;  // what the newest line names (proposal 0015 §6)
  };
  // What stands beside the Tarnished's newest line: the memories this prompt shows, what was just heard, the matter to
  // be told now, and, oldest first, the earlier talk it shows and this one. A name told in any of them is no name the
  // speaker has never heard (name_asked.hpp).
  [[nodiscard]] std::vector<SaidBefore> said_before(const DialogueContext& ctx) const {
    std::vector<SaidBefore> out;
    if (const TarnishedBlock* b = ctx.tarnished; b != nullptr) {
      out.push_back({b->looks});
      for (const auto* lines : {&b->facts, &b->lived}) {
        for (const std::string& l : *lines) out.push_back({l});
      }
      out.push_back({b->summary});
      for (const auto* lines : {&b->seen, &b->proved, &b->said, &b->heard, &b->others, &b->reminded}) {
        for (const TarnishedBlock::Line& l : *lines) out.push_back({l.text});
      }
    }
    for (const std::string& l : ctx.scene.just_now) out.push_back({l});  // what somebody by has just said
    for (const std::string& l : ctx.scene.offers) out.push_back({l});  // the game's own words for what they can be asked
    if (ctx.passage != nullptr) {
      for (const GameLine& l : ctx.passage->lines) out.push_back({l.text});  // the game's own, to be told now
    }
    for (const Turn& turn : ctx.earlier) out.push_back({turn.text, turn.who == Turn::Who::Tarnished});
    for (const Turn& turn : conv->turns) out.push_back({turn.text, turn.who == Turn::Who::Tarnished});
    while (!out.empty() && !out.back().tarnished) out.pop_back();
    if (!out.empty()) out.pop_back();  // the newest line itself
    return out;
  }
  [[nodiscard]] KnowledgeTurn knowledge(const DialogueContext& ctx, const ReplyRun& r) const {
    KnowledgeTurn t;
    const KnowledgeView* k = in->world.knowledge;
    const Knowledge* model = in->world.world_model;
    if (k == nullptr || model == nullptr || conv->persona >= k->personas.size()) return t;
    const FlagState unread = in->world.flags == nullptr ? model->unread() : FlagState{};
    const FlagState& fs = in->world.flags != nullptr ? *in->world.flags : unread;
    const std::vector<Seen> seen = seen_of();
    std::vector<std::string> player;
    std::string npc_last;
    for (const Turn& turn : conv->turns) {
      if (turn.who == Turn::Who::Tarnished) {
        // To sell to somebody is no question about what they have.
        player.push_back(turn.trade == Trade::Sell ? std::string() : turn.text);
      } else {
        npc_last = turn.text;
      }
    }
    // The situation in the game's ids (proposal 0010 §2.3): where the two stand, the named ones near, and what the
    // speaker perceived lately; a spoken turn has no prompting event.
    const TurnSituation situation =
        cast() != nullptr && !cast()->persona(conv->persona).shut_in(stage_of(conv->persona))
            ? situation_of(snap(), *cast(), conv->persona, in->world.recent, now)
            : TurnSituation{};
    TurnTalk talk;
    talk.situation = &situation;
    talk.lines = in->world.knowledge_lines;
    // Never read as another name in what the Tarnished types: their own, the speaker's and those of the ones near.
    std::vector<std::string> leave = {in->world.player_name, shown(conv->persona)};
    for (const std::string& id : situation.nearby) {
      if (const auto who = model->subject(id)) leave.push_back(shown(*who));
    }
    talk.leave = leave;
    talk.player = player;
    talk.npc_last = npc_last;
    talk.shown_last = conv->knowledge_last;
    talk.offered = k->personas[conv->persona].offered;
    // The affairs the since-line tells, on every turn it is shown (all of the conversation's, once it is fixed).
    if (!ctx.since_line.empty()) talk.since = conv->since_items;
    if (const auto cue = conv->reply_cue.find(r.id); cue != conv->reply_cue.end() && !ctx.cue_line.empty()) {
      talk.cued = cue->second;
      talk.topic_slots = kTopicLinesMax - 1;
    }
    t.lines = model->knowledge_lines(conv->persona, fs, k->world, talk, seen, conv->recall);
    if (in->world.turn_keys) {
      t.keys = in->world.turn_keys(conv->persona, fs, k->world, talk, seen, conv->recall, &t.spoken);
    }
    if (!player.empty()) {
      const std::vector<SaidBefore> before = said_before(ctx);
      t.asked =
          model->turn_asked(conv->persona, fs, k->world, player.back(), seen, conv->recall, leave, before, &t.lines);
    }
    t.people = situation.nearby;
    for (const std::string_view key : t.keys) {
      constexpr std::string_view kNpc = "npc:";
      if (key.starts_with(kNpc)) t.people.emplace_back(key.substr(kNpc.size()));
    }
    for (const KnowledgeLine& l : t.lines) t.texts.push_back(KnowledgeText{to_string(l.certainty), l.text, l.topic});
    t.self = model->self_lines(conv->persona, fs, k->world, seen, conv->recall);
    return t;
  }

  // The lines the prompt kept (the trim takes topic lines, the last first), noted for `shown_context` and for the next
  // turn's selection.
  void note_knowledge(const KnowledgeTurn& t, std::uint32_t trimmed) {
    conv->knowledge_last.clear();
    std::size_t topics = 0;
    for (const KnowledgeLine& l : t.lines) topics += l.topic ? 1 : 0;
    const std::size_t keep = topics - std::min<std::size_t>(trimmed, topics);
    std::size_t seen_topics = 0;
    for (const KnowledgeLine& l : t.lines) {
      if (l.topic && seen_topics++ >= keep) continue;
      conv->knowledge_last.push_back(l.id);
      if (l.offer) {
        note_item(l.id, to_string(l.certainty));
        continue;
      }
      const bool listed = std::any_of(conv->shown_units.begin(), conv->shown_units.end(),
                                      [&](const auto& u) { return u.id == l.id && u.version == l.version; });
      if (!listed) conv->shown_units.push_back({l.id, l.version, to_string(l.certainty)});
    }
  }

  void note_item(const std::string& item, std::string certainty) {
    for (const auto& [i, c] : conv->shown_items) {
      if (i == item) return;
    }
    conv->shown_items.emplace_back(item, std::move(certainty));
  }
  // A deed told again once it is "a moment ago" is the one already noted, never a second of its kind.
  void note_line(const std::string& line) {
    const auto& lines = conv->shown_lines;
    if (line.empty() || std::any_of(lines.begin(), lines.end(), [&](const std::string& l) {
          return l == line || aged_line(l) == aged_line(line);
        })) {
      return;
    }
    conv->shown_lines.push_back(line);
  }

  // MEM §12.7: what the Tarnished had on them, for the next talk's block 9, what the two have talked through and which
  // of the game's own lines were told, both of all their talks so far, then, for the memory job,
  // the world items by id (with their certainty, and a cue mark), then the "just now" lines, within the
  // column's 4,096 bytes.
  [[nodiscard]] std::string shown_context_json() const {
    nlohmann::json a = nlohmann::json::array();
    const auto fits = [&](const nlohmann::json& next) {
      nlohmann::json t = a;
      t.push_back(next);
      return t.dump().size() <= 4096;
    };
    if (conv->gear.any()) a.push_back(nlohmann::json{{"gear", {conv->gear.worn, conv->gear.held}}});
    const MemoryBundle* before = in->world.store != nullptr ? in->world.store->bundle(conv->persona_id) : nullptr;
    std::vector<std::string> settled = before != nullptr ? before->settled : std::vector<std::string>();
    settle(settled, conv->settled);
    if (!settled.empty()) a.push_back(nlohmann::json{{"talked", settled}});
    if (std::vector<std::uint32_t> marks = told_before(); !marks.empty() || !conv->told_lines.empty()) {
      for (const std::uint32_t line : conv->told_lines) {
        if (const auto mark = in->world.store != nullptr ? in->world.store->line_mark(line) : std::nullopt) {
          std::erase(marks, *mark);
          marks.push_back(*mark);
        }
      }
      nlohmann::json told = nlohmann::json::array();
      for (std::size_t i = marks.size() > kToldKept ? marks.size() - kToldKept : 0; i < marks.size(); ++i) {
        told.push_back(told_mark_text(marks[i]));
      }
      if (!told.empty()) a.push_back(nlohmann::json{{"told", std::move(told)}});
    }
    for (const auto& [item, certainty] : conv->shown_items) {
      nlohmann::json e = {{"item", item}, {"certainty", certainty}};
      if (std::find(conv->cued_items.begin(), conv->cued_items.end(), item) != conv->cued_items.end()) e["cue"] = true;
      if (!fits(e)) break;
      a.push_back(std::move(e));
    }
    for (const std::string& item : conv->cued_items) {
      const bool listed = std::any_of(conv->shown_items.begin(), conv->shown_items.end(),
                                      [&](const auto& x) { return x.first == item; });
      nlohmann::json e = {{"item", item}, {"certainty", "rumour"}, {"cue", true}};
      if (!listed && fits(e)) a.push_back(std::move(e));
    }
    for (const auto& u : conv->shown_units) {  // by id and version: the memory job reads the text from the content
      nlohmann::json e = {{"unit", u.id}, {"certainty", u.certainty}};
      if (u.version >= 0) e["v"] = u.version;
      if (!fits(e)) break;
      a.push_back(std::move(e));
    }
    for (const std::string& line : conv->shown_lines) {
      nlohmann::json e = {{"line", line}};
      if (!fits(e)) break;
      a.push_back(std::move(e));
    }
    return a.dump();
  }

  // ConversationEnded's `known` (MEM §12.7): the persona's known items with their certainties, at most 24, when the
  // conversation had a flag frame; none otherwise.
  [[nodiscard]] std::optional<std::string> known_json() const {
    const KnowledgeView* k = in->world.knowledge;
    if (!conv->framed || k == nullptr || conv->persona >= k->personas.size()) return std::nullopt;
    nlohmann::json a = nlohmann::json::array();
    for (const Known& x : k->personas[conv->persona].known) {
      if (a.size() >= kKnownMax) break;
      a.push_back(nlohmann::json::array({x.item, to_string(x.certainty)}));
    }
    return a.dump();
  }

  // ---- Commits ----

  void commit(Commit c) {
    c.conv = c.conv == 0 && conv ? conv->id : c.conv;
    c.at = now;
    out->commits.push_back(std::move(c));
  }

  void toast(ToastClass cls, proto::ToastLevel level, std::string_view text, Mono hold = Toasts::kHoldMs) {
    // What the player tried just now is stale once a scene of the game's is over.
    if (around.hud_off && (cls == ToastClass::Status || cls == ToastClass::Danger || cls == ToastClass::Input)) return;
    toasts.post(cls, level, std::string(text), now, hold);
  }

  // ---- Opening ----

  // Whom the talk key would speak to (NPC §5.2): rule 0's speaker, else the hint's target; none with features.chat off.
  [[nodiscard]] std::optional<proto::ChrHandle> near_target() const {
    if (snap() == nullptr || cast() == nullptr || !in->world.chat) return std::nullopt;
    if (const ConversationWorld::Answer* a = answerable(); a != nullptr) return a->speaker;
    return stable && candidate_of(*stable) ? stable : best;
  }

  // The same, and with nobody near and no one to call out to, the companion who travels with the Tarnished (O242):
  // last, since they are always there, and with no hint, which would stand on the screen for good. One farther off who
  // would hear a line typed now goes before them while the Tarnished looks at them: without a companion the box with
  // nobody in it finds them too (O255; WHY 2013).
  [[nodiscard]] std::optional<proto::ChrHandle> key_target() const {
    if (const auto near = near_target()) return near;
    if (snap() == nullptr || cast() == nullptr || !in->world.chat || in->world.callout) return std::nullopt;
    std::optional<proto::ChrHandle> to;
    ConversationWorld::Since of;
    for (const Candidate& c : candidates) {
      if (in->world.visitor && in->world.visitor->persona == c.binding.persona) continue;  // it chooses, not the key
      if (c.chr >= snap()->chars.size() || presence_of(c) != Presence::By::Tarnished) continue;
      const ConversationWorld::Since s =
          in->world.since ? in->world.since(c.binding.persona) : ConversationWorld::Since{};
      if (to && std::tie(s.talked, s.began) <= std::tie(of.talked, of.began)) continue;
      to = snap()->chars[c.chr].handle;
      of = s;
    }
    if (!to) return std::nullopt;
    std::vector<std::size_t> hearing;
    static_cast<void>(hear(hearing, std::nullopt));
    const Candidate* const seen = looked_at(willing(hearing));
    return seen != nullptr ? std::optional(snap()->chars[seen->chr].handle) : to;
  }

  void on_open_chat() {
    if (snap() == nullptr) return note_key("not_active");
    if (cast() == nullptr || !in->world.chat) {  // features.chat off: the key speaks to no one, and may still call out
      out->call = !conv && in->world.callout && in->world.chat_held.empty();
      if (!out->call && !in->world.chat_gone.empty()) {
        toast(ToastClass::Status, proto::ToastLevel::Info, in->world.chat_gone);
      }
      return note_key(out->call ? "call" : "chat_off");
    }
    if (!in->world.chat_held.empty()) {
      toast(ToastClass::Status, proto::ToastLevel::Info, in->world.chat_held);
      return note_key("held");
    }
    if (free) return note_key("again");
    const std::optional<proto::ChrHandle> target = conv ? near_target() : key_target();
    const ConversationWorld::Answer* answering = answerable();  // rule 0: the line just addressed to the Tarnished
    if (conv) {
      if (conv->box_open || conv->ending) return note_key(conv->box_open ? "again" : "ending");
      // A box that went with its line comes back on the same talk, one moved by `@` or a pick to a person farther off
      // too: only an aim that has changed since then speaks to another.
      if (target && *target != conv->handle && !(conv->gone && target == conv->aim)) {
        if (const Candidate* c = candidate_of(*target); c != nullptr && would_open(*c)) {
          note_key("retarget", c);
          conv->retarget = *target;  // §5.7: end after the current page, then open the new one
          end(EndReason::Retarget, false);
          return;
        }
      }
      return open_again();
    }
    if (!target) {  // nobody to talk with: rule 6's call-out, else the box with nobody in it (O255)
      if (in->world.callout) {
        out->call = true;
        return note_key("call");
      }
      if (const auto unsafe = safe_context(around)) {
        refuse_unsafe(*unsafe);
        return note_key(to_string(*unsafe));
      }
      if (const std::string_view holds = talk_holds(); !holds.empty()) return note_key(holds);
      open_free();
      return note_key("free");
    }
    begin(*target, answering);
  }

  // The talk that is open gets its box back, on the same person and with its draft, once danger has cleared (§5.4).
  void open_again() {
    const Candidate* c = candidate_of(conv->handle);
    if (c == nullptr) return note_key("nobody");
    if (const auto why = conversable(facts_of(*c), around, now)) {
      refuse(*why, *c);
      return note_key(to_string(*why), c);
    }
    if (const auto unsafe = safe_context(around)) {
      refuse_unsafe(*unsafe);
      return note_key(to_string(*unsafe), c);
    }
    note_key("again", c);
    conv->box_open = true;
    conv->gone = false;
    conv->box_draft = draft_for_box(conv->persona_id);
    conv->esc_closed = false;  // opened again while its reply paces: the conversation goes on
    ++epoch;
  }

  // A talk with `who`, where nothing speaks against it.
  void begin(proto::ChrHandle who, const ConversationWorld::Answer* answering) {
    const Candidate* c = candidate_of(who);
    if (c == nullptr) return note_key("nobody");
    if (const auto why = conversable(facts_of(*c), around, now)) {
      refuse(*why, *c);
      return note_key(to_string(*why), c);
    }
    if (const auto unsafe = safe_context(around)) {
      refuse_unsafe(*unsafe);
      return note_key(to_string(*unsafe), c);
    }
    // Fail closed, silently: the game may be talking.
    if (const std::string_view holds = observer_holds(who); !holds.empty()) return note_key(holds, c);
    note_key("opened", c);
    open(*c, answering);
  }

  // An entry's words, said as they stand there. They are the game's, and known as such before the line is taken: a talk
  // that begins with them has shown no list yet, and no file of ours takes them (Active::titles).
  void say_entry(const std::string& words, bool leaves) {
    shows_entry(clean_line(words));
    on_submit({words, conv->persona_id, leaves});
  }

  // The entries of the partner's list, as a line of them would come in; and whether a line is one, of this talk's or of
  // the last one's: it may come, or go on, as the box moves. Such a line may wait for its turn, but it never becomes a
  // draft: joined with what the player types it would be known no more, and nothing of the player's own goes with it.
  void shows_entry(std::string line) {
    TalkRow::Leads leads = TalkRow::Leads::Unknown;
    if (const TalkRows* rows = in->world.rows; rows != nullptr && rows->body == conv->handle) {
      for (const TalkRow& row : rows->rows) {
        if (clean_line(row.words) == line) leads = row.leads;
      }
    }
    const auto at = std::ranges::find(conv->titles, line, &Active::Title::words);
    if (at == conv->titles.end()) {
      conv->titles.push_back({std::move(line), leads});
    } else if (leads != TalkRow::Leads::Unknown) {
      at->leads = leads;
    }
  }
  [[nodiscard]] const Active::Title* entry(const std::string& line) const {
    const auto among = [&line](const std::vector<Active::Title>& of) {
      const auto at = std::ranges::find(of, line, &Active::Title::words);
      return at != of.end() ? &*at : nullptr;
    };
    const Active::Title* t = conv ? among(conv->titles) : nullptr;
    return t != nullptr ? t : among(past_titles);
  }
  [[nodiscard]] bool is_entry(const std::string& line) const { return entry(line) != nullptr; }

  // An entry that opens goods, or another menu of the game's, is no talk: the player's voice says none of it (the
  // owner, 2027-01-02), and who has goods to show is told what the Tarnished does, not the entry's one word. "Sell"
  // alone had the merchant praise his own wares.
  [[nodiscard]] bool unspoken(const std::string& line) const {
    const Active::Title* t = entry(line);
    return t != nullptr && (trade_of(line) != Trade::None || t->leads == TalkRow::Leads::Other);
  }
  [[nodiscard]] Trade trade_of(const std::string& line) const {
    const Active::Title* t = entry(line);
    if (t == nullptr) return Trade::None;
    return t->leads == TalkRow::Leads::Shop ? Trade::Buy : t->leads == TalkRow::Leads::Sell ? Trade::Sell : Trade::None;
  }

  // An entry pressed on the screen beside somebody: a line of the Tarnished's to them. The box and that screen have
  // nothing to do with each other (the owner, 2027-01-02): one that is open stays, with what is typed in it, and where
  // none is, one opens for the line and goes with it, so that none is seen; what had been typed waits for the next.
  // A press for somebody else than the one talked with came too late, and is nobody's.
  void on_ask(const proto::UiEvent::Ask& e) {
    if (snap() == nullptr || cast() == nullptr || !in->world.chat) return note_key("not_active");
    if (!in->world.chat_held.empty()) {
      toast(ToastClass::Status, proto::ToastLevel::Info, in->world.chat_held);
      return note_key("held");
    }
    if (conv && (conv->handle != e.body || conv->ending)) return note_key(conv->ending ? "ending" : "another");
    if (conv && conv->box_open) return say_entry(e.words, false);
    shut_free();
    if (conv) {
      open_again();
    } else {
      const ConversationWorld::Answer* a = answerable();
      begin(e.body, a != nullptr && a->speaker == e.body ? a : nullptr);
    }
    if (!conv || !conv->box_open) return;  // the game's talk, danger, or nobody who would answer
    unshown(conv->persona_id);
    say_entry(e.words, true);
  }

  // Rule 0's line, while its speaker is a candidate the key would open on (NPC §5.2, §5.9).
  [[nodiscard]] const ConversationWorld::Answer* answerable() const {
    if (!in->world.answer || snap() == nullptr || cast() == nullptr) return nullptr;
    const Candidate* c = candidate_of(in->world.answer->speaker);
    return c != nullptr && would_open(*c) ? &*in->world.answer : nullptr;
  }

  // The persona's name on screen: the game's own for it, or its record's (ConversationWorld::shown_name).
  [[nodiscard]] std::string shown(std::size_t persona) const {
    return in->world.shown_name ? in->world.shown_name(persona) : cast()->persona(persona).name_at(stage_of(persona));
  }

  void refuse(NotConversable why, const Candidate& c) {
    const Persona& p = cast()->persona(c.binding.persona);
    const std::string name = shown(c.binding.persona);
    switch (why) {
      case NotConversable::Stage:
        if (p.chat_at(stage_of(c.binding.persona)) == ChatMode::Refuse) {
          toast(ToastClass::Status, proto::ToastLevel::Info, "(" + name + " will not speak with you)");
        } else {
          toast(ToastClass::Status, proto::ToastLevel::Info, kNothingToSay, 2000);
        }
        return;
      case NotConversable::Muted:
      case NotConversable::Away:  // O219: the hint line, until the game's own talk there moves the stage
        toast(ToastClass::Status, proto::ToastLevel::Info, kNothingToSay, 2000);
        return;
      case NotConversable::Asleep:
        toast(ToastClass::Status, proto::ToastLevel::Info,
              p.state_at(stage_of(c.binding.persona)) == Conscious::Senseless ? "(" + name + " does not stir.)"
                                                                              : "(" + name + " is asleep.)");
        return;
      default:
        return;  // dead, hostile, struck, busy, in native talk, unavailable: no generated speech, and no word
    }
  }

  void refuse_unsafe(Unsafe why) {
    if (why == Unsafe::Player || why == Unsafe::Boss || why == Unsafe::Combat || why == Unsafe::Hostiles) {
      toast(ToastClass::Danger, proto::ToastLevel::Info, kDangerNear);
    }
    // All is well but the model: the key's silence would read as a broken key.
    if (why == Unsafe::NotActive && in->world.in_world && !in->world.dormant && !in->world.speech) {
      toast(ToastClass::Provider, proto::ToastLevel::Error, kNoModel);
    }
  }

  // The draft kept for `persona`, within its 60 s (NPC §5.4). The store keeps its copy, on its first clock, until the
  // box's next close replaces it (keep_draft) or a line is sent: a box GraceUI refuses at its opening (not now, or
  // refused: it never held input, so its close carries no draft) loses nothing (WHY§586).
  [[nodiscard]] std::string kept_draft(const std::string& persona) const {
    for (const KeptDraft& d : drafts) {
      if (d.persona == persona && d.until > now) return d.text;
    }
    return {};
  }

  void keep_draft(const std::string& persona, const std::string& text, std::string sent = {}, bool line = false) {
    std::erase_if(drafts, [&](const KeptDraft& d) { return d.persona == persona; });
    if (!text.empty()) drafts.push_back(KeptDraft{persona, text, now + T::kDraftMs, std::move(sent), line});
  }

  // The lines sent to `persona` that never went, of the draft kept for them.
  [[nodiscard]] std::string kept_sent(const std::string& persona) const {
    for (const KeptDraft& d : drafts) {
      if (d.persona == persona && d.until > now) return d.sent;
    }
    return {};
  }

  // A line sent that never went, as the talk ends: it waited behind a reply, a gap or (`pick`) a pick. It comes back in
  // the box as the draft, before what was typed since, so that nothing the player sent is lost without a word.
  void keep_waiting(bool pick) {
    std::string line = pick && conv->picking && !is_entry(conv->picking->line) ? conv->picking->line : std::string();
    for (std::optional<std::string>* waits : {&conv->gap_line, &conv->queued}) {
      if (*waits && !is_entry(**waits)) line += " " + **waits;
      waits->reset();
    }
    line = clean_line(line);
    if (line.empty()) return;
    keep_draft(conv->persona_id, clean_line(line + " " + kept_draft(conv->persona_id)),
               clean_line(line + " " + kept_sent(conv->persona_id)), true);
  }

  // The box closed with `text` in it, or none: its line was taken. What the box never held stays, before its text.
  void box_closed(const std::string& persona, const std::string& text) {
    std::string sent = kept_sent(persona);
    if (sent.empty()) return keep_draft(persona, text);
    const std::string all = clean_line(sent + " " + text);
    keep_draft(persona, all, std::move(sent), line_waits(persona));
  }

  // A talk begun by a line, its box opened with nothing in it: what waited for them stays theirs for the next box.
  void unshown(const std::string& persona) {
    for (KeptDraft& d : drafts) {
      if (d.persona == persona) d.sent = d.text = clean_line(d.text);
    }
    conv->box_draft.clear();
  }

  // Whether a line that was sent waits for them unseen.
  [[nodiscard]] bool line_waits(const std::string& persona) const {
    return std::ranges::any_of(
        drafts, [&](const KeptDraft& d) { return d.persona == persona && d.until > now && d.line; });
  }

  // The draft for a box that opens: all of it is the box's own text from here on.
  [[nodiscard]] std::string draft_for_box(const std::string& persona) {
    for (KeptDraft& d : drafts) {
      if (d.persona != persona) continue;
      d.sent.clear();
      d.line = false;
    }
    std::string own = kept_draft(persona);
    // What was typed for whoever hears is typed for them now, if nothing else was.
    if (own.empty() && !persona.empty()) {
      own = kept_draft({});
      if (!own.empty()) {
        keep_draft({}, {});
        keep_draft(persona, own);
      }
    }
    return own;
  }

  // ---- The box with nobody in it (O255), its draft kept under no name ----

  void open_free() {
    Free f;
    f.id = next_conv++;
    f.box_draft = draft_for_box({});
    f.since = now;
    free = std::move(f);
    ++epoch;
  }

  // Closed from this side: the overlay answers Close{Shut} with what was typed, kept for the next box.
  void shut_free() {
    if (!free) return;
    free.reset();
    ++epoch;
    shut_for = std::make_pair(std::string(), now);
  }

  // Who of those in hearing would answer a line sent now, the nearest first and those with no body last. A visitor
  // speaks when it will, never at a call (O245).
  [[nodiscard]] std::vector<const Candidate*> willing(const std::vector<std::size_t>& hearing) const {
    std::vector<const Candidate*> out;
    if (snap() == nullptr || cast() == nullptr) return out;
    for (const std::size_t p : hearing) {
      if (in->world.visitor && in->world.visitor->persona == p) continue;
      for (const Candidate& c : candidates) {
        if (c.binding.persona != p) continue;
        if (would_open(c)) out.push_back(&c);
        break;
      }
    }
    std::sort(out.begin(), out.end(), [&](const Candidate* a, const Candidate* b) {
      const proto::Chr &x = snap()->chars[a->chr], &y = snap()->chars[b->chr];
      const bool ax = presence_of(*a).has_value(), by = presence_of(*b).has_value();
      return std::tie(ax, x.dist_m, x.handle) < std::tie(by, y.dist_m, y.handle);
    });
    return out;
  }

  // Whom of `who` the Tarnished looks at: the one locked on, else the best in the cone (§5.2, rules 3 and 4), as far as
  // a voice carries. None without a body.
  [[nodiscard]] const Candidate* looked_at(const std::vector<const Candidate*>& who) const {
    const Candidate* pick = nullptr;
    float score = 0;
    for (const Candidate* c : who) {
      const proto::Chr& ch = snap()->chars[c->chr];
      if (presence_of(*c)) continue;
      if (snap()->player && snap()->player->locked_on && *snap()->player->locked_on == ch.handle) return c;
      if (!around.camera || !std::isfinite(ch.bearing_deg)) continue;
      const float angle = std::fabs(ch.bearing_deg);
      if (angle > T::kConeDeg) continue;
      const float sc = angle / T::kConeDeg + ch.dist_m / T::kSpeechM;
      if (pick != nullptr && sc >= score) continue;
      pick = c;
      score = sc;
    }
    return pick;
  }

  // With whom of `who` the Tarnished parted last, if lately.
  [[nodiscard]] const Candidate* parted_from(const std::vector<const Candidate*>& who) const {
    if (!parted || now - parted->at >= T::kIdleMs) return nullptr;
    for (const Candidate* c : who) {
      if (cast()->persona(c->binding.persona).id == parted->persona) return c;
    }
    return nullptr;
  }

  // A line from the box with nobody in it. One whom it names with `@` takes it; else the likeliest of those who hear it
  // (looked at, else parted from last, else the nearest) begins the conversation, in the same box, and with others
  // there the pick decides whose it is as it does any line (`pick`). With nobody it comes back to the input.
  void speak_up(const proto::UiEvent::Submit& e) {
    const std::string line = clean_line(e.text);
    if (line.empty()) return;
    hear(free->hearing, std::nullopt);
    // In a gap the gate alone is shut (S14.1.q): whose line it is goes by the last step seen, and it waits below.
    const bool active = std::exchange(around.active, around.active || in->world.gap_hold);
    const std::vector<const Candidate*> who = willing(free->hearing);
    around.active = active;
    const Candidate* to = nullptr;
    if (!e.to.empty()) {
      for (const Candidate* c : who) {
        if (cast()->persona(c->binding.persona).id == e.to) to = c;
      }
      if (to == nullptr) return give_back(e.to, line);
    } else if (!who.empty()) {
      to = looked_at(who);
      if (to == nullptr) to = parted_from(who);
      if (to == nullptr) to = who.front();
    }
    if (to == nullptr) {
      ++returned;
      returned_text = line;
      returned_note = in->world.mute_near ? kNothingToSay : kNoOneHears;
      return;
    }
    const Free f = std::move(*free);
    free.reset();
    keep_draft({}, {});
    open(*to, nullptr, f.id);
    unshown(conv->persona_id);  // this box's text is the line
    conv->spoke_up = true;
    conv->hearing = f.hearing;
    std::erase(conv->hearing, conv->persona);
    if (in->world.gap_hold) conv->gap_since = now;  // S14.1.q: the line waits for the gate, as in an open talk
    on_submit(e);
  }

  // The box with nobody in it, each step: what closes an open box closes it.
  void stand_by() {
    const ConversationWorld& w = in->world;
    if (w.loading || !w.in_world || !w.chat || w.player_died || around.player_dead || around.degraded) {
      return shut_free();
    }
    if (w.gap_hold) return;  // a period the reader did not see: judged on the snapshot after it
    if (w.dormant) return shut_free();
    Surroundings open_around = around;
    open_around.banner = false;
    if (hp_dropped || safe_context(open_around)) {
      toast(ToastClass::Danger, proto::ToastLevel::Info, kMomentPassed);
      return shut_free();
    }
    if (around.native && !around.native_called) return shut_free();  // the game's own talk has begun
    if (now - free->since >= T::kIdleMs) shut_free();
  }

  // `id`: the number of the box the conversation begins in, else a new one.
  void open(const Candidate& c, const ConversationWorld::Answer* answering = nullptr, proto::ConvId id = 0) {
    Active a;
    a.id = id != 0 ? id : next_conv++;
    a.persona = c.binding.persona;
    const Persona& p = cast()->persona(a.persona);
    a.persona_id = p.id;
    a.name = shown(a.persona);
    a.handle = snap()->chars[c.chr].handle;
    a.leave_m = std::max(T::kWalkAwayM, snap()->chars[c.chr].dist_m + T::kLeaveMoreM);
    a.box_open = true;
    a.box_draft = draft_for_box(p.id);
    a.idle_from = now;
    if (const StorePath* st = in->world.store) {
      const auto f = st->facts().find(p.id);
      const auto counts = recall_counts(f != st->facts().end() ? &f->second : nullptr);
      a.recall = Recall{counts[0], counts[1], counts[2], counts[3], false};
    }
    // Rule 0: the persona's own line, already committed as its own NpcSaid, is the conversation's first NPC turn.
    // The box's history strip shows it too, as the line the Tarnished answers.
    if (answering != nullptr) {
      a.turns.push_back(Turn{Turn::Who::Persona, answering->text});
      said(proto::HistoryLine::Who::Npc, a.name, a.persona_id, answering->text, a.id, 0);
    }
    conv = std::move(a);
    ++epoch;  // a box opening is an input epoch (§5.9)
    Commit s;
    s.kind = Commit::Kind::Started;
    s.persona = conv->persona_id;
    if (answering != nullptr) s.opened_by = answering->line;
    commit(std::move(s));
  }

  // ---- A line ----

  void box_goes() {
    conv->box_open = false;
    conv->gone = true;
    conv->aim = near_target();
  }

  void on_submit(const proto::UiEvent::Submit& e) {
    const std::string& to = e.to;
    if (free) return speak_up(e);
    if (!conv || !conv->box_open) return;
    std::string line = clean_line(e.text);
    if (line.empty()) return;
    if (conv->ending) {
      // Sent while the page up plays out and the box moves to another: whom it is for was not settled as it was typed,
      // so it waits in their box, as a line does that waited behind the pick.
      if (e.leaves) box_goes();
      if (is_entry(line)) return;
      conv->retarget_draft = clean_line(conv->retarget_draft.value_or(std::string()) + " " + line);
      return;
    }
    if (!to.empty() && to != conv->persona_id) {
      // Proposal 0012 §3.5: a line `@` addressed to another who hears: the box moves to them after the page up, and the
      // line is theirs (retarget, NPC §5.7). One who no longer hears gets nothing: the line goes back to the input.
      const Candidate* c = hearer(to);
      if (c == nullptr || !would_open(*c)) {
        if (!is_entry(line)) give_back(to, line);
        return;
      }
      if (e.leaves) box_goes();  // the new conversation's box is as this one's
      box_closed(conv->persona_id, {});
      conv->retarget = snap()->chars[c->chr].handle;
      conv->retarget_line = std::move(line);
      end(EndReason::Retarget, false);
      return;
    }
    // The line is taken: a box that goes with it is gone from here (the overlay answers Close{Shut}, its input empty),
    // and the conversation goes on without it, until the talk key brings it back or one of its ends comes.
    if (e.leaves) box_goes();
    box_closed(conv->persona_id, {});  // the box held input: its own text, not the store's copy, is the draft now
    const bool addressed = !to.empty();  // `@` the header's target: theirs, with no decision (§9.2)
    // A later line replaces the queued one, never committed (§6.3): behind a reply not yet up, or a pick (§9.2), or
    // while a gap-only closure holds the talk (S14.1.q).
    if (conv->picking || (conv->reply && conv->reply->acked == 0) || conv->gap_since) {
      conv->queued = std::move(line);
      conv->queued_addressed = addressed;
      return;
    }
    if (conv->reply) cut_off();
    dispatch(std::move(line), addressed);
  }

  // The candidate for the persona `id` among those who hear the Tarnished now (proposal 0012 §3.2), if any.
  [[nodiscard]] const Candidate* hearer(const std::string& id) const {
    if (!conv || cast() == nullptr) return nullptr;
    for (const std::size_t p : conv->hearing) {
      if (cast()->persona(p).id != id) continue;
      for (const Candidate& c : candidates) {
        if (c.binding.persona == p) return &c;
      }
    }
    return nullptr;
  }

  // §3.5: the line back in the input as "@Name line", with the note that they cannot hear the Tarnished now.
  void give_back(const std::string& id, const std::string& line) {
    std::string name;
    if (const auto p = cast() != nullptr ? cast()->find(id) : std::nullopt) {
      name = shown(*p);
    }
    ++returned;
    returned_text = name.empty() ? line : "@" + name + " " + line;
    returned_note = (name.empty() ? std::string("They") : name) + " cannot hear you now.";
  }

  void cancel_request(ReplyRun& r) {
    if (!r.live) return;
    out->cancels.push_back(r.request);
    r.live = false;
  }

  // §6.3: the page up stays until it has shown 2 s or its hold ends; the stream stops; unshown pages are dropped; the
  // NpcSaid is finalised with the pages shown and marked cut off.
  void cut_off() {
    ReplyRun& r = *conv->reply;
    const bool cut = r.live || !r.sentences_done || r.said < solid(whole(r));  // an open box may have shown it all
    cancel_request(r);
    if (r.on_screen) {
      conv->tail = tail_of(r, std::min<Mono>(T::kCutOffMs, r.pages[*r.on_screen].hold_ms));
      if (conv->tail->voiced) conv->tail->voiced->cut();
    }
    if (r.commits > 0 && cut) {
      Commit c;
      c.kind = Commit::Kind::CutOff;
      c.reply = r.id;
      c.persona = conv->persona_id;
      commit(std::move(c));
    }
    if (r.lint) conv->tally = r.lint->tally();
    conv->reply.reset();
  }

  // The reply's text so far: its pages, and what waits for one.
  [[nodiscard]] static std::string whole(const ReplyRun& r) {
    std::string out;
    for (const Page& p : r.pages) out += (out.empty() ? "" : " ") + p.text;
    if (const std::string rest = r.pager ? r.pager->rest() : std::string(); !rest.empty()) {
      out += (out.empty() ? "" : " ") + rest;
    }
    return out;
  }

  // Where a page lies in the reply's text.
  [[nodiscard]] static Voiced::Share share(const ReplyRun& r, std::uint8_t index) {
    Voiced::Share s;
    for (std::uint8_t i = 0; i < index; ++i) s.from += solid(r.pages[i].text);
    s.to = s.from + solid(r.pages[index].text);
    return s;
  }

  // The persona's voice for a reply (SN09 V3; O260): where it has one and its allowance `tts` lets it be heard.
  [[nodiscard]] std::unique_ptr<Voiced> voice_of_partner() {
    if (in == nullptr || in->world.voice == nullptr) return nullptr;
    const std::vector<std::string>& voiced = in->world.voice->voiced;
    if (std::find(voiced.begin(), voiced.end(), conv->persona_id) == voiced.end()) return nullptr;
    if (!allows(conv->persona, Allow::Tts)) return nullptr;
    return std::make_unique<Voiced>(voices.last(), conv->persona_id, body());
  }

  // The words of the reply so far, to its voice.
  static void aloud(ReplyRun& r) {
    if (r.voiced) r.voiced->text(whole(r), r.sentences_done);
  }

  // The player's line, in their voice if they have one. Sentence by sentence, so that a long one begins early. Once for
  // each line, as it is sent: whoever answers it in the end, and however long a pick, a gap or a box that moves takes.
  void say_mine(const std::string& line) {
    mine.reset();
    if (in->world.voice == nullptr) return;
    const std::vector<std::string>& voiced = in->world.voice->voiced;
    if (std::find(voiced.begin(), voiced.end(), proto::kPlayerVoice) == voiced.end()) return;
    Mine m;
    m.since = now;
    m.share.to = solid(line);
    m.voiced = std::make_unique<Voiced>(voices.last(), std::string(proto::kPlayerVoice), proto::ChrHandle{});
    for (std::size_t i = 1; i < line.size(); ++i) {
      if (line[i] == ' ' && std::string_view(".!?").find(line[i - 1]) != std::string_view::npos) {
        m.voiced->text(std::string_view(line).substr(0, i), false);
      }
    }
    m.voiced->text(line, true);
    mine = std::move(m);
  }

  // Whether the answer's first page waits for the player's own line to end. In a fight nothing waits for it.
  [[nodiscard]] bool mine_sounds() {
    if (!mine || in->world.combat) return false;
    if (!mine->voiced->over(mine->share, mine->since, 0, now)) return true;
    mine.reset();
    return false;
  }

  // Whether the page may take the screen: a voiced one waits a moment for its sound.
  [[nodiscard]] bool may_show(ReplyRun& r, std::uint8_t index) {
    if (index == 0 && mine_sounds()) {
      r.waited_to = now;
      return false;
    }
    return !r.voiced || r.voiced->ready(share(r, index), now);
  }

  // Whether the page up has had its time: read, or said.
  [[nodiscard]] bool over(ReplyRun& r) const {
    const std::uint32_t hold = r.pages[*r.on_screen].hold_ms;
    return r.voiced ? r.voiced->over(share(r, *r.on_screen), *r.shown_at, hold, now) : now >= *r.shown_at + hold;
  }

  // What the voices of this step are to do, and an end to those whose reply is gone.
  void order_voices() {
    // Not over the partner's last sentence, which the player's line made the last (§6.3).
    if (mine && !(conv && conv->tail && conv->tail->voiced)) mine->voiced->up(mine->share, now);
    const std::array<Voiced*, 3> speaking{mine ? mine->voiced.get() : nullptr,
                                          conv && conv->tail ? conv->tail->voiced.get() : nullptr,
                                          conv && conv->reply ? conv->reply->voiced.get() : nullptr};
    voices.orders(speaking, out->voice);
  }

  // What of a page is not committed yet: all of it, or, once an open box showed the words, less or nothing.
  [[nodiscard]] static std::string unsaid(const ReplyRun& r, std::uint8_t index) {
    std::size_t before = 0;
    for (std::uint8_t i = 0; i < index; ++i) before += solid(r.pages[i].text);
    return past(r.pages[index].text, r.said > before ? r.said - before : 0);
  }

  void say(ReplyRun& r, const std::string& text) {
    if (text.empty()) return;
    commit_text(r.id, r.commits, text);
    ++r.commits;
    r.said += solid(text);
  }

  // An open box shows the reply whole as it comes, with its first page and before the others (the owner, 2026-12-25),
  // so its words are said there: committed at once, and not again as their pages show. While the game's own talk holds
  // the pages, the box has them all the same. Not where the box shows the pages themselves (the game's subtitles off).
  void box_says() {
    if (!conv || !conv->box_open || !conv->reply || surface() != proto::Surface::LowerThird) return;
    ReplyRun& r = *conv->reply;
    if (r.acked == 0 && conv->hold != Hold::Native) return;  // the first page's words, once it is on the screen
    say(r, past(whole(r), r.said));
  }

  [[nodiscard]] proto::Surface surface() const {
    return snap() != nullptr && !snap()->ui.subtitles_on.value_or(true) ? proto::Surface::HistoryStrip
                                                                        : proto::Surface::LowerThird;
  }

  // Whose head a page of theirs may stand over (Floating Text, O257): none for a companion with no body.
  [[nodiscard]] proto::ChrHandle body() const {
    return companion_of(conv->handle) ? proto::ChrHandle{} : conv->handle;
  }

  [[nodiscard]] proto::PageView page_view(const ReplyRun& r, std::uint8_t index) const {
    proto::PageView v;
    v.id = proto::PageId{conv->id, r.id, index};
    v.kind = proto::PageKind::Speech;
    v.surface = surface();
    v.speaker = conv->name;
    v.text = r.pages[index].text;
    v.count = static_cast<std::uint8_t>(r.pages.size());
    v.last = r.pages[index].last;
    v.hold_ms = r.pages[index].hold_ms;
    v.body = body();
    return v;
  }

  // What the partner's own list holds now (talk_rows.hpp), in the game's words.
  [[nodiscard]] std::vector<std::string> offers() const {
    std::vector<std::string> out;
    const TalkRows* rows = in->world.rows;
    if (!conv || rows == nullptr || conv->handle.raw == 0 || rows->body != conv->handle) return out;
    for (const TalkRow& row : rows->rows) out.push_back(row.words);
    return out;
  }

  [[nodiscard]] Scene scene() const {
    // The place, the hour, the others near and the Tarnished, as the partner sees them (here.hpp).
    Scene s = conv && in->world.here ? in->world.here(conv->persona) : Scene{};
    // The "you, now" line (NPC §7.3; O35): the partner's wounds, and the fight when the Tarnished struck it in the
    // last 8 s; its statuses wait for S8.
    if (const proto::Chr* c = conv ? chr_of(conv->handle) : nullptr; c != nullptr) {
      const auto hit = attacked_at.find(c->handle.raw);
      const bool fighting = hit != attacked_at.end() && now - hit->second < kStruckMs;
      s.you_now = you_now(c->hp, fighting, in->world.self_awareness && allows(conv->persona, Allow::SelfAwareness));
    }
    // What the partner heard said lately (MEM §1.4): at most three lines.
    if (conv && in->world.just_now) s.just_now = in->world.just_now(conv->persona);
    s.offers = offers();
    return s;
  }

  // The persona's own names: as the game shows it, and its record's, now and at the first meeting. Step 5 strips them
  // as a leading "Name:", and the lint reads them for third-person self-reference.
  std::vector<std::string> self_names() const {
    const Persona& p = cast()->persona(conv->persona);
    std::vector<std::string> self;
    for (const std::string& n : {conv->name, p.name_at(stage_of(conv->persona)), p.display_name_fallback}) {
      if (!n.empty() && std::find(self.begin(), self.end(), n) == self.end()) self.push_back(n);
    }
    return self;
  }

  void open_parts(ReplyRun& r) {
    const Persona& p = cast()->persona(conv->persona);
    r.stream = parts.sanitizer.open(SanitizeContext{self_names()});
    open_lint(r);
    const auto words = static_cast<std::uint16_t>(p.reply_words(in->world.reply_words));
    r.pager = parts.pager.open(r.passage ? PageContext{words_for(*r.passage, words), sentences_for(*r.passage)}
                                         : PageContext{words});
    r.voiced = voice_of_partner();
    r.sentences_done = false;
    r.kept_any = false;
    r.held.clear();
    r.kept_words = 0;
    r.recall_noted = false;
    r.pages.clear();
    r.on_screen.reset();
    r.shown_at.reset();
  }

  // The reply's lint, with the light check's keys its request left (r.light): opened with the other parts, and again
  // once a request's prompt is rendered, before any of its sentences.
  void open_lint(ReplyRun& r) {
    const Persona& p = cast()->persona(conv->persona);
    const std::size_t stage = stage_of(conv->persona);
    const std::vector<std::string> self = self_names();
    std::vector<std::string> tics;
    std::vector<std::uint8_t> tic_max;
    for (const Tic& t : p.tics_at(stage)) {
      tics.push_back(t.text);
      tic_max.push_back(t.max_per_conversation);
    }
    // The proper nouns this turn shows (the lint's unknown nouns): the persona's names and its forms of address; the
    // places, the lexicons' names and the KB join with the scene's place and knowledge (S11.3.c, v0.3).
    std::vector<std::string> names = self;
    for (const std::string& a : p.address_forms) names.push_back(a);
    LintContext lc;
    lc.regeneration = r.regenerated;
    lc.safety = in->world.safety;
    lc.archaic = p.reg_at(stage) == Register::ArchaicRegal;
    lc.openers = p.openers_at(stage);
    lc.tics = tics;
    lc.names = names;
    lc.tally = conv->tally;
    lc.self_names = self;
    lc.tic_max = tic_max;
    lc.light = r.light;
    r.lint = parts.lint.open(lc);
  }

  // What this reply is held against (said_again.hpp; WHY§2120), and whether its line was answered before, for the log.
  void heed_said(ReplyRun& r, const DialogueContext& ctx) {
    r.own_said.clear();
    // With no line there is a deed in its place, as something bought: that asks for no words once more either.
    if (!ctx.recap.empty() && wants_it_again(ctx.recap.back())) return;
    // Somebody who may mean harm to themselves is told the same as often as it takes (own_harm.hpp).
    if (in_earnest(ctx)) return;
    for (const std::span<const Turn> turns : {ctx.earlier, ctx.history}) {
      std::ranges::copy_if(turns, std::back_inserter(r.own_said), [](const Turn& t) { return t.who == Turn::Who::Persona; });
    }
    if (ctx.recap.empty()) return;
    if (const std::size_t n = answered_before(ctx.recap.back(), ctx.history, ctx.name); n != 0 && !r.regenerated) {
      out->again.push_back(AgainNote{conv->id, r.id, AgainNote::What::Asked, static_cast<std::uint32_t>(n)});
    }
  }

  // Renders and sends a request for the current reply; false when nothing went (a failed render sends nothing).
  bool send(ReplyRun& r) {
    const Persona& p = cast()->persona(conv->persona);
    const std::size_t stage = stage_of(conv->persona);
    const nlohmann::json record = p.resolved(stage, true, around.region);
    // Block 6 (b) is what came before the newest run of the Tarnished's lines, which block 10 recaps (its last three).
    std::size_t split = conv->turns.size();
    while (split > 0 && conv->turns[split - 1].who == Turn::Who::Tarnished) --split;
    std::vector<std::string> recap;
    for (std::size_t i = split; i < conv->turns.size(); ++i) {
      if (conv->turns[i].trade == Trade::None) recap.push_back(conv->turns[i].text);
    }
    if (recap.size() > 3) recap.erase(recap.begin(), recap.end() - 3);
    std::vector<Turn> earlier;
    // Memory (MEM §4): block 8 from the persona's facts and journal, and block 6 (a) from the file's tail of the last
    // ended conversation, across sessions; without the store, block 8 holds the player's own words of them alone, and
    // the tail is this session's.
    std::optional<TarnishedBlock> tarnished;
    std::function<bool(std::string_view)> proved;  // whether a claim's check key holds now (MEM §2.5)
    // One who cannot see is never told how the Tarnished looks.
    const std::string looks =
        in->world.cast != nullptr && p.sees() && !p.shut_in(stage_of(conv->persona))
            ? in->world.cast->pack().tarnished_seen
            : std::string();
    bool moved_on = false;
    const MemoryBundle* bundle = nullptr;
    if (const StorePath* st = in->world.store) {
      bundle = st->bundle(conv->persona_id);
      const auto f = st->facts().find(conv->persona_id);
      const proto::PersonaFacts* facts = f != st->facts().end() ? &f->second : nullptr;
      BlockNow at;
      at.pt = snap() != nullptr && snap()->player ? static_cast<proto::Pt>(snap()->player->play_time_ms) : 0;
      at.looks = looks;
      at.past_first_stage = stage_of(conv->persona) != 0;
      // MEM §2.5 at render: slew:<boss> holds when the boss's flag holds and the persona knows that boss's world stage.
      const Knowledge* model = in->world.world_model;
      const FlagState* fs = in->world.flags;
      const KnowledgeView* kv = in->world.knowledge;
      const std::size_t who = conv->persona;
      if (model != nullptr && fs != nullptr && kv != nullptr && who < kv->personas.size()) {
        at.proved = [model, fs, kv, who](std::string_view key) {
          if (key.rfind("slew:", 0) != 0) return false;
          const std::string boss(key.substr(5));
          if (model->eval("boss('" + boss + "')", *fs, kv->world) != Tri::T) return false;
          for (const Known& k : kv->personas[who].known) {
            for (const WorldStage& w : model->stages()) {
              if (k.item == "w:" + w.id && w.boss == boss) return true;
            }
          }
          return false;
        };
      }
      proved = at.proved;
      std::vector<std::string> lived;  // the lived layer (MEM §13.6)
      if (bundle != nullptr && bundle->lived) {
        if (const auto l = lived_of(*bundle->lived)) lived = lived_lines(*l);
      }
      tarnished = tarnished_block(facts, bundle != nullptr && bundle->journal ? &*bundle->journal : nullptr, at,
                                  std::move(lived));
      // A proved slew:<boss> claim's fallen, the world stage's own words (MEM §12.7), for block 8's template.
      if (model != nullptr) {
        for (TarnishedBlock::Line& l : tarnished->proved) {
          if (l.check_key.rfind("slew:", 0) != 0) continue;
          for (const WorldStage& w : model->stages()) {
            if (w.boss == std::string_view(l.check_key).substr(5)) l.fallen = w.fallen;
          }
        }
      }
      if (facts != nullptr) {
        const proto::FactRow* seen = find_fact(*facts, fact::kStageSeen);
        const std::size_t stage = stage_of(conv->persona);
        moved_on = seen != nullptr && stage < p.stages.size() && seen->value != p.stages[stage].id;
      }
    }
    if (!tarnished && in->world.memory_off && in->world.log != nullptr &&
        in->world.log->last_lines(conv->persona_id, conv->id, 1).empty()) {
      BlockNow first;
      first.looks = looks;
      first.past_first_stage = stage_of(conv->persona) != 0;
      tarnished = tarnished_block(nullptr, nullptr, first, {});  // a first meeting, said outright (Lore's e398)
    }
    if (!tarnished && !looks.empty()) tarnished.emplace().looks = looks;
    if (bundle != nullptr) {
      const proto::Pt pt = snap()->player ? static_cast<proto::Pt>(snap()->player->play_time_ms) : 0;
      for (const proto::StoredEvent& e : fresh_tail(*bundle, pt)) {
        if (!e.text) continue;
        earlier.push_back(Turn{e.kind == "PlayerSaid" ? Turn::Who::Tarnished : Turn::Who::Persona, *e.text});
      }
    } else if (in->world.log != nullptr) {
      for (const LoggedEvent& e : in->world.log->last_lines(conv->persona_id, conv->id, 6)) {
        earlier.push_back(Turn{e.kind == Commit::Kind::PlayerSaid ? Turn::Who::Tarnished : Turn::Who::Persona, e.text});
      }
    }
    DialogueContext ctx;
    ctx.tarnished = tarnished ? &*tarnished : nullptr;
    news(ctx, r, tarnished ? &*tarnished : nullptr);
    // MEM §4.3 as §12.6 widens it: the persona's stage then differs from now, or the since-line names something.
    ctx.earlier_moved_on = (moved_on || !ctx.since_line.empty()) && !earlier.empty();
    ctx.persona = conv->persona_id;
    ctx.record = &record;
    ctx.name = p.name_at(stage);  // never its runtime name (NPC §2.7 item 3)
    ctx.earlier = earlier;
    ctx.history = std::span<const Turn>(conv->turns.data(), split);
    ctx.scene = scene();
    if (const proto::WorldSnapshot* s = snap(); s != nullptr && s->player && p.sees()) {
      conv->gear = {s->player->gear.chest, weapon_shown(s->player->gear)};
    }
    ctx.recap = recap;
    ctx.trade = conv->turns.empty() ? Trade::None : conv->turns.back().trade;
    ctx.words_max = p.reply_words(in->world.reply_words);
    heed_said(r, ctx);
    ctx.passage = r.passage ? &*r.passage : nullptr;
    ctx.reminder = r.reminder;
    ctx.plainly = r.plainly;
    ctx.repeated = r.repeated;
    ctx.tally = conv->tally;  // block 11's tic note, carried from reply to reply
    ctx.talk = conv->id;      // on which turns block 11 lends an opener or a saying
    // Block 5b's lines: what the persona knows at its stage, set out positively (MEM §12.6; O36, O86).
    if (const KnowledgeView* k = in->world.knowledge; k != nullptr && conv->persona < k->personas.size()) {
      ctx.tied = k->personas[conv->persona].tied;
      ctx.land = k->personas[conv->persona].land;
      // O219's guard let the talk through on a stage that can't be read yet (O236): the old stage's place is not here.
      ctx.left_its_place = p.may_have_left(stage, around.region, k->personas[conv->persona].unread, around.beside);
    }
    if (in->world.visitor && in->world.visitor->persona == conv->persona) {  // where it is is known: with them
      ctx.visiting = in->world.visitor->where;
      ctx.left_its_place = false;
    } else if (companion_of(conv->handle) && p.presence && !p.presence->where.empty()) {
      ctx.visiting = p.presence->where;
      ctx.left_its_place = false;
    }
    // Block 7's knowledge lines and block 3's later truths (MEM §5.4; proposal 0006 §5).
    const KnowledgeTurn known = knowledge(ctx, r);
    ctx.knowledge = known.texts;
    ctx.asked_unknown = known.asked.unknown;
    ctx.self_lines = known.self;
    // What is said now brings back, out of every memory there is (O283; proposal 0023 §5.4).
    if (tarnished && bundle != nullptr && !bundle->memories.empty()) {
      TalkMoment moment;
      for (const std::string& said : recap) moment.line += (moment.line.empty() ? "" : " ") + said;
      std::size_t from = split;  // the exchange before it
      while (from > 0 && conv->turns[from - 1].who != Turn::Who::Tarnished) --from;
      while (from > 0 && conv->turns[from - 1].who == Turn::Who::Tarnished) --from;
      for (std::size_t i = from; i < split; ++i) {
        moment.before += (moment.before.empty() ? "" : " / ") + conv->turns[i].text;
      }
      // A greeting, a thank-you or a farewell is about nothing: by meaning "Good morning." lies near all that ever
      // happened of a morning (WHY§2102).
      const bool courtesy = !recap.empty() && std::ranges::all_of(recap, [&](const std::string& said) {
        return only_courtesy(said, ctx.name);
      });
      if (courtesy) moment.line.clear(), moment.before.clear();
      // And beside what is said it is no part of it: "Good to see you again. Who lit the lamp, friend?" (address.hpp).
      if (const Knowledge* model = in->world.world_model; model != nullptr) {
        moment.line = model->said_to(conv->persona, moment.line);
      }
      moment.people = known.people;
      if (!courtesy) moment.keys = known.spoken;
      if (const proto::WorldSnapshot* s = snap(); s != nullptr && s->place) moment.place = s->place->place_id;
      for (const auto& [reply, ids] : conv->reminded) {
        if (reply != r.id && reply + 2 >= r.id) moment.lately.insert(moment.lately.end(), ids.begin(), ids.end());
      }
      RemindNote note = remind(*tarnished, bundle->memories, moment, in->world.meaning, in->world.memory_lines, proved,
                               &conv->moment_numbers);
      conv->reminded[r.id] = note.ids;
      out->reminded.push_back(std::move(note));
    }
    if (tarnished && bundle != nullptr && bundle->journal) {  // what it remembers of the others (MEM §4.3)
      std::vector<std::string> towards;
      if (const auto l = bundle->lived ? lived_of(*bundle->lived) : std::nullopt) {
        const auto by_record = [this](std::string_view id) {
          const auto i = cast()->find(id);
          return i ? cast()->persona(*i).display_name_fallback : std::string();
        };
        towards = in->world.names_for ? lived_towards(*l, known.people, in->world.names_for(conv->persona))
                                      : lived_towards(*l, known.people, by_record);
      }
      add_others(*tarnished, *bundle->journal, known.people, towards, bundle->memories);
    }
    // What they talked through before this talk, save what this one has come back to: that is open again.
    if (tarnished && bundle != nullptr && in->world.world_model != nullptr) {
      std::vector<std::string> titles;
      for (auto id = bundle->settled.rbegin(); id != bundle->settled.rend(); ++id) {
        const auto open = [&id](const std::vector<std::string>& of) {
          return std::find(of.begin(), of.end(), *id) != of.end();
        };
        if (!open(conv->settled) && !open(known.asked.told)) titles.push_back(in->world.world_model->record_title(*id));
      }
      add_settled(*tarnished, titles);
    }
    auto rendered = parts.prompt.render(ctx);
    if (!rendered) return false;
    // The light check (O224): the persona's keys that this prompt, the Tarnished's quoted lines left out, holds no
    // form of; the regeneration's prompt is its own, so its keys are worked out again.
    r.light = in->world.light != nullptr ? light_for(*in->world.light, conv->persona_id, rendered->messages) : nullptr;
    open_lint(r);
    note_knowledge(known, rendered->topics_trimmed);
    if (!known.spoken.empty()) conv->reply_keys[r.id] = known.spoken;
    if (!known.asked.told.empty()) conv->reply_told[r.id] = known.asked.told;
    r.request = next_request++;
    r.live = true;
    std::vector<std::string> titles = std::move(rendered->titles);  // and those chosen before, in the talk's turns
    for (const std::string& t : conv->titles_said) {
      if (std::find(titles.begin(), titles.end(), t) == titles.end()) titles.push_back(t);
    }
    proto::ChatRequest request = dialogue_request(std::move(*rendered));
    out->calls.push_back(CallNote{CallNote::What::Sent, r.request, conv->id, r.id, request.slot, conv->name,
                                  r.passage ? r.passage->text() : std::string(), {}, std::move(titles)});
    for (const NameReading& n : known.asked.read) {
      out->calls.push_back(CallNote{CallNote::What::NameRead, r.request, conv->id, r.id, {}, {}, n.typed, n.name});
    }
    for (const NameReading& w : known.asked.slips) {
      out->calls.push_back(CallNote{CallNote::What::WordRead, r.request, conv->id, r.id, {}, {}, w.typed, w.name});
    }
    out->requests.push_back(proto::LlmRequest::chat(r.request, std::move(request)));
    return true;
  }

  // NPC §9.2 (O97): a line sent with no one named, which two or more may answer, waits for the addressee decision;
  // any other goes to the header's target at once. `aloud`: the player's voice has it already.
  void dispatch(std::string line, bool addressed, std::optional<proto::Clock> time = {}, bool aloud = false) {
    if (!aloud && !unspoken(line)) say_mine(line);
    if (addressed) {
      if (chosen.how.empty()) chosen = {"named", 0};  // else picked already, and moved here
    } else if (pick(line)) {
      return;
    }
    answer(std::move(line), std::nullopt, time);
  }

  void send_queued() {
    std::string q = std::move(*conv->queued);
    const bool addressed = conv->queued_addressed;
    conv->queued.reset();
    conv->queued_addressed = false;
    dispatch(std::move(q), addressed);
  }

  // §9.2: who may answer the line besides the header's target (profiled NPCs who hear the Tarnished and would open a
  // conversation now, within the talk key's 8 m unless nobody has been addressed yet or they are looked at), the target
  // and the 11 nearest of them under labels A, B, … by distance, each with the signs a line's addressee is read by, as
  // SkyrimNet's selector has them (O255); one call on the `decisions` slot, due by its first-token bound. False: no call (one may answer, the
  // slot unusable, or speech gated), and the target answers at once.
  bool pick(const std::string& line) {
    const ConversationWorld& w = in->world;
    chosen = {};
    if (!w.speech || w.dormant || snap() == nullptr || cast() == nullptr) return false;
    std::vector<const Candidate*> who = willing(conv->hearing);  // the nearest first, those with no body last
    const Candidate* own = candidate_of(conv->handle);
    if (own != nullptr) who.insert(who.begin(), own);
    const Candidate* looked = looked_at(who);
    // Once somebody has been addressed, only those within the talk key's reach may take the line from them, and one
    // farther off whom the Tarnished turns to.
    if (!conv->spoke_up || conv->player_lines > 0) {
      std::erase_if(who, [&](const Candidate* c) {
        return c != own && c != looked && snap()->chars[c->chr].dist_m > T::kReachM;
      });
    }
    if (who.size() > kAddresseeMaxOptions) who.resize(kAddresseeMaxOptions);
    const bool alone = std::none_of(who.begin(), who.end(), [&](const Candidate* c) { return c != own; });
    chosen = {alone ? "alone" : "no_model", std::max<std::size_t>(who.size() + (own == nullptr ? 1 : 0), 1)};
    if (alone || !w.decisions) return false;
    // Whom they were talking with a moment ago: with nobody addressed yet, the line may go on from there.
    const Candidate* was = conv->spoke_up && conv->player_lines == 0 ? parted_from(who) : nullptr;
    struct Option {
      std::size_t persona = 0;
      float dist = 0;
      proto::ChrHandle handle;
      bool bodiless = false, looked = false, was = false;
    };
    std::vector<Option> options;
    for (const Candidate* c : who) {
      const proto::Chr& ch = snap()->chars[c->chr];
      options.push_back(Option{c->binding.persona, ch.dist_m, ch.handle, presence_of(*c).has_value(), c == looked, c == was});
    }
    if (own == nullptr) options.push_back(Option{conv->persona, 0, conv->handle});  // out of sight for a moment
    std::sort(options.begin(), options.end(), [](const Option& a, const Option& b) {
      return std::tie(a.dist, a.handle) < std::tie(b.dist, b.handle);
    });
    AddresseeInput a;
    a.line = line;
    a.open = conv->spoke_up && conv->player_lines == 0;
    Active::Picking p;
    for (std::size_t i = 0; i < options.size(); ++i) {
      const Option& it = options[i];
      const Persona& per = cast()->persona(it.persona);
      AddresseeOption o;
      o.key = std::string(1, static_cast<char>('A' + i));
      o.name = it.persona == conv->persona ? conv->name : shown(it.persona);  // as the player reads it
      o.also = called_by(per, o.name);
      o.summary = per.summary_at(stage_of(it.persona));
      o.metres = it.bodiless ? 0 : static_cast<int>(std::max(1.0f, std::round(it.dist)));
      o.companion = it.bodiless;
      if (it.persona == conv->persona) a.target = o.key;
      if (it.looked) a.looked = o.key;
      if (it.was) a.parted = o.key;
      p.keys.emplace_back(o.key, per.id);
      a.options.push_back(std::move(o));
    }
    for (auto it = conv->turns.rbegin(); it != conv->turns.rend(); ++it) {
      if (it->who == Turn::Who::Persona) {
        a.last = it->text;
        break;
      }
    }
    if (was != nullptr && !a.last) {  // the last they said then
      for (auto it = history.rbegin(); it != history.rend(); ++it) {
        if (it->line.who != proto::HistoryLine::Who::Npc || it->persona != parted->persona) continue;
        a.last = it->line.text;
        break;
      }
    }
    p.request = next_request++;
    p.line = line;
    p.sent = now;
    p.time = snap()->clock;
    p.deadline = now + std::max<Mono>(w.decisions_bound_ms, 1);
    p.rule = a.target;
    out->requests.push_back(proto::LlmRequest::decision(p.request, addressee_call(a, w.decision_prompts)));
    CallNote sent{CallNote::What::Decision, p.request, conv->id, 0, std::string(proto::kDecisions), {}, {}};
    if (is_entry(line)) sent.titles.push_back(line);  // typed word for word: it is asked about as it stands
    out->calls.push_back(std::move(sent));
    decision_calls.push_back(p.request);
    if (decision_calls.size() > kDecisionCallsKept) decision_calls.pop_front();
    conv->picking = std::move(p);
    conv->idle_from = now;
    return true;
  }

  // §9.2: the pick. The header's target answers as before; another, still within hearing and willing, takes the line
  // in a conversation of its own (retarget after the page up, as `@` does). Any other key, a miss or the deadline: the
  // header's target.
  void picked(const std::string& key, std::string_view how) {
    Active::Picking p = std::move(*conv->picking);
    conv->picking.reset();
    chosen = {how, p.keys.size()};
    std::string id = conv->persona_id;
    for (const auto& [k, persona] : p.keys) {
      if (k == key) id = persona;
    }
    if (id != conv->persona_id) {
      if (conv->retarget_line) {
        // A line with `@` moved the box while the pick ran: that one goes, and this waits before what was sent since.
        if (is_entry(p.line)) return;
        conv->retarget_draft = clean_line(p.line + " " + conv->retarget_draft.value_or(std::string()));
        return;
      }
      if (const Candidate* c = hearer(id); c != nullptr && would_open(*c)) {
        conv->retarget = snap()->chars[c->chr].handle;
        conv->retarget_line = std::move(p.line);
        conv->retarget_time = p.time;
        conv->retarget_aloud = true;
        if (conv->queued && !is_entry(*conv->queued)) conv->retarget_draft = std::move(conv->queued);
        conv->queued.reset();
        conv->queued_addressed = false;
        end(EndReason::Retarget, false);
        return;
      }
    }
    answer(std::move(p.line), p.sent, p.time);
  }

  // `time`: a picked line's, the game's clock when it was sent; otherwise the line takes the clock as it commits.
  // What the last reply told of the game's own lines (proposal 0017 §5), by what of it came on screen.
  void told() {
    if (!conv->given) return;
    const std::vector<std::uint32_t> ids = conv->telling.replied(conv->given->passage, conv->given->said);
    out->told.insert(out->told.end(), ids.begin(), ids.end());
    conv->told_lines.insert(conv->told_lines.end(), ids.begin(), ids.end());
    conv->given.reset();
  }

  // The marks of the game's own lines told in the talks before this one (memory.hpp).
  [[nodiscard]] std::vector<std::uint32_t> told_before() const {
    const MemoryBundle* b = in->world.store != nullptr ? in->world.store->bundle(conv->persona_id) : nullptr;
    return b != nullptr ? b->told : std::vector<std::uint32_t>();
  }

  // The game's own lines for a reply to tell: the partner's next passage, if they hold a talk of the game's own whose
  // lines ahead are known.
  std::optional<Passage> matter(proto::ReplyId reply) {
    told();
    const GameTalk* talk = in->world.game_talk;
    if (talk == nullptr || conv->handle.raw == 0 || talk->body != conv->handle) return std::nullopt;
    std::vector<std::uint32_t> before = talk->told;
    if (const std::vector<std::uint32_t> marks = told_before(); !marks.empty()) {
      for (const GameLine& l : talk->ahead) {
        const std::optional<std::uint32_t> mark = in->world.store->line_mark(l.id);
        if (mark && std::find(marks.begin(), marks.end(), *mark) != marks.end()) before.push_back(l.id);
      }
    }
    conv->telling.ahead(talk->ahead, before);
    std::optional<Passage> p = conv->telling.give();
    if (p) conv->given = Active::Given{reply, *p, {}};
    return p;
  }

  void answer(std::string line, std::optional<Mono> sent = std::nullopt, std::optional<proto::Clock> time = {}) {
    Commit c;
    c.kind = Commit::Kind::PlayerSaid;
    c.persona = conv->persona_id;
    c.text = line;
    const Trade trade = trade_of(line);
    if (trade != Trade::None) {
      c.text = trade == Trade::Buy ? kToTheirWares : kToOwnGoods;
    } else if (is_entry(line)) {
      c.text = kFromTheList;
      if (std::find(conv->titles_said.begin(), conv->titles_said.end(), line) == conv->titles_said.end()) {
        conv->titles_said.push_back(line);
      }
    }
    c.chosen = chosen.how;
    c.of = static_cast<std::uint8_t>(chosen.of);  // never above kAddresseeMaxOptions
    chosen = {};
    const PersonaRow* row = cast() != nullptr ? cast()->pack().row(conv->persona_id) : nullptr;
    c.own = row != nullptr && row->own;
    std::string turn = trade != Trade::None ? c.text : line;
    commit(std::move(c));
    ++conv->player_lines;
    ++conv->committed;
    said(proto::HistoryLine::Who::Tarnished, conv->name, conv->persona_id, line, conv->id, 0, time);
    conv->turns.push_back(Turn{Turn::Who::Tarnished, std::move(turn), trade});
    conv->idle_from = now;
    if (!in->world.speech || in->world.dormant) {  // C4: nothing goes out while gated
      failure(ToastClass::Provider, proto::ToastLevel::Error, kNoModel);
      return;
    }
    ReplyRun r;
    r.id = conv->next_reply++;
    r.submitted = sent.value_or(now);
    r.passage = matter(r.id);
    conv->reply = std::move(r);
    open_parts(*conv->reply);
    if (!send(*conv->reply)) failure(ToastClass::Provider, proto::ToastLevel::Error, kNoPrompt);
  }

  // NPC §6.2: the "…" page, never acknowledged or committed, and a toast; back to Open. A queued line goes next.
  void failure(ToastClass cls, proto::ToastLevel level, std::string_view text) {
    conv->failure_reply = conv->reply ? conv->reply->id : conv->next_reply++;
    if (conv->reply) {
      cancel_request(*conv->reply);
      if (conv->reply->lint) conv->tally = conv->reply->lint->tally();
      conv->reply.reset();
    }
    conv->failure_until = now + T::kFailureMs;
    toast(cls, level, text);
    if (conv->queued) {
      send_queued();
    }
  }

  void failure_for(proto::ErrorClass e) {
    switch (e) {
      case proto::ErrorClass::Auth:
        failure(ToastClass::Auth, proto::ToastLevel::Error, kKeyRejected);
        return;
      case proto::ErrorClass::RateLimited:
        failure(ToastClass::RateLimit, proto::ToastLevel::Error, kRateLimited);
        return;
      case proto::ErrorClass::FirstTokenTimeout:
      case proto::ErrorClass::TotalTimeout:
        failure(ToastClass::Timeout, proto::ToastLevel::Error, kTimedOut);
        return;
      case proto::ErrorClass::BadRequest:  // a model it does not have, above all: the page says what to do
        failure(ToastClass::Provider, proto::ToastLevel::Error, kRequestRefused);
        return;
      default:
        failure(ToastClass::Provider, proto::ToastLevel::Error, kProviderFailed);
        return;
    }
  }

  // ---- The model's events ----

  void on_llm(const proto::LlmEvent& e) {
    // ARCH §11.8: every decision call's end, its pick taken or not (a late one was cancelled), for its row.
    if (e.kind == proto::EventKind::Ended && e.pick) {
      if (const auto it = std::find(decision_calls.begin(), decision_calls.end(), e.id); it != decision_calls.end()) {
        decision_calls.erase(it);
        out->decided.push_back(*e.pick);
      }
    }
    if (conv && conv->picking && e.id == conv->picking->request) {
      if (e.kind == proto::EventKind::Ended) {
        const bool answered = e.pick && e.pick->by != proto::DecidedBy::Rules;
        const std::string_view how = answered ? "model" : e.pick && e.pick->miss ? "missed" : "failed";
        picked(e.pick ? e.pick->key : conv->picking->rule, how);
      }
      return;
    }
    if (!conv || !conv->reply || !conv->reply->live || e.id != conv->reply->request) return;  // a cancelled one's
    ReplyRun& r = *conv->reply;
    switch (e.kind) {
      case proto::EventKind::Delta: {
        std::vector<Sentence> sentences;
        const Flow flow = r.stream->feed(e.text, sentences);
        note_recall(r);
        const proto::RequestId request = r.request;
        if (!r.sentences_done) take(r, sentences);
        // The lint may have regenerated (a new request) or failed the reply (none, or the queued line's).
        if (conv && conv->reply && conv->reply->request == request && r.live && !r.sentences_done) {
          if (flow == Flow::IntentOnly) stream_ended(r);
          if (flow == Flow::Stop) {
            cancel_request(r);
            stream_ended(r);
          }
        }
        return;
      }
      case proto::EventKind::Reset:
        if (r.pages.empty() && !r.on_screen && r.said == 0) {
          open_parts(r);  // nothing of it is up: start the reply again
        } else {
          r.stream->withdraw();
        }
        return;
      case proto::EventKind::Ended: {
        r.live = false;
        const proto::ErrorClass err = e.chat ? e.chat->error : e.error();
        if (err == proto::ErrorClass::None || r.kept_any) {
          std::vector<Sentence> sentences;
          r.stream->finish(sentences);
          note_recall(r);
          const proto::RequestId request = r.request;
          if (!r.sentences_done) take(r, sentences);
          if (conv && conv->reply && conv->reply->request == request && !r.sentences_done && !r.live) stream_ended(r);
          return;
        }
        if (err == proto::ErrorClass::Cancelled) return;
        failure_for(err);
        return;
      }
      default:
        return;
    }
  }

  void end_sentences(ReplyRun& r) {
    if (r.sentences_done) return;
    r.sentences_done = true;
    r.pager->end();
    aloud(r);
  }

  // No sentence follows from the stream (it ended, or the sanitizer said so). A reply that shows nothing of the
  // model's for a reason of its own text is a hard hit of its first sentence (§8.4: regenerate once, then deflect),
  // not the provider's error path: one the opener rule left with interjections alone (WHY§809), or one with a Recall
  // line and nothing after it (O181), the line never closed among them: the model stopped there, or went on with the
  // answer in the same line (WHY 1885). The second try after such a line asks for no Recall line: a model that lost the
  // answer to it once does so again, and the player got a deflection (WHY§2103). Any other ends its sentences; one with
  // none goes the provider's path.
  void stream_ended(ReplyRun& r) {
    // Twice the same: better said again than not at all, or than the two or three words beside it ("I am not."), which
    // say nothing alone (the owner, 2027-01-02).
    if (r.kept_words < kThoughtWords && !r.sentences_done && !r.held.empty()) {
      std::vector<Sentence> held = std::exchange(r.held, {});
      if (r.kept_any) {  // beside something said: as much as makes a thought of it, no more
        std::size_t words = r.kept_words, n = 0;
        while (n < held.size() && words < kThoughtWords) words += reply_words(held[n++].text);
        held.resize(n);
      }
      out->again.push_back(AgainNote{conv->id, r.id, AgainNote::What::Kept, static_cast<std::uint32_t>(held.size())});
      r.own_said.clear();
      const proto::RequestId request = r.request;
      take(r, held);
      if (!conv || !conv->reply || conv->reply->request != request) return;  // the lint failed the reply, or asked anew
    }
    if (!r.kept_any && !r.sentences_done) {
      LintAction action = r.lint->end().action;
      if (action == LintAction::Pass && r.stream->recall_line()) {
        action = LintAction::Regenerate;
        r.plainly = true;
      }
      if (action == LintAction::Regenerate && !r.regenerated) return regenerate(r, std::nullopt);
      if (action == LintAction::Regenerate || action == LintAction::Deflect) return deflect(r);
    }
    end_sentences(r);
  }

  // The reply's Recall line, once whole: to the calls' record alone, for the reply's trace (O181; never shown).
  void note_recall(ReplyRun& r) {
    if (r.recall_noted) return;
    std::optional<RecallLine> line = r.stream->recall_line();
    if (!line) return;
    r.recall_noted = true;
    out->calls.push_back(
        CallNote{CallNote::What::RecallLine, r.request, conv->id, r.id, {}, {}, std::move(line->text)});
  }

  // Each sentence through the lint and into the pager, in order (NPC §8.2 steps 8 to 11, §8.4).
  void take(ReplyRun& r, std::vector<Sentence>& sentences) {
    for (Sentence& s : sentences) {
      if (r.sentences_done) return;
      if (!r.own_said.empty() && says_again(s.text, {}, r.own_said) && !(r.kept_any && a_refrain(s.text))) {
        // Word for word what they said before (the owner, 2026-12-28): the reply once more, told so; later in a reply,
        // or on that second try, the sentence is left out, and held in case nothing else comes.
        const bool anew = !r.kept_any && !r.regenerated;
        out->again.push_back(AgainNote{conv->id, r.id, anew ? AgainNote::What::Anew : AgainNote::What::LeftOut, 1});
        if (anew) {
          r.repeated = true;
          regenerate(r, std::nullopt);
          return;
        }
        r.held.push_back(std::move(s));
        continue;
      }
      const LintVerdict v = r.lint->check(s);
      if (v.hit == HardList::Light && r.light) {  // O224: the catch on the call's row, by its keys' short ids alone
        const proto::LightEnd end = v.action == LintAction::Stop                           ? proto::LightEnd::Cut
                                    : v.action == LintAction::Regenerate && !r.regenerated ? proto::LightEnd::Again
                                                                                           : proto::LightEnd::Aside;
        out->calls.push_back(CallNote{CallNote::What::Light, r.request, conv->id, r.id, proto::to_string(end), {},
                                      light_catch(light_keys_in(s.text, *r.light))});
      }
      switch (v.action) {
        case LintAction::Pass: {
          const std::size_t words = reply_words(s.text);
          const Take t = r.pager->push(std::move(s));
          if (t != Take::Over) {
            r.kept_any = true;
            r.kept_words += words;
            aloud(r);
          }
          if (t != Take::Kept) {  // the reply is full (§8.5): Full, or Over when no Full came first
            cancel_request(r);
            end_sentences(r);
            return;
          }
          break;
        }
        case LintAction::Drop:
          break;
        case LintAction::Regenerate:
          if (!r.regenerated) {
            regenerate(r, v.hit);
            return;
          }
          [[fallthrough]];
        case LintAction::Deflect:
          deflect(r);
          return;
        case LintAction::Stop:
          cancel_request(r);
          end_sentences(r);
          return;
      }
    }
  }

  // §8.4: cancel, and resend once with block 11's reminder; a fresh first-token timer, the same 20 s total.
  void regenerate(ReplyRun& r, std::optional<HardList> hit) {
    cancel_request(r);
    if (!in->world.speech || in->world.dormant) {  // C4, and Pause AI: nothing goes out below L3, a resend neither
      failure(ToastClass::Provider, proto::ToastLevel::Error, kNoModel);
      return;
    }
    r.regenerated = true;
    r.reminder = hit;  // none for a reply that showed nothing of its own (WHY§809, O181): the same prompt again
    open_parts(r);
    if (!send(r)) failure(ToastClass::Provider, proto::ToastLevel::Error, kNoPrompt);
  }

  // §8.4: the persona's own deflection in place of the reply (content, never an invented answer).
  void deflect(ReplyRun& r) {
    cancel_request(r);
    // The model's answer is withheld: what shows is the persona's own line (the calls' record reads it not shown).
    out->calls.push_back(CallNote{CallNote::What::Withheld, r.request, conv->id, r.id, {}, {}, {}});
    const Persona& p = cast()->persona(conv->persona);
    const std::vector<std::string>& lines = p.deflections_at(stage_of(conv->persona));
    if (lines.empty()) {
      failure(ToastClass::Provider, proto::ToastLevel::Error, kProviderFailed);
      return;
    }
    // The least recently used line in this session (DeflectionRing; the store keeps its order per journey, v0.3).
    auto ring = rings.find(conv->persona_id);
    if (ring == rings.end()) ring = rings.emplace(conv->persona_id, DeflectionRing(lines.size())).first;
    if (ring->second.order().size() != lines.size()) ring->second = DeflectionRing(lines.size());
    Sentence s;
    s.text = lines[ring->second.next().value_or(0) % lines.size()];
    if (r.pager->push(std::move(s)) != Take::Over) r.kept_any = true;
    end_sentences(r);
  }

  // ---- The surfaces' events ----

  void on_page_shown(const proto::UiEvent::PageShown& e) {
    const Mono t = std::min<Mono>(e.t_ms, now);
    if (conv && e.page.conv == conv->id) {
      if (conv->reply && e.page.reply == conv->reply->id) {
        ReplyRun& r = *conv->reply;
        if (!r.on_screen || *r.on_screen != e.page.index || r.shown_at) return;  // a duplicate, or not the page up
        r.shown_at = t;
        say(r, unsaid(r, e.page.index));
        r.acked = static_cast<std::uint8_t>(e.page.index + 1);
        // §6.3: the queued line goes when the reply's last page starts showing, so generation overlaps the reading.
        if (r.pages[e.page.index].last && conv->queued) {
          to_tail(r, r.pages[e.page.index].hold_ms);
          send_queued();
        }
        return;
      }
      if (conv->tail && conv->tail->view.id == e.page && !conv->tail->shown_at) {
        conv->tail->shown_at = t;
        const Tail& tail = *conv->tail;
        const std::uint8_t at = tail.first ? 0 : std::max<std::uint8_t>(e.page.index, 1);
        if (!tail.unsaid.empty()) commit_text(e.page.reply, at, tail.unsaid);
      }
      return;
    }
    // §8.7 item 4: the last reply's acks, 500 ms after an end.
    for (auto it = grace.begin(); it != grace.end(); ++it) {
      if (it->conv == e.page.conv && it->reply == e.page.reply && it->index == e.page.index && now <= it->until) {
        Commit c;
        c.kind = it->first ? Commit::Kind::NpcSaid : Commit::Kind::NpcPage;
        c.conv = it->conv;
        c.reply = it->reply;
        c.page = it->index;
        c.persona = it->persona;
        c.text = it->text;
        if (c.kind == Commit::Kind::NpcSaid) {
          c.cue = it->cue;
          c.keys = it->keys;
        }
        commit(std::move(c));
        grace.erase(it);
        return;
      }
    }
  }

  // A reply's words as they show, page by page (`index` 0: its first).
  void commit_text(proto::ReplyId reply, std::uint8_t index, const std::string& text) {
    Commit c;
    c.kind = index == 0 ? Commit::Kind::NpcSaid : Commit::Kind::NpcPage;
    c.reply = reply;
    c.page = index;
    c.persona = conv->persona_id;
    c.text = text;
    if (index == 0) {
      if (const auto cue = conv->reply_cue.find(reply); cue != conv->reply_cue.end()) c.cue = cue->second;
      if (const auto keys = conv->reply_keys.find(reply); keys != conv->reply_keys.end()) c.keys = keys->second;
    }
    commit(std::move(c));
    if (conv->given && conv->given->reply == reply) conv->given->said += (index == 0 ? "" : " ") + text;
    if (index == 0) {
      ++conv->committed;
      if (const auto it = conv->reply_told.find(reply); it != conv->reply_told.end()) settle(conv->settled, it->second);
      said(proto::HistoryLine::Who::Npc, conv->name, conv->persona_id, text, conv->id, reply);
      conv->turns.push_back(Turn{Turn::Who::Persona, text});
    } else {
      // A later page: its reply's line, wherever it stands (the Tarnished's queued line may have followed it).
      for (auto it = history.rbegin(); it != history.rend(); ++it) {
        if (it->conv == conv->id && it->reply == reply) {
          it->line.text += ' ' + text;
          break;
        }
      }
      for (auto it = conv->turns.rbegin(); it != conv->turns.rend(); ++it) {
        if (it->who != Turn::Who::Persona) continue;  // the Tarnished's line may have followed it here too
        it->text += ' ' + text;
        break;
      }
    }
  }

  // Who hears the Tarnished now (proposal 0012 §3.2): those gone leave the list, newcomers join at its end, nearest
  // first among those who came on the same step.
  void listen() {
    if (free) hear(free->hearing, std::nullopt);
    if (conv && in->world.hearing && cast() != nullptr) conv->partner_hears = hear(conv->hearing, conv->persona);
  }

  // Who hears the Tarnished now, besides `partner`, into `hearing`: the newcomers at its end. Whether `partner` does.
  bool hear(std::vector<std::size_t>& hearing, std::optional<std::size_t> partner) const {
    if (!in->world.hearing || cast() == nullptr) return false;
    const std::vector<std::size_t> now_in = in->world.hearing(partner);
    const auto has = [](const std::vector<std::size_t>& v, std::size_t p) {
      return std::find(v.begin(), v.end(), p) != v.end();
    };
    std::erase_if(hearing, [&](std::size_t p) { return !has(now_in, p); });
    for (const std::size_t p : now_in) {
      if (p != partner && !has(hearing, p)) hearing.push_back(p);
    }
    return partner && has(now_in, *partner);
  }

  // A committed line into the history (proposal 0012 §3.2, §3.3): the Tarnished's for `partner`, an NPC's for the
  // Tarnished, each with the game's clock as the newest snapshot read it.
  void said(proto::HistoryLine::Who who, const std::string& partner, const std::string& persona,
            const std::string& text, proto::ConvId c, proto::ReplyId reply, std::optional<proto::Clock> at = {}) {
    proto::HistoryLine l;
    l.who = who;
    l.text = text;
    if (who == proto::HistoryLine::Who::Npc) {
      l.speaker = partner;
      l.to = proto::HistoryLine::Who::Tarnished;
    } else {
      l.to = proto::HistoryLine::Who::Npc;
      l.listener = partner;
    }
    if (at) {
      l.time = at;
    } else if (snap() != nullptr) {
      l.time = snap()->clock;
    }
    history.push_back(Said{std::move(l), persona, c, reply});
    while (history.size() > kHistoryCap) history.pop_front();
  }

  [[nodiscard]] Tail tail_of(ReplyRun& r, Mono stay) const {
    Tail t;
    t.view = page_view(r, *r.on_screen);
    t.unsaid = r.shown_at ? std::string() : unsaid(r, *r.on_screen);
    t.first = r.commits == 0;
    t.shown_at = r.shown_at;
    t.stay_ms = stay;
    t.created = now;
    t.share = share(r, *r.on_screen);
    t.voiced = std::move(r.voiced);
    return t;
  }

  // The reply's page up becomes the tail, staying `stay` from its first frame; the reply itself is done.
  void to_tail(ReplyRun& r, Mono stay) {
    conv->tail = tail_of(r, stay);
    cancel_request(r);
    if (r.lint) conv->tally = r.lint->tally();
    conv->reply.reset();
  }

  // A line being written: the two minutes without one begin again (§5.7), so no box closes under the player's hands.
  void on_typing() {
    if (free) free->since = now;
    if (conv && conv->box_open) conv->idle_from = now;
  }

  void on_skip(const proto::UiEvent::Skip& e) {
    if (!conv) return;
    if (mine && conv->reply && !conv->reply->on_screen && !conv->tail) return mine.reset();  // the answer comes at once
    if (conv->reply && conv->reply->on_screen && conv->reply->shown_at &&
        e.page == proto::PageId{conv->id, conv->reply->id, *conv->reply->on_screen}) {
      ReplyRun& r = *conv->reply;
      const Mono end = std::max(*r.shown_at + T::kSkipMinMs, now);
      const Mono hold = end - *r.shown_at;
      r.pages[*r.on_screen].hold_ms = static_cast<std::uint32_t>(std::min<Mono>(hold, r.pages[*r.on_screen].hold_ms));
      if (r.voiced) r.voiced->skip(share(r, *r.on_screen), now);
      return;
    }
    if (conv->tail && conv->tail->shown_at && e.page == conv->tail->view.id) {
      const Mono end = std::max(*conv->tail->shown_at + T::kSkipMinMs, now);
      conv->tail->stay_ms = std::min(conv->tail->stay_ms, end - *conv->tail->shown_at);
      if (conv->tail->voiced) conv->tail->voiced->skip(conv->tail->share, now);
    }
  }

  void on_close(const proto::UiEvent::Close& e) {
    if (free) {
      const bool held = e.reason != proto::CloseReason::Refused && e.reason != proto::CloseReason::NotNow;
      free.reset();
      if (held) keep_draft({}, e.draft);
      if (!held) toast(ToastClass::Input, proto::ToastLevel::Info, input_refusal(e.reason, e.detail));
      if (e.reason == proto::CloseReason::Fault) toast(ToastClass::Fault, proto::ToastLevel::Error, kBoxFault);
      return;
    }
    if (!conv) {
      if (e.reason == proto::CloseReason::Shut && shut_for && now - shut_for->second <= 5000) {
        box_closed(shut_for->first, e.draft);
        shut_for.reset();
      }
      return;
    }
    // Esc acts on the box only while it is open (WHY§461): with the box closed the key is the game's, and no press
    // stops a reply that paces.
    if (e.reason == proto::CloseReason::Escape && !conv->box_open) return;
    if (conv->box_open) conv->gone = false;  // the player's own closing, not the line's
    conv->box_open = false;
    // A box refused at its opening never held input: the store's copy of its draft stays as it was (kept_draft).
    if (e.reason != proto::CloseReason::Refused && e.reason != proto::CloseReason::NotNow) {
      box_closed(conv->persona_id, e.draft);
    }
    switch (e.reason) {
      case proto::CloseReason::Escape: {
        const bool pending = conv->reply.has_value() || conv->tail.has_value();
        if (pending) {
          conv->esc_closed = true;  // the first: the reply finishes pacing, then the conversation ends
        } else {
          end(EndReason::Closed, false);
        }
        return;
      }
      case proto::CloseReason::Refused:
      case proto::CloseReason::NotNow:
        toast(ToastClass::Input, proto::ToastLevel::Info, input_refusal(e.reason, e.detail));
        if (conv->player_lines == 0) end(EndReason::Closed, true);
        return;
      case proto::CloseReason::Fault:
        toast(ToastClass::Fault, proto::ToastLevel::Error, kBoxFault);
        end(EndReason::Fault, true);
        return;
      case proto::CloseReason::FocusLost:
      case proto::CloseReason::InputLost:
      case proto::CloseReason::Shut:
      case proto::CloseReason::OpenPage:  // the player went to the box's settings' page (proposal 0012 §3.6)
        return;  // the box is closed and its draft kept; the reply paces on
    }
  }

  // ---- Endings ----

  void end(EndReason why, bool at_once) {
    if (!conv) return;
    if (!at_once) {
      // After the current page: the stream stops and what is not up is dropped; the page up plays out.
      conv->ending = true;
      conv->end_reason = why;
      keep_waiting(false);  // a pick may still come while the page up plays out
      if (conv->reply) {
        ReplyRun& r = *conv->reply;
        if (r.on_screen) {
          to_tail(r, r.pages[*r.on_screen].hold_ms);
        } else {
          cancel_request(r);
          conv->reply.reset();
        }
      }
      if (!conv->tail) finish(why);
      return;
    }
    // At once: what is up but not yet acknowledged may still be acknowledged for 500 ms (§8.7 item 4).
    if (conv->reply) {
      ReplyRun& r = *conv->reply;
      cancel_request(r);
      if (std::string left = r.on_screen && !r.shown_at ? unsaid(r, *r.on_screen) : std::string(); !left.empty()) {
        const auto cue = conv->reply_cue.find(r.id);
        const auto keys = conv->reply_keys.find(r.id);
        const bool first = r.commits == 0;
        grace.push_back(Grace{conv->id, r.id, conv->persona_id, *r.on_screen, first, std::move(left),
                              now + T::kGraceMs, cue != conv->reply_cue.end() && first ? cue->second : std::string(),
                              keys != conv->reply_keys.end() && first ? keys->second : std::vector<std::string>()});
      }
    }
    if (conv->tail && !conv->tail->shown_at && !conv->tail->unsaid.empty()) {
      const proto::PageId id = conv->tail->view.id;
      const bool first = conv->tail->first;
      std::string cue;
      std::vector<std::string> keys;
      if (const auto it = conv->reply_cue.find(id.reply); it != conv->reply_cue.end() && first) cue = it->second;
      if (const auto it = conv->reply_keys.find(id.reply); it != conv->reply_keys.end() && first) keys = it->second;
      grace.push_back(Grace{id.conv, id.reply, conv->persona_id, id.index, first, conv->tail->unsaid, now + T::kGraceMs,
                            std::move(cue), std::move(keys)});
    }
    finish(why);
  }

  void finish(EndReason why) {
    if (why != EndReason::Retarget) mine.reset();
    if (conv->reply) cancel_request(*conv->reply);
    told();
    keep_waiting(true);
    if (conv->picking) {  // §9.2: ended while picking: the line was never committed
      out->cancels.push_back(conv->picking->request);
      conv->picking.reset();
    }
    Commit c;
    c.kind = Commit::Kind::Ended;
    c.persona = conv->persona_id;
    c.reason = why;
    c.player_lines = conv->player_lines;
    c.committed = conv->committed;
    // Where the persona spoke first, "Thanks." may be the answer to something.
    // And to have looked at goods is nothing to remember: the memories were of "an item from their list".
    const auto matter = [&](const Turn& t) {
      return t.who == Turn::Who::Tarnished && t.trade == Trade::None && !only_courtesy(t.text, conv->name);
    };
    c.told = (!conv->turns.empty() && conv->turns.front().who != Turn::Who::Tarnished) ||
             std::ranges::any_of(conv->turns, matter);
    c.shown_context = shown_context_json();
    c.known = known_json();
    commit(std::move(c));
    // The memory job (a line of the player's answered, DESIGN §8.6) is v0.3's, with the store.
    ++epoch;
    quiet_until = now + T::kQuietBarksMs;
    out->ended = why;
    shut_for = std::make_pair(conv->persona_id, now);
    const std::optional<proto::ChrHandle> next = conv->retarget;
    std::optional<std::string> line = std::move(conv->retarget_line);
    const std::optional<proto::Clock> line_time = conv->retarget_time;
    const bool line_aloud = conv->retarget_aloud;
    std::optional<std::string> draft = std::move(conv->retarget_draft);
    const std::string was = conv->persona_id;
    const bool boxed = conv->box_open, went = conv->gone, by_esc = conv->esc_closed;
    if (conv->player_lines > 0) parted = Parted{was, now};
    past_titles = std::move(conv->titles);
    conv.reset();
    // A line that never went is their draft again: said, where no open box shows it.
    const auto kept = [&] {
      if (!boxed && line_waits(was)) toast(ToastClass::Status, proto::ToastLevel::Info, kLineKept);
    };
    const bool moves = next && why != EndReason::Fault;  // an error ends it here: nobody else's box opens after it
    if (!moves && !line) kept();
    if (next) {
      if (const Candidate* c2 = moves ? candidate_of(*next) : nullptr; c2 != nullptr && would_open(*c2)) {
        open(*c2);
        if (line) {
          // §3.5: the `@` line, the new conversation's first; the line was sent, so no draft comes back with the box.
          unshown(conv->persona_id);
          if (!boxed) {
            // The box went with the line, or the player closed it before the page up ended: it stays so, and they are
            // answered as the old partner would have answered. The line that waited is their draft, for its next opening.
            box_goes();
            conv->gone = went;
            conv->esc_closed = by_esc;
            if (draft) {
              const std::string waits = clean_line(kept_sent(conv->persona_id) + " " + *draft);
              keep_draft(conv->persona_id, waits, waits, true);
              draft.reset();
            }
          }
          dispatch(std::move(*line), true, line_time, line_aloud);  // named or picked already: never decided again
          if (draft && conv) conv->box_draft = std::move(*draft);
        }
      } else if (line) {
        // Gone, or an error, before the page up ended: the line is the old box's draft, with the one that waited behind
        // it, after what was sent before it and before what was typed since.
        if (is_entry(*line)) line->clear();
        const std::string sent = kept_sent(was), typed = kept_draft(was).substr(sent.size());
        std::string lines = clean_line(sent + " " + *line + " " + draft.value_or(std::string()));
        const std::string all = clean_line(lines + " " + typed);
        if (lines != sent) keep_draft(was, all, std::move(lines), true);
        kept();
      }
    }
  }

  // ---- Time passing ----

  void advance() {
    std::erase_if(grace, [&](const Grace& g) { return now > g.until; });
    std::erase_if(drafts, [&](const KeptDraft& d) { return now >= d.until; });
    if (free) return stand_by();
    if (!conv) return;
    if (in->world.memory_changed) return end(EndReason::Closed, true);
    if (in->world.gap_hold && in->world.in_world && !in->world.loading) return gap_hold();
    if (conv->picking && now >= conv->picking->deadline) {  // §9.2: late, so the header's target answers
      out->cancels.push_back(conv->picking->request);
      picked(conv->picking->rule, "late");
      if (!conv) return;
    }
    const ConversationWorld& w = in->world;
    if (w.loading) return end(EndReason::Travel, true);
    if (w.dormant || !w.in_world) return end(EndReason::Dormant, true);
    if (conv->gap_since) {
      gap_reopen();
      if (!conv) return;
    }
    if (!w.chat) return end(EndReason::Closed, true);  // features.chat turned off (ARCH §11.6: the next step)
    if (w.player_died || around.player_dead) return end(EndReason::Death, true);
    if (around.degraded) {
      toast(ToastClass::Degraded, proto::ToastLevel::Warning, kDegraded);
      return end(EndReason::Degraded, true);
    }
    // The partner (§5.7): unresolvable for 2 s, dead, hostile, at a muted or refusing stage, asleep.
    const Candidate* c = candidate_of(conv->handle);
    const bool same = c != nullptr && c->binding.persona == conv->persona;
    if (!same) {
      if (!conv->missing_since) conv->missing_since = now;
      if (now - *conv->missing_since >= T::kUnresolvedMs) return end(EndReason::NpcState, true);
    } else {
      conv->missing_since.reset();
      const PartnerFacts f = facts_of(*c);
      const Conscious st = f.persona->state_at(f.stage);
      if (f.chr->dead || f.hostile || f.muted || f.persona->chat_at(f.stage) != ChatMode::Allowed ||
          st == Conscious::Asleep || st == Conscious::Senseless) {
        return end(EndReason::NpcState, true);
      }
      // The game's own talk with them, which the player asked for: its list is not to find ours still open.
      if (in->world.begun == conv->handle) return end(EndReason::NativeTalk, true);
      // Native talk with the partner: the one the game's record names, or, while it names nobody (and before S3), any
      // native talk while the partner is within 3 m. Another's holds the pages (hold()).
      // A line that nobody asked for, called out while the box holds the keyboard, is no talk begun with them: it holds
      // the pages as another's does. So does one called out while the reply to a line comes, its box gone with it.
      const bool called =
          around.native_called && (conv->box_open || (conv->gone && (conv->picking.has_value() || pacing())));
      if (around.native && !called &&
          (around.native_by ? *around.native_by == conv->handle : f.chr->dist_m <= T::kNativePartnerM)) {
        return end(EndReason::NativeTalk, true);
      }
      if (f.chr->dist_m > conv->leave_m) {
        if (!conv->far_since) conv->far_since = now;
        if (now - *conv->far_since >= T::kWalkAwayMs) return end(EndReason::WalkedAway, true);
      } else {
        conv->far_since.reset();
      }
    }
    // Danger (§5.4): the box closes at once, input released, the draft kept; pages shown pace on. Any failing clause of
    // safe_context closes the box; only a threat (the Tarnished down or riding, a boss, combat, hostiles near) counts
    // towards the 10 s that end the conversation: a menu or a hidden overlay holds the pages instead (§5.8, 30 s),
    // and a model that is not ready leaves the conversation open, to its idle timer (impl).
    // A game banner never closes an open box (O108): it holds the pages (w.hidden) and stops only the opening.
    Surroundings open_around = around;
    open_around.banner = false;
    const std::optional<Unsafe> unsafe = safe_context(open_around);
    const bool threat = hp_dropped || w.player_died ||
                        (unsafe && *unsafe != Unsafe::Menu && *unsafe != Unsafe::NotActive);
    if ((unsafe || threat) && conv->box_open) {
      conv->box_open = false;  // the overlay answers Close{Shut} with the draft
      toast(ToastClass::Danger, proto::ToastLevel::Info, kMomentPassed);
    }
    const bool threat_lasts = unsafe && *unsafe != Unsafe::Menu && *unsafe != Unsafe::NotActive;
    if (threat) {
      if (!conv->danger_since) conv->danger_since = now;
    } else if (!threat_lasts) {
      conv->danger_since.reset();
    }
    if (conv->danger_since && threat_lasts && now - *conv->danger_since >= T::kDangerMs) {
      return end(EndReason::Danger, true);
    }
    hold();
    if (!conv) return;
    if (conv->hold == Hold::None && now - conv->idle_from >= T::kIdleMs) return end(EndReason::Idle, true);
    if (conv->hold == Hold::None) {
      pump();
    } else {
      quieten();
    }
    box_says();
  }

  // What is said falls silent for now, as its page leaves the screen: the page that comes back is said again.
  void quieten() {
    mine.reset();
    if (conv->reply && conv->reply->voiced) conv->reply->voiced->hold();
    if (conv->tail && conv->tail->voiced) conv->tail->voiced->hold();
  }

  [[nodiscard]] bool pacing() const {
    return conv->reply.has_value() || conv->tail.has_value();
  }

  // The talk's timers stood still since `paused`, and move on by that time. One set meanwhile (the player's line, sent
  // while the pages were held) moves by its own share of it alone: past `now` it would read as an hour gone by.
  void move_on(Mono paused) {
    const auto on = [&](Mono& since) { since += now - std::max(since, paused); };
    on(conv->idle_from);
    if (conv->reply) {
      on(conv->reply->submitted);
      if (conv->reply->shown_at) on(*conv->reply->shown_at);
      on(conv->reply->published_at);
    }
    if (conv->tail) {
      if (conv->tail->shown_at) on(*conv->tail->shown_at);
      on(conv->tail->created);
    }
  }

  // §5.8: native talk near by, the partner's own at any distance, or the overlay hidden hold what is not yet shown. A
  // line somebody calls out from beyond 8 m doesn't: at the festival such calls hardly stop, and the reply was held
  // until it was dropped (the owner's play of 2026-12-26).
  void hold() {
    const bool native = around.native_near ||
                        (around.native && around.native_by && *around.native_by == conv->handle);
    const bool hidden = around.hidden || (in != nullptr && in->world.pages_held);
    if (conv->hold == Hold::None) {
      if (!pacing() || (!native && !hidden)) return;
      conv->hold = native ? Hold::Native : Hold::Hidden;
      conv->held_since = now;
      conv->native_ended_at.reset();
      return note_held("began", Mono{0});
    }
    const Mono held = now - conv->held_since;
    bool resume = false;
    if (conv->hold == Hold::Native) {
      if (hidden && !native) {
        conv->hold = Hold::Hidden;  // the reason changed; the held time counts on
      } else if (!native) {
        if (!conv->native_ended_at) conv->native_ended_at = now;
        resume = now - *conv->native_ended_at >= T::kNativeResumeMs;
      } else {
        conv->native_ended_at.reset();
      }
      if (!resume && held >= T::kNativeDropMs) return drop_held();
    } else {
      if (native) {
        conv->hold = Hold::Native;
      } else {
        resume = !hidden;
      }
      if (!resume && held >= T::kHiddenDropMs) return drop_held();
    }
    if (resume) {
      move_on(conv->held_since);
      if (conv->failure_until) *conv->failure_until += held;
      note_held("went_on", held);
      conv->hold = Hold::None;
    }
  }

  // S14.1.q (WHY§1352): the gate closed on a gap alone, a period the reader did not see. The gate stays closed, as
  // ARCH §5.1 has it, and the live request is cancelled, as C4 requires; the box, its draft and the Tarnished's line
  // stay, and nothing more shows. A reply with a page up ends there, as a line cutting it off would (§6.3); one with
  // none is asked for again when the gate reopens, and a line whose pick was cancelled goes to the header's target
  // then. Past kGapEndMs, or once any other clause of the gate fails (gap_hold false), the conversation ends; a death,
  // the chat turned off or a degraded group ends it at once, as ever. The rest (the partner, danger) is judged at the
  // reopening, on the snapshot then.
  void gap_hold() {
    // The snapshots after the gap are clean: what ends a conversation at once on its own still does.
    if (!in->world.chat) return end(EndReason::Closed, true);
    if (in->world.player_died || around.player_dead) return end(EndReason::Death, true);
    if (around.degraded) {
      toast(ToastClass::Degraded, proto::ToastLevel::Warning, kDegraded);
      return end(EndReason::Degraded, true);
    }
    quieten();
    if (!conv->gap_since) {
      conv->gap_since = now;
      if (conv->picking) {
        out->cancels.push_back(conv->picking->request);
        conv->gap_line = std::move(conv->picking->line);
        conv->gap_line_time = conv->picking->time;
        conv->picking.reset();
      }
      if (conv->reply && conv->reply->live) {
        if (conv->reply->on_screen) {
          cut_off();
        } else {
          cancel_request(*conv->reply);
          if (conv->reply->lint) conv->tally = conv->reply->lint->tally();
          conv->reply.reset();
          conv->gap_resend = true;
        }
      }
    }
    if (now - *conv->gap_since >= T::kGapEndMs) {
      toast(ToastClass::Degraded, proto::ToastLevel::Warning, kOutOfSight);
      return end(EndReason::Dormant, true);
    }
  }

  // S14.1.q: the gate reopened. The timers paused while held move on by the time held, and the line goes again.
  void gap_reopen() {
    const Mono held = now - *conv->gap_since;
    move_on(*conv->gap_since);
    conv->gap_since.reset();
    if (conv->hold != Hold::None) conv->held_since += held;  // a native or hidden hold counts its own time alone
    for (std::optional<Mono>* since : {&conv->native_ended_at, &conv->danger_since, &conv->far_since,
                                       &conv->missing_since, &conv->failure_until}) {
      if (*since) **since += held;
    }
    if (conv->gap_line) {
      std::string line = std::move(*conv->gap_line);
      const std::optional<proto::Clock> time = conv->gap_line_time;
      conv->gap_line.reset();
      conv->gap_line_time.reset();
      answer(std::move(line), std::nullopt, time);
    } else if (conv->gap_resend) {
      conv->gap_resend = false;
      ask_again();
    }
    if (conv && conv->queued && !conv->reply && !conv->picking) send_queued();
  }

  // A fresh request for the reply to the Tarnished's line already committed (S14.1.q), with its own 20 s.
  void ask_again() {
    if (!in->world.speech || in->world.dormant) {  // C4: nothing goes out while gated
      failure(ToastClass::Provider, proto::ToastLevel::Error, kNoModel);
      return;
    }
    ReplyRun r;
    r.id = conv->next_reply++;
    r.submitted = now;
    r.passage = matter(r.id);
    conv->reply = std::move(r);
    open_parts(*conv->reply);
    if (!send(*conv->reply)) failure(ToastClass::Provider, proto::ToastLevel::Error, kNoPrompt);
  }

  // Held too long: what was not shown is dropped, never committed; back to Open.
  void note_held(std::string_view what, Mono held) {
    out->held = HeldNote{what, conv->hold == Hold::Native ? "talk" : "hidden", static_cast<std::uint32_t>(held)};
  }

  void drop_held() {
    note_held("dropped", now - conv->held_since);
    conv->hold = Hold::None;
    if (conv->reply) {
      ReplyRun& r = *conv->reply;
      cancel_request(r);
      if (r.lint) conv->tally = r.lint->tally();
      conv->reply.reset();
    }
    conv->tail.reset();
    conv->idle_from = now;
    after_reply();  // a line that waited behind it goes now, as one sent while the pages are held does
  }

  void after_reply() {
    if (conv->ending && !conv->tail && !conv->reply) return finish(conv->end_reason);
    if (conv->esc_closed && !conv->tail && !conv->reply) return end(EndReason::Closed, true);
    // Not while a pick runs (§9.2): its line was sent first, and a new pick would take its place.
    if (conv->queued && !conv->reply && !conv->picking) {
      send_queued();
    }
  }

  void publish(ReplyRun& r, std::uint8_t index) {
    r.on_screen = index;
    r.shown_at.reset();
    r.published_at = now;
  }

  void pump() {
    if (conv->failure_until && now >= *conv->failure_until) {
      conv->failure_until.reset();
      // Esc closed the box while the reply that failed was on its way: with nothing else to come, it ends here.
      if (conv->esc_closed && !conv->tail && !conv->reply && !conv->picking) return after_reply();
    }
    if (conv->tail) {
      Tail& t = *conv->tail;
      const bool gone = !t.shown_at ? now - t.created >= T::kUnackedTailMs
                        : t.voiced  ? t.voiced->over(t.share, *t.shown_at, t.stay_ms, now)
                                    : now >= *t.shown_at + t.stay_ms;
      if (gone) {
        conv->tail.reset();
        if (!conv->reply) return after_reply();
      }
    }
    if (!conv->reply) return;
    ReplyRun& r = *conv->reply;
    // 20 s from Submit with nothing shown: the "…" page and a toast (§6.2).
    if (r.acked == 0 && !r.shown_at && now - std::max(r.submitted, r.waited_to) >= T::kTotalMs) {
      return failure(ToastClass::Timeout, proto::ToastLevel::Error, kTimedOut);
    }
    if (r.on_screen) {
      if (settle_last(r)) return;  // the queued line went: the reply is the tail now
      if (!r.shown_at || !over(r)) return;
      const auto next = static_cast<std::uint8_t>(*r.on_screen + 1);
      if (next >= r.pages.size()) {
        const Sealing s = r.pager->next(now);
        if (s.kind == Sealing::Kind::Wait) return;  // the page stays up until the next is sealed
        if (s.kind != Sealing::Kind::Page) return done(r);
        r.pages.push_back(s.page);
      }
      if (may_show(r, next)) publish(r, next);
      return;
    }
    if (conv->tail || conv->failure_until) return;  // page 1 waits for the page up (§6.3)
    if (r.pages.empty()) {
      if (!r.kept_any && !r.sentences_done) return;
      const Sealing s = r.pager->next(now);
      if (s.kind == Sealing::Kind::Done) return failure(ToastClass::Provider, proto::ToastLevel::Error, kProviderFailed);
      if (s.kind != Sealing::Kind::Page) return;
      r.pages.push_back(s.page);
    }
    if (may_show(r, 0)) publish(r, 0);
  }

  // §6.3 (WHY§432): a page sealed while the reply still streamed is not marked last, so once no sentence follows, the
  // pager is asked for the page after the one up: with nothing left, the page up is the reply's last, and a queued line
  // goes as soon as it shows (now, if it has), not when its hold ends. A page that is left is sealed at once; with no
  // sentence to come, sealing it now gives the page it would give at the hold's end. True when the queued line went.
  bool settle_last(ReplyRun& r) {
    if (!r.sentences_done || !r.on_screen || *r.on_screen + 1U != r.pages.size()) return false;
    const std::uint8_t up = *r.on_screen;
    if (!r.pages[up].last) {
      const Sealing s = r.pager->next(now);
      if (s.kind == Sealing::Kind::Page) {
        r.pages.push_back(s.page);
        return false;
      }
      if (s.kind != Sealing::Kind::Done) return false;
      r.pages[up].last = true;
    }
    if (!r.shown_at || !conv->queued) return false;
    to_tail(r, r.pages[up].hold_ms);
    send_queued();
    return true;
  }

  // The reply's last page has held: back to Open, and what waits goes next.
  void done(ReplyRun& r) {
    cancel_request(r);
    if (r.lint) conv->tally = r.lint->tally();
    conv->reply.reset();
    after_reply();
  }

  // ---- The model ----

  [[nodiscard]] proto::ConvState state() const {
    if (!conv) return free ? proto::ConvState::Open : proto::ConvState::Closed;
    if (conv->ending) return proto::ConvState::Ending;
    if (conv->hold != Hold::None || conv->gap_since) return proto::ConvState::Held;  // S14.1.q: a gap-only closure too
    if (conv->reply) {
      const ReplyRun& r = *conv->reply;
      if (r.acked == 0) return proto::ConvState::Awaiting;
      return r.live || !r.sentences_done ? proto::ConvState::Streaming : proto::ConvState::Paging;
    }
    if (conv->tail) return proto::ConvState::Paging;
    if (conv->picking) return proto::ConvState::Awaiting;  // §9.2: the addressee decision runs
    return proto::ConvState::Open;
  }

  // Of the box's model: the names of `hearing`, and the line last given back.
  void heard(proto::ChatBox& box, const std::vector<std::size_t>& hearing) const {
    if (cast() == nullptr) return;
    for (const std::size_t p : hearing) {
      box.heard_by.push_back(shown(p));
      box.heard_keys.push_back(cast()->persona(p).id);
    }
  }
  void give(proto::ChatBox& box) const {
    box.returned = returned;
    box.returned_text = returned_text;
    box.returned_note = returned_note;
  }

  [[nodiscard]] proto::UiModel model() const {
    proto::UiModel m;
    m.toasts = toasts.visible();
    if (free) {  // no partner: the names of those who hear at its foot, and whatever was said before
      proto::ChatBox& box = m.chat;
      box.conv = free->id;
      box.state = proto::ConvState::Open;
      box.view = proto::BoxView::Open;
      heard(box, free->hearing);
      give(box);
      box.history.reserve(history.size());
      for (const Said& h : history) box.history.push_back(h.line);
      box.draft = free->box_draft;
      return m;
    }
    if (!conv) {
      if (const ConversationWorld::Answer* a = in->world.chat ? answerable() : nullptr; a != nullptr) {
        const Candidate* c = candidate_of(a->speaker);
        m.hint = proto::TalkHint{proto::HintVerb::Answer, shown(c->binding.persona), a->speaker};
        return m;
      }
      if (stable && snap() != nullptr && cast() != nullptr && in->world.chat) {
        if (const Candidate* c = candidate_of(*stable); c != nullptr && would_open(*c)) {
          m.hint = proto::TalkHint{proto::HintVerb::Speak, shown(c->binding.persona), *stable};
        }
      }
      return m;
    }
    const proto::ConvState st = state();
    proto::ChatBox& box = m.chat;
    box.conv = conv->id;
    box.state = st;
    box.partner = conv->name;
    // §3.2: the names in hearing, the partner first, then in the order they came.
    if (conv->partner_hears) {
      box.heard_by.push_back(conv->name);
      box.heard_keys.push_back(conv->persona_id);
    }
    heard(box, conv->hearing);
    box.offers = offers();
    // With the box gone and nothing on its way, the key brings it back: the hint says so, as before a talk. Not for one
    // who travels with the Tarnished, over whom it would stand for good (key_target).
    if (const Candidate* c = candidate_of(conv->handle); c != nullptr && !conv->box_open && st == proto::ConvState::Open &&
        !conv->failure_until && presence_of(*c) != Presence::By::Tarnished && would_open(*c)) {
      m.hint = proto::TalkHint{proto::HintVerb::Answer, conv->name, conv->handle};
    }
    give(box);
    // §3.3: committed lines, a reply's from its first page on (the owner, 2026-12-25: the box and the subtitles together;
    // until then it joined when its pages ended). Where the box shows the pages themselves, it still joins after them.
    const bool lower = surface() == proto::Surface::LowerThird;
    const auto up = [&](const Said& h) {
      if (lower || h.reply == 0 || h.conv != conv->id) return false;
      return (conv->reply && conv->reply->id == h.reply) || (conv->tail && conv->tail->view.id.reply == h.reply);
    };
    box.history.reserve(history.size() + 1);
    for (const Said& h : history) {
      if (!up(h)) box.history.push_back(h.line);
    }
    if (lower && conv->reply && conv->reply->on_screen && conv->reply->commits == 0) {  // with its page's first frame
      proto::HistoryLine l{proto::HistoryLine::Who::Npc, conv->name, whole(*conv->reply)};
      l.to = proto::HistoryLine::Who::Tarnished;
      if (snap() != nullptr) l.time = snap()->clock;
      box.history.push_back(std::move(l));
    }
    if (conv->picking) {  // O218 (g): "You › " and the dots, until the pick names the listener
      proto::HistoryLine p{proto::HistoryLine::Who::Tarnished, "", conv->picking->line};
      p.to = proto::HistoryLine::Who::Npc;
      p.picking = true;
      p.time = conv->picking->time;  // sent now, so timed from the start (Grace's GR52)
      box.history.push_back(std::move(p));
    }
    if (conv->gap_line) {  // its pick was cancelled by a gap: it waits for the header's target (gap_hold)
      proto::HistoryLine g{proto::HistoryLine::Who::Tarnished, "", *conv->gap_line, true};
      g.to = proto::HistoryLine::Who::Npc;
      g.listener = conv->name;
      g.time = conv->gap_line_time;
      box.history.push_back(std::move(g));
    }
    if (conv->queued) {
      proto::HistoryLine q{proto::HistoryLine::Who::Tarnished, "", *conv->queued, true};
      // A queued line sent with no one named is picked for when it goes (proposal 0012 §3.5): no listener until then.
      if (conv->queued_addressed || !in->world.decisions) {
        q.to = proto::HistoryLine::Who::Npc;
        q.listener = conv->name;
      }
      box.history.push_back(std::move(q));
    }
    box.draft = conv->box_draft;
    const bool strip = surface() == proto::Surface::HistoryStrip;
    box.view = conv->box_open ? proto::BoxView::Open : (strip && pacing() ? proto::BoxView::Strip : proto::BoxView::Closed);
    if (st == proto::ConvState::Held) return m;  // nothing over the game's own talk, and nothing while hidden
    if (conv->failure_until) {
      proto::PageView v;
      v.id = proto::PageId{conv->id, conv->failure_reply, 0};
      v.kind = proto::PageKind::Failure;
      v.surface = surface();
      v.speaker = conv->name;
      v.text = std::string(kEllipsis);
      v.last = true;
      v.hold_ms = static_cast<std::uint32_t>(T::kFailureMs);
      v.body = body();
      m.page = std::move(v);
      return m;
    }
    if (conv->tail) {
      m.page = conv->tail->view;
      return m;
    }
    if (conv->reply) {
      const ReplyRun& r = *conv->reply;
      if (r.on_screen) {
        m.page = page_view(r, *r.on_screen);
      } else if (now - r.submitted >= T::kCardMs) {
        proto::PageView v;
        v.id = proto::PageId{conv->id, r.id, 0};
        v.kind = proto::PageKind::Card;
        v.surface = surface();
        v.speaker = conv->name;
        v.count = 0;
        v.body = body();
        m.page = std::move(v);
      }
    }
    return m;
  }

  ConversationOutput step(const ConversationInput& input) {
    ConversationOutput o;
    in = &input;
    out = &o;
    now = input.now;
    // Content loaded anew: what was read from the old content goes (v0.2 loads content once; impl).
    const std::optional<std::uint64_t> hash =
        input.world.cast != nullptr ? std::optional<std::uint64_t>(input.world.cast->pack().hash) : std::nullopt;
    if (hash != cast_hash) {
      cast_hash = hash;
      candidates.clear();
      best.reset();
      stable.reset();
      approached_at.clear();
      if (free) free->hearing.clear();
      if (conv) {
        conv->tail.reset();  // what is up was read from the old content: dropped, never committed
        finish(EndReason::Fault);  // cancels the live request
      }
    }
    if (input.world.snapshot != nullptr && input.world.fresh) observe(*input.world.snapshot);
    refresh_flags();
    if (mine && input.world.voice != nullptr) mine->voiced->told(input.world.voice->lines);
    if (conv && input.world.voice != nullptr) {
      if (conv->reply && conv->reply->voiced) conv->reply->voiced->told(input.world.voice->lines);
      if (conv->tail && conv->tail->voiced) conv->tail->voiced->told(input.world.voice->lines);
    }
    if (input.ui != nullptr) {
      std::visit(
          [&](const auto& ev) {
            using E = std::decay_t<decltype(ev)>;
            if constexpr (std::is_same_v<E, proto::UiEvent::OpenChat>) {
              on_open_chat();
            } else if constexpr (std::is_same_v<E, proto::UiEvent::Submit>) {
              on_submit(ev);
            } else if constexpr (std::is_same_v<E, proto::UiEvent::Ask>) {
              on_ask(ev);
            } else if constexpr (std::is_same_v<E, proto::UiEvent::PageShown>) {
              on_page_shown(ev);
            } else if constexpr (std::is_same_v<E, proto::UiEvent::Close>) {
              on_close(ev);
            } else if constexpr (std::is_same_v<E, proto::UiEvent::Skip>) {
              on_skip(ev);
            } else if constexpr (std::is_same_v<E, proto::UiEvent::Typing>) {
              on_typing();
            }
          },
          input.ui->event);
    }
    if (input.llm != nullptr) on_llm(*input.llm);
    advance();
    toasts.step(now, around.boss || around.banner, around.hud_off);
    {
      Surroundings w = around;
      w.active = true;  // the ladder's clause aside: the choice needs no model
      calm = input.world.in_world && !input.world.loading && input.world.snapshot != nullptr && !safe_context(w);
      if (hp_dropped) blow_at = now;
      if (blow_at && now - *blow_at >= T::kBlowMs) blow_at.reset();
      danger = input.world.in_world && !input.world.loading && input.world.snapshot != nullptr &&
               (w.player_dead || w.boss || w.combat || locked || blow_at.has_value() ||
                (!w.sheltered && w.engaged_hostile_m <= 25.0f));
    }
    listen();
    o.nobody = !conv && !free && input.world.chat_held.empty() && !near_target();  // the call-out goes before one who travels along
    o.ui = model();
    if (conv) {
      for (const std::string& t : o.ui.chat.offers) shows_entry(clean_line(t));
    }
    order_voices();
    in = nullptr;
    out = nullptr;
    return o;
  }

  // An error came as this event was taken: the player's words in it, a line sent or a closed box's text, are in no box
  // any more. They wait for `whose` next one, unless the event had got as far as keeping them.
  void keep_words(const proto::UiEvent& e, const std::string& whose) {
    const auto* sent = std::get_if<proto::UiEvent::Submit>(&e.event);
    const auto* shut = std::get_if<proto::UiEvent::Close>(&e.event);
    const std::string words = clean_line(sent != nullptr ? sent->text : shut != nullptr ? shut->draft : std::string());
    const std::string before = kept_sent(whose);
    if (words.empty() || is_entry(words)) return;
    if ((" " + before + " ").find(" " + words + " ") != std::string::npos) return;
    std::string all = clean_line(before + " " + words);
    keep_draft(whose, all, all, sent != nullptr || line_waits(whose));
  }

  void let_go(const ConversationInput& input, ConversationOutput& o) {
    in = &input;
    out = &o;
    now = input.now;
    const std::string whose = conv ? conv->persona_id : free || !shut_for ? std::string() : shut_for->first;
    std::vector<proto::RequestId> calls;
    if (conv && conv->reply && conv->reply->live) calls.push_back(conv->reply->request);
    if (conv && conv->picking) calls.push_back(conv->picking->request);
    try {
      if (conv) finish(EndReason::Fault);
    } catch (...) {  // its own record won't be written either: the talk is dropped as it stands
      o = ConversationOutput{};
      o.cancels = std::move(calls);
      o.ended = EndReason::Fault;
      ++epoch;
    }
    conv.reset();
    shut_free();  // the box with nobody in it goes as a talk does, its text kept as the overlay gives it back
    if (input.ui != nullptr) keep_words(*input.ui, whose);
    mine.reset();
    grace.clear();
    candidates.clear();
    best.reset();
    stable.reset();
    order_voices();
    in = nullptr;
    out = nullptr;
  }
};

Conversation::Conversation(SpeechParts parts) : parts_(parts), impl_(std::make_unique<Impl>(parts_)) {}
Conversation::~Conversation() = default;

ConversationOutput Conversation::step(const ConversationInput& in) { return impl_->step(in); }

void Conversation::let_go(const ConversationInput& in, ConversationOutput& out) noexcept { impl_->let_go(in, out); }

void Conversation::notice(ToastClass cls, proto::ToastLevel level, std::string text, Mono now) {
  impl_->toasts.post(cls, level, std::move(text), now);
}

void Conversation::start_playthrough() { impl_->history.clear(); }

void Conversation::forget(std::string_view persona) {
  std::erase_if(impl_->history, [&](const Impl::Said& s) { return persona.empty() || s.persona == persona; });
}

void Conversation::seed_history(std::vector<PastLine> earlier) {
  auto& h = impl_->history;
  std::erase_if(h, [](const Impl::Said& s) { return s.line.earlier; });
  for (auto it = earlier.rbegin(); it != earlier.rend(); ++it) {
    if (h.size() >= Impl::kHistoryCap) break;  // this session's lines first, then the newest of the earlier
    it->line.earlier = true;
    h.push_front(Impl::Said{std::move(it->line), std::move(it->persona), 0, 0});
  }
}

proto::ConvState Conversation::state() const noexcept { return impl_->state(); }
bool Conversation::box_open() const noexcept { return impl_->free || (impl_->conv && impl_->conv->box_open); }
std::optional<std::string> Conversation::partner() const {
  if (!impl_->conv) return std::nullopt;
  return impl_->conv->persona_id;
}
std::optional<std::size_t> Conversation::bodiless() const noexcept {
  if (!impl_->conv) return std::nullopt;
  return companion_of(impl_->conv->handle);
}
proto::ChrHandle Conversation::body() const noexcept {
  return impl_->conv ? impl_->body() : proto::ChrHandle{};
}
std::optional<std::string> Conversation::queued() const {
  if (!impl_->conv) return std::nullopt;
  return impl_->conv->queued;
}
std::optional<Mono> Conversation::barks_quiet_until() const noexcept { return impl_->quiet_until; }
std::uint64_t Conversation::epoch() const noexcept { return impl_->epoch; }
bool Conversation::calm() const noexcept { return impl_->calm; }
bool Conversation::danger() const noexcept { return impl_->danger; }
void Conversation::box_elsewhere() noexcept { ++impl_->epoch; }
const Surroundings& Conversation::surroundings() const noexcept { return impl_->around; }
std::optional<proto::RequestId> Conversation::live_request() const noexcept {
  if (!impl_->conv || !impl_->conv->reply || !impl_->conv->reply->live) return std::nullopt;
  return impl_->conv->reply->request;
}

}  // namespace en::core
