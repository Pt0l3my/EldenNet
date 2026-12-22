#pragma once
// Why files were refused, counted by the kind of fault and written into a report under fixed words.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "en/dk/fault.hpp"
#include "en/gal/report.hpp"

namespace en::dk::cmd {

// The faults' names, in FaultKind's order: the words of to_string.
inline constexpr std::array<std::string_view, 10> kFaultWords = {
    "not_found", "busy", "io", "malformed", "damaged", "too_large", "unsupported", "no_key", "no_oodle", "stopped"};
static_assert(static_cast<std::size_t>(FaultKind::Stopped) + 1 == kFaultWords.size());

struct FaultCounts {
  std::array<std::uint64_t, kFaultWords.size()> of{};  // by FaultKind
  std::optional<Fault> first;  // that was met whole: for the log, never for a report
  void add(FaultKind kind) noexcept { ++of[static_cast<std::size_t>(kind)]; }
  void add(const Fault& fault) noexcept {
    add(fault.kind);
    if (!first) first = fault;
  }
  void add(const FaultCounts& other) noexcept {
    for (std::size_t i = 0; i < of.size(); ++i) of[i] += other.of[i];
    if (!first) first = other.first;
  }
  [[nodiscard]] std::uint64_t all() const noexcept {
    std::uint64_t sum = 0;
    for (const std::uint64_t n : of) sum += n;
    return sum;
  }
};

// {"refused": {"io": 2}}: the kinds that were met, each a key of the report's vocabulary.
inline void put_refused(gal::report::Writer& w, const FaultCounts& f) {
  w.begin_object("refused");
  for (std::size_t i = 0; i < f.of.size(); ++i) {
    if (f.of[i] != 0) w.number(kFaultWords[i], f.of[i]);
  }
  w.end_object();
}

}  // namespace en::dk::cmd
