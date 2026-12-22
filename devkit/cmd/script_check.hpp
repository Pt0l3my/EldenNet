#pragma once
// Which of the game's event scripts set down a given number, such as a character's row (0013 §12.3). A script is not
// taken apart: it holds the numbers it works with as four bytes each, so a number of nine digits is looked for as those
// bytes. Whether that finds what a script sets down is itself checked, with the entity numbers of the maps that the map
// check read: many of those have to be there.
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/paths.hpp"
#include "faults.hpp"
#include "game_files.hpp"

namespace en::dk::cmd {

struct NumberCount {
  std::uint32_t number = 0;
  std::uint64_t scripts = 0;     // that hold it
  std::uint64_t places = 0;      // in all of them, at a multiple of four bytes
  std::uint64_t odd_places = 0;  // and anywhere else, where it is likely no number at all
  std::uint64_t common = 0;      // of the scripts, those that belong to no map
  std::vector<MapId> maps;       // the first kMostMaps of the others
  static constexpr std::size_t kMostMaps = 16;
};
struct ScriptCheck {
  std::uint64_t asked = 0;       // paths looked up
  std::uint64_t scripts = 0;     // there
  std::uint64_t read = 0;
  std::uint64_t common = 0;      // of those read, the ones that belong to no map
  FaultCounts refused;
  std::uint64_t bytes = 0;       // unpacked
  std::vector<NumberCount> numbers;
  std::uint64_t known = 0;       // the entity numbers looked for, those of seven digits or more
  std::uint64_t known_found = 0;
  std::uint64_t millis = 0;

  [[nodiscard]] bool complete() const noexcept { return common == 2 && read > common && read == scripts; }
};

// Every map number an event script is asked for: the patterns of the game's own map names, most of them no map.
[[nodiscard]] std::vector<MapId> script_maps();

// `numbers` are counted one by one, `known` only as a whole and without those below a million, which a script may hold
// for another reason. Zero is never looked for.
[[nodiscard]] ScriptCheck check_scripts(const Install& game, const GameFiles& files, std::span<const MapId> maps,
                                        std::span<const std::uint32_t> numbers, std::vector<std::uint32_t> known,
                                        unsigned threads);

}  // namespace en::dk::cmd
