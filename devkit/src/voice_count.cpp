#include "en/dk/voice_count.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>

#include "en/dk/recording.hpp"
#include "spread.hpp"

namespace en::dk {
namespace {

constexpr std::uint64_t kLargestBank = 256ull << 20, kLargestRecording = 8ull << 20;
constexpr std::size_t kStart = 1024;  // of a recording, for its head

struct Known {  // of a recording
  std::string file;                         // where it lies: the bank, or a file of its own
  std::uint64_t at = 0, bytes = 0;
  bool there = false, head = false;
  std::size_t length = kVoiceLengths;       // which step; past the last for none
};

class Counter {
 public:
  Counter(const Install& game, const VoiceCountAsk& ask) : game_(game), ask_(ask) {
    out_.bank_archives.resize(game.archives()), out_.file_archives.resize(game.archives());
  }

  proto::Expected<VoiceCount, Fault> all() {
    for (std::uint16_t n = 0; n < kVoiceBanks; ++n) {
      for (std::uint8_t folder = 0; folder < kVoiceFolders; ++folder) {
        const std::string path = voice_bank_path(n, folder);
        const auto there = game_.find(path);
        if (!there && there.error().kind == FaultKind::NotFound) continue;
        if (!there) return proto::Unexpected{there.error()};
        ++out_.banks, ++out_.bank_folders[folder], ++out_.bank_archives[there->archive()];
        if (const auto fault = bank(path, *there)) {
          if (out_.unread++ == 0) out_.why = *fault;
        }
      }
    }
    if (out_.banks == 0) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
    for (auto& [number, lies] : named_) {
      if (const auto fault = recording(number, lies)) return proto::Unexpected{*fault};
    }
    out_.recordings = static_cast<std::uint32_t>(named_.size());
    for (const auto& [version, b] : versions_) out_.versions.push_back(b);
    for (const auto& [form, times] : forms_) {
      const auto& [packing, channels, rate] = form;
      out_.forms.push_back({packing, channels, rate, times});
    }
    std::stable_sort(out_.forms.begin(), out_.forms.end(),
                     [](const auto& a, const auto& b) { return a.recordings > b.recordings; });
    check();
    ways();
    people();
    return std::move(out_);
  }

 private:
  std::optional<Fault> bank(const std::string& path, const Entry& entry) {
    if (entry.stored() > kLargestBank) return Fault{FaultKind::TooLarge, 0, entry.stored(), kLargestBank};
    const auto file = game_.read(entry);
    if (!file) return file.error();
    const std::span<const std::byte> bytes = file->bytes;
    const auto read = open_sound_bank(bytes);
    if (!read) return read.error();
    VoiceCount::Bank& v = versions_[read->version()];
    v.version = read->version(), ++v.banks, v.entries += read->entries(), v.odd += read->odd();
    v.events += static_cast<std::uint32_t>(read->events().size()), v.elsewhere += read->elsewhere();
    v.sounds += static_cast<std::uint32_t>(read->sounds().size()), out_.cut_short += read->cut_short();
    std::map<std::uint32_t, const SoundBank::Recording*> inside;
    for (const auto& r : read->recordings()) inside.emplace(r.number, &r);
    for (const auto& s : read->sounds()) {
      if (!s.recorded()) {
        ++out_.made;
        continue;
      }
      // One that lies whole in any bank is taken from there; the first part of another says no more than its file.
      auto& lies = named_.emplace(s.recording, s.lies).first->second;
      lies = std::min(lies, s.lies);
      if (s.lies != SoundBank::Lies::InBank) continue;
      const auto at = inside.find(s.recording);
      if (at == inside.end()) continue;
      Known& k = known_[s.recording];
      if (k.there) continue;
      k.file = path, k.at = at->second->at, k.bytes = at->second->bytes, k.there = true;
      const auto own = bytes.subspan(static_cast<std::size_t>(k.at), static_cast<std::size_t>(k.bytes));
      head(k, own);
    }
    for (const auto& e : read->events()) {
      auto& plays = events_[e.number];
      for (const std::uint32_t s : e.sounds) {
        if (read->sounds()[s].recorded()) plays.insert(read->sounds()[s].recording);
      }
    }
    return std::nullopt;
  }

  void head(Known& k, std::span<const std::byte> start) {
    const auto r = read_recording(start, k.bytes);
    if (!r) {
      if (out_.headless++ == 0) out_.head_why = r.error();
      return;
    }
    k.head = true;
    ++forms_[{r->packing, r->channels, r->rate}];
    out_.unlike += r->packing == kVorbisPacking && !r->vorbis;
    if (r->samples == 0) {
      ++out_.no_length;
      return;
    }
    k.length = static_cast<std::size_t>(
        std::upper_bound(kVoiceSteps.begin(), kVoiceSteps.end(), r->seconds()) - kVoiceSteps.begin());
    ++out_.lengths[k.length];
  }

