// The game's own lines for the talk at hand, to be said in the person's own words (O267; proposal 0018; dll.hpp): what
// the core wants to know (Outputs::talk_want) and what it is told (CoreInput::GameLines), both on T6.
//
// - Whoever reads the game's own talk scripts and text is the reader, a process of its own (O73). Until its messages
//   carry a talk's lines, nobody answers here in a player's build, and the feature does nothing.
// - A probe build answers from the tests' file, at the path ELDENNET_TEST_LINES names: one person's talk, as the reader
//   would give it, in words of the tests' own. {"roads": [{"after": [answers chosen], "lines": [{"id", "text"}],
//   "answers": [{"answer", "text", "lines": [...]}]}]}. A road that isn't there has no lines.
// - The words are the game's: in memory alone, never in a log. The log has how many lines, by numbers.
#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"

#if EN_PROBE
#include <nlohmann/json.hpp>
#endif

namespace eldennet {

using en::shell::Line;

namespace {

// T6's alone. (std::optional's own constructor is constexpr: nothing runs when the DLL is loaded.)
constinit std::optional<en::core::TalkWant> g_want{};
constinit bool g_asked = false;  // since the last answer

#if EN_PROBE
std::vector<en::core::GameLine> lines_of(const nlohmann::json& in) {
  std::vector<en::core::GameLine> out;
  for (const nlohmann::json& l : in) out.push_back({l.at("id").get<std::uint32_t>(), l.at("text").get<std::string>()});
  return out;
}

std::optional<en::core::CoreInput::GameLines> from_file(const en::core::TalkWant& want) {
  wchar_t path[1024];
  const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_LINES", path, 1024);
  if (n == 0 || n >= 1024) return std::nullopt;
  std::ifstream f(std::filesystem::path(std::wstring(path, n)), std::ios::binary);
  const nlohmann::json all = nlohmann::json::parse(std::string(std::istreambuf_iterator<char>(f), {}));
  en::core::CoreInput::GameLines out;
  out.body = want.body;
  out.talk = want.talk;
  out.choices = static_cast<std::uint32_t>(want.chosen.size());
  for (const nlohmann::json& road : all.at("roads")) {
    if (road.at("after").get<std::vector<std::int64_t>>() != want.chosen) continue;
    out.ahead = lines_of(road.at("lines"));
    if (!road.contains("answers")) continue;
    for (const nlohmann::json& a : road["answers"]) {
      out.answers.push_back(
          {a.at("answer").get<std::int64_t>(), a.at("text").get<std::string>(), lines_of(a.at("lines"))});
    }
  }
  return out;
}
#endif

}  // namespace

void lines_want(const std::optional<en::core::TalkWant>& want) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (want == g_want) return;
    g_want = want;
    g_asked = want.has_value();
    if (want) log(Line("game_lines").word("what", "wanted").num("talk", want->talk).num("chosen", want->chosen.size()));
  });
}

std::optional<en::core::CoreInput::GameLines> lines_tick() noexcept {
  std::optional<en::core::CoreInput::GameLines> out;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (!std::exchange(g_asked, false)) return;
#if EN_PROBE
    out = from_file(*g_want);
#endif
    if (!out) return;
    log(Line("game_lines").word("what", "known").num("talk", out->talk).num("chosen", out->choices)
            .num("lines", out->ahead.size()).num("answers", out->answers.size()));
  });
  return out;
}

}  // namespace eldennet
