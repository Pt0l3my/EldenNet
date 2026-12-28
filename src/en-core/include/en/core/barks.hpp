#pragma once
// The bark scheduler (NPC §9, DESIGN §9.4; v0.4 slice 2): Augur's events in, own-initiative lines out. On every step:
// the surfaces' answers (BarkShown, BarkDropped), the gates again on every line not yet shown and the interrupts on
// every line shown; then each event of the step against the triggers (triggers.hpp), its speaker by the trigger's rule
// among those the gates let speak (bark_world.hpp), a request to the pacer (schedule.hpp); then one admission step,
// and the admitted request's line picked (serving.hpp) and published as a BarkView (step 7). A line shown makes a K
// NpcSaid (heard for `heard_ttl_s`, 6 s; RAM only: the store writes no NpcSaid of its own), which the core gives its id
// and audience; a persona's line instead makes an OwnSaid, which the core turns into a P NpcSaid with no conversation
// and stores with its trigger as the spoken key (spoke_pt; v0.4 slice 4). Pure; it reads no clock but the world's.
//
// A persona's own lines (own_lines.hpp; slice 4: greetings, quest business, autonomy) are the triggers whose lines are
// `live_then_seed`: the scheduler leaves those rows to its OwnLines, which shares its pacer and gates and steps first.
// A persona's cooldowns also read its `spoke_pt` (OwnHost), so they survive a reload.
//
// Two cards at rest greet and answer each other too (NPC §9.8): the same `live_then_seed` rows, read for a card as its
// generated lines and then its seeds, its own remark being its one live line. A greeting is a pair's arrival
// (pair_near.hpp) and goes to the one who came near; an answer goes to the one heard, from the card it was said to, or,
// for a line to no one, from the nearest card of the speaker's side within 16 m where no persona of that side heard it
// (the persona's to answer, or to leave). Each is a line to someone, so only that one may answer it, and an exchange
// ends when the next to answer is still cooling down. None in a fight: a side's fight lines answer one another already
// (ally_fell, foe_fell), and no answer could come within its time under the pacing's gaps.
//
// A card's own live line (NPC §9.9; live_lines.hpp) comes on its autonomy tick, after everything else of a step: one
// short call on `bark_live`, whose line is displayed as any card's.
//
// The lines are a card's generated lines (the pools' cache, pool_path.hpp, for a `pool` or `pool_then_seed` trigger)
// and then the seeds of the speaker's card (or of a persona, where its record seeds the key); a pool-only trigger makes
// no request until its key holds a generated line. Nothing here calls a model but the own lines and a card's live line,
// each on the pacer's reservation rule.
//
// A call-out's reply (NPC §9.7; callout.hpp) is displayed as any card's line but is a reply: the pacer neither holds nor
// counts it. Its written line, where no model's came, is one of the card's `addressed` seeds, by the rings.
//
// What the overlay owns stays there (slice 3): the feed (≤ 3 lines, 4 s), the labels (≤ 2, their hold, the chevron,
// a speaker beyond 12 m off screen dropped), the fades, and the draw-time deadline (`BarkDropped{Late}`). The core
// lets go of a line never drawn 500 ms after its deadline (impl), and of a shown one when the feed's 4 s are over.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/bark_world.hpp"
#include "en/core/heard.hpp"
#include "en/core/identity.hpp"
#include "en/core/callout.hpp"
#include "en/core/live_lines.hpp"
#include "en/core/own_lines.hpp"
#include "en/core/approach.hpp"
#include "en/core/pair_near.hpp"
#include "en/core/schedule.hpp"
#include "en/core/serving.hpp"
#include "en/core/struck_first.hpp"
#include "en/core/triggers.hpp"
#include "en/proto/ui.hpp"

