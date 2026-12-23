// eldennet-engine speed: how soon a cloud preset's models answer from this PC (O88, O229; ARCH §11.4; DESIGN §1.4).
//
//   eldennet-engine speed --replies <x1.jobpack.json> --shouts <q9-callout.jobpack.json>
//                         [--count N] [--gap MS] [--preset <id>] [--models <models.toml>] [--out <report.json>]
//
// Sends N of each pack's prompts (20 when not given), one after another, through the game's own client with the
// preset's models, retries and second request, and prints how long the first word and what is shown first took. The
// provider's key is asked for here, never shown as it is typed and never kept: it goes in the requests' header and
// nowhere else. The report holds times, counts and the models' names: no prompt, no answer, no key.
//
// Exit codes: 0 every call was made, whatever they took; 1 the provider refused the key or the request, or this build
// has no HTTP transport; 2 a usage or file error.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX  // MinGW's C++ headers set it themselves
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#include <nlohmann/json.hpp>

#include "en/llm/client.hpp"
#include "en/llm/config.hpp"
#include "en/llm/secret.hpp"
#include "en/llm/transport.hpp"
#include "en/proto/llm.hpp"
#include "speed.hpp"

namespace {

using en::tools::SpeedCall;
using en::tools::SpeedItem;

constexpr std::size_t kCount = 20;
constexpr int kGapMs = 1000;
constexpr int kGapMaxMs = 60'000;
constexpr std::size_t kKeyMax = 512;

struct SpeedArgs {
  std::string replies, shouts, models, out;
  std::string preset = "cloud-budget";
  std::size_t count = kCount;
  int gap_ms = kGapMs;
};

void speed_usage() {
  std::fputs(
      "usage: eldennet-engine speed --replies <x1.jobpack.json> --shouts <q9-callout.jobpack.json>\n"
      "                             [--count N] [--gap MS] [--preset <id>] [--models <models.toml>]\n"
      "                             [--out <report.json>]\n"
      "  The packs are written by eval --set tests/x1/x1.toml and tests/q9/q9.toml with --jobpack; one is enough.\n"
      "  N is 1 to 40 calls a pack (20), MS the wait between calls, 0 to 60000 (1000).\n"
      "  The provider's key is asked for, never shown or kept.\n",
      stderr);
}

bool number(const char* text, int low, int high, int& out) {
  const std::string_view s = text;
  if (s.empty() || s.size() > 6 || s.find_first_not_of("0123456789") != std::string_view::npos) return false;
  out = std::stoi(std::string(s));
  return out >= low && out <= high;
}

bool parse_speed_args(int argc, char** argv, SpeedArgs& a) {
  const std::map<std::string_view, std::string*> texts = {{"--replies", &a.replies}, {"--shouts", &a.shouts},
                                                          {"--models", &a.models},   {"--preset", &a.preset},
                                                          {"--out", &a.out}};
  for (int i = 1; i < argc; i += 2) {
    const std::string_view flag = argv[i];
    const char* v = i + 1 < argc ? argv[i + 1] : nullptr;
    if (v == nullptr) return false;
    int n = 0;
    if (const auto it = texts.find(flag); it != texts.end()) {
      *it->second = v;
    } else if (flag == "--count" && number(v, 1, static_cast<int>(en::tools::kSpeedCountMax), n)) {
      a.count = static_cast<std::size_t>(n);
    } else if (flag == "--gap" && number(v, 0, kGapMaxMs, n)) {
      a.gap_ms = n;
    } else {
      return false;
    }
  }
  return !a.replies.empty() || !a.shouts.empty();
}

std::optional<std::string> read_all(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

// The terminal shows nothing of what is typed while one of these lives.
class NoEcho {
 public:
  NoEcho() {
#ifdef _WIN32
    in_ = GetStdHandle(STD_INPUT_HANDLE);
    on_ = GetConsoleMode(in_, &mode_) != FALSE &&
          SetConsoleMode(in_, mode_ & ~static_cast<DWORD>(ENABLE_ECHO_INPUT)) != FALSE;
#else
    on_ = tcgetattr(STDIN_FILENO, &mode_) == 0;
    if (on_) {
      termios quiet = mode_;
      quiet.c_lflag &= ~static_cast<tcflag_t>(ECHO);
      on_ = tcsetattr(STDIN_FILENO, TCSAFLUSH, &quiet) == 0;
    }
#endif
  }
  ~NoEcho() {
    if (!on_) return;
#ifdef _WIN32
    SetConsoleMode(in_, mode_);
#else
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &mode_);
#endif
  }
  NoEcho(const NoEcho&) = delete;
  NoEcho& operator=(const NoEcho&) = delete;

 private:
  bool on_ = false;
#ifdef _WIN32
  HANDLE in_ = nullptr;
  DWORD mode_ = 0;
#else
  termios mode_{};
#endif
};

// The key typed or pasted for a provider; empty when nothing usable came. What was typed is never repeated.
en::llm::Secret ask_key(const std::string& provider) {
  std::fprintf(stderr, "Key for %s (it is not shown; press Enter after it): ", provider.c_str());
  std::fflush(stderr);
  std::string line;
  {
    const NoEcho quiet;
    std::getline(std::cin, line);
  }
  std::fputs("\n", stderr);
  const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
  while (!line.empty() && blank(line.back())) line.pop_back();
  std::size_t from = 0;
  while (from < line.size() && blank(line[from])) ++from;
  const bool plain = std::all_of(line.begin() + static_cast<std::ptrdiff_t>(from), line.end(),
                                 [](char c) { return c > 0x20 && c < 0x7F; });
  const bool good = plain && line.size() > from && line.size() - from <= kKeyMax;
  en::llm::Secret key(good ? line.substr(from) : std::string());
  std::fill(line.begin(), line.end(), '\0');
  return key;
}

std::string seconds_or_none(std::int64_t ms) {
  if (ms < 0) return "none";
  char text[32];
  std::snprintf(text, sizeof text, "%.2f s", static_cast<double>(ms) / 1000.0);
  return text;
}

}  // namespace

