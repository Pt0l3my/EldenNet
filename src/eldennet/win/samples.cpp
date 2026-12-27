// Every character's recordings in the player's own game (O270; proposal 0013 §21), as the DLL has them: en-voice's
// SampleBook on T6, its questions taken to the devkit's reader (en-shell's Recordings), its files read and written by
// T10 in the voices folder's `game`, and Voice › Voice samples' facts. voice.cpp has the voices speak from them.
//
// The log has numbers alone: never what a line says, whose it is, a file's name or a recording's number.
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "dll.hpp"
#include "en/core/core.hpp"
#include "en/overlay/samples.hpp"
#include "en/overlay/space.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/recordings.hpp"
#include "en/voice/recordings.hpp"
#include "own_voices.hpp"
#include "samples.hpp"

namespace eldennet {

struct SamplesRead {
  bool held = false;  // the list is there and can't be read now: nothing else is told
  std::string kept;
  std::vector<en::voice::SampleBook::File> files;
};
struct SamplesOut {
  bool again = false;       // nothing to keep: what is kept is to be read, for the list was held
  bool failed = false;      // T10's: the list couldn't be written before
  std::optional<std::string> kept;
  std::vector<en::voice::SampleBook::File> files;
};

namespace {

namespace ev = en::voice;
namespace ov = en::overlay;
using en::shell::Line;
using en::shell::LogLevel;
using Ask = ev::SampleBook::Ask;

constexpr std::size_t kKeptMax = std::size_t{4} << 20;  // chosen.json: some hundred speakers and their bodies
constexpr std::size_t kWordsMax = 4096;
constexpr std::size_t kFilesMost = 256;
constexpr std::size_t kNamesAtOnce = 16;
constexpr std::uint64_t kRestMs = 5'000;
constexpr std::uint64_t kHeldMs = 5'000, kHeldMostMs = 300'000;  // to the next look at a list that is held

std::wstring samples_folder(const Shell& s) {
  const std::wstring voices = voices_folder(s);
  return voices.empty() ? voices : voices + L"\\game";
}

// A persona's id is a slug of ASCII, so it is a file's name as it stands; anything else is no file of ours.
std::wstring wide_id(std::string_view id) {
  std::wstring out;
  for (const char c : id) {
    const bool good = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!good) return {};
    out.push_back(static_cast<wchar_t>(c));
  }
  return out;
}

struct SampleRun {
  ev::SampleBook book;
  ov::SampleFacts facts;
  bool read = false;                   // T10 has read what was kept
  std::uint64_t again_at = 0, again_ms = kHeldMs;  // it couldn't: the next try, and twice as long after each
  std::optional<std::uint32_t> asked;  // the reader's number for it
  Ask ask;
  std::uint64_t rest_until = 0;     // after a question that the reader failed at
  bool again = false;               // the player asks to look again
  std::unique_ptr<SamplesOut> out;  // for T10, which has not taken the last yet
  std::uint64_t shown = ~std::uint64_t{0};
  std::uint64_t given = 0;
};
SampleRun* g_samples = nullptr;

SampleRun& run() {
  if (g_samples == nullptr) g_samples = new SampleRun();
  return *g_samples;
}

// The reader's bytes as samples: 16 bits each, low byte first.
std::optional<ev::Sound> sound_of(const en::shell::Sound& s) {
  if (s.rate == 0 || s.samples.size() < 2) return std::nullopt;
  ev::Sound out{static_cast<int>(s.rate), {}};
  out.samples.reserve(s.samples.size() / 2);
  for (std::size_t i = 0; i + 1 < s.samples.size(); i += 2) {
    const auto low = static_cast<unsigned char>(s.samples[i]), high = static_cast<unsigned char>(s.samples[i + 1]);
    out.samples.push_back(static_cast<std::int16_t>(static_cast<std::uint16_t>(low | (high << 8))));
  }
  return out;
}

// What the game's files gave, in numbers, and by our ids whom of ours they have no voice for: a tester's log then says
// whether a silent one has no recording or lost it on the way.
void say_found(const ev::SampleBook& b) {
  std::uint64_t recordings = 0, fitting = 0, ours = 0, voiced = 0, unsure = 0;
  for (const ev::GameSpeaker& g : b.speakers()) recordings += g.recordings, fitting += g.fitting;
  for (const ev::SampleBook::Entry& e : b.entries()) {
    if (!e.ours) continue;
    ++ours, voiced += e.recordings != 0 ? 1 : 0, unsure += e.unsure ? 1 : 0;
  }
  log(Line("samples_found")
          .num("speakers", b.speakers().size())
          .num("recordings", recordings)
          .num("fitting", fitting)
          .num("ours", ours)
          .num("voiced", voiced)
          .num("unsure", unsure));
  for (const ev::SampleBook::Entry& e : b.entries()) {
    if (e.ours && e.recordings == 0) log(Line("samples_none").word("who", e.own ? std::string_view("own") : e.id));
  }
  // The voices that nobody of ours has, by the number that all of one's lines begin with: whose they may be shows there.
  for (const ev::GameSpeaker& g : b.speakers()) {
    const bool taken = std::any_of(b.entries().begin(), b.entries().end(), [&](const ev::SampleBook::Entry& e) {
      return e.ours && std::find(e.keys.begin(), e.keys.end(), g.key) != e.keys.end();
    });
    if (taken) continue;
    log(Line("samples_left").num("key", g.key).num("recordings", g.recordings).num("fitting", g.fitting)
            .num("talks", g.talks.size()).num("bodies", g.rows.size()));
  }
}

// The recording somebody speaks from now, by its length: which one it is, their words and their sound stay out.
void say_made(const ev::SampleBook& b, ev::GameRecording recording) {
  for (const ev::SampleBook::Entry& e : b.entries()) {
    if (!e.sample || e.made != recording || !e.use) continue;
    log(Line("samples_use")
            .word("who", !e.ours ? std::string_view("other") : e.own ? std::string_view("own") : e.id)
            .num("length_ms", e.use->millis)
            .num("pace", ev::pace_of(e.sample->words, e.sample->length_ms))  // letters a second; 0: not known
            .word("by", e.use->player ? "player" : "eldennet"));
  }
}

}  // namespace

