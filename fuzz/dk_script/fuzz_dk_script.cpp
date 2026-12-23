// The devkit's event scripts (en/dk/script.hpp), the great fights in them (en/dk/fights.hpp) and where they set a flag
// (en/dk/flags.hpp) over arbitrary bytes: every event's steps are there, what is put into a step stays within it, only the
// flags asked about are found, and the limits hold. The bytes are read twice, as a map's script and as the one with the
// events that every map shares.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/fights.hpp"
#include "en/dk/flags.hpp"
#include "en/dk/script.hpp"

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
    constexpr std::array<std::uint32_t, 6> kWanted = {0, 1, 7, 800, 9'100, 0xffff'ffff};
    constexpr en::dk::FlagLimits kLook{.max_depth = 4, .max_work = 20'000, .max_places = 16};
    const auto found = en::dk::find_flag_places(*script, shared, kWanted, kLook);
    if (found.places.size() > kLook.max_places) std::abort();
    for (const auto& p : found.places) {
      if (p.flag == 0 || std::find(kWanted.begin(), kWanted.end(), p.flag) == kWanted.end()) std::abort();
      if (p.flag < p.first || p.flag > p.last) std::abort();
      if (script->find(p.event) == nullptr) std::abort();
    }
  }
  return 0;
}
