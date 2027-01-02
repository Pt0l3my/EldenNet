#pragma once
// A persona's own lines (NPC §5.9, §7.8, §9.4, §9.9; DESIGN §8.9; v0.4 slice 4): greetings, quest business and
// autonomy, each one live line on the dialogue slot under the pacer's reservation rule, its seed the fallback. Held by
// the bark scheduler (barks.hpp), whose pacer and gates it shares, and stepped with it. Pure; the core answers what it
// needs through OwnHost (quest business, the persona's spoken keys, the prompt).
//
// - **Edges** (§5.9): an armed motive sends at most one request per edge: P noticing the Tarnished (`range.talk_m`; from
//   farther than kNearByM only while P is in the Tarnished's view), `CameNear{P}` (Augur, persona.toml) with no line
//   ready, and, for `stage_talk` only, a new stage becoming active while P has noticed them or P's `AutonomyTick`. A
//   tick with no quest business is the `autonomy` motive's. After an unshown discard, noticing sends nothing more for
//   that key until a line for it shows.
// - **Armed:** the gates (bark_world.hpp; for own lines `features.speak_up`, the motive's allowance, the persona's
//   stage holds, not hostile, not in a fight), the key free in the pacer and not cooling by `spoke_pt` (the persona's
//   spoken keys, which survive a reload), and for `stage_talk` the motive itself (speak.hpp's `beckons`).
// - **The request** goes only if the pacer reserves a slot (§9.4); autonomy's cooldown starts at send. One own line
//   at a time. With no live line (the ladder below L3, AI paused or gated, no speech parts) or a failed render, the
//   motive falls back at once.
// - **The answer** is sanitized and linted as a reply, without regeneration or deflection: a lone "." is silence; a
//   hard hit in its first sentence, a provider failure or a timeout (20 s, impl) gives the motive's seed (`greet`,
//   `beckon`), or silence for autonomy; a hit later ends the line at the previous sentence. One page, at most
//   20 words, or a limit of their own below it. The hard hits include the light check's (O224): a key of the persona's
//   that the line's own prompt holds no form of, the Tarnished's quoted lines left out (light_for, worked out at the
//   request).
// - **A ready line** is said at once, from where P stands: whoever has noticed the Tarnished is heard from there (the
//   owner, 2026-12-26). It stays good for 30 s while its motive holds and the Tarnished stays within `range.talk_m` + 4 m,
//   and waits meanwhile for P to be in view again, or near by. The gates are checked again at display, and the gap
//   (pacer.shown); while the game may be about to speak for the persona (approach.hpp), the line waits. Otherwise it is
//   discarded. Cancelled, unshown, by a new input epoch (a box opening), a conversation, native talk within 20 m, the
//   speaker gone. The reservation keeps its slot either way.
// - **Display:** a line addressed to the Tarnished is one lower-third page with the speaker's name (PageId{0, view,
//   0}), acknowledged by PageShown; an autonomy remark is a label and a feed line (BarkView), acknowledged by BarkShown.
//   Shown, the line is committed (OwnSaid: the core's NpcSaid, P, with no conversation) and, if addressed, may be
//   answered for 10 s (OwnAnswer; target rule 0). A line not drawn within 4 s of publishing is let go.
// - **The next speaker** (NPC §9.2; O97): when one step's edges leave two or more personas whose greeting
//   (`greet_player`) every gate and the pacing would admit now, and none with quest business (`stage_talk` keeps its
//   priority, as §9.2's table leaves it out), a decision call on the `decisions` slot picks one of them, each a pair with
//   the Tarnished under a label by distance, or silence; the nearest, the scheduler's own pick, is the rule and the
//   fallback (no slot, a failed or late call, past its first-token bound). No line starts while it runs; the pick's
//   request then goes as any, its checks made again; silence ends the moment with no line and no reservation. A new
//   input epoch or a conversation ends the moment too. Autonomy and quest business go by the rules alone.
// - **Answers** (NPC §9.8, §9.2; O97): each heard line (heard.hpp) is a moment once, at the step after it was said. A
//   line to the Tarnished is answered by no NPC; one to a persona by that persona alone; one to no one by the personas
//   that heard it (`visible_to`) within 16 m of its speaker and on its side. Each such answerer has its legal pairs:
//   the heard speaker (the rules' addressee), the Tarnished where a calm line to it would pass now (within
//   `range.talk_m`), and another NPC that heard the line, within 16 m of both and on the answerer's side. One pair:
//   its request goes; two or more with the `decisions` slot usable: the next-speaker decision over them (at most 11,
//   in §9.2's order), with the heard line quoted as the moment and its speaker an addressee that may not speak; else
//   the rules' pair of the nearest answerer. The answerer stands within `range.hear_m` of the Tarnished (who must
//   overhear it), its `answer` key (20 s, per answerer) free. A line stays a moment while it lives (6 s) until a
//   request or a call goes for it, since the pacer's gap may hold the first steps. Answers have no seed: a failure is
//   silence. A label line is let go once shown, its label kept to the feed's 4 s, so an answer may follow it. A prepared
//   answer shows at once, and is dropped 8 s after the line it answers; one to the Tarnished is a page it may answer,
//   one to an NPC a label and a feed line, its NpcSaid addressed to that NPC.
// - **Greetings between personas** (`greet_npc`, NPC §9.8): two personas on the same side come near each other (the
//   bark scheduler's pair detector, pair_near.hpp: CameNear{X, Y}, X the nearer the Tarnished). X greets Y with one live
//   line addressed to Y, or, where X may not speak now, Y greets X; the speaker stands within `range.hear_m` of the
//   Tarnished, who overhears it, and Y within 16 m of it, present, alive and not read asleep. The pair's cooldown
//   (300 s) holds either way round: its pacer key names the pair, and its spoken key the addressee ("greet_npc:<id>"),
//   read for both. Below an answer in priority (5 to 3): an arrival waits while a line or a decision runs, and is
//   dropped 8 s after it came. No decision (§9.2) and no seed: a failure is silence. Shown, it is a label and a feed
//   line, its NpcSaid addressed to Y, who may answer it (above): the exchange.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/bark_world.hpp"
#include "en/core/content.hpp"
#include "en/core/conversation.hpp"  // SpeechParts, CallNote
#include "en/core/heard.hpp"
#include "en/core/identity.hpp"
#include "en/core/next_speaker.hpp"
#include "en/core/prompt.hpp"
#include "en/core/schedule.hpp"
#include "en/core/speak.hpp"
#include "en/core/triggers.hpp"
#include "en/core/unasked.hpp"
#include "en/core/voiced.hpp"
#include "en/core/witnessed.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/speech.hpp"
#include "en/proto/ui.hpp"

