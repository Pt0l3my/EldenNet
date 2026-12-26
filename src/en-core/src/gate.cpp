// The offline and multiplayer gate (gate.hpp; ARCH §5.1).
#include "en/core/gate.hpp"

namespace en::core {

const char* to_string(Unclean why) noexcept {
  switch (why) {
    case Unclean::None:
      return "none";
    case Unclean::Gap:
      return "gap";
    case Unclean::SessionFailed:
      return "session_failed";
    case Unclean::AntiCheat:
      return "anticheat";
    case Unclean::CoopMod:
      return "coop_mod";
    case Unclean::NotSolo:
      return "not_solo";
    case Unclean::Lobby:
      return "lobby";
    case Unclean::Loading:
      return "loading";
    case Unclean::Unread:
      return "unread";
  }
  return "unknown";
}

namespace {

// Every clause of ARCH §5.1's predicate but the gap's, in the same order.
Verdict judge_rest(const proto::WorldSnapshot& s, bool session_failed) noexcept {
  using proto::LobbyState;
  using proto::MultiplayRole;
  const proto::GroupState session = s.health.of(proto::Group::Session).state;
  // At the title a table without the lobby's state has nothing yet to test the group by: what would tell it is made
  // when a save is loaded. The title is then judged by the screen, as such a table's title always is (O230); a world is
  // never clean before the group has passed.
  const bool waits = session == proto::GroupState::Untested && !s.life.main_player && !s.session.carries_lobby;
  if (session_failed || session == proto::GroupState::Tripped) return {false, Unclean::SessionFailed};
  if (s.session.anticheat) return {false, Unclean::AntiCheat};
  if (s.session.ersc_loaded) return {false, Unclean::CoopMod};
  if (session != proto::GroupState::Ok && !waits) return {false, Unclean::Unread};
  // Each of the three counts where the game's table carries it, and must then read as solo (O230).
  const bool lobby_ok = !s.session.carries_lobby || s.session.lobby == LobbyState::None;
  const bool in_world = s.life.main_player;
  if (in_world) {
    const bool role_ok = !s.session.carries_role || s.session.role == MultiplayRole::Host;
    const bool world_ok = !s.session.carries_my_world || s.session.is_my_world;
    if (role_ok && world_ok && lobby_ok && s.session.player_set_len == 0) return {false, Unclean::Unread};
    const bool solo_world = role_ok && world_ok && lobby_ok && s.session.player_set_len == 1;
    return solo_world ? Verdict{true, Unclean::None} : Verdict{false, Unclean::NotSolo};
  }
  if (s.life.screen != proto::Screen::Title) return {false, Unclean::Loading};
  if (!lobby_ok) return {false, Unclean::Lobby};
  return {true, Unclean::None};
}

}  // namespace

Verdict judge(const proto::WorldSnapshot& s, bool session_failed, bool followed) noexcept {
  if (s.gap && !followed) return {false, Unclean::Gap};
  return judge_rest(s, session_failed);
}

bool Gate::silence(Mono now) noexcept {
  if (!last_.clean || !last_ms_ || now < *last_ms_ || now - *last_ms_ < kGateSilenceMs) return false;
  const bool was = open_;
  last_ = {false, Unclean::Gap};
  gap_alone_ = open_ || gap_alone_;
  open_ = false;
  clean_since_.reset();
  return was;
}

bool Gate::step(const proto::WorldSnapshot& s) noexcept {
  const bool was = open_;
  if (s.health.of(proto::Group::Session).state == proto::GroupState::Tripped) session_failed_ = true;
  // A gap between two processed snapshots longer than 1,000 ms, or a clock that went back, starts the hold again; and
  // only so long a one makes a lost reading count.
  const bool continuous = last_ms_ && s.mono_ms >= *last_ms_ && s.mono_ms - *last_ms_ <= kGateMaxGapMs;
  last_ = judge(s, session_failed_, continuous);
  last_ms_ = s.mono_ms;
  if (!last_.clean) {
    // S14.1.q: a closing caused by a gap alone, or a later gap while it still is; anything else unclean ends that.
    const bool gap_only = last_.why == Unclean::Gap && judge_rest(s, session_failed_).clean;
    gap_alone_ = gap_only && (open_ || gap_alone_);
    open_ = false;  // at once, on this snapshot (C4)
    clean_since_.reset();
  } else {
    if (!clean_since_ || !continuous) clean_since_ = s.mono_ms;
    if (!open_ && s.mono_ms - *clean_since_ >= kGateHoldMs) open_ = true;
  }
  if (open_) gap_alone_ = false;
  return open_ != was;
}

bool Gate::session_failed_now() noexcept {
  const bool was = open_;
  session_failed_ = true;
  gap_alone_ = false;
  last_ = {false, Unclean::SessionFailed};
  open_ = false;
  clean_since_.reset();
  return open_ != was;
}

}  // namespace en::core
