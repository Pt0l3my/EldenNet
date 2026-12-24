// The searches of the twenty-fifth read-only round (lodestar.hpp's CameraFound and HandleFound): the camera's
// matrix, and where the game lists some of the characters near.
#include "en/gal/lodestar_trial.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

namespace en::gal::lodestar {

namespace {

std::uint64_t word_at(std::span<const std::byte> bytes, std::size_t at) {
  std::uint64_t v = 0;
  std::memcpy(&v, bytes.data() + at, 8);
  return v;
}
float fraction_at(std::span<const std::byte> bytes, std::size_t at) {
  float v = 0;
  std::memcpy(&v, bytes.data() + at, 4);
  return v;
}
bool plausible(std::uint64_t at) { return at % 8 == 0 && at >= kLowestAddress && at <= kAddressEnd; }

std::uint64_t slot_value(const ByteSource* image, std::uint32_t rva) {
  if (image == nullptr || rva == 0) return 0;
  std::array<std::byte, 8> raw{};
  if (!image->read(rva, raw)) return 0;
  const std::uint64_t at = word_at(raw, 0);
  return plausible(at) ? at : 0;
}

// A copy of up to `bytes` at `address`: the whole, or as much as half, a quarter, ... down to `least`; 0 where
// nothing of that length reads. `spent`: the reader's share of the step ran out (try again at the next step).
std::uint32_t copy(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t address, std::span<std::byte> out,
                   std::uint32_t bytes, std::uint32_t least, bool& spent) {
  spent = false;
  if (!plausible(address)) return 0;
  for (std::uint32_t n = bytes; n >= least; n /= 2) {
    if (reader.copy_into(gt, proto::Group::Session, address, out.first(n), 8).has_value()) return n;
    if (reader.spent()) {
      spent = true;
      return 0;
    }
  }
  return 0;
}

struct V3 {
  float x = 0, y = 0, z = 0;
};
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(V3 a) { return std::sqrt(dot(a, a)); }
bool finite(V3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

// Sixteen fractions read as three axes and a position: by rows or by columns; and as the camera's own transform
// or as its inverse (from the world to the camera), whose axes lie across the block and whose position is worked
// out from the fourth row or column.
struct Frame {
  V3 right, up, forward, at;
};
Frame frame_at(std::span<const std::byte> bytes, std::size_t offset, bool columns, bool inverse) {
  std::array<float, 16> m{};
  for (std::size_t i = 0; i < 16; ++i) m[i] = fraction_at(bytes, offset + i * 4);
  const V3 r0{m[0], m[1], m[2]}, r1{m[4], m[5], m[6]}, r2{m[8], m[9], m[10]};
  const V3 c0{m[0], m[4], m[8]}, c1{m[1], m[5], m[9]}, c2{m[2], m[6], m[10]};
  if (!inverse) return columns ? Frame{c0, c1, c2, {m[3], m[7], m[11]}} : Frame{r0, r1, r2, {m[12], m[13], m[14]}};
  if (columns) {  // a point goes through the block's rows and then has the fourth column added
    const V3 t{m[3], m[7], m[11]};
    return {r0, r1, r2, {-dot(c0, t), -dot(c1, t), -dot(c2, t)}};
  }
  const V3 t{m[12], m[13], m[14]};  // a point goes through the block's columns and then has the fourth row added
  return {c0, c1, c2, {-dot(t, r0), -dot(t, r1), -dot(t, r2)}};
}
bool shaped(const Frame& f) {
  if (!finite(f.right) || !finite(f.up) || !finite(f.forward) || !finite(f.at)) return false;
  const auto unit = [](V3 a) { return std::fabs(length(a) - 1.0f) < 0.02f; };
  const auto square = [](V3 a, V3 b) { return std::fabs(dot(a, b)) < 0.02f; };
  return unit(f.right) && unit(f.up) && unit(f.forward) && square(f.right, f.up) && square(f.right, f.forward) &&
         square(f.up, f.forward);
}


// What is kept of one candidate for the camera's transform from look to look.
struct CameraKept {
  static constexpr std::uint32_t kSpans = CameraSeek::kSpans;
  static constexpr std::size_t kStill = CameraSeek::kStill;
  CameraTold told;
  bool has_prev = false;
  std::uint32_t prev_span = 0;
  float prev_heading = 0, prev_height = 0;
  V3 prev_at, prev_player;
  std::array<float, kSpans> turned{};
  std::array<float, kSpans> lowest{}, highest{};
  std::array<bool, kSpans> height_seen{};
  std::array<float, kStill> still{};
  std::array<bool, kStill> still_ok{};
  bool still_seen = false;
};
void size_told(CameraTold& t) {
  for (auto* by : {&t.looks_by, &t.turn_plus_by, &t.turn_minus_by, &t.round_plus_by, &t.round_minus_by, &t.rose_by,
                   &t.fell_by, &t.swung_by, &t.moved_by, &t.follows_by}) {
    by->assign(CameraSeek::kSpans, 0);
  }
}
// One look at a frame: what it is against the main player, and against the look before within the same span.
void judge(CameraKept& k, const Frame& f, V3 player, std::uint32_t span) {
  if (!shaped(f)) {
    k.has_prev = false;
    return;
  }
  ++k.told.shaped;
  const V3 to_player = (V3{player.x, player.y + 1.0f, player.z}) - f.at;
  const float distance = length(to_player);
  if (distance >= 2.0f && distance <= 20.0f) ++k.told.nearby;
  if (distance > 0.1f) {
    const float along = dot(f.forward, to_player) / distance;
    if (along > 0.7f) ++k.told.towards;
    if (along < -0.7f) ++k.told.away;
  }
  if (f.up.y > 0.7f) ++k.told.up_level;
  const float handed = dot(cross(f.right, f.up), f.forward);
  if (handed > 0.9f) ++k.told.cross_plus;
  if (handed < -0.9f) ++k.told.cross_minus;
  // Against the look before, within one span: the heading, the height, and the position against the player's.
  const float heading = std::atan2(f.forward.x, f.forward.z);
  const float height = f.forward.y;
  if (!k.height_seen[span]) {
    k.height_seen[span] = true;
    k.lowest[span] = k.highest[span] = height;
  } else {
    k.lowest[span] = std::min(k.lowest[span], height);
    k.highest[span] = std::max(k.highest[span], height);
  }
  k.told.swung_by[span] = k.highest[span] - k.lowest[span] >= 0.5f ? 1 : 0;
  if (k.has_prev && k.prev_span == span) {
    float turn = heading - k.prev_heading;
    const float pi = 3.14159265f;
    if (turn > pi) turn -= 2 * pi;
    if (turn < -pi) turn += 2 * pi;
    if (turn > 0.01f) ++k.told.turn_plus_by[span];
    if (turn < -0.01f) ++k.told.turn_minus_by[span];
    k.turned[span] += turn;
    k.told.round_plus_by[span] = k.turned[span] > 5.5f ? 1 : 0;
    k.told.round_minus_by[span] = k.turned[span] < -5.5f ? 1 : 0;
    if (height - k.prev_height > 0.005f) ++k.told.rose_by[span];
    if (height - k.prev_height < -0.005f) ++k.told.fell_by[span];
    const V3 walked = player - k.prev_player;
    const float steps = length(walked);
    if (steps > 0.3f) {
      ++k.told.moved_by[span];
      if (length((f.at - k.prev_at) - walked) < 0.5f + 0.3f * steps) ++k.told.follows_by[span];
    }
  }
  k.has_prev = true;
  k.prev_span = span;
  k.prev_heading = heading;
  k.prev_height = height;
  k.prev_at = f.at;
  k.prev_player = player;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// The camera.

struct CameraSeek::Impl {
  enum class Phase : std::uint8_t { Idle, SearchOwn, SearchInner, LookOwn, LookInner };

  using Kept = CameraKept;

  Options o;
  std::vector<std::byte> own, inner;   // the camera's object, and one it points to
  std::vector<Kept> kept;
  std::atomic<std::uint32_t> marks{0};
  Phase phase = Phase::Idle;
  bool look_wanted = false;
  bool has_player = false;
  V3 player;
  std::uint64_t search_due_us = 0;
  std::uint32_t own_bytes = 0;
  std::array<std::uint32_t, kMaxObjects> pointers{};   // their places in the camera's object
  std::size_t pointer_n = 0, pointer_now = 0;
  std::size_t look_now = 0;
  std::uint32_t objects_now = 0;
  mutable std::mutex mutex;            // what found() reads
  std::uint32_t searches = 0, objects = 0, looks = 0, without_player = 0;

  explicit Impl(Options options) : o(options) {
    own.resize(kSpan);
    inner.resize(kSpan);
    kept.reserve(kMaxCandidates);
  }

  [[nodiscard]] std::uint32_t span_now() const {
    return std::min(marks.load(std::memory_order_acquire), kSpans - 1);
  }

  Kept* find(bool is_own, std::uint32_t via, std::uint32_t offset, bool columns, bool inverse) {
    for (Kept& k : kept) {
      if (k.told.own == is_own && k.told.via == via && k.told.offset == offset && k.told.columns == columns &&
          k.told.inverse == inverse) {
        return &k;
      }
    }
    return nullptr;
  }

  // New candidates in one copied object: every place where sixteen fractions read as a frame near the player.
  void search_in(std::span<const std::byte> bytes, bool is_own, std::uint32_t via) {
    if (!has_player || bytes.size() < 64) return;
    for (std::size_t at = 0; at + 64 <= bytes.size(); at += 4) {
      for (int reading = 0; reading < 4; ++reading) {
        const bool columns = (reading & 1) != 0, inverse = (reading & 2) != 0;
        const Frame f = frame_at(bytes, at, columns, inverse);
        if (!shaped(f) || length(f.at - player) > 30.0f) continue;
        const std::lock_guard lock(mutex);
        const auto offset = static_cast<std::uint32_t>(at);
        if (kept.size() >= kMaxCandidates || find(is_own, is_own ? 0 : via, offset, columns, inverse) != nullptr) {
          continue;
        }
        Kept k;
        k.told.own = is_own;
        k.told.via = is_own ? 0 : via;
        k.told.offset = static_cast<std::uint32_t>(at);
        k.told.columns = columns;
        k.told.inverse = inverse;
        size_told(k.told);
        k.told.still_fractions.reserve(kStill);
        k.told.still_classes.reserve(kStill);
        kept.push_back(std::move(k));
      }
    }
  }

  // One look at a candidate in a fresh copy of its object.
  void look_at(Kept& k, std::span<const std::byte> bytes) {
    if (k.told.offset + 64 > bytes.size()) return;
    const std::uint32_t span = span_now();
    const Frame f = frame_at(bytes, k.told.offset, k.told.columns, k.told.inverse);
    const std::lock_guard lock(mutex);
    ++k.told.looks;
    ++k.told.looks_by[span];
    // The fractions just after the block that never change (a field of view may be one of them).
    for (std::size_t i = 0; i < kStill; ++i) {
      const std::size_t at = k.told.offset + 64 + i * 4;
      if (at + 4 > bytes.size()) {
        k.still_ok[i] = false;
        continue;
      }
      const float v = fraction_at(bytes, at);
      if (!k.still_seen) {
        k.still[i] = v;
        k.still_ok[i] = std::isfinite(v) && v > 0.2f && v < 2.5f;
      } else if (k.still_ok[i] && v != k.still[i]) {
        k.still_ok[i] = false;
      }
    }
    k.still_seen = true;
    k.told.still_fractions.clear();
    k.told.still_classes.clear();
    for (std::size_t i = 0; i < kStill; ++i) {
      if (!k.still_ok[i]) continue;
      k.told.still_fractions.push_back(static_cast<std::uint32_t>(k.told.offset + 64 + i * 4));
      k.told.still_classes.push_back(k.still[i] < 0.6f ? 1u : k.still[i] <= 1.2f ? 2u : 3u);
    }
    judge(k, f, player, span);
  }
};

CameraSeek::CameraSeek(Options options) : impl_(std::make_unique<Impl>(options)) {}
CameraSeek::~CameraSeek() = default;

void CameraSeek::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

void CameraSeek::position(const std::array<float, 3>& at, std::uint64_t now_us) {
  Impl& m = *impl_;
  m.player = {at[0], at[1], at[2]};
  m.has_player = true;
  m.look_wanted = true;
  if (m.search_due_us == 0) m.search_due_us = now_us;  // the first search, as soon as a position is there
}

bool CameraSeek::due() const noexcept {
  const Impl& m = *impl_;
  return m.phase != Impl::Phase::Idle || m.look_wanted;
}

void CameraSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  using Phase = Impl::Phase;
  for (int copies = 0; copies < 3; ++copies) {  // a few copies a step
    switch (m.phase) {
      case Phase::Idle: {
        if (!m.look_wanted) return;
        m.look_wanted = false;
        if (!m.has_player) {
          const std::lock_guard lock(m.mutex);
          ++m.without_player;
          return;
        }
        // A search when one is due (and while nothing is found yet), else a look at the candidates.
        const bool search = now_us >= m.search_due_us && m.search_due_us != 0;
        if (search) m.search_due_us = now_us + (m.kept.empty() ? kSearchEveryUs / 5 : kSearchEveryUs);
        m.phase = search ? Phase::SearchOwn : Phase::LookOwn;
        break;
      }
      case Phase::SearchOwn:
      case Phase::LookOwn: {
        bool spent = false;
        m.own_bytes = copy(gt, reader, slot_value(m.o.image, m.o.camera_slot), m.own, kSpan, 0x40, spent);
        if (spent) return;
        if (m.own_bytes == 0) {
          m.phase = Phase::Idle;
          return;
        }
        const std::span<const std::byte> own(m.own.data(), m.own_bytes);
        if (m.phase == Phase::SearchOwn) {
          m.search_in(own, true, 0);
          m.pointer_n = 0;
          for (std::uint32_t at = 0; at + 8 <= m.own_bytes && m.pointer_n < kMaxObjects; at += 8) {
            if (plausible(word_at(own, at))) m.pointers[m.pointer_n++] = at;
          }
          m.pointer_now = 0;
          m.objects_now = 1;
          m.phase = Phase::SearchInner;
        } else {
          for (Impl::Kept& k : m.kept) {
            if (k.told.own) m.look_at(k, own);
          }
          m.look_now = 0;
          m.phase = Phase::LookInner;
        }
        break;
      }
      case Phase::SearchInner: {
        if (m.pointer_now >= m.pointer_n) {
          {
            const std::lock_guard lock(m.mutex);
            ++m.searches;
            m.objects = m.objects_now;
          }
          m.phase = Phase::LookOwn;  // and a look at once, at what was found
          break;
        }
        const std::uint32_t via = m.pointers[m.pointer_now];
        bool spent = false;
        const std::span<const std::byte> own(m.own.data(), m.own_bytes);
        const std::uint32_t got = copy(gt, reader, word_at(own, via), m.inner, kSpan, 0x40, spent);
        if (spent) return;
        ++m.pointer_now;
        if (got != 0) {
          ++m.objects_now;
          m.search_in(std::span<const std::byte>(m.inner.data(), got), false, via);
        }
        break;
      }
      case Phase::LookInner: {
        // The candidates behind one pointer of the camera's object, in one copy; then the next pointer's.
        while (m.look_now < m.kept.size() && m.kept[m.look_now].told.own) ++m.look_now;
        if (m.look_now >= m.kept.size()) {
          {
            const std::lock_guard lock(m.mutex);
            ++m.looks;
          }
          m.phase = Phase::Idle;
          return;
        }
        const std::uint32_t via = m.kept[m.look_now].told.via;
        bool already = false;
        for (std::size_t i = 0; i < m.look_now; ++i) {
          already = already || (!m.kept[i].told.own && m.kept[i].told.via == via);
        }
        if (already) {
          ++m.look_now;
          break;
        }
        bool spent = false;
        const std::span<const std::byte> own(m.own.data(), m.own_bytes);
        const std::uint64_t at = via + 8 <= m.own_bytes ? word_at(own, via) : 0;
        const std::uint32_t got = copy(gt, reader, at, m.inner, kSpan, 0x40, spent);
        if (spent) return;
        if (got != 0) {
          const std::span<const std::byte> fresh(m.inner.data(), got);
          for (std::size_t i = m.look_now; i < m.kept.size(); ++i) {
            if (!m.kept[i].told.own && m.kept[i].told.via == via) m.look_at(m.kept[i], fresh);
          }
        }
        ++m.look_now;
        break;
      }
    }
  }
}

CameraFound CameraSeek::found() const {
  const Impl& m = *impl_;
  CameraFound out;
  const std::lock_guard lock(m.mutex);
  out.searches = m.searches;
  out.objects = m.objects;
  out.looks = m.looks;
  out.without_player = m.without_player;
  out.candidates.reserve(m.kept.size());
  for (const Impl::Kept& k : m.kept) out.candidates.push_back(k.told);
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// The camera as the reader read it.

struct CameraWatch::Impl {
  CameraKept kept;
  std::atomic<std::uint32_t> marks{0};
  mutable std::mutex mutex;
  bool has_fov = false;
  float fov = 0, aspect = 0;
  std::uint32_t fov_in_range = 0, fov_changes = 0, aspect_in_range = 0, aspect_changes = 0;
  std::vector<std::uint32_t> shaped_by, nearby_by, towards_by, fov_changes_by;
};

CameraWatch::CameraWatch() : impl_(std::make_unique<Impl>()) {
  size_told(impl_->kept.told);
  for (auto* by : {&impl_->shaped_by, &impl_->nearby_by, &impl_->towards_by, &impl_->fov_changes_by}) {
    by->assign(CameraSeek::kSpans, 0);
  }
}
CameraWatch::~CameraWatch() = default;

void CameraWatch::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

void CameraWatch::look(const std::array<float, 16>& matrix, float fov, float aspect,
                       const std::array<float, 3>& player) {
  Impl& m = *impl_;
  const std::uint32_t span = std::min(m.marks.load(std::memory_order_acquire), CameraSeek::kSpans - 1);
  const std::span<const std::byte> bytes = std::as_bytes(std::span<const float>(matrix));
  const Frame f = frame_at(bytes, 0, false, false);
  const std::lock_guard lock(m.mutex);
  ++m.kept.told.looks;
  ++m.kept.told.looks_by[span];
  if (std::isfinite(fov) && fov > 0.2f && fov < 2.5f) ++m.fov_in_range;
  if (std::isfinite(aspect) && aspect >= 1.0f && aspect <= 4.0f) ++m.aspect_in_range;
  if (m.has_fov && fov != m.fov) {
    ++m.fov_changes;
    ++m.fov_changes_by[span];
  }
  if (m.has_fov && aspect != m.aspect) ++m.aspect_changes;
  m.has_fov = true;
  m.fov = fov;
  m.aspect = aspect;
  const CameraTold& t = m.kept.told;
  const std::uint32_t shaped = t.shaped, nearby = t.nearby, towards = t.towards;
  judge(m.kept, f, V3{player[0], player[1], player[2]}, span);
  m.shaped_by[span] += t.shaped - shaped;
  m.nearby_by[span] += t.nearby - nearby;
  m.towards_by[span] += t.towards - towards;
}

CameraReadFound CameraWatch::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  CameraReadFound out;
  out.told = m.kept.told;
  out.fov_in_range = m.fov_in_range;
  out.fov_changes = m.fov_changes;
  out.aspect_in_range = m.aspect_in_range;
  out.aspect_changes = m.aspect_changes;
  out.shaped_by = m.shaped_by;
  out.nearby_by = m.nearby_by;
  out.towards_by = m.towards_by;
  out.fov_changes_by = m.fov_changes_by;
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// The set of players.

struct SetSeek::Impl {
  enum class Phase : std::uint8_t { Idle, Words, Set, Entries, Again };

  Options o;
  std::vector<std::byte> set, one;
  std::atomic<std::uint32_t> marks{0};
  Phase phase = Phase::Idle;
  std::uint64_t due_us = 0;
  std::uint64_t set_at = 0, main_at = 0, main_class = 0;
  std::array<std::uint64_t, kMaxEntries> entry{};
  std::array<std::uint32_t, kMaxEntries> entry_place{};
  std::size_t entry_n = 0, entry_now = 0;
  // This look's count so far.
  std::uint32_t found_now = 0, same_now = 0;
  bool self_now = false, others_now = false;
  struct Seen {
    std::uint64_t at = 0, first = 0;
    std::uint32_t type = 0, place = 0;
    bool self = false;
  };
  std::array<Seen, kMaxEntries> seen{};
  std::size_t seen_n = 0;
  mutable std::mutex mutex;
  SetFound told;

  explicit Impl(Options options) : o(options) {
    set.resize(kSetSpan);
    one.resize(kLookSpan);
    for (auto* by : {&told.looks_by, &told.entries_by, &told.most_by, &told.self_by, &told.others_by,
                     &told.same_class_by}) {
      by->assign(kSpans, 0);
    }
    told.kinds.reserve(kMaxKinds);
    told.places.reserve(kMaxPlaces);
  }

  [[nodiscard]] std::uint32_t span_now() const {
    return std::min(marks.load(std::memory_order_acquire), kSpans - 1);
  }

  void finish(bool there) {
    const std::uint32_t span = span_now();
    const std::lock_guard lock(mutex);
    ++told.looks;
    ++told.looks_by[span];
    if (!there) {
      ++told.absent;
      return;
    }
    told.entries_by[span] += static_cast<std::uint32_t>(seen_n);
    told.most_by[span] = std::max(told.most_by[span], static_cast<std::uint32_t>(seen_n));
    bool self = false, others = false;
    std::uint32_t same = 0;
    for (std::size_t i = 0; i < seen_n; ++i) {
      const Seen& e = seen[i];
      if (std::find(told.places.begin(), told.places.end(), e.place) == told.places.end() &&
          told.places.size() < kMaxPlaces) {
        told.places.push_back(e.place);
      }
      if (e.self) {
        self = true;
        continue;
      }
      others = true;
      same += main_class != 0 && e.first == main_class ? 1 : 0;
      KindTold* kind = nullptr;
      for (KindTold& k : told.kinds) {
        if (k.value == e.type) kind = &k;
      }
      if (kind == nullptr) {
        if (told.kinds.size() >= kMaxKinds) continue;
        KindTold k;
        k.value = e.type;
        k.sightings_by.assign(kSpans, 0);
        told.kinds.push_back(std::move(k));
        kind = &told.kinds.back();
      }
      ++kind->sightings;
      ++kind->sightings_by[span];
    }
    told.self_by[span] += self ? 1 : 0;
    told.others_by[span] += others ? 1 : 0;
    told.same_class_by[span] += same;
  }
};

SetSeek::SetSeek(Options options) : impl_(std::make_unique<Impl>(options)) {}
SetSeek::~SetSeek() = default;

void SetSeek::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

bool SetSeek::due(std::uint64_t now_us) const noexcept {
  const Impl& m = *impl_;
  return m.phase != Impl::Phase::Idle || now_us >= m.due_us;
}

void SetSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  using Phase = Impl::Phase;
  for (int copies = 0; copies < 3; ++copies) {
    switch (m.phase) {
      case Phase::Idle: {
        if (now_us < m.due_us) return;
        m.due_us = now_us + kEveryUs;
        m.phase = Phase::Words;
        break;
      }
      case Phase::Words: {
        // The manager's two words, and the main player's class by its object's first word.
        const std::uint64_t manager = slot_value(m.o.image, m.o.manager_slot);
        std::array<std::byte, 8> word{};
        bool spent = false;
        m.set_at = m.main_at = m.main_class = 0;
        if (copy(gt, reader, manager + (m.o.set_word & ~7u), word, 8, 8, spent) == 8) m.set_at = word_at(word, 0);
        if (spent) return;
        if (copy(gt, reader, manager + (m.o.main_player_word & ~7u), word, 8, 8, spent) == 8) {
          m.main_at = word_at(word, 0);
        }
        if (spent) return;
        if (copy(gt, reader, m.main_at, word, 8, 8, spent) == 8) m.main_class = word_at(word, 0);
        if (spent) return;
        if (manager == 0 || !plausible(m.set_at)) {
          m.finish(false);
          m.phase = Phase::Idle;
          return;
        }
        m.phase = Phase::Set;
        break;
      }
      case Phase::Set: {
        bool spent = false;
        const std::uint32_t got = copy(gt, reader, m.set_at, m.set, kSetSpan, 0x20, spent);
        if (spent) return;
        m.entry_n = 0;
        m.seen_n = 0;
        const std::span<const std::byte> bytes(m.set.data(), got);
        for (std::uint32_t at = 0; at + 8 <= got && m.entry_n < kMaxEntries; at += 8) {
          const std::uint64_t v = word_at(bytes, at);
          if (!plausible(v) || v == m.set_at) continue;
          if (std::find(m.entry.begin(), m.entry.begin() + m.entry_n, v) != m.entry.begin() + m.entry_n) continue;
          m.entry_place[m.entry_n] = at;
          m.entry[m.entry_n++] = v;
        }
        m.entry_now = 0;
        if (got == 0) {
          m.finish(false);
          m.phase = Phase::Idle;
          return;
        }
        m.phase = Phase::Entries;
        break;
      }
      case Phase::Entries: {
        if (m.entry_now >= m.entry_n) {
          m.phase = Phase::Again;
          break;
        }
        bool spent = false;
        const std::uint32_t got = copy(gt, reader, m.entry[m.entry_now], m.one, kLookSpan, kLookSpan, spent);
        if (spent) return;
        const std::size_t now = m.entry_now++;
        if (got != kLookSpan || m.o.handle_at + 8 > kLookSpan || m.o.type_at + 4 > kLookSpan) break;
        const std::span<const std::byte> bytes(m.one.data(), got);
        const std::uint64_t first = word_at(bytes, 0);
        const std::uint64_t handle = word_at(bytes, m.o.handle_at);
        const bool in_image = first >= m.o.image_base && first < m.o.image_base + m.o.image_size;
        if (!in_image || handle == 0 || handle == ~std::uint64_t{0}) break;
        Impl::Seen& e = m.seen[m.seen_n++];
        e.at = m.entry[now];
        e.first = first;
        std::uint32_t type = 0;
        std::memcpy(&type, bytes.data() + m.o.type_at, 4);
        e.type = type;
        e.place = m.entry_place[now];
        e.self = m.entry[now] == m.main_at;
        break;
      }
      case Phase::Again: {
        // The list was copied a step or more before its characters. One who is no longer in it has left between the
        // two, and what was read of them may be what they have become since: they are not told.
        bool spent = false;
        const std::uint32_t got = copy(gt, reader, m.set_at, m.set, kSetSpan, 0x20, spent);
        if (spent) return;
        const std::span<const std::byte> bytes(m.set.data(), got);
        const auto end = std::remove_if(m.seen.begin(), m.seen.begin() + m.seen_n, [&](const Impl::Seen& e) {
          return e.place + 8 > got || word_at(bytes, e.place) != e.at;
        });
        m.seen_n = static_cast<std::size_t>(end - m.seen.begin());
        m.finish(true);
        m.phase = Phase::Idle;
        return;
      }
    }
  }
}

SetFound SetSeek::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  return m.told;
}

// ---------------------------------------------------------------------------------------------------------------
// The manager's other lists.

struct ListsSeek::Impl {
  enum class Phase : std::uint8_t { Idle, Words, Set, Entries };

