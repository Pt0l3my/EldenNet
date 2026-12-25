#include <doctest.h>

#include <algorithm>

#include "devkit_cmd.hpp"
#include "invented.hpp"
#include "key_check.hpp"

namespace cmd = en::dk::cmd;
using cmd::OpenedBy;
using cmd::TrialRun;
using invented::Bytes;

namespace {

struct Closed {
  Bytes index;
  std::uint64_t data_bytes = 0;
};

Closed closed(const invented::Pair& pair, invented::Rng& rng, std::size_t entries) {
  const invented::WrittenIndex w = invented::write(invented::spec(rng, entries, 5));
  return Closed{pair.close_all(w.plain), w.bdt_bytes};
}

const std::vector<invented::Pair>& pairs() {
  static const std::vector<invented::Pair> p = [] {
    invented::Rng rng(40);
    std::vector<invented::Pair> v;
    for (int i = 0; i < 3; ++i) v.emplace_back(rng, 65537);
    return v;
  }();
  return p;
}

// An executable's worth of invented bytes: 1 KiB of headers, 20 KiB of code, the rest read-only data.
struct Exe {
  Bytes bytes;
  en::gal::ImageInfo image;
  Exe(invented::Rng& rng, std::size_t size) : bytes(invented::random_bytes(rng, size)) {
    image.size_of_headers = 1024;
    image.source_size = size;
    const auto section = [&](std::uint32_t rva, std::size_t at, std::size_t length, std::uint32_t flags) {
      en::gal::Section s;
      s.rva = rva;
      s.virtual_size = s.raw_size = static_cast<std::uint32_t>(length);
      s.raw_offset = static_cast<std::uint32_t>(at);
      s.characteristics = flags;
      image.sections.push_back(s);
    };
    section(0x1000, 1024, 20480, en::gal::kSectionCode | en::gal::kSectionExecute | en::gal::kSectionRead);
    section(0x10000, 21504, size - 21504, en::gal::kSectionRead);
  }
  void plant(std::size_t at, const Bytes& what) {
    std::copy(what.begin(), what.end(), bytes.begin() + static_cast<std::ptrdiff_t>(at));
  }
};

std::string report_of(const cmd::KeyCheck& check) {
  const auto text = cmd::write_report(check);
  if (!text) FAIL(en::gal::report::describe(text.error()));
  const en::gal::report::Vocabulary* known[] = {&cmd::keys_vocabulary()};
  const auto linted = en::gal::report::lint(*text, known);
  if (!linted) FAIL(en::gal::report::describe(linted.error().front()));
  return *text;
}

}  // namespace

TEST_CASE("check: keys in the usual forms open every archive, and no trial runs") {
  invented::Rng rng(41);
  Exe exe(rng, 60000);
  const std::string pem = pairs()[0].pem();
  const auto text = std::as_bytes(std::span<const char>(pem));
  exe.plant(30001, Bytes(text.begin(), text.end()));
  exe.plant(40003, pairs()[1].der());
  exe.plant(50000, invented::wide(pairs()[2].pem()));
  const Closed a = closed(pairs()[0], rng, 20), b = closed(pairs()[1], rng, 30), c = closed(pairs()[2], rng, 40);
  const cmd::ArchiveInput input[] = {{a.index, a.data_bytes, 0}, {b.index, b.data_bytes, 0}, {c.index, c.data_bytes, 1}};
  const cmd::KeyCheck check = cmd::check_keys(exe.bytes, exe.image, input, {.threads = 2});
  CHECK(check.complete());
  CHECK(check.opened() == 3);
  CHECK_FALSE(check.trial_ran);
  CHECK(check.archives[0].by == OpenedBy::Text);
  CHECK(check.archives[1].by == OpenedBy::Binary);
  CHECK(check.archives[2].by == OpenedBy::Text);
  CHECK(check.archives[2].depth == 1);
  CHECK(check.archives[1].index.entries == 30);
  CHECK(check.archives[1].key_bits == 2048);
  CHECK(check.archives[1].exponent == en::dk::Exponent::E65537);
  CHECK(check.archives[1].blocks_opened == b.index.size() / 256);
  CHECK(report_of(check).find("\"complete\": true") != std::string::npos);
}

