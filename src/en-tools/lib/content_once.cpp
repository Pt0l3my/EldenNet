// The content's parts made once for each set of files (content_once.hpp).
#include "content_once.hpp"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string_view>

namespace en::tools {
namespace {

constexpr std::size_t kKept = 4;  // the shipped content, and a few scenarios' overrides or arms beside it

struct Key {
  std::uint64_t hash = 14695981039346656037ull;  // FNV-1a, 64 bits
  std::uint64_t bytes = 0;
  std::size_t files = 0;
  core::Realm realm = core::Realm::Game;

  void add(std::string_view s) noexcept {
    for (const char ch : s) hash = (hash ^ static_cast<unsigned char>(ch)) * 1099511628211ull;
    hash = (hash ^ 0xFFu) * 1099511628211ull;  // no byte of UTF-8: where one text ends and the next begins
    bytes += s.size();
  }
  friend bool operator==(const Key&, const Key&) = default;
};

struct Made {
  Key key;
  std::shared_ptr<const core::ContentParts> parts;
};

}  // namespace

std::shared_ptr<const core::ContentParts> content_once(std::span<const core::ContentFile> files, core::Realm realm,
                                                       std::vector<core::ContentError>& errors) {
  Key key;
  key.files = files.size();
  key.realm = realm;
  for (const core::ContentFile& f : files) {
    key.add(f.path);
    key.add(std::string_view(f.origin == core::ContentOrigin::Shipped ? "s" : "o"));
    key.add(f.text);
  }
  static std::mutex mutex;
  static std::deque<Made> made;  // the newest used last
  const std::lock_guard lock(mutex);
  const auto it = std::find_if(made.begin(), made.end(), [&](const Made& m) { return m.key == key; });
  if (it != made.end()) {
    std::rotate(it, it + 1, made.end());
    return made.back().parts;
  }
  auto parts = core::make_content(files, realm);
  if (!parts) {
    errors = std::move(parts.error());
    return nullptr;
  }
  if (made.size() == kKept) made.pop_front();
  made.push_back(Made{key, std::make_shared<const core::ContentParts>(std::move(*parts))});
  return made.back().parts;
}

}  // namespace en::tools
