#include "en/voice/samples.hpp"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <numbers>

namespace en::voice {

namespace {

using json = nlohmann::json;

constexpr std::string_view kOther = "speaker-";
constexpr std::size_t kNameMost = 128;
constexpr std::uint32_t kPicks = 2;  // pick_line()'s rule: 1 looked at the length alone

std::uint32_t far_from_best(std::uint32_t millis) noexcept {
  return millis > kPickNearMs ? millis - kPickNearMs : kPickNearMs - millis;
}

bool makes_a_sample(std::uint32_t millis) noexcept {
  return millis >= static_cast<std::uint32_t>(kSampleMinS * 1000) &&
         millis <= static_cast<std::uint32_t>(kSampleMaxS * 1000);
}

std::optional<std::uint32_t> number(const json& v) {
  if (!v.is_number_unsigned() || v.get<std::uint64_t>() > UINT32_MAX) return std::nullopt;
  return v.get<std::uint32_t>();
}

std::optional<std::uint32_t> number(const json& o, const char* key) {
  const auto it = o.find(key);
  return it == o.end() ? std::nullopt : number(*it);
}

std::string text(const json& o, const char* key) {
  const auto it = o.find(key);
  return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// At most kNameMost bytes of it, and no letter cut in two.
std::string name_of(std::string_view name) {
  if (name.size() <= kNameMost) return std::string(name);
  std::size_t n = kNameMost;
  while (n > 0 && (static_cast<unsigned char>(name[n]) & 0xC0u) == 0x80u) --n;
  return std::string(name.substr(0, n));
}

}  // namespace

Sound half_rate(const Sound& sound) {
  // A windowed sinc that lets half the band through, 63 places long: every second sample of what it gives is kept.
  constexpr int kReach = 31;
  std::vector<double> taps;
  double sum = 0;
  for (int i = -kReach; i <= kReach; ++i) {
    const double x = std::numbers::pi * i * 0.46;  // a little below half, so that the slope ends there
    const double window = 0.5 + 0.5 * std::cos(std::numbers::pi * i / (kReach + 1));
    taps.push_back((i == 0 ? 1.0 : std::sin(x) / x) * window);
    sum += taps.back();
  }
  Sound out;
  out.rate = sound.rate / 2;
  out.samples.reserve(sound.samples.size() / 2 + 1);
  const auto n = static_cast<std::ptrdiff_t>(sound.samples.size());
  for (std::ptrdiff_t at = 0; at < n; at += 2) {
    double v = 0;
    for (std::ptrdiff_t i = -kReach; i <= kReach; ++i) {
      if (at + i < 0 || at + i >= n) continue;
      v += taps[static_cast<std::size_t>(i + kReach)] * sound.samples[static_cast<std::size_t>(at + i)];
    }
    out.samples.push_back(static_cast<std::int16_t>(std::clamp(std::lround(v / sum), -32768L, 32767L)));
  }
  return out;
}

std::shared_ptr<const Sample> sample_of(Sound sound, std::string_view words) {
  if (sound.rate < kRateMin || sound.rate > kRateMax || sound.seconds() > kSampleMaxS) return nullptr;
  if (sound.rate >= 44'100) sound = half_rate(sound);
  trim_silence(sound);
  const double gain = gain_to(sound);
  for (std::int16_t& s : sound.samples)
    s = static_cast<std::int16_t>(std::clamp(std::lround(s * gain), -32768L, 32767L));
  return make_sample(write_wav(sound), words, true);
}

std::uint32_t pace_of(std::string_view words, std::uint32_t millis) noexcept {
  if (millis == 0) return 0;
  const auto begins = [](char c) { return (static_cast<unsigned char>(c) & 0xC0u) != 0x80u; };  // a letter in UTF-8
  const auto letters = static_cast<std::uint64_t>(std::count_if(words.begin(), words.end(), begins));
  return static_cast<std::uint32_t>(letters * 1000 / millis);
}

std::uint32_t slow_as_ms(std::uint32_t pace) noexcept {
  return pace >= 14 ? 0 : pace >= 12 ? 1'500 : pace >= 10 ? 3'000 : 6'000;
}

const GameLine* pick_line(std::span<const GameLine> lines, std::span<const GameRecording> without) {
  const GameLine* best = nullptr;
  const auto before = [](const GameLine& a, const GameLine& b) {
    if (a.theirs != b.theirs) return a.theirs;
    if (a.sure != b.sure) return a.sure;
    const auto far = [](const GameLine& l) { return far_from_best(l.millis) + slow_as_ms(pace_of(l.words, l.millis)); };
    if (far(a) != far(b)) return far(a) < far(b);
    return a.recording < b.recording;
  };
  for (const GameLine& l : lines) {
    if (!may_be_picked(l.millis) || std::find(without.begin(), without.end(), l.recording) != without.end()) continue;
    if (best == nullptr || before(l, *best)) best = &l;
  }
  return best;
}

SampleBook::Entry* SampleBook::find(std::string_view id) noexcept {
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.id == id; });
  return it == entries_.end() ? nullptr : &*it;
}

const SampleBook::Entry* SampleBook::entry(std::string_view id) const noexcept {
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.id == id; });
  return it == entries_.end() ? nullptr : &*it;
}