namespace en::core {

inline constexpr std::size_t kBarkMaxBytes = 120;  // NPC §9.5 step 2
inline constexpr Mono kFeedHoldMs = 4000;          // the feed's 4 s (DESIGN §9.5)
inline constexpr Mono kLateGraceMs = 500;          // a line never drawn is let go this long after its deadline (impl)

// The hour's word in a pool key: "dawn", "day", "dusk" or "night"; "-" when not known.
[[nodiscard]] std::string_view hour_word(const std::optional<proto::Clock>& c) noexcept;
// A label's hold (DESIGN §9.5): clamp(1.0 s + 0.06 s × characters, 1.8 s, 3.5 s).
[[nodiscard]] std::uint32_t label_hold_ms(std::string_view text) noexcept;
// The catalogue's id as an NpcSaid motive (events.hpp's order follows the catalogue's).
[[nodiscard]] augur::Motive motive_of(Reaction r) noexcept;
// An idle pool key's ctx in the world as it is: `{region}:{time}:-`, each `-` when not known (weather waits for S6's
// flags; NPC §9.5). The core's pool job asks for the key serving reads.
[[nodiscard]] std::string idle_ctx(const BarkWorld& w);
// The key a card's answer to a line is kept under (NPC §9.5's `answer:{t}`): "answer:idle" for a mutter at a post,
// "answer:greet_npc" for a greeting; every other line heard is answered from the seeds alone, under "answer".
[[nodiscard]] std::string answer_key(augur::Motive heard);
// The context of a card's calm lines to its own (`greet_npc`, `answer:{t}`): no place, hour or weather.
inline constexpr std::string_view kCalmCtx = "-:-:-";
// Whether a trigger's event can set two others against each other (an engagement, a blow or a kill between two NPCs),
// and so has a `vs:other` key beside its `vs:tarnished` one.
[[nodiscard]] bool meets_others(const Trigger& t) noexcept;

struct BarksIn {
  const std::vector<augur::Event>* events = nullptr;  // the step's, in dispatch order
  BarkWorld world;
  const proto::UiEvent* ui = nullptr;  // BarkShown or BarkDropped, or none
  OwnIn own;                           // the own lines' (own_lines.hpp)
  LiveIn live;                         // a card's own live line's (live_lines.hpp)
  std::optional<CalledLine> called;    // a call-out's reply (callout.hpp), ready to show
};

struct BarksOut {
  std::vector<proto::BarkView> views;  // every line admitted and not let go, oldest first
  std::vector<augur::Event> said;      // NpcSaid (K) for the lines shown on this step, without ids or audiences
  std::vector<BarkNote> notes;
  std::vector<Refused> refused;  // the reactions a rule refused on this step (the own lines' are in `own`)
  OwnOut own;  // the own lines', and in `own.said` every persona's line shown (a bark's too)
  std::vector<proto::LlmRequest> requests;  // a card's own live line's call, its record's notes and what to cancel
  std::vector<CallNote> calls;
  std::vector<proto::RequestId> cancels;
};

class PoolCache;
struct LightKeys;  // light_check.hpp

class Barks {
 public:
  // The triggers and the personas (whose records may seed a key); both outlive the scheduler's use of them.
  void set_content(const Triggers* triggers, const Directory* personas) noexcept;
  // The generated lines (NPC §9.5's pools), served before a card's seeds for a pool trigger; null: seeds alone. The
  // cache outlives the scheduler's use of it.
  void set_pools(const PoolCache* pools) noexcept { pools_ = pools; }
  // Whether a line, generated or written, may not be shown at the player's settings (`safety.level`); unset: each may.
  void set_refused(std::function<bool(std::string_view)> refused) { refused_ = std::move(refused); }
  // The seed root of line choice: 0 in game; the scenarios' seeds (NPC §9.6).
  void set_line_seed(std::uint64_t root) noexcept { root_ = root; }

  [[nodiscard]] BarksOut step(BarksIn in, const BarkContext& ctx);

  // Loading, the title, a content load: every line, request, ring, key (a persona's too: spoke_pt holds its cooldowns
  // across) and remembered squad goes.
  void clear();
  // Another playthrough begins (Pacer::restart).
  void start_playthrough();
  // Rest and the Tarnished's death: the generic speakers' keys and the waiting requests.
  void clear_generic();

  [[nodiscard]] const Pacer& pacer() const noexcept { return pacer_; }
  [[nodiscard]] const BarkState& state() const noexcept { return state_; }
  [[nodiscard]] std::size_t displays() const noexcept { return displays_.size(); }
  [[nodiscard]] const OwnLines& own() const noexcept { return own_; }
  [[nodiscard]] OwnLines& own() noexcept { return own_; }
  void forget(std::optional<std::size_t> persona) { own_.forget(persona, pacer_); }  // OwnLines::forget (MEM §9.5)
  void forget_openings() noexcept { own_.forget_openings(); }
  [[nodiscard]] const LiveLines& live() const noexcept { return live_; }

