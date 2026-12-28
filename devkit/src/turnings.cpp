#include "en/dk/turnings.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include "en/dk/paths.hpp"
#include "movement_binders.hpp"

namespace en::dk {
namespace {

using Says = MovementWay::Says;

bool turns(const MovementWay& way) { return way.says == Says::Read && std::abs(way.turned) >= kTurnsFrom; }
bool on_the_spot(const MovementWay& way) { return turns(way) && way.moved < kOnTheSpot; }

void count(const MovementWay& way, Turnings& out) {
  out.other += way.says == Says::Other, out.still += way.says == Says::Still;
  out.unclear += way.says == Says::Unclear, out.read += way.says == Says::Read;
  out.agree += way.says == Says::Read && way.agrees;
  out.turned += turns(way);
  if (!on_the_spot(way)) return;
  const auto far = std::upper_bound(kTurnSteps.begin(), kTurnSteps.end(), std::abs(way.turned)) - kTurnSteps.begin();
  ++out.steps[way.turned > 0 ? 0 : 1][static_cast<std::size_t>(far)];
}

}  // namespace

proto::Expected<Turnings, Fault> find_turnings(const GameFiles& files, std::uint16_t character,
                                               std::span<const std::uint32_t> wanted) {
  MovementBinders binders(files, character);
  if (const auto fault = binders.look()) return proto::Unexpected(*fault);
  Turnings out;
  out.binders = static_cast<std::uint32_t>(binders.there().size());
  std::map<std::uint32_t, MovementWay> ways;
  binders.each(
      [&](const Binder::File& f, const std::string& name) {
        const auto number = movement_number(name);
        if (!number) return;
        MovementWay& way = ways[*number];
        out.again += way.says != Says::None;
        if (way.says == Says::Read) return;  // the same one may stand in several, finer and coarser
        way = f.packed ? MovementWay{.says = Says::Other} : read_movement_way(f.bytes);
      },
      [&](const Fault& why) {
        ++out.unread;
        if (!out.why) out.why = why;
      });
  out.files = static_cast<std::uint32_t>(ways.size());
  for (const std::uint32_t number : wanted) {
    const auto at = ways.find(number);
    out.found.push_back({number, true, at == ways.end() ? MovementWay{} : at->second});
  }
  for (const auto& [number, way] : ways) {
    count(way, out);
    const bool told = std::find(wanted.begin(), wanted.end(), number) != wanted.end();
    if (on_the_spot(way) && !told) out.found.push_back({number, false, way});
  }
  return out;
}

}  // namespace en::dk
