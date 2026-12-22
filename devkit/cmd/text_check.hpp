#pragma once
// The text's check (proposal 0013 §12.3): are the game's English text tables read, and how many numbers and texts does
// each hold? A text goes from the reader to this check in memory and no further: nothing that is said, written or
// refused here can hold one (Engine, 2026-12-22), and the test looks for that.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "en/dk/paths.hpp"
#include "faults.hpp"
#include "game_files.hpp"
#include "talk_lines.hpp"

namespace en::dk::cmd {

struct TableCount {
  std::uint32_t number = 0;  // the table's own, in its binder
  std::uint64_t numbers = 0;
  std::uint64_t without_text = 0;
  std::uint64_t empty = 0;   // with a text of no letter
  std::uint64_t broken = 0;  // with half a letter or a control character other than the usual line breaks
};
struct TextBinderCount {
  TextBinder binder = TextBinder::Items;
  TextLayer layer = TextLayer::Base;
  std::optional<Fault> fault;
  std::uint64_t files = 0;
  FaultCounts refused;       // tables
  std::vector<TableCount> tables;
};
// The numbers of lines spoken in play against the tables of the menus' binder, which has the talk: in which tables they
// are, with a text or without.
struct LineCheck {
  TalkLines found;
  TextLayer layer = TextLayer::Base;  // of the binder: the last expansion's that could be read
  std::uint64_t with_text = 0;        // lines that at least one table has a text for
  std::uint64_t nowhere = 0;          // lines that no table has a number for
  struct Table {
    std::uint32_t number = 0;
    std::uint64_t with_text = 0, without_text = 0;
  };
  std::vector<Table> tables;          // that have any of them
};
struct TextCheck {
  OpenGame const* game = nullptr;
  std::vector<TextBinderCount> binders;
  std::optional<LineCheck> lines;  // when it was given any report
  std::uint64_t millis = 0;
  [[nodiscard]] bool complete() const noexcept;
};

[[nodiscard]] TextCheck check_text(const GameFiles& files, std::optional<TalkLines> lines = std::nullopt,
                                   std::string_view language = "engus");
[[nodiscard]] proto::Expected<std::string, gal::report::Problem> write_report(const TextCheck& check);

}  // namespace en::dk::cmd
