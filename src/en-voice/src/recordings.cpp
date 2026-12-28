#include "en/voice/recordings.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "en/proto/blake3.hpp"

namespace en::voice {

namespace {

std::string_view trimmed(std::string_view s) {
  constexpr std::string_view kBlank = " \t\r";
  const std::size_t from = s.find_first_not_of(kBlank);
  return from == std::string_view::npos ? std::string_view() : s.substr(from, s.find_last_not_of(kBlank) - from + 1);
}

char small(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }

// The Latin letters with an accent that names carry, U+00C0 to U+00FF, without it: C3 and a byte.
constexpr std::string_view kLatin = "aaaaaaaceeeeiiiidnooooo_ouuuuypsaaaaaaaceeeeiiiidnooooo_ouuuuypy";

// The letter at `i` as it is compared, and `i` behind it.
char next_plain(std::string_view s, std::size_t& i) noexcept {
  const char c = s[i++];
  if (static_cast<unsigned char>(c) != 0xC3 || i == s.size()) return small(c);
  return kLatin[static_cast<unsigned char>(s[i++]) & 0x3Fu];
}

// How much of `text` is `name`, from its beginning; 0: it isn't.
std::size_t begins_with(std::string_view text, std::string_view name) noexcept {
  std::size_t at = 0;
  for (std::size_t i = 0; i < name.size();) {
    if (at >= text.size() || next_plain(text, at) != next_plain(name, i)) return 0;
  }
  return at;
}

// Whether a word goes on at `i`: a letter or a digit, and one with an accent (U+0080 to U+07FF); a dash or a curved
// quotation mark is none.
bool letter_at(std::string_view s, std::size_t i) noexcept {
  if (i >= s.size()) return false;
  const auto c = static_cast<unsigned char>(s[i]);
  return (c >= '0' && c <= '9') || (small(s[i]) >= 'a' && small(s[i]) <= 'z') || (c >= 0xC3 && c <= 0xDF);
}

bool letter_before(std::string_view s, std::size_t i) noexcept {
  if (i == 0) return false;
  const auto c = static_cast<unsigned char>(s[i - 1]);
  return (c & 0xC0u) == 0x80u ? i >= 2 && letter_at(s, i - 2) : letter_at(s, i - 1);
}

}  // namespace

std::string voice_name(std::string_view name) {
  std::string out;
  bool lost = false, gap = false;
  for (std::size_t i = 0; i < name.size() && out.size() < 60;) {
    const char first = name[i];
    const bool sharp = name.substr(i, 2) == "\xC3\x9F";  // the German one, which is two
    char c = first;
    if (static_cast<unsigned char>(first) >= 0x80) {
      std::size_t at = i;
      c = next_plain(name, at);
      const bool latin = static_cast<unsigned char>(first) == 0xC3 && at > i + 1 && c != '_';
      if (!latin) {
        lost = lost || (static_cast<unsigned char>(first) >= 0xC3 && static_cast<unsigned char>(first) != 0xE2);
        c = ' ';
        ++i;
      } else {
        // The capitals stand in the first half of the letters, and at its end the sharp s.
        if (static_cast<unsigned char>(name[i + 1]) < 0x9F) c = static_cast<char>(c - ('a' - 'A'));
        i = at;
      }
    } else {
      ++i;
    }
    if (c == '\'') continue;
    if (c != '-' && !letter_at(std::string_view(&c, 1), 0)) {
      gap = !out.empty();
      continue;
    }
    if (std::exchange(gap, false)) out += ' ';
    out += c;
    if (sharp) out += c;
  }
  if (!lost && !out.empty()) return out;
  proto::Blake3 hash;
  hash.update(name);
  const proto::Blake3::Digest d = hash.finish();
  return "Voice " + std::to_string(d[0] * 65536u + d[1] * 256u + d[2]);
}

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

Given give(std::span<const Recording> recordings, std::span<const Person> people,
           const std::map<std::string, std::shared_ptr<const Sample>, std::less<>>& game) {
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
  for (const Person& p : people) {
    if (const auto it = game.find(p.id); it != game.end() && it->second && g.samples.try_emplace(p.id, it->second).second) {
      ++g.from_game;
    }
  }
  return g;
}

std::vector<Said> read_names(std::string_view text) {
  std::vector<Said> out;
  if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
  while (!text.empty() && out.size() < kNamesMost) {
    const std::size_t end = std::min(text.find('\n'), text.size());
    std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    line = line.substr(0, line.find('#'));
    const std::size_t is = line.find('=');
    if (is == std::string_view::npos) continue;
    const std::string_view name = trimmed(line.substr(0, is)), as = trimmed(line.substr(is + 1));
    const auto good = [](std::string_view s) {
      return !s.empty() && s.size() <= kNameMaxBytes &&
             std::none_of(s.begin(), s.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; });
    };
    if (!good(name) || !good(as)) continue;
    if (std::any_of(out.begin(), out.end(), [&](const Said& s) { return begins_with(s.name, name) == s.name.size(); })) continue;
    out.push_back({std::string(name), std::string(as)});
  }
  return out;
}

std::string as_said(std::string_view text, std::span<const Said> names) {
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    const Said* best = nullptr;
    std::size_t length = 0;
    if (!letter_before(text, i)) {
      for (const Said& s : names) {
        const std::size_t n = begins_with(text.substr(i), s.name);
        if (n > length && !letter_at(text, i + n)) best = &s, length = n;
      }
    }
    if (best == nullptr) {
      out += text[i++];
      continue;
    }
    out += best->as;
    i += length;
  }
  return out;
}

}  // namespace en::voice
