#pragma once
// The game's own talk with somebody, opened for the Tarnished by one tap of its talk key (O286's next step; proposal 0024
// §6): "Purchase" or "Sell" on a screen of ours leads to the game's own page that way. The talk begins, the person's list
// comes as it always does, and the line is chosen in it by line_pick.hpp. This is the key alone, and every way it isn't
// pressed. Pure: the DLL brings the snapshots and asks GraceUI (win/line_taps.cpp).
//
// - **Only where the game itself offers it**, on a look not older than kOpenFreshMs: a talk, by the number that the
//   build's layout names for one (Ui::offer_talk; never where it names none), shown on the screen, with that very person,
//   and no window of a talk up. The same key lifts an item, opens a door and rests at a grace: with any other offer, or
//   none, it isn't pressed. What they call out by themselves leaves the offer where it is, so the offer tells whether a
//   talk is under way, and not their voice.
// - **On two looks in a row.** The offer can come and go within a tenth of a second while the player stands still
//   (Lodestar 47), so one look alone isn't enough.
// - **Under way** is a talk once a window of it has come up, or they speak and the offer has gone. Before our own tap the
//   offer must have been gone for kOpenGoneMs: what they call out may fall together with a look that hasn't the offer, and
//   the wish would be over with no key pressed and no talk.
// - **Only while our own screen holds the keys**, so that the player's hand and ours never act at once.
// - **Once.** Whatever becomes of it, it isn't pressed again for the same wish.
#include <cstdint>
#include <optional>
#include <string_view>

#include "en/core/game_question.hpp"
#include "en/proto/snapshot.hpp"
#include "en/shell/line_pick.hpp"

namespace en::shell {

inline constexpr std::uint64_t kOpenFreshMs = 150;    // how old the look may be on which the tap is asked for
inline constexpr std::uint64_t kOpenAskMs = 2'000;    // for the offer to stand and GraceUI to take the tap
inline constexpr std::uint64_t kOpenGoneMs = 300;     // without the offer, for a talk that no tap of ours began
inline constexpr std::uint64_t kOpenHeardMs = 2'000;  // from the tap's end, for the talk to begin: 0.1 s in round 34
inline constexpr std::uint64_t kOpenEndMs = 1'000;    // for the tap's end to be told: GraceUI gives it a fifth of a second

enum class OpenEnd : std::uint8_t {
  Opened,      // the talk is under way
  NotOffered,  // the game offers no talk with them
  OtherAct,    // it offers something else there first, at the same key
  Refused,     // GraceUI takes no taps of ours: not allowed, or too many
  Player,      // the player pressed something, or our screen went
  Unheard,     // the game did nothing with the key, or never read it
};
[[nodiscard]] std::string_view to_string(OpenEnd e) noexcept;
[[nodiscard]] core::TalkEnd told(OpenEnd e) noexcept;  // the core's word for it

class TalkOpen {
 public:
  void want(proto::ChrHandle who, std::uint64_t now) noexcept;
  void stop() noexcept { who_.reset(); }

  struct In {
    std::uint64_t now = 0;
    const proto::Ui* ui = nullptr;  // the newest look, and when it was
    std::uint64_t at = 0;
    bool ours = false;    // our own screen holds the keyboard and the pad
    bool stands = false;  // and is the one in which it was asked for
    Tapped tapped = Tapped::Nothing;
  };
  struct Out {
    bool tap = false;
    std::optional<OpenEnd> end;
  };
  Out step(const In& in) noexcept;

  [[nodiscard]] bool busy() const noexcept { return who_.has_value(); }
  [[nodiscard]] std::optional<proto::ChrHandle> who() const noexcept { return who_; }

 private:
  Out ended(OpenEnd e) noexcept;
  [[nodiscard]] bool offered(const proto::Ui& ui) const noexcept;

  enum class At : std::uint8_t {
    Waiting,  // for the offer, and for GraceUI
    Asked,    // the tap was asked for, and isn't over
    Pressed,  // the game has read it
  };
  std::optional<proto::ChrHandle> who_;
  At at_ = At::Waiting;
  std::uint64_t since_ = 0;      // the wish, then the tap's asking, then its end
  std::uint32_t window_ = 0;     // the number of the talk's last window as the wish came
  bool first_ = true;            // no look yet
  std::uint64_t looked_ = 0;     // the last look, and the first of those in a row that have the offer; 0: none
  std::uint64_t offered_ = 0;
  std::uint64_t spoken_ = 0;     // the first of those in a row on which they speak and there is no offer; 0: none
};

}  // namespace en::shell
