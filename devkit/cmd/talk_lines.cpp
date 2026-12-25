#include "talk_lines.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <limits>
#include <string_view>

#include "en/proto/json.hpp"
#include "shared.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;

constexpr std::uint64_t kMaxReport = 32ull << 20;
constexpr std::size_t kMaxReports = 200;
constexpr std::uint64_t kMaxLooks = 300'000;  // files and folders passed
constexpr int kDeepest = 6;
constexpr std::chrono::seconds kLongest{30};

// In the system's own letters: a name that is no proper text is no report's, and is never converted.
bool is_report(const fs::path& path) {
  constexpr std::string_view kBegin = "lodestar-found", kEnd = ".json";
  const fs::path::string_type name = path.filename().native();
  if (name.size() < kBegin.size() + kEnd.size()) return false;
  const auto same = [](char want, fs::path::value_type c) {
    const auto as = [](char v) { return static_cast<fs::path::value_type>(v); };
    return c == as(want) || (want >= 'a' && want <= 'z' && c == as(static_cast<char>(want - 'a' + 'A')));
  };
  return std::equal(kBegin.begin(), kBegin.end(), name.begin(), same) &&
         std::equal(kEnd.rbegin(), kEnd.rend(), name.rbegin(), same);
}

std::vector<fs::path> reports_in(const fs::path& folder, bool& cut) {
  std::vector<fs::path> out;
  std::error_code ec;
  const auto end_by = std::chrono::steady_clock::now() + kLongest;
  std::uint64_t looks = 0;
  fs::recursive_directory_iterator at(folder, fs::directory_options::skip_permission_denied, ec), end;
  for (; !ec && at != end; at.increment(ec)) {
    if (++looks > kMaxLooks || out.size() == kMaxReports || std::chrono::steady_clock::now() > end_by) {
      cut = true;
      break;
    }
    if (at.depth() >= kDeepest) at.disable_recursion_pending();
    std::error_code of_this;
    if (is_report(at->path()) && at->is_regular_file(of_this)) out.push_back(at->path());
  }
  cut = cut || ec;
  return out;
}

void add(const fs::path& path, TalkLines& out) {
  ++out.files;
  const auto bytes = read_file(path, kMaxReport);
  if (!bytes) {
    ++out.refused;
    return;
  }
  // SAFETY: a byte vector's storage seen as characters, its own length.
  const std::string_view text(reinterpret_cast<const char*>(bytes->data()), bytes->size());
  const auto parsed = proto::parse_json(text, {.max_bytes = kMaxReport});
  if (!parsed.ok() || !parsed.value.is_object()) {
    ++out.refused;
    return;
  }
  const auto world = parsed.value.find("world");
  if (world == parsed.value.end() || !world->is_object()) return;
  const auto lines = world->find("talk_lines");
  if (lines == world->end() || !lines->is_array()) return;
  bool any = false;
  for (const auto& line : *lines) {
    if (!line.is_object()) continue;
    const auto number = line.find("line_number");
    if (number == line.end() || !number->is_number_unsigned()) continue;
    const auto n = number->get<std::uint64_t>();
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max())) {
      ++out.odd;
      continue;
    }
    any = true;
    out.numbers.push_back(static_cast<std::int32_t>(n));
  }
  out.with_lines += any ? 1 : 0;
}

}  // namespace

TalkLines find_talk_lines(const fs::path& place) {
  TalkLines out;
  std::error_code ec;
  out.place = fs::exists(place, ec);
  if (fs::is_directory(place, ec)) {
    for (const fs::path& path : reports_in(place, out.cut)) add(path, out);
  } else if (out.place) {
    add(place, out);
  }
  std::sort(out.numbers.begin(), out.numbers.end());
  out.numbers.erase(std::unique(out.numbers.begin(), out.numbers.end()), out.numbers.end());
  return out;
}

}  // namespace en::dk::cmd
