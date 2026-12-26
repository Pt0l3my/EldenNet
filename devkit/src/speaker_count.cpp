#include "en/dk/speaker_count.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

#include "en/dk/bnd4.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/talk_rows.hpp"
#include "en/dk/talk_scripts.hpp"
#include "en/dk/text.hpp"

namespace en::dk {
namespace {

static_assert(kVoicesOfOne == kTalksOfOne);
constexpr std::string_view kLanguage = "engus";
constexpr std::uint32_t kCloser = kVoicesOfOne / 10;  // a digit more of the beginning

class Clock {
 public:
  std::uint32_t lap() {
    const auto now = std::chrono::steady_clock::now();
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_);
    last_ = now;
    return static_cast<std::uint32_t>(took.count());
  }

 private:
  std::chrono::steady_clock::time_point last_ = std::chrono::steady_clock::now();
};

struct Texts {  // the tables point into the bytes
  std::vector<std::byte> bytes;
  std::array<std::optional<TextTable>, kSpokenTables.size()> tables;
};
// The newest layer's, which has the older ones' tables too (0013 §12.3).
proto::Expected<Texts, Fault> spoken_texts(const GameFiles& files) {
  Texts out;
  bool any = false;
  for (const TextLayer layer : {TextLayer::Second, TextLayer::First, TextLayer::Base}) {
    auto bytes = files.read(text_path(kLanguage, TextBinder::Menus, layer));
    if (!bytes && bytes.error().kind == FaultKind::NotFound) continue;
    if (!bytes) return proto::Unexpected{bytes.error()};
    out.bytes = std::move(*bytes);
    const auto binder = open_binder(out.bytes);
    if (!binder) return proto::Unexpected{binder.error()};
    for (const Binder::File& f : binder->files()) {
      const auto at = std::find(kSpokenTables.begin(), kSpokenTables.end(), f.id);
      if (at == kSpokenTables.end()) continue;
      auto table = TextTable::open(f.bytes);
      if (!table) return proto::Unexpected{table.error()};
      out.tables[static_cast<std::size_t>(at - kSpokenTables.begin())] = std::move(*table), any = true;
    }
    break;
  }
  if (!any) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
  return out;
}

std::set<std::int32_t> voices_of(std::span<const VoicePeople::Saying> sayings) {
  std::set<std::int32_t> out;
  for (const VoicePeople::Saying& s : sayings) out.insert(s.voice);
  return out;
}

}  // namespace

proto::Expected<SpeakerCount, Fault> count_speakers(const Install& game, const GameFiles& files,
                                                    const SpeakerCountAsk& ask) {
  SpeakerCount out;
  Clock clock;
  const auto banks = VoiceBanks::open(game);
  if (!banks) return proto::Unexpected{banks.error()};
  out.took[0] = clock.lap();
  const auto texts = spoken_texts(files);
  if (!texts) return proto::Unexpected{texts.error()};
  std::vector<std::int32_t> numbers;
  for (const auto& table : texts->tables) {
    if (table) table->each([&](std::int32_t n) { numbers.push_back(n); });
  }
  out.took[1] = clock.lap();
  auto people = VoicePeople::open(game, *banks, std::move(numbers));
  if (!people) return proto::Unexpected{people.error()};
  out.took[2] = clock.lap();
  const TalkingBodies bodies = talking_bodies(files);
  people->stand(bodies.bodies);
  out.took[3] = clock.lap();

  std::vector<VoiceNameAsk::Texts> texted;
  for (std::size_t i = 0; i < texts->tables.size(); ++i) {
    const auto& table = texts->tables[i];
    if (!table) continue;
    VoiceNameAsk::Texts& t = texted.emplace_back();
    t.table = kSpokenTables[i];
    table->each([&](std::int32_t n) {
      if (table->has(n) == TextTable::Has::Text) t.numbers.push_back(n);
    });
  }
  out.names = count_voice_names(*banks, {.texts = texted, .rows = ask.rows});
  out.took[4] = clock.lap();

  const std::set<std::int32_t> found = voices_of(people->sayings());
  for (std::size_t i = 0; i < out.tables.size(); ++i) {
    SpeakerCount::Table& t = out.tables[i];
    const auto& table = texts->tables[i];
    if (!table) continue;
    t.there = true, t.numbers = table->numbers(), t.texts = table->numbers() - table->without_text();
    table->each([&](std::int32_t n) {
      t.voiced += banks->played(n).has_value();
      if (!found.contains(n)) return;
      ++t.said, t.mute += table->has(n) != TextTable::Has::Text;
    });
  }

  // Those of the sheet that the texts didn't find are asked for their recordings the same way.
  std::set<std::int32_t> sheet;
  for (const VoicedRow& row : ask.rows) {
    for (const std::int32_t voice : row.voices) {
      if (voice > 0) sheet.insert(voice);
    }
  }
  const auto by_sheet = VoicePeople::open(game, *banks, {sheet.begin(), sheet.end()});
  if (!by_sheet) return proto::Unexpected{by_sheet.error()};
  const std::set<std::int32_t> said = voices_of(by_sheet->sayings());
  out.sheet.voices = static_cast<std::uint32_t>(sheet.size());
  out.sheet.said = static_cast<std::uint32_t>(said.size());
  for (const std::int32_t voice : sheet) {
    out.sheet.event += banks->played(voice).has_value();
    out.sheet.found += said.contains(voice) && found.contains(voice);
  }

  SpeakerCount::Speakers& s = out.speakers;
  s.speakers = static_cast<std::uint32_t>(people->people().size());
  s.sayings = static_cast<std::uint32_t>(people->sayings().size());
  s.passed_over = people->passed_over();
  for (const std::int32_t voice : found) s.beyond += !sheet.contains(voice);
  for (const VoicePeople::Person& p : people->people()) s.fitting += p.fitting, s.standing += !p.talks.empty();
  s.bodies = static_cast<std::uint32_t>(bodies.bodies.size()), s.maps = bodies.maps, s.unread = bodies.unread;
  for (const TalkingBody& b : bodies.bodies) s.theirs += people->find(b.talk / kVoicesOfOne) != nullptr;

  for (const SpeakerCountAsk::Person& p : ask.people) {
    SpeakerCount::Person& to = out.people.emplace_back();
    std::set<std::uint32_t> keys, closer, beginnings;
    for (const std::uint32_t talk : p.talks) keys.insert(talk / kVoicesOfOne), closer.insert(talk / kCloser);
    std::set<std::int32_t> theirs;
    for (const std::int32_t row : p.rows) {
      const auto at = std::lower_bound(ask.rows.begin(), ask.rows.end(), row,
                                       [](const VoicedRow& r, std::int32_t n) { return r.row < n; });
      if (at == ask.rows.end() || at->row != row) continue;
      for (const std::int32_t voice : at->voices) {
        if (said.contains(voice)) theirs.insert(voice);
      }
    }
    for (const std::int32_t voice : theirs) {
      const auto n = static_cast<std::uint32_t>(voice);
      beginnings.insert(n / kVoicesOfOne);
      to.alike += keys.contains(n / kVoicesOfOne), to.closer += closer.contains(n / kCloser);
    }
    to.voices = static_cast<std::uint32_t>(theirs.size()), to.beginnings = static_cast<std::uint32_t>(beginnings.size());
    for (const std::uint32_t key : keys) {
      const VoicePeople::Person* const speaker = people->find(key);
      if (speaker != nullptr) ++to.speakers, to.fitting += speaker->fitting;
    }
  }
  return out;
}

}  // namespace en::dk
