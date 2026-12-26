// Whether a save keeps a change of the game's sheets (O268 b), on invented saves: characters' parts of zeros, small
// numbers and words, and one long sealed stretch that begins and ends inside a block.
#include <doctest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "en/launcher/save_compare.hpp"

namespace {

using namespace en::launcher;
using Bytes = std::vector<std::byte>;

void seal(Bytes& save, std::size_t at, std::size_t size, std::uint32_t seed) {
  std::mt19937 any(seed);
  for (std::size_t i = 0; i < size; ++i) save[at + i] = static_cast<std::byte>(any() >> 24);
}

constexpr std::size_t kMiB = 1024 * 1024, kAt = 5 * kMiB + 777, kSize = 2 * kMiB + 1234;

Bytes a_save(std::uint32_t seed = 1) {
  Bytes save(8 * kMiB);
  for (std::size_t i = 0; i < 4 * kMiB; ++i) save[i] = static_cast<std::byte>(i % 7 == 0 ? i / 7 % 90 : 0);
  seal(save, 1 * kMiB, 200 * 1024, 77);  // something packed of a character's, too short to be the sheets
  seal(save, kAt, kSize, seed);
  return save;
}

TEST_CASE("the sealed copy of the sheets is found as the longest stretch that looks like nothing else") {
  const Bytes save = a_save();
  const auto part = find_sealed(save);
  REQUIRE(part.has_value());
  CHECK(part->at >= kAt);
  CHECK(part->at < kAt + kSealedBlock);
  CHECK(part->at + part->size <= kAt + kSize);
  CHECK(part->at + part->size > kAt + kSize - kSealedBlock);
}

TEST_CASE("a save without a long sealed stretch, with two alike, or too large is not told") {
  CHECK_FALSE(find_sealed(Bytes{}).has_value());
  CHECK_FALSE(find_sealed(Bytes(4 * kMiB)).has_value());
  Bytes two(6 * kMiB);
  seal(two, 1 * kMiB, 1 * kMiB, 2);
  CHECK(find_sealed(two).has_value());
  seal(two, 4 * kMiB, 1 * kMiB, 3);
  CHECK_FALSE(find_sealed(two).has_value());
  CHECK(compare_sealed(two, two) == SavesTold::NotTold);
  CHECK(compare_sealed(a_save(), Bytes(8 * kMiB)) == SavesTold::NotTold);
}

TEST_CASE("the same while only the characters' parts differ, not the same once one bit of the copy does") {
  const Bytes before = a_save();
  Bytes after = before;
  CHECK(compare_sealed(before, after) == SavesTold::Same);
  after[100] ^= std::byte{1};
  after[7 * kMiB + 900 * 1024] = std::byte{9};  // beyond the copy
  CHECK(compare_sealed(before, after) == SavesTold::Same);
  for (const std::size_t at : {kAt + kSealedBlock, kAt + kSize / 2, kAt + kSize - 1}) {
    CAPTURE(at);
    Bytes other = after;
    other[at] ^= std::byte{1};
    CHECK(compare_sealed(before, other) == SavesTold::NotTheSame);
  }
  CHECK(compare_sealed(before, a_save(5)) == SavesTold::NotTheSame);  // sealed anew
  // The copy lies in another place: the file is laid out in another way, and nothing is said of the copy.
  Bytes moved = before;
  std::rotate(moved.begin(), moved.end() - static_cast<std::ptrdiff_t>(kSealedBlock), moved.end());
  CHECK(compare_sealed(before, moved) == SavesTold::NotTold);
}

// A folder of saves as the game has it, with a clock of the test's for the files' times.
struct Saves {
  std::filesystem::path root =
      std::filesystem::temp_directory_path() / ("en-saves-" + std::to_string(std::random_device{}()));
  std::filesystem::path file = root / std::string(17, '1') / "ER0000.sl2";
  int written = 0;
  Saves() { std::filesystem::create_directories(file.parent_path()); }
  ~Saves() {
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
  }
  Saves(const Saves&) = delete;
  Saves& operator=(const Saves&) = delete;
  void write(const Bytes& save) {
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(save.data()),
                                                static_cast<std::streamsize>(save.size()));
    std::filesystem::last_write_time(file, std::filesystem::file_time_type{} + std::chrono::hours(++written));
  }
};