namespace en::core {

inline constexpr proto::RequestId kOwnLineRequests = proto::RequestId{1} << 49;  // the conversation's below, memory's above
inline constexpr std::uint32_t kOwnViewIds = 0x4000'0000u;  // own lines' view ids, apart from the barks'
inline constexpr proto::SpeechId kOwnSpeechIds = proto::SpeechId{1} << 40;  // their voices', apart from the replies'
inline constexpr Mono kAfterVoiceMs = 2000;  // an answer that waited for a voice may still come so long after it
// Within this, whoever speaks up needn't be in the Tarnished's view; farther off they must be, so that no voice comes
// from behind their back or from another room.
inline constexpr float kNearByM = 8.0f;
inline constexpr Mono kOwnReadyMs = 30000;                  // a prepared line's validity once ready
// A speaker out of the snapshot this long is gone; for less, their line is kept: one was asked for twice in 4 s (the
// owner's session of 2026-12-25).
inline constexpr Mono kOwnAwayMs = 4000;
// A line that nobody asked for waits longer for its voice than an answer does (Voiced::kWaitMs): nobody knows that it
// is to come, and without its sound it passes unnoticed, or as a voice that fails (the owner, 2026-12-27; WHY§2062).
// One that must be said by a time is said without, this long before it.
inline constexpr Mono kOwnVoiceMs = 20000;
inline constexpr Mono kOwnVoiceLeftMs = 500;
inline constexpr Mono kOwnCallMs = 20000;                   // a call not ended by then: a timeout (impl)
inline constexpr Mono kAnswerMs = 10000;                    // the arm window (NPC §5.9)
inline constexpr Mono kOwnDrawMs = 4000;                    // from publishing to the first draw (NPC §9.4)
inline constexpr Mono kAnswerExpiryMs = 8000;               // an answer's life from the line it answers (DESIGN §5.4)

// What the core answers.
// How an own line's answer is read (finish(), and the eval's sets of unasked lines): the names that are the speaker's
// own, the lint's lists and the line's words.
struct OwnReading {
  std::vector<std::string> self;       // the shown name, and the profile's at the stage and at first
  std::vector<std::string> names;      // those, and the persona's ways to address the Tarnished
  std::vector<std::string> tics;
  std::vector<std::uint8_t> tic_max;
  std::uint16_t words = 0;             // 20, or a limit of their own below it
};
[[nodiscard]] OwnReading own_reading(const Persona& p, std::size_t stage, std::string_view shown_name);

// An answer that no reply asked for, sanitized and linted: its sentences up to the first hard hit, without
// regeneration or deflection.
struct OwnRead {
  std::vector<Sentence> kept;
  std::optional<std::string> light;  // the light check caught the sentence it ends before: its keys' short ids (O224)
};
[[nodiscard]] OwnRead read_own(std::string_view raw, const SpeechParts& parts, const Persona& p, std::size_t stage,
                               std::string_view shown_name, Safety safety, std::shared_ptr<const LightKeys> light,
                               bool promises = false);

struct OwnHost {
  // MEM §12.14's beckons(P, now) for persona P: its stage's id and beckon, when its stage waits on the Tarnished.
  std::function<std::optional<Beckon>(std::size_t persona)> beckon;
  // P's active stage (its index in the track), whose seed lines a failed live line falls back to (Persona::seed_at).
  // Unset, the base stage's.
  std::function<std::size_t(std::size_t persona)> stage;
  // The play time P last said a line under a spoken key (spoke_pt), if the record holds one.
  std::function<std::optional<PlayMs>(std::size_t persona, std::string_view key)> spoke;
  // The play time of P's last talk with the Tarnished, if the record holds one.
  std::function<std::optional<PlayMs>(std::size_t persona)> talked;
  // P's dialogue prompt with the task; none when it does not render (then nothing is sent).
  std::function<std::optional<RenderedPrompt>(std::size_t persona, proto::ChrHandle who, const UnaskedTask& task)>
      prompt;
  // What P calls another, for the task's words (Core::namer); unset, as the heard line or the scene names them.
  std::function<std::string(std::size_t persona, const augur::ActorRef& who)> called;
};

struct OwnIn {
  const proto::UiEvent* ui = nullptr;    // an own page's PageShown, an own view's BarkShown or BarkDropped
  const proto::LlmEvent* llm = nullptr;  // an event of an own request
  bool speech = false;                   // a call may go: L3 or above, AI allowed, not paused (C4)
  bool page_free = true;                 // the conversation shows no page
  const SpeechParts* parts = nullptr;    // the sanitizer, the lint and the pager; null: no live line
  OwnHost host;
  // NPC §9.2: the next-speaker decision, while the `decisions` slot is usable; its bound the slot's first-token time;
  // the pack's prompts/decisions/.
  bool decisions = false;
  Mono decisions_bound_ms = 0;
  std::span<const ContentFile> decision_prompts;
  const Heard* heard = nullptr;  // the heard lines (NPC §9.8): each an `answer`'s moment once
  const Deeds* deeds = nullptr;  // the kills and great foes' falls seen (NPC §9.2): each a remark's moment once
  // The light check's keys (O224), by persona; null while features.light_check is off. A live line that holds a key its
  // prompt holds no form of is a hard hit: in its first sentence the seed, later the line ends before it.
  const LightList* light = nullptr;
  Safety safety = Safety::Faithful;  // Behaviour::safety, for the lint of a live line
  // The voices (O260): how the sentences ordered stand, and the id a persona speaks under, empty for one who has no
  // voice or may not be heard.
  const proto::SpeechNow* voice = nullptr;
  std::function<std::string(std::size_t persona)> voiced;
};

// A line the Tarnished may answer for 10 s (NPC §5.9), or for as long as a visitor stays (O245): the talk key opens a
// conversation with its speaker by target rule 0, with the line as its first NPC turn.
struct OwnAnswer {
  std::size_t persona = 0;
  proto::ChrHandle speaker;
  std::string name;
  std::string text;
  std::uint32_t view = 0;  // the line's id: opened_by = Npc(line)
  Mono until = 0;

