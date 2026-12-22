#pragma once
// What eldennet-engine needs of the devkit's commands: the one it hands `devkit` to, and the reports its lint knows.
#include "en/gal/report.hpp"

int run_devkit(int argc, char** argv);

namespace en::dk::cmd {

// The report `devkit keys` writes, of the kind `devkit_keys`.
[[nodiscard]] const gal::report::Vocabulary& keys_vocabulary() noexcept;
// The report `devkit check` writes, of the kind `devkit_check`.
[[nodiscard]] const gal::report::Vocabulary& check_vocabulary() noexcept;

}  // namespace en::dk::cmd
