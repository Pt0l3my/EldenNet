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
  std::optional<std::array<std::size_t, 2>> packed;  // of Vorbis with a length: the steps of kThinSteps and kPacketSteps
};

std::size_t length_step(double seconds) {
  return static_cast<std::size_t>(std::upper_bound(kVoiceSteps.begin(), kVoiceSteps.end(), seconds) -
                                  kVoiceSteps.begin());
}

class Counter {
 public:
  Counter(const Install& game, const VoiceCountAsk& ask, VoiceBanks& banks)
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
    silent();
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
    k.length = length_step(head->seconds());
    if (const auto& v = head->vorbis; v && head->data_bytes >= v->first_at) {
      const double thin = static_cast<double>(head->data_bytes - v->first_at) / head->seconds();
      const auto step = [](const auto& steps, auto n) {  // the first that is no less
        return static_cast<std::size_t>(std::lower_bound(steps.begin(), steps.end(), n) - steps.begin());
      };
      k.packed = {step(kThinSteps, thin), step(kPacketSteps, v->largest)};
    }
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

  // What nobody hears, and what is so thin that it might be. Every sound belongs to a kind, and a silent one also to each of
  // out_.silent that it is long enough for.
  void silent() {
    std::vector<std::int32_t> voices;
    for (const VoicedRow& row : ask_.rows) voices.insert(voices.end(), row.voices.begin(), row.voices.end());
    out_.learnt = banks_.learn(voices);

    std::vector<Kind> kinds(kVoiceLengths);
    const auto is_of = [&kinds](std::vector<std::uint32_t>& own, std::uint32_t kind) {
      own.push_back(kind), ++kinds[kind].sounds;
    };
    const auto is_silent = [&](std::vector<std::uint32_t>& own, std::size_t length) {
      for (std::uint32_t i = 0; i <= length; ++i) is_of(own, i);
    };
    const auto number_of = [&kinds](auto& numbers, const auto& key) {
      const auto [at, first] = numbers.try_emplace(key, static_cast<std::uint32_t>(kinds.size()));
      if (first) kinds.emplace_back();
      return at->second;
    };
    std::map<std::tuple<std::uint32_t, std::uint32_t, bool, std::size_t>, std::uint32_t> made_kinds;
    std::map<std::array<std::size_t, 3>, std::uint32_t> packed_kinds;
    std::vector<std::vector<std::uint32_t>> of_made(banks_.made().size()), of_recording(known_.size());
    for (std::size_t i = 0; i < of_made.size(); ++i) {
      const VoiceBanks::Made& m = banks_.made()[i];
      const std::size_t length = m.settings.seconds ? length_step(*m.settings.seconds) : kVoiceLengths;
      is_of(of_made[i], number_of(made_kinds, std::tuple(m.maker, m.settings.bytes, m.settings.apart, length)));
      if (m.settings.seconds) is_silent(of_made[i], length);
    }
    for (std::size_t i = 0; i < known_.size(); ++i) {
      const Known& k = known_[i];
      if (!k.packed) continue;
      is_of(of_recording[i], number_of(packed_kinds, std::array{(*k.packed)[0], (*k.packed)[1], k.length}));
      if ((*k.packed)[1] == 0) is_silent(of_recording[i], k.length);
    }

    const auto those = [&](const VoiceBanks::Plays& plays, std::set<std::uint32_t>& into) {
      for (const std::uint32_t r : plays.recordings) into.insert(of_recording[r].begin(), of_recording[r].end());
      for (const std::uint32_t m : plays.made) into.insert(of_made[m].begin(), of_made[m].end());
    };
    for (const auto& [name, plays] : banks_.every()) {
      std::set<std::uint32_t> found;
      those(plays, found);
      for (const std::uint32_t k : found) kinds[k].banks.insert(plays.bank);
    }
    std::map<std::int32_t, std::set<std::uint32_t>> homes;  // by the row: the banks of its voices
    for (const VoicedRow& row : ask_.rows) {
      std::set<std::uint32_t> found;
      for (const std::int32_t voice : row.voices) {
        const VoiceBanks::Plays* const plays = banks_.plays(voice);
        if (plays == nullptr) continue;
        those(*plays, found);
        homes[row.row].insert(plays->bank);
      }
      for (const std::uint32_t k : found) ++kinds[k].rows;
    }
    const auto reached = [&kinds](std::uint32_t kind) {
      const Kind& k = kinds[kind];
      return VoiceCount::Reached{k.sounds, static_cast<std::uint32_t>(k.banks.size()), k.rows};
    };
    for (const auto& [key, kind] : made_kinds) {
      const auto& [maker, settings, apart, length] = key;
      out_.made_so.push_back({reached(kind), maker, settings, apart, length});
    }
    for (const auto& [key, kind] : packed_kinds) out_.packed.push_back({reached(kind), key[0], key[1], key[2]});
    for (std::uint32_t i = 0; i < kVoiceLengths; ++i) {
      out_.silent[i] = {reached(i), 0, 0};
      for (const std::uint32_t b : kinds[i].banks) out_.silent[i].common += banks_.banks()[b].number == kMainVoiceBank;
      for (const std::vector<std::int32_t>& rows : ask_.people) {
        out_.silent[i].people += std::any_of(rows.begin(), rows.end(), [&](std::int32_t row) {
          const auto own = homes.find(row);
          return own != homes.end() && std::any_of(own->second.begin(), own->second.end(),
                                                   [&](std::uint32_t b) { return kinds[i].banks.contains(b); });
        });
      }
    }
  }

  struct Kind {  // of sounds
    std::uint32_t sounds = 0, rows = 0;
    std::set<std::uint32_t> banks;
  };

  const Install& game_;
  const VoiceCountAsk& ask_;
  VoiceBanks& banks_;
  std::vector<Known> known_;  // as banks_.recordings()
  VoiceCount out_;
  std::map<std::tuple<std::uint16_t, std::uint16_t, std::uint32_t>, std::uint32_t> forms_;
};

}  // namespace

proto::Expected<VoiceCount, Fault> count_voices(const Install& game, const VoiceCountAsk& ask) {
  auto banks = VoiceBanks::open(game);
  if (!banks) return proto::Unexpected{banks.error()};
  return Counter(game, ask, *banks).all();
}

}  // namespace en::dk
