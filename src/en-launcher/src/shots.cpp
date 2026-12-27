#include "en/launcher/shots.hpp"

#include <algorithm>
#include <cstdio>

#include "en/proto/watch.hpp"

namespace en::launcher {

namespace w = proto::watch;

ShotVerdict ShotPlan::ask(std::uint32_t kind, std::uint64_t now_ms, bool in_front, bool system_page) noexcept {
  if (system_page) {
    ++counts_.kept_back;
    return ShotVerdict::Private;
  }
  const bool kept_for = kind == w::kMomentFlag || kind == w::kMomentHealthZero || kind == w::kMomentTest ||
                        kind == w::kMomentPress || kind == w::kMomentNote;
  const std::uint32_t most =
      kept_for ? limits_.most : limits_.most - std::min(limits_.most, limits_.reserve);
  if (counts_.taken >= most || counts_.bytes >= limits_.bytes_most) {
    ++counts_.cap;
    return ShotVerdict::Cap;
  }
  if (!in_front) {
    ++counts_.away;
    return ShotVerdict::Away;
  }
  if (kind != w::kMomentTest && any_ && now_ms - last_ms_ < limits_.gap_ms) {
    ++counts_.rate;
    return ShotVerdict::Rate;
  }
  return ShotVerdict::Take;
}

void ShotPlan::waited(std::uint32_t n, ShotVerdict why) noexcept {
  switch (why) {
    case ShotVerdict::Away: counts_.away += n; break;
    case ShotVerdict::Covered: counts_.covered += n; break;
    case ShotVerdict::Cap: counts_.cap += n; break;
    case ShotVerdict::Rate: counts_.rate += n; break;
    case ShotVerdict::Private: counts_.kept_back += n; break;
    default: counts_.failed += n; break;
  }
}

ShotCover shot_cover(const ShotRect& inside, std::span<const ShotAbove> above) noexcept {
  ShotCover cover = ShotCover::Clear;
  for (const ShotAbove& a : above) {
    if (!a.shown || a.cloaked || a.minimised || a.games_own || a.left_out) continue;
    if (!a.rect.overlaps(inside)) continue;
    if (!a.layered) return ShotCover::Covered;
    cover = ShotCover::Layered;
  }
  return cover;
}

void ShotPlan::took(std::uint64_t now_ms, std::uint64_t bytes) noexcept {
  ++counts_.taken;
  counts_.bytes += bytes;
  last_ms_ = now_ms;
  any_ = true;
}

void ShotPlan::untook(std::uint64_t bytes) noexcept {
  if (counts_.taken != 0) --counts_.taken;
  counts_.bytes -= std::min(counts_.bytes, bytes);
  ++counts_.kept_back;
}

bool ShotHold::add(std::uint32_t id, std::uint32_t look, std::uint64_t bytes) noexcept {
  if (n_ >= held_.size()) return false;
  held_[n_++] = {id, look, bytes};
  return true;
}

std::size_t ShotHold::settle(std::uint32_t looks, bool system_page, std::span<ShotHeld> out) noexcept {
  std::size_t gone = 0, kept = 0;
  for (std::size_t i = 0; i < n_; ++i) {
    const ShotHeld h = held_[i];
    if (looks == h.look) {
      held_[kept++] = h;  // no look since: still held
    } else if (system_page && gone < out.size()) {
      out[gone++] = h;
    }
  }
  n_ = kept;
  return gone;
}

ShotRect shot_image(std::uint32_t width, std::uint32_t height) noexcept {
  ShotRect whole{0, 0, static_cast<std::int32_t>(width), static_cast<std::int32_t>(height)};
  if (width == 0 || height == 0) return whole;
  // Wider than sixteen to nine: the middle, as wide as the height asks for, rounded to a whole pixel.
  const std::uint64_t wide = (std::uint64_t{height} * 16 + 4) / 9;
  if (wide == 0 || wide >= width) return whole;
  const std::uint32_t side = (width - static_cast<std::uint32_t>(wide)) / 2;
  whole.left = static_cast<std::int32_t>(side);
  whole.right = static_cast<std::int32_t>(side + wide);
  return whole;
}

std::string shot_name(std::uint64_t round_ms, std::uint32_t kind) { return w::shot_name(round_ms, kind); }

bool is_shot_name(std::string_view name) noexcept { return w::is_shot_name(name); }

ShotSize shot_size(std::uint32_t width, std::uint32_t height, std::uint32_t side) noexcept {
  if (width == 0 || height == 0 || side == 0) return {};
  const std::uint32_t longer = std::max(width, height);
  if (longer <= side) return {width, height};
  const auto scaled = [&](std::uint32_t v) {
    const std::uint64_t s = (std::uint64_t{v} * side + longer / 2) / longer;
    return static_cast<std::uint32_t>(std::max<std::uint64_t>(s, 1));
  };
  return {scaled(width), scaled(height)};
}

bool shot_blank(std::span<const std::uint8_t> pixels, std::uint32_t width, std::uint32_t height,
                std::size_t stride) noexcept {
  if (width == 0 || height == 0 || stride < std::size_t{width} * 3) return true;
  if (pixels.size() < stride * (height - 1) + std::size_t{width} * 3) return true;
  const std::uint32_t step_x = std::max<std::uint32_t>(1, width / 64), step_y = std::max<std::uint32_t>(1, height / 64);
  std::uint8_t low[3] = {255, 255, 255}, high[3] = {0, 0, 0};
  for (std::uint32_t y = 0; y < height; y += step_y) {
    const std::uint8_t* row = pixels.data() + stride * y;
    for (std::uint32_t x = 0; x < width; x += step_x) {
      for (int c = 0; c < 3; ++c) {
        const std::uint8_t v = row[std::size_t{x} * 3 + c];
        low[c] = std::min(low[c], v);
        high[c] = std::max(high[c], v);
      }
    }
  }
  for (int c = 0; c < 3; ++c) {
    if (high[c] - low[c] > 8) return false;
  }
  return true;
}

std::string shot_test_text(bool layered, std::string_view folder) {
  std::string text =
      "A test picture of the game's window was taken. Open it before you play: %APPDATA%\\EldenNet\\" +
      std::string(folder) + "\\" + shot_name(0, w::kMomentTest) +
      " . It must show the game and nothing of yours. If it shows anything else, close the game, delete the picture "
      "and say so when you send the files.";
  if (layered) {
    text += " A see-through window of another program (an overlay) lies over the game's window: what it draws may "
            "be in the pictures. Close it if you would not send that.";
  }
  return text;
}

std::string shot_ready_text(std::string_view folder) {
  return "Pictures of the game's window can be taken, as you end a step or press the picture's key. They go to "
         "%APPDATA%\\EldenNet\\" +
         std::string(folder) + " ; look through them before you send your logs, and delete what you do not want to send.";
}

std::string shot_none_text() {
  return "No picture of the game's window could be taken: the copy of the screen gave a blank picture. The round "
         "goes on without pictures. Next time, set the game to borderless or windowed, and say so when you send the files.";
}

std::string shot_kept_back_text() {
  return "No picture is taken while the main menu's system page is up: it shows your character's name. A picture "
         "taken just before it came up is deleted again.";
}

std::string shot_blind_text() {
  return "This build's layout names no bit for the main menu's system page, so EldenNet cannot tell when that page "
         "(which shows your character's name) is up. No picture is taken in this run. The round is a full round "
         "all the same; play on if you like, and say so when you send the files.";
}

std::string shot_list_none_text(bool blind) {
  if (blind) {
    return "EldenNet does not say in this start whether a page with your character's name is up, so no picture is taken. "
           "The steps go on without them.";
  }
  return "No picture is taken at the title, during a load, or while the status page or the system page is up: they can "
         "show your character's name.";
}

std::string shot_covered_text() {
  return "Another window lies over the game's window, so no picture is taken while it does. Move it off the game's "
         "window or close it (the launcher's own panel too: drag it by its top line). If you cannot tell what it "
         "is, play on and say so when you send the files: the round runs without pictures.";
}

std::string shot_said_text(ShotVerdict v) {
  switch (v) {
    case ShotVerdict::Take:
      return "Picture kept.";
    case ShotVerdict::Rate:
      return "No picture: one was taken a moment ago.";
    case ShotVerdict::Cap:
      return "No picture: this start has as many as it may keep.";
    case ShotVerdict::Away:
      return "No picture: the game isn't the window in front.";
    case ShotVerdict::Covered:
      return "No picture: another window lies over the game.";
    case ShotVerdict::Private:
      return "No picture: this screen shows your character's name.";
    case ShotVerdict::Failed:
      break;
  }
  return "No picture: it couldn't be taken.";
}

}  // namespace en::launcher
