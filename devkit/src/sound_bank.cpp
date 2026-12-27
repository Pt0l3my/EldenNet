#include "en/dk/sound_bank.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "little.hpp"

namespace en::dk {
namespace {

constexpr std::uint8_t kSound = 2, kAction = 3, kEvent = 4;
constexpr bool group(std::uint8_t kind) { return kind == 5 || kind == 6 || kind == 7 || kind == 9; }
constexpr bool settings(std::uint8_t kind) { return kind == 16 || kind == 17; }
constexpr std::uint32_t kPlays = 4;       // in the high byte of what an action does
constexpr std::size_t kMostParents = 32;  // a sound's, one within the other

// Goes over an entry; once something isn't there, `right` is false and stays so.
struct Reader {
  little::Bytes bytes;
  std::uint64_t at = 0;
  bool right = true;

  void pass(std::uint64_t count) {
    right = right && little::fits(bytes, at, count);
    if (right) at += count;
  }
  little::Bytes piece(std::uint32_t count) {
    const std::uint64_t from = at;
    pass(count);
    return right ? bytes.subspan(static_cast<std::size_t>(from), count) : little::Bytes{};
  }
  template <class T>
  T take() {
    const std::uint64_t from = at;
    pass(sizeof(T));
    return right ? little::number<T>(bytes, from) : T{0};
  }
  // A number in as many bytes as it needs, seven bits each, the highest first.
  std::uint32_t small() {
    std::uint32_t out = 0;
    for (int i = 0; i < 5; ++i) {
      const auto b = take<std::uint8_t>();
      out = out << 7 | (b & 0x7fu);
      if (!right || (b & 0x80u) == 0) return out;
    }
    right = false;
    return 0;
  }
  // What a sound and a group have alike: the effects on it, then the bus and the parent.
  std::uint32_t parent() {
    pass(1);
    if (const auto effects = take<std::uint8_t>(); effects != 0) pass(1 + std::uint64_t{effects} * 7);
    pass(1 + 4);
    return take<std::uint32_t>();
  }
};

}  // namespace

namespace {
// What a maker is told, from its own entry or the sound's.
SoundBank::Settings told(std::uint32_t packer, little::Bytes bytes, bool apart) {
  constexpr float kLongest = 86'400;  // a day: anything longer is no length
  SoundBank::Settings out{.bytes = static_cast<std::uint32_t>(bytes.size()), .apart = apart, .seconds = {}};
  if (packer >> 16 == kSilenceMaker && bytes.size() == 12) {
    const auto seconds = std::bit_cast<float>(little::u32(bytes, 0));
    if (std::isfinite(seconds) && seconds >= 0 && seconds <= kLongest) out.seconds = seconds;
  }
  return out;
}
}  // namespace

struct SoundBankReader {
  little::Bytes all;
  const SoundBankLimits& limits;
  SoundBank out;
  // By an entry's number: what an action plays, a sound's or a group's parent, which of the sounds it is.
  std::map<std::uint32_t, std::uint32_t> targets, parents, sounds;
  std::vector<std::pair<std::uint32_t, std::vector<std::uint32_t>>> events;  // with their actions
  std::map<std::uint32_t, std::pair<std::uint32_t, SoundBank::Settings>> apart;  // whose they are, and what they say
  // What was too short to read: these actions, and whether a sound or a group was, so that any group may hold more.
  std::set<std::uint32_t> odd_actions = {};
  bool odd_below = false;

