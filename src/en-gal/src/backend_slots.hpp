#pragma once
// ErBackend's internals shared by backend.cpp and readers.cpp: its scratch slots and its per-tick item states.
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <optional>
#include <span>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/roles.hpp"
#include "en/proto/snapshot.hpp"

namespace en::gal::slots {

// Preallocated copy buffers: one per item's object, then one per class reached through a pointer.
enum : std::size_t {
  kItems = 0,  // roles::kItemCount slots, one per item
  kPlayerData = roles::kItemCount,
  kSettings,
  kPlayer,
  kChr,
  kParts,
  kVitals,
  kMotion,
  kReaction,
  kGrip,
  kGripNode,
  kAnimation,
  kPopup,
  kView,
  kNode,
  kFmg,
  kFmgGroup,
  kParamTable,
  kParamRow,
  kRowData,
  kTaskGroup,
  kRenderChr,
  kRenderParts,
  kRenderMotion,
  kRenderFigure,
  kRenderPose,
  kRenderRig,
  kRenderCamera,
  kRenderView,
  kSummons,
  kTalkWorld,
  kTalkRecord,
  kSpeechA,
  kSpeechB,
  kSpeech,
  kHudLeads,
  kWindows,
  kWindow,
  kWindowList,
  kWindowQuestion,
  kWindowGoods,
  kGoodsCells,
  kWindowKinds,
  kKindsRow,
  kAmountDesk,
  kAmountBox,
  kAmount,
  kBag,
  kElement,  // one element of an array (layout_look)
  kCount
};

// An item this tick: its static not read yet, read, its object copied and checked, failed, or null.
enum : std::uint8_t { kUnread = 0, kStaticRead = 1, kObjectOk = 2, kObjectFailed = 3, kNull = 4 };

// The number of the characters' set that a handle names (layout.hpp's [chr_sets]).
constexpr std::uint32_t set_of(std::uint64_t handle) {
  return (static_cast<std::uint32_t>(handle) >> kHandleSlotBits) & ((1u << kHandleSetBits) - 1);
}

// Whether a body is called to a fight. By its type, where it was called to one great foe; the helpers of another kept an
// ordinary type all along, and there the team told: the white phantoms' from the call to the fall, theirs or the foe's,
// while the game had the body switched on. A helper beside his sign, not called yet, has that team and is switched off,
// and one sent home has a type of his own (Lodestar's rounds 51 and 53; 21 tapes, true of nobody else).
constexpr std::int64_t kTypeSentHome = 9, kTeamWhitePhantom = 2;
constexpr bool called_by(std::int64_t type, std::optional<std::int64_t> team, std::optional<bool> on) {
  if (type == proto::kChrTypeWhiteSummonNpc) return true;
  return type != kTypeSentHome && team == kTeamWhitePhantom && on == true;
}
// Of one who was called until the bar went, when no team tells any more: not sent home, and not switched off.
constexpr bool still_there(const proto::Chr& c) { return c.kind != kTypeSentHome && c.off != true; }

}  // namespace en::gal::slots

namespace en::gal {

using namespace slots;

// The backend's preallocated buffers: one object slot each of the largest copy size, the near list, the player set,
// a flag block and a string.
class ErBackend::Scratch {
 public:
  Scratch(std::uint32_t object_bytes, std::uint32_t list_bytes)
      : object_(std::max<std::uint32_t>(object_bytes, 64)),
        objects_(static_cast<std::size_t>(object_) * kCount),
        list_(std::max<std::uint32_t>(list_bytes, 64)),
        players_(4096),
        block_(kFlagBlockBytes),
        text_(512),
        refs_(4096) {}
  std::span<std::byte> slot(std::size_t i, std::uint32_t size) noexcept {
    return std::span<std::byte>(objects_).subspan(i * object_, std::min(size, object_));
  }
  std::span<std::byte> list() noexcept { return list_; }
  std::span<std::byte> players() noexcept { return players_; }
  std::span<std::byte> block() noexcept { return block_; }
  std::span<std::byte> text() noexcept { return text_; }
  std::span<std::byte> refs() noexcept { return refs_; }  // a stretch of a param table's row references

 private:
  std::uint32_t object_;
  std::vector<std::byte> objects_;
  std::vector<std::byte> list_;
  std::vector<std::byte> players_;
  std::vector<std::byte> block_;
  std::vector<std::byte> text_;
  std::vector<std::byte> refs_;
};

}  // namespace en::gal
