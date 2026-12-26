// How eldennet.dll of the package of the trials finds the file that writes (O268). It is the one place that names it,
// a library of its own (en_trial_loader) that no other build of EldenNet's links: a play's DLL does not know the name.
#pragma once

#include <string>

#include "en/trial/trial.hpp"

namespace en::trial {

struct Loaded {
  const Api* api = nullptr;
  const char* why = "none";  // file, export or abi where there is none
};
// `folder`: the folder of eldennet.dll itself. The file beside it and no other is loaded, by its whole path, and never
// unloaded.
[[nodiscard]] Loaded load(const std::wstring& folder);

}  // namespace en::trial
