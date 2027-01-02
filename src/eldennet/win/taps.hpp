#pragma once
// What GraceUI says of a tap that EldenNet asks it for (graceui.h, GRACEUI_TAP_*), in the words of the steps that
// asked: for the game's own lists, questions and talks (line_taps.cpp) and for its page of goods (goods_taps.cpp).
#include <cstdint>
#include <string_view>

#include "dll.hpp"
#include "en/overlay/overlay.hpp"
#include "en/shell/line_pick.hpp"

namespace eldennet {

using en::shell::Tapped;

// What GraceUI answered last that was no "taken", and how a tap ended that wasn't read, for the log.
[[nodiscard]] inline std::string_view word_of(std::uint32_t answer) noexcept {
  switch (answer) {
    case GRACEUI_TAP_TAKEN: return "none";
    case GRACEUI_TAP_NOT_ALLOWED: return "not_allowed";
    case GRACEUI_TAP_INPUT_HELD: return "input_held";
    case GRACEUI_TAP_PLAYER: return "player";
    case GRACEUI_TAP_UNDER_WAY: return "under_way";
    case GRACEUI_TAP_NOT_HELD_BACK: return "not_held_back";
    case GRACEUI_TAP_TOO_MANY: return "too_many";
    case GRACEUI_TAP_NOT_NOW: return "not_now";
#ifdef GRACEUI_TAP_ON_GOODS
    case GRACEUI_TAP_NO_PRESS: return "no_press";
#endif
    case kNoTaps: return "no_taps";
    default: return "other";
  }
}
[[nodiscard]] inline Tapped tapped_of(std::uint32_t answer) noexcept {
  switch (answer) {
    case GRACEUI_TAP_TAKEN: return Tapped::Taken;
    case GRACEUI_TAP_PLAYER: return Tapped::Player;
#ifdef GRACEUI_TAP_ON_GOODS
    // On a page of goods: what the player's own press allowed is over, for they did something else since, or it was long
    // ago. That is no refusal: they allow it, and press again.
    case GRACEUI_TAP_NO_PRESS: return Tapped::Player;
#endif
    case GRACEUI_TAP_INPUT_HELD:  // GraceUI's menu, over the box: the box has it again after it
    case GRACEUI_TAP_UNDER_WAY:
    case GRACEUI_TAP_NOT_HELD_BACK:
    case GRACEUI_TAP_NOT_NOW: return Tapped::Later;
    default: return Tapped::Refused;
  }
}

// To the asking to hold the player back: "too many" there is one within the last half second, and the next will do.
[[nodiscard]] inline Tapped held_of(std::uint32_t answer) noexcept {
  return answer == GRACEUI_TAP_TOO_MANY ? Tapped::Later : tapped_of(answer);
}

// Where our screen holds all that the player has in hand, "the player" can only be the camera that they turn under it, or
// have just begun to (GraceUI's D540): the key waits for its end.
[[nodiscard]] inline Tapped under(const Holds& h, Tapped t) noexcept {
  return h.all && t == Tapped::Player ? Tapped::Later : t;
}

[[nodiscard]] inline Tapped ended_as(std::uint32_t end) noexcept {
  return end == GRACEUI_TAP_END_GIVEN    ? Tapped::Given
         : end == GRACEUI_TAP_END_UNREAD ? Tapped::Unread
                                         : Tapped::Player;
}

}  // namespace eldennet