  friend bool operator==(const OwnAnswer&, const OwnAnswer&) = default;
};

// A persona's line shown on this step (an own line, or a bark of a persona's seeds), for the core's NpcSaid (P, no
// conversation) and spoke_pt.
struct OwnSaid {
  std::size_t persona = 0;
  proto::ChrHandle speaker;
  augur::Motive motive = augur::Motive::GreetPlayer;
  std::string key;  // the spoken key: "greet_player", "stage_talk:<stage>", "autonomy", a bark's trigger id
  std::string text;
  bool to_tarnished = false;
  std::optional<augur::ActorRef> to_npc;  // an answer's, a greeting's or a remark's NPC addressee
  bool seed = false;
  Mono at = 0;

  friend bool operator==(const OwnSaid&, const OwnSaid&) = default;
};

struct OwnOut {
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<CallNote> calls;
  std::optional<proto::PageView> page;  // the lower third, while the line's page is up
  std::vector<proto::BarkView> views;   // an autonomy remark's label and feed line
  std::vector<OwnSaid> said;
  std::vector<BarkNote> notes;  // trigger: the motive's id; why: "silence", "failed", "expired", "ring", ...
  std::vector<Refused> refused;  // the own lines a rule refused on this step
  std::vector<proto::DecisionPick> decided;  // ARCH §11.8: each next-speaker call's end, for its row
  std::vector<proto::SpeechOrder> voice;     // what the voices are to do (O260)
};

class OwnLines {
 public:
  [[nodiscard]] OwnOut step(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx,
                            const std::vector<augur::Event>* events, const Triggers* triggers,
                            const Directory* personas, Pacer& pacer);
  // Loading, the title, a content load: the line (its call cancelled at the next step), the rings and the keys go.
  void clear(Pacer& pacer);
  // A Forget (MEM §9.5) of this persona, or of everybody (none given): a line of its own not yet shown was asked with
  // what it remembered, so its call is cancelled and the line let go; nor may the Tarnished answer one that was.
  void forget(std::optional<std::size_t> persona, Pacer& pacer);
  // What everybody opened with last goes, which clear() keeps over a loading screen: the title, or other content.
  void forget_openings() noexcept { opened_.clear(); }