void read_samples(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::wstring root = samples_folder(s);
    if (root.empty()) return;
    auto read = std::make_unique<SamplesRead>();
    WholeText list =
        read_whole(root + L"\\chosen.json", root + L"\\chosen.old.json", kKeptMax, &ev::SampleBook::is_kept);
    if (list.aside) log(Line("samples_list").flag("aside", true), LogLevel::Warn);
    read->held = list.held;
    read->kept = std::move(list.text);
    WIN32_FIND_DATAW found{};
    if (HANDLE h = list.held ? INVALID_HANDLE_VALUE : FindFirstFileW((root + L"\\*.wav").c_str(), &found);
        h != INVALID_HANDLE_VALUE) {
      do {
        if ((found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) continue;
        const std::wstring name = found.cFileName;
        const std::wstring stem = name.substr(0, name.size() - 4);
        const std::string id = utf8_of(stem);
        if (id.empty() || wide_id(id) != stem) continue;
        std::optional<std::string> wav = read_text(root + L"\\" + name, ev::kSampleMaxBytes);
        if (!wav) continue;
        read->files.push_back({id, std::move(*wav), read_text(root + L"\\" + stem + L".txt", kWordsMax).value_or("")});
      } while (read->files.size() < kFilesMost && FindNextFileW(h, &found) != FALSE);
      FindClose(h);
    }
    log(Line("samples_read").num("files", read->files.size()).flag("kept", !read->kept.empty())
            .flag("held", read->held));
    const std::unique_ptr<SamplesRead> older(s.samples_next.exchange(read.release(), std::memory_order_acq_rel));
    SetEvent(s.wake);
  });
}

