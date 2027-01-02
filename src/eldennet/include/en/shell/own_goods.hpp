#pragma once
// What the player carries, to sell from (the owner, 2027-01-01; proposal 0024 §10): from the list of it that is read from
// the game to goods as the grid shows a merchant's (wares.hpp).
//
// - **The list has numbers alone.** What each is, its name and its picture's number, is asked of the game's tables, each
//   thing once however many of it there are, and once in a start of the game (the owner, 2027-01-02): the next time it
//   stands there at once.
// - **Told as it comes in**, many at a time: what is read already stands there, and the rest follows.
// - **What can't be known isn't there**: a thing with no name, and one that the tables can't be read for. What can't be
//   sold isn't either. One whose sum isn't known stands there without one; and whether a sum is one is known of its
//   kind only once the game's tables were looked through for it (WaresOrder::valued). Until that is over for its kind a
//   thing waits, kOwnWaitMs at most, for it may be one that nobody takes.
// - **Not everything there is sold for the player** (by_hand): no trader gives a thing back. What is worn, or may be, what
//   was made stronger, what has no known sum, or sells for nothing, so that no rune would say that it was sold, and what
//   the game's page can't tell from another of theirs is left to their own hand.
//
// Pure; T6's. Names are the game's: in memory alone, and never in a log, which has counts.
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "en/proto/wares_read.hpp"
#include "en/shell/wares.hpp"

namespace en::shell {

inline constexpr std::uint32_t kOwnRefs = 0x2000'0000;  // its questions' numbers have this bit, a shop's never
inline constexpr std::uint32_t kListRefs = 0x1000'0000;  // and those for the list itself this one
// Things of the player's taken from a list: as many as the grid's tabs hold however they fall on its kinds.
inline constexpr std::size_t kCarriedMost = 2'800;
inline constexpr std::size_t kThingsKept = 4'096;  // whose names stay in memory when the goods are put away
inline constexpr std::uint64_t kOwnWaitMs = 12'000;  // for a kind's sums, from when the goods are wanted

using Carried = proto::OwnThing;

// How often a weapon was made stronger: 0 as it was found, and for all else.
[[nodiscard]] std::uint32_t ware_level(const proto::WareThing& ware) noexcept;

// Why a thing of the player's isn't sold for them; None: it may be.
enum class ByHand : std::uint8_t { None, Worn, MayBeWorn, Stronger, Unsummed, Nothing, Twin };
[[nodiscard]] std::string_view to_string(ByHand b) noexcept;
[[nodiscard]] ByHand by_hand(const Wares::Good& good) noexcept;

// The list itself: asked for when the goods are opened, and again every kWaresLookMs while they are shown, for the player
// uses, buys and sells meanwhile. One that can't be read is asked for again as often; where no place of it is known, never.
class OwnList {
 public:
  // For the log, when it was read for the first time, and whenever that changes: "list", or "no_list" and why.
  struct Note {
    bool read = false;
    proto::OwnMiss miss = proto::OwnMiss::None;
    std::uint32_t things = 0;
    std::uint32_t ms = 0;     // from the question to its end
    std::uint32_t lost = 0;   // parts that didn't come, or not in their order
  };

  void open(std::uint64_t now_ms);
  void close();
  void shown(bool shown) noexcept { shown_ = shown; }
  [[nodiscard]] std::optional<proto::WaresAsk> ask() { return std::exchange(ask_, std::nullopt); }
  void told(const proto::WaresTold& told, std::uint64_t now_ms);
  void tick(std::uint64_t now_ms);
  // Each time that it was read whole; and when the reading of the last one began.
  [[nodiscard]] std::optional<std::vector<Carried>> list() { return std::exchange(list_, std::nullopt); }
  [[nodiscard]] std::uint64_t begun_ms() const noexcept { return begun_ms_; }
  // Once more as soon as may be, seen or not: a piece was sold. One that is under way is read to its end before.
  void again() noexcept { again_ = true; }
  // It can't be read now: told once, until it can.
  [[nodiscard]] bool unread() const noexcept { return open_ && (never_ || (noted_ && !noted_->read)); }
  [[nodiscard]] std::optional<Note> note() { return std::exchange(note_, std::nullopt); }

