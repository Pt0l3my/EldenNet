#include "match.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <new>
#include <numeric>
#include <random>
#include <system_error>
#include <thread>
#include <utility>

#include "en/dk/bnd4.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using Bytes = std::span<const std::byte>;

constexpr std::uint64_t kFilling = 16;            // a stored file is filled up to a multiple of this
constexpr std::uint64_t kLarge = 32ull << 20;     // files above this are read one at a time
constexpr std::uint64_t kSettling = 64;           // files on which every way of making a digest is tried
constexpr std::size_t kShiftSample = 256;

std::uint64_t millis_since(Clock::time_point begin) {
  return static_cast<std::uint64_t>(std::chrono::duration_cast<Millis>(Clock::now() - begin).count());
}
std::uint64_t micros_since(Clock::time_point begin) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - begin).count());
}

// Runs `one(i, part)` for 0 to count, shared by the threads, until the time is up; answers how many were begun, and
// adds the threads' parts together. A file that finds no memory left is counted by `full`.
template <class Part, class One, class Full, class Join>
std::size_t share(std::size_t count, unsigned threads, Clock::time_point deadline, const One& one, const Full& full,
                  const Join& join) {
  std::atomic<std::size_t> next{0};
  std::vector<Part> parts(std::max(1u, threads));
  const auto work = [&](Part& part) {
    for (;;) {
      if (Clock::now() >= deadline) return;
      const std::size_t i = next.fetch_add(1);
      if (i >= count) return;
      try {
        one(i, part);
      } catch (const std::bad_alloc&) {
        full(part);
      }
    }
  };
  std::vector<std::thread> running;
  for (std::size_t i = 1; i < parts.size(); ++i) running.emplace_back(work, std::ref(parts[i]));
  work(parts[0]);
  for (std::thread& t : running) t.join();
  for (Part& part : parts) join(part);
  return std::min(next.load(), count);
}

// The files in an order that is an even sample however early it ends.
std::vector<std::uint32_t> shuffled(std::size_t count, std::uint64_t seed) {
  std::vector<std::uint32_t> order(count);
  std::iota(order.begin(), order.end(), 0u);
  std::mt19937_64 random(seed);
  for (std::size_t i = count; i > 1; --i) std::swap(order[i - 1], order[static_cast<std::size_t>(random() % i)]);
  return order;
}

std::string_view without_folders(std::string_view path, int folders) {
  for (; folders > 0; --folders) {
    const std::size_t next = path.find('/', 1);
    if (next == std::string_view::npos) return {};
    path.remove_prefix(next);
  }
  return path;
}

// The last `folders` parts of the chosen folder's own path, as the game would write them; empty when it can't be so.
std::string folders_above(const fs::path& root, int folders) {
  std::string out;
  fs::path at = root.lexically_normal();
  if (!at.has_filename()) at = at.parent_path();
  for (; folders > 0; --folders, at = at.parent_path()) {
    const fs::path name = at.filename();
    if (name.empty()) return {};
    std::string part = "/";
    for (const auto c : name.native()) {
      if (c < 0x20 || c > 0x7e) return {};
      part.push_back(static_cast<char>(c));
    }
    out = part + out;
  }
  return out;
}

std::string shifted(const std::string& path, int folders, const std::string& above) {
  if (folders < 0) return above.empty() ? std::string() : above + path;
  return std::string(without_folders(path, folders));
}

void add(Compared& to, const Compared& from) {
  to.files += from.files;
  to.encrypted += from.encrypted;
  to.bytes += from.bytes;
  to.same += from.same;
  to.same_filled += from.same_filled;
  to.other_size += from.other_size;
  to.other_bytes += from.other_bytes;
  to.other_both += from.other_both;
  to.unreadable += from.unreadable;
  to.too_large += from.too_large;
  to.refused.add(from.refused);
  to.read_micros += from.read_micros;
  to.unpacked += from.unpacked;
  to.not_unpacked += from.not_unpacked;
  to.packed_bytes += from.packed_bytes;
  to.unpacked_bytes += from.unpacked_bytes;
  to.unpack_micros += from.unpack_micros;
  to.binders += from.binders;
  to.binder_files += from.binder_files;
  to.binder_refused.add(from.binder_refused);
}

