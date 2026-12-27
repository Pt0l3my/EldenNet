#include "en/dk/voice_banks.hpp"

#include <algorithm>
#include <limits>
#include <set>
#include <string>
#include <utility>

#include "en/dk/voice_names.hpp"

namespace en::dk {
namespace {

constexpr std::size_t kStart = 1024;  // of a recording, for its head
constexpr std::uint64_t kLargestBank = 256ull << 20;
constexpr std::size_t kMostEvents = 1'000'000;  // of all banks; the game's have some twenty thousand
constexpr std::int32_t kNineDigits = 999'999'999;
constexpr std::uint64_t kMostNumber = std::numeric_limits<std::int32_t>::max();

}  // namespace

proto::Expected<VoiceBanks, Fault> VoiceBanks::open(const Install& game) {
  VoiceBanks out;
  std::map<std::uint32_t, Recording> named;  // by their number; events_ has these numbers until all are known
  std::size_t events = 0;
  const auto read = [&](Bank& b, const Entry& entry, std::uint32_t which) -> std::optional<Fault> {
    if (entry.stored() > kLargestBank) return Fault{FaultKind::TooLarge, 0, entry.stored(), kLargestBank};
    const auto file = game.read(entry);
    if (!file) return file.error();
    const auto bank = open_sound_bank(file->bytes);
    if (!bank) return bank.error();
    b.version = bank->version(), b.entries = bank->entries(), b.odd = bank->odd(), b.elsewhere = bank->elsewhere();
    b.events = static_cast<std::uint32_t>(bank->events().size());
    b.sounds = static_cast<std::uint32_t>(bank->sounds().size()), b.cut_short = bank->cut_short();
    std::map<std::uint32_t, const SoundBank::Recording*> inside;
    for (const auto& r : bank->recordings()) inside.emplace(r.number, &r);
    const auto first_made = static_cast<std::uint32_t>(out.made_.size());
    std::vector<std::uint32_t> made_before;  // for each sound, how many made ones stand before it
    for (const auto& s : bank->sounds()) {
      made_before.push_back(static_cast<std::uint32_t>(out.made_.size()) - first_made);
      if (!s.recorded()) {
        ++b.made, out.made_.push_back({s.maker(), s.settings});
        continue;
      }
      Recording& r = named.try_emplace(s.recording, Recording{.number = s.recording, .lies = s.lies}).first->second;
      r.lies = std::min(r.lies, s.lies);
      if (s.lies != SoundBank::Lies::InBank || r.bank) continue;
      if (const auto at = inside.find(s.recording); at != inside.end()) {
        r.bank = which, r.at = at->second->at, r.bytes = at->second->bytes;
      }
    }
    for (const auto& e : bank->events()) {
      Plays& plays = out.events_->try_emplace(e.number, Plays{.recordings = {}, .made = {}, .bank = which}).first->second;
      if (!plays.in(which)) plays.others.push_back(which);
      plays.more = plays.more || e.more;
      for (const std::uint32_t s : e.sounds) {
        if (bank->sounds()[s].recorded()) {
          plays.recordings.push_back(bank->sounds()[s].recording);
        } else {
          plays.made.push_back(first_made + made_before[s]);
        }
      }
    }
    return std::nullopt;
  };

  for (std::uint16_t n = 0; n < kVoiceBanks; ++n) {
    for (std::uint8_t folder = 0; folder < kVoiceFolders; ++folder) {
      const auto there = game.find(voice_bank_path(n, folder));
      if (!there && there.error().kind == FaultKind::NotFound) continue;
      if (!there) return proto::Unexpected{there.error()};
      Bank b{.number = n, .folder = folder, .archive = there->archive()};
      b.why = read(b, *there, static_cast<std::uint32_t>(out.banks_.size()));
      events += b.events;
      if (events > kMostEvents) return proto::Unexpected{Fault{FaultKind::TooLarge, 0, events, kMostEvents}};
      out.banks_.push_back(b);
    }
  }
  if (out.banks_.empty()) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};

  std::map<std::uint32_t, std::uint32_t> places;
  out.recordings_.reserve(named.size());
  for (const auto& [number, r] : named) {
    places.emplace(number, static_cast<std::uint32_t>(out.recordings_.size()));
    out.recordings_.push_back(r);
  }
  for (auto& [event, own] : *out.events_) {
    auto& plays = own.recordings;
    for (std::uint32_t& r : plays) r = places.at(r);
    std::sort(plays.begin(), plays.end());
    plays.erase(std::unique(plays.begin(), plays.end()), plays.end());
  }
  return out;
}