void write_samples(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    std::unique_ptr<SamplesOut> out(s.samples_out.exchange(nullptr, std::memory_order_acq_rel));
    if (!out) return;
    if (out->again) return read_samples(s);
    const std::wstring root = samples_folder(s);
    if (root.empty() || !make_dirs(root)) return;
    std::uint32_t wrote = 0, gone = 0, failed = 0;
    for (const ev::SampleBook::File& f : out->files) {
      const std::wstring id = wide_id(f.id);
      if (id.empty()) continue;
      const std::wstring base = root + L"\\" + id;
      if (f.wav.empty()) {
        DeleteFileW((base + L".wav").c_str());
        DeleteFileW((base + L".txt").c_str());
        ++gone;
        continue;
      }
      ++(write_text(base + L".txt", f.words) && write_text(base + L".wav", f.wav) ? wrote : failed);
    }
    const bool unkept = out->kept && !write_text(root + L"\\chosen.json", *out->kept);
    if (unkept) ++failed;
    // A list that can't be written is said once, however often it is tried.
    if (!unkept || !out->failed) {
      log(Line("samples_kept").num("wrote", wrote).num("gone", gone).num("failed", failed),
          failed != 0 ? LogLevel::Warn : LogLevel::Debug);
    }
    if (unkept) {
      // The player's choices are in it: tried again when this thread next wakes, unless a newer one waits by then.
      out->files.clear();
      out->failed = true;
      SamplesOut* none = nullptr;
      if (s.samples_out.compare_exchange_strong(none, out.get(), std::memory_order_acq_rel)) (void)out.release();
    }
  });
}

void samples_people(const std::vector<ev::SamplePerson>& people) { run().book.people(people); }

bool samples_tick(Shell& s, en::core::Core& core, const SamplesWanted& wanted, std::uint64_t now) {
  SampleRun& r = run();
  ev::SampleBook& b = r.book;
  std::unique_ptr<SamplesRead> read{s.samples_next.exchange(nullptr, std::memory_order_acq_rel)};
  if (read && read->held) {
    r.again_at = now + r.again_ms;
    r.again_ms = std::min(r.again_ms * 2, kHeldMostMs);
  } else if (read && !r.read) {
    // Another version of EldenNet may find more in the same game: its list is read anew, and the choices stay.
    b.read_kept(read->kept, s.build_key + "/" + std::string(kVersionLabel));
    for (const ev::SampleBook::File& f : read->files) b.read_sample(f.id, f.wav, f.words);
    r.read = true;
  }
  if (!r.read) {
    if (r.again_at != 0 && now >= r.again_at && s.samples_out.load(std::memory_order_acquire) == nullptr) {
      r.again_at = 0;
      auto ask = std::make_unique<SamplesOut>();
      ask->again = true;
      s.samples_out.store(ask.release(), std::memory_order_release);
      if (s.watch_wake != nullptr) SetEvent(s.watch_wake);
    }
    return false;
  }
  b.allow(wanted.own);

  using en::shell::Recordings;
  Recordings& reader = recordings(s);
  if (std::exchange(r.again, false)) {
    reader.again();
    r.rest_until = 0;
  }
  std::vector<Recordings::Heard> heard;  // taken only while an answer is owed here: else it is somebody else's
  if (r.asked) heard = reader.take_heard();
  for (Recordings::Heard& h : heard) {
    if (h.ref != r.asked) continue;
    r.asked.reset();
    if (const auto* word = std::get_if<std::string_view>(&h.what)) {
      if (r.ask.what == Ask::What::Sound && *word == "none") {
        b.told_sound(r.ask.recording, std::nullopt);
      } else {
        b.failed();
        r.rest_until = now + kRestMs;
      }
    } else if (const auto* who = std::get_if<en::shell::Speakers>(&h.what)) {
      std::vector<ev::GameSpeaker> all;
      for (const en::shell::Speaker& p : who->all) {
        all.push_back({p.key, {p.rows.begin(), p.rows.end()}, p.recordings, p.fitting, {p.talks.begin(), p.talks.end()}});
      }
      b.told_who(std::move(all));
      say_found(b);
    } else if (const auto* says = std::get_if<en::shell::Sayings>(&h.what)) {
      std::vector<ev::GameLine> lines;
      for (const en::shell::Saying& x : says->all) {
        lines.push_back({{static_cast<std::uint32_t>(x.recording.voice), x.recording.which},
                         x.millis,
                         x.sure,
                         x.words,
                         {x.rows.begin(), x.rows.end()}});
      }
      b.told_lines(says->key, std::move(lines));
    } else if (const auto* sound = std::get_if<en::shell::Sound>(&h.what)) {
      b.told_sound(r.ask.recording, sound_of(*sound));
      say_made(b, r.ask.recording);
    }
  }
  if (!r.asked && now >= r.rest_until) {
    std::vector<std::string> beside;
    if (wanted.server && wanted.own) {
      for (const auto& [id, dead] : core.present()) {
        if (!dead) beside.push_back(id);
      }
    }
    if (const std::optional<Ask> ask = b.next(wanted.server, wanted.page, beside)) {
      const auto when = ask->soon ? Recordings::When::Soon : Recordings::When::Idle;
      r.ask = *ask;
      switch (ask->what) {
        case Ask::What::Who:
          r.asked = reader.who(when);
          break;
        case Ask::What::Lines:
          r.asked = reader.says(ask->key, when);
          break;
        case Ask::What::Sound:
          r.asked = reader.sound({static_cast<std::int32_t>(ask->recording.voice), ask->recording.which}, when);
          break;
      }
    }
  }

  // The names of those EldenNet doesn't speak for, as the running game has them; each is asked for once and kept.
  if (wanted.page && b.who() == ev::SampleBook::Who::Here) {
    for (const std::uint32_t row : b.nameless(kNamesAtOnce)) {
      core.want_row_name(row);
      if (core.names().settled(row)) b.told_name(row, core.names().of_row(row));
    }
  }

  std::vector<ev::SampleBook::File> files = b.take_files();
  std::optional<std::string> kept = b.take_kept();
  if (!files.empty() || kept) {
    if (!r.out) r.out = std::make_unique<SamplesOut>();
    for (ev::SampleBook::File& f : files) {
      std::erase_if(r.out->files, [&](const auto& x) { return x.id == f.id; });
      r.out->files.push_back(std::move(f));
    }
    if (kept) r.out->kept = std::move(kept);
  }
  if (r.out && s.samples_out.load(std::memory_order_acquire) == nullptr) {
    s.samples_out.store(r.out.release(), std::memory_order_release);
    if (s.watch_wake != nullptr) SetEvent(s.watch_wake);
  }

  return std::exchange(r.given, b.samples_change()) != b.samples_change();
}