SampleBook::Held* SampleBook::held(std::string_view id) noexcept {
  const auto it = std::find_if(held_.begin(), held_.end(), [&](const Held& h) { return h.id == id; });
  return it == held_.end() ? nullptr : &*it;
}

const SampleBook::Held* SampleBook::held(std::string_view id) const noexcept {
  const auto it = std::find_if(held_.begin(), held_.end(), [&](const Held& h) { return h.id == id; });
  return it == held_.end() ? nullptr : &*it;
}

SampleBook::Held& SampleBook::hold(std::string_view id) {
  if (Held* h = held(id)) return *h;
  if (held_.size() >= kLinesMost) {
    const auto old = std::find_if(held_.begin(), held_.end(), [&](const Held& h) { return h.id != open_; });
    held_.erase(old == held_.end() ? held_.begin() : old);
  }
  held_.push_back({std::string(id), {}, {}, false});
  return held_.back();
}

const std::vector<GameLine>* SampleBook::lines(std::string_view id) const noexcept {
  const Held* h = held(id);
  return h != nullptr && h->whole ? &h->all : nullptr;
}

// A file that was there at the start, by what is kept of it: one that nothing says which recording it is of is none,
// and another is made. One that isn't the choice any more speaks until that one's sound has come.
void SampleBook::take_file(Entry& e, std::shared_ptr<const Sample> sample) {
  const auto k = kept_.find(e.id);
  if (k == kept_.end() || !k->second.made) return;
  e.sample = std::move(sample);
  e.made = k->second.made;
}

