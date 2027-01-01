#include "en/dk/plays.hpp"

#include <set>

#include "event_walk.hpp"
#include "little.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::u32;

bool is_play(const Script::Step& s) noexcept { return s.bank == kPlayBank && s.kind == kPlayKind; }
bool is_turn(const Script::Step& s) noexcept { return s.bank == kTurnBank && s.kind == kTurnKind; }

class PlayReader {
 public:
  PlayReader(std::span<const std::uint32_t> bodies, std::span<const std::uint32_t> movements, const PlayLimits& limits,
             Work& work, BodyPlays& out)
      : bodies_(bodies.begin(), bodies.end()), movements_(movements.begin(), movements.end()), limits_(limits),
        work_(work), out_(out) {
    bodies_.erase(0), movements_.erase(0);
  }

  // Two numbers at least: whose movement, and which.
  [[nodiscard]] bool reads(const Script::Step& s) const noexcept {
    return s.numbers.size() >= 8 || is_play(s) || is_turn(s);
  }

  class Run {
   public:
    Run(PlayReader& to, const Script::Event& e, std::uint32_t) : to_(to), event_(e.number) {}
    void step(const Script::Step& s, std::size_t) { to_.step(s, event_); }
    void end() {}

   private:
    PlayReader& to_;
    std::uint32_t event_;
  };

 private:
  void step(const Script::Step& s, std::uint32_t event) {
    const Bytes n = s.numbers;
    if (is_play(s) || is_turn(s)) {
      const std::size_t which = is_play(s) ? 4 : 8;
      if (n.size() < which + 4) {
        ++out_.odd;
        return;
      }
      const std::uint32_t movement = u32(n, which);
      ++(is_play(s) ? out_.played : out_.turned);
      out_.named += movements_.contains(movement) ? 1 : 0;
      if (bodies_.contains(u32(n, 0))) {
        add({u32(n, 0), event, s.bank, s.kind, static_cast<std::int32_t>(movement), is_play(s) ? 0 : u32(n, 4)});
      }
      return;
    }
    if (!work_.spend(n.size() / 4)) return;
    std::uint32_t body = 0, movement = 0;
    for (std::size_t at = 0; at + 4 <= n.size(); at += 4) {
      const std::uint32_t one = u32(n, at);
      if (body == 0 && bodies_.contains(one)) body = one;
      if (movement == 0 && movements_.contains(one)) movement = one;
    }
    if (body != 0 && movement != 0) add({body, event, s.bank, s.kind, static_cast<std::int32_t>(movement), 0});
  }

  void add(const BodyPlay& p) {
    if (seen_.contains(p)) return;
    if (out_.plays.size() >= limits_.max_plays) {
      out_.cut_short = true;
      return;
    }
    seen_.insert(p);
    out_.plays.push_back(p);
  }

  std::set<std::uint32_t> bodies_, movements_;
  const PlayLimits& limits_;
  Work& work_;
  BodyPlays& out_;
  std::set<BodyPlay> seen_;
};

}  // namespace

BodyPlays find_plays(const Script& script, const Script* shared, std::span<const std::uint32_t> bodies,
                     std::span<const std::uint32_t> movements, const PlayLimits& limits) {
  BodyPlays out;
  Work work(limits.max_work, out);
  PlayReader reader(bodies, movements, limits, work, out);
  EventWalk(script, shared, limits.max_depth, work, reader, out).all();
  return out;
}

}  // namespace en::dk
