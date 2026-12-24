#include "as_table.hpp"

namespace en::tools {

void as_table(proto::WorldSnapshot& s) {
  s.session.carries_role = s.session.carries_my_world = s.session.carries_lobby = false;
  s.session.role = proto::MultiplayRole::Unknown;
  s.session.is_my_world = false;
  s.session.lobby = proto::LobbyState::Unknown;
  s.ui.banner.reset();
  s.ui.popup_talk_id.reset();
  s.ui.talk_cam = false;
  s.ui.subtitles_on.reset();
  s.health.strikers_known = false;
  s.health.player_striker_known = s.player.has_value();
  // A scenario's kill says who struck last; the table has who felled one, a field of its own.
  if (s.player && s.player->dead && !s.player->felled_by) s.player->felled_by = s.player->last_hit_by;
  for (proto::Chr& c : s.chars) {
    if (c.dead && !c.felled_by) c.felled_by = c.last_hit_by;
    c.last_hit_by.reset();
    c.recv_dmg_type = 0;
  }
}

}  // namespace en::tools
