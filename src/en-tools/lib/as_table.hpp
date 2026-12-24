#pragma once

// A scenario played with what EldenNet's own table of the game gives (`table shipped`, scn --as-table): a field that
// the table has no place for yet reads in the game as absent, and the scenarios, which fill every field, would never
// show what the core makes of that. kNotGiven names those fields as `lint --needs` does ("runs without"); a test holds
// the two lists to each other, so a field confirmed later is given here too.
#include <array>
#include <string_view>

#include "en/proto/snapshot.hpp"

namespace en::tools {

inline constexpr std::array<std::string_view, 13> kNotGiven{
    "player_data.multiplay_role", "player_data.is_my_world",   "session.lobby_state",     "character.last_hit_by",
    "reaction.recv_dmg_type",     "save_data.settings",        "settings.show_subtitles", "game_state.talk_cam_id",
    "hud.banner_id",              "menus.popup",               "popup.talk_id",           "field_area.place_id",
    "view.aspect"};

// The snapshot as the reader would give it with that table. Who struck the Tarnished stays (the game's record of a
// talk names them), and so does the place, which the game's tables of places tell without its number's field. A talk of
// the game's own is told by the same record, which names the speaker, and not by the pop-up.
void as_table(proto::WorldSnapshot& s);

}  // namespace en::tools
