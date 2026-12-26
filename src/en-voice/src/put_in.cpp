#include "en/voice/put_in.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace en::voice {

namespace {

wchar_t small(wchar_t c) noexcept { return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c - L'A' + L'a') : c; }

}  // namespace

bool PutIn::theirs(std::wstring_view name) noexcept {
  static constexpr auto kEnds = std::to_array<std::wstring_view>({L".wav", L".mp3", L".xwm", L".fuz"});
  if (name.size() < 5) return false;
  const std::wstring_view end = name.substr(name.size() - 4), stem = name.substr(0, name.size() - 4);
  if (!std::ranges::any_of(kEnds, [&](std::wstring_view e) { return std::ranges::equal(end, e, {}, small); })) return false;
  const bool number = std::ranges::all_of(stem, [](wchar_t c) { return c >= L'0' && c <= L'9'; });
  return !(number && small(end[1]) == L'w');
}

std::optional<std::string> PutIn::look(std::string_view person, std::uint64_t now) {
  if (person != person_) {
    person_ = person;
    before_.clear();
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
  for (const File& f : before_) {
    if (f.size == 0 || std::ranges::find(before, f) == before.end()) continue;
    const bool old = std::ranges::any_of(tried_, [&](const Tried& t) { return t.person == person && t.file == f; });
    if (!old) return f;
  }
  return std::nullopt;
}

void PutIn::tried(std::string_view person, File file) {
  if (tried_.size() >= kTriedMost) tried_.erase(tried_.begin());
  tried_.push_back({std::string(person), std::move(file)});
}

}  // namespace en::voice