  Options o;
  std::vector<std::byte> words, set, one;
  std::atomic<std::uint32_t> marks{0};
  Phase phase = Phase::Idle;
  std::uint64_t due_us = 0;
  std::uint64_t main_at = 0, main_class = 0;
  std::size_t word_now = 0;  // the word of the manager's being looked at
  std::uint64_t set_at = 0;
  std::array<std::uint64_t, kMaxEntries> entry{};
  std::array<std::uint32_t, kMaxEntries> entry_place{};
  std::size_t entry_n = 0, entry_now = 0;
  struct Seen {
    std::uint64_t first = 0;
    std::uint32_t type = 0, place = 0;
    bool self = false;
  };
  std::array<Seen, kMaxEntries> seen{};
  std::size_t seen_n = 0;
  bool direct_now = false;
  std::uint32_t direct_type = 0;
  mutable std::mutex mutex;
  std::uint32_t passes = 0, absent = 0;
  std::vector<std::uint32_t> passes_by;
  std::array<ListTold, kWords> lists;          // by the word's number
  std::array<ValueTold, kMaxValues> values;

  explicit Impl(Options options) : o(options) {
    words.resize(kWords * 8);
    set.resize(kSetSpan);
    one.resize(kLookSpan);
    passes_by.assign(kSpans, 0);
    for (std::size_t i = 0; i < kWords; ++i) {
      ListTold& t = lists[i];
      t.word = (o.first_word & ~7u) + static_cast<std::uint32_t>(i) * 8;
      for (auto* by : {&t.looks_by, &t.direct_by, &t.entries_by, &t.most_by, &t.self_by, &t.others_by,
                       &t.same_class_by}) {
        by->assign(kSpans, 0);
      }
      t.kinds.reserve(kMaxKinds);
      t.places.reserve(kMaxPlaces);
    }
    for (std::size_t i = 0; i < kMaxValues; ++i) {
      values[i].word = o.value_words[i];
      values[i].addresses_by.assign(kSpans, 0);
      values[i].values.reserve(kValuesTold);
    }
  }

