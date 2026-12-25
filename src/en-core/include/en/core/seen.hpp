#pragma once
// What the Tarnished perceived lately (proto/seen.hpp; PAGES §4.6.1; SP7): Home's two event cards. The stored events
// (class P) are kept here, the newest kSeenKept of the session; the short-lived ones (class K) are read from Augur's
// own store, which holds them until their time. Only events marked `seen` count (DESIGN §5.4). Pure.
#include <cstddef>
#include <deque>
#include <optional>
#include <span>

#include "en/augur/events.hpp"
#include "en/augur/kstore.hpp"
#include "en/core/cards.hpp"
#include "en/core/identity.hpp"
#include "en/proto/seen.hpp"

namespace en::core {

inline constexpr std::size_t kSeenKept = 40;  // more than a page shows: the page leaves some out (SP5)

// Who an actor is, for a page: the Tarnished, a persona by its profile id, or anyone else with a card's own words.
[[nodiscard]] proto::SeenActor seen_actor(const augur::ActorRef& a, const Directory& cast, std::span<const Card> cards);

// The event as the page's data, or nothing: not perceived by the Tarnished, or of a kind that is not shown.
[[nodiscard]] std::optional<proto::SeenEvent> seen_event(const augur::Event& e, const Directory& cast,
                                                         std::span<const Card> cards);

class SeenLog {
 public:
  // A stored event of the step the Tarnished perceived, kept for Recent events; the oldest go past the list's bound. A
  // short-lived one is left to the live store, so that a long fight's blows never push a death out.
  void note(const augur::Event& e, const Directory& cast, std::span<const Card> cards);
  void clear() noexcept { kept_.clear(); }
  // The stored ones, and the short-lived ones `live` still holds at `now`, each newest first.
  [[nodiscard]] proto::SeenEvents view(const augur::KStore& live, Mono now, const Directory& cast,
                                       std::span<const Card> cards) const;

 private:
  std::deque<proto::SeenEvent> kept_;  // the stored ones, oldest first
};

}  // namespace en::core
