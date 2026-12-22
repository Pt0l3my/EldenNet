#pragma once
// Short names for the keys of the devkit's vocabularies, and the parts that several of its reports share.
#include <array>
#include <cstddef>
#include <string_view>

#include "en/gal/report.hpp"
#include "game_files.hpp"

namespace en::dk::cmd::words {

using gal::report::Key;
using gal::report::Type;

constexpr Key U(std::string_view name) { return Key{name, Type::Unsigned}; }
constexpr Key S(std::string_view name) { return Key{name, Type::Signed}; }
constexpr Key B(std::string_view name) { return Key{name, Type::Boolean}; }
constexpr Key O(std::string_view name) { return Key{name, Type::Object}; }
constexpr Key A(std::string_view name, Type element = Type::Object) { return Key{name, Type::Array, element}; }
template <std::size_t N>
constexpr Key W(std::string_view name, const std::array<std::string_view, N>& words) {
  return Key{name, Type::Word, Type::Object, words};
}

// "game": what was opened.
inline void put_game(gal::report::Writer& w, const OpenGame* game) {
  w.begin_object("game");
  if (game != nullptr) {
    w.number("file_bytes", game->file_bytes);
    w.boolean("has_version", game->has_version);
    w.begin_array("file_version");
    for (const std::uint16_t v : game->file_version) w.number(v);
    w.end_array();
    w.number("archives", game->install ? game->install->archives() : 0);
    w.number("usable", game->usable);
    w.boolean("oodle", game->oodle != nullptr);
    if (game->oodle_fault) w.number("system_error", game->oodle_fault->value);
  }
  w.end_object();
}

}  // namespace en::dk::cmd::words
