// Own-initiative lines on screen: the feed and the labels (barks.hpp).
#include "en/overlay/barks.hpp"

#include <algorithm>
#include <cmath>

namespace en::overlay::barks {

namespace {

using surfaces::faded;
using surfaces::kNameGold;
using surfaces::kShadow;
using surfaces::kTextInk;
using surfaces::measure;

constexpr char32_t kEllipsis = U'…';

float lh(float px) noexcept { return px * 1.15f; }  // a line's height, as the other surfaces take it

// The fraction left of a fade that began at `at` and lasts `ms`: 1 before it, 0 after it.
float left_of(std::uint64_t now, std::uint64_t at, std::uint64_t ms) noexcept {
  if (now <= at) return 1.0f;
  if (ms == 0 || now >= at + ms) return 0.0f;
  return 1.0f - static_cast<float>(now - at) / static_cast<float>(ms);
}

// The fade in, inside the hold: the first frame drawn is never transparent (its time is the one BarkShown names).
float fade_in(std::uint64_t now, std::uint64_t first) noexcept {
  const std::uint64_t since = now > first ? now - first : 0;
  return std::min(1.0f, static_cast<float>(since + surfaces::kSubmitEveryMs) / static_cast<float>(surfaces::kFadeInMs));
}

const proto::Head* head_of(const Camera& c, proto::ChrHandle h) noexcept {
  return c.feed != nullptr ? barks::head_of(*c.feed, h) : nullptr;
}

float aspect_of(const Display& d, const Camera& c) noexcept {
  if (d.known()) return d.width / d.height;
  return c.feed != nullptr ? c.feed->aspect : 0.0f;
}

}  // namespace

std::size_t distance_step(float dist_m, std::optional<std::size_t> from) noexcept {
  if (!from || *from >= kSteps.size()) {
    std::size_t k = 0;
    while (k + 1 < kSteps.size() && dist_m > kSteps[k].within_m) ++k;
    return k;
  }
  std::size_t k = *from;
  while (k + 1 < kSteps.size() && dist_m > kSteps[k].within_m + kHysteresisM) ++k;
  while (k > 0 && dist_m < kSteps[k - 1].within_m - kHysteresisM) --k;
  return k;
}

float size_at(float dist_m) noexcept {
  float from = kSteps[0].within_m;
  if (!(dist_m > from)) return kSteps[0].scale;
  for (std::size_t k = 1; k < kSteps.size(); ++k) {
    const float to = k + 1 < kSteps.size() ? kSteps[k].within_m : from + 10.0f;
    if (dist_m <= to) {
      return kSteps[k - 1].scale + (kSteps[k].scale - kSteps[k - 1].scale) * (dist_m - from) / (to - from);
    }
    from = to;
  }
  return kSteps.back().scale;
}

Projection project(const proto::RenderFeed& feed, const std::array<float, 3>& point, float aspect) noexcept {
  return project(feed.view, feed.fov_rad, point, aspect);
}

Projection project(const std::array<float, 16>& m, float fov_rad, const std::array<float, 3>& point,
                   float aspect) noexcept {
  Projection p;
  const float dx = point[0] - m[12];
  const float dy = point[1] - m[13];
  const float dz = point[2] - m[14];
  const float x = m[0] * dx + m[1] * dy + m[2] * dz;
  const float y = m[4] * dx + m[5] * dy + m[6] * dz;
  const float z = m[8] * dx + m[9] * dy + m[10] * dz;
  p.dist_m = std::sqrt(dx * dx + dy * dy + dz * dz);
  const float t = std::tan(fov_rad / 2.0f);
  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(t) || !(t > 0.0f) ||
      !(aspect > 0.0f) || !std::isfinite(p.dist_m)) {
    p.dist_m = std::isfinite(p.dist_m) ? p.dist_m : 1e30f;
    return p;
  }
  const float sx = x / (t * aspect);
  const float sy = y / t;
  const float len = std::sqrt(sx * sx + sy * sy);
  if (len > 0.0f) {
    p.dir_x = sx / len;
    p.dir_y = sy / len;
  } else {
    p.dir_y = -1.0f;  // straight ahead or behind: towards the bottom edge
  }
  if (z <= kBehindW) return p;
  p.behind = false;
  p.ndc_x = sx / z;
  p.ndc_y = sy / z;
  p.on_screen = std::fabs(p.ndc_x) <= kOnScreenX && std::fabs(p.ndc_y) <= kOnScreenY;
  return p;
}

