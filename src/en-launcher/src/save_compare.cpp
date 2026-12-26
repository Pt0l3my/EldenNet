#include "en/launcher/save_compare.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <system_error>

#include "en/launcher/backup.hpp"

namespace en::launcher {

namespace {

// Every value of a byte about as often as any other: over 4,096 bytes each comes 16 times, and the squares of what is
// over or under add up to some 255. Sealed bytes stay below 400 (one block in ten million doesn't); plain ones, zeros
// and texts are far above.
bool sealed_block(std::span<const std::byte> block) noexcept {
  std::array<std::uint32_t, 256> n{};
  for (const std::byte b : block) ++n[std::to_integer<std::size_t>(b)];
  constexpr std::int64_t mean = kSealedBlock / 256;
  std::int64_t sum = 0;
  for (const std::uint32_t c : n) {
    const std::int64_t d = static_cast<std::int64_t>(c) - mean;
    sum += d * d;
  }
  return sum < 400 * mean;
}

}  // namespace

Longest longest_sealed(std::span<const std::byte> save) noexcept {
  if (save.size() > kSaveMost) return {};
  SealedPart best{}, run{};
  bool twice = false;
  const auto close = [&] {
    if (run.size > best.size) {
      best = run;
      twice = false;
    } else if (run.size != 0 && run.size == best.size) {
      twice = true;
    }
    run = {};
  };
  for (std::size_t at = 0; at + kSealedBlock <= save.size(); at += kSealedBlock) {
    if (sealed_block(save.subspan(at, kSealedBlock))) {
      if (run.size == 0) run.at = at;
      run.size += kSealedBlock;
    } else {
      close();
    }
  }
  close();
  return {best, twice};
}

std::optional<SealedPart> find_sealed(std::span<const std::byte> save) noexcept {
  const Longest l = longest_sealed(save);
  if (l.part.size < kSealedLeast || l.twice) return std::nullopt;
  return l.part;
}

BlocksApart blocks_apart(std::span<const std::byte> before, std::span<const std::byte> after) noexcept {
  BlocksApart out;
  if (before.size() > kSaveMost || after.size() > kSaveMost) return out;
  for (std::size_t at = 0; at + kSealedBlock <= after.size(); at += kSealedBlock) {
    const auto b = after.subspan(at, kSealedBlock);
    const bool sealed = sealed_block(b);
    out.sealed += sealed ? 1 : 0;
    if (at + kSealedBlock > before.size()) continue;
    const auto a = before.subspan(at, kSealedBlock);
    if (std::equal(a.begin(), a.end(), b.begin())) continue;
    ++out.apart;
    out.apart_sealed += sealed && sealed_block(a) ? 1 : 0;
  }
  return out;
}

namespace {

// By the blocks: only between two saves of one size whose sealed blocks are as many, and enough to hold the sheets.
SavesTold compare_blocks(std::span<const std::byte> before, std::span<const std::byte> after) noexcept {
  if (before.size() != after.size()) return SavesTold::NotTold;
  const BlocksApart b = blocks_apart(before, after);
  if (b.sealed * kSealedBlock < kSealedLeast || b.sealed != blocks_apart(before, before).sealed) return SavesTold::NotTold;
  return b.apart_sealed == 0 ? SavesTold::Same : SavesTold::NotTheSame;
}

// Of a file's bytes, to tell whether they are others: FNV-1a over words of eight.
std::uint64_t mark_of(std::span<const std::byte> bytes) noexcept {
  std::uint64_t h = 0xCBF29CE484222325u ^ bytes.size();
  for (std::size_t at = 0; at + 8 <= bytes.size(); at += 8) {
    std::uint64_t w = 0;
    std::memcpy(&w, bytes.data() + at, 8);
    h = (h ^ w) * 0x100000001B3u;
    h ^= h >> 32;
  }
  return h;
}

std::vector<std::byte> bytes_of(const std::filesystem::path& path, std::uintmax_t size) {
  std::ifstream in(path, std::ios::binary);
  if (!in || size == 0 || size > kSaveMost) return {};
  std::vector<std::byte> bytes(static_cast<std::size_t>(size));
  // SAFETY: a byte vector read into as characters, its own length.
  in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (static_cast<std::size_t>(in.gcount()) != bytes.size()) return {};
  return bytes;
}

}  // namespace

SavesTold compare_sealed(std::span<const std::byte> before, std::span<const std::byte> after) noexcept {
  const auto a = find_sealed(before), b = find_sealed(after);
  if (!a || !b) return compare_blocks(before, after);
  if (a->at != b->at) return SavesTold::NotTold;  // the file is laid out in another way: nothing to hold against
  if (a->size != b->size) return SavesTold::NotTheSame;
  // The copy ends somewhere in the block after the stretch: that much more is compared, up to where zeros fill it.
  const std::size_t end = std::min({a->at + a->size + kSealedBlock, before.size(), after.size()});
  std::size_t zeros = 0;
  for (std::size_t i = a->at; i < end; ++i) {
    if (before[i] != after[i]) return SavesTold::NotTheSame;
    zeros = before[i] == std::byte{0} ? zeros + 1 : 0;
    if (zeros == 32) break;
  }
  return SavesTold::Same;
}

std::string_view said(SavesTold told) noexcept {
  switch (told) {
    case SavesTold::Same: return "the same";
    case SavesTold::NotTheSame: return "not the same";
    case SavesTold::NotTold: break;
  }
  return "not told";
}

namespace fs = std::filesystem;

// The save files under the root, each in a folder named by 17 digits: the game's own (its copy of it beside it is
// written at another time and is not looked at).
void SaveWatch::look(std::uint64_t now_ms, bool begins) {
  std::error_code ec;
  for (fs::directory_iterator it(root_, ec), end; !ec && it != end; it.increment(ec)) {
    if (!is_steam_id_folder(it->path().filename().string())) continue;
    const fs::path path = it->path() / elden_ring_save_files().front();
    std::error_code no;
    const auto time = fs::last_write_time(path, no);
    if (no) continue;
    const auto size = fs::file_size(path, no);
    if (no) continue;
    auto f = std::find_if(files_.begin(), files_.end(), [&](const File& x) { return x.path == path; });
    if (f == files_.end()) {
      files_.push_back({path, time, size, now_ms, !begins});
    } else if (f->time != time || f->size != size) {
      f->time = time;
      f->size = size;
      f->since_ms = now_ms;
      f->fresh = !begins;
    } else if (begins) {
      f->fresh = false;
    }
  }
}

bool SaveWatch::read(File& file) {
  std::vector<std::byte> bytes = bytes_of(file.path, file.size);
  if (bytes.empty()) {
    ++failed_;
    return false;
  }
  std::error_code no;
  const auto time = fs::last_write_time(file.path, no);
  const auto size = no ? 0 : fs::file_size(file.path, no);
  if (no || time != file.time || size != file.size) return false;  // written again meanwhile: the next look has it
  last_ = std::move(bytes);
  file.fresh = false;
  saved_ = have_ = true;
  saved_ms_ = file.since_ms;
  return true;
}

void SaveWatch::begin(std::uint64_t now_ms) {
  look(now_ms, true);
  for (File& f : files_) f.mark = mark_of(bytes_of(f.path, f.size));
  last_.clear();
  begun_ms_ = now_ms;
  failed_ = 0;
  open_ = true;
  saved_ = have_ = false;
  next_ms_ = now_ms + kEveryMs;
}

void SaveWatch::poll(std::uint64_t now_ms) {
  if (!open_ || now_ms < next_ms_) return;
  next_ms_ = now_ms + kEveryMs;
  look(now_ms, false);
  for (File& f : files_) {
    if (!f.fresh || now_ms - f.since_ms < kStillMs) continue;
    // A save that cannot be read while the game holds it is tried again at the next look.
    (void)read(f);
  }
}

SavesTold SaveWatch::end(bool first, std::uint64_t now_ms) {
  if (!open_) return SavesTold::NotTold;
  open_ = false;
  look(now_ms, false);
  for (File& f : files_) {
    if (!f.fresh) continue;
    saved_ = true;
    // The game's last save of the step counts, so an older one of the same step does not stand in for it.
    if (!read(f)) have_ = false;
  }
  facts_ = {};
  // None by its time: is one another by its bytes? When it was written nobody knows then: the step's beginning is said.
  for (File& f : files_) {
    if (saved_) break;
    std::vector<std::byte> bytes = bytes_of(f.path, f.size);
    if (bytes.empty() || mark_of(bytes) == f.mark) continue;
    last_ = std::move(bytes);
    saved_ = have_ = facts_.unseen = true;
    saved_ms_ = begun_ms_;
  }
  facts_.files = static_cast<std::uint32_t>(files_.size());
  facts_.wrote = saved_;
  facts_.read = have_;
  facts_.first = first ? have_ : !first_.empty();
  facts_.failed = failed_;
  if (!have_) return SavesTold::NotTold;
  const Longest l = longest_sealed(last_);
  facts_.sealed_kb = l.part.size / 1024;
  facts_.twice = l.twice;
  facts_.moved = !first && !first_.empty() && longest_sealed(first_).part.at != l.part.at;
  facts_.blocks = blocks_apart(first ? last_ : first_, last_);
  if (first) {
    first_ = std::move(last_);
    last_.clear();
    return compare_sealed(first_, first_);
  }
  const SavesTold told = compare_sealed(first_, last_);
  last_.clear();
  return told;
}

StepSaves::StepSaves(std::filesystem::path saves_root, const gal::job::JobFile& job) : watch_(std::move(saves_root)) {
  steps_.reserve(job.steps.size());
  for (const gal::job::Step& step : job.steps) {
    steps_.push_back(step.save);
    if (step.save == gal::job::SaveLook::Again) steady_ = false;  // until that step has said so
  }
}

gal::job::SaveLook StepSaves::asked(std::size_t task) const noexcept {
  return task >= 1 && task <= steps_.size() ? steps_[task - 1] : gal::job::SaveLook::None;
}

void StepSaves::now(std::size_t task, std::uint64_t now_ms) {
  if (task == task_) return;
  task_ = task;
  if (asked(task) != gal::job::SaveLook::None) watch_.begin(now_ms);
}

void StepSaves::change(bool stands, std::uint64_t now_ms) noexcept {
  if (stands == stands_) return;
  stands_ = stands;
  if (stands) {
    stood_ = true;
    rose_ms_ = now_ms;
  } else {
    fell_ms_ = now_ms;
  }
}

bool StepSaves::stood(std::uint64_t save_ms) const noexcept {
  return stood_ && rose_ms_ + kBeforeMs <= save_ms && (stands_ || save_ms + kAfterMs <= fell_ms_);
}

std::string_view StepSaves::line() const noexcept {
  if (!watch_.open()) return {};
  return watch_.have() ? "The game has saved. You can press Pause now." : "Waiting for the game to save.";
}

std::string_view StepSaves::ends(std::size_t task, std::uint64_t now_ms) {
  using gal::job::SaveLook;
  const SaveLook look = asked(task);
  if (look == SaveLook::None) return {};
  SavesTold told = watch_.end(look == SaveLook::First, now_ms);
  if (look == SaveLook::Again) steady_ = told == SavesTold::Same;
  stood_then_ = look != SaveLook::Changed || stood(watch_.saved_ms());
  if (!stood_then_) told = SavesTold::NotTold;
  // A copy that is another with nothing changed tells nothing of a change.
  return said(!steady_ && (look == SaveLook::Changed || look == SaveLook::Back) ? SavesTold::NotTold : told);
}

}  // namespace en::launcher
