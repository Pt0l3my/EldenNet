// join.hpp: what comes of a start of the player's own.
#include "en/launcher/join.hpp"

#include <algorithm>
#include <cwctype>
#include <utility>

#include "en/launcher/installs.hpp"
#include "en/launcher/record.hpp"
#include "en/launcher/steam.hpp"

namespace en::launcher {

namespace {

constexpr std::string_view kAntiCheat = "start_protected_game.exe";

bool named(std::string_view a, std::string_view b) {
  const ProcessEntry one{std::string(a), 0, 0};
  return running(std::span(&one, 1), b);
}

}  // namespace

std::string_view to_string(JoinEnd e) noexcept {
  switch (e) {
    case JoinEnd::Game:
      return "game";
    case JoinEnd::OtherCopy:
      return "other_copy";
    case JoinEnd::AntiCheat:
      return "anti_cheat";
    case JoinEnd::NoGame:
      return "no_game";
    case JoinEnd::NotStarted:
      return "not_started";
    case JoinEnd::NotReady:
      return "not_ready";
    case JoinEnd::Stopped: return "stopped";
    case JoinEnd::Closed:
      return "closed";
  }
  return "unknown";
}

JoinLook::JoinLook(std::filesystem::path exe, std::vector<std::uint32_t> before, JoinLimits limits)
    : exe_(std::move(exe)), name_(path_to_utf8(exe_.filename())), known_(std::move(before)), limits_(limits) {}

bool JoinLook::asks(std::uint32_t pid, std::string_view name) const {
  if (std::find(known_.begin(), known_.end(), pid) != known_.end()) return false;
  return named(name, name_) || named(name, kAntiCheat);
}

std::optional<JoinEnd> JoinLook::saw(const Seen& p) {
  if (!asks(p.pid, p.name)) return std::nullopt;
  known_.push_back(p.pid);
  if (named(p.name, kAntiCheat)) return JoinEnd::AntiCheat;
  pid_ = p.pid;
  if (!p.file) return JoinEnd::Closed;
  return same_copy(*p.file, exe_) ? JoinEnd::Game : JoinEnd::OtherCopy;
}

std::optional<JoinEnd> JoinLook::at(std::uint64_t now_ms, bool runs) {
  if (runs) {
    ended_ms_.reset();
  } else if (!ended_ms_) {
    ended_ms_ = now_ms;
  }
  if (ended_ms_ && now_ms - *ended_ms_ >= limits_.after_end_ms) return JoinEnd::NoGame;
  if (now_ms >= limits_.at_most_ms) return JoinEnd::NoGame;
  return std::nullopt;
}

std::wstring quoted_argument(std::wstring_view arg) {
  if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring_view::npos) return std::wstring(arg);
  std::wstring out = L"\"";
  std::size_t slashes = 0;
  for (const wchar_t c : arg) {
    if (c == L'\\') {
      ++slashes;
      continue;
    }
    out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
    slashes = 0;
    out.push_back(c);
  }
  out.append(slashes * 2, L'\\');
  out.push_back(L'"');
  return out;
}

StarterCall starter_call(const std::filesystem::path& file, const std::vector<std::string>& args) {
  std::wstring ending = file.extension().wstring();
  std::transform(ending.begin(), ending.end(), ending.begin(), [](wchar_t c) { return std::towlower(c); });
  StarterCall c;
  c.interpreter = ending == L".bat" || ending == L".cmd";
  if (c.interpreter) {
    // /d: no start commands of the user's; /s: the outer marks go and the rest stands as it is. By its name in its own
    // folder, so that no letter of the folders' names means anything to the interpreter. It takes no arguments of ours.
    c.line = L"cmd.exe /d /s /c \"\".\\" + file.filename().wstring() + L"\"\"";
    return c;
  }
  c.line = quoted_argument(file.wstring());
  for (const std::string& a : args) c.line += L" " + quoted_argument(path_from_utf8(a).wstring());
  return c;
}

}  // namespace en::launcher
