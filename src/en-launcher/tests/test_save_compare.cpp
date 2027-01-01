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
#include "en/proto/watch.hpp"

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
  CHECK(compare_sealed(a_save(), Bytes(8 * kMiB)) == SavesTold::NotTold);
}

TEST_CASE("where no stretch stands out, the sealed blocks are held against each other wherever they lie") {
  Bytes two(6 * kMiB);
  seal(two, 1 * kMiB, 1 * kMiB, 2);
  seal(two, 4 * kMiB, 1 * kMiB, 3);
  CHECK(compare_sealed(two, two) == SavesTold::Same);
  CHECK(blocks_apart(two, two) == BlocksApart{512, 0, 0});
  Bytes other = two;
  other[100] = std::byte{7};  // a character's own
  CHECK(compare_sealed(two, other) == SavesTold::Same);
  CHECK(blocks_apart(two, other) == BlocksApart{512, 1, 0});
  other[4 * kMiB + 5000] ^= std::byte{1};
  CHECK(compare_sealed(two, other) == SavesTold::NotTheSame);
  CHECK(blocks_apart(two, other) == BlocksApart{512, 2, 1});
  // Too few of them to be the sheets, not as many as before, or a file of another size: no answer.
  Bytes few(6 * kMiB);
  for (std::size_t i = 0; i < 100; ++i) seal(few, i * 3 * kSealedBlock, kSealedBlock, static_cast<std::uint32_t>(i));
  CHECK(compare_sealed(few, few) == SavesTold::NotTold);
  Bytes scattered(6 * kMiB);
  for (std::size_t i = 0; i < 200; ++i) {
    seal(scattered, i * 3 * kSealedBlock, kSealedBlock, static_cast<std::uint32_t>(i));
  }
  CHECK(compare_sealed(scattered, scattered) == SavesTold::Same);
  Bytes less = scattered;
  std::fill_n(less.begin(), kSealedBlock, std::byte{0});
  CHECK(compare_sealed(scattered, less) == SavesTold::NotTold);
  CHECK(compare_sealed(scattered, Bytes(scattered.begin(), scattered.end() - 1)) == SavesTold::NotTold);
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

// A folder of saves as the game has it, each an hour younger than the one before. (From today on and not from the clock's
// own beginning: that is the year 1601 on Windows, and a disk of Linux's under Wine keeps one time for all of it.)
struct Saves {
  std::filesystem::path root =
      std::filesystem::temp_directory_path() / ("en-saves-" + std::to_string(std::random_device{}()));
  std::filesystem::path file = root / std::string(17, '1') / "ER0000.sl2";
  std::filesystem::file_time_type time = std::filesystem::file_time_type::clock::now();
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
    time += std::chrono::hours(1);
    std::filesystem::last_write_time(file, time);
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
  CHECK(watch.end(true, now) == SavesTold::NotTold);  // the game saved nothing
  CHECK_FALSE(watch.saved());
  CHECK(watch.facts().files == 1);
  CHECK_FALSE(watch.facts().wrote);
  CHECK_FALSE(watch.facts().read);

  // A save without a sealed part that is long enough is no answer either, and the facts tell the two apart.
  watch.begin(now);
  saves.write(Bytes(kMiB));
  run(1000);
  CHECK(watch.end(true, now) == SavesTold::NotTold);
  CHECK(watch.facts().wrote);
  CHECK(watch.facts().read);
  CHECK(watch.facts().sealed_kb == 0);

  watch.begin(now);
  saves.write(a_save());
  run(1000);
  CHECK(watch.end(true, now) == SavesTold::Same);
  CHECK(watch.saved());
  CHECK(watch.facts().sealed_kb >= kSealedLeast / 1024);
  CHECK_FALSE(watch.facts().twice);

  Bytes other = a_save();
  other[100] ^= std::byte{1};
  watch.begin(now);
  saves.write(a_save(5));  // sealed anew, and saved once more before the step ends
  run(1000);
  saves.write(other);
  CHECK(watch.end(false, now) == SavesTold::Same);

  watch.begin(now);
  saves.write(a_save(5));
  run(1000);
  CHECK(watch.end(false, now) == SavesTold::NotTheSame);

  watch.begin(now);
  run(1000);
  CHECK(watch.end(false, now) == SavesTold::NotTold);  // the save of the step before does not count
  CHECK(watch.end(false, now) == SavesTold::NotTold);
}

TEST_CASE("a save whose time did not move is found by its bytes as the step ends, and says that nobody saw it written") {
  Saves saves;
  saves.write(a_save(3));
  SaveWatch watch(saves.root);
  std::uint64_t now = 1000;
  const auto step = [&](const Bytes* save, bool first) {
    watch.begin(now);
    CHECK(watch.open());
    if (save != nullptr) {
      const auto time = saves.time;
      saves.write(*save);
      saves.time = time;
      std::filesystem::last_write_time(saves.file, time);
    }
    for (int i = 0; i < 20; ++i) watch.poll(now += 50);
    CHECK_FALSE(watch.have());
    const SavesTold told = watch.end(first, now);
    CHECK_FALSE(watch.open());
    return told;
  };
  const Bytes one = a_save(), other = a_save(5);
  CHECK(step(nullptr, true) == SavesTold::NotTold);
  CHECK_FALSE(watch.facts().unseen);
  CHECK(step(&one, true) == SavesTold::Same);
  CHECK(watch.facts().unseen);
  CHECK(watch.facts().wrote);
  CHECK(watch.facts().blocks.apart == 0);
  CHECK(step(&other, false) == SavesTold::NotTheSame);
  CHECK(watch.facts().unseen);
  CHECK(watch.facts().blocks.apart_sealed > 400);
  CHECK(step(nullptr, false) == SavesTold::NotTold);
}

TEST_CASE("the panel's line while a step waits for its save") {
  Saves saves;
  en::gal::job::JobFile job;
  job.steps.resize(2);
  job.steps[1].save = en::gal::job::SaveLook::First;
  StepSaves steps(saves.root, job);
  std::uint64_t now = 0;
  CHECK(steps.line().empty());
  steps.now(1, now);
  CHECK(steps.line().empty());
  steps.now(2, now);
  CHECK(steps.line() == "Waiting for the game to save.");
  for (int i = 0; i < 20; ++i) steps.poll(now += 50);
  CHECK(steps.line() == "Waiting for the game to save.");
  saves.write(a_save());
  for (int i = 0; i < 20; ++i) steps.poll(now += 50);
  CHECK(steps.line() == "The game has saved. You can press Pause now.");
  CHECK(steps.ends(2, now) == "the same");
  CHECK(steps.line().empty());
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
    for (int i = 0; i < 30; ++i) steps.change(task == 4, now += 50);
    if (save != nullptr) saves.write(*save);
    for (int i = 0; i < 20; ++i) steps.poll(now += 50);
    return std::string(steps.ends(task, now));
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
      for (int k = 0; k < 30; ++k) steps.change(looks[i] == SaveLook::Changed, now += 50);
      if (writes[i] != nullptr) saves.write(*writes[i]);
      for (int k = 0; k < 20; ++k) steps.poll(now += 50);
      out += std::string(steps.ends(i + 1, now)) + ", ";
    }
    return out;
  };
  CHECK(words(&one, one, one) == "the same, the same, the same, the same, ");
  CHECK(words(&one, other, one) == "the same, the same, not the same, the same, ");
  CHECK(words(&other, other, one) == "the same, not the same, not told, not told, ");
  CHECK(words(nullptr, one, one) == "the same, not told, not told, not told, ");
}