  [[nodiscard]] std::uint32_t span_now() const {
    return std::min(marks.load(std::memory_order_acquire), kSpans - 1);
  }
  [[nodiscard]] bool in_image(std::uint64_t at) const { return at >= o.image_base && at < o.image_base + o.image_size; }

  static void count_kind(std::vector<KindTold>& kinds, std::size_t most, std::uint32_t value, std::uint32_t span) {
    KindTold* kind = nullptr;
    for (KindTold& k : kinds) {
      if (k.value == value) kind = &k;
    }
    if (kind == nullptr) {
      if (kinds.size() >= most) return;
      KindTold k;
      k.value = value;
      k.sightings_by.assign(kSpans, 0);
      kinds.push_back(std::move(k));
      kind = &kinds.back();
    }
    ++kind->sightings;
    ++kind->sightings_by[span];
  }

  // The words' copy: the values told, by span.
  void tell_values(std::span<const std::byte> bytes) {
    const std::uint32_t span = span_now();
    const std::uint32_t first = o.first_word & ~7u;
    const std::lock_guard lock(mutex);
    for (ValueTold& v : values) {
      if (v.word < first || v.word + 8 > first + bytes.size() || v.word % 8 != 0) continue;
      ++v.looks;
      const std::uint64_t whole = word_at(bytes, v.word - first);
      if (plausible(whole)) {
        ++v.addresses_by[span];
        continue;
      }
      const auto value = static_cast<std::uint32_t>(whole);
      const std::size_t before = v.values.size();
      bool known = false;
      for (const KindTold& k : v.values) known = known || k.value == value;
      if (!known && before >= kValuesTold) {
        ++v.more;
        continue;
      }
      count_kind(v.values, kValuesTold, value, span);
    }
  }

