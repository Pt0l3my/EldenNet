#pragma once
// EldenNet as a world-state provider (GraceUI D78, D143; part 12): the claims it makes to GraceUI, from what v0.1 knows,
// replaced whole whenever they change. GraceUI combines every provider's claims; danger and loading end any input holder
// at once (GraceUI's invariant 9), a game menu keeps `request_input` at not now, and an anti-cheat finding closes the
// browser view for the session (GraceUI D81). Portable and pure: graceui.h's flags are plain C.
//
// What it knows, and one stand-in until its later part:
// - title and loading: en-core's lifecycle phase (ARCH §9);
// - multiplayer: the pause badge is up, or the gate closed for a reason of the session (ARCH §5.1, §5.4);
// - anti-cheat: the Safety state's check or T10's (C14);
// - danger: en-core's word on it (Conversation::danger), in a world: the player down, a boss, locked on, in a fight or
//   struck a moment ago. A hostile that is only near is no danger here, though it keeps the chat box shut (NPC §5.4);
// - a game menu: a STAND-IN until NPC §5.8's menu read: in a world, the HUD in its pop-up menu state. A question inside
//   a talk has that state too and is no such menu: our chat box takes the keys there, for the player answers it in their
//   own words (O286). Under a talk's list the HUD has another state. The game's own text entry is not read in v0.1.
#include <cstdint>

#include "en/proto/snapshot.hpp"

namespace en::overlay {

struct WorldInputs {
  enum class Where : std::uint8_t { Starting, Title, Loading, World, Stopped };
  Where where = Where::Starting;  // Stopped: at a banner (L1)
  bool multiplayer = false;
  bool anticheat = false;
  bool danger = false;     // Conversation::danger
  const proto::WorldSnapshot* latest = nullptr;  // the newest snapshot, if one has arrived
};

// The claims, as GRACEUI_WORLD_* flags.
[[nodiscard]] std::uint32_t world_flags(const WorldInputs& in) noexcept;

// Whether EldenNet's own hotkeys (talk, skip) are its own now, or the game's (WHY§706, WHY§1816): its own only in a
// world played alone with the HUD up, where a talk can be. At the title, where a character is named, over a loading
// screen and in the game's own menus, the map and a shop, the player types or steers with the same keys, so there they
// are paused (GraceUI's set_hotkey_enabled, D280) and reach the game.
[[nodiscard]] bool keys_live(const WorldInputs& in) noexcept;

}  // namespace en::overlay
