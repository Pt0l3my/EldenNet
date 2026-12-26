// T10, the watcher (dll.hpp; ARCH §1.2, §5.3, §11.6). Every 60 s, and every 5 s in its first two minutes, while other
// mods are still being loaded: the module clause of the anti-cheat check again, and whether Seamless Co-op's ersc.dll is
// loaded (C14's atomics, which the core's gate reads through each snapshot's session). And the overrides folder while
// the game runs, from what T1 read of it:
//
// - Windows signals a change in the folder or below it, and a folder made, removed or renamed beside it, so that one
//   made after the start is watched too. Once the changes rest (settle.hpp), the whole folder is read again as T1 read
//   it; one that could not be read may still be being written, and is tried a few times more.
// - Where the files differ from the last read's, their parts are made here (content_again.hpp), away from T6, which
//   takes the newest once no conversation is open (conversation.cpp).
// - Nothing but the folder's own files is looked at, no link is followed, and the log has counts and times alone.
//
// And the config folder: once a change in it rests, settings.toml, providers.toml and secrets.toml are read again and
// handed to T6, which takes what the player changed by hand and knows EldenNet's own writes by their values (overlay.cpp,
// ai.cpp). A file that is not there, or can't be read then, changes nothing.
//
// And the voices folder, the player's recordings (O260), read here alone, at the start and after each change (voice.cpp).
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/core/content.hpp"
#include "en/core/content_again.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/names.hpp"
#include "en/shell/settle.hpp"

namespace eldennet {

namespace {

namespace ec = en::core;

constexpr std::uint64_t kPeriodMs = 60'000;
constexpr std::uint64_t kFirstPeriodMs = 5'000;  // as long as the gate's own hold, so that no world opens unlooked at
constexpr std::uint64_t kFirstMs = 120'000;
constexpr int kUnreadTries = 3;  // reads more of a folder where one more file could not be read than before
constexpr std::uint64_t kHeldAgainMs = 2'000;  // from a configuration file that could not be read to the next look at it
constexpr DWORD kFileChanges =
    FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE;

// A change signal of a folder's; it closes itself.
class ChangeSignal {
 public:
  ChangeSignal() = default;
  ~ChangeSignal() { close(); }
  ChangeSignal(const ChangeSignal&) = delete;
  ChangeSignal& operator=(const ChangeSignal&) = delete;
  void open(const std::wstring& folder, bool below, DWORD changes) noexcept {
    close();
    h_ = FindFirstChangeNotificationW(folder.c_str(), below ? TRUE : FALSE, changes);
  }
  void again() noexcept {
    if (up() && FindNextChangeNotification(h_) == FALSE) close();
  }
  void close() noexcept {
    if (up()) FindCloseChangeNotification(h_);
    h_ = INVALID_HANDLE_VALUE;
  }
  [[nodiscard]] bool up() const noexcept { return h_ != INVALID_HANDLE_VALUE; }
  [[nodiscard]] HANDLE get() const noexcept { return h_; }

 private:
  HANDLE h_ = INVALID_HANDLE_VALUE;
};

// The overrides folder, as T10 last read it.
struct Watched {
  Watched(const Shell& s, std::unique_ptr<ContentRead> from)
      : root(overrides_folder(s)), read(std::move(from)), last(read->overrides) {}

