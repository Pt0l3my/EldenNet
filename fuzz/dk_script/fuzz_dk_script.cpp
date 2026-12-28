// The devkit's event scripts (en/dk/script.hpp), the great fights in them (en/dk/fights.hpp), where they set a flag
// (en/dk/flags.hpp), what they ask before they switch a body on or off (en/dk/switches.hpp) or set a flag
// (en/dk/flag_asks.hpp), and the movements they have a body play (en/dk/plays.hpp), over arbitrary bytes: every event's
// steps are there, what is put into a step stays within it, only the flags and bodies asked about are found, and the
// limits hold. The bytes are read twice, as a map's script and as the one with the events that every map shares.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <vector>

#include "en/dk/fights.hpp"
#include "en/dk/flag_asks.hpp"
#include "en/dk/flags.hpp"
#include "en/dk/plays.hpp"
#include "en/dk/script.hpp"
#include "en/dk/switches.hpp"

namespace {

constexpr std::array<std::uint32_t, 6> kWanted = {0, 1, 7, 800, 9'100, 0xffff'ffff};
constexpr std::array<std::uint32_t, 3> kMovements = {5'010, 90'000, 3};

bool wanted(std::uint32_t n) { return n != 0 && std::find(kWanted.begin(), kWanted.end(), n) != kWanted.end(); }

// What is told of the ways to a step: each flag once, the lowest first, and on no way both set and clear.
void check_asks(const std::vector<en::dk::FlagAsk>& asks, std::uint32_t ways, bool too_many) {
  if (ways > 16 || (too_many && (ways != 0 || !asks.empty()))) std::abort();
  for (std::size_t i = 0; i < asks.size(); ++i) {
    if (((asks[i].set | asks[i].clear) >> std::max(ways, 1u)) != 0 || (asks[i].set & asks[i].clear) != 0) std::abort();
    if (asks[i].flag == 0 || (i > 0 && asks[i - 1].flag >= asks[i].flag)) std::abort();
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  constexpr en::dk::ScriptLimits kLimits{.max_events = 256, .max_steps = 1024, .max_puts = 1024};
  constexpr en::dk::FightLimits kWork{.max_depth = 4, .max_work = 20'000, .max_fights = 64};
  const auto script = en::dk::Script::open(bytes, kLimits);
  if (!script) return 0;
  if (!en::dk::looks_like_script(bytes) || en::dk::script_header(bytes).size() != 16) std::abort();
  if (script->events().size() > kLimits.max_events || script->steps().size() > kLimits.max_steps) std::abort();
  std::size_t steps = 0, puts = 0;
  for (const auto& e : script->events()) {
    const auto its = script->steps_of(e);
    steps += its.size(), puts += script->puts_of(e).size();
    for (const auto& p : script->puts_of(e)) {
      if (p.step >= its.size() || p.to > its[p.step].numbers.size()) std::abort();
      if (p.bytes > its[p.step].numbers.size() - p.to) std::abort();
    }
    const auto* const found = script->find(e.number);
    if (found == nullptr || found->number != e.number) std::abort();
  }
  if (steps > script->steps().size() || puts > script->puts().size()) std::abort();
  for (const en::dk::Script* shared : {static_cast<const en::dk::Script*>(nullptr), &*script}) {
    const auto read = en::dk::read_fights(*script, shared, kWork);
    if (read.fights.size() > kWork.max_fights) std::abort();
    for (const auto& f : read.fights) {
      if (script->find(f.event) == nullptr) std::abort();
      if (f.what == en::dk::Fight::What::Bar && (f.entity == 0 || f.number == 0)) std::abort();
      if (f.number == 0 && (f.kind != 0 || f.after)) std::abort();  // a fall without a flag, and nothing of one
    }
    constexpr en::dk::FlagLimits kLook{.max_depth = 4, .max_work = 20'000, .max_places = 16};
    const auto found = en::dk::find_flag_places(*script, shared, kWanted, kLook);
    if (found.places.size() > kLook.max_places) std::abort();
    for (const auto& p : found.places) {
      if (!wanted(p.flag)) std::abort();
      if (p.flag < p.first || p.flag > p.last) std::abort();
      if (script->find(p.event) == nullptr) std::abort();
    }
    constexpr en::dk::SwitchLimits kGo{.max_depth = 4, .max_work = 20'000, .max_switches = 16, .max_asks = 3};
    const auto went = en::dk::find_switches(*script, shared, kWanted, kGo);
    if (went.switches.size() > kGo.max_switches || went.unreached > went.steps) std::abort();
    if (went.lost_jumps > went.jumps) std::abort();
    for (const auto& w : went.switches) {
      if (!wanted(w.body) || script->find(w.event) == nullptr || w.asks.size() > kGo.max_asks) std::abort();
      check_asks(w.asks, w.ways, w.too_many);
    }
    constexpr en::dk::FlagSetLimits kSet{.max_depth = 4, .max_work = 20'000, .max_sets = 16, .max_asks = 3};
    const auto sets = en::dk::find_flag_sets(*script, shared, kWanted, kSet);
    if (sets.sets.size() > kSet.max_sets || sets.unreached > sets.steps || sets.lost_jumps > sets.jumps) std::abort();
    for (const auto& f : sets.sets) {
      if (!wanted(f.flag) || script->find(f.event) == nullptr) std::abort();
      check_asks(f.asks, f.ways, f.too_many);
      const auto others = std::count_if(f.asks.begin(), f.asks.end(), [](const auto& a) { return !wanted(a.flag); });
      if (others > static_cast<std::ptrdiff_t>(kSet.max_asks)) std::abort();
    }
    constexpr en::dk::PlayLimits kPlay{.max_depth = 4, .max_work = 20'000, .max_plays = 16};
    const auto plays = en::dk::find_plays(*script, shared, kWanted, kMovements, kPlay);
    if (plays.plays.size() > kPlay.max_plays || plays.named > plays.played + plays.turned) std::abort();
    for (const auto& p : plays.plays) {
      if (!wanted(p.body) || script->find(p.event) == nullptr) std::abort();
      const bool plays_one = p.bank == en::dk::kPlayBank && p.kind == en::dk::kPlayKind;
      const bool turns = p.bank == en::dk::kTurnBank && p.kind == en::dk::kTurnKind;
      if (p.target != 0 && !turns) std::abort();
      const auto named = std::find(kMovements.begin(), kMovements.end(), static_cast<std::uint32_t>(p.movement));
      if (!plays_one && !turns && named == kMovements.end()) std::abort();
    }
  }
  return 0;
}
