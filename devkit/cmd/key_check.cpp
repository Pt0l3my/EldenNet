#include "key_check.hpp"

#include <algorithm>
#include <atomic>
#include <optional>
#include <thread>
#include <utility>

namespace en::dk::cmd {
namespace {

using Clock = std::chrono::steady_clock;
using Bytes = std::span<const std::byte>;

constexpr std::uint64_t kPiece = 256u << 10;   // windows a thread takes at a time
constexpr std::uint64_t kAround = 256u << 10;  // how far from a key its neighbours are looked for, either way
constexpr std::uint64_t kClose = 64u << 10;

std::uint64_t millis_since(Clock::time_point begin) {
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count());
}

bool past(const void* deadline) noexcept { return Clock::now() >= *static_cast<const Clock::time_point*>(deadline); }

struct Pass {
  std::vector<TrialHit> hits;
  TrialCounts counts;
  bool cut = false;
};

// One pass of the trial over [begin, end) of the file, its pieces shared by the threads.
Pass pass_over(Bytes exe, std::uint64_t begin, std::uint64_t end, Bytes index, std::optional<NumberOrder> only,
               unsigned threads, const Clock::time_point& deadline) {
  std::atomic<std::uint64_t> next{begin};
  std::vector<Pass> parts(std::max(1u, threads));
  const auto work = [&](Pass& part) {
    for (;;) {
      const std::uint64_t at = next.fetch_add(kPiece);
      if (at >= end) return;
      TrialResult r = try_windows(exe, at, std::min(at + kPiece, end), index, only, StopToken(past, &deadline));
      part.counts += r.counts;
      part.hits.insert(part.hits.end(), r.hits.begin(), r.hits.end());
      if (r.stopped) {
        part.cut = true;
        return;
      }
    }
  };
  std::vector<std::thread> running;
  for (std::size_t i = 1; i < parts.size(); ++i) running.emplace_back(work, std::ref(parts[i]));
  work(parts[0]);
  for (std::thread& t : running) t.join();
  Pass all;
  for (const Pass& part : parts) {
    all.counts += part.counts;
    all.hits.insert(all.hits.end(), part.hits.begin(), part.hits.end());
    all.cut = all.cut || part.cut;
  }
  std::sort(all.hits.begin(), all.hits.end(), [](const TrialHit& a, const TrialHit& b) { return a.at < b.at; });
  return all;
}

SectionKind section_of(const gal::ImageInfo& image, std::uint64_t at) noexcept {
  if (at < image.size_of_headers) return SectionKind::Headers;
  for (const gal::Section& s : image.sections) {
    const gal::FileSpan span = image.file_span(s);
    if (at < span.offset || at - span.offset >= span.size) continue;
    if ((s.characteristics & (gal::kSectionCode | gal::kSectionExecute)) != 0) return SectionKind::Code;
    return (s.characteristics & gal::kSectionWrite) != 0 ? SectionKind::Writable : SectionKind::ReadOnly;
  }
  return SectionKind::Outside;
}

class Check {
 public:
  Check(Bytes exe, const gal::ImageInfo& image, std::span<const ArchiveInput> archives, const KeyCheckOptions& options)
      : exe_(exe), image_(image), archives_(archives), options_(options) {}

  KeyCheck run() {
    out_.file_bytes = exe_.size();
    out_.sections = static_cast<std::uint32_t>(image_.sections.size());
    if (image_.version) {
      out_.has_version = true;
      out_.file_version = image_.version->file_version;
    }
    for (const ArchiveInput& a : archives_) {
      ArchiveCheck c;
      c.depth = a.depth;
      c.index_bytes = a.index.size();
      c.data_bytes = a.data_bytes;
      c.whole_blocks = !a.index.empty() && a.index.size() % kTrialBytes == 0;
      c.index = survey_index(a.index, a.data_bytes);
      if (c.index.magic) {
        c.by = OpenedBy::Plain;
      } else {
        c.index = {};
      }
      out_.archives.push_back(c);
    }
    quick();
    if (options_.trial_limit.count() > 0 && out_.opened() < archives_.size()) trial();
    return std::move(out_);
  }

 private:
  // Whether the key opens archive `i` whole; if so, what it says is noted.
  bool open(std::size_t i, const PublicKey& key, OpenedBy by) {
    ArchiveCheck& c = out_.archives[i];
    if (c.opened()) return false;
    const Bytes index = archives_[i].index;
    c.blocks_opened = std::max(c.blocks_opened, opens_start(key, index) ? blocks_opened(key, index) : 0);
    const auto plain = open_index(key, index);
    if (!plain) return false;
    c.by = by;
    c.exponent = key.exponent();
    c.key_bits = static_cast<std::uint32_t>(8 * key.block_bytes());
    c.index = survey_index(plain->bytes(), archives_[i].data_bytes);
    return true;
  }

