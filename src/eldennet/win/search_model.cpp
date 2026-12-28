// The bigger search model as the player's choice, in the DLL (search_model.hpp; O284, proposal 0023 R7). The rules are
// en-shell's (en/shell/search_model.hpp); here are its thread, its folder and its log.
//
// - **Where it stands:** %APPDATA%\EldenNet\search, the one file and what a fetch cut off left of it.
// - **On a thread of its own**, at the lowest rank and for one job: the fetch, its sum and the opening take seconds, and
//   T6 only asks how far it is.
// - **What the log holds:** the job, how it ended, bytes and times. Never the folder nor the address.
#include "search_model.hpp"

#include <atomic>
#include <filesystem>
#include <mutex>
#include <new>
#include <string>
#include <utility>

#include "dll.hpp"
#include "en/llm/transport.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/search_model.hpp"
#include "search.hpp"

namespace eldennet {

namespace {

using en::llm::FetchEnd;
using en::recall::Model;
using en::shell::PublishedModel;
using en::shell::SearchEnd;
using en::shell::SearchModel;
using en::shell::SearchWork;

struct Job {
  SearchWork work = SearchWork::Open;
  std::filesystem::path folder;
  SearchEnd end;  // what the job's thread says of it
};

constinit std::atomic<std::uint64_t> g_have{0};     // of the file, as the job's thread last said
constinit std::atomic<bool> g_stop{false};          // the job that runs is to stop
constinit std::atomic<Job*> g_done{nullptr};        // the job, once it is done, for T6

// What serves now. A lock held for the copy of a pointer alone.
constinit std::atomic<std::uint32_t> g_turn{0};
constinit std::atomic<bool> g_coming{false};
struct Serving {
  std::mutex lock;
  std::shared_ptr<const Model> model;
};
Serving& serving() {
  static Serving& it = *new Serving;  // never destroyed, as whatever the DLL holds (R14)
  return it;
}

#if EN_PROBE
// The tests' own model from their own server on this PC: "SIZE SUM ADDRESS" in ELDENNET_TEST_SEARCH_MODEL.
PublishedModel test_model() {
  std::wstring room(4'096, L'\0');
  const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_SEARCH_MODEL", room.data(), static_cast<DWORD>(room.size()));
  const std::string said = n > 0 && n < room.size() ? utf8_of(std::wstring_view(room.data(), n)) : std::string();
  const std::size_t a = said.find(' ');
  const std::size_t b = a == said.npos ? a : said.find(' ', a + 1);
  if (b == said.npos) return en::shell::bigger_model();
  return {said.substr(b + 1), std::strtoull(said.c_str(), nullptr, 10), said.substr(a + 1, b - a - 1), "test.model"};
}
#endif

const PublishedModel& published() {
#if EN_PROBE
  static const PublishedModel& model = *new PublishedModel(test_model());
  return model;
#else
  return en::shell::bigger_model();
#endif
}

const char* word_of(SearchWork work) {
  switch (work) {
    case SearchWork::Fetch: return "fetch";
    case SearchWork::Open: return "open";
    case SearchWork::Remove: return "remove";
  }
  return "none";
}

const char* word_of(const SearchEnd& end) {
  switch (end.fetch) {
    case FetchEnd::Here: break;
    case FetchEnd::Stopped: return "stopped";
    case FetchEnd::NoConnection: return "no_connection";
    case FetchEnd::Busy: return "busy";
    case FetchEnd::Refused: return "refused";
    case FetchEnd::NotIt: return "not_it";
    case FetchEnd::NoRoom: return "no_room";
  }
  if (end.work == SearchWork::Remove) return end.have == 0 ? "ok" : "held";
  return end.model != nullptr ? "ok" : "unread";
}

DWORD WINAPI job_main(void* param) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    Job* const job = static_cast<Job*>(param);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    const std::uint64_t from = GetTickCount64();
    try {
      const auto net = job->work == SearchWork::Fetch ? en::llm::make_default_transport_factory() : nullptr;
      job->end = en::shell::do_search_job(job->work, published(), job->folder, net.get(), [](std::uint64_t have) {
        g_have.store(have, std::memory_order_relaxed);
        return !g_stop.load(std::memory_order_acquire);
      });
    } catch (const std::bad_alloc&) {  // no memory to open it: told as a file that can't be read
      job->end = SearchEnd{};
      job->end.work = job->work;
      job->end.have = SearchModel::on_disk(published(), job->folder);
    }
    const std::string how = word_of(job->end);
    log(en::shell::Line("search_model").word("work", word_of(job->work)).word("result", how)
            .num("bytes", job->end.have).num("ms", GetTickCount64() - from),
        how == "ok" || how == "stopped" ? en::shell::LogLevel::Info : en::shell::LogLevel::Warn);
    if (job->end.model) job->end.model->learn_everyday();  // a few seconds, while BGE-small still serves
  });
  delete g_done.exchange(static_cast<Job*>(param), std::memory_order_acq_rel);  // T6's again
  if (Shell* sh = shell(); sh != nullptr && sh->wake != nullptr) SetEvent(sh->wake);  // which takes it in at once
  return 0;
}