  std::optional<Fault> read() {
    if (!little::begins(all, "BKHD")) return Fault{FaultKind::Malformed, 0, 0, 0};
    std::optional<std::pair<std::uint64_t, std::uint64_t>> index, data, entries;
    for (std::uint64_t at = 0; at < all.size();) {
      if (!little::fits(all, at, 8)) return Fault{FaultKind::Malformed, at, all.size() - at, 8};
      const std::uint64_t from = at + 8, bytes = little::u32(all, at + 4);
      if (!little::fits(all, from, bytes)) return Fault{FaultKind::Malformed, at + 4, bytes, all.size() - from};
      const little::Bytes name = all.subspan(static_cast<std::size_t>(at), 4);
      if (at == 0) {
        if (bytes < 8) return Fault{FaultKind::Malformed, 4, bytes, 8};
        out.version_ = little::u32(all, from), out.number_ = little::u32(all, from + 4);
        // A version is a small number; the other way round it is a large one.
        if (out.version_ > 0xffff) return Fault{FaultKind::Unsupported, from, out.version_, 0xffff};
      } else if (little::begins(name, "DIDX")) {
        index = {from, bytes};
      } else if (little::begins(name, "DATA")) {
        data = {from, bytes};
      } else if (little::begins(name, "HIRC")) {
        entries = {from, bytes};
      }
      at = from + bytes;
    }
    if (index) {
      if (const auto fault = read_index(*index, data.value_or(std::pair<std::uint64_t, std::uint64_t>{0, 0}))) return fault;
    }
    if (entries && out.version_ == kSoundBankVersion) {
      if (const auto fault = read_entries(entries->first, entries->second)) return fault;
      settle();
      follow();
    }
    return std::nullopt;
  }

  std::optional<Fault> read_index(std::pair<std::uint64_t, std::uint64_t> index,
                                  std::pair<std::uint64_t, std::uint64_t> data) {
    constexpr std::uint64_t kEach = 12;
    const std::uint64_t count = index.second / kEach;
    if (index.second % kEach != 0) return Fault{FaultKind::Malformed, index.first, index.second, kEach};
    if (count > limits.max_recordings) return Fault{FaultKind::TooLarge, index.first, count, limits.max_recordings};
    for (std::uint64_t i = 0; i < count; ++i) {
      const std::uint64_t at = index.first + i * kEach;
      const std::uint64_t from = little::u32(all, at + 4), bytes = little::u32(all, at + 8);
      if (from + bytes > data.second) return Fault{FaultKind::Malformed, at + 4, from + bytes, data.second};
      out.recordings_.push_back({little::u32(all, at), data.first + from, static_cast<std::uint32_t>(bytes)});
    }
    return std::nullopt;
  }

  std::optional<Fault> read_entries(std::uint64_t at, std::uint64_t bytes) {
    const std::uint64_t end = at + bytes;
    if (bytes < 4) return Fault{FaultKind::Malformed, at, bytes, 4};
    const std::uint32_t count = little::u32(all, at);
    if (count > limits.max_entries) return Fault{FaultKind::TooLarge, at, count, limits.max_entries};
    at += 4;
    for (std::uint32_t i = 0; i < count; ++i) {
      if (end - at < 9) return Fault{FaultKind::Malformed, at, end - at, 9};
      const std::uint8_t kind = little::u8(all, at);
      const std::uint32_t length = little::u32(all, at + 1);
      if (length < 4 || length > end - at - 5) return Fault{FaultKind::Malformed, at + 1, length, end - at - 5};
      take(kind, all.subspan(static_cast<std::size_t>(at) + 5, length));
      ++out.entries_;
      at += 5 + std::uint64_t{length};
    }
    return at == end ? std::nullopt : std::optional(Fault{FaultKind::Malformed, at, end - at, 0});
  }