TEST_CASE("the word of a step with a change counts only where the change stood as the game saved") {
  const Bytes one = a_save(), other = a_save(5);
  // The game saves 5 s into the step. The change stands from `rose` to `fell`, in the step's milliseconds.
  const auto word = [&](std::uint64_t rose, std::uint64_t fell, const Bytes& save, std::uint64_t lasts = 12000) {
    Saves saves;
    en::gal::job::JobFile job;
    job.steps.resize(2);
    job.steps[0].save = en::gal::job::SaveLook::First;
    job.steps[1].save = en::gal::job::SaveLook::Changed;
    StepSaves steps(saves.root, job);
    std::uint64_t now = 0;
    steps.now(1, now);
    saves.write(one);
    for (int k = 0; k < 20; ++k) steps.poll(now += 50);
    CHECK(steps.ends(1, now) == "the same");
    const std::uint64_t begun = now;
    steps.now(2, now);
    while (now - begun < lasts) {
      now += 50;
      if (now - begun == 5000) saves.write(save);
      steps.change(now - begun >= rose && now - begun < fell, now);
      steps.poll(now);
    }
    return std::string(steps.ends(2, now));
  };
  constexpr std::uint64_t kNever = 1'000'000;
  CHECK(word(100, kNever, one) == "the same");
  CHECK(word(100, kNever, other) == "not the same");
  CHECK(word(100, 10000, one) == "the same");       // its time was over long after the save
  CHECK(word(kNever, kNever, one) == "not told");   // it never took
  CHECK(word(kNever, kNever, other) == "not told");
  CHECK(word(100, 1200, one) == "not told");        // the End key a second into the step
  CHECK(word(100, 4900, one) == "not told");
  CHECK(word(100, 6000, one) == "not told");        // too close to say which came first
  CHECK(word(4500, kNever, one) == "not told");
  CHECK(word(5500, kNever, one) == "not told");     // after the save
  CHECK(word(100, kNever, one, 5000) == "the same");  // the press comes right behind the save
}

TEST_CASE("a trial's change stands for as long as the looks go on saying so") {
  namespace w = en::proto::watch;
  CHECK_FALSE(w::change_stands(0, 5000));
  CHECK(w::change_stands(w::change_stamp(5000), 5000));
  CHECK(w::change_stands(w::change_stamp(5000), 5900));
  CHECK(w::change_stands(w::change_stamp(5003), 5000));  // written since this program read its clock
  CHECK_FALSE(w::change_stands(w::change_stamp(5000), 6100));
  constexpr std::uint64_t kTurn = std::uint64_t{1} << 32;  // the low half begins anew after 49.7 days
  CHECK(w::change_stamp(kTurn) == 1);
  // The word for a stop is no time, and stands for no change.
  CHECK(w::change_stamp(kTurn - 1) == w::kChangeStopped - 1);
  CHECK_FALSE(w::change_stands(w::kChangeStopped, kTurn - 1));
  CHECK(w::change_stands(w::change_stamp(kTurn), kTurn + 20));
  CHECK(w::change_stands(w::change_stamp(kTurn - 10), kTurn + 20));
  CHECK_FALSE(w::change_stands(w::change_stamp(kTurn - 10), kTurn + 2000));
}

TEST_CASE("three words are all that is ever said of it") {
  CHECK(said(SavesTold::Same) == "the same");
  CHECK(said(SavesTold::NotTheSame) == "not the same");
  CHECK(said(SavesTold::NotTold) == "not told");
}

}  // namespace