// Which ways of making the digest hold. All are tried on the first files; after that, those that held for half.
class Digests {
 public:
  void check(const Entry& entry, Bytes bytes, bool decrypted, Bytes salt) {
    const auto& digest = entry.digest();
    if (!digest || digest->ranges.empty()) return;
    for (std::size_t way = 0; way < kDigestWays; ++way) {
      const DigestWay w = digest_way(way);
      const std::uint64_t tried = tried_[way];
      if (w.decrypted != decrypted || (tried >= kSettling && 2 * held_[way] < tried)) continue;
      Sha256 sum;
      if (w.salt == DigestWay::Salt::Before) sum.add(salt);
      for (const Range& r : digest->ranges) {
        sum.add(bytes.subspan(static_cast<std::size_t>(r.begin), static_cast<std::size_t>(r.end - r.begin)));
      }
      if (w.salt == DigestWay::Salt::After) sum.add(salt);
      if (sum.finish() == digest->value) ++held_[way];
      ++tried_[way];
    }
  }
  void give(Compared& out) const {
    for (std::size_t way = 0; way < kDigestWays; ++way) {
      out.digest_tried[way] = tried_[way];
      out.digest_held[way] = held_[way];
    }
  }

 private:
  std::array<std::atomic<std::uint64_t>, kDigestWays> tried_{};
  std::array<std::atomic<std::uint64_t>, kDigestWays> held_{};
};

// The copy against what is stored: `own` bytes of the file, then the filling.
void hold_against(const fs::path& file, Bytes stored, std::uint64_t own, Compared& c) {
  const auto copy = open_file(file);
  if (!copy) {
    ++c.unreadable;
    return;
  }
  const std::uint64_t size = (*copy)->size();
  const std::uint64_t both = std::min<std::uint64_t>(size, stored.size());
  std::vector<std::byte> piece(static_cast<std::size_t>(std::min<std::uint64_t>(both, 1u << 20)));
  bool equal = true;
  for (std::uint64_t at = 0; at < both && equal; at += piece.size()) {
    const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(piece.size(), both - at));
    const std::span<std::byte> part = std::span(piece).first(n);
    if (!(*copy)->read(at, part)) {
      ++c.unreadable;
      return;
    }
    equal = std::equal(part.begin(), part.end(), stored.begin() + static_cast<std::ptrdiff_t>(at));
  }
  const bool sized = size == own || size == stored.size();
  if (!equal) {
    ++(sized ? c.other_bytes : c.other_both);
  } else if (!sized) {
    ++c.other_size;
  } else {
    ++(size == own ? c.same : c.same_filled);
  }
}

void open_as_binder(Bytes file, Compared& c) {
  if (!looks_like_binder(file)) return;
  if (const auto binder = open_binder(file)) {
    ++c.binders;
    c.binder_files += binder->files().size();
  } else {
    c.binder_refused.add(binder.error().kind);
  }
}

}  // namespace

std::uint64_t FaultCounts::all() const noexcept { return std::accumulate(of.begin(), of.end(), std::uint64_t{0}); }

Unpacked walk(const fs::path& root, Millis limit, std::size_t max_files) {
  Unpacked out;
  out.root = root;
  const Clock::time_point deadline = Clock::now() + limit;
  std::error_code ec;
  const std::size_t skip = root.native().size();
  for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
       !ec && it != end; it.increment(ec)) {
    std::error_code kind;
    if (!it->is_regular_file(kind) || it->is_symlink(kind)) continue;
    if (out.files.size() >= max_files || Clock::now() >= deadline) {
      out.cut = true;
      break;
    }
    UnpackedFile f;
    bool ascii = true;
    const fs::path::string_type& whole = it->path().native();
    for (std::size_t i = skip; i < whole.size() && ascii; ++i) {
      const auto c = whole[i];
      ascii = c >= 0x20 && c <= 0x7e;
      f.path.push_back(c == '\\' ? '/' : static_cast<char>(c));
    }
    if (!ascii) {
      ++out.unsupported;
      continue;
    }
    if (f.path.empty() || f.path[0] != '/') f.path.insert(f.path.begin(), '/');
    f.bytes = it->file_size(kind);
    out.files.push_back(std::move(f));
  }
  return out;
}

bool Compared::clean() const noexcept {
  return same + same_filled != 0 && other_size + other_bytes + other_both + unreadable + refused.all() == 0 &&
         not_unpacked + binder_refused.all() == 0;
}

