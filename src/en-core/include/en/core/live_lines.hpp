#pragma once
// A common fighter's own live line (NPC §9.9, §7.8; DESIGN §9.8; S13.2.c): on its autonomy tick, one short call on
// the `bark_live` slot, under the pacer's reservation rule. Held by the bark scheduler (barks.hpp), whose pacer and gates
// it shares, and stepped after the rest: autonomy is the last in priority. Pure.
//
// - **The tick** (Augur's AutonomyTick) of a card within `range.hear_m`, at rest: the gates (bark_world.hpp: the
//   generic switch `features.barks`, `autonomy.enabled` and the `autonomy` allowance, a kind with ambient lines, no
//   fight near, S8's sleep signal for the card), and no exchange under way: no line that still lives was said by it or
//   to it. The nearest one goes; one call at a time. The key is the speaker's, its cooldown the autonomy period, from
//   the send.
// - **The call** holds the pools' frame and the card's block (the same cached prefix as its prepared lines'), then the
//   moment: one of the card's `subjects` by §4.6's rotation, the time of day, how it fares, who is near, what one of
//   its own just said, and its own last two lines of the past minute.
// - **The answer** is held to the rules of an idle line of the card's (validate_pool_batch), with no retry. A lone "."
//   is silence; a failure, a refused line or no answer in 5 s (impl; the client's own bound is 3 s) is silence too,
//   since autonomy has no seed. The reservation keeps its slot either way.
// - **Shown at once** when ready, its gates asked again and the gap checked; else dropped. The scheduler displays it as
//   any card's line, so its own may answer it (an `answer:idle` key).
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/bark_pool.hpp"
#include "en/core/bark_world.hpp"
#include "en/core/conversation.hpp"  // CallNote
#include "en/core/heard.hpp"
#include "en/core/own_lines.hpp"
#include "en/core/schedule.hpp"
#include "en/core/triggers.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/llm.hpp"

namespace en::core {

// Its calls' ids: within the own lines' range (the core hands both the same events), above every id of theirs.
inline constexpr proto::RequestId kLiveLineRequests = kOwnLineRequests + (proto::RequestId{1} << 48);
inline constexpr std::string_view kLiveFolder = "prompts/live";
inline constexpr Mono kLiveCallMs = 5000;    // a call not ended by then (impl)
inline constexpr Mono kLiveRingMs = 60000;   // "You said a moment ago": the last minute
inline constexpr std::size_t kLiveRing = 2;  // and at most two lines of it

struct LiveIn {
  bool speech = false;                       // a call may go: L3 or above, AI allowed, not paused (C4)
  std::span<const ContentFile> prompts;      // prompts/pool/, prompts/live/ and prompts/registers/
  const SeedWords* words = nullptr;
  const Lexicon* lexicon = nullptr;
  const Sanitizer* sanitizer = nullptr;
  std::span<const std::string> player_names;  // the Tarnished's name as the game shows it
  Safety safety = Safety::Faithful;
  const proto::LlmEvent* llm = nullptr;  // an event of an own request
  const Heard* heard = nullptr;          // the heard lines (NPC §9.8)
  // A fighter's line as its moment comes (fight_lines.hpp; O262): whether its call may go, the card of a named one who
  // fights (null: none), and the light check's keys (O224; null while features.light_check is off).
  bool fight = false;
  std::function<const Card*(std::size_t)> persona_card;
  const LightList* light = nullptr;
};

// The moment, for the call's prompt.
struct LiveMoment {
  std::string subject;  // empty: none
  std::string time;     // "day", "night", ...; "-" when not known
  std::string state;    // "", "hurt" or "badly hurt"
  std::size_t mates = 0;  // how many of its own stand near (`near` is a macro in windows.h)
  std::string just_now;  // what one of its own just said; empty: nothing
  std::vector<std::string> ring;  // its own last lines, oldest first
};

// What the moment is for `a` as the world stands: the hour, how it fares, who of its own is near and what one of them
// just said. The subject and the ring are the caller's.
[[nodiscard]] LiveMoment live_moment(const BarkActor& a, const BarkWorld& w, const Heard* heard);

// A short line's messages: the pools' frame (its card's block among `context`, card_context's), then `folder`'s task,
// 02_task.j2: one prefix for a kind's prepared lines, its own live line and its answer to a call-out (callout.hpp).
[[nodiscard]] proto::Expected<std::vector<proto::Message>, std::string> framed_messages(
    std::span<const ContentFile> files, std::string_view folder, const nlohmann::json& context);

// The call's messages: the pools' frame with the card's block, then prompts/live/'s task.
[[nodiscard]] proto::Expected<std::vector<proto::Message>, std::string> live_messages(
    std::span<const ContentFile> files, const Card& card, std::uint8_t variant, const LiveMoment& moment);

// A line ready to show, for the scheduler to display.
struct LiveLine {
  std::uint32_t view = 0;
  proto::RequestId request = 0;
  proto::ChrHandle speaker;
  std::string text;
  augur::EventId event;
  Mono event_mono = 0;
};

struct LiveOut {
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<CallNote> calls;
  std::vector<BarkNote> notes;
  std::vector<Refused> refused;
  std::optional<LiveLine> line;
};

class LiveLines {
 public:
  // `next_view` is the scheduler's counter of view ids, one taken for each line asked for.
  [[nodiscard]] LiveOut step(const LiveIn& in, const BarkWorld& w, const BarkContext& ctx,
                             const std::vector<augur::Event>* events, const Triggers* triggers, Pacer& pacer,
                             std::uint32_t& next_view);
  // A line of a card's was shown, whatever its source (its ring).
  void said(proto::ChrHandle speaker, std::string text, Mono at);
  // Loading, the title, a content load, a rest or the Tarnished's death: the call and the rings go.
  void clear(Pacer& pacer);

  [[nodiscard]] bool calling() const noexcept { return run_.has_value(); }
  // A speaker's own lines of the last minute, oldest first.
  [[nodiscard]] std::vector<std::string> ring(proto::ChrHandle speaker, Mono now) const;

 private:
  struct Run {
    proto::RequestId request = 0;
    std::uint32_t view = 0;
    proto::ChrHandle speaker;
    PoolKey key;
    std::string kind_key;
    augur::EventId event;
    Mono event_mono = 0;
    Mono sent_at = 0;
    std::uint64_t epoch = 0;
  };
  struct Said {
    std::string text;
    Mono at = 0;
  };
  bool request(const BarkActor& a, const augur::Event& ev, const Trigger& t, const LiveIn& in, const BarkWorld& w,
               const BarkContext& ctx, Pacer& pacer, std::uint32_t& next_view, LiveOut& out);
  void drop(Pacer& pacer, Mono at, std::string why, LiveOut& out);
  [[nodiscard]] BarkNote note(BarkNote::What what, Mono at) const;

  std::optional<Run> run_;
  std::map<std::uint64_t, std::deque<Said>> rings_;
  std::vector<proto::RequestId> cancel_;
  std::uint64_t next_ = 0;
};

}  // namespace en::core