  void quick() {
    const Clock::time_point begin = Clock::now();
    if (const auto found = find_keys(gal::SpanSource(exe_))) {
      out_.quick = found->counts;
      out_.quick_kept = found->keys.size();
      for (const FoundKey& k : found->keys) {
        for (std::size_t i = 0; i < archives_.size(); ++i) {
          open(i, k.key, k.by == FoundBy::Text ? OpenedBy::Text : OpenedBy::Binary);
        }
      }
    }
    out_.quick_millis = millis_since(begin);
  }

  void trial() {
    const Clock::time_point begin = Clock::now();
    const Clock::time_point deadline = begin + options_.trial_limit;
    out_.trial_ran = true;
    out_.trial_threads = std::max(1u, options_.threads);
    for (std::size_t i = 0; i < archives_.size() && !out_.trial_cut; ++i) {
      ArchiveCheck& c = out_.archives[i];
      if (c.opened() || !c.whole_blocks) continue;
      const Pass pass = pass_over(exe_, 0, exe_.size(), archives_[i].index, {}, out_.trial_threads, deadline);
      c.trial = pass.cut ? TrialRun::Cut : TrialRun::Whole;
      out_.trial += pass.counts;
      out_.trial_cut = pass.cut;
      const std::uint64_t places = exe_.size() < kTrialBytes ? 0 : exe_.size() - kTrialBytes + 1;
      out_.trial_permille = places == 0 ? 1000 : static_cast<std::uint32_t>(pass.counts.windows * 1000 / places);
      for (const TrialHit& hit : pass.hits) {
        if (take(hit)) around(hit, deadline);
      }
    }
    std::sort(places_.begin(), places_.end());
    out_.trial_keys = static_cast<std::uint32_t>(places_.size());
    out_.close_together = places_.size() > 1 && places_.back() - places_.front() <= kClose;
    out_.evenly_spaced = places_.size() > 2;
    for (std::size_t i = 2; i < places_.size(); ++i) {
      if (places_[i] - places_[i - 1] != places_[1] - places_[0]) out_.evenly_spaced = false;
    }
    out_.trial_millis = millis_since(begin);
  }

  // The key at a hit, tried on every archive still closed; whether it opened one.
  bool take(const TrialHit& hit) {
    const auto key = key_of(exe_, hit);
    if (!key) return false;
    bool any = false;
    for (std::size_t i = 0; i < archives_.size(); ++i) {
      if (!open(i, *key, OpenedBy::Trial)) continue;
      ArchiveCheck& c = out_.archives[i];
      c.order = hit.order;
      c.align = static_cast<std::uint32_t>(hit.at % 16);
      c.section = section_of(image_, hit.at);
      any = true;
    }
    if (any && std::find(places_.begin(), places_.end(), hit.at) == places_.end()) places_.push_back(hit.at);
    return any;
  }

  // The other archives' keys, where one was found: they may lie side by side.
  void around(const TrialHit& hit, const Clock::time_point& deadline) {
    const std::uint64_t begin = hit.at - std::min(hit.at, kAround);
    for (std::size_t i = 0; i < archives_.size(); ++i) {
      if (out_.archives[i].opened() || !out_.archives[i].whole_blocks) continue;
      const Pass pass =
          pass_over(exe_, begin, hit.at + kAround, archives_[i].index, hit.order, out_.trial_threads, deadline);
      out_.trial += pass.counts;
      for (const TrialHit& other : pass.hits) take(other);
      if (pass.cut) return;
    }
  }

  Bytes exe_;
  const gal::ImageInfo& image_;
  std::span<const ArchiveInput> archives_;
  KeyCheckOptions options_;
  KeyCheck out_;
  std::vector<std::uint64_t> places_;  // where the trial found keys: in memory only
};

}  // namespace

std::size_t KeyCheck::opened() const noexcept {
  return static_cast<std::size_t>(
      std::count_if(archives.begin(), archives.end(), [](const ArchiveCheck& a) { return a.opened(); }));
}

bool KeyCheck::complete() const noexcept {
  return !archives.empty() && std::all_of(archives.begin(), archives.end(), [](const ArchiveCheck& a) {
    return a.opened() && a.index.holds();
  });
}

KeyCheck check_keys(Bytes exe, const gal::ImageInfo& image, std::span<const ArchiveInput> archives,
                    const KeyCheckOptions& options) {
  return Check(exe, image, archives, options).run();
}

}  // namespace en::dk::cmd
