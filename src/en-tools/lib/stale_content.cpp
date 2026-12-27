#include "stale_content.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>
#include <utility>

#include "en/core/core.hpp"  // builtin_content

namespace en::tools {

namespace fs = std::filesystem;

namespace {

std::string without_returns(std::string s) {
  s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
  return s;
}

}  // namespace

std::vector<std::string> stale_content(const fs::path& content) {
  std::error_code ec;
  if (!fs::is_directory(content, ec)) return {};
  std::vector<std::string> out;
  std::set<std::string> held;
  std::set<std::pair<std::string, std::string>> kinds;  // a folder and an extension the program holds files of
  for (const core::ContentFile& f : core::builtin_content()) {
    held.insert(f.path);
    const std::size_t slash = f.path.rfind('/');
    // The content folder's own files are left out: one of them is another part's (models.toml).
    if (slash != std::string::npos) kinds.emplace(f.path.substr(0, slash), fs::path(f.path).extension().string());
    std::ifstream in(content / fs::path(f.path), std::ios::binary);
    const std::string there{std::istreambuf_iterator<char>(in), {}};
    if (!in.is_open() || without_returns(there) != without_returns(f.text)) out.push_back(f.path);
  }
  for (const auto& [folder, kind] : kinds) {
    for (const fs::directory_entry& e : fs::directory_iterator(content / fs::path(folder), ec)) {
      const std::string name = folder + "/" + e.path().filename().string();
      if (e.path().extension().string() == kind && !held.contains(name)) out.push_back(name);
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::string stale_note(const std::vector<std::string>& files) {
  if (files.empty()) return {};
  const std::string many = files.size() == 1 ? "1 file: " : std::to_string(files.size()) + " files, the first ";
  return "note: this engine was built from other content than content/eldenring here (" + many + files.front() +
         "); scenes play the built-in one, so build the engine again";
}

}  // namespace en::tools
