#include "en/overlay/beside.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iterator>
#include <nlohmann/json.hpp>
#include <numbers>

#include "en/overlay/barks.hpp"

namespace en::overlay::beside {

namespace {

constexpr std::size_t kTitleChars = 80, kLabelChars = 200;  // GraceUI's own limits for a list

// `s` whole, or its first characters and an ellipsis.
std::string within(std::string_view s, std::size_t chars) {
  std::size_t n = 0, cut = 0;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if ((static_cast<unsigned char>(s[i]) & 0xC0u) == 0x80u) continue;  // inside a character
    if (n == chars - 1) cut = i;
    ++n;
  }
  if (n <= chars) return std::string(s);
  while (cut > 0 && s[cut - 1] == ' ') --cut;
  return std::string(s.substr(0, cut)) + "\u2026";
}

// One of the camera's directions, of length 1; false where it is none.
bool unit(const std::array<float, 16>& m, std::size_t row, float (&out)[3]) noexcept {
  const float x = m[row], y = m[row + 1], z = m[row + 2];
  const float n = std::sqrt(x * x + y * y + z * z);
  if (!(n > 0.5f && n < 2.0f)) return false;
  out[0] = x / n;
  out[1] = y / n;
  out[2] = z / n;
  return true;
}

}  // namespace

bool shows(When when, const proto::PersonMenu& m, std::optional<bool> asked) noexcept {
  if (when == When::Never || m.covered || m.fight) return false;
  if (m.open) return true;  // the player asked for what they sell
  if (asked) return *asked;
  return when == When::Near && m.at_hand;
}

void Asked::look(const std::optional<proto::PersonMenu>& m, std::uint64_t now) noexcept {
  here_ = m.has_value();
  if (here_ && m->body != who_) {
    who_ = m->body;
    asked_.reset();
  } else if (now >= seen_ms_ + kGoneMs) {
    asked_.reset();
  }
  if (here_) seen_ms_ = now;
}

void Asked::press(bool shown) noexcept {
  if (here_) asked_ = !shown;
}

