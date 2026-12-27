#pragma once
// `devkit words`: EldenNet's own text against the player's game (en/dk/own_words.hpp), over files and folders of ours.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/dk/own_words.hpp"
#include "en/dk/paths.hpp"
#include "faults.hpp"
#include "game_files.hpp"

namespace en::dk::cmd {

// A file of ours, as the report names it: the folders it lies in below the one that was given, and its own name.
struct OwnFile {
  std::vector<std::string> name;
  bool read = false;
};
struct WordsCheck {
  OpenGame const* game = nullptr;
  std::vector<OwnFile> ours;
  bool cut = false;  // there were more files than are read
  std::uint64_t own_words = 0;
  std::uint64_t binders = 0, tables = 0, texts = 0, not_there = 0;  // of the game's; the last for binders
  std::optional<Fault> fault;  // the first of a binder or a table
  std::vector<Stretch> stretches;
  std::uint64_t millis = 0;
  [[nodiscard]] bool complete() const noexcept;  // every file of ours and every table of the game's was read
};

// `ours`: files, or folders, of which every text file is read (.toml, .md, .txt, .prompt, .json and code).
[[nodiscard]] WordsCheck check_words(const GameFiles& files, const std::vector<std::filesystem::path>& ours,
                                     std::string_view language = "engus");
[[nodiscard]] proto::Expected<std::string, gal::report::Problem> write_report(const WordsCheck& check);

}  // namespace en::dk::cmd
