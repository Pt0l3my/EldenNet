// The player's addressee (NPC §9.2; O97, O164): the decision call's options, labels and messages.
#include "en/core/addressee.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <map>
#include <memory>

#include <nlohmann/json.hpp>

#include "en/prompt/environment.hpp"
#include "en/prompt/messages.hpp"

namespace en::core {

namespace {

using nlohmann::json;

// One code point of a text: its value as compared (lower case, accents aside) and its bytes in the text.
struct Unit {
  std::uint32_t folded = 0;
  std::size_t begin = 0, end = 0;
};

// Latin-1's letters U+00C0 to U+00FF without their accents, in lower case; a blank keeps the code point as it is.
constexpr std::string_view kLatin1 = "aaaaaa ceeeeiiiidnooooo ouuuuy  aaaaaa ceeeeiiiidnooooo ouuuuy y";
static_assert(kLatin1.size() == 64);

std::uint32_t fold(std::uint32_t cp) {
  if (cp >= 'A' && cp <= 'Z') return cp - 'A' + 'a';
  if (cp >= 0xC0 && cp <= 0xFF && kLatin1[cp - 0xC0] != ' ') return static_cast<unsigned char>(kLatin1[cp - 0xC0]);
  if (cp == '-') return ' ';
  return cp;
}

// The text's code points, a byte that starts no valid sequence standing for itself.
std::vector<Unit> units(std::string_view s) {
  std::vector<Unit> out;
  std::size_t i = 0;
  while (i < s.size()) {
    const auto b = static_cast<unsigned char>(s[i]);
    std::size_t n = b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : (b >> 3) == 0x1E ? 4 : 1;
    if (i + n > s.size()) n = 1;
    std::uint32_t cp = n == 1 ? b : n == 2 ? (b & 0x1Fu) : n == 3 ? (b & 0x0Fu) : (b & 0x07u);
    for (std::size_t k = 1; k < n; ++k) {
      const auto c = static_cast<unsigned char>(s[i + k]);
      if ((c & 0xC0) != 0x80) {
        n = 1;
        cp = b;
        break;
      }
      cp = (cp << 6) | (c & 0x3Fu);
    }
    out.push_back(Unit{fold(cp), i, i + n});
    i += n;
  }
  return out;
}

// A letter or digit for the whole-word test: ASCII's, and every code point beyond ASCII.
bool word(std::uint32_t cp) {
  return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9') || cp >= 0x80;
}

// Words of a longer name that call nobody by themselves: titles, trades and kin, in lower case.
constexpr std::string_view kNoNames[] = {
    "beast",   "blade",    "brother",  "captain",  "commander", "count",    "countess", "eater",   "elder",
    "father",  "finger",   "general",  "golden",   "great",     "hunter",   "keeper",   "knight",  "lantern",
    "maiden",  "master",   "merchant", "mistress", "mother",    "nomadic",  "prince",   "princess", "prophet",
    "queen",   "scholar",  "servant",  "sister",   "smith",     "smithing", "sorcerer", "sorceress", "uncle",
    "warrior", "wandering", "witch"};

bool calls_nobody(std::string_view w) {
  std::string low(w);
  for (char& c : low) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  return std::find(std::begin(kNoNames), std::end(kNoNames), low) != std::end(kNoNames);
}

// What speaks for an option besides who they are, in the order it counts.
std::string signs(const AddresseeInput& in, const AddresseeOption& o) {
  std::string out;
  const auto add = [&](std::string_view s) {
    if (!out.empty()) out += "; ";
    out += s;
  };
  if (!in.open && o.key == in.target) add("the one the Tarnished is speaking with");
  if (o.key == in.looked) add("the one the Tarnished looks at");
  if (o.key == in.parted) add("the one the Tarnished spoke with a moment ago");
  if (o.companion) add("travels with the Tarnished, unseen");
  if (!o.companion && o.metres > 0) add(std::to_string(o.metres) + " m away");
  return out;
}

std::vector<proto::Message> render(const AddresseeInput& in, std::span<const ContentFile> files,
                                   const std::string& line, const std::optional<std::string>& last) {
  std::map<std::string, std::string> mine;
  for (const ContentFile& f : files) {
    if (f.path.rfind("prompts/decisions/", 0) == 0) mine[f.path] = f.text;
  }
  if (!mine.contains(std::string(kAddresseeTemplate))) return {};
  json options = json::array();
  json keys = json::array();
  for (const AddresseeOption& o : in.options) {
    options.push_back({{"key", o.key},
                       {"summary", o.summary},
                       {"target", !in.open && o.key == in.target},
                       {"signs", signs(in, o)}});
    keys.push_back(o.key);
  }
  const json context = {{"line", line},
                        {"target", in.target},
                        {"open", in.open},
                        {"last_of", in.open ? in.parted : in.target},
                        {"has_last", last.has_value()},
                        {"last", last.value_or(std::string())},
                        {"options", options},
                        {"keys", keys}};
  try {
    const prompt::Environment env(std::make_shared<const prompt::MemorySource>(std::move(mine)));
    std::vector<proto::Message> out;
    for (const prompt::Message& m : env.render(std::string(kAddresseeTemplate), context)) {
      proto::Message msg;
      msg.role = m.role == prompt::Role::system ? proto::Role::System : proto::Role::User;
      for (const prompt::Part& p : m.parts) msg.parts.push_back(proto::Part{p.text, p.cache});
      proto::normalise(msg);
      out.push_back(std::move(msg));
    }
    return out;
  } catch (const std::exception&) {
    return {};  // the built-in layout: the call still goes, with the same records
  }
}

}  // namespace

std::string labelled(std::string_view text, std::span<const std::pair<std::string, std::string>> names) {
  std::vector<std::pair<std::vector<std::uint32_t>, const std::string*>> folded;
  for (const auto& [name, label] : names) {
    std::vector<std::uint32_t> f;
    for (const Unit& u : units(name)) f.push_back(u.folded);
    if (!f.empty()) folded.emplace_back(std::move(f), &label);
  }
  // What two of them would both answer to is nobody's.
  std::vector<bool> shared(folded.size(), false);
  for (std::size_t a = 0; a < folded.size(); ++a) {
    for (std::size_t b = 0; b < folded.size(); ++b) {
      if (folded[a].first == folded[b].first && *folded[a].second != *folded[b].second) shared[a] = true;
    }
  }
  for (std::size_t a = folded.size(); a-- > 0;) {
    if (shared[a]) folded.erase(folded.begin() + static_cast<std::ptrdiff_t>(a));
  }
  std::stable_sort(folded.begin(), folded.end(),
                   [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
  const std::vector<Unit> t = units(text);
  std::string out;
  std::size_t i = 0;
  while (i < t.size()) {
    bool done = false;
    if (i == 0 || !word(t[i - 1].folded)) {
      for (const auto& [f, label] : folded) {
        if (i + f.size() > t.size()) continue;
        if (f.size() == 1) {
          const char c = text[t[i].begin];
          if (c >= 'a' && c <= 'z') continue;                                                        // "d"
          if (i > 0 && t[i - 1].folded == '\'') continue;                                            // "I'D"
          if (i + 2 < t.size() && t[i + 1].folded == '\'' && t[i + 2].folded != 's') continue;  // "D'you"
        }
        bool same = true;
        for (std::size_t k = 0; k < f.size() && same; ++k) same = t[i + k].folded == f[k];
        if (!same || (i + f.size() < t.size() && word(t[i + f.size()].folded))) continue;
        out += *label;
        i += f.size();
        done = true;
        break;
      }
    }
    if (done) continue;
    out.append(text.substr(t[i].begin, t[i].end - t[i].begin));
    ++i;
  }
  return out;
}

std::vector<std::string> called_by(const Persona& p, std::string_view shown) {
  std::vector<std::string> out;
  const auto add = [&](std::string_view n) {
    if (!n.empty() && n != shown && std::find(out.begin(), out.end(), n) == out.end()) out.emplace_back(n);
  };
  for (const std::string& n : p.names()) {
    add(n);
    if (n.find(' ') == std::string::npos) continue;
    for (std::size_t at = 0; at < n.size();) {
      const std::size_t end = std::min(n.find(' ', at), n.size());
      const std::string_view w = std::string_view(n).substr(at, end - at);
      if (units(w).size() >= 5 && w[0] >= 'A' && w[0] <= 'Z' && !calls_nobody(w)) add(w);
      at = end + 1;
    }
  }
  return out;
}

proto::DecisionCall addressee_call(const AddresseeInput& in, std::span<const ContentFile> files) {
  std::vector<std::pair<std::string, std::string>> names;
  for (const AddresseeOption& o : in.options) {
    if (!o.name.empty()) names.emplace_back(o.name, o.key);
    for (const std::string& n : o.also) names.emplace_back(n, o.key);
  }
  const std::string line = labelled(in.line, names);
  const std::optional<std::string> last = in.last ? std::optional<std::string>(labelled(*in.last, names)) : std::nullopt;
  proto::DecisionCall call;
  call.task = std::string(kAddresseeTask);
  call.kind = proto::DecisionKind::Choice;
  call.question = std::string(kAddresseeQuestion);
  call.state.push_back(proto::DecisionRecord{"the Tarnished's line", line});
  if (in.open) {
    call.state.push_back(proto::DecisionRecord{"the Tarnished is speaking with", "no one yet"});
  } else {
    call.state.push_back(proto::DecisionRecord{"the Tarnished is speaking with", in.target});
  }
  if (!in.looked.empty()) call.state.push_back(proto::DecisionRecord{"the Tarnished looks at", in.looked});
  if (!in.parted.empty()) call.state.push_back(proto::DecisionRecord{"the Tarnished spoke a moment ago with", in.parted});
  if (last) {
    call.state.push_back(
        proto::DecisionRecord{"the last line " + (in.open ? in.parted : in.target) + " said to the Tarnished", *last});
  }
  for (const AddresseeOption& o : in.options) {
    std::string text = o.summary.empty() ? std::string("(no summary)") : o.summary;
    if (const std::string s = signs(in, o); !s.empty()) text += " (" + s + ")";
    call.options.push_back(proto::DecisionOption{o.key, std::move(text)});
  }
  call.rule = in.target;
  call.messages = render(in, files, line, last);
  return call;
}

}  // namespace en::core