std::string list_of(const proto::PersonMenu& m) {
  nlohmann::json rows = nlohmann::json::array();
  for (std::size_t i = 0; i < m.entries.size(); ++i) {
    rows.push_back({{"id", "e" + std::to_string(i)}, {"label", within(m.entries[i], kLabelChars)}});
  }
  const nlohmann::json list = {{"title", within(m.name, kTitleChars)}, {"rows", std::move(rows)}, {"back", false}};
  return list.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::string to_buy(std::string_view goods, bool selling, bool here) {
  constexpr std::string_view kLook = "\"choose\":false";
  const std::string_view press = selling ? "\"press\":\"Sell in the shop\""
                                 : here  ? "\"press\":\"Buy\""
                                         : "\"press\":\"Buy in the shop\"";
  // A row that goes another way than the rest of its list (win/wares.cpp's `here`): of a shop's goods what isn't paid
  // with runes, of the player's own what one piece can go of.
  const std::string_view mark = selling ? "\"here\":true" : "\"here\":false";
  const std::string_view word = selling ? "\"press_word\":\"Sell one\"" : "\"press_word\":\"Buy in the shop\"";
  const std::size_t look = goods.find(kLook);
  if (look == std::string_view::npos) return std::string(goods);
  std::string out(goods.substr(0, look));
  out += press;
  for (std::size_t from = look + kLook.size();;) {
    const std::size_t at = here ? goods.find(mark, from) : std::string_view::npos;
    out += goods.substr(from, at - from);
    if (at == std::string_view::npos) break;
    out += word;
    from = at + mark.size();
  }
  return out.size() > GRACEUI_LIST_BYTES_MAX ? std::string(goods) : out;
}

namespace {

// The number after a row's letter.
std::optional<std::uint32_t> number_of(std::string_view row, char letter) noexcept {
  if (!row.starts_with(letter)) return std::nullopt;
  std::uint32_t n = 0;
  const char* const end = row.data() + row.size();
  const auto [to, no] = std::from_chars(row.data() + 1, end, n);
  return no == std::errc{} && to == end ? std::optional(n) : std::nullopt;
}

}  // namespace

std::optional<std::uint32_t> good_of(std::string_view row) noexcept { return number_of(row, 'g'); }
std::optional<std::size_t> entry_of(std::string_view row) noexcept { return number_of(row, 'e'); }

namespace {

// The point the screen turns to: the Tarnished's place, or the nearest way to it that a head turns.
std::array<float, 3> faced(const proto::Head& head, const std::array<float, 3>& self) noexcept {
  const float x = head.pos[0] - self[0], z = head.pos[2] - self[2], far_m = std::hypot(x, z);
  if (!head.way_known || !(far_m > 0.4f)) return self;  // so near no way can be told
  const float aside = std::remainder(std::atan2(x, z) - head.way, 2.0f * std::numbers::pi_v<float>);
  if (!(std::fabs(aside) > kHeadTurn)) return self;
  const float way = head.way + std::copysign(kHeadTurn, aside);
  return {head.pos[0] - far_m * std::sin(way), self[1], head.pos[2] - far_m * std::cos(way)};
}

}  // namespace

std::optional<GraceUiPlace> place_of(const proto::RenderFeed& feed, const Who& who) noexcept {
  if (who.panel == 0 || !feed.camera_ok || !feed.self_ok) return std::nullopt;
  const proto::Head* const head = barks::head_of(feed, who.body);
  if (head == nullptr || !head->present) return std::nullopt;
  GraceUiPlace p{};
  p.size = sizeof p;
  p.frame = feed.seq;
  if (!unit(feed.view, 0, p.camera_right) || !unit(feed.view, 4, p.camera_up) || !unit(feed.view, 8, p.camera_forward)) {
    return std::nullopt;
  }
  const std::array<float, 3> faces = who.follows ? feed.self : faced(*head, feed.self);
  for (std::size_t i = 0; i < 3; ++i) {
    p.camera[i] = feed.view[12 + i];
    p.beside[i] = head->pos[i];
    p.faces[i] = faces[i];
  }
  p.fov_y = feed.fov_rad;
  p.world_up[1] = 1.0f;
  p.beside_height = who.tall_m > 0.0f ? who.tall_m : kTallM;
  p.beside_radius = p.beside_height > kLargeM ? p.beside_height * kWideShare : 0.0f;
  p.object_size = who.scale;  // as large as they are, and smaller with them (D539); an older GraceUI passes it over
  return p;
}

std::uint32_t front_of(const proto::RenderFeed& feed, Front& out) noexcept {
  static_assert(proto::kFigureRods <= GRACEUI_FRONT_MAX);
  std::uint32_t n = 0;
  for (const proto::Rod& r : feed.figure) {
    GraceUiCapsule& c = out[n++];
    std::copy(r.a.begin(), r.a.end(), std::begin(c.a));
    std::copy(r.b.begin(), r.b.end(), std::begin(c.b));
    c.radius = r.radius;
  }
  return n;
}

void Stand::through(Put put, GraceUiConsumer me) noexcept {
  me_ = me;
  put_.store(put, std::memory_order_release);
}

bool Stand::put(const proto::RenderFeed& feed, const Who& w) noexcept {
  const Put to = put_.load(std::memory_order_acquire);
  if (to == nullptr) return false;
  std::optional<GraceUiPlace> p = place_of(feed, w);
  if (!p) return false;
  Front front{};  // GraceUI copies them before the call returns
  p->front_count = front_of(feed, front);
  p->front = p->front_count != 0 ? front.data() : nullptr;
  p->front_size = sizeof(GraceUiCapsule);
  const float far_m = std::hypot(p->beside[0] - p->camera[0], p->beside[1] - p->camera[1], p->beside[2] - p->camera[2]);
  if (far_m < 1000.0f) cm_.store(static_cast<std::uint32_t>(far_m * 100.0f), std::memory_order_relaxed);
  if (p->fov_y > 0.0f && p->fov_y < 4.0f) {
    tenths_deg_.store(static_cast<std::uint32_t>(p->fov_y * 1800.0f / std::numbers::pi_v<float> + 0.5f),
                      std::memory_order_relaxed);
  }
  const bool taken = to(me_, w.panel, &*p) == GRACEUI_OK;
  (taken ? placed_ : refused_).fetch_add(1, std::memory_order_relaxed);
  return taken;
}

bool Stand::first(const proto::RenderFeed& feed, const Who& w) noexcept { return put(feed, w); }

void Stand::frame(const proto::RenderFeed& feed) noexcept {
  if (const Who* const w = who_.newest(); w != nullptr) (void)put(feed, *w);
}

}  // namespace en::overlay::beside