std::uint32_t VoiceBanks::learn(std::span<const std::int32_t> numbers) {
  beginning_.reset();
  std::set<std::uint32_t> taken;  // the events whose names are known
  std::set<std::int32_t> longer;
  for (const std::int32_t n : numbers) {
    if (n <= 0) continue;
    const std::uint32_t name = sound_name_hash(voice_event_name(static_cast<std::uint32_t>(n)));
    if (events_->contains(name)) {
      taken.insert(name);
    } else if (n > kNineDigits) {
      longer.insert(n);
    }
  }
  std::vector<std::uint32_t> free;
  for (const Event& e : events()) {
    if (!taken.contains(e.name)) free.push_back(e.name);
  }
  std::vector<std::string> rests;
  for (const std::int32_t n : longer) rests.push_back(std::to_string(n));
  const NameAgreed agreed = name_beginning(free, rests);
  // Where every line has a neighbour with a sound, a wrong beginning can lead each to its neighbour's, and gets as many.
  if (!agreed.sure() || agreed.second > agreed.most / 4 * 3) return 0;
  std::uint32_t led = 0;
  for (const std::string& r : rests) led += std::binary_search(free.begin(), free.end(), sound_name_more(agreed.hash, r));
  if (led * std::uint64_t{2} < rests.size()) return 0;
  beginning_ = agreed.hash;
  return led;
}

const VoiceBanks::Plays* VoiceBanks::named_after(std::uint32_t voice) const {
  auto e = events_->find(sound_name_hash(voice_event_name(voice)));
  if (e == events_->end() && beginning_ && voice > std::uint32_t{kNineDigits}) {
    e = events_->find(sound_name_more(*beginning_, std::to_string(voice)));
  }
  return e == events_->end() ? nullptr : &e->second;
}

const VoiceBanks::Plays* VoiceBanks::plays(std::int32_t voice) const {
  return voice <= 0 ? nullptr : named_after(static_cast<std::uint32_t>(voice));
}

std::optional<std::span<const std::uint32_t>> VoiceBanks::played(std::int32_t voice) const {
  const Plays* const own = plays(voice);
  if (own == nullptr) return std::nullopt;
  return std::span<const std::uint32_t>(own->recordings);
}

std::optional<std::int32_t> VoiceBanks::number_of(std::uint32_t event, std::span<const std::int32_t> known) const {
  const auto it = events_->find(event);
  if (it == events_->end()) return std::nullopt;
  std::vector<std::uint64_t> numbers = numbers_of_name(event, sound_name_hash(kVoiceEvent), 9);
  if (beginning_) {
    const auto longer = numbers_of_name(event, *beginning_, 10);
    numbers.insert(numbers.end(), longer.begin(), longer.end());
  }
  std::optional<std::int32_t> lowest;
  for (const std::uint64_t n : numbers) {
    if (n == 0 || n > kMostNumber || named_after(static_cast<std::uint32_t>(n)) != &it->second) continue;
    const auto voice = static_cast<std::int32_t>(n);
    if (std::find(known.begin(), known.end(), voice) != known.end()) return voice;
    if (!lowest) lowest = voice;
  }
  return lowest;
}

std::vector<VoiceBanks::Event> VoiceBanks::events() const {
  std::vector<Event> out;
  for (const auto& [name, plays] : *events_) {
    if (!plays.recordings.empty()) out.push_back({name, plays.bank});
  }
  return out;
}

proto::Expected<VoiceBanks::Place, Fault> VoiceBanks::place(const Install& game, const Recording& r) const {
  if (r.bank) {
    const Bank& b = banks_.at(*r.bank);
    auto there = game.find(voice_bank_path(b.number, b.folder));
    if (!there) return proto::Unexpected{there.error()};
    return Place{std::move(*there), r.at, r.bytes};
  }
  for (std::uint8_t own = 0; own < 2 * kVoiceFolders; ++own) {
    auto there = game.find(recording_path(r.number, own));
    if (!there && there.error().kind == FaultKind::NotFound) continue;
    if (!there) return proto::Unexpected{there.error()};
    const std::uint64_t bytes = there->stored();
    return Place{std::move(*there), 0, bytes, own};
  }
  return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
}

std::optional<dk::Recording> VoiceBanks::head(const Install& game, const Place& place) {
  const auto start = game.read_piece(place.entry, place.at, std::min<std::uint64_t>(place.bytes, kStart));
  if (!start) return std::nullopt;
  const auto head = read_recording(*start, place.bytes);
  return head ? std::optional(*head) : std::nullopt;
}

}  // namespace en::dk