std::map<std::string, std::shared_ptr<const ev::Sample>, std::less<>> samples_now() { return run().book.samples(); }

bool samples_said(std::string_view sample, bool ran) { return run().book.said(sample, ran); }

std::optional<ev::Sound> samples_heard() { return run().book.take_heard(); }

const ov::SampleFacts& samples_facts(const SamplesWanted& wanted, const std::vector<std::string>& own_files) {
  SampleRun& r = run();
  const ev::SampleBook& b = r.book;
  ov::SampleFacts& f = r.facts;
  using Who = ev::SampleBook::Who;
  using Reader = ov::SampleFacts::Reader;
  const ev::OwnVoices& own = own_voices();
  const std::uint64_t mark =
      (b.change() + own.change() + put_in_change()) * 8 + (wanted.own ? 1 : 0) + (wanted.server ? 2 : 0) + own_files.size() * 1024;
  if (mark == r.shown) return f;
  r.shown = mark;
  f.reader = b.who() == Who::NotAsked ? Reader::Waiting
             : b.who() == Who::Asked  ? Reader::Reading
             : b.who() == Who::Here   ? Reader::Here
                                      : Reader::None;
  f.on = wanted.own;
  f.server = wanted.server;
  f.people.clear();
  // What the player gave somebody here goes before all else.
  const auto given = [&](ov::SampleFacts::Person& p) {
    const ev::OwnVoices::Person* const o = own.person(p.id);
    if (o == nullptr) return;
    const ev::OwnVoices::File* const x = own.file(o->use);
    p.file = x != nullptr ? x->number : 0;
    if (x != nullptr && o->on) {
      p.choice = ov::SampleFacts::Choice::File;
      p.unread = x->unread;
      if (x->unread) return;  // they speak as without it
      const ev::Stretch at = x->parts[x->part].at;
      p.use_ms = at.to_ms - at.from_ms;
      p.ready = x->sample != nullptr;
    } else if (!o->like.empty()) {
      p.choice = ov::SampleFacts::Choice::Other;
      p.other = o->like;
    }
  };
  ov::SampleFacts::Person you;
  you.id = ov::kVoiceYou;
  you.name = "You";
  you.ours = true;
  given(you);
  f.people.push_back(std::move(you));
  for (const ev::SampleBook::Entry& e : b.entries()) {
    ov::SampleFacts::Person p;
    p.id = e.id;
    p.name = e.name;
    p.also = e.also;
    p.ours = e.ours;
    p.unsure = e.unsure;
    p.number = e.keys.empty() ? 0 : e.keys.front();
    p.recordings = e.recordings;
    if (e.use) {
      p.use_ms = e.use->millis;
      p.picked = e.use->player;
      p.choice = p.picked ? ov::SampleFacts::Choice::Player : ov::SampleFacts::Choice::EldenNet;
      p.ready = e.sample != nullptr && e.made == e.use->recording;
    } else if (e.ours && e.sample) {  // chosen by the former rule: it speaks until the new choice has come
      p.use_ms = e.sample->length_ms;
      p.choice = ov::SampleFacts::Choice::EldenNet;
      p.ready = true;
    }
    p.own_file = std::find(own_files.begin(), own_files.end(), e.id) != own_files.end();
    given(p);
    f.people.push_back(std::move(p));
  }
  f.open = b.opened();
  f.from_folder = put_in_words();
  f.lines.clear();
  f.files.clear();
  for (const ev::OwnVoices::File& x : own.files()) {
    const ev::OwnVoices::Part& q = x.parts[x.part];
    f.files.push_back({x.number, x.name, x.length_ms, q.at.from_ms, q.at.to_ms, x.part,
                       static_cast<std::uint32_t>(x.parts.size()), q.words, x.unread});
  }
  const std::vector<ev::GameLine>* lines = f.open.empty() ? nullptr : b.lines(f.open);
  const ev::SampleBook::Entry* shown = f.open.empty() ? nullptr : b.entry(f.open);
  f.lines_there = lines != nullptr || f.open == ov::kVoiceYou || (shown != nullptr && shown->keys.empty());  // the game has none of theirs
  if (lines != nullptr) {
    for (const ev::GameLine& l : *lines) {
      const bool in_use = shown != nullptr && shown->use && shown->use->recording == l.recording;
      f.lines.push_back({l.recording.voice, l.recording.which, l.millis, in_use, l.words});
    }
  }
  f.hearing = b.hearing();
  ++f.change;
  return f;
}