  [[nodiscard]] const std::optional<OwnAnswer>& answer() const noexcept { return answer_; }
  // Whose own page is up, to the Tarnished.
  [[nodiscard]] std::optional<std::size_t> page_of() const noexcept {
    return page_ && line_ ? std::optional<std::size_t>(line_->persona) : std::nullopt;
  }
  // The conversation took the answer (rule 0), or its window must close.
  void answered() noexcept { answer_.reset(); }
  [[nodiscard]] bool busy() const noexcept { return line_.has_value(); }
  [[nodiscard]] bool deciding() const noexcept { return deciding_.has_value(); }
  [[nodiscard]] bool blocked(std::string_view pace_key) const { return blocked_.count(std::string(pace_key)) != 0; }

 private:
  struct Line {
    enum class Phase : std::uint8_t { Calling, Ready, Showing, Shown };
    Phase phase = Phase::Calling;
    OwnMotive motive = OwnMotive::GreetPlayer;
    std::size_t persona = 0;
    proto::ChrHandle speaker;
    std::string name;
    std::string kind_key;
    std::string key;       // spoken
    std::string pace_key;  // the pacer's
    std::string stage;     // stage_talk's
    std::size_t stage_at = 0;  // P's active stage at the request: its seed lines are the fallback
    std::uint64_t reservation = 0;
    proto::RequestId request = 0;  // 0: no call live
    std::uint64_t epoch = 0;
    Mono sent_at = 0, ready_at = 0, published_at = 0, shown_at = 0;
    std::optional<Mono> away_at;  // since when its speaker is out of the snapshot
    float dist_m = 0;             // from the Tarnished, as last seen
    std::string raw;
    std::string text;
    bool seed = false;
    std::uint32_t hold_ms = 0;
    std::uint32_t view = 0;
    std::shared_ptr<const LightKeys> light;  // the keys its prompt left live (light_for); null: none
    bool to_player = false;                 // a page to the Tarnished; else a label and a feed line
    std::optional<augur::ActorRef> to_npc;  // an answer's, a greeting's or a remark's NPC addressee
    // An answer's: 8 s after the line it answers; a greeting's or a remark's: its row's expiry_s after the arrival or
    // the deed (0: the 30 s alone).
    Mono expires = 0;
    std::unique_ptr<Voiced> voiced;  // its speaker's voice (O260), made as the line is ready; null: read alone
    bool voice_asked = false;
  };
  // A line let go of the screen's order while its speaker still says it: the next one waits until it is said.
  struct Aloud {
    std::unique_ptr<Voiced> voiced;
    Voiced::Share all;
    proto::ChrHandle speaker;
    std::uint64_t epoch = 0;
    Mono shown_at = 0;
  };
  // An answer's aim (NPC §9.2, §9.8): the line it answers and the pair's addressee, the Tarnished or an NPC; a greeting's
  // (greet_npc): the persona greeted and the time the two came near; a remark's: the deed and whom it is said to, no one
  // by its rule.
  struct Aim {
    const HeardLine* heard = nullptr;  // an answer's
    bool to_player = false;
    const BarkActor* to = nullptr;
    std::string to_name;  // as block 9 names it: "the Tarnished", a persona's name, a card's label after its article
    Mono at = 0;          // a greeting's arrival, or when the deed was seen
    const Deed* deed = nullptr;  // a remark's
  };
  // A legal pair of a moment (NPC §9.2): a speaker with one addressee every check admits, in the order of the rules.
  struct Pair {
    const BarkActor* a = nullptr;
    Aim aim;
    int order = 0;         // 0 the motive's own addressee, 1 the Tarnished, 2 another NPC
    float dist = 0;        // for another NPC, its distance from the speaker
    std::size_t rank = 0;  // the speaker's place, nearest first
  };
  struct Track {
    bool in_ring = false;  // has noticed the Tarnished, who hasn't gone since
    bool came = false;     // CameNear fired, and no edge of it yet
  };
  // Two personas that came near each other (greet_npc's moment), until a request goes or 8 s pass.
  struct Arrival {
    proto::ChrHandle x, y;
    Mono at = 0;
  };
  // NPC §9.2: the next-speaker decision while it runs: its call, its bound, the epoch it was asked in, each option's
  // speaker and motive by key, and the rule's key.
  struct Deciding {
    struct Option {
      std::string key;
      proto::ChrHandle speaker;
      OwnMotive motive = OwnMotive::GreetPlayer;
      bool to_player = true;  // the addressee: the Tarnished, or the NPC `to`, or no one (a remark's)
      proto::ChrHandle to;
    };
    proto::RequestId request = 0;
    Mono deadline = 0;
    std::uint64_t epoch = 0;
    std::vector<Option> options;
    std::string rule;
    OwnMotive motive = OwnMotive::GreetPlayer;
    std::optional<HeardLine> heard;  // an answer's moment: the line, kept past the ring's 6 s
    std::optional<Deed> deed;        // a remark's moment
  };
  // What a request for motive m by persona a would be, its checks made without reserving: none where one fails. A
  // gate's or a pacing rule's refusal goes in `no`; out of reach, or nothing to say, is no refusal.
  struct Prepared {
    const Trigger* trigger = nullptr;
    std::string key, stage, beckon, pace_key;
    PaceRequest pace;
  };
  // A greeting and quest business go to the Tarnished, and so does all that one with no body says (O242); autonomy to no one; an answer and a remark on a deed by their
  // aim; greet_npc to its NPC.
  [[nodiscard]] static bool to_tarnished(OwnMotive m) noexcept {
    return m == OwnMotive::StageTalk || m == OwnMotive::GreetPlayer;
  }
  [[nodiscard]] static bool on_deed(OwnMotive m) noexcept {
    return m == OwnMotive::SawKill || m == OwnMotive::SawVictory || m == OwnMotive::NewLand || m == OwnMotive::TalkEnded ||
           m == OwnMotive::Visit;
  }
  [[nodiscard]] std::optional<Prepared> prepare(const BarkActor& a, OwnMotive m, const BarkWorld& w,
                                               const BarkContext& ctx, const OwnIn& in, const Triggers& triggers,
                                               const Directory& personas, const Pacer& pacer,
                                               const Aim* aim = nullptr, std::optional<Refused>* no = nullptr) const;
  bool request(const BarkActor& a, OwnMotive m, const BarkWorld& w, const BarkContext& ctx, const OwnIn& in,
               const Triggers& triggers, const Directory& personas, Pacer& pacer, OwnOut& out,
               const Aim* aim = nullptr, std::optional<Refused>* no = nullptr);
  void decide(const std::vector<std::pair<const BarkActor*, OwnMotive>>& picks, const BarkWorld& w, const OwnIn& in,
              const Directory& personas, OwnOut& out);
  // NPC §9.8: the heard lines not yet taken as moments, each answered by its rules, or put to the decision.
  void answers(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx, const Triggers& triggers,
               const Directory& personas, Pacer& pacer, OwnOut& out);
  // NPC §9.2: the deeds not yet remarked on, a great foe's fall before a kill and the newest first, each by its rules,
  // or put to the decision.
  void remarks(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx, const Triggers& triggers,
               const Directory& personas, Pacer& pacer, OwnOut& out);
  // The pairs in §9.2's order, at most 11.
  static void in_order(std::vector<Pair>& pairs);
  // The pairs put to the decision under one label per NPC: the speakers first, then `heard` (an answer's heard speaker)
  // and the other addressees, each with its public summary; `moment` says what happened, in our words, by the labels.
  using LabelOf = std::function<std::string(const BarkActor&)>;
  void put(const std::vector<Pair>& pairs, OwnMotive m, const BarkActor* heard,
           const std::function<std::string(const LabelOf&)>& moment, Deciding d, const BarkWorld& w, const OwnIn& in,
           const Directory& personas, OwnOut& out);
  // NPC §9.8: the arrivals not yet greeted, each X to Y, else Y to X.
  void greetings(const OwnIn& in, const BarkWorld& w, const BarkContext& ctx, const Triggers& triggers,
                 const Directory& personas, Pacer& pacer, OwnOut& out);
  [[nodiscard]] NextSpeaker speaker_of(const BarkActor& a, std::string label, const OwnIn& in,
                                       const Directory& personas) const;
  void ask(NextSpeakerInput ni, Deciding d, const BarkWorld& w, const OwnIn& in, OwnOut& out);
  void finish(const OwnIn& in, const Directory& personas, Pacer& pacer, Mono now, OwnOut& out);
  void fall_back(const Directory& personas, Pacer& pacer, Mono now, std::string_view why, OwnOut& out);
  void discard(Pacer& pacer, Mono now, std::string why, OwnOut& out);
  void publish(const BarkWorld& w, const BarkContext& ctx);
  void shown(Mono at, OwnOut& out);
  [[nodiscard]] BarkNote note(BarkNote::What what, Mono at, std::string why = {}) const;

