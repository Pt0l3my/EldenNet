#pragma once
// The saved characters of the closed game's fixture (saved.hpp): invented, four of them, one for each way a file can
// stand; the first is shown, its memories the world fixture's (memory_fixture.hpp) with nobody there.
#include "en/overlay/saved.hpp"
#include "memory_fixture.hpp"

namespace en::overlay::test {

inline SavedFacts saved_rows() {
  using State = proto::db::SavedCharacter::State;
  SavedFacts f;
  f.rows = {SavedRow{0, 2, 9'600'000, LocalTime{2026, 11, 27, 14, 5}, State::Ready},
            SavedRow{3, 1, 1'260'000, LocalTime{2026, 11, 20, 21, 40}, State::Ready},
            SavedRow{1, 1, 0, LocalTime{2026, 10, 2, 9, 12}, State::Older},
            SavedRow{2, 1, 0, LocalTime{2026, 9, 14, 18, 0}, State::Damaged}};
  f.shown = 0;
  f.opened = 1;
  return f;
}

inline const SavedFacts& saved_fixture() {
  static const SavedFacts f = [] {
    SavedFacts s = saved_rows();
    s.last = last_game("ELDENNET boot pid=4242 dll=eldennet.dll t=3\r\n"
                       "ELDENNET gate result=passed game=3.14.15.0 ms=11 t=11\r\n"
                       "ELDENNET change what=phase to=in_world t=61200\r\n"
                       "ELDENNET tripped group=camera t=1200400\r\n",
                       30);
    return s;
  }();
  return f;
}

// The memory pages' facts as a file only looked at gives them: nobody is here, speaks or is perceived.
inline const MemoryFacts* saved_memory_fixture() {
  static const MemoryFacts f = [] {
    MemoryFacts m = *memory_fixture("world");
    m.can_forget = false;
    m.seen = {};
    m.fates.clear();
    m.world = {};
    for (JourneyFacts& j : m.journeys) {
      for (MemberFacts& mm : j.members) mm.here = mm.speaking = false;
    }
    return m;
  }();
  return &f;
}

}  // namespace en::overlay::test
