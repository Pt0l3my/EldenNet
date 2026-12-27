#include "invented_sound.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <string_view>

#include "en/dk/paths.hpp"
#include "en/dk/sound_bank.hpp"

namespace invented {
namespace {

void put(Bytes& b, std::uint64_t n, std::size_t bytes) {
  for (std::size_t i = 0; i < bytes; ++i) b.push_back(static_cast<std::byte>(i < 8 ? n >> (8 * i) & 0xff : 0));
}
void put(Bytes& b, const Bytes& more) { b.insert(b.end(), more.begin(), more.end()); }
void part(Bytes& b, std::string_view name, const Bytes& bytes) {
  for (const char c : name) put(b, static_cast<unsigned char>(c), 1);
  put(b, bytes.size(), 4);
  put(b, bytes);
}

void node(Bytes& b, std::uint8_t effects, std::uint32_t parent) {
  put(b, 0, 1), put(b, effects, 1);
  if (effects != 0) put(b, 0, 1);
  for (std::size_t i = 0; i < effects; ++i) put(b, 0x5555, 7);
  put(b, 0, 1), put(b, 0, 4), put(b, parent, 4);
  put(b, 0, 9);  // what follows isn't read
}

struct BitsOut {
  Bytes bytes;
  std::size_t at = 0;
  void put(std::uint32_t n, unsigned count) {
    for (unsigned i = 0; i < count; ++i, ++at) {
      if (at % 8 == 0) bytes.push_back(std::byte{0});
      if (n >> i & 1) bytes.back() |= static_cast<std::byte>(1u << (at % 8));
    }
  }
};

// Three books, one of each other part, in the simplest form that has something of everything.
Bytes books(const RecordingSpec& spec) {
  BitsOut b;
  b.put(2, 8), b.put(0, 10), b.put(97, 10), b.put(spec.book, 10);
  b.put(0, 6);  // one floor: two parts, of the classes 0 and 1
  b.put(2, 5), b.put(0, 4), b.put(1, 4);
  b.put(1, 3), b.put(0, 2), b.put(2, 8);                              // two numbers wide, no other class within
  b.put(0, 3), b.put(1, 2), b.put(1, 8), b.put(0, 8), b.put(3, 8);  // one wide, two within
  b.put(1, 2), b.put(7, 4), b.put(100, 7), b.put(90, 7), b.put(5, 7);
  b.put(0, 6);  // one residue
  b.put(2, 2), b.put(0, 24), b.put(500, 24), b.put(31, 24), b.put(1, 6), b.put(1, 8);
  b.put(5, 3), b.put(0, 1), b.put(0, 3), b.put(1, 1), b.put(3, 5);
  for (int i = 0; i < 4; ++i) b.put(static_cast<std::uint32_t>(i % 3), 8);
  b.put(0, 6);  // one mapping
  b.put(0, 1);
  if (spec.channels == 2) {
    b.put(1, 1), b.put(0, 8), b.put(0, 1), b.put(1, 1);
  } else {
    b.put(0, 1);
  }
  b.put(0, 2), b.put(0, 8), b.put(0, 8), b.put(0, 8);
  b.put(1, 6);  // two modes
  b.put(0, 1), b.put(0, 8), b.put(1, 1), b.put(0, 8);
  b.put(0, spec.too_many);
  return b.bytes;
}

}  // namespace

void BankSpec::line(std::uint32_t voice, std::uint32_t recording, std::uint8_t lies) {
  const auto n = static_cast<std::uint32_t>(sounds.size()) * 10 + 5'000;
  sounds.push_back({.number = n, .recording = recording, .lies = lies});
  actions.push_back({n + 1, n});
  events.push_back({en::dk::sound_name_hash(en::dk::voice_event_name(voice)), {n + 1}});
}

Bytes silence(float seconds) {
  Bytes b;
  put(b, std::bit_cast<std::uint32_t>(seconds), 4), put(b, 0, 8);
  return b;
}

Bytes sound_bank(const BankSpec& spec) {
  Bytes out, head, index, data, entries;
  put(head, spec.version, 4), put(head, spec.number, 4), put(head, 0, 12);
  part(out, "BKHD", head);
  for (const auto& [number, bytes] : spec.recordings) {
    while (data.size() % 16 != 0) data.push_back(std::byte{0});
    put(index, number, 4), put(index, data.size(), 4), put(index, bytes.size(), 4);
    put(data, bytes);
  }
  if (!spec.recordings.empty()) part(out, "DIDX", index), part(out, "DATA", data);
  std::uint32_t count = 0;
  const auto entry = [&](std::uint8_t kind, std::uint32_t number, const Bytes& rest) {
    ++count;
    put(entries, kind, 1), put(entries, rest.size() + 4, 4), put(entries, number, 4), put(entries, rest);
  };
  for (const SoundSpec& s : spec.sounds) {
    Bytes b;
    put(b, s.packer, 4), put(b, s.lies, 1), put(b, s.recording, 4), put(b, 1234, 4), put(b, 1, 1);
    if ((s.packer & 15) == 2) {
      const Bytes told = s.settings.value_or(Bytes(6, std::byte{0x99}));
      put(b, told.size(), 4), put(b, told);
    }
    node(b, s.effects, s.parent);
    entry(2, s.number, b);
  }
  for (const ActionSpec& a : spec.actions) {
    Bytes b;
    put(b, a.does, 2), put(b, a.target, 4), put(b, 0, 5);
    entry(3, a.number, b);
  }
  for (const EventSpec& e : spec.events) {
    Bytes b;
    if (e.actions.size() > 127) put(b, 0x80 | e.actions.size() >> 7, 1);
    put(b, e.actions.size() & 127, 1);
    for (const std::uint32_t a : e.actions) put(b, a, 4);
    entry(4, e.number, b);
  }
  for (const GroupSpec& g : spec.groups) {
    Bytes b;
    node(b, 1, g.parent);
    entry(g.kind, g.number, b);
  }
  for (const auto& s : spec.settings) {
    Bytes b;
    put(b, s.packer, 4), put(b, s.bytes.size(), 4), put(b, s.bytes), put(b, 0, 7);
    entry(s.kind, s.number, b);
  }
  for (const auto& [kind, bytes] : spec.others) entry(kind, 1, bytes);
  Bytes all;
  put(all, count, 4), put(all, entries);
  if (count != 0) part(out, "HIRC", all);
  part(out, "STMG", Bytes(5));  // a part that nobody asks for
  return out;
}

Bytes recording(const RecordingSpec& spec) {
  Bytes data(spec.seek), inner, out, head;
  const Bytes b = books(spec);
  put(data, b.size(), 2), put(data, b);
  const std::size_t first = data.size();
  for (const std::uint16_t n : spec.packets) {
    put(data, n, 2);
    data.insert(data.end(), n, std::byte{0x11});
  }
  const bool vorbis = spec.packing == 0xffff;
  const std::uint32_t each = vorbis ? 0u : 2u * spec.channels;
  put(head, spec.packing, 2), put(head, spec.channels, 2), put(head, spec.rate, 4);
  put(head, each == 0 ? 9'000 : each * spec.rate, 4), put(head, each, 2), put(head, 0, 2);
  put(head, spec.head - 0x12, 2), put(head, 0, 2), put(head, 0x3104, 4);
  if (vorbis) {
    const auto samples = static_cast<std::uint32_t>(spec.seconds * spec.rate);
    put(head, samples, 4), put(head, 0, 4), put(head, data.size(), 4), put(head, 0, 4), put(head, spec.seek, 4);
    put(head, first, 4), put(head, spec.largest, 2), put(head, 0, 2), put(head, 0, 12), put(head, 0x8, 1), put(head, 0xb, 1);
  } else {
    data.resize(static_cast<std::size_t>(spec.seconds * spec.rate) * each);
  }
  head.resize(spec.head);
  for (const char c : std::string_view("WAVE")) put(inner, static_cast<unsigned char>(c), 1);
  part(inner, "fmt ", head);
  if (spec.between) part(inner, "JUNK", Bytes(7)), put(inner, 0, 1);
  part(inner, "data", data);
  part(out, "RIFF", inner);
  return out;
}

}  // namespace invented