  std::wstring root;
  std::unique_ptr<ContentRead> read;
  ec::LastLoaded last;
  ChangeSignal folder, beside, config, voices;
  en::shell::Settle settle, config_settle, voices_settle;
  int tries = 0;
  bool asked = false;  // T6 wants one whatever it holds
  bool config_held = false;  // a configuration file is there and can't be read
  bool own_read = false, samples_read = false;
  std::wstring voices_read;  // what stood in the voices folder at its last read
};

void look_again(Shell& s, Watched& w) {
  const std::uint64_t at = since_ms();
  auto now = std::make_unique<ContentRead>();
  now->realm = w.read->realm;
  read_overrides(s, *now);
  if (now->refused > w.read->refused && w.tries < kUnreadTries) {
    ++w.tries;
    w.settle.changed(since_ms());
    return;
  }
  w.tries = 0;
  const bool asked = std::exchange(w.asked, false);
  if (!asked && now->refused == w.read->refused && ec::same_overrides(w.read->overrides, now->overrides)) return;
  std::vector<ec::ContentFile> files = ec::builtin_content();
  files.insert(files.end(), now->overrides.begin(), now->overrides.end());
  ec::ContentAgain again = w.last.make(std::move(files), now->realm);
  log(en::shell::Line("content_again").flag("folder", now->folder).num("files", now->overrides.size())
          .num("refused", now->refused).flag("ok", static_cast<bool>(again.parts)).num("ms", since_ms() - at));
  auto next = std::make_unique<ContentNext>(
      ContentNext{std::move(again), w.last, now->left_out, at, now->realm});
  w.read = std::move(now);
  const std::unique_ptr<ContentNext> older(s.content_next.exchange(next.release(), std::memory_order_acq_rel));
  SetEvent(s.wake);
}

// The configuration files as they stand now, for whoever uses them; true when one is there and could not be read, which
// leaves what is in use as it is.
bool config_again(Shell& s) {
  const std::wstring root = s.paths.data + L"\\config\\";
  constexpr std::size_t kMax = 64u << 10;  // as T1 reads them (ai.cpp)
  auto again = std::make_unique<ConfigAgain>();
  again->at_ms = since_ms();
  ConfigText settings = read_config(root + L"settings.toml", en::shell::kMaxSettingsBytes);
  ConfigText providers = read_config(root + L"providers.toml", kMax);
  ConfigText secrets = read_config(root + L"secrets.toml", kMax);
  const bool held = settings.held || providers.held || secrets.held;
  again->settings = std::move(settings.text);
  again->providers = std::move(providers.text);
  if (secrets.text) {
    again->secrets = en::llm::Secret(std::move(*secrets.text));
  } else if (secrets.held) {
    again->providers.reset();  // the providers would be taken with no key of theirs: what is in use stays
  }
  const std::unique_ptr<ConfigAgain> older(s.config_next.exchange(again.release(), std::memory_order_acq_rel));
  SetEvent(s.wake);
  return held;
}

void look_at_modules(Shell& s) {
  const auto modules = module_names();
  if (!modules) {  // no answer is not "none": what was seen stands, and the next look asks again
    log(en::shell::Line("modules").flag("read", false), en::shell::LogLevel::Warn);
    return;
  }
  bool anticheat = false;
  bool ersc = false;
  for (const std::wstring& m : *modules) {
    anticheat = anticheat || en::shell::anticheat_module(m);
    ersc = ersc || en::shell::ersc_module(m);
  }
  if (anticheat && !s.anticheat.exchange(true)) {
    log(en::shell::Line("anticheat").word("when", "later").flag("hit", true), en::shell::LogLevel::Warn);
    SetEvent(s.wake);
  }
  // Neither is forgotten once seen, so that nothing reopens the gate in a session that had one (O230).
  if (ersc && !s.ersc.exchange(true)) {
    log(en::shell::Line("ersc").flag("loaded", true), en::shell::LogLevel::Warn);
    SetEvent(s.wake);
  }
}

DWORD WINAPI watcher_main(void* param) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, DWORD{1}, [&]() -> DWORD {
    Shell& s = *static_cast<Shell*>(param);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);  // making the content is work, and can wait
    std::unique_ptr<Watched> w;
    const std::uint64_t first = since_ms();
    std::uint64_t next_look = first + kFirstPeriodMs;
    for (;;) {
#if EN_PROBE
      if (s.round_left.load(std::memory_order_acquire)) {  // the round has left: nothing more is looked at
        Sleep(static_cast<DWORD>(kPeriodMs));
        continue;
      }
#endif
      std::uint64_t now = since_ms();
      if (now >= next_look) {
        look_at_modules(s);
        next_look = now + (now - first < kFirstMs ? kFirstPeriodMs : kPeriodMs);
        if (w && !w->folder.up()) {  // a signal Windows ended: taken again where the folder is there
          w->folder.open(w->root, true, kFileChanges);
          if (w->folder.up()) w->settle.changed(now);
        }
        if (w && !w->config.up()) {
          w->config.open(s.paths.data + L"\\config", false, kFileChanges);
          if (w->config.up()) w->config_settle.changed(now);
        }
        if (w && !w->voices.up()) {
          w->voices.open(voices_folder(s), false, kFileChanges);
          if (w->voices.up()) w->voices_settle.changed(now);
        }
      }
      if (std::unique_ptr<ContentRead> from{s.watch_from.exchange(nullptr, std::memory_order_acq_rel)};
          from && !s.paths.data.empty()) {
        w = std::make_unique<Watched>(s, std::move(from));
        w->beside.open(s.paths.data, false, FILE_NOTIFY_CHANGE_DIR_NAME);
        w->folder.open(w->root, true, kFileChanges);
        w->config.open(s.paths.data + L"\\config", false, kFileChanges);
        w->voices.open(voices_folder(s), false, kFileChanges);
        w->settle.changed(now);  // what changed between T1's read and the signals
        w->config_settle.changed(now);
        w->voices_settle.changed(now);  // read here first (voice.cpp)
      }
      if (w && s.watch_ask.exchange(false, std::memory_order_acq_rel)) {
        w->asked = true;
        w->settle.changed(now);
      }
      if (w && w->settle.take(now)) {
        // A fault here (memory, above all) costs this read alone, never the anti-cheat's look.
        en::proto::ffi_guard(en::proto::Component::DllMain, [&] { look_again(s, *w); });
        now = since_ms();
      }
      if (w && w->config_settle.take(now)) {
        bool held = false;
        en::proto::ffi_guard(en::proto::Component::DllMain, [&] { held = config_again(s); });
        now = since_ms();
        // Letting a file go is no change of it, so no signal tells of it: a held one is looked at again by the clock.
        if (held) w->config_settle.changed(now + kHeldAgainMs);
        if (held != w->config_held) log(en::shell::Line("config_held").flag("held", held));
        w->config_held = held;
      }

      write_samples(s);
      work_own(s);
      work_put(s);
      if (w && w->voices_settle.take(now)) {
        if (!w->own_read) read_own(s);
        w->own_read = true;
        if (!w->samples_read) w->samples_read = read_samples(s);
        read_voices(s, w->voices_read);
        now = since_ms();
        if (!w->samples_read) w->voices_settle.changed(now + kHeldAgainMs);
      }

      std::array<HANDLE, 5> on{};
      DWORD n = 0;
      if (s.watch_wake != nullptr) on[n++] = s.watch_wake;
      if (w && w->folder.up()) on[n++] = w->folder.get();
      if (w && w->beside.up()) on[n++] = w->beside.get();
      if (w && w->config.up()) on[n++] = w->config.get();
      if (w && w->voices.up()) on[n++] = w->voices.get();
      std::uint64_t until = next_look;
      if (w) {
        until = std::min({until, w->settle.due().value_or(until), w->config_settle.due().value_or(until),
                          w->voices_settle.due().value_or(until)});
      }
      const auto left = static_cast<DWORD>(until > now ? until - now : 0);
      if (n == 0) {
        Sleep(left);
        continue;
      }
      const DWORD got = WaitForMultipleObjects(n, on.data(), FALSE, left);
      if (got == WAIT_FAILED) {
        Sleep(1000);
      } else if (w && got < n && on[got] == w->folder.get()) {
        w->folder.again();
        w->settle.changed(since_ms());
      } else if (w && got < n && on[got] == w->beside.get()) {
        // Either folder may be new, gone or another one by now: its signal is taken anew.
        w->beside.again();
        w->folder.open(w->root, true, kFileChanges);
        w->config.open(s.paths.data + L"\\config", false, kFileChanges);
        w->voices.open(voices_folder(s), false, kFileChanges);
        w->settle.changed(since_ms());
        w->config_settle.changed(since_ms());
        w->voices_settle.changed(since_ms());
      } else if (w && got < n && on[got] == w->config.get()) {
        w->config.again();
        w->config_settle.changed(since_ms());
      } else if (w && got < n && on[got] == w->voices.get()) {
        w->voices.again();
        w->voices_settle.changed(since_ms());
      }
    }
  });
}

}  // namespace

bool start_watcher_thread(Shell& s) noexcept {
  s.watch_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  HANDLE t = CreateThread(nullptr, 0, &watcher_main, &s, 0, nullptr);
  if (t == nullptr) return false;
  CloseHandle(t);
  return true;
}

}  // namespace eldennet