 private:
  void over(Note n, std::uint64_t now_ms);

  bool open_ = false, shown_ = false;
  bool never_ = false;  // for this session: the layout has no place for it
  std::uint32_t ref_ = kListRefs;
  std::optional<proto::WaresAsk> ask_;
  bool asked_ = false;
  bool again_ = false;
  std::uint64_t asked_ms_ = 0, next_ms_ = 0, begun_ms_ = 0;
  std::vector<Carried> coming_;
  std::uint32_t lost_ = 0;
  std::optional<std::vector<Carried>> list_;
  std::optional<Note> noted_, note_;
};

class OwnGoods {
 public:
  struct News {
    std::vector<Wares::Good> goods;  // in the list's order
    std::size_t carried = 0;         // things of the list, those among them that are still to be read
    bool whole = false;              // none is still to be read
  };
  // For the log, once the list is read whole, and again when it has changed: numbers alone.
  struct Note {
    std::uint32_t carried = 0, held = 0;     // of the list; to be seen
    std::uint32_t unread = 0, nameless = 0;  // left out, for the tables couldn't be read, or have no name
    std::uint32_t kept = 0;                  // likewise, for it can't be sold
    std::uint32_t unsummed = 0;              // there, without what it is sold for
    std::uint32_t twice = 0;                 // left out, for its own number was another's too
    std::uint32_t worn = 0, may_be_worn = 0, stronger = 0;  // of those to be seen
    std::uint32_t by_hand = 0;               // likewise, and not sold for the player
    std::uint32_t unjudged = 0;              // there or left out before it is known whether their kind has sums
    std::uint32_t asked = 0;                 // things asked of the tables since it was opened
    std::uint32_t ms = 0;                    // since it was opened, or for a later list since that came
  };

  void open(std::uint64_t now_ms);
  void close();
  [[nodiscard]] bool is_open() const noexcept { return open_; }

  // All that the player has, each time that it is read: what it said before no longer holds.
  void carried(std::vector<Carried> all, std::uint64_t now_ms);
  // The kinds whose things have their sum where it is looked for; of the others nothing is said about selling.
  // `judged`: those of which it is known by now whether they are such.
  void valued(const Wares::Kinds& kinds, const Wares::Kinds& judged, std::uint64_t now_ms);
  // One question at a time for the game's thread, each given out once.
  [[nodiscard]] std::optional<proto::WaresAsk> ask() { return std::exchange(ask_, std::nullopt); }
  void told(const proto::WaresTold& told, std::uint64_t now_ms);
  void tick(std::uint64_t now_ms);

  // The goods, each time that more of them is known or the list is another.
  [[nodiscard]] std::optional<News> news() { return std::exchange(news_, std::nullopt); }
  [[nodiscard]] std::optional<Note> note() { return std::exchange(note_, std::nullopt); }

 private:
  struct Known {
    proto::WareThing ware;
    bool read = false;
    Wares::Good good;  // what any of it is, with no number of its own
    std::optional<std::int32_t> sell;
  };
  [[nodiscard]] const Known* known(const proto::WareThing& ware) const;
  void next(std::uint64_t now_ms);
  void make_news(std::uint64_t now_ms);

  bool open_ = false, listed_ = false;
  std::uint64_t since_ms_ = 0;
  std::vector<Carried> all_;
  std::vector<Known> known_;  // in the order of their wares
  Wares::Kinds valued_{}, judged_{};
  std::uint64_t opened_ms_ = 0;
  bool waited_ = false;  // for the kinds that aren't judged, long enough
  std::uint32_t ref_ = kOwnRefs;
  std::optional<proto::WaresAsk> ask_, asked_;
  std::uint64_t asked_ms_ = 0;
  std::uint64_t again_ms_ = 0;  // no question before this, for the tables couldn't be read; 0: none to wait for
  std::uint32_t things_asked_ = 0;
  std::optional<News> news_;
  std::optional<Note> note_;
};

}  // namespace en::shell