// The entries out of the people, the speakers and what is kept; samples there are stay with their person.
void SampleBook::rebuild() {
  std::vector<Entry> before = std::move(entries_);
  entries_.clear();
  std::vector<int> taken(speakers_.size(), 0);  // by how many of ours
  const auto by_row = [](const SamplePerson& p, const GameSpeaker& s) {
    return std::any_of(p.rows.begin(), p.rows.end(),
                       [&](std::uint32_t r) { return std::find(s.rows.begin(), s.rows.end(), r) != s.rows.end(); });
  };
  // Whoever has no body on any map is known by the number that their lines begin with (ER04 §1's talk code), which is the
  // speaker's key. The talks that say the lines tell nothing: their own numbers follow another count, by which one's
  // lines went to somebody else (WHY 2012). A row says it better, so this counts for a speaker that no row of ours names;
  // and where strangers' bodies stand beside that voice, only for somebody who would have none otherwise, and not for sure.
  const auto by_code = [](const SamplePerson& p, const GameSpeaker& s) {
    return p.talk_code != 0 && s.key == p.talk_code;
  };
  std::vector<bool> rowed(speakers_.size(), false);
  for (std::size_t i = 0; i < speakers_.size(); ++i) {
    rowed[i] = std::any_of(people_.begin(), people_.end(), [&](const auto& p) { return by_row(p, speakers_[i]); });
  }
  const auto voiced = [&](const SamplePerson& p) {
    return std::any_of(speakers_.begin(), speakers_.end(), [&](const auto& s) { return by_row(p, s); });
  };
  const auto speaks = [&](const SamplePerson& p, std::size_t i) {
    if (rowed[i]) return by_row(p, speakers_[i]);
    return by_code(p, speakers_[i]) && (speakers_[i].rows.empty() || !voiced(p));
  };
  for (const SamplePerson& p : people_) {
    for (std::size_t i = 0; i < speakers_.size(); ++i) taken[i] += speaks(p, i) ? 1 : 0;
  }
  const auto add = [&](Entry& e, const GameSpeaker& s) {
    e.keys.push_back(s.key);
    e.rows.insert(e.rows.end(), s.rows.begin(), s.rows.end());
    e.recordings += s.recordings;
    e.fitting += s.fitting;
  };
  const auto finish = [&](Entry& e) {
    if (const auto k = kept_.find(e.id); k != kept_.end()) {
      e.use = k->second.use;
      e.none = k->second.none;
      if (!e.ours) e.name = k->second.name;
    }
    const auto was = std::find_if(before.begin(), before.end(), [&](const Entry& b) { return b.id == e.id; });
    if (was != before.end() && was->sample) {
      e.sample = std::move(was->sample);
      e.made = was->made;
    } else if (const auto r = std::find_if(read_.begin(), read_.end(), [&](const auto& f) { return f.first == e.id; });
               r != read_.end()) {
      take_file(e, r->second);
    }
    entries_.push_back(std::move(e));
  };
  for (const SamplePerson& p : people_) {
    Entry e;
    e.id = p.id;
    e.name = p.name;
    e.ours = true;
    e.own = p.own;
    e.also = p.also;
    for (std::size_t i = 0; i < speakers_.size(); ++i) {
      if (!speaks(p, i)) continue;
      e.shared = e.shared || taken[i] > 1;
      e.unsure = e.unsure || e.shared || (!rowed[i] && !speakers_[i].rows.empty());
      add(e, speakers_[i]);
    }
    finish(e);
  }
  for (std::size_t i = 0; i < speakers_.size(); ++i) {
    if (taken[i] != 0) continue;
    Entry e;
    e.id = std::string(kOther) + std::to_string(speakers_[i].key);
    add(e, speakers_[i]);
    finish(e);
  }
  read_.clear();
  ++change_;
  ++samples_change_;
}

void SampleBook::people(std::vector<SamplePerson> people) {
  people_ = std::move(people);
  rebuild();
}

void SampleBook::allow(bool on) {
  if (on == on_) return;
  on_ = on;
  if (!on) {
    for (Entry& e : entries_) {
      if (!e.sample) continue;
      e.sample = nullptr;
      e.made.reset();
      kept_[e.id].made.reset();
      kept_changed_ = true;
      files_.push_back({e.id, {}, {}});
    }
  }
  ++change_;
  ++samples_change_;
}

bool SampleBook::is_kept(std::string_view file) {
  const json j = json::parse(file, nullptr, false);
  if (!j.is_object() || number(j, "schema") != 1u) return false;
  const auto people = j.find("people");
  return people != j.end() && people->is_object();
}

