// EldenNet's claims as a world-state provider (world.hpp).
#include "en/overlay/world.hpp"

#include "graceui.h"

namespace en::overlay {

namespace {

// A talk's own window, by the menus' open kinds or by its lines: nobody has seen yet what the kinds say of a question
// inside a talk.
bool talks_window(const proto::Ui& ui) noexcept {
  return ui.talk_window == true || ((ui.talk_question || ui.talk_list) && ui.menu_page != true);
}

}  // namespace

std::uint32_t world_flags(const WorldInputs& in) noexcept {
  std::uint32_t flags = 0;
  switch (in.where) {
    case WorldInputs::Where::Title: flags |= GRACEUI_WORLD_TITLE; break;
    case WorldInputs::Where::Loading: flags |= GRACEUI_WORLD_LOADING; break;
    case WorldInputs::Where::World:
      if (in.danger) flags |= GRACEUI_WORLD_DANGER;
      if (const proto::WorldSnapshot* s = in.latest;
          s != nullptr && s->ui.hud == proto::HudState::PopupMenu && !talks_window(s->ui)) {
        flags |= GRACEUI_WORLD_GAME_MENU;
      }
      break;
    case WorldInputs::Where::Starting:
    case WorldInputs::Where::Stopped: break;
  }
  if (in.multiplayer) flags |= GRACEUI_WORLD_MULTIPLAYER;
  if (in.anticheat) flags |= GRACEUI_WORLD_ANTI_CHEAT;
  return flags;
}

bool keys_live(const WorldInputs& in) noexcept {
  return in.where == WorldInputs::Where::World && !in.multiplayer && !in.anticheat && in.latest != nullptr &&
         in.latest->ui.hud == proto::HudState::Default;
}

}  // namespace en::overlay
