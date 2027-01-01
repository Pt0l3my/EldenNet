// ErBackend's reader of what the player carries (O285's note of 2027-01-01; proposal 0024 §11; backend.hpp's ask_wares):
// the list behind the player's sheet by the layout's [wares.own], asked for and told as a shop's goods are (wares.cpp),
// for a screen that shows the player what they have to sell. Pure reads, no game function called, nothing allocated,
// nothing sold.
//
// The list is believed only whole: the sheet says how many of its places hold a thing, and as many must have been met,
// with the same head before and after. So a list read at the wrong place, or while the game was changing it, is none.
// What stands there where nothing is worn or held (the layout's bare numbers) is no thing of theirs.
#include <algorithm>
#include <array>
#include <cstring>

#include "backend_slots.hpp"
#include "en/gal/backend.hpp"

namespace en::gal {

using proto::GameThread;
using proto::Group;
using proto::ItemKind;
using proto::OwnMiss;
using proto::OwnThing;
using proto::WaresTold;
using roles::Cls;
using roles::Fld;
using roles::Item;
using namespace slots;

namespace {

constexpr std::uint32_t kPiece = 0x1000;      // bytes of the list in one copy, at most
constexpr std::uint32_t kAfterOwn = 16;       // copies for the sheet, the head once more, and the end's own
constexpr std::uint32_t kLeft = 32u << 10;    // bytes of a reading's that stay for whatever comes after
constexpr std::uint32_t kSheetBytes = 4096;   // the way to the sheet, and the sheet
constexpr std::uint8_t kTries = 3;            // readings of the whole list

std::uint32_t word_at(std::span<const std::byte> bytes, std::size_t at) noexcept {
  std::uint32_t v = 0;
  std::memcpy(&v, bytes.data() + at, sizeof v);
  return v;
}

}  // namespace

bool ErBackend::knows_own() const noexcept {
  const auto& wares = d_.layout().wares();
  return wares && wares->own.has_value();
}

// The places from wares_at_ on. `whole`: the last one was read, and the list is what its head says.
OwnMiss ErBackend::own_places(const GameThread& gt, bool& whole) {
  const WaresLayout::Own& of = *d_.layout().wares()->own;
  const auto save = main_player_ != 0 ? item_object(gt, Group::Player, Item::SaveData) : std::nullopt;
  const std::uint64_t sheet_at = save ? save->ptr(b_.field(Fld::SavePlayerData)).value_or(0) : 0;
  if (sheet_at == 0) return main_player_ == 0 ? OwnMiss::NoPlayer : OwnMiss::Unread;
  const std::uint32_t from = std::min({of.list, of.len, of.used});
  std::array<std::byte, WaresLayout::kOwnHead> room{};
  const auto head_now = [&]() -> std::optional<OwnHead> {
    const std::span<std::byte> bytes = std::span(room).first(std::max({of.list + 8, of.len + 4, of.used + 4}) - from);
    if (!reader_.copy_into(gt, Group::Player, sheet_at + from, bytes, 4)) return std::nullopt;
    OwnHead h;
    std::memcpy(&h.at, bytes.data() + (of.list - from), sizeof h.at);
    h.len = word_at(bytes, of.len - from);
    h.used = word_at(bytes, of.used - from);
    return h;
  };
  if (!wares_begun_) {
    const auto head = head_now();
    if (!head) return OwnMiss::Unread;
    if (head->len == 0 || head->len > WaresLayout::kOwnMost || head->used > head->len || head->at % 8 != 0 ||
        head->at < kLowestAddress || head->at >= kAddressEnd - std::uint64_t{head->len} * of.step) {
      return OwnMiss::Odd;
    }
    own_head_ = *head;
    own_used_ = 0;
    own_.clear();
    wares_at_ = 0;
    wares_begun_ = true;
  }
  std::array<std::byte, kPiece> piece{};
  while (wares_at_ < own_head_.len) {
    const std::uint32_t n = std::min(kPiece / of.step, own_head_.len - wares_at_);
    const std::span<std::byte> bytes = std::span(piece).first(std::size_t{n} * of.step);
    if (!room_for(1 + kAfterOwn) || reader_.bytes_left() < bytes.size() + kLeft) return OwnMiss::None;
    if (!reader_.copy_into(gt, Group::Player, own_head_.at + std::uint64_t{wares_at_} * of.step, bytes, 4)) {
      return OwnMiss::Unread;
    }
    for (std::uint32_t i = 0; i < n; ++i) {
      const std::size_t at = std::size_t{i} * of.step;
      const std::uint32_t thing = word_at(bytes, at + of.thing), many = word_at(bytes, at + of.many);
      if (thing == 0 || thing == 0xFFFF'FFFFu) continue;
      ++own_used_;
      const auto kind = std::ranges::find(of.kinds, thing >> 28);
      if (kind == of.kinds.end() || many == 0 || many > proto::kOwnMany) continue;  // no kind that can be sold
      const OwnThing own{{static_cast<ItemKind>(kind - of.kinds.begin()), thing & 0x0FFF'FFFFu}, word_at(bytes, at + of.one),
                         many, std::nullopt};
      const auto& gear = d_.layout().gear();
      if (gear && (own.ware.kind == ItemKind::Weapon || own.ware.kind == ItemKind::Armour) &&
          std::ranges::find(gear->bare, own.ware.number) != gear->bare.end()) {
        continue;
      }
      if (own_.size() < own_.capacity()) own_.push_back(own);
    }
    wares_at_ += n;
  }
  const auto head = head_now();
  if (!head) return OwnMiss::Unread;
  if (*head != own_head_ || own_used_ != own_head_.used) return OwnMiss::Uncounted;
  const auto sheet = object(gt, Group::Player, Cls::PlayerData, sheet_at, kPlayerData);
  if (!sheet) return OwnMiss::Unread;
  mark_worn(*sheet);
  whole = true;
  return OwnMiss::None;
}

// By the gear's numbers, each of its own kind. Where two of theirs have the number, nobody says which one it is.
void ErBackend::mark_worn(const ObjView& sheet) {
  const auto& gear = d_.layout().gear();
  for (OwnThing& o : own_) {
    const bool never = o.ware.kind == ItemKind::Goods || o.ware.kind == ItemKind::Ash;
    o.worn = never || gear ? std::optional(false) : std::nullopt;
  }
  if (!gear) return;
  const auto mark = [&](const std::vector<std::uint32_t>& places, ItemKind kind) {
    for (const std::uint32_t place : places) {
      const proto::WareThing worn{kind, gear_at(sheet, place)};
      if (worn.number == 0) continue;
      const auto alike = std::ranges::count(own_, worn, &OwnThing::ware);
      for (OwnThing& o : own_) {
        if (o.ware == worn) o.worn = alike == 1 ? std::optional(true) : std::nullopt;
      }
    }
  };
  for (const auto* const places : {&gear->left, &gear->right, &gear->ammo}) mark(*places, ItemKind::Weapon);
  mark(gear->armour, ItemKind::Armour);
  mark(gear->talismans, ItemKind::Talisman);
}

void ErBackend::read_own(const GameThread& gt) {
  const auto over = [&](OwnMiss miss) {
    WaresTold& t = tell_ware(WaresTold::What::End);
    t.got = miss == OwnMiss::None ? WaresTold::Got::Read : WaresTold::Got::Unread;
    t.row = wares_told_all_;
    t.number = static_cast<std::uint32_t>(miss);
    wares_busy_ = false;
  };
  const auto& layout = d_.layout().wares();
  if (!layout || !layout->own || !book_.live(Group::Player)) return over(OwnMiss::NoLayout);
  if (!ok(Group::Player)) return;
  if (!wares_begun_) own_whole_ = false;
  if (!own_whole_) {
    if (!room_for(kAfterOwn + 1) || reader_.bytes_left() < kSheetBytes + kLeft) return;
    const OwnMiss miss = own_places(gt, own_whole_);
    if (miss != OwnMiss::None) {
      wares_begun_ = false;  // the next reading begins anew
      if (miss == OwnMiss::NoPlayer || miss == OwnMiss::Odd || ++wares_tries_ == kTries) over(miss);
      return;
    }
    if (!own_whole_) return;
  }
  while (wares_told_n_ < kWaresTick) {
    if (wares_told_all_ == own_.size()) return over(OwnMiss::None);
    WaresTold& t = tell_ware(WaresTold::What::Own);
    t.got = WaresTold::Got::Read;
    t.row = wares_told_all_;
    while (wares_told_all_ < own_.size() && put_own(t, own_[wares_told_all_])) ++wares_told_all_;
  }
}

}  // namespace en::gal