 private:
  struct Pending {
    const Trigger* trigger = nullptr;
    proto::ChrHandle speaker;
    augur::EventId event;
    Mono event_mono = 0;
    float confidence = 1.0f;
    bool vs_other = false;  // the opponent is not the Tarnished (the pool key's bucket)
    std::string line;       // a line between cards: its key's trigger ("answer:idle"); empty: the trigger's own id
    std::optional<augur::ActorRef> to;  // a line between cards: whom it is said to
  };
  // A calm line between two cards (NPC §9.8): whom it is said to, the key its lines are kept under, and a greeting's
  // cooldown key, the pair's.
  struct Between {
    const BarkActor* to = nullptr;
    std::string line;
    std::string pace_key;
  };
  // A pair of cards that came near each other, a greeting's moment until its row's expiry.
  struct Arrival {
    augur::Event ev;
    Mono until = 0;
  };
  struct Display {
    proto::BarkView view;
    Pending info;
    LineClass cls = LineClass::Combat;
    std::uint64_t group = 0;
    bool shown = false;
    Mono shown_at = 0;
    bool seed = true;
    bool live = false;
    std::string kind_key;
    proto::RequestId request = 0;  // the call it came from, or stands in for; 0: none
    bool called = false;           // a call-out's reply: outside the pacing, with gates of its own (callout_gate)
  };
  // A fighter's line asked for as its moment came (fight_lines.hpp), until its answer, or a written line in its place.
  struct Asked {
    Pending info;
    PaceRequest slot;
    PoolKey key;
    std::uint32_t view = 0;
    proto::RequestId request = 0;
    Mono sent_at = 0;
    std::shared_ptr<const LightKeys> light;
  };
  bool request(const Trigger& t, const augur::Event& ev, std::uint32_t order, const BarkWorld& w,
               const BarkContext& ctx, BarksOut& out, const Between* between = nullptr);
  void greetings(const std::vector<augur::Event>* events, const BarkWorld& w, const BarkContext& ctx, BarksOut& out);
  void answers(const Heard* heard, const BarkWorld& w, const BarkContext& ctx, BarksOut& out);
  void admit(const PaceRequest& r, const BarkWorld& w, const BarkContext& ctx, BarksOut& out);
  // A fighter's line as the fight goes: who may ask for one (its card; null: none), its call, and its end.
  [[nodiscard]] const Card* fighter(const Trigger& t, const BarkActor& sp) const;
  [[nodiscard]] const PersonaStage* stage_of(const BarkActor& sp) const;
  bool ask(const Pending& p, const PaceRequest& r, const BarkActor& sp, const BarkWorld& w, BarksOut& out);
  void settle(const BarkWorld& w, const BarkContext& ctx, bool new_epoch, BarksOut& out);
  // A line of an admitted moment, displayed: `text`, or with none one of the speaker's written ones (`from`: the call
  // either came from). False: it has none.
  bool display(const Pending& p, const PaceRequest& r, const BarkActor& sp, std::string text, const Asked* from,
               const BarkWorld& w, const BarkContext& ctx, BarksOut& out);
  void remarks(const LiveIn& in, const std::vector<augur::Event>* events, const BarkWorld& w, const BarkContext& ctx,
               BarksOut& out);
  void reply(const CalledLine& line, const BarkWorld& w, const BarkContext& ctx, BarksOut& out);
  void answer(const proto::UiEvent& ui, const BarkWorld& w, BarksOut& out);
  void sweep(const BarkWorld& w, const BarkContext& ctx, bool new_epoch, BarksOut& out);
  void drop(std::size_t i, Mono at, std::string why, BarksOut& out);
  [[nodiscard]] BarkNote note_of(const Display& d, BarkNote::What what, Mono at) const;
  [[nodiscard]] std::string key_of(const Trigger& t, const augur::Event& ev, const BarkActor& speaker) const;
  [[nodiscard]] static std::uint64_t group_of(const BarkActor& speaker) noexcept;
  // The lines a speaker has for a trigger, and the key they are served under (NPC §9.5's pool key).
  struct Lines {
    std::string key;
    std::vector<LineRef> generated;
    std::vector<LineRef> seeds;
    [[nodiscard]] bool any() const noexcept { return !generated.empty() || !seeds.empty(); }
  };
  // `line` is a line between cards' key (Pending::line), else empty.
  [[nodiscard]] Lines lines_of(const Trigger& t, const BarkActor& speaker, bool vs_other, const BarkWorld& w,
                               std::string_view line = {}) const;
  // Those lines before refused_ is asked of each.
  [[nodiscard]] Lines held_lines(const Trigger& t, const BarkActor& speaker, bool vs_other, const BarkWorld& w,
                                 std::string_view line) const;

  const Triggers* triggers_ = nullptr;
  const Directory* personas_ = nullptr;
  const PoolCache* pools_ = nullptr;
  std::function<bool(std::string_view)> refused_;
  Pacer pacer_;
  OwnLines own_;
  LiveLines live_;
  ApproachWatch approach_;  // the game speaks first (approach.hpp)
  PairNear pairs_;  // two personas, or two cards, come near each other (greet_npc's CameNear{X, Y}; pair_near.hpp)
  std::vector<Arrival> arrivals_;      // the pairs of cards that may still greet
  std::set<augur::EventId> answered_;  // the heard lines a card's answer was asked for, while they live
  const OwnHost* host_ = nullptr;  // the step's (a persona's spoke_pt)
  const LiveIn* fight_ = nullptr;  // the step's (a fighter's line as the fight goes)
  std::optional<Asked> asked_;
  std::uint64_t next_ask_ = 0;
  std::vector<proto::RequestId> cancel_;           // the call a clear gave up, cancelled on the next step
  std::deque<std::pair<std::string, Mono>> said_;  // what fighters said lately (kFightSaid)
  BarkState state_;
  std::map<std::uint64_t, Pending> pending_;  // by the request's id
  std::vector<Display> displays_;
  std::map<std::uint64_t, Mono> engaged_at_;          // the last time each handle was in a fight
  StruckFirst struck_first_;                          // whom the Tarnished struck first (struck_first.hpp)
  std::map<std::uint64_t, augur::SquadId> squad_of_;  // each handle's last squad (a victim has left its own)
  std::uint64_t next_request_ = 1;
  std::uint32_t next_view_ = 1;
  std::uint64_t epoch_ = 0;
  bool native_was_ = false;
  std::optional<Mono> native_ended_;
  std::uint64_t root_ = 0;
};

}  // namespace en::core