Projection in_sight(const proto::RenderFeed& feed, const std::array<float, 3>& pos, float lift, float aspect) noexcept {
  Projection p = project(feed, {pos[0], pos[1] + lift, pos[2]}, aspect);
  if (!p.on_screen && !p.behind) p.on_screen = project(feed, {pos[0], pos[1] + kChestM, pos[2]}, aspect).on_screen;
  return p;
}

const proto::Head* head_of(const proto::RenderFeed& feed, proto::ChrHandle h) noexcept {
  for (const proto::Head& head : feed.heads) {
    if (head.handle == h) return &head;
  }
  return nullptr;
}

std::array<float, 2> edge_point(const Display& d, float dir_x, float dir_y) noexcept {
  const float cx = d.width / 2.0f;
  const float cy = d.height / 2.0f;
  const float ex = cx - kEdgeInset * d.width;
  const float ey = cy - kEdgeInset * d.height;
  float px = dir_x * cx;
  float py = -dir_y * cy;
  if (px == 0.0f && py == 0.0f) py = 1.0f;
  float t = 1e30f;
  if (px != 0.0f) t = std::min(t, ex / std::fabs(px));
  if (py != 0.0f) t = std::min(t, ey / std::fabs(py));
  return {cx + px * t, cy + py * t};
}

std::array<float, 2> to_pixels(const Display& d, float ndc_x, float ndc_y) noexcept {
  return {(ndc_x + 1.0f) / 2.0f * d.width, (1.0f - ndc_y) / 2.0f * d.height};
}

std::vector<std::u32string> wrap_chars(std::u32string_view text, std::size_t chars, std::size_t lines) {
  std::vector<std::u32string> out;
  if (chars == 0 || lines == 0) return out;
  std::size_t i = 0;
  while (i < text.size() && text[i] == U' ') ++i;
  while (i < text.size() && out.size() < lines) {
    // The most whole words from i within `chars`; a word longer than a line is cut where it must be.
    std::size_t fit = i;
    for (std::size_t j = i; j < text.size();) {
      std::size_t k = j;
      while (k < text.size() && text[k] != U' ') ++k;
      if (k - i > chars) break;
      fit = k;
      j = k;
      while (j < text.size() && text[j] == U' ') ++j;
    }
    if (fit == i) fit = std::min(text.size(), i + chars);
    out.emplace_back(text.substr(i, fit - i));
    i = fit;
    while (i < text.size() && text[i] == U' ') ++i;
  }
  if (i < text.size() && !out.empty()) {
    std::u32string& last = out.back();
    while (!last.empty() && last.size() + 1 > chars) last.pop_back();
    while (!last.empty() && last.back() == U' ') last.pop_back();
    last += kEllipsis;
  }
  return out;
}

GraceUiPanelDesc barks_panel(const Display& d) noexcept {
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_HUD;
  p.anchor = GRACEUI_ANCHOR_TOP_LEFT;
  p.x = 0;
  p.y = 0;
  p.width = std::clamp(std::floor(d.width), 1.0f, 16384.0f);
  p.height = std::clamp(std::floor(d.height), 1.0f, 16384.0f);
  return p;
}

// ---- The stage ----

Stage::Stage() {
  lines_.reserve(16);
  dropped_.reserve(8);
}

void Stage::clear() {
  lines_.clear();
  dropped_.clear();
  page_up_ = false;
  last_update_ = 0;
}

