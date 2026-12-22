#pragma once
// What the devkit's commands share: the disclosure, a usage problem, and files read and written whole.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "en/gal/report.hpp"

namespace en::dk::cmd {

inline constexpr std::uint64_t kMaxExeBytes = 1ull << 30;
inline constexpr unsigned kMaxThreads = 32;

void show_disclosure(std::FILE* to);  // proposal 0002 §2.4
void show_usage(std::FILE* to);

// Says what was wrong, without repeating what was given (it may be a path), then the usage. Answers the exit code, 2.
int usage(const char* problem);

[[nodiscard]] std::optional<unsigned> number(const std::string& text, unsigned max);
[[nodiscard]] unsigned usual_threads();  // one fewer than the processor has

[[nodiscard]] std::optional<std::vector<std::byte>> read_file(const std::filesystem::path& path, std::uint64_t max);
[[nodiscard]] bool write_file(const std::filesystem::path& path, const std::string& text);

// Checks a report with the lint and writes it: 0, or the exit code with its reason said (5 refused, 6 not written).
int put_report(const proto::Expected<std::string, gal::report::Problem>& text, const gal::report::Vocabulary& vocabulary,
               const std::string& out);

int run_keys(int argc, char** argv);
int run_check(int argc, char** argv);
int run_map(int argc, char** argv);
int run_text(int argc, char** argv);

}  // namespace en::dk::cmd
