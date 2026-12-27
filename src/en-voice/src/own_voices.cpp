#include "en/voice/own_voices.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "en/proto/fixed.hpp"

namespace en::voice {
namespace {

using json = nlohmann::json;

constexpr std::size_t kPeopleMost = 512, kIdMost = 64, kAtMost = 160;
constexpr std::uint32_t kNumberMost = 999'999;  // no list has a higher one, and no name of the player's can use them up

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

bool digit(char c) noexcept { return c >= '0' && c <= '9'; }
char small(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
bool same_name(std::string_view a, std::string_view b) {
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return small(x) == small(y); });
}
bool ends_as_wav(std::string_view name) { return name.size() > 4 && same_name(name.substr(name.size() - 4), ".wav"); }

// One line, without marks that no word has, and no longer than `most`.
std::string plain(std::string_view words, std::size_t most) {
  std::string out;
  for (const char c : words) {
    const bool gap = static_cast<unsigned char>(c) <= 0x20 || c == 0x7F;
    if (gap && (out.empty() || out.back() == ' ')) continue;
    out.push_back(gap ? ' ' : c);
  }
  if (out.size() > most) {
    std::size_t n = most;
    while (n > 0 && (static_cast<unsigned char>(out[n]) & 0xC0u) == 0x80u) --n;
    out.resize(n);
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

// What stands before " (<number>)" at a name's end, and that number; the whole name, and 0, for any other.
std::pair<std::string_view, std::uint32_t> numbered(std::string_view stem) {
  const std::size_t open = stem.rfind(" (");
  if (open == stem.npos || open == 0 || !stem.ends_with(')')) return {stem, 0};
  const std::string_view digits = stem.substr(open + 2, stem.size() - open - 3);
  if (digits.empty() || digits.size() > 6 || digits[0] == '0' || !std::all_of(digits.begin(), digits.end(), digit)) {
    return {stem, 0};
  }
  std::uint32_t n = 0;
  for (const char c : digits) n = n * 10 + static_cast<std::uint32_t>(c - '0');
  return {stem.substr(0, open), n};
}

// A voice's name: one line of what a file's name can hold.
std::string clean_name(std::string_view given, std::size_t most) {
  std::string name(proto::valid_utf8(given) ? given : std::string_view());
  for (char& c : name) {
    if (std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) c = '-';
  }
  while (!name.empty() && (name.front() == '.' || static_cast<unsigned char>(name.front()) <= 0x20)) name.erase(0, 1);
  name = plain(name, most);
  while (!name.empty() && (name.back() == '.' || name.back() == ' ')) name.pop_back();
  return name.empty() ? std::string("Voice") : name;
}

// The same out of a file's name: no folder before it, no ending, and not the number that Windows gives a second copy,
// or EldenNet a file of its own.
std::string name_of_file(std::string_view file) {
  if (const std::size_t at = file.find_last_of("/\\"); at != file.npos) file = file.substr(at + 1);
  if (const std::size_t dot = file.rfind('.'); dot != file.npos && file.size() - dot <= 5) {
    file = file.substr(0, dot);
  }
  return clean_name(numbered(file).first, OwnVoices::kNameMost);
}

// Where a file may lie, below `custom`: beside the list, by a name that Windows takes and that ends as a sound does, or
// in a character's folder, by its number, as an earlier EldenNet had them.
bool good_place(std::string_view at) {
  if (at.size() > kAtMost || !ends_as_wav(at) || !proto::valid_utf8(at)) return false;
  if (const std::size_t slash = at.find('/'); slash != at.npos) {
    const std::string_view file = at.substr(slash + 1), stem = file.substr(0, file.size() - 4);
    return good_id(at.substr(0, slash)) && !stem.empty() && std::all_of(stem.begin(), stem.end(), digit);
  }
  return at.front() != '.' && at.front() != ' ' && std::none_of(at.begin(), at.end(), [](char c) {
    return static_cast<unsigned char>(c) < 0x20 || std::string_view("<>:\"\\|?*").find(c) != std::string_view::npos;
  });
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
    f.parts.push_back({{*from, *to}, plain(text(p, "words", 4 * OwnVoices::kWordsMost), OwnVoices::kWordsMost)});
  }
  if (f.parts.empty()) return std::nullopt;
  f.part = number(v, "part").value_or(0);
  if (f.part >= f.parts.size()) f.part = 0;
  return f;
}

// The former list had a character's own files under their id: the voice is called as they are.
std::string name_of(std::string_view id) {
  std::string name(id == kPlayerVoice ? std::string_view("My voice") : id);
  std::replace(name.begin(), name.end(), '_', ' ');
  if (name[0] >= 'a' && name[0] <= 'z') name[0] = static_cast<char>(name[0] - 'a' + 'A');
  return name;
}

constexpr std::uint32_t kSchema = 2, kSchemaFormer = 1;

}  // namespace

const OwnVoices::File* OwnVoices::file(std::uint32_t number) const noexcept {
  const auto it = std::find_if(files_.begin(), files_.end(), [&](const File& f) { return f.number == number; });
  return it == files_.end() ? nullptr : &*it;
}

OwnVoices::File* OwnVoices::find(std::uint32_t number) noexcept {
  const auto it = std::find_if(files_.begin(), files_.end(), [&](const File& f) { return f.number == number; });
  return it == files_.end() ? nullptr : &*it;
}

const OwnVoices::Person* OwnVoices::person(std::string_view id) const noexcept {
  const auto it = people_.find(id);
  return it == people_.end() ? nullptr : &it->second;
}

OwnVoices::Person* OwnVoices::find(std::string_view id) noexcept {
  const auto it = people_.find(id);
  return it == people_.end() ? nullptr : &it->second;
}

OwnVoices::Person* OwnVoices::one(std::string_view id) {
  if (Person* const p = find(id)) return p;
  if (!good_id(id) || people_.size() >= kPeopleMost) return nullptr;
  return &people_[std::string(id)];
}

bool OwnVoices::spoken(std::uint32_t number) const noexcept {
  return std::any_of(people_.begin(), people_.end(),
                     [&](const auto& one) { return one.second.on && one.second.use == number; });
}

// `name`, or with the first number from 2 on that no other voice's has.
std::string OwnVoices::free_name(std::string_view name) const {
  std::string out(name);
  for (std::uint32_t n = 2; std::any_of(files_.begin(), files_.end(), [&](const File& f) { return same_name(f.name, out); });
       ++n) {
    out = std::string(name) + " " + std::to_string(n);
  }
  return out;
}

void OwnVoices::changed(bool voice) {
  kept_changed_ = true;
  ++change_;
  if (voice) ++samples_change_;
}

bool OwnVoices::is_list(std::string_view file) {
  const json j = json::parse(file, nullptr, false);
  if (!j.is_object()) return false;
  const auto schema = number(j, "schema");
  const auto people = j.find("people"), files = j.find("files");
  if (people == j.end() || !people->is_object()) return false;
  return schema == kSchemaFormer || (schema == kSchema && files != j.end() && files->is_array());
}

void OwnVoices::lies(std::string_view name) {
  if (!ends_as_wav(name)) return;
  const std::uint32_t n = numbered(name.substr(0, name.size() - 4)).second;
  if (n != 0 && n <= kNumberMost) lying_.insert(n);
}

// The next number that neither a file of ours nor a name in the folder has. Past the highest it looks from the first on:
// one that was given up long ago is free again, and no list and no name can use them up.
std::optional<std::uint32_t> OwnVoices::free_number() const {
  const auto free = [&](std::uint32_t n) { return !lying_.contains(n) && file(n) == nullptr; };
  for (std::uint32_t n = next_; n <= kNumberMost; ++n) {
    if (free(n)) return n;
  }
  for (std::uint32_t n = 1; n < next_ && n <= kNumberMost; ++n) {
    if (free(n)) return n;
  }
  return std::nullopt;
}

void OwnVoices::read_kept(std::string_view file) {
  if (!is_list(file)) return;
  const json j = json::parse(file, nullptr, false);
  const bool former = number(j, "schema") == kSchemaFormer;
  const auto take = [&](File f, std::string_view name, std::string at) {
    const bool there = std::any_of(files_.begin(), files_.end(), [&](const File& o) {
      return o.number == f.number || same_name(o.at, at);
    });
    if (there || files_.size() == kFilesMost || f.number > kNumberMost || !good_place(at)) return false;
    f.name = free_name(name);
    f.at = std::move(at);
    next_ = std::max(next_, f.number + 1);
    files_.push_back(std::move(f));
    return true;
  };
  if (!former) {
    for (const json& x : j["files"]) {
      std::optional<File> f = file_of(x);
      if (f) (void)take(std::move(*f), clean_name(text(x, "name", 4 * kNameMost), kNameMost + 8), text(x, "at", kAtMost));
    }
    std::ranges::sort(files_, {}, &File::number);
  }
  for (const auto& [id, v] : j["people"].items()) {
    if (!v.is_object() || !good_id(id) || people_.size() == kPeopleMost) continue;
    Person p;
    p.use = number(v, "use").value_or(0);
    if (former) {
      // Their numbers were theirs alone: each file gets one of the collection, and stays where it lies.
      const std::uint32_t used = std::exchange(p.use, 0);
      const auto files = v.find("files");
      if (files != v.end() && files->is_array()) {
        for (const json& x : *files) {
          std::optional<File> f = file_of(x);
          if (!f) continue;
          const std::uint32_t was = std::exchange(f->number, next_);
          const std::string at = id + "/" + std::to_string(was) + ".wav";
          if (take(std::move(*f), name_of(id), at) && was == used) p.use = files_.back().number;
        }
      }
      p.on = p.use != 0;
    } else {
      const auto on = v.find("on");
      p.on = on != v.end() && on->is_boolean() && on->get<bool>();
    }
    if (this->file(p.use) == nullptr) p.use = 0, p.on = false;
    p.like = text(v, "like", kIdMost);
    if (!good_id(p.like) || p.like == id) p.like.clear();
    if (p.use != 0 || !p.like.empty()) people_.insert_or_assign(id, std::move(p));
  }
  if (!former) next_ = std::max(next_, std::min(number(j, "next").value_or(1), kNumberMost + 1));
  ++change_, ++samples_change_;
}

std::optional<std::string> OwnVoices::take_kept() {
  if (!std::exchange(kept_changed_, false)) return std::nullopt;
  json j{{"schema", kSchema}, {"next", next_}, {"files", json::array()}, {"people", json::object()}};
  for (const File& f : files_) {
    json parts = json::array();
    for (const Part& q : f.parts) {
      json one{{"from_ms", q.at.from_ms}, {"to_ms", q.at.to_ms}};
      if (!q.words.empty()) one["words"] = q.words;
      parts.push_back(std::move(one));
    }
    j["files"].push_back({{"number", f.number}, {"name", f.name}, {"at", f.at}, {"length_ms", f.length_ms},
                          {"part", f.part}, {"parts", std::move(parts)}});
  }
  for (const auto& [id, p] : people_) {
    if (p.use == 0 && p.like.empty()) continue;
    json v = json::object();
    if (p.use != 0) v["use"] = p.use, v["on"] = p.on;
    if (!p.like.empty()) v["like"] = p.like;
    j["people"][id] = std::move(v);
  }
  return j.dump(1, ' ', false, json::error_handler_t::replace);
}

// The sample of a file that somebody speaks from, out of the sound that is held; without it, want() asks for it. Every
// doing of the player's with the file comes by here, so one that had failed is tried again.
void OwnVoices::make(File& f) {
  f.sample.reset();
  f.unread = false;
  if (open_ != f.number || !spoken(f.number)) return;
  const Part& q = f.parts[f.part];
  f.sample = sample_of_stretch(sound_, q.at, q.words);
  f.unread = f.sample == nullptr;
}

// Nothing is held of a file that nobody speaks from any more.
void OwnVoices::rest() {
  for (File& f : files_) {
    if (f.sample && !spoken(f.number)) f.sample.reset();
  }
}

std::optional<std::uint32_t> OwnVoices::add(VoiceFile file, std::string_view name) {
  if (file.parts.empty() || file.sound.rate <= 0) return std::nullopt;
  if (files_.size() >= kFilesMost) return std::nullopt;
  const std::optional<std::uint32_t> free = free_number();
  if (!free) return std::nullopt;
  File f;
  f.number = *free;
  next_ = std::max(next_, f.number + 1);
  f.name = free_name(name_of_file(name));
  f.at = f.name + " (" + std::to_string(f.number) + ").wav";
  f.length_ms = static_cast<std::uint32_t>(file.sound.seconds() * 1000.0);
  for (const Stretch& s : file.parts) f.parts.push_back({s, {}});
  out_.push_back({f.number, f.at, write_wav(file.sound)});
  open_ = f.number;
  sound_ = std::move(file.sound);
  files_.push_back(std::move(f));
  changed(false);
  return open_;
}

bool OwnVoices::remove(std::uint32_t number) {
  const File* const f = file(number);
  if (f == nullptr) return false;
  std::erase_if(out_, [&](const Out& o) { return o.number == number; });
  out_.push_back({number, f->at, {}});
  drop(number);
  return true;
}

// Off the list, off everybody who had it, and with what is held of it.
void OwnVoices::drop(std::uint32_t number) {
  const bool was = spoken(number);
  std::erase_if(files_, [&](const File& f) { return f.number == number; });
  for (auto& [id, p] : people_) {
    if (p.use == number) p.use = 0, p.on = false;
  }
  if (open_ == number) open_ = 0, sound_ = {};
  if (hear_ == number) hear_ = 0;
  changed(was);
}

bool OwnVoices::next_part(std::uint32_t number) {
  File* const f = find(number);
  if (f == nullptr || f->parts.size() < 2) return false;
  f->part = (f->part + 1) % static_cast<std::uint32_t>(f->parts.size());
  make(*f);
  changed(spoken(number));
  return true;
}

bool OwnVoices::say(std::uint32_t number, std::string_view words) {
  File* const f = find(number);
  if (f == nullptr) return false;
  std::string now = plain(words, kWordsMost);
  Part& q = f->parts[f->part];
  if (q.words == now) return true;
  q.words = std::move(now);
  make(*f);
  changed(spoken(number));
  return true;
}

bool OwnVoices::hear(std::uint32_t number) {
  const File* const f = file(number);
  if (f == nullptr) return false;
  if (open_ != number) {
    hear_ = number;  // told() has it then
    return true;
  }
  hear_ = 0;
  const Part& q = f->parts[f->part];
  if (const auto sample = sample_of_stretch(sound_, q.at, {})) heard_ = read_wav(sample->wav);
  return true;
}

bool OwnVoices::choose(std::string_view id, std::uint32_t number) {
  File* const f = find(number);
  Person* const p = f != nullptr ? one(id) : nullptr;
  if (p == nullptr) return false;
  if (p->use == number && p->on && !f->unread) return true;
  p->use = number;
  p->on = true;
  rest();
  if (!f->sample) make(*f);
  changed(true);
  return true;
}

bool OwnVoices::turn(std::string_view id, bool on) {
  Person* const p = find(id);
  if (p == nullptr || p->use == 0) return false;
  if (on) return choose(id, p->use);
  if (!std::exchange(p->on, false)) return true;
  rest();
  changed(true);
  return true;
}

bool OwnVoices::take_off(std::string_view id) {
  Person* const p = find(id);
  if (p == nullptr || p->use == 0) return false;
  p->use = 0;
  const bool was = std::exchange(p->on, false);
  rest();
  changed(was);
  return true;
}

bool OwnVoices::like(std::string_view id, std::string_view other) {
  if (!good_id(other) || id == other) return false;
  Person* const p = one(id);
  if (p == nullptr) return false;
  if (p->like == other && !p->on) return true;
  p->like = std::string(other);
  p->on = false;
  rest();
  changed(true);
  return true;
}

bool OwnVoices::none(std::string_view id) {
  Person* const p = find(id);
  if (p == nullptr || (!p->on && p->like.empty())) return false;
  p->on = false;
  p->like.clear();
  rest();
  changed(true);
  return true;
}

std::optional<std::uint32_t> OwnVoices::want() const {
  if (hear_ != 0) return hear_;
  for (const File& f : files_) {
    if (!f.sample && !f.unread && spoken(f.number)) return f.number;
  }
  return std::nullopt;
}

void OwnVoices::told(std::uint32_t number, std::optional<Sound> sound) {
  File* const f = find(number);
  if (f == nullptr) return;  // it was removed meanwhile
  if (!sound) {
    // Another program has it open, or it is no sound any more: it stays, for them to try again or to remove.
    f->unread = true;
    if (hear_ == number) hear_ = 0;
    ++change_;
    return;
  }
  open_ = number;
  sound_ = std::move(*sound);
  if (std::exchange(f->unread, false)) ++change_;
  if (spoken(number)) {
    make(*f);
    ++change_;
    if (f->sample) ++samples_change_;
  }
  if (hear_ == number) (void)hear(number);
}

void OwnVoices::gone(std::uint32_t number) {
  if (file(number) != nullptr) drop(number);
}

void OwnVoices::put_into(Samples& game) const {
  // Another's voice is theirs as it is without their own files: two who chose each other don't go round in a ring.
  const Samples before = game;
  const auto given = [&](const Person& p) -> std::shared_ptr<const Sample> {
    const File* const f = p.on ? file(p.use) : nullptr;
    return f != nullptr ? f->sample : nullptr;
  };
  for (const auto& [id, p] : people_) {
    if (auto sample = given(p)) {
      game.insert_or_assign(id, std::move(sample));
      continue;
    }
    if (p.like.empty()) continue;
    const Person* const other = person(p.like);
    auto theirs = other != nullptr ? given(*other) : nullptr;
    if (const auto it = before.find(p.like); !theirs && it != before.end()) theirs = it->second;
    if (theirs) game.insert_or_assign(id, std::move(theirs));
  }
}

}  // namespace en::voice