bool Stage::seen(std::uint32_t id) const noexcept {
  return std::find(done_.begin(), done_.end(), id) != done_.end();
}

void Stage::lay_feed(Line& l, const Display& d, const Faces& f) const {
  std::u32string text;
  l.gold = 0;
  if (!l.view.name.empty()) {
    text = surfaces::decode(l.view.name);
    text += U": ";
    l.gold = text.size() - 1;  // the name and its colon in gold
  }
  text += surfaces::decode(l.view.text);
  l.rows = surfaces::wrap(f.text, kFeedPx * d.content_scale, text, std::floor(0.30f * d.width), kFeedWrap);
  l.laid_for = d;
}

void Stage::arrive(const proto::BarkView& v, const Display& d, const Faces& f, std::uint64_t now) {
  Line l;
  l.view = v;
  l.arrived = now;
  l.label_rows = floating::even_lines(surfaces::decode(v.text), kLabelChars, kLabelLines);
  for (std::size_t i = 0; i < l.label_rows.size() && i < kLabelLines; ++i) {
    l.row_w1[i] = measure(f.over_head(1.0f, style_.bold), 1.0f, l.label_rows[i]);
  }
  const std::u32string name = surfaces::decode(v.name);
  l.chevron_left = std::u32string(1, kChevronLeft);
  l.chevron_right = name;
  if (!name.empty()) {
    l.chevron_left += U' ';
    l.chevron_left += name;
    l.chevron_right += U' ';
  }
  l.chevron_right += kChevronRight;
  lay_feed(l, d, f);
  lines_.push_back(std::move(l));
}

void Stage::drop(std::size_t i, proto::BarkDrop why) {
  const std::uint32_t id = lines_[i].view.id;
  dropped_.emplace_back(proto::UiEvent::BarkDropped{id, why});
  if (why == proto::BarkDrop::Late) {
    ++counts_.late;
  } else {
    ++counts_.offscreen;
  }
  done_[done_next_] = id;
  done_next_ = (done_next_ + 1) % done_.size();
  lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
}

float Stage::feed_alpha(const Line& l, std::uint64_t now) const noexcept {
  const std::uint64_t first = l.first.value_or(now);
  float a = fade_in(now, first) * left_of(now, first + kFeedHoldMs, kFadeOutMs);
  if (l.leaving) a *= left_of(now, l.leave_at, l.leave_ms);
  return a;
}

float Stage::label_alpha(const Line& l, std::uint64_t now) const noexcept {
  if (!l.has_label) return 0.0f;
  const std::uint64_t first = l.first.value_or(now);
  float a = fade_in(now, first) * left_of(now, first + l.view.hold_ms, kFadeOutMs);
  if (l.label_gone) a *= left_of(now, l.gone_at, kDespawnMs);
  if (l.leaving) a *= left_of(now, l.leave_at, l.leave_ms);
  return a;
}

bool Stage::done(const Line& l, std::uint64_t now) const noexcept {
  if (!l.first) return false;  // unshown: it waits, or is dropped late
  if (l.leaving && l.leave_ms > 0 && now >= l.leave_at + l.leave_ms) return true;
  const std::uint64_t feed_end = *l.first + kFeedHoldMs + kFadeOutMs;
  const std::uint64_t label_end = *l.first + l.view.hold_ms + kFadeOutMs;
  return now >= std::max(feed_end, l.has_label ? label_end : feed_end);
}

std::size_t Stage::live_labels(std::uint64_t now) const noexcept {
  std::size_t n = 0;
  for (const Line& l : lines_) n += l.has_label && label_alpha(l, now) > 0.0f ? 1 : 0;
  return n;
}