TEST_CASE("check: keys written plainly are found by the trial, which says how they lie and not where") {
  invented::Rng rng(42);
  Exe exe(rng, 60000);
  std::vector<Closed> archives;
  std::vector<cmd::ArchiveInput> input;
  for (std::size_t i = 0; i < 3; ++i) {
    Bytes n = pairs()[i].modulus();
    std::reverse(n.begin(), n.end());
    exe.plant(40008 + 528 * i, n);
    archives.push_back(closed(pairs()[i], rng, 10 + i));
  }
  for (const Closed& a : archives) input.push_back({a.index, a.data_bytes, 0});
  const cmd::KeyCheck check = cmd::check_keys(exe.bytes, exe.image, input, {.threads = 3});
  CHECK(check.complete());
  CHECK(check.trial_ran);
  CHECK_FALSE(check.trial_cut);
  CHECK(check.trial_permille == 1000);
  CHECK(check.trial_keys == 3);
  CHECK(check.close_together);
  CHECK(check.evenly_spaced);
  CHECK(check.archives[0].trial == TrialRun::Whole);
  CHECK(check.archives[1].trial == TrialRun::No);  // its key was met beside the first
  for (const cmd::ArchiveCheck& a : check.archives) {
    CHECK(a.by == OpenedBy::Trial);
    CHECK(a.order == en::dk::NumberOrder::Little);
    CHECK(a.align == 8);
    CHECK(a.section == cmd::SectionKind::ReadOnly);
  }
  const std::string text = report_of(check);
  for (const char* place : {"40008", "40536", "41064"}) CHECK(text.find(place) == std::string::npos);
}

TEST_CASE("check: one key missing, one unlike the others, one key for two archives") {
  invented::Rng rng(43);
  Exe exe(rng, 60000);
  exe.plant(30000, pairs()[0].der());
  exe.plant(5000, pairs()[1].modulus());  // in the code
  invented::Rng other(44);
  const invented::Pair absent(other, 65537);
  const Closed a = closed(pairs()[0], rng, 20), b = closed(pairs()[0], rng, 5), c = closed(absent, rng, 9),
               d = closed(pairs()[1], rng, 9);
  const cmd::ArchiveInput input[] = {
      {a.index, a.data_bytes, 0}, {b.index, b.data_bytes, 0}, {c.index, c.data_bytes, 0}, {d.index, d.data_bytes, 0}};
  const cmd::KeyCheck check = cmd::check_keys(exe.bytes, exe.image, input, {.threads = 3});
  CHECK_FALSE(check.complete());
  CHECK(check.opened() == 3);
  CHECK(check.archives[0].by == OpenedBy::Binary);
  CHECK(check.archives[1].by == OpenedBy::Binary);
  CHECK(check.archives[2].by == OpenedBy::None);
  CHECK(check.archives[2].trial == TrialRun::Whole);
  CHECK(check.archives[3].by == OpenedBy::Trial);
  CHECK(check.archives[3].section == cmd::SectionKind::Code);
  CHECK(check.trial_keys == 1);
  CHECK_FALSE(check.evenly_spaced);
  CHECK(report_of(check).find("\"complete\": false") != std::string::npos);
}

TEST_CASE("check: an index in the clear, one of another format, one of a strange size, and no trial") {
  invented::Rng rng(45);
  Exe exe(rng, 40000);
  exe.plant(30000, pairs()[0].der());
  const invented::WrittenIndex w = invented::write(invented::spec(rng, 8, 3));
  const Bytes strange = pairs()[0].close_all(invented::random_bytes(rng, 2000));
  const Bytes odd(1000, std::byte{1});
  const cmd::ArchiveInput input[] = {{w.plain, w.bdt_bytes, 0}, {strange, 5000, 0}, {odd, 5000, 0}, {{}, 0, 0}};
  const cmd::KeyCheck check =
      cmd::check_keys(exe.bytes, exe.image, input, {.threads = 1, .trial_limit = std::chrono::milliseconds(0)});
  CHECK(check.archives[0].by == OpenedBy::Plain);
  CHECK(check.archives[0].index.holds());
  CHECK(check.archives[1].by == OpenedBy::Binary);  // the key opens it, whatever it holds
  CHECK_FALSE(check.archives[1].index.holds());
  CHECK_FALSE(check.archives[2].whole_blocks);
  CHECK_FALSE(check.archives[2].opened());
  CHECK_FALSE(check.archives[3].opened());
  CHECK_FALSE(check.trial_ran);
  CHECK_FALSE(check.complete());
  report_of(check);
}

TEST_CASE("check: the trial stops at its time limit and says so") {
  invented::Rng rng(46);
  Exe exe(rng, 3u << 20);
  const Closed a = closed(pairs()[0], rng, 5);
  const cmd::ArchiveInput input[] = {{a.index, a.data_bytes, 0}};
  const cmd::KeyCheck check =
      cmd::check_keys(exe.bytes, exe.image, input, {.threads = 2, .trial_limit = std::chrono::milliseconds(50)});
  CHECK(check.trial_cut);
  CHECK(check.archives[0].trial == TrialRun::Cut);
  CHECK(check.trial_permille < 1000);
  report_of(check);
}
