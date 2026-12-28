// Floating Text: what people say, over their heads (floating.hpp).
#include "en/overlay/floating.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "en/overlay/barks.hpp"

namespace en::overlay::floating {

namespace {

using surfaces::faded;
using surfaces::kNameGold;
using surfaces::kSoftEdge;
using surfaces::kShadow;
using surfaces::kTextInk;
using surfaces::measure;

float lh(float px) noexcept { return px * 1.15f; }  // a line's height, as the other surfaces take it

// The code points of `text` that are no space: what a layout has to hold.
template <class Text>
std::size_t inked(const Text& text) noexcept {
  return static_cast<std::size_t>(std::count_if(text.begin(), text.end(), [](char32_t c) { return c != U' '; }));
}

std::size_t inked(const std::vector<std::u32string>& rows) noexcept {
  std::size_t n = 0;
  for (const std::u32string& r : rows) n += inked<std::u32string>(r);
  return n;
}

bool whole(const std::vector<std::u32string>& rows, std::u32string_view text) noexcept {
  return inked(rows) == inked<std::u32string_view>(text) && (rows.empty() || rows.back().empty() || text.empty() ||
                                                            rows.back().back() == text[text.find_last_not_of(U' ')]);
}

}  // namespace

Style clamped(Style s) noexcept {
  s.size_pct = std::clamp(s.size_pct, kSizeMin, kSizeMax);
  s.height_m = std::isfinite(s.height_m) ? std::clamp(s.height_m, kHeightMin, kHeightMax) : 0.0f;
  return s;
}

float text_px(const Display& d, const Style& s, float scale) noexcept {
  return kTextPx * d.content_scale * (static_cast<float>(s.size_pct) / 100.0f) * scale;
}

float lift(const Style& s, Stature of) noexcept {
  const bool known = std::isfinite(of.tall_m) && of.tall_m > kMostM && of.tall_m <= kTallestM;
  const float tall = known ? of.tall_m : kMostM;
  return tall * of.share + kGapM * (tall / kMostM) + s.height_m;
}

Stature tall_of(const std::vector<Tall>& all, proto::ChrHandle body) noexcept {
  const auto it = std::find_if(all.begin(), all.end(), [&](const Tall& t) { return t.body == body; });
  return it == all.end() ? Stature{} : it->is;
}

void Statures::look(std::uint64_t at) noexcept { newest_ = std::max(newest_, at); }

void Statures::seen(proto::ChrHandle body, Stature now, std::uint64_t at) noexcept {
  look(at);
  const auto it = std::find_if(all_.begin(), all_.end(), [&](const One& o) { return o.is.body == body; });
  if (it != all_.end()) {
    if (now.tall_m > 0.0f) it->is.is.tall_m = now.tall_m;
    it->is.is.share = now.share;
    it->at = at;
    return;
  }
  const One one{Tall{body, now}, at};
  if (all_.size() < kMost) {
    all_.push_back(one);
    return;
  }
  *std::min_element(all_.begin(), all_.end(), [](const One& a, const One& b) { return a.at < b.at; }) = one;
}

bool Statures::newest_has(proto::ChrHandle body) const noexcept {
  return std::any_of(all_.begin(), all_.end(), [&](const One& o) { return o.is.body == body && o.at == newest_; });
}

std::vector<Tall> Statures::list(std::uint64_t now) {
  std::erase_if(all_, [&](const One& o) { return now > o.at + kKeptMs; });
  std::vector<Tall> out;
  for (const One& o : all_) {
    if (o.is.is.tall_m > kMostM || o.is.is.share != 1.0f) out.push_back(o.is);
  }
  return out;
}

float lift_over_crown(const Style& s) noexcept { return kOverCrownM + s.height_m; }

Hung hung(const proto::Head& h, const Style& s, Stature of) noexcept {
  return h.joint_known ? Hung{h.joint, h.crown_m + lift_over_crown(s)} : Hung{h.pos, lift(s, of)};
}

std::vector<std::u32string> even_lines(std::u32string_view text, std::size_t chars, std::size_t lines) {
  std::vector<std::u32string> rows = barks::wrap_chars(text, chars, lines);
  if (rows.size() < 2 || !whole(rows, text)) return rows;
  // The narrowest that keeps the count: a last line of one word becomes two lines of a length.
  for (std::size_t w = (text.size() + rows.size() - 1) / rows.size(); w < chars; ++w) {
    std::vector<std::u32string> even = barks::wrap_chars(text, w, rows.size());
    if (whole(even, text)) return even;
  }
  return rows;
}

// ---- The writer ----

void Writer::begin(Sheet& sheet, const Display& d, std::uint64_t now) {
  sheet.at_us = now * 1000;
  sheet.span_us = static_cast<std::uint32_t>(surfaces::kSubmitEveryMs * 1000);
  sheet.generation = 0;
  sheet.atlas = 0;
  sheet.width = d.width;
  sheet.height = d.height;
  sheet.scale = d.content_scale;
  sheet.count = 0;
  sheet.vertices = 0;
  sheet.indices = 0;
}

bool Writer::add(Sheet& sheet, const Faces& f, const Item& item, const std::vector<std::u32string>& rows,
                 std::u32string_view name, float px, bool bold) {
  if (sheet.count >= kItemsMax || rows.empty() || !(px > 0.0f)) return false;
  const surfaces::Face& face = f.over_head(px, bold);
  const float name_px = px * kNameShare;
  const surfaces::Face& name_face = bold ? f.over_head(name_px, true) : f.name_line();
  float width = name.empty() ? 0.0f : measure(name_face, name_px, name, surfaces::kNameTracking);
  std::array<float, kPageLines> widths{};
  const std::size_t n = std::min(rows.size(), widths.size());
  for (std::size_t i = 0; i < n; ++i) {
    widths[i] = measure(face, px, rows[i]);
    width = std::max(width, widths[i]);
  }
  width = std::ceil(width);
  const float height = std::ceil((name.empty() ? 0.0f : lh(name_px)) + static_cast<float>(n) * lh(px));
  // The edge or the shadow, and a glyph's overhang, lie outside the text's own rectangle: painted with room, then moved
  // back. A soft edge reaches 0.16 of the text's height out, and an eighth more at the most (D491).
  const float room = std::ceil(px * 0.29f);
  painter_.reset(width + 2.0f * room, height + 2.0f * room, 0, 0.0f, 0.0f);
  const float drop = std::max(1.0f, std::round(px * 0.06f));
  const float halo = std::max(1.0f, std::round(px * 0.03f));
  // The whole block's edges come first, or one line's would darken the letters of the line above it. A face with no edges
  // (an older GraceUI, or no room in its atlas) has a drop shadow, and a fainter one the other way: the text is read
  // over a bright sky and over snow.
  const auto line = [&](bool ink, const surfaces::Face& with, float size, float w, std::u32string_view t, float y,
                        std::uint32_t colour, float tracking) {
    const float x = room + std::floor((width - w) / 2.0f);
    if (ink) {
      painter_.text(with, size, x, y, t, colour, tracking);
    } else if (const surfaces::Face edge = with.edge(); edge.usable()) {
      painter_.text(edge, size, x, y, t, kSoftEdge, tracking);
    } else {
      painter_.text(with, size, x + drop, y + drop, t, kShadow, tracking);
      painter_.text(with, size, x - halo, y - halo, t, faded(kShadow, 0.6f), tracking);
    }
  };
  for (const bool ink : {false, true}) {
    float y = room;
    if (!name.empty()) {
      line(ink, name_face, name_px, measure(name_face, name_px, name, surfaces::kNameTracking), name, y, kNameGold,
           surfaces::kNameTracking);
      y += lh(name_px);
    }
    for (std::size_t i = 0; i < n; ++i, y += lh(px)) line(ink, face, px, widths[i], rows[i], y, kTextInk, 0.0f);
  }

  const std::vector<GraceUiDrawVert>& v = painter_.vertices();
  const std::vector<std::uint16_t>& idx = painter_.indices();
  if (v.empty() || idx.empty() || sheet.vertices + v.size() > kVerticesMax || sheet.indices + idx.size() > kIndicesMax) {
    return false;
  }
  const GraceUiDrawList drawn = painter_.view();
  // Glyphs alone, of the one shared atlas (GraceUI bakes every face into it).
  for (const GraceUiDrawCommand& c : painter_.commands()) {
    if (sheet.atlas != 0 && c.texture != sheet.atlas) return false;
    if (c.texture != painter_.commands().front().texture) return false;
  }
  sheet.atlas = painter_.commands().front().texture;
  sheet.generation = drawn.atlas_generation;
  Item& out = sheet.items[sheet.count++];
  out = item;
  out.width = width;
  out.height = height;
  out.vertex_at = sheet.vertices;
  out.vertices = static_cast<std::uint32_t>(v.size());
  out.index_at = sheet.indices;
  out.indices = static_cast<std::uint32_t>(idx.size());
  for (std::size_t i = 0; i < v.size(); ++i) {
    GraceUiDrawVert& to = sheet.vertex[out.vertex_at + i];
    to = v[i];
    to.x -= room;
    to.y -= room;
  }
  for (const GraceUiDrawCommand& c : painter_.commands()) {
    for (std::uint32_t i = 0; i < c.index_count; ++i) {
      sheet.index[out.index_at + c.index_offset + i] =
          static_cast<std::uint16_t>(c.vertex_offset + idx[c.index_offset + i]);
    }
  }
  sheet.vertices += out.vertices;
  sheet.indices += out.indices;
  return true;
}

// ---- The present thread ----

std::uint64_t Follower::publish() noexcept {
  sheets_.next().seq = ++seq_;
  sheets_.hand_over();
  return seq_;
}

Drawn Follower::take_counts() noexcept {
  Drawn out;
  out.frames = frames_.exchange(0, std::memory_order_relaxed);
  out.moved = moved_.exchange(0, std::memory_order_relaxed);
  out.on_head = on_head_.exchange(0, std::memory_order_relaxed);
  out.spent_us = spent_us_.exchange(0, std::memory_order_relaxed);
  const std::uint64_t all = spent_all_us_.exchange(0, std::memory_order_relaxed);
  if (out.frames != 0) out.mean_us = static_cast<std::uint32_t>(all / out.frames);
  out.gap_us = gap_told_.load(std::memory_order_relaxed);
  return out;
}

Follower::Moment Follower::moment(std::uint64_t now_us) noexcept {
  const proto::RenderFeed* fresh = feed_ != nullptr ? feed_->newest() : nullptr;
  if (fresh == nullptr) return {};
  if (kept_count_ == 0 || kept_[newest_].seq != fresh->seq || kept_[newest_].qpc_us != fresh->qpc_us) {
    // Where nothing moves a reading comes now and then, and how far it is from its neighbours says nothing of a frame.
    const bool was_moving = std::exchange(
        moving_, kept_count_ > 0 && !(fresh->view == kept_[newest_].view && fresh->heads == kept_[newest_].heads));
    if (moving_ && (was_moving || gap_us_ == 0.0f) && fresh->qpc_us > kept_[newest_].qpc_us &&
        fresh->qpc_us - kept_[newest_].qpc_us <= kGapMaxUs) {
      const auto gap = static_cast<float>(fresh->qpc_us - kept_[newest_].qpc_us);
      gap_us_ = gap_us_ > 0.0f ? gap_us_ + (gap - gap_us_) * 0.1f : std::min(gap, kGapFirstUs);
      gap_told_.store(static_cast<std::uint32_t>(gap_us_), std::memory_order_relaxed);
    } else if (kept_count_ > 0 && fresh->qpc_us <= kept_[newest_].qpc_us) {
      kept_count_ = 0;  // a clock that went back: nothing before it counts
    }
    newest_ = (newest_ + 1) % kept_.size();
    kept_[newest_] = *fresh;
    kept_count_ = std::min(kept_count_ + 1, kept_.size());
  }
  const proto::RenderFeed* to = &kept_[newest_];
  const auto behind = static_cast<std::uint64_t>(gap_us_ * kBehindFrames);
  const std::uint64_t at = now_us > behind ? now_us - behind : 0;
  for (std::size_t back = 1; back < kept_count_ && at < to->qpc_us; ++back) {
    const proto::RenderFeed* from = &kept_[(newest_ + kept_.size() - back) % kept_.size()];
    if (!from->camera_ok || !to->camera_ok) break;
    // After a rest what moved did so in the last frame alone, not all along since the reading before.
    std::uint64_t since = from->qpc_us;
    if (to->qpc_us - since > 2 * behind && behind > 0) since = to->qpc_us - behind;
    if (at >= since) {
      return {from, to, static_cast<float>(at - since) / static_cast<float>(to->qpc_us - since)};
    }
    if (at >= from->qpc_us) return {from, from, 1.0f};
    to = from;
  }
  return {to, to, 1.0f};
}

bool Follower::frame(std::uint64_t now_us, GraceUiDrawList& list) noexcept {
  const Moment when = moment(now_us);
  const proto::RenderFeed* feed = when.to;
  const Sheet* s = sheets_.newest();
  if (s == nullptr) return false;
  out_.vertices = 0;
  out_.indices = 0;
  spots_ = {};
  const float dt_ms = last_us_ != 0 && now_us > last_us_
                          ? std::min(static_cast<float>(now_us - last_us_) / 1000.0f, 250.0f)
                          : 250.0f;
  last_us_ = now_us;
  const std::size_t count = std::min<std::size_t>(s->count, kItemsMax);
  // Each block's speaker, as last read: the place of the one before with the same id, moved to where their head is now.
  std::array<Place, kItemsMax> places{};
  const bool camera = feed != nullptr && feed->camera_ok && now_us <= feed->qpc_us + kFeedFreshUs;
  for (std::size_t i = 0; i < count; ++i) {
    const Item& it = s->items[i];
    for (const Place& p : places_) {
      if (p.id == it.id && p.id != 0) places[i] = p;
    }
    places[i].id = it.id;
    if (!camera) continue;
    if (const proto::Head* h = barks::head_of(*feed, it.body); h != nullptr && h->present) {
      Place& at = places[i];
      at.pos = h->pos;
      at.known = true;
      if (h->joint_known) {
        const float follow = at.joint_known ? 1.0f - std::exp(-dt_ms / kHeadTauMs) : 1.0f;
        for (std::size_t k = 0; k < 3; ++k) at.joint[k] += (h->joint[k] - h->pos[k] - at.joint[k]) * follow;
        at.joint_at = now_us;
        at.joint_known = true;
        at.crown = h->crown_m;
      } else if (at.joint_known && now_us > at.joint_at + kJointKeptUs) {
        at.joint_known = false;
        at.joint = {};
      }
    }
  }
  places_ = places;
  bool moved = false, on_head = false;
  if (camera && now_us <= s->at_us + kStaleUs && s->width > 0.0f && s->height > 0.0f) {
    const Display d{s->width, s->height, s->scale};
    const float edge_x = std::floor(kEdge * d.width);
    const float edge_y = std::floor(kEdge * d.height);
    const float ease = 1.0f - std::exp(-dt_ms / barks::kSmoothTauMs);
    for (std::size_t i = 0; i < count; ++i) {
      const Item& it = s->items[i];
      Place& at = places_[i];
      Spot& spot = spots_[i];
      spot.id = it.id;
      const float t = std::clamp(now_us > s->at_us && s->span_us > 0 ? static_cast<float>(now_us - s->at_us) /
                                                                           static_cast<float>(s->span_us)
                                                                     : 0.0f,
                                 0.0f, 1.0f);
      const float alpha = it.alpha + (it.alpha_next - it.alpha) * t;
      if (!at.known || !(alpha > 0.0f)) {
        at.placed = false;
        continue;
      }
      const auto seen = [&](const proto::RenderFeed& f) {
        const proto::Head* h = barks::head_of(f, it.body);
        const std::array<float, 3>& pos = h != nullptr && h->present ? h->pos : at.pos;
        const float up = at.joint_known ? at.crown + it.lift_joint_m : it.lift_m;
        return barks::project(f, {pos[0] + at.joint[0], pos[1] + at.joint[1] + up, pos[2] + at.joint[2]},
                              d.width / d.height);
      };
      barks::Projection pr = seen(*feed);
      if (when.from != when.to) {
        const barks::Projection was = seen(*when.from);
        if (was.behind || pr.behind || std::abs(pr.ndc_x - was.ndc_x) > kCutNdc ||
            std::abs(pr.ndc_y - was.ndc_y) > kCutNdc) {
          if (when.t < 0.5f) pr = was;
        } else {
          pr.ndc_x = was.ndc_x + (pr.ndc_x - was.ndc_x) * when.t;
          pr.ndc_y = was.ndc_y + (pr.ndc_y - was.ndc_y) * when.t;
          pr.dist_m = was.dist_m + (pr.dist_m - was.dist_m) * when.t;
        }
      }
      if (pr.behind) {
        at.placed = false;
        continue;
      }
      const std::array<float, 2> p = barks::to_pixels(d, pr.ndc_x, pr.ndc_y);
      const float size = barks::size_at(pr.dist_m);
      const float width = it.width * size;
      const float height = it.height * size;
      const float x0 = std::clamp(p[0] - width / 2.0f, edge_x, std::max(edge_x, d.width - edge_x - width));
      float y1 = std::clamp(p[1], edge_y + height, std::max(edge_y + height, d.height - edge_y));
      // Clear of the blocks before it, which are nearer: as far up as it takes where the two share kRampPx or more from
      // side to side, less where they share less, and there by a slide.
      float push = 0.0f;
      for (std::size_t j = 0; j < i; ++j) {
        const Spot& o = spots_[j];
        if (!o.shown || s->items[j].group == it.group) continue;
        const float shared = std::min(x0 + width, o.x1) - std::max(x0, o.x0);
        const float gap = kGapPx * d.content_scale;
        const float up = y1 - push + gap - o.y0;             // how far it must rise to stand clear over it
        const float under = o.y1 + gap - (y1 - push - height);  // ... and it is no longer under it
        if (shared <= 0.0f || up <= 0.0f || under <= 0.0f) continue;
        push += up * std::min(1.0f, shared / (kRampPx * d.content_scale));
      }
      at.push = at.placed ? at.push + (push - at.push) * ease : push;
      y1 = std::max(edge_y + height, y1 - at.push);
      const float top = y1 - height;
      on_head = on_head || at.joint_known;
      moved = moved || (at.placed && (std::abs(at.x - p[0]) > 0.05f || std::abs(at.y - y1) > 0.05f));
      at.placed = true;
      at.x = p[0];
      at.y = y1;
      spot.shown = true;
      spot.x0 = x0;
      spot.y0 = top;
      spot.x1 = x0 + width;
      spot.y1 = y1;
      const std::uint32_t base = out_.vertices;
      for (std::uint32_t k = 0; k < it.vertices; ++k) {
        GraceUiDrawVert v = s->vertex[it.vertex_at + k];
        v.x = x0 + v.x * size;
        v.y = top + v.y * size;
        v.colour = faded(v.colour, alpha);
        out_.vertex[out_.vertices++] = v;
      }
      for (std::uint32_t k = 0; k < it.indices; ++k) {
        out_.index[out_.indices++] = static_cast<std::uint16_t>(base + s->index[it.index_at + k]);
      }
    }
  }
  drawn_.store(s->seq, std::memory_order_release);  // T6 waits on it for a page's first frame
  if (out_.indices == 0) return false;
  frames_.fetch_add(1, std::memory_order_relaxed);
  if (moved) moved_.fetch_add(1, std::memory_order_relaxed);
  if (on_head) on_head_.fetch_add(1, std::memory_order_relaxed);
  command_ = GraceUiDrawCommand{};
  command_.clip_x1 = s->width;
  command_.clip_y1 = s->height;
  command_.texture = s->atlas;
  command_.vertex_count = out_.vertices;
  command_.index_count = out_.indices;
  list.atlas_generation = s->generation;
  list.vertex_count = out_.vertices;
  list.index_count = out_.indices;
  list.command_count = 1;
  list.vertices = out_.vertex.data();
  list.indices = out_.index.data();
  list.commands = &command_;
  return true;
}

std::uint32_t Follower::on_present(void* user, const GraceUiPresentFrame* frame, GraceUiDrawList* list) noexcept {
  if (user == nullptr || frame == nullptr || list == nullptr) return GRACEUI_PRESENT_KEEP;
  auto& self = *static_cast<Follower*>(user);
  const auto spent = static_cast<std::uint32_t>(std::clamp(frame->spent_us, 0.0f, 1e6f));  // the frame before's
  if (spent > self.spent_us_.load(std::memory_order_relaxed)) self.spent_us_.store(spent, std::memory_order_relaxed);
  if (self.drew_.load(std::memory_order_relaxed)) {
    self.spent_all_us_.fetch_add(spent, std::memory_order_relaxed);
    self.cost_.record(spent);
  }
  const auto now = static_cast<std::uint64_t>(std::max<std::int64_t>(frame->time_us, 0));
  const bool drew = self.frame(now, *list);
  self.drew_.store(drew, std::memory_order_relaxed);
  return drew ? GRACEUI_PRESENT_DRAW : GRACEUI_PRESENT_KEEP;
}

// ---- Where a page is ----

void PagePlace::update(const proto::PageView* page, const barks::Camera& camera, const Display& d, const Style& style,
                       bool works, std::uint64_t now, Stature of) noexcept {
  if (page == nullptr) {
    *this = PagePlace{};
    return;
  }
  const bool first = !up_;
  if (first) {
    up_ = true;
    came_ = now;
  }
  bool sees = false;
  bool unread = false;  // whether they are in sight can't be said yet
  if (works && page->body.raw != 0) {
    if (!camera.usable(now)) {
      unread = camera.coming(now);
    } else if (const proto::Head* h = barks::head_of(*camera.feed, page->body); h == nullptr) {
      unread = true;
    } else if (h->present) {
      const Hung at = hung(*h, style, of);
      const barks::Projection pr = barks::in_sight(*camera.feed, at.from, at.lift_m, d.width / d.height);
      sees = pr.on_screen && pr.dist_m <= (over_ ? kPageFarM : kPageNearM);
    }
  }
  if (!works) {
    waiting_ = over_ = false;
    from_ = 0.0f;
    at_ = 0;
    since_.reset();
    return;
  }
  if (first || waiting_) {
    waiting_ = unread && now < came_ + kHeadWaitMs;
    if (waiting_) return;
    over_ = sees;
    return;
  }
  if (sees == over_) {
    since_.reset();
    return;
  }
  if (!since_) since_ = now;
  if (now < *since_ + kSwitchMs) return;
  from_ = head(now);
  over_ = sees;
  at_ = now;
  since_.reset();
}

float PagePlace::head(std::uint64_t now) const noexcept {
  const float to = over_ ? 1.0f : 0.0f;
  if (at_ == 0 || now >= at_ + kCrossMs) return to;
  return from_ + (to - from_) * static_cast<float>(now - at_) / static_cast<float>(kCrossMs);
}

}  // namespace en::overlay::floating
