// The foes watch's look (en/gal/foes.hpp; the thirty-sixth read round): where the HUD's object, or an object one
// word behind it, names a character near by. Guarded copies only, on the reader's thread, within a tick's budget of
// its own; a copy that is refused ends that part and is nobody's fault (no group is charged). The build's table
// places nothing here but the HUD's static: every offset told is a lead of the round's.
#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"
#include "en/gal/foes.hpp"
#include "en/gal/lodestar_trial.hpp"

namespace en::gal {
namespace {

using proto::GameThread;
using proto::Group;
using roles::Cls;
using roles::Fld;
using roles::Item;
using namespace slots;

constexpr std::uint16_t kSelf = 0xFFFF;

// A value to look for, and which of the characters near it names (kSelf: the main player).
struct Target {
  std::uint64_t key = 0;
  std::uint16_t one = 0;
};

// The targets of one kind, sorted by value once filled.
struct Targets {
  std::array<Target, kWalkMost + 1> rows{};
  std::size_t n = 0;
  std::uint64_t least = ~std::uint64_t{0};
  std::uint64_t most = 0;

  void add(std::uint64_t key, std::uint16_t one) noexcept {
    if (n >= rows.size()) return;
    rows[n++] = Target{key, one};
    least = std::min(least, key);
    most = std::max(most, key);
  }
  void sort() noexcept {
    std::sort(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(n),
              [](const Target& a, const Target& b) { return a.key < b.key; });
  }
  // Which character a value names; nothing where it names none.
  [[nodiscard]] std::optional<std::uint16_t> find(std::uint64_t key) const noexcept {
    if (n == 0 || key < least || key > most) return std::nullopt;
    const auto end = rows.begin() + static_cast<std::ptrdiff_t>(n);
    const auto it =
        std::lower_bound(rows.begin(), end, key, [](const Target& t, std::uint64_t k) { return t.key < k; });
    return it != end && it->key == key ? std::optional<std::uint16_t>(it->one) : std::nullopt;
  }
};

template <class T>
[[nodiscard]] T word_at(std::span<const std::byte> bytes, std::size_t off) noexcept {
  T v{};
  std::memcpy(&v, bytes.data() + off, sizeof v);
  return v;
}

// An address an object could lie at.
[[nodiscard]] bool plausible(std::uint64_t a) noexcept {
  return a >= 0x10000 && a % 8 == 0 && a < 0x0000'8000'0000'0000ull;
}

}  // namespace

void ErBackend::foes_look(const GameThread& gt, const WorldAlone& world, std::span<const std::uint64_t> watched,
                          FoesLook& out) {
  static_assert(FoesLook::kVitals >= WorldAlone::kNearOnes);
  out = FoesLook{};
  const auto hud_static = d_.address(Item::Hud);
  out.asked = hud_static.has_value();
  if (inert_ || !out.asked) return;
  reader_.begin_tick();
  if (foes_bytes_.empty()) foes_bytes_.resize(FoesLook::kHeadBytes + FoesLook::kChildBytes);
  const std::span<std::byte> head_room = std::span<std::byte>(foes_bytes_).first(FoesLook::kHeadBytes);
  const std::span<std::byte> child_room = std::span<std::byte>(foes_bytes_).subspan(FoesLook::kHeadBytes);

  // The characters near, by what a word could name them by. One whose handle was not read is left out: the caller
  // tells one character from another by it.
  Targets handles, addresses, entities;
  const std::size_t ones = std::min<std::size_t>(world.near_one_n, WorldAlone::kNearOnes);
  for (std::size_t i = 0; i < ones; ++i) {
    const WorldAlone::NearOne& one = world.near_ones[i];
    if (one.handle == 0 || one.handle == ~std::uint64_t{0}) continue;
    const auto index = static_cast<std::uint16_t>(i);
    handles.add(one.handle, index);
    if (one.at != 0) addresses.add(one.at, index);
    if (one.entity >= FoesLook::kEntityLeast) entities.add(one.entity, index);
  }
  if (self_handle_seen_ != 0 && self_handle_seen_ != ~std::uint64_t{0}) handles.add(self_handle_seen_, kSelf);
  if (self_at_seen_ != 0) addresses.add(self_at_seen_, kSelf);
  handles.sort();
  addresses.sort();
  entities.sort();

  // A character's health, by its parts, read once a look for each one asked about.
  const bool has_hp = b_.size_of(Cls::Character) != 0 && b_.field(Fld::ChrParts) != nullptr &&
                      b_.size_of(Cls::Parts) != 0 && b_.field(Fld::PartsVitals) != nullptr &&
                      b_.size_of(Cls::Vitals) != 0 && b_.field(Fld::Hp) != nullptr && b_.field(Fld::MaxHp) != nullptr;
  struct Health {
    std::uint8_t state = 0;  // 0: not asked yet; 1: read; 2: not read
    std::uint32_t hp = 0;
    std::uint32_t most = 0;
  };
  std::array<Health, WorldAlone::kNearOnes> health{};
  const auto health_of = [&](std::size_t i) -> const Health& {
    Health& h = health[i];
    if (h.state != 0) return h;
    h.state = 2;
    if (!has_hp || world.near_ones[i].at == 0) return h;
    const auto chr = object(gt, Group::World, Cls::Character, world.near_ones[i].at, kChr, nullptr, false);
    const std::uint64_t parts_at = chr ? chr->ptr(b_.field(Fld::ChrParts)).value_or(0) : 0;
    const auto parts = parts_at != 0 ? object(gt, Group::World, Cls::Parts, parts_at, kParts, nullptr, false)
                                     : std::nullopt;
    const std::uint64_t vitals_at = parts ? parts->ptr(b_.field(Fld::PartsVitals)).value_or(0) : 0;
    const auto vitals = vitals_at != 0 ? object(gt, Group::World, Cls::Vitals, vitals_at, kVitals, nullptr, false)
                                       : std::nullopt;
    if (!vitals) return h;
    const auto now = vitals->integer(b_.field(Fld::Hp));
    const auto most = vitals->integer(b_.field(Fld::MaxHp));
    if (!now || !most || *now < 0 || *most < 0 || *now > 0xFFFF'FFFF || *most > 0xFFFF'FFFF) return h;
    h.state = 1;
    h.hp = static_cast<std::uint32_t>(*now);
    h.most = static_cast<std::uint32_t>(*most);
    return h;
  };

  // The characters the caller holds an episode open for: near or not, and their health.
  for (std::size_t k = 0; k < watched.size() && out.watched_n < FoesLook::kWatched; ++k) {
    FoesLook::Watched& w = out.watched[out.watched_n++];
    w.handle = watched[k];
    const auto one = handles.find(watched[k]);
    if (!one || *one == kSelf) continue;
    w.nearby = true;
    w.dead = world.near_ones[*one].dead;
    const Health& h = health_of(*one);
    w.hp_read = h.state == 1;
    w.hp = h.hp;
  }

  // The HUD's object by its static: a null instance is no fault (the title, a load).
  const auto inst = reader_.copy<std::uint64_t>(gt, Group::Ui, *hud_static);
  if (!inst || !plausible(*inst)) return;
  // Its head, in copies of kChunk until one is refused; a refused one is tried again in sixteenths, so that an
  // object that ends before the page does is still read to the page's end.
  std::size_t head = 0;
  while (head < FoesLook::kHeadBytes && !reader_.spent()) {
    if (reader_.copy_into(gt, Group::Ui, *inst + head, head_room.subspan(head, FoesLook::kChunk), 8)) {
      head += FoesLook::kChunk;
      continue;
    }
    const std::size_t piece = FoesLook::kChunk / 16;
    for (std::size_t k = 0; k < 16 && !reader_.spent(); ++k) {
      if (!reader_.copy_into(gt, Group::Ui, *inst + head, head_room.subspan(head, piece), 8)) break;
      head += piece;
    }
    break;
  }
  if (head == 0) return;
  out.read = true;
  out.head_bytes = static_cast<std::uint32_t>(head);
  // The great foes' bars that are up, by the table's own place for them. Whose bar it is need not be near: round 53's
  // great foe of the open field, and all who were called to that fight, were on the near list in no look of it.
  const FieldLayout* const bars = b_.field(Fld::BossBars);
  if (const FieldLayout* const holder = b_.field(Fld::BarHandle); bars != nullptr && holder != nullptr) {
    for (std::uint32_t k = 0; k < std::min<std::uint32_t>(bars->len, 3); ++k) {
      const std::size_t at = std::size_t{bars->off} + std::size_t{k} * bars->stride + holder->off;
      if (at + 8 > head) break;
      const std::uint64_t handle = word_at<std::uint64_t>(head_room, at);
      if (handle != 0 && handle != ~std::uint64_t{0}) ++out.bars;
    }
  }

  const auto note = [&](std::uint8_t kind, std::uint16_t one, std::span<const std::byte> obj, std::int32_t behind,
                        std::size_t off) {
    if (one == kSelf) {
      ++out.self_hits;
      return;
    }
    if (out.hit_n >= FoesLook::kHits) {
      ++out.more;
      return;
    }
    const WorldAlone::NearOne& who = world.near_ones[one];
    FoesLook::Hit& h = out.hits[out.hit_n++];
    h.behind = behind;
    h.at = static_cast<std::uint32_t>(off);
    h.kind = kind;
    h.handle = who.handle;
    h.entity = who.entity;
    h.param = who.param;
    h.dead = who.dead;
    const Health& hp = health_of(one);
    h.hp_read = hp.state == 1;
    h.hp = hp.hp;
    h.hp_max = hp.most;
    // The words around it: kWords of them, from 0x40 before the hit.
    for (std::size_t i = 0; i < FoesLook::kWords; ++i) {
      const std::size_t at = off + 4 * i;
      if (at < 0x40 || at - 0x40 + 4 > obj.size()) continue;
      h.words[i] = word_at<std::uint32_t>(obj, at - 0x40);
      h.words_have |= std::uint32_t{1} << i;
    }
  };
  const auto search = [&](std::span<const std::byte> obj, std::int32_t behind) {
    for (std::size_t off = 0; off + 4 <= obj.size(); off += 4) {
      if (const std::uint32_t narrow = word_at<std::uint32_t>(obj, off); narrow >= FoesLook::kEntityLeast) {
        if (const auto one = entities.find(narrow)) note(FoesLook::kEntity, *one, obj, behind, off);
      }
      if (off + 8 > obj.size()) continue;
      const std::uint64_t wide = word_at<std::uint64_t>(obj, off);
      if (wide == 0) continue;
      if (const auto one = handles.find(wide)) note(FoesLook::kHandle, *one, obj, behind, off);
      if (off % 8 != 0) continue;
      if (const auto one = addresses.find(wide)) note(FoesLook::kAddress, *one, obj, behind, off);
    }
  };
  const std::span<const std::byte> head_bytes = head_room.first(head);
  search(head_bytes, -1);

  // The objects one word behind the head: each once, by the first word that names it. Not the head itself, not the
  // game's own image (an object's table of methods, a constant), and not a character near by (that word is a hit
  // already, and the character's own fields would name it again).
  const std::uint64_t image = d_.image().image_base;
  const std::uint64_t image_end = image + d_.image().size_of_image;
  std::array<std::uint64_t, FoesLook::kChildren> seen{};
  std::size_t seen_n = 0;
  for (std::size_t off = 0; off + 8 <= head && !reader_.spent(); off += 8) {
    const std::uint64_t at = word_at<std::uint64_t>(head_bytes, off);
    if (!plausible(at) || (at >= *inst && at < *inst + head) || (at >= image && at < image_end)) continue;
    if (addresses.find(at)) continue;
    const auto end = seen.begin() + static_cast<std::ptrdiff_t>(seen_n);
    if (std::find(seen.begin(), end, at) != end) continue;
    if (seen_n >= FoesLook::kChildren) {
      ++out.children_more;
      continue;
    }
    seen[seen_n++] = at;
    std::size_t have = 0;
    if (reader_.copy_into(gt, Group::Ui, at, child_room, 8)) {
      have = FoesLook::kChildBytes;
    } else if (reader_.copy_into(gt, Group::Ui, at, child_room.first(FoesLook::kChildBytes / 4), 8)) {
      have = FoesLook::kChildBytes / 4;
    }
    if (have == 0) continue;
    ++out.children;
    search(child_room.first(have), static_cast<std::int32_t>(off));
  }

  // Every near character's dead bit beside its health.
  for (std::size_t i = 0; i < ones && !reader_.spent(); ++i) {
    const WorldAlone::NearOne& one = world.near_ones[i];
    if (one.handle == 0 || one.handle == ~std::uint64_t{0}) continue;
    const Health& h = health_of(i);
    if (h.state != 1 || h.most == 0) continue;
    if (out.vital_n < FoesLook::kVitals) out.vitals[out.vital_n++] = {one.handle, one.entity, one.param, h.hp};
    ++out.dead_health[(one.dead ? 2u : 0u) + (h.hp != 0 ? 1u : 0u)];
    if (one.dead == (h.hp == 0) || out.odd_n >= FoesLook::kOdd) continue;
    FoesLook::Odd& odd = out.odd[out.odd_n++];
    odd.handle = one.handle;
    odd.entity = one.entity;
    odd.param = one.param;
    odd.dead = one.dead;
    odd.hp = h.hp;
    odd.hp_max = h.most;
    if (one.distance >= 0.0f) {
      odd.dist_dm = static_cast<std::uint16_t>(std::min(one.distance * 10.0f, FoesLook::kNoDistance - 1.0f));
    }
  }

  // The text rule, the tape's own, before a hit's words leave this call: runs of text, the main player's name and
  // the account's number are zeroed in them, and the hit says which words went. The rule spares one field, as it
  // spares the tape's named ones (Engine's K81): the hit's own word, which is a near character's handle, address or
  // entity number and no text (the name and the account's number are taken out of it all the same). The name is
  // read here, for this look alone, by the save data's word to the sheet; where it is not there, no hit keeps a
  // word (fail closed).
  out.words_guarded = true;
  if (out.hit_n == 0) return;
  std::array<char16_t, 64> units{};
  std::size_t name_n = 0;
  if (d_.address(Item::SaveData).has_value() && b_.field(Fld::SavePlayerData) != nullptr &&
      b_.size_of(Cls::PlayerData) != 0 && b_.field(Fld::Name) != nullptr) {
    if (const auto save = item_object(gt, Group::Player, Item::SaveData, false)) {
      const std::uint64_t sheet_at = save->ptr(b_.field(Fld::SavePlayerData)).value_or(0);
      if (sheet_at != 0 && sheet_at % 8 == 0) {
        if (const auto sheet = object(gt, Group::Player, Cls::PlayerData, sheet_at, kPlayerData, nullptr, false)) {
          const auto len = sheet->utf16(b_.field(Fld::Name), units);
          if (len && *len >= 1 && *len <= 16) name_n = *len;
        }
      }
    }
  }
  if (name_n == 0) {
    out.words_guarded = false;
    for (std::uint32_t i = 0; i < out.hit_n; ++i) {
      out.hits[i].words.fill(0);
      out.hits[i].words_have = 0;
    }
    return;
  }
  using lodestar::TapeSeek;
  const std::span<const char16_t> name(units.data(), name_n);
  std::vector<TapeSeek::Run> runs;
  TapeSeek::Spare spare;
  TapeSeek::Accounts accounts;
  accounts.n = std::min(foes_account_n_, accounts.low.size());
  std::copy_n(foes_accounts_.begin(), accounts.n, accounts.low.begin());
  for (std::uint32_t i = 0; i < out.hit_n; ++i) {
    FoesLook::Hit& h = out.hits[i];
    std::array<std::byte, 4 * FoesLook::kWords> bytes{};
    std::memcpy(bytes.data(), h.words.data(), bytes.size());
    const std::array<std::uint32_t, FoesLook::kWords> before = h.words;
    // The hit's own word stands 0x40 into its words: eight bytes of a handle or an address, four of an entity number.
    const std::array<TapeSeek::Keep, 1> own = {TapeSeek::Keep{0, 0x40, h.kind == FoesLook::kEntity ? 4u : 8u}};
    spare.fields = own;
    const TapeSeek::Scrubbed took = TapeSeek::scrub(bytes, name, runs, &accounts, &spare);
    std::memcpy(h.words.data(), bytes.data(), bytes.size());
    for (std::size_t w = 0; w < FoesLook::kWords; ++w) {
      if (h.words[w] != before[w]) h.words_out |= std::uint32_t{1} << w;
    }
    out.words_text += took.wide + took.narrow + took.more;
    out.words_name += took.name;
    out.words_account += took.account + took.account_low;
  }
  foes_account_n_ = std::min(accounts.n, foes_accounts_.size());
  std::copy_n(accounts.low.begin(), foes_account_n_, foes_accounts_.begin());
  units.fill(u'\0');  // nothing of the letters stays on this thread's stack
}

}  // namespace en::gal
