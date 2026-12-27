// en_fuzz_voices_kept: the two lists that keep whose voice is which, as they come back from the player's disk
// (en-voice's own_voices.hpp and samples.hpp): anybody may have edited one, and another program may have cut it off.
// The first byte picks the list and how many doings of the player's follow, two bytes each; the rest is the file. A
// finding, besides an exception and any sanitizer report: a list that is written and reads back as another; an id that
// is none of ours; two files under one number, name or place, a place outside the folder, or a number given twice; a
// file in use that isn't there; a stretch of none; a file taken from the disk that the player didn't remove.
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

void our_id(std::string_view id) {
  const bool ours = !id.empty() && id.size() <= 64 && std::ranges::all_of(id, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
  if (!ours) fail("an id that is none of ours");
}

// A name in the folder itself, or one in a character's folder there (an earlier EldenNet's); nothing that leads out.
void place(std::string_view at) {
  if (const std::size_t slash = at.find('/'); slash != at.npos) {
    our_id(at.substr(0, slash));
    at.remove_prefix(slash + 1);
  }
  const auto as_wav = [](char a, char b) { return a == b || (b >= 'a' && b <= 'z' && a == b - 'a' + 'A'); };
  const bool ends = at.size() > 4 && std::ranges::equal(at.substr(at.size() - 4), std::string_view(".wav"), as_wav);
  const bool ours = ends && std::ranges::none_of(at, [](char c) {
    return static_cast<unsigned char>(c) < 0x20 || std::string_view("/\\:*?\"<>|").find(c) != std::string_view::npos;
  });
  if (!ours) fail("a place outside the folder");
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
  if (v.files().size() > OwnVoices::kFilesMost) fail("more files than there may be");
  for (const OwnVoices::File& f : v.files()) {
    if (f.number == 0 || std::ranges::count(v.files(), f.number, &OwnVoices::File::number) != 1) {
      fail("a file without a number of its own");
    }
    if (f.name.empty() || f.name.size() > OwnVoices::kNameMost ||
        std::ranges::count(v.files(), f.name, &OwnVoices::File::name) != 1) {
      fail("a file without a name of its own");
    }
    place(f.at);
    if (std::ranges::count(v.files(), f.at, &OwnVoices::File::at) != 1) fail("two files at one place");
    if (f.parts.empty() || f.parts.size() > kStretches || f.part >= f.parts.size()) fail("a file without its stretch");
    for (const OwnVoices::Part& q : f.parts) {
      if (q.at.to_ms <= q.at.from_ms) fail("a stretch of none");
      if (q.words.size() > OwnVoices::kWordsMost) fail("more words than a stretch holds");
    }
  }
  for (const auto& [id, p] : v.people()) {
    our_id(id);
    if (!p.like.empty()) our_id(p.like);
    if (p.like == id) fail("a voice of their own from themselves");
    if (p.use != 0 && v.file(p.use) == nullptr) fail("a file in use that isn't there");
    if (p.on && p.use == 0) fail("a voice that is on, and none given");
  }
}

// Whether two lists tell the same of every file, and of everybody who has something.
bool same(const OwnVoices& a, const OwnVoices& b) {
  const auto told = [](const OwnVoices& from, const OwnVoices& to) {
    return std::ranges::all_of(from.people(), [&](const auto& one) {
      const OwnVoices::Person* const q = to.person(one.first);
      return one.second == OwnVoices::Person{} || (q != nullptr && *q == one.second);
    });
  };
  return told(a, b) && told(b, a) && std::ranges::equal(a.files(), b.files(), [](const auto& x, const auto& y) {
    return x.number == y.number && x.name == y.name && x.at == y.at && x.length_ms == y.length_ms &&
           x.part == y.part && x.parts == y.parts;
  });
}

void own(std::string_view doings, std::string_view file) {
  OwnVoices v;
  v.read_kept(file);
  if (!OwnVoices::is_list(file) && !(v.people().empty() && v.files().empty())) fail("read, and said to be no list");
  if (v.take_kept()) fail("a list written that nobody changed");
  check(v);
  // Words or a name that a page sent and that hold what is no letter at all: the list has a mark there.
  bool marks = false;
  std::uint32_t highest = 0;
  for (const OwnVoices::File& f : v.files()) highest = std::max(highest, f.number);
  for (std::size_t i = 0; i + 1 < doings.size(); i += 2) {
    const auto what = static_cast<unsigned char>(doings[i]), which = static_cast<unsigned char>(doings[i + 1]);
    // Somebody of the list, or one who isn't in it, and one of their files, or none of them.
    std::string id = "you", other = "somebody";
    if (!v.people().empty()) {
      id = std::next(v.people().begin(), which % v.people().size())->first;
      other = std::next(v.people().begin(), what % v.people().size())->first;
    }
    if (which >= 0xF0) id = "one_more";
    const std::uint32_t number = v.files().empty() ? which : v.files()[(what >> 4) % v.files().size()].number;
    const std::string_view text = doings.substr(i, which);
    const auto odd = [&] {
      marks = marks || std::ranges::any_of(text, [](char c) { return static_cast<unsigned char>(c) >= 0x80; });
    };
    std::string removed;
    switch (what & 0x0Fu) {
      case 0:
        odd();
        if (const auto got = v.add({a_voice(), {{0, 3'500}, {500, 4'200}}}, text)) {
          if (*got <= highest) fail("a number given twice");
          highest = *got;
        }
        break;
      case 1: (void)v.choose(id, number); break;
      case 2: {
        const OwnVoices::File* const f = v.file(number);
        const std::string at = f != nullptr ? f->at : std::string();
        if (v.remove(number)) removed = at;
        break;
      }
      case 3: (void)v.next_part(number); break;
      case 4:
        odd();
        (void)v.say(number, text);
        break;
      case 5: (void)v.like(id, other); break;
      case 6: (void)v.none(id); break;
      case 7: (void)v.hear(number); break;
      case 8:
        if (const auto w = v.want()) v.told(*w, a_voice());
        break;
      case 9:
        if (const auto w = v.want()) v.told(*w, std::nullopt);
        break;
      case 10:
        if (const auto w = v.want()) v.gone(*w);
        break;
      case 11: v.lies(text); break;
      case 12: (void)v.turn(id, (what & 0x10u) != 0); break;
      case 13: (void)v.take_off(id); break;
      default: (void)v.take_heard(); break;
    }
    for (const OwnVoices::Out& o : v.take_files()) {
      place(o.at);
      if (o.wav.empty() && o.at != removed) fail("a file taken away unasked");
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
  for (const SampleBook::File& f : b.take_files()) our_id(f.id);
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
