// What somebody can be asked, on a screen beside them in the world (proposal 0024 §4; GraceUI G54, ABI 1.27): GraceUI
// draws the list and stands it there; here are its words, when it shows, and where. The player says when: it takes no
// input, for the same entries are the chat box's buttons (surfaces.hpp's `offers`).
//
// Portable, on en-proto, nlohmann/json and graceui.h's types. T6 says who (chat.cpp), and the reader's thread says where
// in each of its frames (Stand), so that the screen moves with the picture.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "en/proto/latest.hpp"
#include "en/proto/render.hpp"
#include "en/proto/ui.hpp"
#include "graceui.h"

namespace en::overlay::beside {

// offers.screen (Settings › Interface).
enum class When : std::uint8_t {
  Near,  // whenever the game itself offers to talk with them
  Key,   // with its key alone
  Never,
};
// `asked`: what the key said last beside this person, whatever the setting says by itself: shown, or put away (a press
// each: the owner, 2027-01-01). None before the first press. Nothing of it stands over the game's own menu. The chat
// box has no part in it: each opens and closes by itself (the owner, 2027-01-02).
[[nodiscard]] bool shows(When when, const proto::PersonMenu& m, std::optional<bool> asked) noexcept;

// What the key says, for as long as they are at hand: another person starts anew, and so does one who was gone for a
// while (a look or two without them, as their list is read again, is no leave).
class Asked {
 public:
  static constexpr std::uint64_t kGoneMs = 3000;
  // With each model: whom the screen would stand beside now, if anybody.
  void look(const std::optional<proto::PersonMenu>& m, std::uint64_t now) noexcept;
  // The key went down, while the screen was `shown` or not. Nothing with nobody there.
  void press(bool shown) noexcept;
  void forget() noexcept { asked_.reset(); }  // a fight: with its key alone it shows again once the key is pressed
  [[nodiscard]] std::optional<bool> asked() const noexcept { return asked_; }

 private:
  std::optional<bool> asked_;
  proto::ChrHandle who_;
  std::uint64_t seen_ms_ = 0;
  bool here_ = false;
};

// The list as GraceUI takes it (set_panel_list): the name over the entries, each whole within GraceUI's limits.
[[nodiscard]] std::string list_of(const proto::PersonMenu& m);
// The goods, which are to look at, with a button that leads to the game's own page of them (D541; the owner,
// 2027-01-01), where EldenNet may open that page (PersonMenu::way_in); as they were where there is no room for it.
// `selling`: they are the player's own. `here`: the good is bought or sold by that press (PersonMenu::buys), but for
// the rows that go the other way, each of which says so itself (GraceUI's D555).
[[nodiscard]] std::string to_buy(std::string_view goods, bool selling = false, bool here = false);
// The good whose row was pressed, by the number its shop has for it; none of another list's row.
[[nodiscard]] std::optional<std::uint32_t> good_of(std::string_view row) noexcept;
// The entry whose row was pressed (list_of's), from 0; none of another list's row.
[[nodiscard]] std::optional<std::size_t> entry_of(std::string_view row) noexcept;

// Whom the screen stands beside. `tall_m` is where their head ends, 0 for most people's.
struct Who {
  std::uint64_t panel = 0;  // 0: no screen
  proto::ChrHandle body;
  float tall_m = 0.0f;
  float scale = 1.0f;  // of the screen's own size in the world (offers.size)
  // It faces the Tarnished wherever they stand: their body turns to them, or the player wants it so (offers.faces_me).
  // Else no farther round than a head turns (kHeadTurn), so that beside somebody who sits it stands still as they do
  // (the owner, 2027-01-01: "a sitting NPC will only have it's range of head movement").
  bool follows = true;
  friend bool operator==(const Who&, const Who&) = default;
};
inline constexpr float kHeadTurn = 1.22f;  // 70 degrees to either side of where their body looks
inline constexpr float kTallM = 1.7f;    // most people's
inline constexpr float kLargeM = 2.2f;   // past it a body is as wide as it is tall, or nearly
inline constexpr float kWideShare = 0.3f;  // and the screen stands clear of this share of its height

// Where it stands in this frame: by the camera, their feet and the Tarnished's. None where one of the three isn't there.
[[nodiscard]] std::optional<GraceUiPlace> place_of(const proto::RenderFeed& feed, const Who& who) noexcept;

// What may stand before the screen: the Tarnished as the feed's rods, in its order, so that each is the same part of them
// from place to place. GraceUI keeps the screen free where a rod is nearer to the camera (ABI 1.32, cap "world-front";
// an older one passes them over). Answers how many; none where the feed has none.
using Front = std::array<GraceUiCapsule, GRACEUI_FRONT_MAX>;
[[nodiscard]] std::uint32_t front_of(const proto::RenderFeed& feed, Front& out) noexcept;

// The place given with each feed, some thirty a second, from the reader's thread: it waits for nothing and allocates
// nothing. GraceUI draws the panel between the last two of them, as we draw the words over a head (its D522).
// GraceUI hides a screen whose place has grown old, so a feed without them needs no word. It lives as long as the DLL.
class Stand {
 public:
  using Put = GraceUiStatus (*)(GraceUiConsumer consumer, std::uint64_t panel, const GraceUiPlace* place);
  // T1 at connect, once, before the first frame that matters; never taken back: GraceUI answers for as long as the game runs.
  void through(Put put, GraceUiConsumer me) noexcept;
  // T6: whom it stands beside from now on.
  void who(const Who& w) noexcept { who_.publish(w); }
  // T6, before a screen shows: its first place, by the newest feed it has, so that it never lies on the display first.
  bool first(const proto::RenderFeed& feed, const Who& w) noexcept;
  // The reader's thread, with each feed.
  void frame(const proto::RenderFeed& feed) noexcept;

  struct Counts {
    std::uint32_t placed = 0, refused = 0;
  };
  [[nodiscard]] Counts counts() const noexcept {
    return {placed_.load(std::memory_order_relaxed), refused_.load(std::memory_order_relaxed)};
  }
  // From where the camera saw them in the newest place, for the log: how far off, and its whole vertical angle.
  struct View {
    std::uint32_t cm = 0, tenths_deg = 0;
  };
  [[nodiscard]] View view() const noexcept {
    return {cm_.load(std::memory_order_relaxed), tenths_deg_.load(std::memory_order_relaxed)};
  }

 private:
  bool put(const proto::RenderFeed& feed, const Who& w) noexcept;
  std::atomic<Put> put_{nullptr};
  GraceUiConsumer me_{};
  proto::Latest<Who> who_;
  std::atomic<std::uint32_t> placed_{0}, refused_{0}, cm_{0}, tenths_deg_{0};
};

}  // namespace en::overlay::beside
