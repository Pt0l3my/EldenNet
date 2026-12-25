#include "en/voice/recordings.hpp"

#include <algorithm>
#include <optional>

namespace en::voice {

Recording judge_recording(std::string_view name, std::string_view wav, std::string_view words) {
  Recording r;
  r.name = name;
  if (wav.size() > kSampleMaxBytes) {
    r.is = Recording::Is::TooLarge;
    return r;
  }
  const std::optional<Sound> sound = read_wav(wav);
  if (!sound) {
    r.is = Recording::Is::NotSound;
    return r;
  }
  r.seconds = sound->seconds();
  if (r.seconds < kSampleMinS || r.seconds > kSampleMaxS) {
    r.is = r.seconds < kSampleMinS ? Recording::Is::TooShort : Recording::Is::TooLong;
    return r;
  }
  r.sample = make_sample(wav, words);
  if (!r.sample) r.is = Recording::Is::NotSound;
  r.words = r.sample && !r.sample->words.empty();
  return r;
}

std::string plain_name(std::string_view name) {
  // The Latin letters with an accent that names carry, U+00C0 to U+00FF: C3 and a byte.
  constexpr std::string_view kLatin = "aaaaaaaceeeeiiiidnooooo_ouuuuypsaaaaaaaceeeeiiiidnooooo_ouuuuypy";
  std::string out;
  const auto put = [&](char c) {
    if (c != '_' || (!out.empty() && out.back() != '_')) out += c;
  };
  for (std::size_t i = 0; i < name.size(); ++i) {
    const auto c = static_cast<unsigned char>(name[i]);
    if (c >= 'A' && c <= 'Z') {
      put(static_cast<char>(c + ('a' - 'A')));
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      put(static_cast<char>(c));
    } else if (c == 0xC3 && i + 1 < name.size()) {
      put(kLatin[static_cast<unsigned char>(name[++i]) & 0x3Fu]);
    } else if (c == '\'' || c == 0xCC || c == 0xCD) {
      if (c != '\'') ++i;  // an accent that stands by itself, as some systems write a letter
    } else {
      put('_');
    }
  }
  while (!out.empty() && out.back() == '_') out.pop_back();
  return out;
}

Given give(std::span<const Recording> recordings, std::span<const Person> people) {
  Given g;
  for (const Recording& r : recordings) {
    std::string& whose = g.whose.emplace_back();
    const std::string name = plain_name(r.name);
    if (name.empty()) continue;
    if (name == kEveryone) {
      whose = kEveryone;
      if (!g.everyone) g.everyone = r.sample;
      continue;
    }
    auto it = std::find_if(people.begin(), people.end(), [&](const Person& p) { return plain_name(p.id) == name; });
    if (it == people.end()) {
      it = std::find_if(people.begin(), people.end(), [&](const Person& p) { return plain_name(p.name) == name; });
    }
    if (it == people.end()) continue;
    whose = it->id;
    if (r.sample) g.samples.try_emplace(it->id, r.sample);
  }
  return g;
}

}  // namespace en::voice