  void take(std::uint8_t kind, little::Bytes entry) {
    Reader r{entry};
    const auto number = r.take<std::uint32_t>();
    if (kind == kSound) {
      SoundBank::Sound s;
      s.number = number, s.packer = r.take<std::uint32_t>();
      const auto lies = r.take<std::uint8_t>();
      s.recording = r.take<std::uint32_t>();
      r.pass(4 + 1);
      if (s.made()) s.settings = told(s.packer, r.piece(r.take<std::uint32_t>()), false);
      s.parent = r.parent();
      r.right = r.right && lies <= 2;
      if (r.right) {
        s.lies = static_cast<SoundBank::Lies>(lies);
        sounds.emplace(number, static_cast<std::uint32_t>(out.sounds_.size()));
        parents.emplace(number, s.parent);
        out.sounds_.push_back(s);
      }
    } else if (kind == kAction) {
      const auto does = r.take<std::uint16_t>();
      const auto target = r.take<std::uint32_t>();
      if (r.right && does >> 8 == kPlays) targets.emplace(number, target);
    } else if (kind == kEvent) {
      const std::uint32_t count = r.small();
      r.right = r.right && little::fits(r.bytes, r.at, count, 4);
      std::vector<std::uint32_t> actions;
      for (std::uint32_t i = 0; r.right && i < count; ++i) actions.push_back(r.take<std::uint32_t>());
      if (r.right) events.emplace_back(number, std::move(actions));
    } else if (settings(kind)) {
      const auto whose = r.take<std::uint32_t>();
      const little::Bytes bytes = r.piece(r.take<std::uint32_t>());
      if (r.right) apart.try_emplace(number, whose, told(whose, bytes, true));
    } else if (group(kind)) {
      const std::uint32_t parent = r.parent();
      if (r.right) parents.emplace(number, parent);
    }
    if (r.right) return;
    ++out.odd_;
    if (kind == kAction) odd_actions.insert(number);
    odd_below = odd_below || kind == kSound || group(kind);
  }

  // A made sound that says nothing itself has its settings in an entry of the same maker.
  void settle() {
    for (SoundBank::Sound& s : out.sounds_) {
      if (!s.made() || s.settings.bytes != 0) continue;
      const auto at = apart.find(s.recording);
      if (at != apart.end() && at->second.first == s.packer) s.settings = at->second.second;
    }
  }

  // From each event to the sounds it plays: the one that an action names, or all below the group that it names.
  void follow() {
    std::map<std::uint32_t, std::vector<std::uint32_t>> below;  // by a group's number: which of the sounds
    std::uint32_t steps = 0;
    for (std::uint32_t s = 0; s < out.sounds_.size(); ++s) {
      std::uint32_t up = out.sounds_[s].parent;
      for (std::size_t depth = 0; up != 0; ++depth) {
        if (depth == kMostParents) {
          odd_below = true;
          break;
        }
        if (++steps > limits.max_steps) return void(out.cut_short_ = true);
        auto& those = below[up];
        if (!those.empty() && those.back() == s) break;  // a group within itself
        those.push_back(s);
        const auto next = parents.find(up);
        up = next == parents.end() ? 0 : next->second;
      }
    }
    for (const auto& [number, actions] : events) {
      SoundBank::Event& e = out.events_.emplace_back(SoundBank::Event{number, {}, false});
      std::set<std::uint32_t> plays;
      for (const std::uint32_t action : actions) {
        const auto target = targets.find(action);
        if (target == targets.end()) {
          e.more = e.more || odd_actions.contains(action);
          continue;
        }
        if (const auto one = sounds.find(target->second); one != sounds.end()) {
          plays.insert(one->second);
          continue;
        }
        e.more = e.more || odd_below;
        if (const auto many = below.find(target->second); many != below.end()) {
          if (many->second.size() > limits.max_steps - steps) {
            out.cut_short_ = e.more = true;
            continue;
          }
          steps += static_cast<std::uint32_t>(many->second.size());
          plays.insert(many->second.begin(), many->second.end());
        } else if (!parents.contains(target->second)) {
          ++out.elsewhere_, e.more = true;
        }
      }
      e.sounds.assign(plays.begin(), plays.end());
    }
  }
};

proto::Expected<SoundBank, Fault> open_sound_bank(std::span<const std::byte> bank, const SoundBankLimits& limits) {
  SoundBankReader reader{bank, limits, {}, {}, {}, {}, {}, {}};
  if (const auto fault = reader.read()) return proto::Unexpected{*fault};
  return std::move(reader.out);
}

}  // namespace en::dk
