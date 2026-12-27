#include "search.hpp"

#include <atomic>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/proto/ffi_guard.hpp"
#include "files.hpp"
#include "search_model.hpp"

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;

namespace {

constexpr std::size_t kMostBytes = 128u << 20;

// Constant-initialised, never destroyed (R14): the store's thread and the core's may ask until the process ends.
SRWLOCK g_lock = SRWLOCK_INIT;
std::shared_ptr<const en::recall::Model>* g_model = nullptr;
std::atomic<std::uint32_t> g_turn{0};
std::atomic<std::uint64_t> g_took_us{0};
std::atomic<bool> g_missing{false};

}  // namespace

void search_open(const std::wstring& dll_dir) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::uint64_t from = mono_ms();
    g_missing.store(true, std::memory_order_release);  // until it is open
    std::optional<std::string> bytes = read_text(dll_dir + L"\\search.model", kMostBytes);
    if (!bytes) {
      log(Line("search").word("state", "off").word("why", "no_file"), LogLevel::Warn);
      return;
    }
    const std::size_t size = bytes->size();
    auto model = en::recall::Model::open(std::move(*bytes));
    if (!model) {
      log(Line("search").word("state", "off").word("why", "not_ours").num("bytes", size), LogLevel::Warn);
      return;
    }
    log(Line("search").word("state", "on").word("model", (*model)->name()).num("bytes", size).num("ms", mono_ms() - from));
    auto* kept = new std::shared_ptr<const en::recall::Model>(std::move(*model));
    AcquireSRWLockExclusive(&g_lock);
    std::swap(g_model, kept);
    ReleaseSRWLockExclusive(&g_lock);
    delete kept;  // whoever still asks the one before holds it themselves
    g_missing.store(false, std::memory_order_release);
    g_turn.fetch_add(1, std::memory_order_release);
  });
}

bool search_missing() noexcept { return g_missing.load(std::memory_order_acquire); }

std::shared_ptr<const en::recall::Model> search_model() noexcept {
  if (auto bigger = bigger_search_model()) return bigger;
  AcquireSRWLockShared(&g_lock);
  std::shared_ptr<const en::recall::Model> model = g_model != nullptr ? *g_model : nullptr;
  ReleaseSRWLockShared(&g_lock);
  return model;
}

std::uint32_t search_turn() noexcept { return g_turn.load(std::memory_order_acquire) + bigger_search_turn(); }

std::uint64_t search_took_us() noexcept { return g_took_us.exchange(0, std::memory_order_relaxed); }

en::store::Meaning search_for_store() {
  en::store::Meaning m;
  m.model = [] {
    if (bigger_search_coming()) return std::string();
    const auto model = search_model();
    return model ? std::string(model->name()) : std::string();
  };
  m.vector = [](std::string_view words) {
    en::store::Meaning::Vector v;
    if (const auto model = search_model()) {
      v.model = model->name();
      v.vec = en::recall::pack(model->embed(words, en::recall::Side::Kept));
    }
    return v;
  };
  return m;
}

std::optional<en::core::MeaningSearch> search_for_core() {
  const auto model = search_model();
  if (!model) return std::nullopt;
  en::core::MeaningSearch m;
  m.model = model->name();
  m.least = model->least();
  m.twin = model->twin();
  m.cjk = model->cjk();
  m.line = [model](std::string_view line) {
    const std::uint64_t from = mono_us();
    std::vector<float> of = model->embed(line, en::recall::Side::Asked);
    g_took_us.fetch_add(mono_us() - from, std::memory_order_relaxed);
    return of;
  };
  m.like = [](std::span<const float> line, std::string_view kept) { return en::recall::likeness(line, kept); };
  m.alike = [](std::string_view a, std::string_view b) { return en::recall::likeness(a, b); };
  return m;
}

}  // namespace eldennet