bool Match::complete() const noexcept {
  return !archives.empty() && std::none_of(archives.begin(), archives.end(), [](const auto& f) { return f.has_value(); }) &&
         !oodle && !look_ups.cut && look_ups.found != 0 && look_ups.refused.all() == 0 && look_ups.own_over == 0 &&
         sizes.refused.all() == 0 && closed.ran && closed.compared.clean() && running.ran && running.game_running &&
         running.compared.clean();
}

Shift find_shift(const Install& game, const Unpacked& copy) {
  Shift best;
  const std::size_t count = std::min(copy.files.size(), kShiftSample);
  best.tried = static_cast<std::uint32_t>(count);
  for (const int folders : {0, 1, 2, 3, -1, -2, -3}) {
    const std::string above = folders < 0 ? folders_above(copy.root, -folders) : std::string();
    std::uint32_t found = 0;
    for (std::size_t i = 0; i < count; ++i) {
      const std::string path = shifted(copy.files[i * copy.files.size() / count].path, folders, above);
      if (!path.empty() && game.find(path)) ++found;
    }
    if (found > best.found) {
      best.found = found;
      best.folders = folders;
    }
    if (2 * found > count) break;  // no other can do better
  }
  return best;
}

LookUps look_up_all(const Install& game, const Unpacked& copy, const Shift& shift, const MatchOptions& options,
                    std::vector<Known>& known) {
  struct Part {
    LookUps counts;
    std::vector<Known> known;
  };
  const Clock::time_point begin = Clock::now();
  LookUps all;
  all.by_archive.resize(game.archives());
  const std::string above = shift.folders < 0 ? folders_above(copy.root, -shift.folders) : std::string();
  const std::vector<std::uint32_t> order = shuffled(copy.files.size(), options.seed);  // so that a cut is even too
  const auto one = [&](std::size_t i, Part& part) {
    LookUps& c = part.counts;
    c.by_archive.resize(game.archives());
    const UnpackedFile& f = copy.files[order[i]];
    ++c.asked;
    const std::string path = shifted(f.path, shift.folders, above);
    const auto hash = hash_path(path);
    if (!hash) {
      ++c.missing;
      return;
    }
    bool found = false;
    std::optional<FaultKind> refused;
    for (std::size_t n = 0; n < game.archives(); ++n) {
      const Archive* const archive = game.archive(n);
      if (archive == nullptr) {
        refused = game.fault(n)->kind;
        continue;
      }
      const auto e = archive->find(*hash);
      if (!e) {
        if (e.error().kind != FaultKind::NotFound) refused = e.error().kind;
        continue;
      }
      ++c.by_archive[n];
      if (found) {
        ++c.in_more;
        break;
      }
      found = true;
      part.known.push_back(Known{order[i], static_cast<std::uint32_t>(n), *hash});
      if (e->own_size() > e->stored()) {
        ++c.own_over;
      } else if (e->own_size() != 0 && f.bytes == e->own_size()) {
        ++c.as_own;
      } else if (f.bytes == e->stored()) {
        ++c.as_stored;
      } else if (e->own_size() == 0 && f.bytes < e->stored() && e->stored() - f.bytes < kFilling) {
        ++c.shorter;
      } else {
        ++c.other_size;
      }
    }
    if (found) {
      ++c.found;
    } else if (refused) {
      c.refused.add(*refused);
    } else {
      ++c.missing;
    }
  };
  const auto join = [&](Part& part) {
    const LookUps& c = part.counts;
    all.asked += c.asked;
    all.found += c.found;
    all.missing += c.missing;
    all.in_more += c.in_more;
    all.refused.add(c.refused);
    all.as_own += c.as_own;
    all.as_stored += c.as_stored;
    all.shorter += c.shorter;
    all.other_size += c.other_size;
    all.own_over += c.own_over;
    for (std::size_t n = 0; n < c.by_archive.size(); ++n) all.by_archive[n] += c.by_archive[n];
    known.insert(known.end(), part.known.begin(), part.known.end());
  };
  share<Part>(order.size(), options.threads, begin + options.look_up, one,
              [](Part& part) { part.counts.refused.add(FaultKind::TooLarge); }, join);
  std::sort(known.begin(), known.end(), [](const Known& a, const Known& b) { return a.file < b.file; });
  all.cut = all.asked < copy.files.size();
  all.millis = millis_since(begin);
  return all;
}