void SampleBook::read_kept(std::string_view file, std::string_view game) {
  game_ = std::string(game);
  const json j = json::parse(file, nullptr, false);
  if (!j.is_object() || number(j, "schema") != 1u) return;
  const bool same = text(j, "game") == game;
  const bool former = number(j, "picks") != kPicks;  // EldenNet chose by another rule: what it chose, not the player
  if (const auto people = j.find("people"); people != j.end() && people->is_object()) {
    for (const auto& [id, v] : people->items()) {
      if (!v.is_object()) continue;
      Kept k;
      const auto voice = number(v, "voice"), which = number(v, "which"), millis = number(v, "millis");
      if (voice && which && millis) {
        const auto by = v.find("player");
        k.use = Use{{*voice, *which}, *millis, by != v.end() && by->is_boolean() && by->get<bool>()};
        if (former && !k.use->player) k.use.reset();
      }
      const auto made = v.find("made");
      if (made != v.end() && made->is_object()) {
        const auto of = number(*made, "voice"), take = number(*made, "which");
        if (of && take) k.made = GameRecording{*of, *take};
      }
      if (const auto up = v.find("given_up"); up != v.end() && up->is_array()) {
        for (const json& r : *up) {
          const auto of = r.is_object() ? number(r, "voice") : std::nullopt;
          const auto take = r.is_object() ? number(r, "which") : std::nullopt;
          if (of && take && k.given_up.size() < kGivenUpMost) k.given_up.push_back({*of, *take});
        }
      }
      const auto none = v.find("none");
      k.none = same && none != v.end() && none->is_boolean() && none->get<bool>();
      k.name = name_of(text(v, "name"));
      kept_.insert_or_assign(id, std::move(k));
    }
  }
  const auto speakers = j.find("speakers");
  if (same && speakers != j.end() && speakers->is_array()) {
    std::vector<GameSpeaker> all;
    for (const json& v : *speakers) {
      const auto key = v.is_object() ? number(v, "key") : std::nullopt;
      const auto recordings = v.is_object() ? number(v, "recordings") : std::nullopt;
      if (!key || !recordings) continue;
      GameSpeaker s{*key, {}, *recordings, number(v, "fitting").value_or(0), {}};
      const auto numbers = [&](const char* what, std::vector<std::uint32_t>& into) {
        const auto list = v.find(what);
        if (list == v.end() || !list->is_array()) return;
        for (const json& r : *list) {
          if (const auto n = number(r)) into.push_back(*n);
        }
      };
      numbers("rows", s.rows);
      numbers("talks", s.talks);
      all.push_back(std::move(s));
    }
    if (!all.empty()) {
      speakers_ = std::move(all);
      who_ = Who::Here;
    }
  }
  rebuild();
}

std::optional<std::string> SampleBook::take_kept() {
  if (!std::exchange(kept_changed_, false)) return std::nullopt;
  json j{
      {"schema", 1}, {"picks", kPicks}, {"game", game_}, {"people", json::object()}, {"speakers", json::array()}};
  for (const auto& [id, k] : kept_) {
    json v = json::object();
    if (k.use) {
      v["voice"] = k.use->recording.voice;
      v["which"] = k.use->recording.which;
      v["millis"] = k.use->millis;
      v["player"] = k.use->player;
    }
    if (k.made) v["made"] = {{"voice", k.made->voice}, {"which", k.made->which}};
    for (const GameRecording& r : k.given_up) v["given_up"].push_back({{"voice", r.voice}, {"which", r.which}});
    if (k.none) v["none"] = true;
    if (!k.name.empty()) v["name"] = k.name;
    if (!v.empty()) j["people"][id] = std::move(v);
  }
  for (const GameSpeaker& s : speakers_) {
    j["speakers"].push_back(
        {{"key", s.key}, {"rows", s.rows}, {"talks", s.talks}, {"recordings", s.recordings}, {"fitting", s.fitting}});
  }
  return j.dump(1, ' ', false, json::error_handler_t::replace);
}

void SampleBook::read_sample(std::string_view id, std::string_view wav, std::string_view words) {
  std::shared_ptr<const Sample> sample = make_sample(wav, words, true);
  if (!sample) return;
  if (Entry* e = find(id); e != nullptr && !e->sample) {
    take_file(*e, std::move(sample));
    ++change_;
    ++samples_change_;
  } else if (e == nullptr) {
    read_.emplace_back(std::string(id), std::move(sample));
  }
}

std::optional<SampleBook::Ask> SampleBook::lines_for(const Entry& e, bool soon) const {
  const Held* h = held(e.id);
  if (h != nullptr && h->whole) return std::nullopt;
  for (const std::uint32_t key : e.keys) {
    if (h == nullptr || !h->by_key.contains(key)) return Ask{Ask::What::Lines, key, {}, soon};
  }
  return std::nullopt;
}

std::optional<SampleBook::Ask> SampleBook::sample_for(const Entry& e, bool soon) const {
  if (e.none || e.keys.empty() || (e.sample && e.use && e.made == e.use->recording)) return std::nullopt;
  if (const auto ask = lines_for(e, soon)) return ask;  // its words go with a sample, so they are read first
  if (!e.use) return std::nullopt;
  if (const auto m = mute_.find(e.use->recording); m != mute_.end() && m->second >= kTries) return std::nullopt;
  return Ask{Ask::What::Sound, 0, e.use->recording, soon};
}

