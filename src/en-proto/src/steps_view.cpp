// The steps' words between the launcher and EldenNet: see steps_view.hpp.
#include "en/proto/steps_view.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>

namespace en::proto::steps {

namespace {

constexpr char kSigns[] = {'l', 'n', 'd', 'w', 's'};
constexpr char kTab = '\t';

void add(std::string& line, std::string_view text) {
  for (const char c : text) line += c == '\n' || c == '\r' || c == kTab || c == '\0' ? ' ' : c;
}

void part(std::string& out, char letter, std::string_view text) {
  if (text.empty()) return;
  std::string line(1, letter);
  add(line, text);
  line += '\n';
  if (out.size() + line.size() <= kTextMax) out += line;
}

// "T1 0 3 0 9\tA note. ...": whether the keys go into it, the two places, the heading. Its lines follow, "L." and the
// words of each, which may be none.
void typing_part(std::string& out, const Typing& t) {
  std::string head(1, t.live ? '1' : '0');
  for (const std::uint32_t n : {t.from.line, t.from.letter, t.to.line, t.to.letter}) head += ' ' + std::to_string(n);
  std::string all = "T" + head + kTab;
  add(all, t.heading);
  all += '\n';
  for (const std::string& l : t.lines) {
    all += "L.";
    add(all, l);
    all += '\n';
  }
  if (out.size() + all.size() <= kTextMax) out += all;
}

std::optional<Typing> typing_from(std::string_view rest) {
  const std::size_t tab = rest.find(kTab);
  if (tab == std::string_view::npos || rest.front() < '0' || rest.front() > '1') return std::nullopt;
  Typing t;
  t.live = rest.front() == '1';
  t.heading = rest.substr(tab + 1);
  std::string_view numbers = rest.substr(1, tab - 1);
  std::array<std::uint32_t, 4> at{};
  for (std::uint32_t& n : at) {
    if (numbers.empty() || numbers.front() != ' ') return std::nullopt;
    numbers.remove_prefix(1);
    const auto [end, error] = std::from_chars(numbers.data(), numbers.data() + numbers.size(), n);
    if (error != std::errc{}) return std::nullopt;
    numbers.remove_prefix(static_cast<std::size_t>(end - numbers.data()));
  }
  t.from = {at[0], at[1]};
  t.to = {at[2], at[3]};
  return t;
}

}  // namespace

std::string to_text(const View& v) {
  std::string out;
  part(out, 'H', v.heading);
  if (v.typing) typing_part(out, *v.typing);
  if (v.left) part(out, 'D', "left");
  for (const std::string& w : v.words) part(out, 'W', w);
  part(out, 'B', v.brief);
  for (const std::string& key : v.keys) part(out, 'K', key);
  part(out, 'F', v.foot);
  part(out, 'N', v.note);
  part(out, 'Q', v.question);
  part(out, 'S', v.said);
  for (const Row& r : v.rows) {
    std::string line(1, 'R');
    line += kSigns[static_cast<std::size_t>(r.sign)];
    add(line, r.timer);
    line += kTab;
    add(line, r.title);
    if (!r.said.empty()) {
      line += kTab;
      add(line, r.said);
    }
    line += '\n';
    if (out.size() + line.size() > kTextMax) break;
    out += line;
  }
  return out;
}

View from_text(std::string_view text) {
  View v;
  while (!text.empty()) {
    const std::size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(text.size(), end + 1));
    if (line.size() < 2) continue;
    const std::string_view rest = line.substr(1);
    switch (line.front()) {
      case 'H': v.heading = rest; break;
      case 'W': v.words.emplace_back(rest); break;
      case 'B': v.brief = rest; break;
      case 'K': v.keys.emplace_back(rest); break;
      case 'F': v.foot = rest; break;
      case 'N': v.note = rest; break;
      case 'Q': v.question = rest; break;
      case 'S': v.said = rest; break;
      case 'D': v.left = rest == "left"; break;
      case 'T': v.typing = typing_from(rest); break;
      case 'L':
        if (v.typing) v.typing->lines.emplace_back(rest.substr(1));
        break;
      case 'R': {
        const auto* const sign = std::find(std::begin(kSigns), std::end(kSigns), rest.front());
        const std::size_t tab = rest.find(kTab);
        if (sign == std::end(kSigns) || tab == std::string_view::npos) break;
        Row r;
        r.sign = static_cast<Sign>(sign - std::begin(kSigns));
        r.timer = rest.substr(1, tab - 1);
        const std::size_t next = rest.find(kTab, tab + 1);
        r.title = rest.substr(tab + 1, next == std::string_view::npos ? next : next - tab - 1);
        if (next != std::string_view::npos) r.said = rest.substr(next + 1);
        v.rows.push_back(std::move(r));
        break;
      }
      default: break;
    }
  }
  return v;
}

void prepare(Share& s, std::uint32_t game_pid) noexcept {
  s.version = kVersion;
  s.size = static_cast<std::uint32_t>(kShareSize);
  s.game_pid = game_pid;
  s.magic.store(kMagic, std::memory_order_release);
}

bool valid(const Share& s) noexcept {
  return s.magic.load(std::memory_order_acquire) == kMagic && s.version == kVersion && s.size == kShareSize;
}

void put(Share& s, std::string_view text) noexcept {
  text = text.substr(0, kTextMax);
  const std::uint32_t turn = s.turn.load(std::memory_order_relaxed) & ~1u;
  s.turn.store(turn + 1, std::memory_order_relaxed);
  std::atomic_thread_fence(std::memory_order_release);
  for (std::size_t i = 0; i * 4 < text.size(); ++i) {
    std::uint32_t word = 0;
    std::memcpy(&word, text.data() + i * 4, std::min<std::size_t>(4, text.size() - i * 4));
    s.words[i].store(word, std::memory_order_relaxed);
  }
  s.length.store(static_cast<std::uint32_t>(text.size()), std::memory_order_relaxed);
  s.turn.store(turn + 2, std::memory_order_release);
}

std::optional<std::string> take(const Share& s, std::uint32_t& seen) {
  const std::uint32_t turn = s.turn.load(std::memory_order_acquire);
  if (turn == seen || (turn & 1u) != 0) return std::nullopt;
  const std::size_t length = std::min<std::size_t>(s.length.load(std::memory_order_relaxed), kTextMax);
  std::string out(length, '\0');
  for (std::size_t i = 0; i * 4 < length; ++i) {
    const std::uint32_t word = s.words[i].load(std::memory_order_relaxed);
    std::memcpy(out.data() + i * 4, &word, std::min<std::size_t>(4, length - i * 4));
  }
  std::atomic_thread_fence(std::memory_order_acquire);
  if (s.turn.load(std::memory_order_relaxed) != turn) return std::nullopt;  // written meanwhile: the next look has it
  seen = turn;
  return out;
}

bool in_picture(const Share& s, std::uint64_t now_ms) noexcept {
  const std::uint64_t at = s.drawn_ms.load(std::memory_order_relaxed);
  return at != 0 && now_ms <= at + kFreshMs;
}

}  // namespace en::proto::steps