SizeCounts look_at_sizes(const Install& game, std::span<const Known> known, const MatchOptions& options) {
  const Clock::time_point begin = Clock::now();
  SizeCounts all;
  const std::vector<std::uint32_t> order = shuffled(known.size(), options.seed + 1);
  const auto one = [&](std::size_t i, SizeCounts& c) {
    const Known& k = known[order[i]];
    const Archive& archive = *game.archive(k.archive);
    ++c.looked;
    const auto e = archive.find(k.hash);
    if (!e) return c.refused.add(e.error().kind);
    const auto start = archive.read_start(*e, DcxHeader::kBytes);
    if (!start) return c.refused.add(start.error().kind);
    bool packed = false;
    if (looks_packed(*start)) {
      // The header alone is here: it is read as if the whole file were, whose size is what the entry stores.
      if (const auto header = read_dcx_header(*start, e->stored())) {
        packed = true;
        ++c.packings[static_cast<std::size_t>(header->packing)];
      } else {
        ++c.odd_header;
      }
    } else if (looks_like_binder(*start)) {
      ++c.binders;
    }
    ++(e->own_size() != 0 ? c.from_index : packed ? c.from_packed : c.nowhere);
  };
  const auto join = [&](const SizeCounts& c) {
    all.looked += c.looked;
    all.from_index += c.from_index;
    all.from_packed += c.from_packed;
    all.nowhere += c.nowhere;
    for (std::size_t p = 0; p < c.packings.size(); ++p) all.packings[p] += c.packings[p];
    all.odd_header += c.odd_header;
    all.binders += c.binders;
    all.refused.add(c.refused);
  };
  share<SizeCounts>(order.size(), options.threads, begin + options.sizes, one,
                    [](SizeCounts& c) { c.refused.add(FaultKind::TooLarge); }, join);
  all.cut = all.looked < known.size();
  all.millis = millis_since(begin);
  return all;
}

Compared compare(const Install& game, const Unpacked& copy, std::span<const Known> known, Unpacker* oodle,
                 const MatchOptions& options) {
  const Clock::time_point begin = Clock::now();
  Compared all;
  Digests digests;
  std::mutex large;     // one large file in memory at a time
  std::mutex unpacking;  // an Unpacker is used by one thread at a time
  const std::vector<std::uint32_t> order = shuffled(known.size(), options.seed + 2);
  Limits limits;
  limits.max_unpacked = options.max_file;
  const auto one = [&](std::size_t i, Compared& c) {
    const Known& k = known[order[i]];
    const Archive& archive = *game.archive(k.archive);
    const auto e = archive.find(k.hash);
    if (!e) return c.refused.add(e.error().kind);
    if (e->stored() > options.max_file) {
      ++c.too_large;
      return;
    }
    std::unique_lock<std::mutex> alone(large, std::defer_lock);
    if (e->stored() > kLarge) alone.lock();
    Clock::time_point at = Clock::now();
    auto bytes = archive.read_stored(*e);
    if (!bytes) return c.refused.add(bytes.error().kind);
    c.read_micros += micros_since(at);
    digests.check(*e, *bytes, false, archive.salt());
    at = Clock::now();
    if (const auto done = archive.decrypt(*e, *bytes); !done) return c.refused.add(done.error().kind);
    c.read_micros += micros_since(at);
    digests.check(*e, *bytes, true, archive.salt());
    ++c.files;
    c.bytes += bytes->size();
    if (e->has_key()) ++c.encrypted;

    const auto header = read_dcx_header(*bytes);
    const std::uint64_t own = e->own_size() != 0 ? e->own_size() : header ? header->file_bytes() : e->stored();
    hold_against(copy.root / fs::path(copy.files[k.file].path.substr(1)), *bytes, own, c);

    if (!header) return open_as_binder(*bytes, c);
    if (header->packing != Packing::Kraken || oodle == nullptr || header->unpacked > options.max_file) return;
    const std::lock_guard<std::mutex> one_at_a_time(unpacking);
    at = Clock::now();
    const auto out = unpack(*bytes, *oodle, limits);
    if (!out) {
      ++c.not_unpacked;
      return;
    }
    c.unpack_micros += micros_since(at);
    ++c.unpacked;
    c.packed_bytes += header->packed;
    c.unpacked_bytes += out->size();
    open_as_binder(*out, c);
  };
  share<Compared>(order.size(), options.threads, begin + options.compare, one,
                  [](Compared& c) { c.refused.add(FaultKind::TooLarge); }, [&](const Compared& c) { add(all, c); });
  digests.give(all);
  all.millis = millis_since(begin);
  return all;
}

}  // namespace en::dk::cmd
