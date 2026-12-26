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
  static constexpr auto kEnds = std::to_array<std::wstring_view>({L".wav", L".mp3", L".xwm", L".fuz"});
  if (name.size() < 5) return false;
  const std::wstring_view end = name.substr(name.size() - 4);
  return std::ranges::any_of(kEnds, [&](std::wstring_view e) { return std::ranges::equal(end, e, {}, small); });
}

std::uint32_t PutIn::number(std::wstring_view name) noexcept {
  if (name.size() < 5 || name.size() > 14 || name[0] == L'0') return 0;
  if (!std::ranges::equal(name.substr(name.size() - 4), std::wstring_view(L".wav"), {}, small)) return 0;
  std::uint64_t n = 0;
  for (const wchar_t c : name.substr(0, name.size() - 4)) {
    if (c < L'0' || c > L'9') return 0;
    n = n * 10 + static_cast<std::uint64_t>(c - L'0');
  }
  return n > UINT32_MAX ? 0 : static_cast<std::uint32_t>(n);
}

std::optional<std::string> PutIn::look(std::string_view person, std::uint64_t now) {
  if (person != person_) {
    person_ = person;
    before_.clear();
    last_.clear();
    next_ = 0;
  }
  if (person_.empty() || now < next_ || now < rests_until_) return std::nullopt;
  next_ = now + kEveryMs;
  return person_;
}

std::optional<PutIn::File> PutIn::seen(std::string_view person, std::vector<File> files) {
  if (person != person_) return std::nullopt;  // another page has been opened since
  std::ranges::sort(files, {}, &File::name);
  const std::vector<File> before = std::exchange(before_, std::move(files));
  const File* first = nullptr;
  for (const File& f : before_) {
    if (f.size == 0 || std::ranges::find(before, f) == before.end()) continue;
    if (std::ranges::any_of(tried_, [&](const Tried& t) { return t.person == person && t.file == f; })) continue;
    if (first == nullptr) first = &f;
    if (f.name <= last_) continue;
    first = &f;
    break;
  }
  if (first == nullptr) return std::nullopt;
  last_ = first->name;
  return *first;
}

void PutIn::tried(std::string_view person, File file) {
  if (tried_.size() >= kTriedMost) tried_.erase(tried_.begin());
  tried_.push_back({std::string(person), std::move(file)});
}

}  // namespace en::voice
