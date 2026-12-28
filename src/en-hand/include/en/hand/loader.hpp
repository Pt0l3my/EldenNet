// How eldennet.dll finds the file that may change the game (hand.hpp). It is the one place that names it, a library of
// its own (en_hand_loader) that only a build with EN_HAND links. Each kind asks for the file by itself, and finds the
// same one.
#pragma once

#include <string>

#include "en/hand/hand.hpp"

namespace en::hand {

struct Loaded {
  const Api* api = nullptr;
  const char* why = "none";  // file, export or abi where there is none
};
// `folder`: the folder of eldennet.dll itself. The file beside it and no other is loaded, by its whole path, and never
// unloaded.
[[nodiscard]] Loaded load(const std::wstring& folder);

}  // namespace en::hand
