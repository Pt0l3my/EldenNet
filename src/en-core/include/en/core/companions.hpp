#pragma once
// The companions with no body (O242; docs/proposals/0016-companions-without-a-body.md): a persona who is present by a
// rule of its own file, `[presence]`, not by a character of the game. At a lit site of grace the rule stands for her
// there; with the Tarnished it is wherever they go. Such a one is one more character in the core's own copy of the
// snapshot, under a handle no game object can have, so that range, talk, hearing, memory and the lines a persona starts
// itself all read it as they read anyone; what has a body alone (a sighting, a fight, a name over a head, a look of the
// camera) passes it by, by `companion_of` or Subject::body.
//
// Silence is the safe side: a companion is there only at the stages its rule names, each of which counts as showing
// something of its own (PersonaStage::shows), so that it is inactive while its flags cannot be read; never in a region
// of `not_in`; never while its switch is off (behaviour.hpp); and never beside a body of its own. Pure.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "en/augur/types.hpp"
#include "en/core/behaviour.hpp"
#include "en/core/identity.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

// A game handle's upper half is a map block or a kind of object; no block stands in an area of 0xE1.
inline constexpr std::uint64_t kCompanionHandles = 0xE1DE'0000'0000'0000ull;
[[nodiscard]] constexpr proto::ChrHandle companion_handle(std::size_t persona) noexcept {
  return proto::ChrHandle{kCompanionHandles | (static_cast<std::uint64_t>(persona) & 0xFFFF'FFFFull)};
}
[[nodiscard]] constexpr std::optional<std::size_t> companion_of(proto::ChrHandle h) noexcept {
  if ((h.raw & 0xFFFF'FFFF'0000'0000ull) != kCompanionHandles) return std::nullopt;
  return static_cast<std::size_t>(h.raw & 0xFFFF'FFFFull);
}

using StageOf = std::function<std::size_t(std::size_t)>;  // a persona's active stage, by its index

// Whether the player lets this kind of companion speak (features.at_graces, features.in_doll).
[[nodiscard]] bool companion_on(Presence::By by, const Features& f) noexcept;

// Whom the Tarnished travels with now: every persona whose rule names its active stage, its switch on, outside the
// regions the rule leaves out; near a grace or not. In the pack's order.
[[nodiscard]] std::vector<augur::PersonaId> travelling(const Directory& cast, const StageOf& stage_of,
                                                       std::string_view region, const Features& f);

// Puts each of them who is there now into the snapshot's characters, after everyone the game has: one at a grace while a
// lit site is read near (Place::grace), one with the Tarnished always; none with the Tarnished dead or unread, and none
// who has a body among the characters. The farthest of a full list makes room.
void place_companions(proto::WorldSnapshot& s, const Directory& cast, std::span<const augur::PersonaId> with);

}  // namespace en::core
