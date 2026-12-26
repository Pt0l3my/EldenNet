#pragma once
// The pacing core (NPC §9.4, DESIGN §9.4; O31; v0.4 slice 2): the scheduler's three classes of own-initiative lines,
// admission steps 1 to 6, the gap, the group gap, the rolling window, the cooldown keys, the reservation rule for live
// calls and the input epoch. Pure and stepped with the core, on two clocks: play time (`PlayMs`, the Tarnished's
// play_time_ms) for every pacing value, as the design says, and mono time for expiry and deadlines (the overlay's
// clock, so that a late bark is dropped at draw time). What a line says, who says it and whether its gates hold are
// the bark scheduler's (barks.hpp): the pacer sees requests and a gate callback.
//
// Admission, each step (NPC §9.4):
// 1. drop the requests past their expiry (`mono >= deadline`), of an older input epoch, or failing a gate;
// 2. merge: Combat keeps one per fighting group and one per speaker, Ambient one per speaker, Autonomous one per
//    speaker and one per exchange: the highest priority, then the newest (the latest event), then the first in the
//    step's dispatch order (Augur's order: priority, distance, handle), so that of three soldiers engaging at once the
//    one Augur named first speaks (NPC §9.11's busy fight, t = 0.0);
// 3. a request is admissible when its cooldown key is free (neither cooling nor held by a reservation), `gap_s` has
//    passed since the last own-initiative line of any class, `group_gap_s` since its group's last Combat-class line
//    (Combat only), and its class's window has room, reservations counted; `player_fell` (`exempt`) skips both gaps and
//    the cap, and is still recorded;
// 4. admit at most one: the highest class (Combat, Ambient, Autonomous), then priority, then the newest;
// 5. of the rest, one per class waits for the next step, until its expiry (the best by step 4's order);
// 6. at admission the gap clock, the group clock, the window entry and the cooldown are recorded.
// Whether the request's type is on and allowed for its speaker is one of the gates (step 1's callback).
//
// The reservation rule (DESIGN §9.4): a request that needs a model call is sent only if step 3 admits it now; sending
// takes a window slot and holds its cooldown key. At display the gap is checked again; the window entry then takes the
// display time and the cooldown starts. A reservation that ends with no line keeps its slot, aging from the send time,
// and releases the key; one whose cooldown is its period (autonomy) records the cooldown at send.
//
// Keys: generic speakers' cooldown keys live in RAM and clear on rest, death and loading (`clear_generic`); persona
// keys are kept until a load (`clear_persona`): from slice 4 on the persona's `spoke_pt` (or the session's own record
// of it while the store is not open) holds their cooldowns across a load, and follows a rollback. Bounds (impl): at
// most 64 requests waiting, 4,096 keys cooling.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/behaviour.hpp"
#include "en/core/gate.hpp"  // Mono

namespace en::core {

// Conversation (P0) and Directed (P1) are outside pacing: replies are never refused and never counted.
enum class LineClass : std::uint8_t { Combat, Ambient, Autonomous };  // P2, P3, P4
inline constexpr std::size_t kLineClassCount = 3;
[[nodiscard]] const char* to_string(LineClass c) noexcept;  // "combat", "ambient", "autonomous"

using PlayMs = std::int64_t;

struct PaceClock {
  Mono mono = 0;    // the step's mono time (expiry, deadlines)
  PlayMs play = 0;  // the Tarnished's play time (gap, window, cooldowns)

  friend constexpr bool operator==(const PaceClock&, const PaceClock&) = default;
};

struct PaceRequest {
  std::uint64_t id = 0;  // the caller's, unique while it waits
  LineClass cls = LineClass::Combat;
  std::uint8_t priority = 0;  // the rule's: 0 is highest
  Mono event_mono = 0;        // its event's time: "the newest"
  std::uint32_t order = 0;    // its event's place in the step's dispatch order
  Mono deadline = 0;          // the event's time plus the type's expiry
  std::string key;            // the cooldown key, the type and its scope; empty: none
  bool generic_key = true;    // a generic speaker's key (cleared on rest, death and loading)
  PlayMs cooldown_ms = 0;
  std::uint64_t group = 0;    // Combat: the fighting group; Autonomous: the exchange; 0: none
  std::uint64_t speaker = 0;  // the speaker's handle
  bool exempt = false;        // `player_fell`: neither gap nor the window's cap
  std::uint64_t epoch = 0;    // the input epoch it was made in

  friend bool operator==(const PaceRequest&, const PaceRequest&) = default;
};

// Which of step 3's rules refuses a request (Tools › Event monitor, PAGES §4.6.8), and the play time it lets go at by
// itself; 0: not known (a call still out, or a cap of 0).
enum class PaceHold : std::uint8_t {
  None,
  Cooldown,  // the key is cooling
  Asked,     // a call holds the key: the same line has been asked for
  Gap,       // the gap after any line
  GroupGap,  // the fighting group's gap
  Window,    // the class's lines in the window are used up
};
[[nodiscard]] const char* to_string(PaceHold h) noexcept;  // "none", "cooldown", "asked", "gap", "group_gap", "window"
struct PaceWhy {
  PaceHold hold = PaceHold::None;
  PlayMs until = 0;

  friend constexpr bool operator==(const PaceWhy&, const PaceWhy&) = default;
};

class Pacer {
 public:
  using Holds = std::function<bool(const PaceRequest&)>;

  static constexpr std::size_t kMaxWaiting = 64;
  static constexpr std::size_t kMaxKeys = 4096;

