#include "en/dk/voice_count.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include "en/dk/recording.hpp"
#include "spread.hpp"

namespace en::dk {
namespace {

constexpr std::uint64_t kLargestRecording = 8ull << 20;
constexpr std::size_t kStart = 1024;  // of a recording, for its head

struct Known {  // of a recording
  std::optional<VoiceBanks::Place> place;
  bool head = false;
  std::size_t length = kVoiceLengths;  // which step; past the last for none
};

class Counter {
 public:
  Counter(const Install& game, const VoiceCountAsk& ask, const VoiceBanks& banks)
      : game_(game), ask_(ask), banks_(banks), known_(banks.recordings().size()) {
    out_.bank_archives.resize(game.archives()), out_.file_archives.resize(game.archives());
  }

  proto::Expected<VoiceCount, Fault> all() {
    std::map<std::uint32_t, VoiceCount::Bank> versions;
    for (const VoiceBanks::Bank& b : banks_.banks()) {
      ++out_.banks, ++out_.bank_folders[b.folder], ++out_.bank_archives[b.archive];
      if (b.why) {
        if (out_.unread++ == 0) out_.why = b.why;
        continue;
      }
      VoiceCount::Bank& v = versions[b.version];
      v.version = b.version, ++v.banks, v.entries += b.entries, v.odd += b.odd, v.events += b.events;
      v.elsewhere += b.elsewhere, v.sounds += b.sounds, out_.cut_short += b.cut_short, out_.made += b.made;
    }
    for (const auto& [version, b] : versions) out_.versions.push_back(b);
    out_.recordings = static_cast<std::uint32_t>(known_.size());
    for (std::size_t i = 0; i < known_.size(); ++i) {
      if (const auto fault = recording(banks_.recordings()[i], known_[i])) return proto::Unexpected{*fault};
    }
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
  // Only a fault of a look-up ends the count.
  std::optional<Fault> recording(const VoiceBanks::Recording& r, Known& k) {
    ++out_.lies[static_cast<std::size_t>(r.lies)];
    auto place = banks_.place(game_, r);
    if (!place && place.error().kind == FaultKind::NotFound) {
      ++out_.missing;
      return std::nullopt;
    }
    if (!place) return place.error();
    if (place->own) ++out_.places[*place->own], ++out_.file_archives[place->entry.archive()];
    k.place = std::move(*place);
    const auto start = game_.read_piece(k.place->entry, k.place->at, std::min<std::uint64_t>(k.place->bytes, kStart));
    const auto head = start ? read_recording(*start, k.place->bytes) : proto::Unexpected{start.error()};
    if (!head) {
      if (out_.headless++ == 0) out_.head_why = head.error();
      return std::nullopt;
    }
    k.head = true;
    ++forms_[{head->packing, head->channels, head->rate}];
    out_.unlike += head->packing == kVorbisPacking && !head->vorbis;
    if (head->samples == 0) {
      ++out_.no_length;
      return std::nullopt;
    }
    k.length = static_cast<std::size_t>(
        std::upper_bound(kVoiceSteps.begin(), kVoiceSteps.end(), head->seconds()) - kVoiceSteps.begin());
    ++out_.lengths[k.length];
    return std::nullopt;
  }

  void check() {
    std::vector<const Known*> all;
    for (const Known& k : known_) {
      if (k.head) all.push_back(&k);
    }
    for (const std::uint32_t i : spread(static_cast<std::uint32_t>(all.size()), ask_.checked)) {
      const VoiceBanks::Place& place = *all[i]->place;
      ++out_.checked;
      const auto packets = [&]() -> proto::Expected<std::uint32_t, Fault> {
        if (place.bytes > kLargestRecording) {
          return proto::Unexpected{Fault{FaultKind::TooLarge, 0, place.bytes, kLargestRecording}};
        }
        const auto bytes = game_.read_piece(place.entry, place.at, place.bytes);
        if (!bytes) return proto::Unexpected{bytes.error()};
        const auto r = read_recording(*bytes, place.bytes);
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

  void ways() {
    for (const VoicedRow& row : ask_.rows) {
      out_.same += row.voices[0] > 0 && row.voices[0] == row.voices[1];
      for (std::size_t which = 0; which < row.voices.size(); ++which) {
        if (row.voices[which] <= 0) continue;
        VoiceCount::Way& way = out_.ways[which];
        ++way.voiced;
        const auto plays = banks_.played(row.voices[which]);
        if (!plays) continue;
        ++way.event, way.sound += !plays->empty();
        way.recording += std::any_of(plays->begin(), plays->end(), [&](auto r) { return known_[r].place.has_value(); });
        way.head += std::any_of(plays->begin(), plays->end(), [&](auto r) { return known_[r].head; });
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
          const auto plays = banks_.played(voice);
          if (!plays) continue;
          for (const std::uint32_t r : *plays) {
            if (known_[r].length == kGood) good.insert(r);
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
  const VoiceBanks& banks_;
  std::vector<Known> known_;  // as banks_.recordings()
  VoiceCount out_;
  std::map<std::tuple<std::uint16_t, std::uint16_t, std::uint32_t>, std::uint32_t> forms_;
};

}  // namespace

proto::Expected<VoiceCount, Fault> count_voices(const Install& game, const VoiceCountAsk& ask) {
  const auto banks = VoiceBanks::open(game);
  if (!banks) return proto::Unexpected{banks.error()};
  return Counter(game, ask, *banks).all();
}

}  // namespace en::dk