void samples_asked(ov::Space& space) {
  ev::SampleBook& b = run().book;
  b.open(space.sample_person());
  ev::OwnVoices& own = own_voices();
  using What = ov::SampleRequest::What;
  for (const ov::SampleRequest& q : space.take_sample_requests()) {
    const ev::GameRecording recording{q.voice, q.which};
    switch (q.what) {
      case What::Hear:
        if (q.file != 0) {
          (void)own.hear(q.file);
        } else {
          b.hear(recording);
        }
        break;
      case What::Use:
        (void)own.none(q.person);
        b.choose(q.person, recording);
        break;
      case What::Back:
        (void)own.none(q.person);
        b.choose_own(q.person);
        break;
      case What::Choose:
        (void)own.choose(q.person, q.file);
        break;
      case What::Turn:
        (void)own.turn(q.person, q.on);
        break;
      case What::TakeOff:
        (void)own.take_off(q.person);
        break;
      case What::Part:
        (void)own.next_part(q.file);
        break;
      case What::Remove:
        (void)own.remove(q.file);
        break;
      case What::Like:
        (void)own.like(q.person, q.text);
        break;
      case What::Words:
        if (const ev::OwnVoices::Person* const p = own.person(q.person)) (void)own.say(p->use, q.text);
        break;
      case What::Again:
        b.look_again();
        run().again = true;
        break;
    }
  }
}

}  // namespace eldennet
