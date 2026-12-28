#pragma once
// Behaviour › Awareness' search model (search_model.hpp) in the pages' fixture states: with the title its file here and
// not picked, in the world picked and cut off on the way, in multiplayer on its way, under the banner in use; and before
// EldenNet has looked, nothing.
#include <array>
#include <string_view>

#include "en/overlay/search_model.hpp"

namespace en::overlay::test {

inline const SearchFacts* search_fixture(std::string_view state) {
  using S = SearchFacts::State;
  using T = SearchFacts::Trouble;
  constexpr std::uint64_t kSize = 137'000'384, kSome = 41'300'000;
  static constexpr std::array<SearchFacts, 4> kAll = {{{S::Here, T::None, false, kSize, kSize},
                                                       {S::Away, T::NoConnection, true, kSome, kSize},
                                                       {S::Fetching, T::None, true, kSome, kSize},
                                                       {S::Here, T::None, true, kSize, kSize}}};
  return state == "title" ? &kAll[0] : state == "world" ? &kAll[1] : state == "multiplayer" ? &kAll[2]
         : state == "banner" ? &kAll[3] : nullptr;
}

}  // namespace en::overlay::test