void Stage::follow(Line& l, const Camera& camera, const Display& d, std::uint64_t now, float dt_ms) {
  const auto gone = [&] {
    if (l.label_gone) return;
    l.label_gone = true;
    l.gone_at = now;
  };
  const proto::Head* head = camera.usable(now) ? head_of(camera, l.view.speaker) : nullptr;
  if (head == nullptr || !head->present) {
    gone();
    return;
  }
  const floating::Hung at = hung_of(*head);
  const Projection pr = in_sight(*camera.feed, at.from, at.lift_m, aspect_of(d, camera));
  // The switch between on and off screen holds for 150 ms first; a new place, never a slide across the screen.
  if (pr.on_screen != l.on_screen) {
    if (!l.switch_since) l.switch_since = now;
    if (now >= *l.switch_since + kSwitchMs) {
      l.on_screen = pr.on_screen;
      l.switch_since.reset();
      l.placed = false;
    }
  } else {
    l.switch_since.reset();
  }
  l.dist_m = pr.dist_m;
  l.far_off = !l.on_screen && pr.dist_m > kChevronM;
  std::array<float, 2> target{l.x, l.y};
  if (l.on_screen) {
    if (!pr.behind) {
      target = to_pixels(d, pr.ndc_x, pr.ndc_y);
      // Never over the top of the screen: the speaker stands close, and only the place over them is out of sight.
      const float rows = static_cast<float>(l.label_rows.size()) * lh(floating::text_px(d, style_, 1.0f));
      target[1] = std::max(target[1], std::floor(kEdgeInset * d.height) + rows);
    }
    l.step = distance_step(pr.dist_m, l.step);
  } else {
    target = edge_point(d, pr.dir_x, pr.dir_y);
  }
  if (!l.placed || dt_ms <= 0.0f) {
    l.x = target[0];
    l.y = target[1];
  } else {
    const float a = 1.0f - std::exp(-dt_ms / kSmoothTauMs);
    l.x += (target[0] - l.x) * a;
    l.y += (target[1] - l.y) * a;
  }
  l.placed = true;
}