std::optional<SampleBook::Ask> SampleBook::next(bool voices, bool page, std::span<const std::string> near) {
  if (asked_ || who_ == Who::Asked) return std::nullopt;
  const auto ask = [&](std::optional<Ask> a) {
    asked_ = a;
    if (a && a->what == Ask::What::Who) who_ = Who::Asked, ++change_;
    return a;
  };
  if (hear_) return ask(Ask{Ask::What::Sound, 0, *hear_, true});
  const bool wanted = on_ && voices;
  if (who_ == Who::NotAsked) return page || wanted ? ask(Ask{Ask::What::Who, 0, {}, page}) : std::nullopt;
  if (const Entry* e = open_.empty() ? nullptr : entry(open_)) {
    if (const auto a = lines_for(*e, true)) return ask(a);
    if (on_ && e->use && e->use->player) {
      if (const auto a = sample_for(*e, true)) return ask(a);  // their choice, server or none
    }
  }
  if (!wanted) return std::nullopt;
  for (const std::string& id : near) {
    if (const Entry* e = entry(id); e != nullptr && e->ours) {
      if (const auto a = sample_for(*e, true)) return ask(a);
    }
  }
  for (const Entry& e : entries_) {
    if (!e.ours) break;  // ours come first
    if (const auto a = sample_for(e, false)) return ask(a);
  }
  return std::nullopt;
}

void SampleBook::told_who(std::optional<std::vector<GameSpeaker>> all) {
  if (who_ != Who::Asked) return;
  asked_.reset();
  failures_.erase(0);
  if (!all || all->empty()) {
    who_ = Who::None;
    ++change_;
    return;
  }
  who_ = Who::Here;
  speakers_ = std::move(*all);
  kept_changed_ = true;
  held_.clear();
  rebuild();
}

// EldenNet's choice: what makes no sample is left out, and so is what the model ran on with, unless there is nothing
// else.
const GameLine* SampleBook::pick(const Entry& e, const Held& h) const {
  const auto p = poor_.find(e.id);
  std::vector<GameRecording> without = p == poor_.end() ? std::vector<GameRecording>{} : p->second;
  const std::size_t poor = without.size();
  if (const auto k = kept_.find(e.id); k != kept_.end()) {
    without.insert(without.end(), k->second.given_up.begin(), k->second.given_up.end());
  }
  if (const GameLine* l = pick_line(h.all, without)) return l;
  return pick_line(h.all, std::span(without).first(poor));
}

void SampleBook::settle(Entry& e, const Held& h) {
  const auto line_of = [&](const GameRecording& r) {
    const auto it = std::find_if(h.all.begin(), h.all.end(), [&](const GameLine& l) { return l.recording == r; });
    return it == h.all.end() ? nullptr : &*it;
  };
  const std::vector<GameRecording>& poor = poor_[e.id];
  const bool spent = e.use && std::find(poor.begin(), poor.end(), e.use->recording) != poor.end();
  if (e.use && !spent && line_of(e.use->recording) != nullptr) return;
  if (const GameLine* l = pick(e, h)) {
    use(e, *l, false);
  } else {
    e.use.reset();
    e.none = e.ours;  // whatever file they have speaks on, and nothing more is asked for
    kept_[e.id].use.reset();
    kept_[e.id].none = e.ours && !e.sample;
    kept_changed_ = true;
  }
}

void SampleBook::use(Entry& e, const GameLine& line, bool player) {
  e.use = Use{line.recording, line.millis, player};
  e.none = false;
  Kept& k = kept_[e.id];
  k.use = e.use;
  k.none = false;
  kept_changed_ = true;
  ++change_;
}

void SampleBook::told_lines(std::uint32_t key, std::optional<std::vector<GameLine>> lines) {
  if (!asked_ || asked_->what != Ask::What::Lines || asked_->key != key) return;
  asked_.reset();
  failures_.erase(key);
  lines_here(key, lines ? std::move(*lines) : std::vector<GameLine>{}, false);
}

