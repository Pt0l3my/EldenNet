// The journey's pictures, EldenNet's side (pictures.hpp; S14.3.e; WHY§1129).
#include "en/overlay/pictures.hpp"

#include <algorithm>
#include <cmath>

#include "en/overlay/barks.hpp"
#include "en/overlay/memory.hpp"
#include "graceui.h"

namespace en::overlay {

std::optional<Crop> crop_of(const proto::CameraView& camera, const std::array<float, 3>& feet, float aspect) noexcept {
  const std::array<float, 3> head{feet[0], feet[1] + kCropStandM, feet[2]};  // y up, as the labels' anchor
  const barks::Projection low = barks::project(camera.view, camera.fov_rad, feet, aspect);
  const barks::Projection high = barks::project(camera.view, camera.fov_rad, head, aspect);
  if (low.behind || high.behind) return std::nullopt;
  const float mid_x = (low.ndc_x + high.ndc_x) / 2.0f;
  const float mid_y = (low.ndc_y + high.ndc_y) / 2.0f;
  if (!std::isfinite(mid_x) || !std::isfinite(mid_y) || std::fabs(mid_x) > 1.0f || std::fabs(mid_y) > 1.0f) {
    return std::nullopt;
  }
  // Ndc to the frame's fractions: x from the left, y from the top; the figure's height as a fraction of the frame's.
  const float figure = std::fabs(high.ndc_y - low.ndc_y) / 2.0f;
  const float side = std::max(figure / kCropFill, kCropMinSide);
  if (!std::isfinite(side) || side >= 1.0f) return std::nullopt;
  const float cx = (mid_x + 1.0f) / 2.0f;
  const float cy = (1.0f - mid_y) / 2.0f;
  Crop c;
  c.w = side;
  c.h = side;
  c.x = std::clamp(cx - side / 2.0f, 0.0f, 1.0f - side);
  c.y = std::clamp(cy - side / 2.0f, 0.0f, 1.0f - side);
  return c;
}

std::optional<Crop> portrait_of(const proto::CameraView& camera, const std::array<float, 3>& feet,
                                const PortraitBand& band, const std::array<float, 3>& player, float width_px,
                                float height_px) noexcept {
  if (!(width_px > 0.0f) || !(height_px > 0.0f) || !(band.high_m > band.low_m)) return std::nullopt;
  const float aspect = width_px / height_px;
  const auto above = [&](const std::array<float, 3>& at, float m) {
    return barks::project(camera.view, camera.fov_rad, {at[0], at[1] + m, at[2]}, aspect);
  };
  // Ndc to pixels: x from the left, y from the top.
  const auto px = [&](const barks::Projection& p) { return (p.ndc_x + 1.0f) / 2.0f * width_px; };
  const auto py = [&](const barks::Projection& p) { return (1.0f - p.ndc_y) / 2.0f * height_px; };
  const barks::Projection low = above(feet, band.low_m);
  const barks::Projection high = above(feet, band.high_m);
  if (low.behind || high.behind) return std::nullopt;
  const float side = std::fabs(py(low) - py(high));
  if (!std::isfinite(side) || side < kPortraitMinPx || side < width_px * kPortraitLeast ||
      side < height_px * kPortraitLeast) {
    return std::nullopt;
  }
  const float left = (px(low) + px(high)) / 2.0f - side / 2.0f;
  const float top = (py(low) + py(high)) / 2.0f - side / 2.0f;
  if (!std::isfinite(left) || !std::isfinite(top) || left < 0.0f || top < 0.0f || left + side > width_px ||
      top + side > height_px) {
    return std::nullopt;
  }
  // The Tarnished before the character, as the game's camera has them in most talks: their box on the screen, by the
  // breadth of their shoulders, over the square's middle half.
  const barks::Projection toes = above(player, 0.0f);
  const barks::Projection crown = above(player, kCropStandM);
  if (!toes.behind && !crown.behind && crown.dist_m < high.dist_m) {
    const float tall = std::fabs(py(toes) - py(crown));
    const float half = tall / kCropStandM * kShouldersM / 2.0f;
    const float mid = (px(toes) + px(crown)) / 2.0f;
    const float head = std::min(py(toes), py(crown));
    const float foot = std::max(py(toes), py(crown));
    const bool across = mid + half > left + side * 0.25f && mid - half < left + side * 0.75f;
    const bool along = foot > top && head < top + side;
    if (across && along) return std::nullopt;
  }
  return Crop{left / width_px, top / height_px, side / width_px, side / height_px};
}

std::string Portraits::key(std::uint16_t journey, std::string_view persona) {
  return Pictures::prefix(journey) + "p." + std::string(persona);
}

bool Portraits::ready(std::uint64_t now_ms) const noexcept {
  return !waiting_ && (!tried_ms_ || now_ms - *tried_ms_ >= kPortraitAgainMs);
}

bool Portraits::still(const Crop& crop, std::uint64_t at) noexcept {
  if (last_ && at == last_at_) return false;
  const auto level = [](float a, float b) { return std::fabs(a - b) <= kPortraitStill; };
  const bool same = last_ && at > last_at_ && at - last_at_ <= kPortraitNextMs && level(crop.x, last_->x) &&
                    level(crop.y, last_->y) && level(crop.w, last_->w) && level(crop.h, last_->h);
  last_ = crop;
  last_at_ = at;
  return same;
}

void Portraits::asked(std::uint64_t ticket, std::uint16_t journey, std::string persona) {
  waiting_ = Waiting{ticket, Taken{journey, std::move(persona)}, false};
}

std::optional<Portraits::Taken> Portraits::ended(std::uint64_t ticket, std::uint32_t status) {
  if (!waiting_ || waiting_->ticket != ticket) return std::nullopt;
  const Waiting w = std::move(*waiting_);
  waiting_.reset();
  if (status != GRACEUI_CAPTURE_OK || w.forgotten) return std::nullopt;
  return w.what;
}

void Portraits::forgotten(std::uint16_t journey) {
  if (waiting_ && waiting_->what.journey == journey) waiting_->forgotten = true;
}

void Pictures::set_limit(std::uint32_t limit) noexcept { limit_ = std::clamp(limit, kMinLimit, kMaxLimit); }

void Pictures::counted(std::uint16_t journey, std::uint32_t stored) {
  Count& c = counts_[journey];
  c.stored = stored;
  c.taken = 0;
}

std::optional<std::uint32_t> Pictures::held(std::uint16_t journey) const {
  const auto it = counts_.find(journey);
  if (it == counts_.end()) return std::nullopt;
  std::uint64_t n = std::uint64_t{it->second.stored} + it->second.taken;
  for (const auto& [ticket, ask] : waiting_) {
    if (ask.journey == journey) ++n;
  }
  return static_cast<std::uint32_t>(std::min<std::uint64_t>(n, 0xFFFFFFFFu));
}

std::optional<Pictures::Ask> Pictures::want(const proto::StoredEvent& ev, std::uint64_t play_ms,
                                            const StageLines& lines) const {
  if (ev.id <= 0 || ev.journey < 1 || ev.t_play_ms < 0) return std::nullopt;
  const auto pt = static_cast<std::uint64_t>(ev.t_play_ms);
  if (pt + kFreshMs < play_ms) return std::nullopt;  // held while the file opened: a later frame would stand for it
  const std::uint64_t conv = ev.conv_id && *ev.conv_id > 0 ? static_cast<std::uint64_t>(*ev.conv_id) : 0;
  auto m = moment_of(static_cast<std::uint64_t>(ev.id), pt, ev.kind, ev.subject, ev.payload, ev.seen, conv);
  if (!m) {
    // A foe's fall the Tarnished saw (SP7): its step's picture, the whole frame (S14.3.f; foes_of).
    const auto f = fight_of(static_cast<std::uint64_t>(ev.id), pt, ev.kind, ev.payload, ev.seen, "");
    if (f && f->won && f->seen && !f->bars.empty()) m = MomentFacts{};
  }
  if (!m || m->kind == MomentFacts::Kind::Native) {
    return std::nullopt;  // nothing the Journey draws (a native talk is never a step of its own)
  }
  std::string once;
  if (m->kind == MomentFacts::Kind::Seen || m->kind == MomentFacts::Kind::Changed) {
    const StageLine::On on = m->kind == MomentFacts::Kind::Seen ? StageLine::On::Seen : StageLine::On::Event;
    if (!lines || m->persona.empty() || m->stage.empty()) return std::nullopt;
    const std::optional<StageLine> l = lines(m->persona, m->stage);
    if (!l || l->base || l->on != on || l->title.empty() || l->line.empty()) return std::nullopt;
    once = std::string(on == StageLine::On::Seen ? "seen/" : "event/") + m->persona + "/" + m->stage;
    if (once_.count({ev.journey, once}) != 0) return std::nullopt;
  }
  const auto n = held(ev.journey);
  if (!n || *n >= limit_) return std::nullopt;  // unread, or at the limit: no more for this journey
  for (const auto& [ticket, ask] : waiting_) {
    if (ask.event == ev.id && ask.journey == ev.journey) return std::nullopt;  // asked already
  }
  return Ask{ev.journey, ev.id, key(ev.journey, ev.id), std::move(once), m->persona};
}

void Pictures::tried(const Ask& ask) {
  if (!ask.once.empty()) once_.emplace(ask.journey, ask.once);
}

void Pictures::asked(const Ask& ask, std::uint64_t ticket) { waiting_[ticket] = ask; }

std::optional<Pictures::Taken> Pictures::ended(std::uint64_t ticket, std::uint32_t status, std::uint32_t width,
                                               std::uint32_t height) {
  const auto it = waiting_.find(ticket);
  if (it == waiting_.end()) return std::nullopt;
  const Ask ask = it->second;
  waiting_.erase(it);
  if (status != GRACEUI_CAPTURE_OK || width < 1 || width > 512 || height < 1 || height > 512) return std::nullopt;
  if (auto c = counts_.find(ask.journey); c != counts_.end()) ++c->second.taken;
  return Taken{ask.journey, ask.event, width, height};
}

void Pictures::forgotten(std::uint16_t journey) {
  std::erase_if(waiting_, [&](const auto& kv) { return kv.second.journey == journey; });
  std::erase_if(once_, [&](const auto& o) { return o.first == journey; });
  if (auto c = counts_.find(journey); c != counts_.end()) c->second = Count{};
}

std::string Pictures::key(std::uint16_t journey, proto::EventId event) {
  return "j" + std::to_string(journey) + ".s" + std::to_string(event);
}

std::string Pictures::prefix(std::uint16_t journey) { return "j" + std::to_string(journey) + "."; }

}  // namespace en::overlay