int run_speed(int argc, char** argv) {
  SpeedArgs args;
  if (!parse_speed_args(argc, argv, args)) {
    speed_usage();
    return 2;
  }

  std::vector<SpeedItem> items;
  try {
    const auto add = [&](const std::string& path, std::string_view slot) {
      if (path.empty()) return;
      const auto text = read_all(path);
      if (!text) throw std::runtime_error("cannot be read");
      std::vector<SpeedItem> more = en::tools::speed_items(nlohmann::json::parse(*text), slot, args.count);
      items.insert(items.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
    };
    add(args.replies, en::proto::kDialogue);
    add(args.shouts, en::proto::kBarkLive);
  } catch (const nlohmann::json::exception&) {
    std::fputs("speed: a pack is not JSON\n", stderr);
    return 2;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "speed: a pack: %s\n", e.what());
    return 2;
  }

  auto transport = en::llm::make_default_transport_factory();
  if (!transport) {
    std::fputs("speed: this build has no HTTP transport (no libcurl, or the system's WinHTTP could not be loaded)\n",
               stderr);
    return 1;
  }

  std::string models(en::llm::shipped_models());
  if (!args.models.empty()) {
    auto text = read_all(args.models);
    if (!text) {
      std::fputs("speed: cannot read the models file\n", stderr);
      return 2;
    }
    models = std::move(*text);
  }
  en::llm::Config config;
  bool keyless = false;
  try {
    config = en::tools::speed_config(models, args.preset, [&](const std::string& provider) {
      en::llm::Secret key = ask_key(provider);
      keyless = keyless || key.empty();
      return key;
    });
  } catch (const std::exception& e) {
    std::fprintf(stderr, "speed: %s\n", e.what());
    return 2;
  }
  if (keyless) {
    std::fputs("speed: no key was given, or what was given is not one; nothing was sent\n", stderr);
    return 2;
  }

  en::llm::Client client(std::move(config), std::move(transport));
  const auto start = std::chrono::steady_clock::now();
  const auto now_ms = [start] {
    return static_cast<std::int64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
  };

  std::printf("%zu calls, one after another, on the preset %s.\n", items.size(), args.preset.c_str());
  std::fflush(stdout);
  std::vector<SpeedCall> calls;
  long long tokens_in = 0, tokens_out = 0;
  std::string why;
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (i > 0) std::this_thread::sleep_for(std::chrono::milliseconds(args.gap_ms));
    const SpeedCall c = en::tools::speed_call(
        items[i],
        [&](const en::llm::ChatRequest& request, en::llm::StreamSink* sink) {
          en::llm::ChatResult r = client.chat(request, sink);
          why = r.message;
          return r;
        },
        now_ms);
    calls.push_back(c);
    tokens_in += std::max(c.tokens_in, 0);
    tokens_out += std::max(c.tokens_out, 0);
    const bool shout = c.slot == en::proto::kBarkLive;  // its line is shown whole, a reply sentence by sentence
    const char* what = shout ? "shout" : "reply";
    if (c.error == en::llm::ErrorClass::None) {
      std::printf("%3zu  %s  first word %s, %s %s%s\n", i + 1, what, seconds_or_none(c.first_ms).c_str(),
                  shout ? "whole answer" : "first sentence",
                  seconds_or_none(shout ? c.total_ms : c.sentence_ms).c_str(),
                  c.second_won ? "  (the second model)" : "");
    } else {
      std::printf("%3zu  %s  no answer: %s\n", i + 1, what, en::llm::to_string(c.error));
    }
    std::fflush(stdout);
    if (en::tools::speed_stops(c)) break;
  }

  const auto summaries = en::tools::summarise(calls);
  std::printf("\n%s\n%lld tokens sent, %lld received.\n", en::tools::speed_text(summaries).c_str(), tokens_in,
              tokens_out);
  if (!args.out.empty()) {
    std::ofstream out(args.out, std::ios::binary | std::ios::trunc);
    out << en::tools::speed_report(calls, EN_ENGINE_VERSION, args.preset).dump(1) << "\n";
    out.close();
    if (!out) {
      std::fputs("speed: cannot write the report\n", stderr);
      return 2;
    }
    std::printf("The report is written: times, counts and the models' names alone.\n");
  }
  if (calls.size() < items.size() || en::tools::speed_stops(calls.back())) {
    std::fprintf(stderr, "speed: stopped after %zu of %zu calls: %s\n", calls.size(), items.size(), why.c_str());
    return 1;
  }
  return 0;
}
