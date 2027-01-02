// The way into a page of the game's own from ours (proposal 0024 §10; O286's note of 2027-01-01): "Buy" on the goods
// beside somebody, or an entry of theirs that leads to another of the game's menus ("Sell"), opens the game's talk
// with that person and has the entry chosen in their list. The shell presses the key that the game itself shows for
// the talk, once (Outputs::open_talk, CoreInput::TalkOpened); the line is lit and chosen as one in words is
// (game_question.hpp). What is bought, sold or changed on that page is the player's own press.
//
// - Asked for by the player alone, never by a person or a model, and only while the game offers the talk with that very
//   person at this moment. The offer can be away for a look or two while the player stands still (talk_open.hpp), so it
//   is waited for a little before they are told to step closer.
// - Once. It is over when the entry is chosen, and for good when the talk didn't open, when it ends or is another's,
//   when a fight begins, or when their list has no such entry. Nothing is pressed twice: a notice says what is left to
//   the player's own hand.
//
// Its name and words are the game's: in memory and on our own surfaces, and in no log. Pure.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/conversation.hpp"
#include "en/core/game_question.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

struct WayNote {  // for the log, in fixed words
  enum class What : std::uint8_t {
    Asked,     // the shell is asked for the talk
    Opened,    // it runs, in `ms` from the start
    Chosen,    // the entry's line is being chosen, in `ms`
    Far,       // the game doesn't offer the talk from here
    OtherAct,  // it offers something else there first
    ByHand,    // the talk didn't open: the player's own key is left
    Gone,      // the talk ended, or is another's, or a fight began
    NoEntry,   // their list hasn't got it
  };
  What what = What::Asked;
  std::uint64_t ms = 0;

  friend bool operator==(const WayNote&, const WayNote&) = default;
};
[[nodiscard]] std::string_view to_string(WayNote::What what) noexcept;

class WayIn {
 public:
  // The shell's answer comes within five seconds, or never, and the game's talk is seen right after it.
  static constexpr Mono kOpenMs = 6000;
  static constexpr Mono kOfferMs = 500;  // without the offer, from the wish

  struct Wish {
    proto::ChrHandle body;
    std::int64_t entry = 0;  // of that person's list, by the game's own number of it
    std::string name;        // theirs, as the game shows it
    std::string words;       // the entry's
  };
  struct In {
    Mono now = 0;
    bool may = false;       // switched on, in the world, no danger
    bool offered = false;   // the game offers the talk with `body()` now
    bool native = false;    // a talk of the game's own runs
    proto::ChrHandle with;  // ...with whom, where that is known
  };
  struct Out {
    std::optional<OpenTalk> open;  // once
    std::optional<std::string> notice;
    std::vector<WayNote> notes;
  };

  // The player wants it. While another is on its way, that one stays.
  void want(Wish wish, Mono now);
  // Whether one to another entry is under way already, which `want` leaves as it is: what is asked for now isn't what
  // stands at its end.
  [[nodiscard]] bool elsewhere(proto::ChrHandle body, std::int64_t entry) const noexcept {
    return at_ && at_->asked && (at_->wish.body != body || at_->wish.entry != entry);
  }
  void opened(proto::ChrHandle body, TalkEnd end);
  // What the question's box made of it: the line is being chosen, or their list hasn't got it.
  void met(bool chosen, Mono now);
  [[nodiscard]] Out step(const In& in);
  void clear() noexcept { at_.reset(); }

  // Whom the shell was asked for, or whose talk ran already.
  [[nodiscard]] std::optional<proto::ChrHandle> asked() const {
    return at_ && at_->asked ? std::optional(at_->wish.body) : std::nullopt;
  }
  // The shell has just told that it runs.
  [[nodiscard]] bool told() const noexcept { return end_ == TalkEnd::Opened; }
  // Whose it is, and which entry of theirs is to be taken once their list is up.
  [[nodiscard]] std::optional<proto::ChrHandle> body() const {
    return at_ ? std::optional(at_->wish.body) : std::nullopt;
  }
  [[nodiscard]] std::optional<std::int64_t> entry(proto::ChrHandle of) const {
    return at_ && at_->asked && at_->wish.body == of ? std::optional(at_->wish.entry) : std::nullopt;
  }

 private:
  struct At {
    Wish wish;
    Mono since = 0;
    bool asked = false;   // the shell was asked
    bool native = false;  // the game's talk was seen
  };
  void note(WayNote::What what, Mono now);
  void over(WayNote::What what, Mono now);

  std::optional<At> at_;
  std::optional<TalkEnd> end_;
  std::optional<std::string> notice_;
  std::vector<WayNote> notes_;
};

}  // namespace en::core
