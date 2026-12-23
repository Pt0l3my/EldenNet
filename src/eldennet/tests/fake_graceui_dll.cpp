// A graceui.dll for the tests of the dashboard with the game closed where no GraceUI build is to be had: en-overlay's
// fake (fake_grace.hpp) behind GraceUI's two exports, serving nobody, with a view's part played from a file. It draws
// nothing and opens no port: what GraceUI itself does with the pages is the graceui cases' to test.
//
// script.txt beside the DLL, read as EldenNet first asks for events; a step is a line, each done in EldenNet's own poll
// (T6):
//   watch TOPIC            a view opens the topic
//   unwatch TOPIC
//   cmd NAME ARGS          a view's command, its args as JSON
//   until TOPIC TEXT       waits for a newest frame of the topic that holds the text
//   wait MS
//   # ...                  nothing
// played.txt beside it: `frame ...` for each frame as it is published, `answer NAME ...` for each command's result,
// `step ...` as each step is done, and `done`.
#include <windows.h>

#include <cstdint>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "fake_grace.hpp"

namespace {

fake::Grace* g_grace = nullptr;
HMODULE g_self = nullptr;
decltype(GraceUiApi1::poll) g_poll = nullptr;

struct Play {
  bool begun = false;
  std::vector<std::string> steps;
  std::size_t at = 0;
  std::size_t frames = 0;
  std::uint64_t since = 0;                      // the step's first look
  std::map<std::uint64_t, std::string> asked;  // the commands that wait for their answers
  std::ofstream out;
};
Play* g_play = nullptr;

std::wstring beside(const wchar_t* name) {
  std::wstring path(32'768, L'\0');
  path.resize(GetModuleFileNameW(g_self, path.data(), static_cast<DWORD>(path.size())));
  return path.substr(0, path.find_last_of(L'\\') + 1) + name;
}

// The word at the front of `line`, taken off it.
std::string word(std::string& line) {
  const std::size_t cut = line.find(' ');
  const std::string out = line.substr(0, cut);
  line = cut == std::string::npos ? std::string() : line.substr(cut + 1);
  return out;
}

bool step(Play& p, std::string line) {
  fake::Grace& g = *g_grace;
  const std::string what = word(line);
  if (what == "watch") {
    g.watch(line);
  } else if (what == "unwatch") {
    g.unwatch(line);
  } else if (what == "cmd") {
    const std::string name = word(line);
    p.asked[g.command(name, line)] = name;
  } else if (what == "until") {
    const std::vector<std::string> all = g.published_of(word(line));
    return !all.empty() && all.back().find(line) != std::string::npos;
  } else if (what == "wait") {
    return GetTickCount64() - p.since >= std::stoull(line);
  }
  return true;
}

void play() {
  if (g_play == nullptr) {
    g_play = new Play();
    std::ifstream in(beside(L"script.txt").c_str());
    for (std::string line; std::getline(in, line);) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (!line.empty()) g_play->steps.push_back(line);
    }
    g_play->out.open(beside(L"played.txt").c_str(), std::ios::binary | std::ios::trunc);
    g_play->since = GetTickCount64();
  }
  Play& p = *g_play;
  fake::Grace& g = *g_grace;
  for (; p.frames < g.published.size(); ++p.frames) p.out << "frame " << g.published[p.frames] << "\n";
  for (auto it = p.asked.begin(); it != p.asked.end();) {
    const auto answer = g.answers.find(it->first);
    if (answer == g.answers.end()) {
      ++it;
      continue;
    }
    p.out << "answer " << it->second << " " << answer->second << "\n";
    it = p.asked.erase(it);
  }
  // One step at a poll, and a command's answer before the next: the order of a view with one hand.
  if (p.asked.empty() && p.at < p.steps.size() && step(p, p.steps[p.at])) {
    p.out << "step " << p.steps[p.at] << "\n";
    ++p.at;
    p.since = GetTickCount64();
    if (p.at == p.steps.size()) p.out << "done\n";
  }
  p.out.flush();
}

GraceUiStatus poll(GraceUiConsumer me, GraceUiEvent* event) {
  play();
  return g_poll(me, event);
}

fake::Grace& grace() {
  if (g_grace == nullptr) {
    g_grace = new fake::Grace();  // never destroyed: the program ends with the DLL in it
    g_grace->port = 1;            // no port of its own: a number for the program to be told
    g_poll = g_grace->table.poll;
    g_grace->table.poll = &poll;
  }
  return *g_grace;
}

}  // namespace

extern "C" __declspec(dllexport) const void* GraceUI_RequestApi(std::uint32_t major) {
  return major == 1 ? grace().api() : nullptr;
}
extern "C" __declspec(dllexport) std::uint32_t GraceUI_ServeOnly() {
  grace().serve_only = true;
  return 0;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, void*) {
  if (reason == DLL_PROCESS_ATTACH) g_self = module;
  return TRUE;
}