// Two of ours under one number: a line said by the other's talk alone is the other's. One that no talk of either is
// known to say stays with both, as one does whose talk is both's, and EldenNet isn't sure of it.
void SampleBook::part(Entry& e, std::vector<GameLine>& lines) const {
  const auto of = [&](const SamplePerson& p, const GameLine& l) {
    return std::any_of(p.rows.begin(), p.rows.end(),
                       [&](std::uint32_t r) { return std::find(l.rows.begin(), l.rows.end(), r) != l.rows.end(); });
  };
  const auto me = std::find_if(people_.begin(), people_.end(), [&](const SamplePerson& p) { return p.id == e.id; });
  if (me == people_.end()) return;
  const auto others = [&](const GameLine& l) {
    return std::any_of(people_.begin(), people_.end(), [&](const SamplePerson& p) { return p.id != e.id && of(p, l); });
  };
  std::erase_if(lines, [&](const GameLine& l) { return !of(*me, l) && others(l); });
  e.unsure = false;
  for (GameLine& l : lines) {
    l.theirs = of(*me, l);
    e.unsure = e.unsure || !l.theirs || others(l);
  }
  e.recordings = static_cast<std::uint32_t>(lines.size());
}

void SampleBook::lines_here(std::uint32_t key, const std::vector<GameLine>& theirs, bool failed) {
  for (Entry& e : entries_) {
    if (std::find(e.keys.begin(), e.keys.end(), key) == e.keys.end()) continue;
    if (Held& h = hold(e.id); !h.whole) {
      h.by_key.insert_or_assign(key, theirs);
      h.failed = h.failed || failed;
      if (h.by_key.size() < e.keys.size()) continue;
      for (auto& [k, some] : h.by_key) h.all.insert(h.all.end(), some.begin(), some.end());
      std::sort(h.all.begin(), h.all.end(),
                [](const GameLine& a, const GameLine& b) { return a.recording < b.recording; });
      h.all.erase(std::unique(h.all.begin(), h.all.end(),
                              [](const GameLine& a, const GameLine& b) { return a.recording == b.recording; }),
                  h.all.end());
      if (e.shared) part(e, h.all);
      h.whole = true;
      if (!e.ours) continue;
      if (h.failed && (e.use || pick(e, h) == nullptr)) {
        // For now: what was chosen may be among those that couldn't be read. Where nothing is, there is no more to ask.
        e.none = !e.sample || !e.use;
      } else {
        settle(e, h);
      }
    }
  }
  ++change_;
}

void SampleBook::told_sound(GameRecording recording, std::optional<Sound> sound) {
  if (!asked_ || asked_->what != Ask::What::Sound || asked_->recording != recording) return;
  asked_.reset();
  mute_.erase(recording);
  if (hear_ == recording) {
    hear_.reset();
    heard_ = sound;
    ++change_;
  }
  for (Entry& e : entries_) {
    if (!e.ours || !on_ || !e.use || e.use->recording != recording || e.made == recording) continue;
    const Held* h = held(e.id);
    if (h == nullptr || !h->whole) continue;  // heard alone, before their lines were read: asked for again
    const auto line =
        std::find_if(h->all.begin(), h->all.end(), [&](const GameLine& l) { return l.recording == recording; });
    std::shared_ptr<const Sample> sample =
        sound && line != h->all.end()
            ? sample_of(*sound, line->sure ? std::string_view(line->words) : std::string_view())
            : nullptr;
    if (!sample) {
      poor_[e.id].push_back(recording);
      settle(e, *h);
      ++change_;
      continue;
    }
    files_.push_back({e.id, sample->wav, sample->words});
    kept_[e.id].made = recording;
    kept_changed_ = true;
    e.sample = std::move(sample);
    e.made = recording;
    ++change_;
    ++samples_change_;
  }
}

void SampleBook::failed() {
  if (!asked_) return;
  const Ask was = *asked_;
  ++change_;
  if (was.what == Ask::What::Sound && hear_ == was.recording) {
    hear_.reset();  // the player presses again, if they still want to hear it
    asked_.reset();
    return;
  }
  asked_.reset();
  if (was.what == Ask::What::Sound) {
    ++mute_[was.recording];
    return;
  }
  const bool enough = ++failures_[was.key] >= kTries;
  if (was.what == Ask::What::Who) {
    who_ = enough ? Who::None : Who::NotAsked;
  } else if (enough) {
    lines_here(was.key, {}, true);
  }
}