  void set(const Pacing& p) noexcept { pacing_ = p; }
  [[nodiscard]] const Pacing& pacing() const noexcept { return pacing_; }

  // A request in, for the next step. Past kMaxWaiting the worst waiting one goes first.
  void add(PaceRequest r);
  // One admission step (steps 1 to 6 above). `holds` is the gates; it is asked again of every waiting request.
  [[nodiscard]] std::optional<PaceRequest> step(const PaceClock& now, const Holds& holds);
  // Step 3 alone: whether the request would be admitted now (the reservation rule's test, and the decisions').
  [[nodiscard]] bool admissible(const PaceRequest& r, const PaceClock& now) const {
    return why(r, now).hold == PaceHold::None;
  }
  // Which rule refuses it, the first in step 3's order; None: it would be admitted.
  [[nodiscard]] PaceWhy why(const PaceRequest& r, const PaceClock& now) const;

  // The reservation rule. reserve() answers the reservation's id (the request's), or nothing when step 3 refuses.
  [[nodiscard]] std::optional<std::uint64_t> reserve(const PaceRequest& r, const PaceClock& now,
                                                     bool cooldown_at_send = false);
  // The line displays: the gap is checked again (false: refused at display, and the reservation ends with no line);
  // otherwise its window entry takes the display time, the gap and group clocks are set and the cooldown starts.
  [[nodiscard]] bool shown(std::uint64_t reservation, const PaceClock& now);
  // No line: the slot stays, aging from the send time; the key is released.
  void ended(std::uint64_t reservation);
  [[nodiscard]] bool reserved(std::uint64_t reservation) const noexcept;

  // The input epoch: a box opening (chat, call-out, settings). A new one drops every waiting request of an older one.
  void set_epoch(std::uint64_t epoch);
  [[nodiscard]] std::uint64_t epoch() const noexcept { return epoch_; }

  // Rest, the Tarnished's death, loading: the generic speakers' keys and every waiting request go.
  void clear_generic();
  // Loading and the title: the persona speakers' keys go too, whose cooldowns `spoke_pt` holds across (slice 4).
  void clear_persona();
  // Another playthrough, whose play time is a clock of its own: the gap, the groups' gaps and the windows go. By the
  // last one's they would hold until this one's play time had passed it, for hours where it is the shorter.
  void restart();

  // For the tests, the debug view and the scheduler's own checks.
  [[nodiscard]] std::size_t in_window(LineClass c, PlayMs now) const noexcept;
  [[nodiscard]] bool cooling(std::string_view key, PlayMs now) const noexcept;
  [[nodiscard]] std::size_t waiting() const noexcept { return waiting_.size(); }
  [[nodiscard]] const std::vector<PaceRequest>& waiting_requests() const noexcept { return waiting_; }
  [[nodiscard]] std::optional<PlayMs> last_line() const noexcept { return last_line_; }
  [[nodiscard]] std::uint32_t cap(LineClass c) const noexcept;
  // Step 3's parts that differ between speakers, for the speaker filter (NPC §9.2: "off its cooldown key; not in a
  // group under its group gap"): the key neither cooling nor reserved, and the group's gap over.
  [[nodiscard]] bool key_free(std::string_view key, PlayMs now) const noexcept {
    return key_why(key, now).hold == PaceHold::None;
  }
  [[nodiscard]] bool group_ready(std::uint64_t group, PlayMs now) const noexcept {
    return group_why(group, now).hold == PaceHold::None;
  }
  [[nodiscard]] PaceWhy key_why(std::string_view key, PlayMs now) const noexcept;
  [[nodiscard]] PaceWhy group_why(std::uint64_t group, PlayMs now) const noexcept;

  // The waiting requests the last step let go, with no line: for the event monitor.
  struct Gone {
    enum class Why : std::uint8_t {
      Late,    // its moment passed while `pace` held it
      Held,    // a gate closed on it
      Beaten,  // another line of its class, speaker or group came first
    };
    std::uint64_t id = 0;
    Why why = Why::Late;
    PaceWhy pace;
  };
  [[nodiscard]] const std::vector<Gone>& gone() const noexcept { return gone_; }

 private:
  struct Entry {
    PlayMs t = 0;
    std::uint64_t reservation = 0;  // 0: a line admitted or shown; else the reservation that holds it
  };
  struct Cool {
    PlayMs until = 0;
    bool generic = true;
  };
  struct Reservation {
    PaceRequest request;
    bool cooldown_at_send = false;
  };
  void record(const PaceRequest& r, PlayMs at);
  void prune(PlayMs now) const;
  [[nodiscard]] static constexpr PlayMs window_ms() noexcept { return PlayMs{Pacing::kWindowS} * 1000; }
  [[nodiscard]] PaceWhy gaps(const PaceRequest& r, PlayMs now) const noexcept;

  Pacing pacing_;
  std::vector<PaceRequest> waiting_;
  std::vector<Gone> gone_;
  std::optional<PlayMs> last_line_;         // the gap clock
  std::map<std::uint64_t, PlayMs> groups_;  // each fighting group's last Combat-class line
  mutable std::array<std::vector<Entry>, kLineClassCount> window_;
  std::map<std::string, Cool, std::less<>> cooling_;
  std::map<std::uint64_t, Reservation> reservations_;
  std::uint64_t epoch_ = 0;
};

// The order of step 4 (and of step 2 within a class): true when `a` goes before `b`.
[[nodiscard]] bool pace_before(const PaceRequest& a, const PaceRequest& b) noexcept;

}  // namespace en::core