void Stage::update(std::span<const proto::BarkView> barks, const Camera& camera, bool page_up, const Display& d,
                   const Faces& f, std::uint64_t now) {
  page_up_ = page_up;
  const float dt = last_update_ != 0 && now > last_update_ ? static_cast<float>(now - last_update_) : 0.0f;
  last_update_ = now;
  // The lines the model let go of: unshown, at once; shown, a 300 ms fade, unless their own has begun.
  for (std::size_t i = lines_.size(); i-- > 0;) {
    Line& l = lines_[i];
    if (l.leaving) continue;
    const bool listed = std::any_of(barks.begin(), barks.end(), [&](const proto::BarkView& v) {
      return v.id == l.view.id;
    });
    if (listed) continue;
    if (!l.first) {
      done_[done_next_] = l.view.id;
      done_next_ = (done_next_ + 1) % done_.size();
      lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }
    if (now < *l.first + kFeedHoldMs) {
      l.leaving = true;
      l.leave_at = now;
      l.leave_ms = kInterruptMs;
    }
  }
  // The new ones, laid out once.
  for (const proto::BarkView& v : barks) {
    const bool held = std::any_of(lines_.begin(), lines_.end(), [&](const Line& l) { return l.view.id == v.id; });
    if (!held && !seen(v.id)) arrive(v, d, f, now);
  }
  for (std::size_t i = lines_.size(); i-- > 0;) {
    Line& l = lines_[i];
    if (!(l.laid_for == d)) lay_feed(l, d, f);  // a new display (a change of size or scale)
    bool placed_now = false;
    if (!l.first && !l.leaving) {
      // Its first frame comes before its deadline or never (NPC §9.4).
      if (now > l.view.deadline_ms) {
        drop(i, proto::BarkDrop::Late);
        continue;
      }
      if (l.mode == Mode::Waiting) {
        if (l.view.surface == proto::BarkSurface::Feed || page_up) {
          l.mode = Mode::Feed;
        } else if (!camera.usable(now)) {
          // No camera: the feed line alone, unless the group reads and a first render feed is on its way.
          if (!camera.coming(now) || now >= l.arrived + kHeadWaitMs) l.mode = Mode::Feed;
        } else if (const proto::Head* head = head_of(camera, l.view.speaker); head == nullptr || !head->present) {
          if (now >= l.arrived + kHeadWaitMs) l.mode = Mode::Feed;  // no head came: the feed line alone
        } else {
          const floating::Hung at = hung_of(*head);
          const Projection pr = in_sight(*camera.feed, at.from, at.lift_m, aspect_of(d, camera));
          if (!pr.on_screen && pr.dist_m > kChevronM) {
            drop(i, proto::BarkDrop::Offscreen);  // nobody in sight to say it (NPC §10.3)
            continue;
          }
          if (live_labels(now) >= kLabelsMax) {
            l.mode = Mode::Feed;
          } else {
            l.mode = Mode::Label;
            l.has_label = true;
            l.on_screen = pr.on_screen;
            l.placed = false;
            follow(l, camera, d, now, 0.0f);
            placed_now = true;
          }
        }
      }
    }
    if (!placed_now && l.has_label && !l.label_gone) follow(l, camera, d, now, dt);
    if (done(l, now)) {
      done_[done_next_] = l.view.id;
      done_next_ = (done_next_ + 1) % done_.size();
      lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
}

std::size_t Stage::place(const Faces& f, const Display& d, std::uint64_t now,
                         std::array<Placed, kPlacedMax>& out) const {
  if (page_up_) return 0;  // a page outranks every label
  const float s = d.content_scale;
  std::size_t n = 0;
  for (const Line& l : lines_) {
    if (n == out.size()) break;
    if (l.mode != Mode::Label || !l.has_label || l.far_off || !l.placed) continue;
    const float alpha = label_alpha(l, now);
    if (alpha <= 0.0f) continue;
    Placed p;
    p.line = &l;
    if (l.on_screen) {
      const DistanceStep& st = kSteps[std::min(l.step.value_or(0), kSteps.size() - 1)];
      p.scale = st.scale;
      p.alpha = alpha * st.opacity;
      p.px = floating::text_px(d, style_, st.scale);
      float w = 0;
      for (std::size_t r = 0; r < l.label_rows.size() && r < kLabelLines; ++r) w = std::max(w, l.row_w1[r] * p.px);
      const float h = static_cast<float>(l.label_rows.size()) * lh(p.px);
      const float x = std::round(l.x);
      const float y = std::round(l.y);
      p.x0 = std::floor(x - w / 2.0f);
      p.x1 = p.x0 + w;
      p.y1 = y;
      p.y0 = y - h;
    } else {
      p.chevron = true;
      p.scale = 1.0f;
      p.alpha = alpha;
      p.px = kChevronPx * s;
      p.left = l.x < d.width / 2.0f;
      const std::u32string& t = p.left ? l.chevron_left : l.chevron_right;
      const float w = measure(f.text, p.px, t);
      const float h = lh(p.px);
      const float inset_x = kEdgeInset * d.width;
      const float inset_y = kEdgeInset * d.height;
      const float ex = std::clamp(std::round(l.x), inset_x, std::max(inset_x, d.width - inset_x));
      p.x0 = p.left ? ex : ex - w;
      p.x1 = p.x0 + w;
      p.y0 = std::clamp(std::round(l.y - h / 2.0f), inset_y, std::max(inset_y, d.height - inset_y - h));
      p.y1 = p.y0 + h;
    }
    // Nearest first (insertion by distance), so that the nearer label keeps its place.
    std::size_t at = n;
    while (at > 0 && out[at - 1].line->dist_m > l.dist_m) {
      out[at] = out[at - 1];
      --at;
    }
    out[at] = p;
    ++n;
  }
  // A later label that overlaps one placed before it moves up by the overlap and 6 px.
  const float gap = kOverlapGapPx * s;
  for (std::size_t i = 1; i < n; ++i) {
    for (int pass = 0; pass < static_cast<int>(kPlacedMax); ++pass) {
      bool moved = false;
      for (std::size_t j = 0; j < i; ++j) {
        const Placed& a = out[j];
        Placed& b = out[i];
        const bool overlaps = b.x0 < a.x1 && a.x0 < b.x1 && b.y0 < a.y1 && a.y0 < b.y1;
        if (!overlaps) continue;
        const float up = std::round(b.y1 - a.y0 + gap);
        b.y0 -= up;
        b.y1 -= up;
        moved = true;
      }
      if (!moved) break;
    }
  }
  return n;
}

void Stage::over_heads(floating::Writer& w, floating::Sheet& sheet, const Faces& f, const Display& d,
                       std::uint64_t now) const {
  std::array<Placed, kPlacedMax> placed{};
  const std::size_t n = place(f, d, now, placed);
  for (std::size_t i = 0; i < n; ++i) {
    const Placed& pl = placed[i];
    if (pl.chevron) continue;
    const Line& l = *pl.line;
    floating::Item item;
    item.id = std::uint64_t{l.view.id} + 1;  // never 0; a page's have the top bit (chat.cpp)
    item.group = l.view.id + 1;
    item.body = l.view.speaker;
    item.lift_m = floating::lift(style_, floating::tall_of(tall_, l.view.speaker));
    item.lift_joint_m = floating::lift_over_joint(style_);
    item.alpha = pl.alpha;
    item.alpha_next = label_alpha(l, now + surfaces::kSubmitEveryMs) *
                      kSteps[std::min(l.step.value_or(0), kSteps.size() - 1)].opacity;
    (void)w.add(sheet, f, item, l.label_rows, style_.name ? surfaces::decode(l.view.name) : std::u32string(),
                floating::text_px(d, style_, 1.0f), style_.bold);
  }
}

void Stage::paint(Painter& p, const Faces& f, const Display& d, std::uint64_t now, bool labels) const {
  const float s = d.content_scale;
  // The labels and the chevrons.
  std::array<Placed, kPlacedMax> placed{};
  const std::size_t n = place(f, d, now, placed);
  for (std::size_t i = 0; i < n; ++i) {
    const Placed& pl = placed[i];
    const Line& l = *pl.line;
    const float shadow = std::max(1.0f, std::round(1.5f * s * pl.scale));
    if (pl.chevron) {
      const std::u32string& t = pl.left ? l.chevron_left : l.chevron_right;
      p.text(f.text, pl.px, pl.x0 + shadow, pl.y0 + shadow, t, faded(kShadow, pl.alpha));
      p.text(f.text, pl.px, pl.x0, pl.y0, t, faded(kTextInk, pl.alpha));
      continue;
    }
    if (!labels) continue;
    float y = pl.y0;
    const float centre = (pl.x0 + pl.x1) / 2.0f;
    for (std::size_t r = 0; r < l.label_rows.size() && r < kLabelLines; ++r) {
      const float x = std::floor(centre - l.row_w1[r] * pl.px / 2.0f);
      p.text(f.over_head(pl.px, style_.bold), pl.px, x + shadow, y + shadow, l.label_rows[r], faded(kShadow, pl.alpha));
      p.text(f.over_head(pl.px, style_.bold), pl.px, x, y, l.label_rows[r], faded(kTextInk, pl.alpha));
      y += lh(pl.px);
    }
  }
  // The feed: the three newest lines with a feed line, the newest at the bottom.
  const float px = kFeedPx * s;
  const float row = lh(px);
  const float x0 = std::round(kEdgeInset * d.width);
  const float shadow = std::max(1.0f, std::round(1.5f * s));
  float bottom = std::round(0.70f * d.height);
  std::size_t shown = 0;
  for (std::size_t i = lines_.size(); i-- > 0 && shown < kFeedLines;) {
    const Line& l = lines_[i];
    if (l.mode == Mode::Waiting) continue;
    ++shown;
    const float alpha = feed_alpha(l, now);
    const float top = bottom - static_cast<float>(l.rows.size()) * row;
    bottom = top - std::round(4.0f * s);
    if (alpha <= 0.0f) continue;
    float y = top;
    std::size_t gold = l.gold;
    for (const std::u32string& r : l.rows) {
      const std::size_t k = std::min(gold, r.size());
      gold -= k;
      const std::u32string_view name = std::u32string_view(r).substr(0, k);
      const std::u32string_view rest = std::u32string_view(r).substr(k);
      const float xs = p.text(f.text, px, x0 + shadow, y + shadow, name, faded(kShadow, alpha));
      p.text(f.text, px, xs, y + shadow, rest, faded(kShadow, alpha));
      const float xi = p.text(f.text, px, x0, y, name, faded(kNameGold, alpha));
      p.text(f.text, px, xi, y, rest, faded(kTextInk, alpha));
      y += row;
    }
  }
}

void Stage::submitted(std::uint64_t now, std::vector<proto::UiEvent>& out, std::vector<ShownNote>* notes) {
  for (Line& l : lines_) {
    if (l.first || l.mode == Mode::Waiting || l.leaving) continue;
    l.first = now;
    out.emplace_back(proto::UiEvent::BarkShown{l.view.id, now});
    ++counts_.shown;
    ShownNote note;
    note.id = l.view.id;
    const bool label = l.has_label && !l.label_gone && !page_up_ && !l.far_off;
    note.label = label && l.on_screen;
    note.chevron = label && !l.on_screen;
    counts_.labelled += note.label ? 1 : 0;
    counts_.chevrons += note.chevron ? 1 : 0;
    if (notes != nullptr) notes->push_back(note);
  }
}

void Stage::take_dropped(std::vector<proto::UiEvent>& out) {
  for (proto::UiEvent& e : dropped_) out.push_back(std::move(e));
  dropped_.clear();
}

bool Stage::moving(std::uint64_t now) const noexcept {
  const std::uint64_t settle = surfaces::kFadeInMs + surfaces::kSubmitEveryMs;
  for (const Line& l : lines_) {
    if (l.mode == Mode::Waiting) continue;  // nothing to draw until it has its surface
    if (!l.first || l.leaving) return true;
    if (now < *l.first + settle || now >= *l.first + kFeedHoldMs) return true;  // its feed line fades
    if (l.has_label) {
      const bool gone = l.label_gone && now >= l.gone_at + kDespawnMs + surfaces::kSubmitEveryMs;
      const bool over = now >= *l.first + l.view.hold_ms + kFadeOutMs + surfaces::kSubmitEveryMs;
      if (!gone && !over) return true;  // a label follows the camera, or fades
    }
  }
  return false;
}

Stage::Look Stage::look(std::uint32_t id, const Faces& f, const Display& d, std::uint64_t now) const {
  Look out;
  const auto it = std::find_if(lines_.begin(), lines_.end(), [&](const Line& l) { return l.view.id == id; });
  if (it == lines_.end()) return out;
  out.listed = true;
  out.waiting = !it->first && it->mode == Mode::Waiting;
  // The feed's three newest.
  std::size_t shown = 0;
  for (std::size_t i = lines_.size(); i-- > 0 && shown < kFeedLines;) {
    if (lines_[i].mode == Mode::Waiting) continue;
    ++shown;
    if (&lines_[i] == &*it) out.feed = feed_alpha(*it, now);
  }
  std::array<Placed, kPlacedMax> placed{};
  const std::size_t n = place(f, d, now, placed);
  for (std::size_t i = 0; i < n; ++i) {
    if (placed[i].line != &*it) continue;
    out.label = !placed[i].chevron;
    out.chevron = placed[i].chevron;
    out.x = placed[i].chevron ? (placed[i].left ? placed[i].x0 : placed[i].x1) : (placed[i].x0 + placed[i].x1) / 2.0f;
    out.y = placed[i].chevron ? (placed[i].y0 + placed[i].y1) / 2.0f : placed[i].y1;
    out.scale = placed[i].scale;
    out.alpha = placed[i].alpha;
  }
  return out;
}

}  // namespace en::overlay::barks
