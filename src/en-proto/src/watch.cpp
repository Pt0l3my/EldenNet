// The watch block's helpers (watch.hpp; O71, O90).
#include "en/proto/watch.hpp"

#include <algorithm>
#include <cstdio>

namespace en::proto::watch {

const char* to_string(InitState s) noexcept {
  switch (s) {
    case InitState::None:
      return "none";
    case InitState::Pin:
      return "pin";
    case InitState::Gate:
      return "gate";
    case InitState::Safety:
      return "safety";
    case InitState::Settings:
      return "settings";
    case InitState::WaitWindow:
      return "wait_window";
    case InitState::Connect:
      return "connect";
    case InitState::ReadyScan:
      return "ready_scan";
    case InitState::WaitEngine:
      return "wait_engine";
    case InitState::Discover:
      return "discover";
    case InitState::Register:
      return "register";
    case InitState::FirstTick:
      return "first_tick";
    case InitState::Ready:
      return "ready";
    case InitState::Inert:
      return "inert";
    case InitState::Banner:
      return "banner";
    case InitState::Exit:
      return "exit";
    case InitState::Reader:
      return "reader";
    case InitState::FirstReading:
      return "first_reading";
  }
  return "unknown";
}

const char* to_string(ProbeRequest p) noexcept {
  switch (p) {
    case ProbeRequest::None:
      return "none";
    case ProbeRequest::RetiredR1:
      return "retired";
    case ProbeRequest::Accepted:
      return "accepted";
    case ProbeRequest::Refused:
      return "refused";
    case ProbeRequest::RetiredAbsent:
      return "retired";
    case ProbeRequest::Read:
      return "read";
  }
  return "none";
}

const char* to_string(MarkSource s) noexcept {
  switch (s) {
    case MarkSource::None:
      return "none";
    case MarkSource::Launcher:
      return "launcher";
    case MarkSource::Asked:
      return "asked";
    case MarkSource::EldenNet:
      return "eldennet";
  }
  return "none";
}

const char* to_string(Spike s) noexcept {
  switch (s) {
    case Spike::None:
      return "none";
    case Spike::S0a:
      return "s0a";
    case Spike::S0b:
      return "s0b";
    case Spike::S0c:
      return "s0c";
    case Spike::S0d:
      return "s0d";
    case Spike::S0dCrash:
      return "s0d-crash";
    case Spike::S0e:
      return "s0e";
    case Spike::S0eAlone:
      return "s0e_alone";
    case Spike::S4:
      return "s4";
  }
  return "unknown";
}

const char* to_string(ThreadKind t) noexcept {
  switch (t) {
    case ThreadKind::Unknown:
      return "unknown";
    case ThreadKind::Game:
      return "game";
    case ThreadKind::Init:
      return "init";
    case ThreadKind::Other:
      return "other";
    case ThreadKind::Reader:
      return "reader";
  }
  return "unknown";
}

void initialise(Block& b, std::uint32_t game_pid) noexcept {
  b.control.spike.store(0, std::memory_order_relaxed);
  b.control.crash_request.store(0, std::memory_order_relaxed);
  b.control.watcher_pid.store(0, std::memory_order_relaxed);
  b.header.version = kVersion;
  b.header.size = static_cast<std::uint32_t>(sizeof(Block));
  b.header.game_pid = game_pid;
  b.header.magic.store(kMagic, std::memory_order_release);
}

bool valid(const Block& b) noexcept {
  return b.header.magic.load(std::memory_order_acquire) == kMagic && b.header.version == kVersion &&
         b.header.size == sizeof(Block);
}

void set_job(Block& b, const Job& job) noexcept {
  b.probe_job_id.fill('\0');
  const std::size_t n = std::min(job.id.size(), b.probe_job_id.size() - 1);
  std::copy_n(job.id.data(), n, b.probe_job_id.data());
  b.probe_job_sha256 = job.sha256;
  b.probe_job_again.store(job.again, std::memory_order_relaxed);
  b.probe_job_sheet.store((job.sheet ? 1u : 0u) | (job.write ? 2u : 0u), std::memory_order_relaxed);
  b.probe_job_sum.store(job.sum, std::memory_order_release);
}

Job job_of(const Block& b) noexcept {
  Job job;
  job.sum = b.probe_job_sum.load(std::memory_order_acquire);
  job.again = b.probe_job_again.load(std::memory_order_relaxed);
  const std::uint32_t words = b.probe_job_sheet.load(std::memory_order_relaxed);
  job.sheet = (words & 1u) != 0;
  job.write = (words & 2u) != 0;
  const auto end = std::find(b.probe_job_id.begin(), b.probe_job_id.end(), '\0');
  job.id = std::string_view(b.probe_job_id.data(), static_cast<std::size_t>(end - b.probe_job_id.begin()));
  job.sha256 = b.probe_job_sha256;
  return job;
}

namespace {

using ModuleName = std::array<char, kModuleNameBytes>;

void put_name(ModuleName& to, const wchar_t* name, std::size_t length) noexcept {
  std::size_t n = 0;
  for (std::size_t i = 0; i < length && n + 1 < kModuleNameBytes; ++i) {
    const wchar_t w = name[i];
    const bool keep = (w >= L'a' && w <= L'z') || (w >= L'A' && w <= L'Z') || (w >= L'0' && w <= L'9') || w == L'.' ||
                      w == L'_' || w == L'-' || w == L'+' || w == L' ';
    to[n++] = keep ? static_cast<char>(w) : '?';
  }
  for (std::size_t i = n; i < kModuleNameBytes; ++i) to[i] = '\0';
}

std::string_view name_in(const ModuleName& m) noexcept {
  std::size_t n = 0;
  while (n < kModuleNameBytes && m[n] != '\0') ++n;
  return std::string_view(m.data(), n);
}

}  // namespace

void set_module_name(Crash& c, const wchar_t* name, std::size_t length) noexcept { put_name(c.module, name, length); }
std::string_view module_name(const Crash& c) noexcept { return name_in(c.module); }
std::string_view module_name(const CrashCall& c) noexcept { return name_in(c.module); }

void add_crash_call(Block& b, const wchar_t* name, std::size_t length, std::uint64_t offset) noexcept {
  const std::uint32_t n = b.crash_calls.load(std::memory_order_relaxed);
  if (n >= kCrashCalls) return;
  b.crash_call[n].offset = offset;
  put_name(b.crash_call[n].module, name, length);
  b.crash_calls.store(n + 1, std::memory_order_release);
}

MarkSource mark_source(const Marks& m) noexcept {
  const std::uint32_t v = m.source.load(std::memory_order_acquire);
  return v < kMarkSourceCount ? static_cast<MarkSource>(v) : MarkSource::None;
}

void launcher_holds(Marks& m) noexcept {
  auto none = static_cast<std::uint32_t>(MarkSource::None);
  (void)m.source.compare_exchange_strong(none, static_cast<std::uint32_t>(MarkSource::Launcher),
                                         std::memory_order_acq_rel);
}

bool eldennet_asks(Marks& m) noexcept {
  auto expected = static_cast<std::uint32_t>(MarkSource::None);
  if (m.source.compare_exchange_strong(expected, static_cast<std::uint32_t>(MarkSource::EldenNet),
                                       std::memory_order_acq_rel)) {
    return true;  // nobody held the key: the ring is EldenNet's at once
  }
  if (expected == static_cast<std::uint32_t>(MarkSource::Launcher)) {
    (void)m.source.compare_exchange_strong(expected, static_cast<std::uint32_t>(MarkSource::Asked),
                                           std::memory_order_acq_rel);
  }
  return false;
}

void launcher_hands_over(Marks& m) noexcept {
  auto asked = static_cast<std::uint32_t>(MarkSource::Asked);
  (void)m.source.compare_exchange_strong(asked, static_cast<std::uint32_t>(MarkSource::EldenNet),
                                         std::memory_order_acq_rel);
}

std::uint32_t add_moment(Block& b, std::uint32_t kind, std::uint64_t at_ms) noexcept {
  const std::uint32_t n = b.probe_moments.load(std::memory_order_relaxed) + 1;
  b.probe_moment_kind.store(kind, std::memory_order_relaxed);
  b.probe_moment_ms.store(at_ms, std::memory_order_relaxed);
  b.probe_moments.store(n, std::memory_order_release);
  return n;
}

Moment last_moment(const Block& b) noexcept {
  Moment m;
  // The writer may be between its three stores: read until the count is the same before and after (a few tries; a
  // writer that never rests leaves the last reading, whose count is then the smaller one, and is read again next turn).
  for (int i = 0; i < 4; ++i) {
    m.count = b.probe_moments.load(std::memory_order_acquire);
    m.kind = b.probe_moment_kind.load(std::memory_order_relaxed);
    m.ms = b.probe_moment_ms.load(std::memory_order_relaxed);
    if (b.probe_moments.load(std::memory_order_acquire) == m.count) break;
  }
  return m;
}

void set_look(Block& b, std::uint32_t looks, std::uint32_t bits) noexcept {
  b.probe_look_bits.store(bits, std::memory_order_relaxed);
  b.probe_looks.store(looks, std::memory_order_release);
}

Look last_look(const Block& b) noexcept {
  Look l;
  for (int i = 0; i < 4; ++i) {
    l.looks = b.probe_looks.load(std::memory_order_acquire);
    l.bits = b.probe_look_bits.load(std::memory_order_relaxed);
    if (b.probe_looks.load(std::memory_order_acquire) == l.looks) break;
  }
  return l;
}

void add_shot_cost(Block& b, std::uint64_t moment_ms, std::uint32_t kind, std::uint32_t copy_us,
                   std::uint32_t encode_us) noexcept {
  const std::uint32_t n = b.shots_costs.load(std::memory_order_relaxed) + 1;
  b.shots_cost_ms.store(moment_ms, std::memory_order_relaxed);
  b.shots_cost_kind.store(kind, std::memory_order_relaxed);
  b.shots_cost_copy_us.store(copy_us, std::memory_order_relaxed);
  b.shots_cost_encode_us.store(encode_us, std::memory_order_relaxed);
  b.shots_copy_us.store(b.shots_copy_us.load(std::memory_order_relaxed) + copy_us, std::memory_order_relaxed);
  b.shots_encode_us.store(b.shots_encode_us.load(std::memory_order_relaxed) + encode_us, std::memory_order_relaxed);
  if (copy_us > b.shots_copy_most_us.load(std::memory_order_relaxed)) {
    b.shots_copy_most_us.store(copy_us, std::memory_order_relaxed);
  }
  if (encode_us > b.shots_encode_most_us.load(std::memory_order_relaxed)) {
    b.shots_encode_most_us.store(encode_us, std::memory_order_relaxed);
  }
  b.shots_costs.store(n, std::memory_order_release);
}

ShotCost last_shot_cost(const Block& b) noexcept {
  ShotCost c;
  for (int i = 0; i < 4; ++i) {
    c.count = b.shots_costs.load(std::memory_order_acquire);
    c.moment_ms = b.shots_cost_ms.load(std::memory_order_relaxed);
    c.kind = b.shots_cost_kind.load(std::memory_order_relaxed);
    c.copy_us = b.shots_cost_copy_us.load(std::memory_order_relaxed);
    c.encode_us = b.shots_cost_encode_us.load(std::memory_order_relaxed);
    if (b.shots_costs.load(std::memory_order_acquire) == c.count) break;
  }
  return c;
}

std::uint32_t add_mark(Marks& m, std::uint64_t at_ms) noexcept {
  const std::uint32_t n = m.count.load(std::memory_order_relaxed) + 1;
  m.mono_ms[(n - 1) % kMarkRing].store(at_ms, std::memory_order_relaxed);
  m.count.store(n, std::memory_order_release);
  return n;
}

std::string shot_name(std::uint64_t round_ms, std::uint32_t kind) {
  char head[40];
  std::snprintf(head, sizeof(head), "shot-%09llu-", static_cast<unsigned long long>(round_ms));
  std::string name = head;
  name += moment_label(kind);
  name += ".jpg";
  return name;
}

std::optional<ShotParts> shot_parts(std::string_view name) noexcept {
  constexpr std::string_view head = "shot-", tail = ".jpg";
  if (name.size() < head.size() + 9 + 1 + 1 + tail.size()) return std::nullopt;
  if (name.substr(0, head.size()) != head || name.substr(name.size() - tail.size()) != tail) return std::nullopt;
  std::size_t i = head.size();
  std::size_t digits = 0;
  ShotParts parts;
  while (i < name.size() && name[i] >= '0' && name[i] <= '9') {
    if (digits >= 19) return std::nullopt;  // more than a 64-bit time holds: none of ours
    parts.ms = parts.ms * 10 + static_cast<std::uint64_t>(name[i] - '0');
    ++i;
    ++digits;
  }
  if (digits < 9 || i >= name.size() || name[i] != '-') return std::nullopt;
  const std::string_view label = name.substr(i + 1, name.size() - tail.size() - i - 1);
  if (label.empty()) return std::nullopt;
  for (std::uint32_t kind = 0; kind <= kMomentNote; ++kind) {
    if (label == moment_label(kind)) {
      parts.kind = kind;
      return parts;
    }
  }
  return std::nullopt;
}

}  // namespace en::proto::watch