  // One that isn't in a bank lies in a file of its own. Only a fault of a look-up ends the count.
  std::optional<Fault> recording(std::uint32_t number, SoundBank::Lies lies) {
    ++out_.lies[static_cast<std::size_t>(lies)];
    Known& k = known_[number];
    if (k.there) return std::nullopt;
    for (std::uint8_t place = 0; place < 2 * kVoiceFolders; ++place) {
      std::string path = recording_path(number, place);
      const auto there = game_.find(path);
      if (!there && there.error().kind == FaultKind::NotFound) continue;
      if (!there) return there.error();
      k.file = std::move(path), k.bytes = there->stored(), k.there = true;
      ++out_.places[place], ++out_.file_archives[there->archive()];
      const auto start = game_.archive(there->archive())->read_start(*there, kStart);
      if (start) {
        head(k, *start);
      } else if (out_.headless++ == 0) {
        out_.head_why = start.error();
      }
      return std::nullopt;
    }
    ++out_.missing;
    return std::nullopt;
  }

  void check() {
    std::vector<const Known*> all;
    for (const auto& [number, k] : known_) {
      if (k.head) all.push_back(&k);
    }
    for (const std::uint32_t i : spread(static_cast<std::uint32_t>(all.size()), ask_.checked)) {
      const Known& k = *all[i];
      ++out_.checked;
      const auto packets = [&]() -> proto::Expected<std::uint32_t, Fault> {
        if (k.bytes > kLargestRecording) {
          return proto::Unexpected{Fault{FaultKind::TooLarge, 0, k.bytes, kLargestRecording}};
        }
        const auto entry = game_.find(k.file);
        if (!entry) return proto::Unexpected{entry.error()};
        const auto bytes = game_.archive(entry->archive())->read_piece(*entry, k.at, k.bytes);
        if (!bytes) return proto::Unexpected{bytes.error()};
        const auto r = read_recording(*bytes, k.bytes);
        if (!r) return proto::Unexpected{r.error()};
        return check_recording(*bytes, *r);
      }();
      if (packets) {
        ++out_.whole, out_.empty += *packets == 0;
      } else if (!out_.broken_why) {
        out_.broken_why = packets.error();
      }
    }
  }

  // The recordings that a row's voice leads to; none when there is no such event.
  const std::set<std::uint32_t>* played(std::int32_t voice) const {
    const auto e = events_.find(sound_name_hash(voice_event_name(static_cast<std::uint32_t>(voice))));
    return e == events_.end() ? nullptr : &e->second;
  }

  void ways() {
    for (const VoicedRow& row : ask_.rows) {
      out_.same += row.voices[0] > 0 && row.voices[0] == row.voices[1];
      for (std::size_t which = 0; which < row.voices.size(); ++which) {
        if (row.voices[which] <= 0) continue;
        VoiceCount::Way& way = out_.ways[which];
        ++way.voiced;
        const auto* const plays = played(row.voices[which]);
        if (plays == nullptr) continue;
        ++way.event, way.sound += !plays->empty();
        const auto any = [&](bool Known::*what) {
          return std::any_of(plays->begin(), plays->end(), [&](std::uint32_t r) { return known_.at(r).*what; });
        };
        way.recording += any(&Known::there), way.head += any(&Known::head);
      }
    }
  }

  void people() {
    constexpr std::size_t kGood = 2;  // 5 to 15 s
    for (const std::vector<std::int32_t>& rows : ask_.people) {
      std::set<std::uint32_t> good;
      for (const std::int32_t row : rows) {
        const auto at = std::lower_bound(ask_.rows.begin(), ask_.rows.end(), row,
                                         [](const VoicedRow& r, std::int32_t n) { return r.row < n; });
        if (at == ask_.rows.end() || at->row != row) continue;
        // Both are the same person's, one for each kind of player.
        for (const std::int32_t voice : at->voices) {
          const auto* const plays = voice > 0 ? played(voice) : nullptr;
          if (plays == nullptr) continue;
          for (const std::uint32_t r : *plays) {
            if (known_.at(r).length == kGood) good.insert(r);
          }
        }
      }
      using Has = VoiceCount::Has;
      out_.people.push_back(rows.empty()                        ? Has::NoRow
                            : good.empty()                      ? Has::None
                            : good.size() < kEnoughRecordings ? Has::Some
                                                                : Has::Enough);
    }
  }

  const Install& game_;
  const VoiceCountAsk& ask_;
  VoiceCount out_;
  std::map<std::uint32_t, VoiceCount::Bank> versions_;
  std::map<std::uint32_t, SoundBank::Lies> named_;                 // recordings, by their number
  std::map<std::uint32_t, Known> known_;                           // likewise
  std::map<std::uint32_t, std::set<std::uint32_t>> events_;        // the recordings that each plays
  std::map<std::tuple<std::uint16_t, std::uint16_t, std::uint32_t>, std::uint32_t> forms_;
};

}  // namespace

proto::Expected<VoiceCount, Fault> count_voices(const Install& game, const VoiceCountAsk& ask) {
  return Counter(game, ask).all();
}

}  // namespace en::dk
