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
  // A question inside a talk has the same state: our box must get the keys, or nobody can answer it in words (O286).
  s.ui.talk_window = true;
  CHECK(world_flags(in) == 0);
  s.ui.talk_window = false;
  CHECK(world_flags(in) == GRACEUI_WORLD_GAME_MENU);
  s.ui.talk_question = en::proto::Ui::Lines{2, 0};  // by its lines, whatever the menus say of it
  CHECK(world_flags(in) == 0);
  s.ui.menu_page = true;  // the map's own question is none of a talk's
  CHECK(world_flags(in) == GRACEUI_WORLD_GAME_MENU);
  in.where = Where::Title;  // at the title neither is claimed, whatever the last world showed
  in.danger = true;
  CHECK(world_flags(in) == GRACEUI_WORLD_TITLE);
}

TEST_CASE("world: the talk and skip keys are EldenNet's in a world with the HUD up, and the game's anywhere else") {
  en::proto::WorldSnapshot s;
  s.ui.hud = en::proto::HudState::Default;
  WorldInputs in{Where::World, false, false, false, &s};
  CHECK(keys_live(in));
  in.danger = true;  // the key still answers: the engine says why the box stays shut
  CHECK(keys_live(in));
  in.danger = false;
  // Its own menu, an NPC's menu, the map, a filmed scene, or a HUD that was not read: the game's.
  for (const auto hud : {en::proto::HudState::ShowAll, en::proto::HudState::PopupMenu, en::proto::HudState::HideAll,
                         en::proto::HudState::Unknown}) {
    s.ui.hud = hud;
    CHECK_FALSE(keys_live(in));
  }
  s.ui.hud = en::proto::HudState::Default;
  for (const Where w : {Where::Starting, Where::Title, Where::Loading, Where::Stopped}) {
    in.where = w;  // where a character is named, among them, whatever the last world's HUD was
    CHECK_FALSE(keys_live(in));
  }
  in.where = Where::World;
  in.multiplayer = true;
  CHECK_FALSE(keys_live(in));
  in.multiplayer = false;
  in.anticheat = true;
  CHECK_FALSE(keys_live(in));
  in.anticheat = false;
  in.latest = nullptr;
  CHECK_FALSE(keys_live(in));
}
