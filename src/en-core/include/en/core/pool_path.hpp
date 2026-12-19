#pragma once
// Bark pools, part (b) of S13.2.a slice 9 (NPC §9.5; MEM §8.1, §8.4): the generated lines the core serves, and the
// store requests that keep them. Pure: the store is en-store's, on T9, behind C8.
//
// `PoolCache` holds the lines by pool key, a card variant at a time as the store answered them; serving reads it before
// the seeds (NPC §9.5's serving order) and never touches the store. `PoolPath` asks for them: once the shell says T9
// holds the pools file (CoreInput::Account's `pools`), it retires each loaded card's lines of an older hash, once per
// content load, and reads a card variant's lines the first time the variant is seen in a session. Its requests come
// from its own sequence numbers (kPoolSeq up), so the core routes their answers here before the playthrough's path; a
// pools file that is off (PoolsOff) or missing (NotOpen) stops every pools request for the session, and seeds serve.
// The job that fills a key (part c) adds its requests here.
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/serving.hpp"
#include "en/proto/store.hpp"

namespace en::core {

struct Card;

class PoolCache {
 public:
  // A card variant's lines replace what the cache held for it.
  void fill(const proto::db::PoolRows& rows);
  // A key's lines, oldest first (empty: none).
  [[nodiscard]] std::span<const LineRef> lines(std::string_view key) const;
  // NPC §9.5's idle fallback for an idle key `{card}@{hash}/{variant}/idle/{r}:{t}:{w}`: the first of {r}:{t}:{w},
  // {r}:{t}:- and {r}:-:- with lines, and its lines; the key itself and nothing when none has.
  [[nodiscard]] std::pair<std::string, std::span<const LineRef>> idle(std::string_view key) const;
  [[nodiscard]] std::size_t size() const noexcept { return lines_held_; }
  void clear() noexcept;

 private:
  std::map<std::string, std::vector<LineRef>, std::less<>> by_key_;
  std::size_t lines_held_ = 0;
};

class PoolPath {
 public:
  // The shell's word (CoreInput::Account): T9 holds the pools file. Without it nothing is asked.
  void attach(bool pools) noexcept;
  // The cards of a content load (each card's id and hash): the cache empties, and each card's older lines are retired
  // once the path is attached.
  void set_cards(std::span<const Card> cards);
  // A card variant in the world: its lines are read the first time in the session.
  void saw(const Card& card, std::string_view variant);
  // Whether a result is the pools' (by its sequence number), and if so taken.
  bool on_result(const proto::DbResult& r);
  // The requests waiting, into the step's store requests.
  void pump(std::vector<proto::DbRequest>& out);

  [[nodiscard]] const PoolCache& cache() const noexcept { return cache_; }
  // Off for the session: the pools file tripped, is newer than this build reads, or is not there.
  [[nodiscard]] std::optional<proto::db::Fault> off() const noexcept { return off_; }
  [[nodiscard]] bool attached() const noexcept { return attached_; }
  // The variants asked for this session, and those answered (for the tests and the page's row, part d).
  [[nodiscard]] std::size_t asked() const noexcept { return asked_.size(); }
  [[nodiscard]] std::size_t answered() const noexcept { return answered_; }

 private:
  void send(proto::DbRequest::Op op, std::string what);
  void retire_all();
  void drop_queue() noexcept;  // what was never sent is forgotten

  bool attached_ = false;
  std::optional<proto::db::Fault> off_;
  std::uint64_t seq_ = proto::db::kPoolSeq;
  std::vector<proto::DbRequest> queue_;
  std::map<std::uint64_t, std::string> in_flight_;            // by sequence number: what it asked ("" for a write)
  std::vector<std::pair<std::string, std::string>> cards_;  // the loaded cards' ids and hashes
  bool retired_ = false;                                      // this content load's retirements were sent
  std::set<std::string, std::less<>> asked_;                  // "{card}@{hash}/{variant}"
  std::size_t answered_ = 0;
  PoolCache cache_;
};

}  // namespace en::core
