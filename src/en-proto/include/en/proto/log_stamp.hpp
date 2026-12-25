#pragma once
// The date and time every row of EldenNet's logs opens with (the owner, 2026-12-25), the PC's own, in one form for
// eldennet.log, dashboard.log, launcher.log and dashboard-program.log, and the one the entries of requests.log and
// replies.log carry: `[2026-12-25 01:29:10.685] ELDENNET boot … t=0`. The row's `t=` stays: milliseconds since the
// program's start, for what is measured. What reads a log takes the stamp off first, and a row of an older version, which
// has none, reads the same.
#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

namespace en::proto {

struct LogTime {
  unsigned year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0, ms = 0;
};

inline constexpr std::string_view kStampForm = "[0000-00-00 00:00:00.000] ";  // a 0 stands for any digit

// "2026-12-25 01:29:10.685".
[[nodiscard]] inline std::string time_text(const LogTime& t) {
  std::array<char, 80> out{};
  const int n = std::snprintf(out.data(), out.size(), "%04u-%02u-%02u %02u:%02u:%02u.%03u", t.year, t.month, t.day,
                              t.hour, t.minute, t.second, t.ms);
  return std::string(out.data(), n > 0 ? static_cast<std::size_t>(n) : 0);
}

// "[2026-12-25 01:29:10.685] ", before the row.
[[nodiscard]] inline std::string stamp_text(const LogTime& t) { return "[" + time_text(t) + "] "; }

[[nodiscard]] inline bool stamped(std::string_view row) noexcept {
  if (row.size() < kStampForm.size()) return false;
  for (std::size_t i = 0; i < kStampForm.size(); ++i) {
    if (kStampForm[i] == '0' ? row[i] < '0' || row[i] > '9' : row[i] != kStampForm[i]) return false;
  }
  return true;
}

// The row without its stamp, or as it is where it has none.
[[nodiscard]] inline std::string_view without_stamp(std::string_view row) noexcept {
  if (stamped(row)) row.remove_prefix(kStampForm.size());
  return row;
}

}  // namespace en::proto