// T6's alone.
struct Held {
  SearchModel model;
  std::filesystem::path folder;
  en::overlay::SearchFacts said;  // the page's
  bool begun = false;
};
Held& held() {
  static Held& it = *new Held;
  return it;
}

// What serves, for the other threads, once it has changed.
void hand_out(const SearchModel& model) {
  std::shared_ptr<const Model> now = model.serving();
  Serving& s = serving();
  {
    const std::scoped_lock hold(s.lock);
    if (now == s.model) return;
    s.model.swap(now);  // the old one goes after the lock, if nobody holds it any more
  }
  g_turn.fetch_add(1, std::memory_order_release);
}

bool begin_job(SearchWork work, const std::filesystem::path& folder) {
  auto job = std::make_unique<Job>(Job{work, folder, {}});
  job->end.work = work;  // stands if the thread can say nothing more
  g_stop.store(false, std::memory_order_release);
  g_have.store(0, std::memory_order_relaxed);
  HANDLE t = CreateThread(nullptr, 0, &job_main, job.get(), 0, nullptr);
  if (t == nullptr) return false;
  (void)job.release();  // the thread's now
  CloseHandle(t);
  return true;
}

}  // namespace

const en::overlay::SearchFacts* search_model_tick(const Shell& s) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, static_cast<const en::overlay::SearchFacts*>(nullptr), [&] {
    Held& h = held();
    if (!h.begun) {
      if (s.paths.data.empty()) return static_cast<const en::overlay::SearchFacts*>(nullptr);
      h.begun = true;
      h.folder = std::filesystem::path(s.paths.data) / L"search";
      h.model.begin(published(), SearchModel::on_disk(published(), h.folder), s.settings.bigger_search);
    }
    if (const std::unique_ptr<Job> done{g_done.exchange(nullptr, std::memory_order_acq_rel)}) {
      h.model.ended(std::move(done->end));
    } else if (const std::uint64_t have = g_have.load(std::memory_order_relaxed); have != 0) {
      h.model.told(have);
    }
    if (h.model.stopping()) g_stop.store(true, std::memory_order_release);
    if (const auto work = h.model.next(); work && !begin_job(*work, h.folder)) {
      SearchEnd none;  // no thread for it: as one that couldn't be opened, or fetched
      none.work = *work;
      if (*work == SearchWork::Fetch) none.fetch = FetchEnd::NoConnection;
      none.have = SearchModel::on_disk(published(), h.folder);
      h.model.ended(std::move(none));
    }
    hand_out(h.model);
    h.said = h.model.facts();
    g_coming.store(h.said.state == en::overlay::SearchFacts::State::Checking, std::memory_order_release);
    h.said.own = !search_missing();
    return static_cast<const en::overlay::SearchFacts*>(&h.said);
  });
}

bool search_model_pick(const en::shell::SettingsEdit& e) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    const bool bigger = e.text == en::shell::kSearchModels[1];
    if (!e.is_text || (!bigger && e.text != en::shell::kSearchModels[0])) return false;
    if (Held& h = held(); h.begun) h.model.pick(bigger);
    return true;
  });
}

void search_model_asked(en::overlay::SearchAsk what) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    if (Held& h = held(); h.begun) h.model.ask(what);
  });
}

std::shared_ptr<const Model> bigger_search_model() noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, std::shared_ptr<const Model>(), [] {
    Serving& s = serving();
    const std::scoped_lock hold(s.lock);
    return s.model;
  });
}

std::uint32_t bigger_search_turn() noexcept { return g_turn.load(std::memory_order_acquire); }

bool bigger_search_coming() noexcept { return g_coming.load(std::memory_order_acquire); }

}  // namespace eldennet
