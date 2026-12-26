#include "en/voice/put_in.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

namespace en::voice {

namespace {

wchar_t small(wchar_t c) noexcept { return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c - L'A' + L'a') : c; }

}  // namespace

bool PutIn::sound(std::wstring_view name) noexcept {
  static constexpr auto kEnds = std::to_array<std::wstring_view>({L".wav", L".mp3", L".ogg", L".xwm", L".fuz"});
  if (name.size() < 5) return false;
  const std::wstring_view end = name.substr(name.size() - 4);
  return std::ranges::any_of(kEnds, [&](std::wstring_view e) { return std::ranges::equal(end, e, {}, small); });
}

bool PutIn::look(bool open, std::uint64_t now) {
  if (!open) {
    before_.clear();
    next_ = 0;
    return false;
  }
  if (now < next_ || now < rests_until_) return false;
  next_ = now + kEveryMs;
  return true;
}

std::optional<PutIn::File> PutIn::seen(std::vector<File> files) {
  std::ranges::sort(files, {}, &File::name);
  const std::vector<File> before = std::exchange(before_, std::move(files));
  const File* first = nullptr;
  for (const File& f : before_) {
    if (f.size == 0 || std::ranges::find(before, f) == before.end()) continue;
    if (std::ranges::find(tried_, f) != tried_.end()) continue;
    if (first == nullptr) first = &f;
    if (f.name <= last_) continue;
    first = &f;
    break;
  }
  if (first == nullptr) return std::nullopt;
  last_ = first->name;
  return *first;
}

void PutIn::tried(File file) {
  if (tried_.size() >= kTriedMost) tried_.erase(tried_.begin());
  tried_.push_back(std::move(file));
}

}  // namespace en::voice
