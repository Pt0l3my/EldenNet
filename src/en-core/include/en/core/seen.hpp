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
inline constexpr std::size_t kSeenAllKept = 100;  // both kinds, for Tools › Event monitor (PAGES §4.6.8)

// Who an actor is, for a page: the Tarnished, a persona by its profile id, or anyone else with a card's own words.
[[nodiscard]] proto::SeenActor seen_actor(const augur::ActorRef& a, const Directory& cast, std::span<const Card> cards);

// The event as the page's data, or nothing: not perceived by the Tarnished, or of a kind that is not shown.
[[nodiscard]] std::optional<proto::SeenEvent> seen_event(const augur::Event& e, const Directory& cast,
                                                         std::span<const Card> cards);

class SeenLog {
 public:
  // An event of the step the Tarnished perceived: kept in the whole list, a stored one also in Recent events' own (so
  // that a long fight's blows never push a death out of it); the oldest go past each list's bound.
  void note(const augur::Event& e, const Directory& cast, std::span<const Card> cards);
  void clear() noexcept {
    kept_.clear();
    all_.clear();
  }
  // The stored ones, and the short-lived ones `live` still holds at `now`, each newest first.
  [[nodiscard]] proto::SeenEvents view(const augur::KStore& live, Mono now, const Directory& cast,
                                       std::span<const Card> cards) const;

 private:
  std::deque<proto::SeenEvent> kept_;  // the stored ones, oldest first
  std::deque<proto::SeenEvent> all_;   // both kinds, oldest first
};

}  // namespace en::core