  // One word's look, at its end.
  void finish_word() {
    const std::uint32_t span = span_now();
    const std::lock_guard lock(mutex);
    ListTold& t = lists[word_now];
    ++t.looks;
    ++t.looks_by[span];
    if (direct_now) {
      ++t.direct_by[span];
      count_kind(t.kinds, kMaxKinds, direct_type, span);
    }
    t.entries_by[span] += static_cast<std::uint32_t>(seen_n);
    t.most_by[span] = std::max(t.most_by[span], static_cast<std::uint32_t>(seen_n));
    bool self = false, others = false;
    std::uint32_t same = 0;
    for (std::size_t i = 0; i < seen_n; ++i) {
      const Seen& e = seen[i];
      if (std::find(t.places.begin(), t.places.end(), e.place) == t.places.end() && t.places.size() < kMaxPlaces) {
        t.places.push_back(e.place);
      }
      if (e.self) {
        self = true;
        continue;
      }
      others = true;
      same += main_class != 0 && e.first == main_class ? 1 : 0;
      count_kind(t.kinds, kMaxKinds, e.type, span);
    }
    t.self_by[span] += self ? 1 : 0;
    t.others_by[span] += others ? 1 : 0;
    t.same_class_by[span] += same;
  }

  // Whether `bytes` (kLookSpan of them) are shaped as a character: its type then.
  [[nodiscard]] bool character(std::span<const std::byte> bytes, std::uint64_t& first, std::uint32_t& type) const {
    if (bytes.size() < kLookSpan || o.handle_at + 8 > kLookSpan || o.type_at + 4 > kLookSpan) return false;
    first = word_at(bytes, 0);
    const std::uint64_t handle = word_at(bytes, o.handle_at);
    if (!in_image(first) || handle == 0 || handle == ~std::uint64_t{0}) return false;
    std::memcpy(&type, bytes.data() + o.type_at, 4);
    return true;
  }