TEST_CASE("a step's save is the last one the game writes in it, and the first step's is what the others are held to") {
  Saves saves;
  saves.write(a_save(3));  // before the round: never compared
  SaveWatch watch(saves.root);
  std::uint64_t now = 1000;
  const auto run = [&](std::uint64_t ms) {
    for (std::uint64_t i = 0; i < ms; i += 50) watch.poll(now += 50);
  };
  watch.begin(now);
  run(500);
  CHECK(watch.end(true) == SavesTold::NotTold);  // the game saved nothing
  CHECK_FALSE(watch.saved());

  watch.begin(now);
  saves.write(a_save());
  run(1000);
  CHECK(watch.end(true) == SavesTold::Same);
  CHECK(watch.saved());

  Bytes other = a_save();
  other[100] ^= std::byte{1};
  watch.begin(now);
  saves.write(a_save(5));  // sealed anew, and saved once more before the step ends
  run(1000);
  saves.write(other);
  CHECK(watch.end(false) == SavesTold::Same);

  watch.begin(now);
  saves.write(a_save(5));
  run(1000);
  CHECK(watch.end(false) == SavesTold::NotTheSame);

  watch.begin(now);
  run(1000);
  CHECK(watch.end(false) == SavesTold::NotTold);  // the save of the step before does not count
  CHECK(watch.end(false) == SavesTold::NotTold);
}

TEST_CASE("a job's steps say which saves count, the wait at the title being the list's first task") {
  Saves saves;
  en::gal::job::JobFile job;
  job.steps.resize(4);
  job.steps[1].save = en::gal::job::SaveLook::First;
  job.steps[3].save = en::gal::job::SaveLook::Changed;
  StepSaves steps(saves.root, job);
  std::uint64_t now = 0;
  const auto step = [&](std::size_t task, const Bytes* save) {
    steps.now(task, now);
    steps.now(task, now);
    if (save != nullptr) saves.write(*save);
    for (int i = 0; i < 20; ++i) steps.poll(now += 50);
    return std::string(steps.ends(task));
  };
  const Bytes one = a_save(), other = a_save(5);
  CHECK(step(0, &other).empty());
  CHECK(step(1, &other).empty());
  CHECK(step(2, &one) == "the same");
  CHECK(step(3, &other).empty());
  CHECK(step(4, &one) == "the same");
  CHECK(step(5, &one).empty());
}

TEST_CASE("a save that is another with nothing changed tells nothing of the change after it") {
  using en::gal::job::SaveLook;
  const Bytes one = a_save(), other = a_save(5);
  const auto words = [&](const Bytes* again, const Bytes& changed, const Bytes& back) {
    Saves saves;
    en::gal::job::JobFile job;
    job.steps.resize(4);
    const SaveLook looks[] = {SaveLook::First, SaveLook::Again, SaveLook::Changed, SaveLook::Back};
    for (std::size_t i = 0; i < 4; ++i) job.steps[i].save = looks[i];
    StepSaves steps(saves.root, job);
    std::uint64_t now = 0;
    std::string out;
    const Bytes* const writes[] = {&one, again, &changed, &back};
    for (std::size_t i = 0; i < 4; ++i) {
      steps.now(i + 1, now);
      if (writes[i] != nullptr) saves.write(*writes[i]);
      for (int k = 0; k < 20; ++k) steps.poll(now += 50);
      out += std::string(steps.ends(i + 1)) + ", ";
    }
    return out;
  };
  CHECK(words(&one, one, one) == "the same, the same, the same, the same, ");
  CHECK(words(&one, other, one) == "the same, the same, not the same, the same, ");
  CHECK(words(&other, other, one) == "the same, not the same, not told, not told, ");
  CHECK(words(nullptr, one, one) == "the same, not told, not told, not told, ");
}

TEST_CASE("three words are all that is ever said of it") {
  CHECK(said(SavesTold::Same) == "the same");
  CHECK(said(SavesTold::NotTheSame) == "not the same");
  CHECK(said(SavesTold::NotTold) == "not told");
}

}  // namespace
