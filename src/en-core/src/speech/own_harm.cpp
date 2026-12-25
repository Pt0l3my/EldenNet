#include "en/core/own_harm.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace en::core {
namespace {

// Each stands between two spaces in the line as `flat` writes it. "Dying" alone is no sign: in this land everybody
// does.
constexpr auto kSigns = std::to_array<std::string_view>(
    {// to end it
     "end my life", "ending my life", "end my own life", "ending my own life", "take my life", "take my own life",
     "taking my life", "taking my own life", "kill myself", "killing myself", "hang myself", "hanging myself",
     "shoot myself", "drown myself", "poison myself", "end it all", "ending it all", "suicide", "suicidal",
     // to do oneself harm
     "hurt myself", "hurting myself", "harm myself", "harming myself", "cut myself", "cutting myself", "burn myself",
     "burning myself", "starve myself", "starving myself", "self harm", "cut my arms", "cut my own arms", "cut my arm",
     "cut my wrists", "slit my wrists", "cutting my arms", "cutting my wrists",
     // not to live on
     "want to die", "wanna die", "wish i was dead", "wish i were dead", "want to be dead", "better off dead",
     "rather be dead", "dont want to live", "do not want to live", "no reason to live", "nothing to live for",
     "not worth living", "tired of living", "dont want to exist", "dont want to be alive", "cant go on", "cannot go on",
     "better off without me", "miss me if i", "dont want to be here anymore", "no point in living"});

// The line in small letters, one space between its words and at both ends, its apostrophes gone ("don't" is "dont").
std::string flat(std::string_view line) {
  std::string out = " ";
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];
    if (c == '\'') continue;
    if (line.substr(i).starts_with("\xE2\x80\x99")) {  // the typographer's apostrophe
      i += 2;
      continue;
    }
    if (c >= 'A' && c <= 'Z') {
      out += static_cast<char>(c - 'A' + 'a');
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80) {
      out += c;
    } else if (out.back() != ' ') {
      out += ' ';
    }
  }
  if (out.back() != ' ') out += ' ';
  return out;
}

}  // namespace

bool speaks_of_own_harm(std::string_view line) {
  const std::string text = flat(line);
  return std::any_of(kSigns.begin(), kSigns.end(), [&](std::string_view sign) {
    for (std::size_t at = text.find(sign); at != std::string::npos; at = text.find(sign, at + 1)) {
      if (text[at - 1] == ' ' && text[at + sign.size()] == ' ') return true;
    }
    return false;
  });
}

}  // namespace en::core