  // The next word of the manager's that holds an address outside the image, from `word_now` on; kWords: none.
  void next_word() {
    const std::span<const std::byte> bytes(words);
    for (; word_now < kWords; ++word_now) {
      const std::uint64_t v = word_at(bytes, word_now * 8);
      if (plausible(v) && !in_image(v)) {
        set_at = v;
        return;
      }
    }
  }
};

ListsSeek::ListsSeek(Options options) : impl_(std::make_unique<Impl>(options)) {}
ListsSeek::~ListsSeek() = default;

void ListsSeek::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

bool ListsSeek::due(std::uint64_t now_us) const noexcept {
  const Impl& m = *impl_;
  return m.phase != Impl::Phase::Idle || now_us >= m.due_us;
}

void ListsSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  using Phase = Impl::Phase;
  for (int copies = 0; copies < 24; ++copies) {
    switch (m.phase) {
      case Phase::Idle: {
        if (now_us < m.due_us) return;
        m.due_us = now_us + kEveryUs;
        m.phase = Phase::Words;
        break;
      }
      case Phase::Words: {
        const std::uint64_t manager = slot_value(m.o.image, m.o.manager_slot);
        std::array<std::byte, 8> word{};
        bool spent = false;
        m.main_at = m.main_class = 0;
        if (copy(gt, reader, manager + (m.o.main_player_word & ~7u), word, 8, 8, spent) == 8) {
          m.main_at = word_at(word, 0);
        }
        if (spent) return;
        if (copy(gt, reader, m.main_at, word, 8, 8, spent) == 8) m.main_class = word_at(word, 0);
        if (spent) return;
        const std::uint32_t all = static_cast<std::uint32_t>(m.words.size());
        const std::uint32_t got = manager == 0 ? 0 : copy(gt, reader, manager + (m.o.first_word & ~7u), m.words, all, all, spent);
        if (spent) return;
        {
          const std::uint32_t span = m.span_now();
          const std::lock_guard lock(m.mutex);
          ++m.passes;
          ++m.passes_by[span];
          m.absent += got == all ? 0 : 1;
        }
        if (got != all) {
          m.phase = Phase::Idle;
          return;
        }
        m.tell_values(m.words);
        m.word_now = 0;
        m.next_word();
        m.phase = m.word_now < kWords ? Phase::Set : Phase::Idle;
        if (m.phase == Phase::Idle) return;
        break;
      }
      case Phase::Set: {
        bool spent = false;
        const std::uint32_t got = copy(gt, reader, m.set_at, m.set, kSetSpan, 0x20, spent);
        if (spent) return;
        m.entry_n = 0;
        m.seen_n = 0;
        m.entry_now = 0;
        m.direct_now = false;
        const std::span<const std::byte> bytes(m.set.data(), got);
        if (got >= kLookSpan) {
          std::uint64_t first = 0;
          m.direct_now = m.character(bytes.first(kLookSpan), first, m.direct_type);
        }
        // A character's own object is not looked through as a list: the addresses in it are its parts'.
        for (std::uint32_t at = 0; !m.direct_now && at + 8 <= got && m.entry_n < kMaxEntries; at += 8) {
          const std::uint64_t v = word_at(bytes, at);
          if (!plausible(v) || v == m.set_at || m.in_image(v)) continue;
          if (std::find(m.entry.begin(), m.entry.begin() + m.entry_n, v) != m.entry.begin() + m.entry_n) continue;
          m.entry_place[m.entry_n] = at;
          m.entry[m.entry_n++] = v;
        }
        if (got == 0) {
          // Nothing reads behind the word: not counted as a look at a list.
          ++m.word_now;
          m.next_word();
          m.phase = m.word_now < kWords ? Phase::Set : Phase::Idle;
          if (m.phase == Phase::Idle) return;
          break;
        }
        m.phase = Phase::Entries;
        break;
      }
      case Phase::Entries: {
        if (m.entry_now >= m.entry_n) {
          m.finish_word();
          ++m.word_now;
          m.next_word();
          m.phase = m.word_now < kWords ? Phase::Set : Phase::Idle;
          if (m.phase == Phase::Idle) return;
          break;
        }
        bool spent = false;
        const std::uint32_t got = copy(gt, reader, m.entry[m.entry_now], m.one, kLookSpan, kLookSpan, spent);
        if (spent) return;
        const std::size_t now = m.entry_now++;
        std::uint64_t first = 0;
        std::uint32_t type = 0;
        if (got != kLookSpan || !m.character(std::span<const std::byte>(m.one.data(), got), first, type)) break;
        Impl::Seen& e = m.seen[m.seen_n++];
        e.first = first;
        e.type = type;
        e.place = m.entry_place[now];
        e.self = m.entry[now] == m.main_at;
        break;
      }
    }
  }
}

ListsFound ListsSeek::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  ListsFound out;
  out.passes = m.passes;
  out.absent = m.absent;
  out.passes_by = m.passes_by;
  for (const ListTold& t : m.lists) {
    if (t.looks != 0) out.lists.push_back(t);
  }
  for (const ValueTold& v : m.values) {
    if (v.word != 0) out.values.push_back(v);
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// The talk.

std::uint32_t TalkSeek::text_run(std::span<const std::byte> bytes, std::size_t at, bool& to_end) noexcept {
  to_end = false;
  std::uint32_t units = 0, letters = 0;
  for (std::size_t i = at; ; i += 2, ++units) {
    if (i + 2 > bytes.size()) {
      to_end = true;
      break;
    }
    std::uint16_t u = 0;
    std::memcpy(&u, bytes.data() + i, 2);
    if (u == 0) break;
    const bool letter = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || (u >= 0xC0 && u <= 0x24F);
    const bool other = (u >= 0x20 && u <= 0x7E) || (u >= 0xA0 && u <= 0xBF) || (u >= 0x2010 && u <= 0x2027) ||
                       (u >= 0x2030 && u <= 0x203A) || (u == 0x0A && units != 0);
    if (!letter && !other) return 0;
    letters += letter ? 1 : 0;
  }
  return units >= 4 && letters >= 2 ? units : 0;
}

struct TalkSeek::Impl {
  enum class Phase : std::uint8_t { Idle, Own, Objects, Deep, Long };

  Options o;
  std::vector<std::byte> head, own, object, deep, longer;
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t due_us = 0, rest_until_us = 0;
  // The near characters' ids, as the reader handed them last.
  std::array<Near, kMaxNear> nears{};
  std::size_t near_n = 0;
  std::uint64_t near_at_us = 0;
  bool near_known = false;
  // The search.
  Phase phase = Phase::Idle;
  std::uint64_t menus_at = 0;
  struct Ref {
    std::uint64_t at = 0;
    std::uint32_t via = 0, inner = 0;
  };
  std::vector<Ref> objects, deeps;  // kMaxObjects, kMaxDeep reserved
  // The runs of this search that their copy's end cut: where each began, and the place it is noted under.
  struct Cut {
    std::uint64_t at = 0;
    std::uint32_t depth = 0, via = 0, inner = 0, offset = 0;
  };
  std::vector<Cut> cuts;  // kMaxLong reserved
  std::size_t cut_now = 0;
  bool marked_search = false;  // this search began without the bit, in a span the round names
  // The span this search began in: a search that ends in the same step as a mark is the span's it began in, by
  // both counts (searches_by and searches_marked_by), not the next one's by one of them.
  std::uint32_t search_span = 0;
  std::size_t object_now = 0, deep_now = 0;
  std::uint32_t objects_read = 0, deeps_read = 0;  // of them, those something was read of
  std::uint32_t pass = 0;  // the search's number, from 1
  std::uint32_t passed_over = 0;  // text of this length is not noted
  struct Place {
    TextTold told;
    std::uint32_t last_length = 0, last_pass = 0;
  };
  mutable std::mutex mutex;
  std::vector<Place> places;  // kMaxTexts reserved
  std::uint32_t places_lost = 0;
  TalkFound told;

  explicit Impl(Options options) : o(options) {
    head.resize(kHead);
    own.resize(kOwnSpan);
    object.resize(kObjectSpan);
    deep.resize(kDeepSpan);
    longer.resize(kLongSpan);
    cuts.reserve(kMaxLong);
    objects.reserve(kMaxObjects);
    deeps.reserve(kMaxDeep);
    places.reserve(kMaxTexts);
    for (auto* by : {&told.looks_by, &told.line_by, &told.number_by, &told.near_known_by, &told.as_handle_by,
                     &told.as_handle_half_by, &told.as_entity_by, &told.as_param_by, &told.searches_by,
                     &told.searches_held_by, &told.searches_marked_by}) {
      by->assign(kSpans, 0);
    }
    told.numbers.reserve(kMaxNumbers);
  }

  [[nodiscard]] std::uint32_t span_now() const {
    return std::min(marks.load(std::memory_order_acquire), kSpans - 1);
  }
  [[nodiscard]] bool in_image(std::uint64_t at) const { return at >= o.image_base && at < o.image_base + o.image_size; }

  // The menus' first bytes: 0 nothing read, 1 read without the line's bit, 2 with it. `count`: a look of the
  // quarter second, counted; else the search's own check.
  int look(const proto::GameThread& gt, GuardedReader& reader, bool count, std::uint64_t now_us, bool& spent) {
    menus_at = slot_value(o.image, o.menus_slot);
    const std::uint32_t got = copy(gt, reader, menus_at, head, kHead, kHead, spent);
    if (spent || got != kHead || o.kinds_at + 4 > kHead || o.number_at + 8 > kHead) return 0;
    const std::span<const std::byte> bytes(head);
    std::uint32_t kinds = 0;
    std::memcpy(&kinds, bytes.data() + o.kinds_at, 4);
    const bool line = o.line_bit != 0 && (kinds & o.line_bit) != 0;
    if (!count) return line ? 2 : 1;
    const std::uint64_t whole = word_at(bytes, o.number_at & ~7u);
    const auto number = static_cast<std::uint32_t>(whole);
    const std::uint32_t span = span_now();
    const std::lock_guard lock(mutex);
    ++told.looks;
    ++told.looks_by[span];
    told.line_by[span] += line ? 1 : 0;
    if (number == 0) return line ? 2 : 1;
    ++told.number_by[span];
    KindTold* kind = nullptr;
    for (KindTold& k : told.numbers) {
      if (k.value == number) kind = &k;
    }
    if (kind == nullptr && told.numbers.size() < kMaxNumbers) {
      KindTold k;
      k.value = number;
      k.sightings_by.assign(kSpans, 0);
      told.numbers.push_back(std::move(k));
      kind = &told.numbers.back();
    }
    if (kind != nullptr) {
      ++kind->sightings;
      ++kind->sightings_by[span];
    } else {
      ++told.numbers_more;
    }
    if (!near_known || now_us - near_at_us > kNearFreshUs) return line ? 2 : 1;
    ++told.near_known_by[span];
    bool handle = false, half = false, entity = false, param = false;
    for (std::size_t i = 0; i < near_n; ++i) {
      const Near& n = nears[i];
      handle = handle || (n.handle != 0 && n.handle == whole);
      half = half || (n.handle != 0 && (static_cast<std::uint32_t>(n.handle) == number ||
                                        static_cast<std::uint32_t>(n.handle >> 32) == number));
      entity = entity || (n.entity != 0 && n.entity == number);
      param = param || (n.param != 0 && n.param == number);
    }
    told.as_handle_by[span] += handle ? 1 : 0;
    told.as_handle_half_by[span] += half ? 1 : 0;
    told.as_entity_by[span] += entity ? 1 : 0;
    told.as_param_by[span] += param ? 1 : 0;
    return line ? 2 : 1;
  }

  // Text in what was just read (from `base` on), by its shape: each run's place and length noted, and nothing of
  // it kept. A run the copy's end cut is put down for one longer read at its place.
  void texts_in(std::span<const std::byte> bytes, std::uint64_t base, std::uint32_t depth, std::uint32_t via,
                std::uint32_t inner) {
    std::size_t runs = 0;
    for (std::size_t at = 0; at + 8 <= bytes.size() && runs < kRunsAnObject;) {
      bool to_end = false;
      const std::uint32_t units = text_run(bytes, at, to_end);
      if (units == 0) {
        at += 2;
        continue;
      }
      note(depth, via, inner, static_cast<std::uint32_t>(at), units, to_end);
      if (to_end && o.long_reads) {
        if (cuts.size() < kMaxLong) {
          cuts.push_back(Cut{base + at, depth, via, inner, static_cast<std::uint32_t>(at)});
        } else {
          const std::lock_guard lock(mutex);
          ++told.long_more;
        }
      }
      ++runs;
      at += std::size_t{units} * 2 + 2;
    }
  }

  // The longer read at a cut run's place, judged: the run's length where it ends within the read (0: the read's
  // end cut it as well). The place is the one the cut run was noted under; no sighting is counted again.
  void note_long(const Cut& c, std::uint32_t units) {
    const std::uint32_t span = span_now();
    const std::lock_guard lock(mutex);
    ++told.long_reads;
    told.long_cut += units == 0 ? 1 : 0;
    for (Place& p : places) {
      TextTold& t = p.told;
      if (t.depth != c.depth || t.via != c.via || t.inner != c.inner || t.offset != c.offset) continue;
      ++t.long_reads;
      t.long_cut += units == 0 ? 1 : 0;
      if (units == 0 || units == passed_over) return;
      length_of(p, units, span);
      return;
    }
  }

  void length_of(Place& place, std::uint32_t units, std::uint32_t span) {
    TextTold& t = place.told;
    t.length_by[span] = units;
    if (place.last_pass != 0 && place.last_length != units) ++t.length_changes;
    place.last_length = units;
    place.last_pass = pass;
    if (std::find(t.lengths.begin(), t.lengths.end(), units) == t.lengths.end() && t.lengths.size() < kMaxLengths) {
      t.lengths.push_back(units);
    }
  }

  void note(std::uint32_t depth, std::uint32_t via, std::uint32_t inner, std::uint32_t offset, std::uint32_t units,
            bool to_end) {
    if (units == passed_over) return;
    const std::uint32_t span = span_now();
    const std::lock_guard lock(mutex);
    Place* place = nullptr;
    for (Place& p : places) {
      if (p.told.depth == depth && p.told.via == via && p.told.inner == inner && p.told.offset == offset) place = &p;
    }
    if (place == nullptr) {
      if (places.size() >= kMaxTexts) {
        ++places_lost;
        return;
      }
      Place p;
      p.told.depth = depth;
      p.told.via = via;
      p.told.inner = inner;
      p.told.offset = offset;
      p.told.sightings_by.assign(kSpans, 0);
      p.told.length_by.assign(kSpans, 0);
      p.told.lengths.reserve(kMaxLengths);
      places.push_back(std::move(p));
      place = &places.back();
    }
    TextTold& t = place->told;
    ++t.sightings;
    ++t.sightings_by[span];
    if (to_end) {
      // A run the copy's end cut: its length is only the least it can be, and it moves with the copy's readable
      // end. It is a sighting and no more: no length of it is told, and it takes no part in the changes.
      ++t.to_end;
      return;
    }
    length_of(*place, units, span);
  }

  // The addresses in what was just read that lead on: outside the image, not the menus' object, each once.
  void refs_in(std::span<const std::byte> bytes, std::vector<Ref>& into, std::size_t most, std::uint32_t via,
               bool own_object) {
    for (std::uint32_t at = 0; at + 8 <= bytes.size() && into.size() < most; at += 8) {
      const std::uint64_t v = word_at(bytes, at);
      if (!plausible(v) || v == menus_at || in_image(v)) continue;
      const auto same = [&](const Ref& r) { return r.at == v; };
      if (std::any_of(objects.begin(), objects.end(), same) || std::any_of(deeps.begin(), deeps.end(), same)) continue;
      into.push_back(own_object ? Ref{v, at, 0} : Ref{v, via, at});
    }
  }

  void held() {
    const std::uint32_t span = span_now();
    const std::lock_guard lock(mutex);
    ++told.searches_held;
    ++told.searches_held_by[span];
  }

  void end_search(bool cut) {
    const std::lock_guard lock(mutex);
    if (cut) {
      ++told.searches_cut;
    } else {
      ++told.searches;
      if (search_span < told.searches_by.size()) ++told.searches_by[search_span];
      told.objects = objects_read;
      told.deep_objects = deeps_read;
    }
    phase = Phase::Idle;
  }

  // Whether the search runs in the span now whatever the bit says (the round's word).
  [[nodiscard]] bool span_searched() const { return ((o.search_spans >> span_now()) & 1u) != 0; }
};

TalkSeek::TalkSeek(Options options) : impl_(std::make_unique<Impl>(options)) {}
TalkSeek::~TalkSeek() = default;

void TalkSeek::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

void TalkSeek::pass_over(std::uint32_t units) noexcept { impl_->passed_over = units; }

void TalkSeek::nearby(std::span<const Near> now_near, std::uint64_t now_us) {
  Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  m.near_n = std::min(now_near.size(), m.nears.size());
  std::copy_n(now_near.begin(), m.near_n, m.nears.begin());
  m.near_at_us = now_us;
  m.near_known = true;
}

bool TalkSeek::due(std::uint64_t now_us) const noexcept {
  const Impl& m = *impl_;
  return m.phase != Impl::Phase::Idle || now_us >= m.due_us;
}

void TalkSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  using Phase = Impl::Phase;
  bool spent = false;
  // The look of the quarter second; in a search, the first bytes again at every step: the search goes on only
  // while the line's bit stands.
  const bool count = now_us >= m.due_us;
  if (count) m.due_us = now_us + kEveryUs;
  const int line = m.look(gt, reader, count, now_us, spent);
  if (spent) return;
  // The search runs while the bit stands, or, by the round's word, through a span it names (a search goes on
  // while what began it lasts: one begun by the bit ends with the bit).
  const bool by_span = m.span_searched();
  const bool wanted = line == 2 || by_span;
  if (m.passed_over == 0) {
    // Fail closed: no search before the reader has counted the name's units, and none goes on without the count.
    // The look at a standing line that is held back so is counted.
    if (m.phase != Phase::Idle) m.end_search(true);
    if (wanted && count) m.held();
    return;
  }
  if (m.phase == Phase::Idle) {
    if (!wanted || now_us < m.rest_until_us) return;
    m.objects.clear();
    m.deeps.clear();
    m.cuts.clear();
    m.object_now = m.deep_now = m.cut_now = 0;
    m.objects_read = m.deeps_read = 0;
    ++m.pass;
    m.marked_search = line != 2;
    m.search_span = m.span_now();
    if (m.marked_search) {
      const std::lock_guard lock(m.mutex);
      ++m.told.searches_marked_by[m.search_span];
    }
    m.phase = Phase::Own;
  } else if (m.marked_search ? !by_span : line != 2) {
    m.rest_until_us = now_us + kSearchRestUs;
    m.end_search(true);
    return;
  }
  for (std::uint32_t copies = 0; copies < kStepCopies; ++copies) {
    switch (m.phase) {
      case Phase::Idle:
        return;
      case Phase::Own: {
        const std::uint32_t got = copy(gt, reader, m.menus_at, m.own, kOwnSpan, kHead, spent);
        if (spent) return;
        if (got == 0) {
          m.rest_until_us = now_us + kSearchRestUs;
          m.end_search(true);
          return;
        }
        const std::span<const std::byte> bytes(m.own.data(), got);
        m.texts_in(bytes, m.menus_at, 0, 0, 0);
        m.refs_in(bytes, m.objects, kMaxObjects, 0, true);
        m.phase = Phase::Objects;
        break;
      }
      case Phase::Objects: {
        if (m.object_now >= m.objects.size()) {
          m.phase = Phase::Deep;
          break;
        }
        const Impl::Ref r = m.objects[m.object_now];
        const std::uint32_t got = copy(gt, reader, r.at, m.object, kObjectSpan, 0x20, spent);
        if (spent) return;
        ++m.object_now;
        if (got == 0) break;
        ++m.objects_read;
        const std::span<const std::byte> bytes(m.object.data(), got);
        m.texts_in(bytes, r.at, 1, r.via, 0);
        m.refs_in(bytes, m.deeps, kMaxDeep, r.via, false);
        break;
      }
      case Phase::Deep: {
        if (m.deep_now >= m.deeps.size()) {
          m.phase = Phase::Long;
          break;
        }
        const Impl::Ref r = m.deeps[m.deep_now];
        const std::uint32_t got = copy(gt, reader, r.at, m.deep, kDeepSpan, 0x20, spent);
        if (spent) return;
        ++m.deep_now;
        if (got == 0) break;
        ++m.deeps_read;
        m.texts_in(std::span<const std::byte>(m.deep.data(), got), r.at, 2, r.via, r.inner);
        break;
      }
      case Phase::Long: {
        if (m.cut_now >= m.cuts.size()) {
          m.rest_until_us = now_us + kSearchRestUs;
          m.end_search(false);
          return;
        }
        const Impl::Cut c = m.cuts[m.cut_now];
        const std::uint64_t from = c.at & ~std::uint64_t{7};  // a copy begins at a multiple of eight
        const std::uint32_t got = copy(gt, reader, from, m.longer, kLongSpan, 0x20, spent);
        if (spent) return;
        ++m.cut_now;
        if (got == 0) break;
        bool to_end = false;
        const std::uint32_t units = TalkSeek::text_run(std::span<const std::byte>(m.longer.data(), got),
                                                       static_cast<std::size_t>(c.at - from), to_end);
        // A run that no longer reads as text there (the line changed between the two reads) is not judged.
        if (units != 0) m.note_long(c, to_end ? 0 : units);
        std::fill(m.longer.begin(), m.longer.begin() + got, std::byte{0});
        break;
      }
    }
  }
}

TalkFound TalkSeek::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  TalkFound out = m.told;
  // The places whose length ever changed first (a line's place is one), then the others by their sightings.
  std::vector<const Impl::Place*> order;
  order.reserve(m.places.size());
  for (const Impl::Place& p : m.places) order.push_back(&p);
  std::stable_sort(order.begin(), order.end(), [](const Impl::Place* a, const Impl::Place* b) {
    const bool ca = a->told.length_changes != 0 || a->told.lengths.size() > 1;
    const bool cb = b->told.length_changes != 0 || b->told.lengths.size() > 1;
    if (ca != cb) return ca;
    return a->told.sightings > b->told.sightings;
  });
  for (std::size_t i = 0; i < order.size() && i < kToldTexts; ++i) {
    out.texts.push_back(order[i]->told);
    // A length is told only of a place that had more than one: a label's, or a name's, tells nothing of a line.
    TextTold& t = out.texts.back();
    if (t.lengths.size() < 2) {
      t.lengths.clear();
      std::fill(t.length_by.begin(), t.length_by.end(), 0u);
    }
  }
  out.texts_more = static_cast<std::uint32_t>(order.size() - out.texts.size());
  out.sightings_lost = m.places_lost;
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Where some near characters are listed.

struct HandleSeek::Impl {
  enum class Phase : std::uint8_t { Idle, Own, Inner };

