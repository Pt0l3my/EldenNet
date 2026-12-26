#include "en/voice/own_voices.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace en::voice {
namespace {

using json = nlohmann::json;

constexpr std::size_t kPeopleMost = 512, kIdMost = 64;

std::optional<std::uint32_t> number(const json& o, const char* key) {
  const auto it = o.find(key);
  if (it == o.end() || !it->is_number_unsigned() || it->get<std::uint64_t>() > UINT32_MAX) return std::nullopt;
  return it->get<std::uint32_t>();
}

std::string text(const json& o, const char* key, std::size_t most) {
  const auto it = o.find(key);
  if (it == o.end() || !it->is_string()) return {};
  std::string s = it->get<std::string>();
  return s.size() <= most ? s : std::string();
}

// A person's id is a folder's name too: small letters, digits, `_` and `-`.
bool good_id(std::string_view id) noexcept {
  return !id.empty() && id.size() <= kIdMost && std::all_of(id.begin(), id.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

// One line, without marks that no word has, and no longer than a stretch can be.
std::string plain_words(std::string_view words) {
  std::string out;
  for (const char c : words) {
    const bool gap = static_cast<unsigned char>(c) <= 0x20 || c == 0x7F;
    if (gap && (out.empty() || out.back() == ' ')) continue;
    out.push_back(gap ? ' ' : c);
  }
  if (out.size() > OwnVoices::kWordsMost) {
    std::size_t n = OwnVoices::kWordsMost;
    while (n > 0 && (static_cast<unsigned char>(out[n]) & 0xC0u) == 0x80u) --n;
    out.resize(n);
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

std::optional<OwnVoices::File> file_of(const json& v) {
  if (!v.is_object()) return std::nullopt;
  OwnVoices::File f;
  const auto n = number(v, "number"), length = number(v, "length_ms");
  const auto parts = v.find("parts");
  if (!n || *n == 0 || !length || parts == v.end() || !parts->is_array()) return std::nullopt;
  f.number = *n, f.length_ms = *length;
  for (const json& p : *parts) {
    const auto from = p.is_object() ? number(p, "from_ms") : std::nullopt;
    const auto to = p.is_object() ? number(p, "to_ms") : std::nullopt;
    if (!from || !to || *to <= *from || *to > *length + 1'000 || f.parts.size() == kStretches) continue;
    f.parts.push_back({{*from, *to}, plain_words(text(p, "words", 4 * OwnVoices::kWordsMost))});
  }
  if (f.parts.empty()) return std::nullopt;
  f.part = number(v, "part").value_or(0);
  if (f.part >= f.parts.size()) f.part = 0;
  return f;
}

}  // namespace

const OwnVoices::Person* OwnVoices::person(std::string_view id) const noexcept {
  const auto it = people_.find(id);
  return it == people_.end() ? nullptr : &it->second;
}

const OwnVoices::File* OwnVoices::file(std::string_view id, std::uint32_t number) const noexcept {
  const Person* const p = person(id);
  if (p == nullptr) return nullptr;
  const auto it = std::find_if(p->files.begin(), p->files.end(), [&](const File& f) { return f.number == number; });
  return it == p->files.end() ? nullptr : &*it;
}

OwnVoices::Person* OwnVoices::find(std::string_view id) noexcept {
  const auto it = people_.find(id);
  return it == people_.end() ? nullptr : &it->second;
}

OwnVoices::File* OwnVoices::find(std::string_view id, std::uint32_t number) noexcept {
  Person* const p = find(id);
  if (p == nullptr) return nullptr;
  const auto it = std::find_if(p->files.begin(), p->files.end(), [&](const File& f) { return f.number == number; });
  return it == p->files.end() ? nullptr : &*it;
}

void OwnVoices::changed(bool voice) {
  kept_changed_ = true;
  ++change_;
  if (voice) ++samples_change_;
}

bool OwnVoices::is_list(std::string_view file) {
  const json j = json::parse(file, nullptr, false);
  if (!j.is_object() || number(j, "schema") != 1u) return false;
  const auto people = j.find("people");
  return people != j.end() && people->is_object();
}

void OwnVoices::lies(std::string_view id, std::uint32_t number) {
  if (!good_id(id) || (find(id) == nullptr && people_.size() >= kPeopleMost)) return;
  Person& p = people_[std::string(id)];
  p.next = std::max(p.next, number == UINT32_MAX ? number : number + 1);
}

void OwnVoices::read_kept(std::string_view file) {
  const json j = json::parse(file, nullptr, false);
  if (!j.is_object() || number(j, "schema") != 1u) return;
  const auto people = j.find("people");
  if (people == j.end() || !people->is_object()) return;
  for (const auto& [id, v] : people->items()) {
    if (!v.is_object() || !good_id(id) || people_.size() == kPeopleMost) continue;
    Person p;
    if (const auto files = v.find("files"); files != v.end() && files->is_array()) {
      for (const json& x : *files) {
        std::optional<File> f = file_of(x);
        const bool twice =
            f && std::any_of(p.files.begin(), p.files.end(), [&](const File& o) { return o.number == f->number; });
        if (!f || twice || p.files.size() == kFilesEach) continue;
        p.next = std::max(p.next, f->number == UINT32_MAX ? f->number : f->number + 1);
        p.files.push_back(std::move(*f));
      }
    }
    p.next = std::max(p.next, number(v, "next").value_or(1));
    p.like = text(v, "like", kIdMost);
    if (!good_id(p.like) || p.like == id) p.like.clear();
    const std::uint32_t use = number(v, "use").value_or(0);
    if (p.like.empty() && std::any_of(p.files.begin(), p.files.end(), [&](const File& f) { return f.number == use; })) {
      p.use = use;
    }
    if (!p.files.empty() || !p.like.empty()) people_.insert_or_assign(id, std::move(p));
  }
  ++change_, ++samples_change_;
}

std::optional<std::string> OwnVoices::take_kept() {
  if (!std::exchange(kept_changed_, false)) return std::nullopt;
  json j{{"schema", 1}, {"people", json::object()}};
  for (const auto& [id, p] : people_) {
    if (p.files.empty() && p.like.empty()) continue;
    json v{{"next", p.next}, {"files", json::array()}};
    if (p.use != 0) v["use"] = p.use;
    if (!p.like.empty()) v["like"] = p.like;
    for (const File& f : p.files) {
      json parts = json::array();
      for (const Part& q : f.parts) {
        json one{{"from_ms", q.at.from_ms}, {"to_ms", q.at.to_ms}};
        if (!q.words.empty()) one["words"] = q.words;
        parts.push_back(std::move(one));
      }
      v["files"].push_back(
          {{"number", f.number}, {"length_ms", f.length_ms}, {"part", f.part}, {"parts", std::move(parts)}});
    }
    j["people"][id] = std::move(v);
  }
  return j.dump(1, ' ', false, json::error_handler_t::replace);
}

// The sample of the file in use, from the sound that is held; without it, want() asks for it. Every doing of the
// player's with the file comes by here, so one that had failed is tried again.
void OwnVoices::make(Person& p, std::string_view id) {
  p.sample.reset();
  File* const f = find(id, p.use);
  if (f == nullptr) return;
  f->unread = false;
  if (!open_ || open_->id != id || open_->number != p.use) return;
  const Part& q = f->parts[f->part];
  p.sample = sample_of_stretch(sound_, q.at, q.words);
  f->unread = p.sample == nullptr;
}

std::optional<std::uint32_t> OwnVoices::add(std::string_view id, VoiceFile file) {
  if (!good_id(id) || file.parts.empty() || file.sound.rate <= 0) return std::nullopt;
  if (find(id) == nullptr && people_.size() >= kPeopleMost) return std::nullopt;
  Person& p = people_[std::string(id)];
  if (p.files.size() >= kFilesEach || p.next == UINT32_MAX) return std::nullopt;
  File f;
  f.number = p.next++;
  f.length_ms = static_cast<std::uint32_t>(file.sound.seconds() * 1000.0);
  for (const Stretch& s : file.parts) f.parts.push_back({s, {}});
  files_.push_back({std::string(id), f.number, write_wav(file.sound)});
  p.use = f.number;
  p.like.clear();
  p.files.push_back(std::move(f));
  open_ = Want{std::string(id), p.use};
  sound_ = std::move(file.sound);
  make(p, id);
  changed(true);
  return p.use;
}

bool OwnVoices::use(std::string_view id, std::uint32_t number) {
  const File* const f = find(id, number);
  if (f == nullptr) return false;
  Person& p = *find(id);
  if (p.use == number && p.like.empty() && !f->unread) return true;
  p.use = number;
  p.like.clear();
  make(p, id);
  changed(true);
  return true;
}

bool OwnVoices::remove(std::string_view id, std::uint32_t number) {
  if (find(id, number) == nullptr) return false;
  std::erase_if(files_, [&](const Out& o) { return o.id == id && o.number == number; });
  files_.push_back({std::string(id), number, {}});
  drop(*find(id), {std::string(id), number});
  return true;
}

// Off the list, with what is held of it.
void OwnVoices::drop(Person& p, const Want& of) {
  std::erase_if(p.files, [&](const File& f) { return f.number == of.number; });
  if (open_ == of) open_.reset(), sound_ = {};
  if (hear_ == of) hear_.reset();
  const bool was = p.use == of.number;
  if (was) p.use = 0, p.sample.reset();
  changed(was);
}

bool OwnVoices::next_part(std::string_view id, std::uint32_t number) {
  File* const f = find(id, number);
  if (f == nullptr || f->parts.size() < 2) return false;
  f->part = (f->part + 1) % static_cast<std::uint32_t>(f->parts.size());
  Person& p = *find(id);
  if (p.use == number) make(p, id);
  changed(p.use == number);
  return true;
}

bool OwnVoices::say(std::string_view id, std::uint32_t number, std::string_view words) {
  File* const f = find(id, number);
  if (f == nullptr) return false;
  std::string now = plain_words(words);
  Part& q = f->parts[f->part];
  if (q.words == now) return true;
  q.words = std::move(now);
  Person& p = *find(id);
  if (p.use == number) make(p, id);
  changed(p.use == number);
  return true;
}

bool OwnVoices::like(std::string_view id, std::string_view other) {
  if (!good_id(id) || !good_id(other) || id == other) return false;
  if (find(id) == nullptr && people_.size() >= kPeopleMost) return false;
  Person& p = people_[std::string(id)];
  if (p.like == other) return true;
  p.like = std::string(other);
  p.use = 0;
  p.sample.reset();
  changed(true);
  return true;
}

bool OwnVoices::none(std::string_view id) {
  Person* const p = find(id);
  if (p == nullptr || (p->use == 0 && p->like.empty())) return false;
  p->use = 0;
  p->like.clear();
  p->sample.reset();
  changed(true);
  return true;
}

bool OwnVoices::hear(std::string_view id, std::uint32_t number) {
  const File* const f = file(id, number);
  if (f == nullptr) return false;
  const Want it{std::string(id), number};
  if (open_ != it) {
    hear_ = it;  // told() has it then
    return true;
  }
  hear_.reset();
  const Part& q = f->parts[f->part];
  if (const auto sample = sample_of_stretch(sound_, q.at, {})) heard_ = read_wav(sample->wav);
  return true;
}

std::optional<OwnVoices::Want> OwnVoices::want() const {
  if (hear_) return hear_;
  for (const auto& [id, p] : people_) {
    if (p.use == 0 || p.sample) continue;
    const File* const f = file(id, p.use);
    if (f != nullptr && !f->unread) return Want{id, p.use};
  }
  return std::nullopt;
}

void OwnVoices::told(const Want& of, std::optional<Sound> sound) {
  File* const f = find(of.id, of.number);
  if (f == nullptr) return;  // it was removed meanwhile
  Person& p = *find(of.id);
  if (!sound) {
    // Another program has it open, or it is no sound any more: it stays theirs, for them to try again or to remove.
    f->unread = true;
    if (hear_ == of) hear_.reset();
    ++change_;
    return;
  }
  open_ = of;
  sound_ = std::move(*sound);
  if (std::exchange(f->unread, false)) ++change_;
  if (p.use == of.number) {
    make(p, of.id);
    ++change_;
    if (p.sample) ++samples_change_;
  }
  if (hear_ == of) (void)hear(of.id, of.number);
}

void OwnVoices::gone(const Want& of) {
  if (find(of.id, of.number) != nullptr) drop(*find(of.id), of);
}

void OwnVoices::put_into(Samples& game) const {
  // Another's voice is theirs as it is without their own files: two who chose each other don't go round in a ring.
  const Samples before = game;
  for (const auto& [id, p] : people_) {
    if (p.sample) game.insert_or_assign(id, p.sample);
  }
  for (const auto& [id, p] : people_) {
    if (p.like.empty()) continue;
    const Person* const other = person(p.like);
    if (other != nullptr && other->sample) {
      game.insert_or_assign(id, other->sample);
    } else if (const auto it = before.find(p.like); it != before.end()) {
      game.insert_or_assign(id, it->second);
    }
  }
}

}  // namespace en::voice