  // The voices (O260). A voice of its own once the line is ready; what a step tells of them, and what it asks.
  void give_voice(const OwnIn& in);
  void hear(const OwnIn& in, const BarkWorld& w);
  [[nodiscard]] static bool hushed(const BarkWorld& w, proto::ChrHandle speaker, std::uint64_t epoch);
  [[nodiscard]] static Voiced::Share whole(const std::string& text) { return {0, solid(text)}; }
  VoiceBook voices_{kOwnSpeechIds};
  std::vector<Aloud> aloud_;

  std::optional<Line> line_;
  std::optional<Deciding> deciding_;
  std::vector<proto::RequestId> decision_calls_;  // sent and not ended yet, for their rows (the oldest go past 16)
  std::map<std::uint64_t, Track> tracks_;  // by handle
  std::set<std::string> blocked_;          // pacer keys after an unshown discard, until a line for them shows
  std::map<std::size_t, std::vector<std::string>> opened_;  // what each persona said last (UnaskedTask::before)
  std::optional<OwnAnswer> answer_;
  std::optional<proto::PageView> page_;  // the page up, until its hold ends
  Mono page_until_ = 0;
  std::optional<proto::BarkView> view_;  // an autonomy remark up, until the feed's 4 s
  Mono view_until_ = 0;
  std::vector<proto::RequestId> cancel_;  // calls to cancel at the next step (clear())
  std::uint64_t next_ = 1;
  std::uint32_t next_view_ = 0;
  std::map<std::size_t, std::uint32_t> seeds_used_;  // each persona's seed rotation
  std::set<augur::EventId> heard_seen_;              // heard lines taken as moments, while in the ring
  std::set<augur::EventId> deeds_seen_;              // deeds taken as moments, while in theirs
  std::vector<std::pair<proto::BarkView, Mono>> after_;  // released lines' labels, each until its feed's 4 s
  std::vector<Arrival> arrivals_;                         // greet_npc's moments, oldest first
};

}  // namespace en::core