  Options o;
  std::vector<std::byte> own, inner;
  std::array<Wanted, kMaxWanted> want{};
  std::size_t want_n = 0;
  std::atomic<std::uint32_t> marks{0};
  Phase phase = Phase::Idle;
  std::uint64_t due_us = 0;
  std::uint32_t own_bytes = 0;
  std::array<std::uint32_t, kMaxPointers> pointers{};
  std::size_t pointer_n = 0, pointer_now = 0;
  std::uint32_t objects_now = 0;
  mutable std::mutex mutex;
  std::vector<HandleTold> told;
  std::uint32_t seeks = 0, objects = 0;
  std::array<std::uint32_t, kSpans> seeks_by{};

  explicit Impl(Options options) : o(options) {
    own.resize(kOwnSpan);
    inner.resize(kInnerSpan);
    told.reserve(kMaxCandidates);
  }

  [[nodiscard]] std::uint32_t span_now() const {
    return std::min(marks.load(std::memory_order_acquire), kSpans - 1);
  }

  void scan(std::span<const std::byte> bytes, bool is_own, std::uint32_t via) {
    const std::uint32_t span = span_now();
    for (std::size_t at = 0; at + 8 <= bytes.size(); at += 8) {
      const std::uint64_t v = word_at(bytes, at);
      if (v == 0) continue;
      for (std::size_t i = 0; i < want_n; ++i) {
        const bool handle = want[i].handle != 0 && v == want[i].handle;
        const bool address = want[i].at != 0 && v == want[i].at;
        if (!handle && !address) continue;
        const std::lock_guard lock(mutex);
        HandleTold* hit = nullptr;
        for (HandleTold& t : told) {
          if (t.own == is_own && t.via == (is_own ? 0 : via) && t.offset == at && t.address == address) hit = &t;
        }
        if (hit == nullptr) {
          if (told.size() >= kMaxCandidates) continue;
          HandleTold t;
          t.own = is_own;
          t.via = is_own ? 0 : via;
          t.offset = static_cast<std::uint32_t>(at);
          t.address = address;
          t.hits_by.assign(kSpans, 0);
          told.push_back(std::move(t));
          hit = &told.back();
        }
        ++hit->hits;
        ++hit->hits_by[span];
        break;
      }
    }
  }
};

HandleSeek::HandleSeek(Options options) : impl_(std::make_unique<Impl>(options)) {}
HandleSeek::~HandleSeek() = default;

void HandleSeek::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

void HandleSeek::wanted(std::span<const Wanted> now_near) {
  Impl& m = *impl_;
  m.want_n = std::min(now_near.size(), kMaxWanted);
  std::copy_n(now_near.begin(), m.want_n, m.want.begin());
}

bool HandleSeek::due(std::uint64_t now_us) const noexcept {
  const Impl& m = *impl_;
  return m.phase != Impl::Phase::Idle || (m.want_n != 0 && now_us >= m.due_us);
}

void HandleSeek::step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us) {
  Impl& m = *impl_;
  using Phase = Impl::Phase;
  for (int copies = 0; copies < 2; ++copies) {
    switch (m.phase) {
      case Phase::Idle: {
        if (m.want_n == 0 || now_us < m.due_us) return;
        m.due_us = now_us + kEveryUs;
        m.phase = Phase::Own;
        break;
      }
      case Phase::Own: {
        bool spent = false;
        m.own_bytes = copy(gt, reader, slot_value(m.o.image, m.o.manager_slot), m.own, kOwnSpan, 0x100, spent);
        if (spent) return;
        if (m.own_bytes == 0 || m.want_n == 0) {
          m.phase = Phase::Idle;
          return;
        }
        const std::span<const std::byte> own(m.own.data(), m.own_bytes);
        m.scan(own, true, 0);
        m.pointer_n = 0;
        for (std::uint32_t at = 0; at + 8 <= m.own_bytes && m.pointer_n < kMaxPointers; at += 8) {
          const std::uint64_t v = word_at(own, at);
          bool wanted_itself = false;
          for (std::size_t i = 0; i < m.want_n; ++i) wanted_itself = wanted_itself || v == m.want[i].at;
          if (plausible(v) && !wanted_itself) m.pointers[m.pointer_n++] = at;
        }
        m.pointer_now = 0;
        m.objects_now = 1;
        m.phase = Phase::Inner;
        break;
      }
      case Phase::Inner: {
        if (m.pointer_now >= m.pointer_n || m.want_n == 0) {
          const std::lock_guard lock(m.mutex);
          ++m.seeks;
          ++m.seeks_by[m.span_now()];
          m.objects = m.objects_now;
          m.phase = Phase::Idle;
          return;
        }
        const std::uint32_t via = m.pointers[m.pointer_now];
        bool spent = false;
        const std::uint32_t got = copy(gt, reader, word_at(std::span<const std::byte>(m.own.data(), m.own_bytes), via),
                                       m.inner, kInnerSpan, 0x40, spent);
        if (spent) return;
        ++m.pointer_now;
        if (got != 0) {
          ++m.objects_now;
          m.scan(std::span<const std::byte>(m.inner.data(), got), false, via);
        }
        break;
      }
    }
  }
}

HandleFound HandleSeek::found() const {
  const Impl& m = *impl_;
  HandleFound out;
  const std::lock_guard lock(m.mutex);
  out.seeks = m.seeks;
  out.seeks_by.assign(m.seeks_by.begin(), m.seeks_by.end());
  out.objects = m.objects;
  out.candidates = m.told;
  return out;
}

}  // namespace en::gal::lodestar
