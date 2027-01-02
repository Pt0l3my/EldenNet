// A character by its handle, near or not (round 49; Engine's K767): the game's list of who is near leaves some out who
// matter all the same, as one called to a fight, a great foe from the blow that fells it on, and one whose voice comes
// from afar. A handle says where its body stands ([chr_sets] of the build's table): the number of a set of the
// characters' manager, and a slot in it; in the open field's set, a pair of the manager's own list. A snapshot follows
// the talk's speaker, the holders of the great foes' bars, those on the set of the summoned, those called to a great
// foe's fight and those who invade, each only where nobody near carries it. Guarded copies only, few, and only while
// the reading's budget has room for them. What is refused gives nothing and charges no group; and a body is told only
// where it carries that very handle.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <span>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"

namespace en::gal {
namespace {

using proto::GameThread;
using proto::Group;
using roles::Cls;
using roles::Fld;
using roles::Item;
using namespace slots;

constexpr bool is_handle(std::uint64_t h) { return h != 0 && h != ~std::uint64_t{0}; }
constexpr std::uint32_t slot_of(std::uint64_t handle) {
  return static_cast<std::uint32_t>(handle) & ((1u << kHandleSlotBits) - 1);
}
constexpr bool plausible(std::uint64_t a) { return a >= kLowestAddress && a < kAddressEnd && a % 8 == 0; }

// The copies that following one handle may take: a set's record and a slot, or the halving of the most pairs there may
// be, then the body, its parts and what a snapshot reads of them.
constexpr std::uint32_t kFollowCopies = 24;
// And those kept for a text or a row that the core waits for, which is read once the frame's parts are.
constexpr std::uint32_t kKeptForTexts = 64;
// A look for those who invade: the number of pairs, the halving of the most, the pairs, and sixteen bodies.
constexpr std::uint32_t kInvaderCopies = 32;
constexpr std::uint32_t kInvaderType = 9;  // read of one invader after the invasion (round 71): a lead
constexpr std::size_t kSummonedLooked = 16;  // of the set of the summoned: more than this many at once was never seen

template <class T>
T word_at(std::span<const std::byte> bytes, std::uint32_t off) {
  T v{};
  std::memcpy(&v, bytes.data() + off, sizeof v);
  return v;
}

}  // namespace

std::uint64_t ErBackend::manager_at() const noexcept {
  const std::size_t i = roles::index(Item::Characters);
  return tick_[i] == kObjectOk ? inst_[i] : 0;
}

std::optional<ErBackend::SetRecord> ErBackend::set_record(const GameThread& gt, std::uint32_t number) {
  const ChrSets& sets = *d_.layout().chr_sets();
  const std::uint64_t manager = manager_at();
  if (manager == 0 || number >= sets.first + sets.count) return std::nullopt;
  const std::uint64_t at = manager + (number >= sets.first
                                          ? sets.records + std::uint64_t{number - sets.first} * sets.record_step
                                          : sets.blocks + std::uint64_t{number} * sets.block_step);
  std::array<std::byte, kMaxSetRecord> room{};
  const std::uint32_t size = std::max({sets.number + 4, sets.block + 4, sets.slots_len + 4, sets.slots + 8});
  const std::span<std::byte> bytes = std::span(room).first(size);
  if (!reader_.copy_into(gt, Group::World, at, bytes, 8)) return std::nullopt;
  SetRecord r;
  r.block = word_at<std::uint32_t>(bytes, sets.block);
  r.len = word_at<std::uint32_t>(bytes, sets.slots_len);
  r.slots = word_at<std::uint64_t>(bytes, sets.slots);
  // A place that is coming in, or gone, holds another number there, all ones for the most part: nobody stands in it.
  if (word_at<std::uint32_t>(bytes, sets.number) != number || r.len > sets.most || !plausible(r.slots)) r.len = 0;
  return r;
}

std::optional<std::uint32_t> ErBackend::pairs_there(const GameThread& gt) {
  const ChrSets& sets = *d_.layout().chr_sets();
  const std::uint64_t manager = manager_at();
  if (manager == 0) return std::nullopt;
  const auto n = reader_.copy<std::uint32_t>(gt, Group::World, manager + sets.pairs_len);
  if (!n) return std::nullopt;
  return *n <= sets.most ? *n : 0;  // (all ones while the world loads)
}

std::optional<std::uint32_t> ErBackend::first_pair(const GameThread& gt, std::uint64_t handle, std::uint32_t len,
                                                   std::uint32_t& hint) {
  const std::uint64_t at = manager_at() + d_.layout().chr_sets()->pairs;
  // Where it was: the pair there and the one before it, which must lie on the two sides of the handle.
  if (hint != 0 && hint < len) {
    const auto two = reader_.copy<std::array<std::uint64_t, 4>>(gt, Group::World, at + std::uint64_t{hint - 1} * kPairBytes);
    if (!two) return std::nullopt;
    if ((*two)[0] < handle && (*two)[2] >= handle) return hint;
  }
  std::uint32_t low = 0, high = len;
  while (low < high) {
    const std::uint32_t mid = low + (high - low) / 2;
    const auto there = reader_.copy<std::uint64_t>(gt, Group::World, at + std::uint64_t{mid} * kPairBytes);
    if (!there) return std::nullopt;
    if (*there < handle) {
      low = mid + 1;
    } else {
      high = mid;
    }
  }
  hint = low;
  return low;
}

ErBackend::BodyAt ErBackend::body_at(const GameThread& gt, std::uint64_t handle) {
  BodyAt out;
  const auto& sets = d_.layout().chr_sets();
  if (!sets || !is_handle(handle) || manager_at() == 0) return out;
  const std::uint32_t number = set_of(handle);
  if (number > sets->first + sets->count) {
    out.state = BodyAt::kNoSet;
    return out;
  }
  if (number == sets->first + sets->count) {
    const auto len = pairs_there(gt);
    auto hint = std::find_if(pair_hints_.begin(), pair_hints_.end(), [&](const PairHint& h) { return h.handle == handle; });
    if (hint == pair_hints_.end()) {
      hint = pair_hints_.begin() + static_cast<std::ptrdiff_t>(pair_hint_next_++ % pair_hints_.size());
      *hint = {handle, 0};
    }
    const auto k = len ? first_pair(gt, handle, *len, hint->at) : std::nullopt;
    if (!k) return out;
    out.state = BodyAt::kEmpty;
    if (*k >= *len) return out;
    const auto pair = reader_.copy<std::array<std::uint64_t, 2>>(
        gt, Group::World, manager_at() + sets->pairs + std::uint64_t{*k} * kPairBytes);
    if (!pair) {
      out.state = BodyAt::kUnread;
    } else if ((*pair)[0] == handle && plausible((*pair)[1])) {
      out = {BodyAt::kFound, (*pair)[1]};
    }
    return out;
  }
  const auto record = set_record(gt, number);
  if (!record) return out;
  // A place's number is given to another once it has gone: the block tells them apart.
  if (record->len == 0 || (number < sets->first && record->block != static_cast<std::uint32_t>(handle >> 32))) {
    out.state = BodyAt::kNoSet;
    return out;
  }
  out.state = BodyAt::kEmpty;
  if (slot_of(handle) >= record->len) return out;
  const auto at = reader_.copy<std::uint64_t>(gt, Group::World, record->slots + std::uint64_t{slot_of(handle)} * sets->slot_step);
  if (!at) {
    out.state = BodyAt::kUnread;
  } else if (plausible(*at)) {
    out = {BodyAt::kFound, *at};
  }
  return out;
}

std::size_t ErBackend::summoned_at(const GameThread& gt, std::span<std::uint64_t> out) {
  const auto& sets = d_.layout().chr_sets();
  const auto record = sets ? set_record(gt, sets->summoned) : std::nullopt;
  if (!record || record->len < 2) return 0;
  // The slot at the start is left out: somebody always stands there, by the look of it the mount (rounds 27 and 28).
  const std::span<std::byte> bytes = scratch_->players().first(
      std::min<std::size_t>(std::size_t{record->len - 1} * sets->slot_step, scratch_->players().size() / 8 * 8));
  if (!reader_.copy_into(gt, Group::World, record->slots + sets->slot_step, bytes, 8)) return 0;
  std::size_t n = 0;
  for (std::size_t off = 0; off + 8 <= bytes.size() && n < out.size(); off += sets->slot_step) {
    if (const auto at = word_at<std::uint64_t>(bytes, static_cast<std::uint32_t>(off)); plausible(at)) out[n++] = at;
  }
  return n;
}

bool ErBackend::call_told(bool leads) const noexcept {
  const FieldLayout* team = b_.field(Fld::ChrTeam);
  const FieldLayout* on = b_.field(Fld::ChrSwitchedOn);
  if (team == nullptr || on == nullptr || team->is_far || on->is_far) return false;
  return leads || (confirmed(Fld::ChrTeam) && confirmed(Fld::ChrSwitchedOn));
}

std::optional<ErBackend::Stands> ErBackend::stands_at(const GameThread& gt, std::uint64_t at, bool leads) {
  const FieldLayout* handle = b_.field(Fld::ChrHandle);
  const FieldLayout* type = b_.field(Fld::ChrType);
  if (handle == nullptr || type == nullptr || handle->is_far || type->is_far) return std::nullopt;
  const bool told = call_told(leads);
  const FieldLayout* team = told ? b_.field(Fld::ChrTeam) : nullptr;
  const FieldLayout* on = told ? b_.field(Fld::ChrSwitchedOn) : nullptr;
  const FieldLayout* row = leads ? b_.field(Fld::ChrParam) : nullptr;
  if (row != nullptr && row->is_far) row = nullptr;
  // From the object's start to the farthest of them, so that each field is read where the table has it.
  const std::span<std::byte> bytes = scratch_->players();
  std::uint32_t last = std::max(handle->off, type->off);
  if (told) last = std::max({last, team->off, on->off});
  if (row != nullptr) last = std::max(last, row->off);
  const std::size_t size = (std::size_t{last} + 8 + 7) / 8 * 8;
  if (size > bytes.size() || !reader_.copy_into(gt, Group::World, at, bytes.first(size), 8)) return std::nullopt;
  const ObjView view(bytes.first(size));
  const auto h = view.u64(handle);
  const auto t = view.integer(type);
  if (!h || !t) return std::nullopt;
  return Stands{*h, called_by(*t, told ? view.integer(team) : std::nullopt, told ? view.bit(on) : std::nullopt),
                row != nullptr ? static_cast<std::uint32_t>(view.integer(row).value_or(0)) : 0,
                static_cast<std::uint32_t>(*t)};
}

std::optional<ErBackend::LookPlace> ErBackend::look_place(const GameThread& gt, std::uint64_t at) {
  const FieldLayout* const handle = b_.field(Fld::ChrHandle);
  const FieldLayout* const parts_word = b_.field(Fld::ChrParts);
  const FieldLayout* const speech_word = b_.field(Fld::PartsSpeech);
  const FieldLayout* const looks = b_.field(Fld::LooksAt);
  for (const FieldLayout* f : {handle, parts_word, speech_word, looks}) {
    if (f == nullptr || f->is_far) return std::nullopt;
  }
  const auto chr = object(gt, Group::World, Cls::Character, at, kChr, nullptr, false);
  const std::uint64_t parts_at = chr ? chr->ptr(parts_word).value_or(0) : 0;
  if (!plausible(parts_at)) return std::nullopt;
  const auto h = chr->u64(handle);
  const auto parts = object(gt, Group::World, Cls::Parts, parts_at, kParts, nullptr, false);
  const std::uint64_t speech_at = parts ? parts->ptr(speech_word).value_or(0) : 0;
  if (!h || !plausible(speech_at)) return std::nullopt;
  const auto speech = object(gt, Group::World, Cls::Speech, speech_at, kSpeech, nullptr, false);
  const auto now = speech ? speech->u64(looks) : std::nullopt;
  if (!now) return std::nullopt;
  return LookPlace{*h, at + handle->off, speech_at, parts_at + speech_word->off, *now, speech_at + looks->off,
                   self_handle_seen_, chr->bit(b_.field(Fld::ChrDead)).value_or(false)};
}

std::optional<ErBackend::TurnPlace> ErBackend::turn_place(const GameThread& gt, std::uint64_t at) {
  const FieldLayout* const handle = b_.field(Fld::ChrHandle);
  const FieldLayout* const parts_word = b_.field(Fld::ChrParts);
  const FieldLayout* const motion_word = b_.field(Fld::PartsMotion);
  const FieldLayout* const pos = b_.field(Fld::Pos);
  const FieldLayout* const turns = b_.field(Fld::Turns);
  for (const FieldLayout* f : {handle, parts_word, motion_word, pos, turns}) {
    if (f == nullptr || f->is_far) return std::nullopt;
  }
  // Two headings stand in either part, each of four floats.
  const auto two = [](const FieldLayout& f) { return f.len == 2 && f.stride == sizeof(float) * 4; };
  if (!two(*turns)) return std::nullopt;
  const auto chr = object(gt, Group::World, Cls::Character, at, kChr, nullptr, false);
  const std::uint64_t parts_at = chr ? chr->ptr(parts_word).value_or(0) : 0;
  const auto h = chr ? chr->u64(handle) : std::nullopt;
  if (!h || !plausible(parts_at)) return std::nullopt;
  const auto parts = object(gt, Group::World, Cls::Parts, parts_at, kParts, nullptr, false);
  if (!parts) return std::nullopt;
  TurnPlace out;
  out.handle = *h;
  out.motion = parts->ptr(motion_word).value_or(0);
  out.motion_at = parts_at + motion_word->off;
  out.animation = animation_of(gt, *parts);
  if (!plausible(out.motion)) return std::nullopt;
  const auto motion = object(gt, Group::World, Cls::Motion, out.motion, kMotion, nullptr, false);
  if (!motion) return std::nullopt;
  for (std::size_t i = 0; i < 3; ++i) {
    out.pos[i] = motion->f32(pos, i).value_or(NAN);
    if (!std::isfinite(out.pos[i])) return std::nullopt;
  }
  // (A body without the copies has noughts in their place: round 67, White Mask Varre.)
  const auto take = [&](std::uint64_t place) {
    const auto is = reader_.copy<std::array<float, 4>>(gt, Group::World, place);
    if (!is || !std::all_of(is->begin(), is->end(), [](float x) { return std::isfinite(x); })) return false;
    const float whole = (*is)[0] * (*is)[0] + (*is)[1] * (*is)[1] + (*is)[2] * (*is)[2] + (*is)[3] * (*is)[3];
    if (std::abs(whole - 1.0f) > 0.01f) return false;  // no heading
    out.at[out.copies] = place;
    out.is[out.copies++] = *is;
    return true;
  };
  if (!take(out.motion + turns->off) || !take(out.motion + turns->off + turns->stride)) return std::nullopt;
  // The copies in the other part, where the layout and the body have them: both or neither.
  const FieldLayout* const copies_word = b_.field(Fld::PartsTurnCopies);
  const FieldLayout* const copied = b_.field(Fld::TurnsCopied);
  if (copies_word == nullptr || copied == nullptr || !two(*copied)) return out;
  const auto part = reader_.copy<std::uint64_t>(gt, Group::World, parts_at + copies_word->off);
  if (!part || !plausible(*part)) return out;
  out.copied = *part;
  out.copied_at = parts_at + copies_word->off;
  if (!take(*part + copied->off) || !take(*part + copied->off + copied->stride)) {
    out.copies = 2;
    out.copied = out.copied_at = 0;
  }
  return out;
}

std::optional<ErBackend::SwitchPlace> ErBackend::switch_place(const GameThread& gt) {
  const FieldLayout* const on = b_.field(Fld::CompassOn);
  const FieldLayout* const cover = b_.field(Fld::CompassCover);
  const auto slot = d_.address(Item::Hud);
  if (!slot || on == nullptr || cover == nullptr || on->size != 1 || cover->size != 1) return std::nullopt;
  const auto inst = reader_.copy<std::uint64_t>(gt, Group::Ui, *slot);
  if (!inst || !plausible(*inst)) return std::nullopt;
  const auto hud = object(gt, Group::Ui, Cls::HudLeads, *inst, kHudLeads, nullptr, false);
  const auto first = hud ? reader_.copy<std::uint64_t>(gt, Group::Ui, *inst) : proto::Expected<std::uint64_t, ReadFault>{};
  if (!hud || !first || *first == 0) return std::nullopt;
  const auto is = hud->integer(on), covered = hud->integer(cover);
  if (!is || !covered) return std::nullopt;
  return SwitchPlace{*inst, *slot, *first, *inst + on->off, *inst + cover->off, *is, *covered};
}

bool ErBackend::follow(const GameThread& gt, std::uint64_t at, std::uint64_t handle, proto::WorldSnapshot& out,
                       Follow how) {
  const auto c = object(gt, Group::World, Cls::Character, at, kChr, nullptr, false);
  if (!c || c->u64(b_.field(Fld::ChrHandle)) != handle) return false;  // another stands there by now, or nobody
  proto::Chr ch;
  if (read_chr(gt, *c, out, NAN, ch, false) != Body::Read) return false;
  if (how == Follow::kWasCalled) ch.called = still_there(ch);
  if (how == Follow::kMissed) {
    if (ch.off == true || !(ch.dist_m <= (throttled_ ? opts_.throttled_within_m : opts_.keep_within_m))) return false;
  } else if (how == Follow::kInvader) {
    // Sent home a moment ago is told still, as the near list has them back a look later; switched off is gone.
    if (!(invades(ch.kind) || ch.kind == kTypeSentHome) || c->bit(b_.field(Fld::ChrSwitchedOn)) != true) return false;
  } else if (how != Follow::kAnyone && !proto::is_called(ch)) {
    return false;  // gone home: whoever this is, nobody asked
  }
  ch.followed = how != Follow::kMissed;
  if (how == Follow::kMissed && !(ch.dist_m < room_within(out))) return false;
  if (out.chars.full() || (how == Follow::kMissed && out.chars.size() >= most_near())) {
    // The farthest of those near makes room, never one of the followed.
    const auto all = out.chars.items();
    const auto last = std::find_if(all.rbegin(), all.rend(), [](const proto::Chr& o) { return !o.followed; });
    if (last == all.rend()) return false;
    std::rotate(last.base() - 1, last.base(), all.end());
    out.chars.pop_back();
  }
  if (!out.chars.try_push_back(ch)) return false;
  // Among the others by its distance: the list is nearest first.
  const auto all = out.chars.items();
  const auto place = std::find_if(all.begin(), all.end() - 1, [&](const proto::Chr& o) { return o.dist_m > ch.dist_m; });
  std::rotate(place, all.end() - 1, all.end());
  if (seen_count_ < seen_.size()) seen_[seen_count_++] = Seen{handle, at, ch.dist_m};
  return true;
}

float ErBackend::room_within(const proto::WorldSnapshot& out) const noexcept {
  if (out.chars.size() < most_near()) return std::numeric_limits<float>::infinity();
  const auto all = out.chars.items();
  const auto last = std::find_if(all.rbegin(), all.rend(), [](const proto::Chr& o) { return !o.followed; });
  return last == all.rend() ? -std::numeric_limits<float>::infinity() : last->dist_m;
}

// Whoever was on the list of who is near a moment ago and isn't now is looked at where they stood, and told for
// kNearKeptMs more: the game was at its list as it was read, or the walk stopped at a body that the game has let go of.
// Whoever is truly gone, or switched off, or stands farther off by now, isn't. `near`: how many of those seen in this
// reading the list had; the rest were followed.
void ErBackend::keep_missed(const GameThread& gt, proto::WorldSnapshot& out, std::size_t near) {
  const std::uint64_t now = reading_since_us_ / 1000;
  decltype(kept_) next{};
  std::size_t n = 0;
  for (std::size_t i = 0; i < near && n < next.size(); ++i) next[n++] = Kept{seen_[i], now};
  for (std::size_t i = 0; i < kept_n_ && n < next.size() && out.player; ++i) {
    const Kept k = kept_[i];
    const auto told = seen_.begin() + static_cast<std::ptrdiff_t>(seen_count_);
    if (now > k.at_ms + kNearKeptMs ||
        std::any_of(seen_.begin(), told, [&](const Seen& o) { return o.handle == k.who.handle; })) {
      continue;
    }
    if (short_of(kFollowCopies + kKeptForTexts)) break;
    if (!(k.who.dist_m < room_within(out))) continue;  // the reading is full of nearer ones
    if (!follow(gt, k.who.address, k.who.handle, out, Follow::kMissed)) continue;
    next[n++] = k;
    ++near_kept_;
  }
  kept_ = next;
  kept_n_ = n;
}

void ErBackend::meet(Called& fight, std::uint64_t handle) noexcept {
  const auto end = fight.who.begin() + static_cast<std::ptrdiff_t>(fight.n);
  if (fight.n == fight.most() || std::find(fight.who.begin(), end, handle) != end) return;
  fight.who[fight.n++] = handle;
  fight.met = true;
}

bool ErBackend::names(const Called& job, std::uint32_t row) noexcept {
  const auto end = job.rows.begin() + static_cast<std::ptrdiff_t>(job.rows_n);
  return row != 0 && std::find(job.rows.begin(), end, row) != end;
}

bool ErBackend::sought(const Called& job, const Stands& one) noexcept {
  return names(job, one.kind) || one.type == kInvaderType;
}

void ErBackend::look_for_the_called(const GameThread& gt, Called& fight) {
  const ChrSets& sets = *d_.layout().chr_sets();
  const std::uint32_t number = set_of(fight.foe), block = static_cast<std::uint32_t>(fight.foe >> 32);
  const auto pass_ends = [&] {
    fight.next = 0;
    fight.quiet = fight.met ? 0 : static_cast<std::uint8_t>(std::min(fight.quiet + 1, 100));
    fight.met = false;
    fight.all = (fight.wide || fight.invaders) && !fight.all;
    fight.again_ms = now_ms() + kSearchAgainMs;
  };
  // Whoever stands where the set says `handle_is` stands: its own handle first, and only then whether it is called.
  const auto body = [&](std::uint64_t at, auto handle_is) {
    const auto kind = stands_at(gt, at, fight.wide);
    if (!kind || !handle_is(kind->handle)) {
      odd_slots_ += fight.invaders ? 0 : 1;  // (a look that goes on all the while would only count its own passes)
    } else if (fight.invaders ? invades(kind->type) : fight.rows_n == 0 ? kind->called : sought(fight, *kind)) {
      const bool other = fight.rows_n != 0 && !names(fight, kind->kind);
      if (other && fight.others >= fight.most() / 2) return;
      const std::size_t before = fight.n;
      meet(fight, kind->handle);
      fight.others += other && fight.n != before ? 1 : 0;
    }
  };
  if (number < sets.first) {
    const auto record = set_record(gt, number);
    if (!record || record->len == 0 || record->block != block) return;
    if (fight.next >= record->len) return pass_ends();
    const auto from = static_cast<std::uint32_t>(fight.next);
    const std::uint32_t n = std::min<std::uint32_t>(record->len - from, fight.a_look());
    std::array<std::byte, 4 * kSlotsALook * 0x40> room{};
    if (std::size_t{n} * sets.slot_step > room.size()) return;
    const std::span<std::byte> bytes = std::span(room).first(std::size_t{n} * sets.slot_step);
    if (!reader_.copy_into(gt, Group::World, record->slots + std::uint64_t{from} * sets.slot_step, bytes, 8)) return;
    for (std::uint32_t k = 0; k < n; ++k) {
      const auto at = word_at<std::uint64_t>(bytes, k * sets.slot_step);
      if (!plausible(at)) continue;
      body(at, [&](std::uint64_t h) {
        return set_of(h) == number && slot_of(h) == from + k && static_cast<std::uint32_t>(h >> 32) == block;
      });
    }
    fight.next = from + n;
    if (fight.next >= record->len) pass_ends();
    return;
  }
  if (number != sets.first + sets.count) return;
  // The open field: the pairs of the foe's own block, which stand together, for the handles are in order; or all.
  const auto len = pairs_there(gt);
  if (!len) return;
  const std::uint64_t from = fight.all ? fight.next : std::max(fight.next, std::uint64_t{block} << 32);
  const auto k = first_pair(gt, from, *len, fight.next == 0 && !fight.all ? fight.first : fight.pair);
  if (!k) return;
  const std::uint32_t n = std::min<std::uint32_t>(*len - *k, fight.a_look());
  std::array<std::byte, 4 * kSlotsALook * kPairBytes> room{};
  const std::span<std::byte> bytes = std::span(room).first(std::size_t{n} * kPairBytes);
  if (n != 0 && !reader_.copy_into(gt, Group::World, manager_at() + sets.pairs + std::uint64_t{*k} * kPairBytes, bytes, 8)) {
    return;
  }
  for (std::uint32_t i = 0; i < n; ++i) {
    const auto handle = word_at<std::uint64_t>(bytes, i * kPairBytes);
    if (!fight.all && static_cast<std::uint32_t>(handle >> 32) != block) return pass_ends();
    if (const auto at = word_at<std::uint64_t>(bytes, i * kPairBytes + 8); plausible(at)) {
      body(at, [&](std::uint64_t h) { return h == handle; });
    }
    fight.next = handle + 1;
    fight.pair = *k + i + 1;
  }
  if (n < fight.a_look()) pass_ends();
}

void ErBackend::read_followed(const GameThread& gt, proto::WorldSnapshot& out) {
  const auto& sets = d_.layout().chr_sets();
  // As with every lead: a snapshot tells it only once the table calls it confirmed.
  if (!sets || sets->status != LayoutStatus::Confirmed || !out.player || manager_at() == 0) return;
  // Room for one more, with a text's look-up behind it: what a snapshot can do without comes last.
  const auto room = [&] { return !short_of(kFollowCopies + kKeptForTexts); };
  std::array<std::uint64_t, 4> asked{};
  std::size_t n = 0;
  const auto known = [&](std::uint64_t handle) {
    return !is_handle(handle) || handle == out.player->handle.raw ||
           std::any_of(out.chars.begin(), out.chars.end(), [&](const proto::Chr& c) { return c.handle.raw == handle; });
  };
  const auto ask = [&](std::uint64_t handle) {
    const auto end = asked.begin() + static_cast<std::ptrdiff_t>(n);
    if (known(handle) || n == asked.size() || std::find(asked.begin(), end, handle) != end) return;
    asked[n++] = handle;
  };
  std::uint64_t foe = 0;
  for (const proto::BossBar& bar : out.boss.bars) {
    if (foe == 0 && is_handle(bar.handle.raw)) foe = bar.handle.raw;
    ask(bar.handle.raw);
  }
  if (out.ui.talk_speaker) ask(out.ui.talk_speaker->raw);
  for (std::size_t i = 0; i < n; ++i) {
    if (!room()) return;
    if (const BodyAt body = body_at(gt, asked[i]); body.state == BodyAt::kFound) (void)follow(gt, body.at, asked[i], out);
  }
  if (!room()) return;
  std::array<std::uint64_t, kSummonedLooked> summoned{};
  std::size_t told = 0;
  for (std::size_t i = 0, there = summoned_at(gt, summoned); i < there && told < kSummonedMost; ++i) {
    if (!room()) return;
    const auto kind = stands_at(gt, summoned[i]);
    if (!kind || known(kind->handle) || set_of(kind->handle) != sets->summoned) continue;
    told += follow(gt, summoned[i], kind->handle, out) ? 1 : 0;
  }
  // Those called to a great foe's fight.
  const std::uint64_t now = now_ms();
  if (foe != 0) {
    if (called_.foe != foe) {
      // Another fight; but a foe that changes its body, or the other of a pair, is the same one: the place tells.
      const bool same = called_.foe != 0 && called_.foe >> 32 == foe >> 32 && set_of(called_.foe) == set_of(foe);
      if (!same) called_ = Called{};
      called_.foe = foe;
    }
    called_.until_ms = now + kCalledForMs;
  } else if (called_.foe != 0 && now >= called_.until_ms + (kStayForMs - kCalledForMs)) {
    called_ = Called{};
  }
  if (called_.foe == 0) return;
  // Once the bar has gone their team is anybody's: whoever was called until then still is, for as long as they stay.
  const bool over = foe == 0;
  for (proto::Chr& c : out.chars) {
    if (over && still_there(c)) {
      const auto end = called_.who.begin() + static_cast<std::ptrdiff_t>(called_.n);
      const auto it = std::find(called_.who.begin(), end, c.handle.raw);
      if (it != end && called_.there[static_cast<std::size_t>(it - called_.who.begin())]) c.called = true;
    }
    if (proto::is_called(c) && set_of(c.handle.raw) != sets->summoned) meet(called_, c.handle.raw);
  }
  for (std::size_t i = 0; i < called_.n; ++i) {
    const std::uint64_t who = called_.who[i];
    if (const auto near = std::find_if(out.chars.begin(), out.chars.end(),
                                       [&](const proto::Chr& c) { return c.handle.raw == who; });
        near != out.chars.end()) {
      if (!over) called_.there[i] = proto::is_called(*near);
      continue;
    }
    if (who == out.player->handle.raw) continue;
    if (over && !called_.there[i]) continue;  // had fallen, or was gone, before the fight was over
    if (!room()) return;
    const BodyAt body = body_at(gt, who);
    const bool told = body.state == BodyAt::kFound &&
                      follow(gt, body.at, who, out, over ? Follow::kWasCalled : Follow::kCalled);
    if (body.state != BodyAt::kUnread) called_.there[i] = told;
  }
  // The search comes last, and waits where the reading has taken long already: a snapshot is not to be slow for it.
  const bool due = called_.quiet < kQuietPasses || called_.next != 0 || now >= called_.again_ms;
  if (due && now < called_.until_ms && called_.n < called_.most() && room() &&
      sys_.now_us() - reading_since_us_ < kSearchWithinUs) {
    look_for_the_called(gt, called_);
  }
}

bool ErBackend::invades(std::int64_t type) const noexcept {
  const auto& sets = d_.layout().chr_sets();
  return sets && std::ranges::any_of(sets->invaders, [&](std::uint8_t t) { return t == type; });
}

void ErBackend::read_invaders(const GameThread& gt, proto::WorldSnapshot& out) {
  const auto& sets = d_.layout().chr_sets();
  if (!sets || sets->status != LayoutStatus::Confirmed || sets->invaders.empty() || !call_told(false) || !out.player ||
      manager_at() == 0) {
    return;
  }
  const std::uint64_t now = now_ms();
  const auto take = [&](std::uint64_t handle) {
    const auto end = invaders_.begin() + static_cast<std::ptrdiff_t>(invaders_n_);
    if (invaders_n_ == invaders_.size() || handle == out.player->handle.raw ||
        std::any_of(invaders_.begin(), end, [&](const Invader& one) { return one.handle == handle; })) {
      return;
    }
    invaders_[invaders_n_++] = Invader{handle, now};
  };
  // Whom the near list has all the same needs no looking for, and is held when it loses them.
  for (const proto::Chr& c : out.chars) {
    if (invades(c.kind) && c.off != true) take(c.handle.raw);
  }
  for (std::size_t i = 0; i < invading_.n; ++i) take(invading_.who[i]);  // found by the last look
  invading_.n = 0;
  invading_.invaders = true;
  const auto told = [&](std::uint64_t handle) {
    return std::ranges::find(out.chars, handle, [](const proto::Chr& c) { return c.handle.raw; });
  };
  std::size_t kept = 0;
  for (std::size_t i = 0; i < invaders_n_; ++i) {
    Invader one = invaders_[i];
    bool unread = false;
    if (told(one.handle) == out.chars.end()) {
      const BodyAt body = short_of(kFollowCopies + kKeptForTexts) ? BodyAt{} : body_at(gt, one.handle);
      unread = body.state == BodyAt::kUnread;
      if (body.state == BodyAt::kFound) (void)follow(gt, body.at, one.handle, out, Follow::kInvader);
    }
    const auto there = told(one.handle);
    const bool still = there != out.chars.end() && invades(there->kind);
    if (still) one.seen_ms = now;
    if (still || unread || (there != out.chars.end() && now < one.seen_ms + kNearKeptMs)) invaders_[kept++] = one;
  }
  invaders_n_ = kept;
  // The search comes last, as the one for the called does.
  if (invaders_n_ == invaders_.size() || short_of(kInvaderCopies + kKeptForTexts) ||
      sys_.now_us() - reading_since_us_ >= kSearchWithinUs) {
    return;
  }
  const std::uint32_t field = sets->first + sets->count;
  // (One of the small sets is at no place.)
  const auto near = std::ranges::find_if(out.chars, [&](const proto::Chr& c) {
    const std::uint32_t set = set_of(c.handle.raw);
    return !c.followed && is_handle(c.handle.raw) && (set < sets->first || set == field);
  });
  const std::uint64_t here = std::uint64_t{out.player->block.packed} << 32 | std::uint64_t{field} << kHandleSlotBits;
  const std::uint64_t from = near != out.chars.end() ? near->handle.raw : here;
  const bool moved = set_of(invading_.foe) != set_of(from) ||
                     (set_of(from) != field && invading_.foe >> 32 != from >> 32);
  if (invading_.foe == 0 || moved || (invading_.next == 0 && !invading_.all)) {
    if (moved) invading_.next = 0;
    invading_.foe = from;
  }
  look_for_the_called(gt, invading_);
}

void ErBackend::seek_bodies(std::span<const std::uint32_t> rows) noexcept {
  sought_ = Called{};
  sought_.wide = true;
  for (const std::uint32_t row : rows) {
    if (row != 0 && sought_.rows_n < sought_.rows.size()) sought_.rows[sought_.rows_n++] = row;
  }
}

void ErBackend::bodies_look(const GameThread& gt, const WorldAlone& alone, BodiesSeen& out) {
  out = BodiesSeen{};
  const auto& sets = d_.layout().chr_sets();
  if (inert_ || !sets) return;
  reader_.begin_tick();
  book_.begin_tick();
  tick_.fill(kUnread);
  read_statics(gt);
  if (!item_object(gt, Group::World, Item::Characters)) return;
  const std::span<const WorldAlone::NearOne> near_by = std::span(alone.near_ones).first(alone.near_one_n);
  const auto at_near = [&](std::uint64_t handle) -> std::uint64_t {
    const auto it = std::find_if(near_by.begin(), near_by.end(), [&](const auto& o) { return o.handle == handle && !o.summoned; });
    return it != near_by.end() ? it->at : 0;
  };
  // What the sets say of a handle: of one near by the list's own address too, a second reading of the same thing.
  const auto look = [&](std::uint64_t handle) {
    BodyAt body = body_at(gt, handle);
    std::uint8_t state = body.state;
    if (body.state == BodyAt::kFound) {
      const auto there = stands_at(gt, body.at);
      const std::uint64_t listed = at_near(handle);
      if (!there) {
        state = BodySeen::kUnread;
      } else if (there->handle != handle || (listed != 0 && listed != body.at)) {
        state = BodySeen::kAnother;
      }
    }
    return std::pair{state, body.at};
  };
  const auto tell = [&](std::uint64_t handle, std::uint8_t how, std::uint8_t state, std::uint64_t at) {
    if (out.n == out.ones.size()) return;
    BodySeen& one = out.ones[out.n++];
    one = {handle, how, state, at_near(handle) != 0};
    if (state != BodySeen::kFound) return;
    const auto c = object(gt, Group::World, Cls::Character, at, kChr, nullptr, false);
    if (!c) {
      one.state = BodySeen::kUnread;
      return;
    }
    one.kind = static_cast<std::uint32_t>(c->integer(b_.field(Fld::ChrParam)).value_or(0));
    one.entity = static_cast<std::uint32_t>(c->integer(b_.field(Fld::ChrEntity)).value_or(0));
    one.type = static_cast<std::uint32_t>(c->integer(b_.field(Fld::ChrType)).value_or(BodySeen::kNotRead));
    one.team = static_cast<std::uint32_t>(c->integer(b_.field(Fld::ChrTeam)).value_or(BodySeen::kNotRead));
    one.dead = c->bit(b_.field(Fld::ChrDead)).value_or(false);
    one.switched_on = c->bit(b_.field(Fld::ChrSwitchedOn));
    one.at = at;
    proto::Meter hp;
    std::array<float, 3> pos{};
    if (read_parts(gt, *c, hp, pos, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, false) == Parts::Read) {
      one.health = hp.cur == 0 ? 0 : hp.cur < hp.max ? 1 : 2;
      if (alone.pos) {
        one.distance = std::hypot(pos[0] - (*alone.pos)[0], pos[1] - (*alone.pos)[1], pos[2] - (*alone.pos)[2]);
      }
    }
  };
  const auto ask = [&](std::uint64_t handle, std::uint8_t how) {
    if (!is_handle(handle) || reader_.copies_left() < kFollowCopies) return;
    const auto [state, at] = look(handle);
    tell(handle, how, state, at);
  };
  std::uint64_t foe = 0, bar = 0;
  if (const auto hud = item_object(gt, Group::Ui, Item::Hud)) {
    if (const FieldLayout* bars = b_.field(Fld::BossBars)) {
      for (std::uint32_t k = 0; k < std::min<std::uint32_t>(bars->len, 3); ++k) {
        const std::size_t at = std::size_t{bars->at()} + std::size_t{k} * bars->stride;
        if (at + bars->stride > hud->bytes().size()) break;
        const auto h = ObjView(hud->bytes().subspan(at, bars->stride)).u64(b_.field(Fld::BarHandle)).value_or(0);
        if (foe == 0 && is_handle(h)) foe = bar = h;
        ask(h, BodySeen::kBar);
      }
    }
  }
  if (const WorldAlone::TalkRead talk = talk_record(gt); talk.speaker) ask(*talk.speaker, BodySeen::kTalk);
  std::array<std::uint64_t, kSummonedLooked> summoned{};
  for (std::size_t i = 0, there = summoned_at(gt, summoned); i < there && reader_.copies_left() >= kFollowCopies; ++i) {
    if (const auto stands = stands_at(gt, summoned[i])) {
      const bool of_set = is_handle(stands->handle) && set_of(stands->handle) == sets->summoned;
      tell(stands->handle, BodySeen::kSummoned, of_set ? BodySeen::kFound : BodySeen::kAnother, summoned[i]);
    }
  }
  // Those called to a fight: in the place that the bar names, or, with none, the one that the nearest stands in, for as
  // long as the job runs (whoever was met is asked for on, wherever the player goes). A snapshot looks only during a
  // great foe's fight.
  if (foe == 0 && asked_.n == 0) {
    const auto it = std::find_if(near_by.begin(), near_by.end(), [&](const auto& o) {
      return is_handle(o.handle) && (set_of(o.handle) < sets->first || set_of(o.handle) == sets->first + sets->count);
    });
    if (it != near_by.end()) foe = it->handle;
  }
  if (foe != 0 && (asked_.foe == 0 || asked_.foe >> 32 != foe >> 32 || set_of(asked_.foe) != set_of(foe))) {
    asked_ = Called{};
    asked_.foe = foe;
    asked_.wide = true;
  }
  if (bar != 0) {
    asked_.bar = bar;
  } else if (asked_.bar != 0) {
    ask(asked_.bar, BodySeen::kBar);
  }
  for (const auto& o : near_by) {
    if (o.has_type && o.type == proto::kChrTypeWhiteSummonNpc && set_of(o.handle) != sets->summoned) meet(asked_, o.handle);
  }
  for (std::size_t i = 0; i < asked_.n; ++i) {
    const bool elsewhere = asked_.who[i] >> 32 != asked_.foe >> 32;
    ask(asked_.who[i], elsewhere ? BodySeen::kCalledElsewhere : BodySeen::kCalled);
  }
  if (asked_.foe != 0 && reader_.copies_left() >= kFollowCopies) look_for_the_called(gt, asked_);
  // Those of the rows that the job names, near or not: the near list leaves an invader out while the invasion lasts
  // (round 71). Looked for from the nearest one's place on, and through all the open field; once met, asked for on.
  if (sought_.rows_n != 0) {
    const auto it = std::find_if(near_by.begin(), near_by.end(), [&](const auto& o) {
      return is_handle(o.handle) && !o.summoned &&
             (set_of(o.handle) < sets->first || set_of(o.handle) == sets->first + sets->count);
    });
    if (it != near_by.end() && (sought_.foe == 0 || set_of(sought_.foe) != set_of(it->handle) ||
                                (sought_.next == 0 && !sought_.all))) {
      if (set_of(sought_.foe) != set_of(it->handle)) sought_.next = 0;
      sought_.foe = it->handle;
    }
    if (alone.lock_on != 0) ask(alone.lock_on, BodySeen::kLocked);
    for (std::size_t i = 0; i < sought_.n; ++i) ask(sought_.who[i], BodySeen::kSought);
    if (sought_.foe != 0 && reader_.copies_left() >= kFollowCopies) look_for_the_called(gt, sought_);
    // And whoever of them stands in one of the small sets, each look anew.
    for (std::uint32_t set = sets->first; set < sets->first + sets->count; ++set) {
      const auto record = set_record(gt, set);
      const std::uint32_t n = record ? std::min<std::uint32_t>(record->len, kSummonedLooked) : 0;
      for (std::uint32_t k = 0; k < n && reader_.copies_left() >= kFollowCopies; ++k) {
        const auto at = reader_.copy<std::uint64_t>(gt, Group::World, record->slots + std::uint64_t{k} * sets->slot_step);
        if (!at || !plausible(*at)) continue;
        const auto stands = stands_at(gt, *at, true);
        if (!stands || !sought(sought_, *stands)) continue;
        const auto told = out.ones.begin() + static_cast<std::ptrdiff_t>(out.n);
        if (std::none_of(out.ones.begin(), told, [&](const BodySeen& o) {
              return o.handle == stands->handle && o.how == BodySeen::kSought && o.state == BodySeen::kFound;
            })) {
          tell(stands->handle, BodySeen::kSought, BodySeen::kFound, *at);
        }
      }
    }
  }
  // And the nearest, whom the list has given with their addresses.
  for (std::size_t i = 0; i < std::min<std::size_t>(near_by.size(), BodiesSeen::kNearAsked); ++i) {
    const std::uint32_t set = set_of(near_by[i].handle);
    if (!is_handle(near_by[i].handle) || near_by[i].summoned) continue;
    if ((set >= sets->first && set != sets->first + sets->count) || reader_.copies_left() < kFollowCopies) continue;
    ++out.of_near[set < sets->first ? 0 : 1][look(near_by[i].handle).first];
  }
}

}  // namespace en::gal