void SampleBook::open(std::string_view id) {
  if (id == open_) return;
  open_ = std::string(id);
  ++change_;
}

bool SampleBook::choose(std::string_view id, GameRecording recording) {
  Entry* e = find(id);
  const Held* h = held(id);
  if (e == nullptr || !e->ours || h == nullptr || !h->whole) return false;
  const auto line =
      std::find_if(h->all.begin(), h->all.end(), [&](const GameLine& l) { return l.recording == recording; });
  if (line == h->all.end() || !makes_a_sample(line->millis)) return false;
  use(*e, *line, true);
  return true;
}

bool SampleBook::choose_own(std::string_view id) {
  Entry* e = find(id);
  const Held* h = held(id);
  if (e == nullptr || !e->ours || h == nullptr || !h->whole) return false;
  const GameLine* l = pick(*e, *h);
  if (l == nullptr) return false;
  use(*e, *l, false);
  return true;
}

bool SampleBook::hear(GameRecording recording) {
  if (hear_) return false;
  hear_ = recording;
  heard_.reset();
  return true;
}

void SampleBook::look_again() {
  if (who_ == Who::Asked) return;
  who_ = Who::NotAsked;
  for (auto& [id, k] : kept_) k.none = false, k.given_up.clear();
  for (Entry& e : entries_) e.none = false;
  poor_.clear();
  failures_.clear();
  mute_.clear();
  kept_changed_ = true;
  ++change_;
}

bool SampleBook::said(std::string_view id, bool ran) {
  if (id.empty()) return false;
  if (said_.size() >= 40) said_.erase(said_.begin());
  said_.emplace_back(id, ran);
  if (!ran) return false;
  // A server that is slow with everybody has no fault of the sample's.
  std::size_t mine = 0, ran_mine = 0, others = 0, ran_others = 0;
  for (auto it = said_.rbegin(); it != said_.rend(); ++it) {
    if (it->first != id) {
      ++others, ran_others += it->second ? 1 : 0;
    } else if (mine < kLastSaid) {
      ++mine, ran_mine += it->second ? 1 : 0;
    }
  }
  if (ran_mine < kRanOn || others < kOthersLeast || ran_others * 4 > others) return false;
  bool changed = false;
  for (Entry& e : entries_) {
    if (!e.ours || !e.sample || e.sample->id != id || !e.use || e.use->player || e.made != e.use->recording) continue;
    std::vector<GameRecording>& up = kept_[e.id].given_up;
    if (up.size() >= kGivenUpMost || std::find(up.begin(), up.end(), *e.made) != up.end()) continue;
    up.push_back(*e.made);
    e.use.reset();
    kept_[e.id].use.reset();
    kept_changed_ = true;
    ++change_;
    if (const Held* h = held(e.id); h != nullptr && h->whole) settle(e, *h);
    changed = true;
  }
  // What it did is told: it doesn't count as another's against the one that comes after it.
  if (changed) std::erase_if(said_, [&](const auto& s) { return s.first == id; });
  return changed;
}

std::map<std::string, std::shared_ptr<const Sample>, std::less<>> SampleBook::samples() const {
  std::map<std::string, std::shared_ptr<const Sample>, std::less<>> out;
  if (!on_) return out;
  for (const Entry& e : entries_) {
    if (e.ours && e.sample) out.emplace(e.id, e.sample);
  }
  return out;
}

std::vector<std::uint32_t> SampleBook::nameless(std::size_t most) const {
  std::vector<std::uint32_t> out;
  for (const Entry& e : entries_) {
    if (out.size() >= most) break;
    if (!e.ours && e.name.empty() && e.unnamed < e.rows.size()) out.push_back(e.rows[e.unnamed]);
  }
  return out;
}

void SampleBook::told_name(std::uint32_t row, std::string_view name) {
  for (Entry& e : entries_) {
    if (e.ours || !e.name.empty() || e.unnamed >= e.rows.size() || e.rows[e.unnamed] != row) continue;
    if (name.empty()) {
      ++e.unnamed;
      continue;
    }
    e.name = name_of(name);
    kept_[e.id].name = e.name;
    kept_changed_ = true;
    ++change_;
  }
}

}  // namespace en::voice
