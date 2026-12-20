#pragma once
// The flags the foes watch reads (the thirty-sixth read round, plan 19; Engine's K229, point b): for each entry of
// the great foes' sheet (docs/authoring/lore/foes-bars.md on docs/lore at c5739133, "Kill-flag leads from the two
// datasets"), its local defeated flag, its encountered flag where the sheet has one, and its global flag where the
// sheet has one; and two more the sheet names, 9290 and 9291, which are said to tell that the first and the second
// boss bar are in use. EVERY ONE IS A LEAD: a number our research holds from outside the game (O48), which nothing
// of EldenNet relies on. This list exists so that a round can watch them change in the owner's own game, which is
// what verifies them or drops them. It is compiled into the probe build alone.
// After the sheet's come the world's flags (Engine's K246 and K250): the story flags our notes take for the world's
// stages (110 to 112, 118) and the whole range 300 to 399, in which 310 to 312 lie. Leads like the rest: watched so
// that a rise beside a foe's fall, or its absence, verifies a world stage or shows its right neighbour.
// The labels are the sheet's own entry names (ours), kept here for the reader of this file; the report writes the
// flag's number and its kind.
#include <array>
#include <cstddef>
#include <cstdint>

namespace en::shell {

enum class FoeFlagKind : std::uint8_t { Defeated = 0, Encountered = 1, Global = 2, BarInUse = 3, World = 4 };

struct FoeFlag {
  std::uint32_t id;
  FoeFlagKind kind;
};

namespace foe_flag {
inline constexpr FoeFlagKind D = FoeFlagKind::Defeated, E = FoeFlagKind::Encountered, G = FoeFlagKind::Global;
}  // namespace foe_flag

// D: the map's own defeated flag; E: its encountered flag; G: the global flag of the sheet's group for the foe.
inline constexpr FoeFlag kBarSheetFlags[] = {
    {10000850u, foe_flag::D}, {10000851u, foe_flag::E}, {9100u, foe_flag::G},  // bridge_omen
    {10000800u, foe_flag::D}, {10000801u, foe_flag::E}, {9101u, foe_flag::G},  // storm_lord
    {14000800u, foe_flag::D}, {14000801u, foe_flag::E}, {9118u, foe_flag::G},  // academy_queen
    {1252380800u, foe_flag::D}, {1252380801u, foe_flag::E}, {9130u, foe_flag::G},  // general
    {16000800u, foe_flag::D}, {16000801u, foe_flag::E}, {9122u, foe_flag::G},  // manor_lord
    {11000850u, foe_flag::D}, {11000851u, foe_flag::E}, {9105u, foe_flag::G},  // gold_warrior
    {11000800u, foe_flag::D}, {11000801u, foe_flag::E}, {9104u, foe_flag::G},  // capital_king
    {1252520800u, foe_flag::D}, {1252520801u, foe_flag::E}, {9131u, foe_flag::G},  // forge_giant
    {13000850u, foe_flag::D}, {13000851u, foe_flag::E}, {9114u, foe_flag::G},  // hooded_pair
    {13000800u, foe_flag::D}, {13000801u, foe_flag::E}, {9116u, foe_flag::G},  // falling_city_beast
    {11050850u, foe_flag::D}, {11050851u, foe_flag::E}, {9106u, foe_flag::G},  // gideon
    {11050800u, foe_flag::D}, {11050801u, foe_flag::E}, {9107u, foe_flag::G},  // first_lord
    {19000800u, foe_flag::D}, {9123u, foe_flag::G},  // within_erdtree
    {12090800u, foe_flag::D}, {9133u, foe_flag::G},  // antlered_spirit
    {12040800u, foe_flag::D}, {9108u, foe_flag::G},  // rot_lake_creature
    {12030850u, foe_flag::D}, {9111u, foe_flag::G},  // dream_dragon
    {12050800u, foe_flag::D}, {12050801u, foe_flag::E}, {9112u, foe_flag::G},  // blood_lord
    {15000800u, foe_flag::D}, {15000801u, foe_flag::E}, {9120u, foe_flag::G},  // haligtree_swordswoman
    {13000830u, foe_flag::D}, {9115u, foe_flag::G},  // storm_dragon
    {14000850u, foe_flag::D}, {14000851u, foe_flag::E}, {9117u, foe_flag::G},  // academy_wolf
    {1035500800u, foe_flag::D}, {1035500801u, foe_flag::E}, {9181u, foe_flag::G},  // manor_knight
    {39200800u, foe_flag::D}, {39200801u, foe_flag::E}, {9126u, foe_flag::G},  // cliff_wyrm
    {1045520800u, foe_flag::D},  // gate_sentinel
    {16000850u, foe_flag::D}, {16000851u, foe_flag::E}, {9121u, foe_flag::G},  // temple_one
    {35000800u, foe_flag::D}, {35000801u, foe_flag::E}, {9125u, foe_flag::G},  // sewer_omen
    {1051570800u, foe_flag::D}, {1051570801u, foe_flag::E}, {9184u, foe_flag::G},  // snow_commander
    {15000850u, foe_flag::D}, {15000851u, foe_flag::E}, {9119u, foe_flag::G},  // haligtree_knight
    {12020800u, foe_flag::D}, {12020801u, foe_flag::E}, {9110u, foe_flag::G},  // falls_gargoyles
    {12020850u, foe_flag::D}, {12020851u, foe_flag::E}, {9134u, foe_flag::G},  // silver_double
    {1043300800u, foe_flag::D}, {9180u, foe_flag::G},  // headland_beast
    {1044350800u, foe_flag::D},  // gaol_prisoner
    {1045390800u, foe_flag::D},  // drowned_mariner
    {12030800u, foe_flag::D}, {12030801u, foe_flag::E}, {9135u, foe_flag::G},  // root_champions
    {1039540800u, foe_flag::D}, {9182u, foe_flag::G},  // shaded_lord
    {1034420800u, foe_flag::D},  // witch_dragon
    {1049380800u, foe_flag::D},  // swamp_commander
    {30050850u, foe_flag::D}, {9221u, foe_flag::G},  // catacomb_assassin
    // earth_shadow: the sheet has no flag for it
    {1044360800u, foe_flag::D},  // cellar_keeper
    {31150800u, foe_flag::D}, {31150815u, foe_flag::E}, {9234u, foe_flag::G},  // sea_cave_chiefs
    {31050800u, foe_flag::D}, {31050801u, foe_flag::E}, {9237u, foe_flag::G},  // crystal_knight
    {1035420800u, foe_flag::D},  // cleaver_one
    {1042550800u, foe_flag::D},  // windmill_one
    {9290u, FoeFlagKind::BarInUse}, {9291u, FoeFlagKind::BarInUse},  // the first and the second bar (LIKELY)
};
inline constexpr std::size_t kBarSheetFlagCount = sizeof(kBarSheetFlags) / sizeof(kBarSheetFlags[0]);

// The world's flags: 110, 111, 112, 118, and 300 to 399.
inline constexpr std::uint32_t kWorldFlagsSingle[] = {110u, 111u, 112u, 118u};
inline constexpr std::uint32_t kWorldFlagsFrom = 300u, kWorldFlagsTo = 399u;
inline constexpr std::size_t kWorldFlagCount =
    sizeof(kWorldFlagsSingle) / sizeof(kWorldFlagsSingle[0]) + (kWorldFlagsTo - kWorldFlagsFrom + 1);

inline constexpr std::size_t kFoeFlagCount = kBarSheetFlagCount + kWorldFlagCount;

// The watch's whole list, in the order the report tells it: the sheet's, then the world's.
inline constexpr std::array<FoeFlag, kFoeFlagCount> kFoeFlags = [] {
  std::array<FoeFlag, kFoeFlagCount> all{};
  std::size_t n = 0;
  for (const FoeFlag& f : kBarSheetFlags) all[n++] = f;
  for (const std::uint32_t id : kWorldFlagsSingle) all[n++] = FoeFlag{id, FoeFlagKind::World};
  for (std::uint32_t id = kWorldFlagsFrom; id <= kWorldFlagsTo; ++id) all[n++] = FoeFlag{id, FoeFlagKind::World};
  return all;
}();

}  // namespace en::shell
