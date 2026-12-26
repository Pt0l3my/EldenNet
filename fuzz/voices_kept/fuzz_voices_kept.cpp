// en_fuzz_voices_kept: the two lists that keep whose voice is which, as they come back from the player's disk
// (en-voice's own_voices.hpp and samples.hpp): anybody may have edited one, and another program may have cut it off.
// The first byte picks the list and how many doings of the player's follow, two bytes each; the rest is the file. A
// finding, besides an exception and any sanitizer report: a list that is written and reads back as another; a folder's
// name that is none of ours; two files of one person under one number, or a next number that is taken already; a file
// in use that isn't there; a stretch of none; a file taken from the disk that the player didn't remove.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

#include "en/voice/own_voices.hpp"
#include "en/voice/samples.hpp"

namespace {

using namespace en::voice;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

void folder_name(std::string_view id) {
  const bool ours = !id.empty() && id.size() <= 64 && std::ranges::all_of(id, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
  if (!ours) fail("a folder's name that is none of ours");
}

// Somebody who speaks for four seconds and a half.
const Sound& a_voice() {
  static const Sound made = [] {
    Sound s;
    s.rate = kRateMin;
    for (int i = 0; i < 9 * kRateMin / 2; ++i) {
      s.samples.push_back(static_cast<std::int16_t>(9000.0 * std::sin(static_cast<double>(i) * 0.3)));
    }
    return s;
  }();
  return made;
}

void check(const OwnVoices& v) {
  for (const auto& [id, p] : v.people()) {
    folder_name(id);
    if (!p.like.empty()) folder_name(p.like);
    if (!p.like.empty() && (p.like == id || p.use != 0)) fail("a voice of their own and another's at once");
    if (p.files.size() > OwnVoices::kFilesEach) fail("more files than one may have");
    if (p.use != 0 && v.file(id, p.use) == nullptr) fail("a file in use that isn't there");
    for (const OwnVoices::File& f : p.files) {
      if (f.number == 0 || std::ranges::count(p.files, f.number, &OwnVoices::File::number) != 1) {
        fail("a file without a number of its own");
      }
      if (f.number >= p.next && f.number != UINT32_MAX) fail("a number that would be given again");
      if (f.parts.empty() || f.parts.size() > kStretches || f.part >= f.parts.size()) {
        fail("a file without its stretch");
      }
      for (const OwnVoices::Part& q : f.parts) {
        if (q.at.to_ms <= q.at.from_ms) fail("a stretch of none");
        if (q.words.size() > OwnVoices::kWordsMost) fail("more words than a stretch holds");
      }
    }
  }
}

// Whether two lists tell the same of everybody who has something.
bool same(const OwnVoices& a, const OwnVoices& b) {
  const auto told = [](const OwnVoices& from, const OwnVoices& to) {
    return std::ranges::all_of(from.people(), [&](const auto& one) {
      const auto& [id, p] = one;
      if (p.files.empty() && p.like.empty()) return true;
      const OwnVoices::Person* const q = to.person(id);
      if (q == nullptr || q->use != p.use || q->like != p.like || q->next != p.next) return false;
      return std::ranges::equal(p.files, q->files, [](const auto& x, const auto& y) {
        return x.number == y.number && x.length_ms == y.length_ms && x.part == y.part && x.parts == y.parts;
      });
    });
  };
  return told(a, b) && told(b, a);
}

void own(std::string_view doings, std::string_view file) {
  OwnVoices v;
  v.read_kept(file);
  if (!OwnVoices::is_list(file) && !v.people().empty()) fail("read, and said to be no list");
  if (v.take_kept()) fail("a list written that nobody changed");
  check(v);
  bool marks = false;  // words that a page sent and that hold what is no letter at all: the file has a mark there
  for (std::size_t i = 0; i + 1 < doings.size(); i += 2) {
    const auto what = static_cast<unsigned char>(doings[i]), which = static_cast<unsigned char>(doings[i + 1]);
    // Somebody of the list, or one who isn't in it, and one of their files, or none of them.
    std::string id = "you", other = "somebody";
    if (!v.people().empty()) {
      id = std::next(v.people().begin(), which % v.people().size())->first;
      other = std::next(v.people().begin(), what % v.people().size())->first;
    }
    if (which >= 0xF0) id = "one_more";
    const OwnVoices::Person* const p = v.person(id);
    const std::uint32_t number =
        p == nullptr || p->files.empty() ? which : p->files[(what >> 4) % p->files.size()].number;
    std::optional<std::uint32_t> removed;
    switch (what & 0x0Fu) {
      case 0: (void)v.add(id, {a_voice(), {{0, 3'500}, {500, 4'200}}}); break;
      case 1: (void)v.use(id, number); break;
      case 2:
        if (v.remove(id, number)) removed = number;
        break;
      case 3: (void)v.next_part(id, number); break;
      case 4:
        (void)v.say(id, number, doings.substr(i));
        marks = marks || std::ranges::any_of(doings, [](char c) { return static_cast<unsigned char>(c) >= 0x80; });
        break;
      case 5: (void)v.like(id, other); break;
      case 6: (void)v.none(id); break;
      case 7: (void)v.hear(id, number); break;
      case 8:
        if (const auto w = v.want()) v.told(*w, a_voice());
        break;
      case 9:
        if (const auto w = v.want()) v.told(*w, std::nullopt);
        break;
      case 10:
        if (const auto w = v.want()) v.gone(*w);
        break;
      case 11: v.lies(id, which); break;
      default: (void)v.take_heard(); break;
    }
    for (const OwnVoices::Out& o : v.take_files()) {
      folder_name(o.id);
      if (o.wav.empty() && o.number != removed) fail("a file taken away unasked");
      if (!o.wav.empty() && !read_wav(o.wav)) fail("a file written that is no sound");
    }
    check(v);
  }
  OwnVoices::Samples game{{"somebody", nullptr}};
  v.put_into(game);
  if (const auto kept = v.take_kept()) {
    if (!OwnVoices::is_list(*kept)) fail("a list written that is none");
    OwnVoices again;
    again.read_kept(*kept);
    if (!marks && !same(v, again)) fail("a list written that reads back as another");
  }
}

void of_the_game(bool on, std::string_view file) {
  SampleBook b;
  b.people({{"wrenna", "Wrenna", {1, 2}, 7}, {"old_tam", "Old Tam", {3}, 8, true}});
  b.read_kept(file, "1.16.1");
  if (!SampleBook::is_kept(file) && std::ranges::any_of(b.entries(), [](const auto& e) { return e.use.has_value(); })) {
    fail("read, and said to be no list");
  }
  (void)b.take_kept();
  b.allow(on);
  (void)b.next(true, true, {});
  b.told_name(1, "Somebody");
  for (const SampleBook::File& f : b.take_files()) folder_name(f.id);
  b.look_again();
  if (const auto kept = b.take_kept()) {
    if (!SampleBook::is_kept(*kept)) fail("a list written that is none");
    SampleBook again;
    again.people({{"wrenna", "Wrenna", {1, 2}, 7}, {"old_tam", "Old Tam", {3}, 8, true}});
    again.read_kept(*kept, "1.16.1");
    for (const SampleBook::Entry& e : b.entries()) {
      const SampleBook::Entry* const same = again.entry(e.id);
      if (same != nullptr && same->use != e.use) fail("a choice written that reads back as another");
    }
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const std::string_view rest(reinterpret_cast<const char*>(data) + 1, size - 1);
  if ((data[0] & 0x80u) != 0) {
    of_the_game((data[0] & 1u) != 0, rest);
    return 0;
  }
  const std::size_t doings = std::min<std::size_t>(2u * (data[0] & 0x1Fu), rest.size());
  own(rest.substr(0, doings), rest.substr(doings));
  return 0;
}
