// The logs of the last sessions as one file (System › Logs; O258): every log in %APPDATA%\EldenNet\logs, the crash
// watcher's records and GraceUI's own log, packed into one .7z by en-logs (pack.hpp: what goes in, and what never does).
//
// - **Where it goes.** For a page in this PC's browser it is made in memory and handed over with the answer (GraceUI's
//   D464): the browser saves it, and nothing of it is written here. For the menu in the game, which can save nothing, it
//   is written beside the logs and their folder opens; one past GraceUI's 64 MiB goes there too.
//
// - **On a thread of its own**, at the lowest rank and begun by the press alone: the logs' thread goes on writing them
//   meanwhile, and what it adds stands in the archive as far as it was read. One at a time.
// - A forget takes the one that stands in the folder too, and one being made then comes to nothing.
#include <atomic>
#include <memory>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"

namespace eldennet {

namespace {

constexpr std::size_t kBrowserMax = std::size_t{64} << 20;  // GRACEUI_FILE_MAX

struct Ask {
  en::logs::Places places;
  bool browser = false;
  std::uint32_t forgets = 0;  // as many as had been at the press
};
constinit std::atomic<std::uint32_t> g_forgets{0};
constinit std::atomic<bool> g_packing{false};
constinit std::atomic<LogsPacked*> g_packed{nullptr};

DWORD WINAPI pack_main(void* param) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::unique_ptr<Ask> ask{static_cast<Ask*>(param)};
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    const std::uint64_t from = GetTickCount64();
    auto done = std::make_unique<LogsPacked>();
    try {
      en::logs::Ask what;
      what.places = ask->places;
      what.label = std::string(kVersionLabel);
      what.in_memory = ask->browser ? kBrowserMax : 0;
      what.stop = [&] { return g_forgets.load(std::memory_order_acquire) != ask->forgets; };
      *done = en::logs::pack(what);
    } catch (...) {  // no memory for it: told as any other failure
      done->ok = false;
    }
    log(en::shell::Line("logs_pack").flag("ok", done->ok)
            .word("to", !done->ok ? "none" : done->data.empty() ? "folder" : "browser")
            .num("files", done->files).num("unread", done->unread)
            .num("pictures", done->pictures).num("left", done->left)
            .num("bytes", done->unpacked).num("packed", done->bytes).num("ms", GetTickCount64() - from),
        done->ok ? en::shell::LogLevel::Info : en::shell::LogLevel::Warn);
    if (done->ok && done->data.empty()) (void)open_folder(ask->places.logs);
    delete g_packed.exchange(done.release(), std::memory_order_acq_rel);
  });
  g_packing.store(false, std::memory_order_release);
  if (Shell* sh = shell(); sh != nullptr && sh->wake != nullptr) SetEvent(sh->wake);  // T6 answers at once
  return 0;
}

}  // namespace

bool start_logs_pack(const Shell& s, std::wstring grace, bool browser) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    if (s.paths.data.empty() || g_packing.exchange(true, std::memory_order_acq_rel)) return false;
    auto ask = std::make_unique<Ask>();
    ask->places = {s.paths.data + L"\\logs", s.paths.data + L"\\crashes", s.paths.data + L"\\steps", std::move(grace)};
    ask->browser = browser;
    ask->forgets = g_forgets.load(std::memory_order_acquire);
    HANDLE t = CreateThread(nullptr, 0, &pack_main, ask.get(), 0, nullptr);
    if (t == nullptr) {
      g_packing.store(false, std::memory_order_release);
      return false;
    }
    (void)ask.release();  // the thread's now
    CloseHandle(t);
    return true;
  });
}

bool take_logs_packed(LogsPacked& out) noexcept {
  const std::unique_ptr<LogsPacked> done{g_packed.exchange(nullptr, std::memory_order_acq_rel)};
  if (done) out = std::move(*done);
  return done != nullptr;
}

void forget_logs_pack(const std::wstring& logs) noexcept {
  g_forgets.fetch_add(1, std::memory_order_acq_rel);
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] { en::logs::remove_archives(logs); });
}

}  // namespace eldennet
