#include "say.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace en::dk::cmd {
namespace {

struct Log {
  std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
  std::string before;  // what was said before the file was known
  std::ofstream file;
};
Log& log() {
  static Log one;
  return one;
}

}  // namespace

void detail::put(bool error, std::string_view line, std::span<const Value> values) {
  std::string text;
  for (const Value& v : values) {
    const std::size_t place = line.find("{}");
    text += line.substr(0, place);
    text += v.below_zero ? "-" : "";
    text += v.is_word ? std::string(v.word) : std::to_string(v.number);
    line.remove_prefix(place + 2);
  }
  text += line;

  Log& l = log();
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - l.begin).count();
  std::array<char, 32> when{};
  std::snprintf(when.data(), when.size(), "%7.1f s  ", seconds);
  std::FILE* const to = error ? stderr : stdout;
  std::string kept;
  for (std::string_view rest = text; !rest.empty();) {
    const std::size_t end = std::min(rest.find('\n'), rest.size());
    const std::string one(rest.substr(0, end));
    std::fprintf(to, "devkit: %s\n", one.c_str());
    kept += when.data() + one + "\n";
    rest.remove_prefix(std::min(end + 1, rest.size()));
  }
  std::fflush(to);
  if (l.file.is_open()) {
    l.file << kept << std::flush;
  } else {
    l.before += kept;
  }
}

Word word_of(FaultKind kind) noexcept {
  switch (kind) {
    case FaultKind::NotFound: return "not found";
    case FaultKind::Busy: return "busy";
    case FaultKind::Io: return "a failed read";
    case FaultKind::Malformed: return "malformed";
    case FaultKind::Damaged: return "damaged";
    case FaultKind::TooLarge: return "too large";
    case FaultKind::Unsupported: return "unsupported";
    case FaultKind::NoKey: return "no key";
    case FaultKind::NoOodle: return "no Oodle library";
    case FaultKind::Stopped: break;
  }
  return "stopped";
}

void complain_of(Word what, const Fault& f) {
  complain("{}: {} at {}, {} against {}", what, word_of(f.kind), f.at, f.value, f.bound);
}

std::string log_of(const std::string& report) {
  constexpr std::string_view kEnd = ".json";
  return (report.ends_with(kEnd) ? report.substr(0, report.size() - kEnd.size()) : report) + "-log.txt";
}

void keep_log(const std::string& report) {
  Log& l = log();
  l.file.close();
  l.file.clear();
  l.file.open(std::filesystem::path(log_of(report)), std::ios::binary | std::ios::trunc);
  if (!l.file.is_open()) return complain("the log beside the report can't be written; the console has the lines");
  l.file << "eldennet-engine devkit, build " EN_DK_VERSION "\n" << l.before << std::flush;
  l.before.clear();
}

}  // namespace en::dk::cmd
