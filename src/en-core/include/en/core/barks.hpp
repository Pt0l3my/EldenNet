#pragma once
// The bark scheduler (NPC §9, DESIGN §9.4; v0.4 slice 2): Augur's events in, own-initiative lines out. On every step:
// the surfaces' answers (BarkShown, BarkDropped), the gates again on every line not yet shown and the interrupts on
// every line shown; then each event of the step against the triggers (triggers.hpp), its speaker by the trigger's rule
// among those the gates let speak (bark_world.hpp), a request to the pacer (schedule.hpp); then one admission step,
// and the admitted request's line picked (serving.hpp) and published as a BarkView (step 7). A line shown makes a K
// NpcSaid (heard for `heard_ttl_s`, 6 s; RAM only: the store writes no NpcSaid of its own), which the core gives its id
// and audience. Pure; it reads no clock but the world's.
//
// The lines are the seeds of the speaker's card (and of a persona, where its record seeds the key); `pool` lines wait
// for the pools (slice 9), so a trigger whose lines are pool-only makes no request yet. Nothing here calls a model: the
// live paths (reservations, decisions) come with own lines and exchanges (slices 4, 5, 7), on the pacer's reservation
// rule.
//
// What the overlay owns stays there (slice 3): the feed (≤ 3 lines, 4 s), the labels (≤ 2, their hold, the chevron,
// a speaker beyond 12 m off screen dropped), the fades, and the draw-time deadline (`BarkDropped{Late}`). The core
// lets go of a line never drawn 500 ms after its deadline (impl), and of a shown one when the feed's 4 s are over.
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/bark_world.hpp"
#include "en/core/identity.hpp"
#include "en/core/schedule.hpp"
#include "en/core/serving.hpp"
#include "en/core/triggers.hpp"
#include "en/proto/ui.hpp"

namespace en::core {

inline constexpr std::size_t kBarkMaxBytes = 120;  // NPC §9.5 step 2
inline constexpr Mono kFeedHoldMs = 4000;          // the feed's 4 s (DESIGN §9.5)
inline constexpr Mono kLateGraceMs = 500;          // a line never drawn is let go this long after its deadline (impl)

// A label's hold (DESIGN §9.5): clamp(1.0 s + 0.06 s × characters, 1.8 s, 3.5 s).
[[nodiscard]] std::uint32_t label_hold_ms(std::string_view text) noexcept;
// The catalogue's id as an NpcSaid motive (events.hpp's order follows the catalogue's).
[[nodiscard]] augur::Motive motive_of(Reaction r) noexcept;

// The scheduler's record of one line, for the scenarios, the eval and the debug view. It holds the line's text (our
// seeds now, model text with the pools): never for a log file, a recording or a numbers-only report (PV rules).
struct BarkNote {
  enum class What : std::uint8_t { Admitted, Shown, Dropped };
  What what = What::Admitted;
  std::uint32_t id = 0;  // the BarkView's
  std::string trigger;
  proto::ChrHandle speaker;
  std::string kind_key;
  LineClass cls = LineClass::Combat;
  std::uint64_t group = 0;
  Mono event_mono = 0;
  Mono deadline = 0;
  Mono at = 0;
  std::string text;
  bool seed = true;
  std::string why;  // Dropped: "late", "offscreen", "epoch", "interrupted", "gone", "gate:<held>"

  friend bool operator==(const BarkNote&, const BarkNote&) = default;
};
[[nodiscard]] const char* to_string(BarkNote::What w) noexcept;  // "admitted", "shown", "dropped"

struct BarksIn {
  const std::vector<augur::Event>* events = nullptr;  // the step's, in dispatch order
  BarkWorld world;
  const proto::UiEvent* ui = nullptr;  // BarkShown or BarkDropped, or none
};

struct BarksOut {
  std::vector<proto::BarkView> views;  // every line admitted and not let go, oldest first
  std::vector<augur::Event> said;      // NpcSaid (K) for the lines shown on this step, without ids or audiences
  std::vector<BarkNote> notes;
};

class Barks {
 public:
  // The triggers and the personas (whose records may seed a key); both outlive the scheduler's use of them.
  void set_content(const Triggers* triggers, const Directory* personas) noexcept;
  // The seed root of line choice: 0 in game; the scenarios' seeds (NPC §9.6).
  void set_line_seed(std::uint64_t root) noexcept { root_ = root; }

  [[nodiscard]] BarksOut step(BarksIn in, const BarkContext& ctx);

  // Loading, the title, a content load: every line, request, ring, key and remembered squad goes.
  void clear();
  // Rest and the Tarnished's death: the generic speakers' keys and the waiting requests.
  void clear_generic();

  [[nodiscard]] const Pacer& pacer() const noexcept { return pacer_; }
  [[nodiscard]] const BarkState& state() const noexcept { return state_; }
  [[nodiscard]] std::size_t displays() const noexcept { return displays_.size(); }

 private:
  struct Pending {
    const Trigger* trigger = nullptr;
    proto::ChrHandle speaker;
    augur::EventId event;
    Mono event_mono = 0;
    float confidence = 1.0f;
    bool vs_other = false;  // the opponent is not the Tarnished (the pool key's bucket)
  };
  struct Display {
    proto::BarkView view;
    Pending info;
    LineClass cls = LineClass::Combat;
    std::uint64_t group = 0;
    bool shown = false;
    Mono shown_at = 0;
    bool seed = true;
    std::string kind_key;
  };
  void request(const Trigger& t, const augur::Event& ev, std::uint32_t order, const BarkWorld& w,
               const BarkContext& ctx);
  void admit(const PaceRequest& r, const BarkWorld& w, const BarkContext& ctx, BarksOut& out);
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
  [[nodiscard]] Lines lines_of(const Trigger& t, const BarkActor& speaker, bool vs_other, const BarkWorld& w) const;

  const Triggers* triggers_ = nullptr;
  const Directory* personas_ = nullptr;
  Pacer pacer_;
  BarkState state_;
  std::map<std::uint64_t, Pending> pending_;  // by the request's id
  std::vector<Display> displays_;
  std::map<std::uint64_t, Mono> engaged_at_;          // the last time each handle was in a fight
  std::map<std::uint64_t, augur::SquadId> squad_of_;  // each handle's last squad (a victim has left its own)
  std::uint64_t next_request_ = 1;
  std::uint32_t next_view_ = 1;
  std::uint64_t epoch_ = 0;
  bool native_was_ = false;
  std::optional<Mono> native_ended_;
  std::uint64_t root_ = 0;
};

}  // namespace en::core
