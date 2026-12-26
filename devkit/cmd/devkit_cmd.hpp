#pragma once
// What eldennet-engine needs of the devkit's commands: the one it hands `devkit` to, and the reports its lint knows.
#include "en/gal/report.hpp"

int run_devkit(int argc, char** argv);

namespace en::dk::cmd {

// The report `devkit keys` writes, of the kind `devkit_keys`.
[[nodiscard]] const gal::report::Vocabulary& keys_vocabulary() noexcept;
// The report `devkit check` writes, of the kind `devkit_check`.
[[nodiscard]] const gal::report::Vocabulary& check_vocabulary() noexcept;
// The reports `devkit map` and `devkit text` write, of the kinds `devkit_map` and `devkit_text`.
[[nodiscard]] const gal::report::Vocabulary& map_vocabulary() noexcept;
[[nodiscard]] const gal::report::Vocabulary& text_vocabulary() noexcept;
// The report `devkit words` writes, of the kind `devkit_words`.
[[nodiscard]] const gal::report::Vocabulary& words_vocabulary() noexcept;

}  // namespace en::dk::cmd
