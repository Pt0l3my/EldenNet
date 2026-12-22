#pragma once
// What the devkit's commands say. Every line goes to the console and into a log beside the report, so that whoever runs
// one has files to send and nothing to copy (owner, 2026-12-22; O228).
//
// A log is sent like a report, so it is as safe as one: a line is made of words written in our source and of whole
// numbers, and of nothing else. No path, no name and no text can get into one: a value of any other type does not
// compile.
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

#include "en/dk/fault.hpp"

namespace en::dk::cmd {

// Words of ours. One is made while the program is compiled, so nothing that is read or given while it runs can be one.
class Word {
 public:
  template <std::size_t N>
  consteval Word(const char (&text)[N]) : text_(text, N - 1) {}  // NOLINT: every literal is one
  [[nodiscard]] constexpr std::string_view text() const noexcept { return text_; }

 private:
  std::string_view text_;
};

namespace detail {

struct Value {  // a word, or a number with its sign
  std::string_view word;
  std::uint64_t number = 0;
  bool is_word = false, below_zero = false;
};
constexpr Value value(Word w) noexcept { return {.word = w.text(), .is_word = true}; }
template <std::integral T>
constexpr Value value(T n) noexcept {
  const bool below = std::is_signed_v<T> && n < 0;
  const auto whole = static_cast<std::uint64_t>(n);
  return {.word = {}, .number = below ? 0 - whole : whole, .below_zero = below};
}
void put(bool error, std::string_view line, std::span<const Value> values);

}  // namespace detail

template <class T>
concept Sayable = std::same_as<T, Word> || (std::integral<T> && !std::same_as<T, bool> && !std::same_as<T, char>);

// A line with "{}" where each value goes. A count that doesn't fit the values does not compile.
template <class... Values>
class Line {
 public:
  template <std::size_t N>
  consteval Line(const char (&text)[N]) : text_(text, N - 1) {  // NOLINT: every literal is one
    std::size_t places = 0;
    for (std::size_t i = 0; i + 1 < text_.size(); ++i) places += text_[i] == '{' && text_[i + 1] == '}' ? 1 : 0;
    if (places != sizeof...(Values)) throw "the places and the values are not as many";
  }
  [[nodiscard]] constexpr std::string_view text() const noexcept { return text_; }

 private:
  std::string_view text_;
};

// One line, or more with '\n' between them: "devkit: " is put before each on the console, the seconds since the start
// in the log.
template <Sayable... Values>
void say(Line<std::type_identity_t<Values>...> line, Values... values) {
  const std::array<detail::Value, sizeof...(Values)> all{detail::value(values)...};
  detail::put(false, line.text(), all);
}
template <Sayable... Values>
void complain(Line<std::type_identity_t<Values>...> line, Values... values) {  // the same to stderr
  const std::array<detail::Value, sizeof...(Values)> all{detail::value(values)...};
  detail::put(true, line.text(), all);
}

[[nodiscard]] Word word_of(FaultKind kind) noexcept;  // to_string in plain words
// "what: malformed at 16, 70000 against 65536".
void complain_of(Word what, const Fault& fault);

// The log of a report: "x.json" has "x-log.txt" beside it.
[[nodiscard]] std::string log_of(const std::string& report);

// Keeps the log from here on, what was said before included. Begun anew for each run; a log that can't be written is
// said once and stops nothing.
void keep_log(const std::string& report);

}  // namespace en::dk::cmd
