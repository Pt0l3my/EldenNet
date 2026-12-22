// EldenNet's claims as a world-state provider (world.hpp).
#include <doctest.h>

#include "en/overlay/world.hpp"
#include "graceui.h"

using namespace en::overlay;
using Where = WorldInputs::Where;

TEST_CASE("world: the title, loading, multiplayer and anti-cheat claims") {
  CHECK(world_flags(WorldInputs{Where::Starting}) == 0);
  CHECK(world_flags(WorldInputs{Where::Stopped}) == 0);
  CHECK(world_flags(WorldInputs{Where::Title}) == GRACEUI_WORLD_TITLE);
  CHECK(world_flags(WorldInputs{Where::Loading}) == GRACEUI_WORLD_LOADING);
  CHECK(world_flags(WorldInputs{Where::World}) == 0);  // no snapshot yet: nothing claimed
  WorldInputs in{Where::World, true, true, false, nullptr};
  CHECK(world_flags(in) == (GRACEUI_WORLD_MULTIPLAYER | GRACEUI_WORLD_ANTI_CHEAT));
  in.where = Where::Stopped;
  CHECK(world_flags(in) == (GRACEUI_WORLD_MULTIPLAYER | GRACEUI_WORLD_ANTI_CHEAT));
}

TEST_CASE("world: the core's danger and the game menu's stand-in, in a world only") {
  en::proto::WorldSnapshot s;
  WorldInputs in{Where::World, false, false, false, &s};
  CHECK(world_flags(in) == 0);
  in.danger = true;
  CHECK(world_flags(in) == GRACEUI_WORLD_DANGER);
  s.ui.hud = en::proto::HudState::PopupMenu;
  CHECK(world_flags(in) == (GRACEUI_WORLD_DANGER | GRACEUI_WORLD_GAME_MENU));
  in.danger = false;
  CHECK(world_flags(in) == GRACEUI_WORLD_GAME_MENU);
  in.where = Where::Title;  // at the title neither is claimed, whatever the last world showed
  in.danger = true;
  CHECK(world_flags(in) == GRACEUI_WORLD_TITLE);
}
