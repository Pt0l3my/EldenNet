// The spoken voices in the game (O260; SN09 §7.1 V4): what the player set, the recordings T10 read, the core's orders
// taken to en-voice and how the sentences stand told back, and Voice › Text-to-speech's facts. All of it on T6, but for
// the recordings' reading; the speech server's and the sound device's threads are en-voice's own, and start once the
// player has turned voices on or tried them.
//
// The log has numbers and the faults' names alone: never a sentence, an address or a file's name.
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dll.hpp"
#include "en/core/core.hpp"
#include "en/llm/transport.hpp"
#include "en/overlay/voice.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/report.hpp"
#include "en/voice/recordings.hpp"
#include "en/voice/voices.hpp"

namespace eldennet {

struct VoicesRead {
  std::vector<en::voice::Recording> files;
  std::vector<en::voice::Said> names;
};

namespace {

namespace ev = en::voice;
namespace ov = en::overlay;
using en::shell::Line;
using en::shell::LogLevel;

static_assert(static_cast<int>(ov::VoiceTrouble::TakesNoSample) == static_cast<int>(ev::Fault::TakesNoSample));
static_assert(static_cast<int>(ov::VoiceFile::Is::Unread) == static_cast<int>(ev::Recording::Is::Unread));

constexpr std::size_t kWordsMax = 4096;                  // a recording's words
constexpr std::size_t kNamesMax = 64 * 1024;             // names.txt
constexpr std::size_t kAllMax = std::size_t{256} << 20;  // of all recordings together

// T6's, made once and kept for the process (R14).
struct VoiceRun {
  std::unique_ptr<ev::Voices> voices;  // null until the player turns voices on or tries them
  en::shell::VoiceSettings settings;
  ev::ServerAddress address;
  std::unique_ptr<VoicesRead> read;
  ev::Given given;
  std::vector<ev::Person> people;
  std::uint64_t content = 0;  // the load `people` are of
  bool changed = true;        // what the voices were last given is no longer so
  bool tell = true;           // the core has not heard how they stand
  bool resting = false;
  ev::OutputState output = ev::OutputState::Idle;
  std::vector<std::uint32_t> took;  // the last few sentences' times
  ov::VoiceFacts facts;
};
VoiceRun* g_voice = nullptr;

VoiceRun& run_of(Shell& s) {
  if (g_voice == nullptr) {
    g_voice = new VoiceRun();
    g_voice->settings = s.settings.voice;
    g_voice->address = ev::check_server(g_voice->settings.server);
  }
  return *g_voice;
}

ov::VoiceTrouble trouble_of(ev::Fault f) noexcept { return static_cast<ov::VoiceTrouble>(f); }

void people_of(VoiceRun& v, const Shell& s, const en::core::Core& core) {
  if (v.content == s.content_view.revision) return;
  v.content = s.content_view.revision;
  v.people.clear();
  const en::core::Directory& d = core.directory();
  for (std::size_t i = 0; i < d.size(); ++i) {
    v.people.push_back({d.persona(i).id, d.persona(i).display_name_fallback});
  }
  v.changed = true;
}

void give(Shell& s, VoiceRun& v) {
  v.given = v.read ? ev::give(v.read->files, v.people) : ev::Given{};
  ov::VoiceFacts& f = v.facts;
  f.on = v.settings.on;
  f.address = !v.address.base.empty()     ? ov::VoiceFacts::Address::Good
              : v.settings.server.empty() ? ov::VoiceFacts::Address::None
                                          : ov::VoiceFacts::Address::Elsewhere;
  f.own = v.given.samples.size();
  f.everyone = v.given.everyone != nullptr || !v.settings.everyone.empty();
  f.names = v.read ? v.read->names.size() : 0;
  f.files.clear();
  for (std::size_t i = 0; v.read && i < v.read->files.size(); ++i) {
    const ev::Recording& r = v.read->files[i];
    ov::VoiceFile file;
    file.name = r.name;
    file.is = static_cast<ov::VoiceFile::Is>(r.is);
    file.seconds = r.seconds;
    file.words = r.words;
    const std::string& whose = v.given.whose[i];
    file.everyone = whose == ev::kEveryone;
    for (const ev::Person& p : v.people) {
      if (p.id == whose) file.whose = p.name.empty() ? p.id : p.name;
    }
    if (file.everyone) file.whose = std::string(ev::kEveryone);
    const auto used = v.given.samples.find(whose);
    file.twice = r.sample && (file.everyone ? v.given.everyone != r.sample
                                            : used != v.given.samples.end() && used->second != r.sample);
    f.files.push_back(std::move(file));
  }
  f.trouble = ov::VoiceTrouble::None;  // of the former settings
  v.took.clear();
  f.usual_ms = 0;

  if (!v.voices && v.settings.on && !v.address.base.empty()) {
    v.voices = std::make_unique<ev::Voices>(en::llm::make_default_transport_factory());
    HANDLE wake = s.wake;
    v.voices->set_notify([wake] { SetEvent(wake); });
  }
  if (!v.voices) return;
  ev::Cast cast;
  cast.on = v.settings.on;
  cast.server.base = v.address.base;
  cast.server.model = v.settings.model;
  cast.volume = static_cast<double>(v.settings.volume) / 100.0;
  cast.samples = v.given.samples;
  cast.everyone = v.given.everyone;
  cast.everyone_voice = v.settings.everyone;
  for (const ev::Person& p : v.people) cast.people.push_back(p.id);
  if (v.read) cast.names = v.read->names;
  v.voices->use(std::move(cast));
  v.tell = true;
  log(Line("voices")
          .flag("on", v.settings.on)
          .flag("server", !v.address.base.empty())
          .num("own", f.own)
          .flag("everyone", f.everyone)
          .num("files", f.files.size())
          .num("names", f.names));
}

void notes(VoiceRun& v) {
  for (const ev::SpeechNote& n : v.voices->notes()) {
    if (n.fault == ev::Fault::None) {
      log(Line("voice_line").num("took_ms", n.took_ms).num("length_ms", n.length_ms).num("letters", n.letters));
      v.took.push_back(n.took_ms);
      if (v.took.size() > 9) v.took.erase(v.took.begin());
      std::vector<std::uint32_t> sorted = v.took;
      std::sort(sorted.begin(), sorted.end());
      v.facts.usual_ms = sorted[sorted.size() / 2];
      ++v.facts.made;
      v.facts.trouble = ov::VoiceTrouble::None;
    } else {
      log(Line("voice_line")
              .word("failed", ev::fault_name(n.fault))
              .num("status", static_cast<std::uint64_t>(std::max(n.status, 0)))
              .num("took_ms", n.took_ms)
              .num("letters", n.letters),
          LogLevel::Warn);
      v.facts.trouble = trouble_of(n.fault);
    }
  }
  if (const bool rests = v.voices->resting(); rests != v.resting) {
    v.resting = rests;
    log(Line("voices").flag("resting", rests), rests ? LogLevel::Warn : LogLevel::Info);
  }
  v.facts.resting = v.resting;
  if (const ev::OutputState now = v.voices->output().state(); now != v.output) {
    v.output = now;
    log(Line("voice_output")
            .word("state", ev::output_state_name(now))
            .num("opened", v.voices->output().opened())
            .num("refusal", v.voices->output().refusal()),
        now == ev::OutputState::NoDevice ? LogLevel::Warn : LogLevel::Info);
  }
  v.facts.no_device = v.output == ev::OutputState::NoDevice || v.output == ev::OutputState::Off;
  const ev::Trial& t = v.voices->trial();
  v.facts.tried = static_cast<ov::VoiceFacts::Try>(t.at);
  v.facts.try_trouble = trouble_of(t.note.fault);
  v.facts.try_took_ms = t.note.took_ms;
  v.facts.try_length_ms = t.note.length_ms;
}

// The listener stands where the Tarnished stands, and hears as the camera looks: a character beside them is as loud
// from every side of the camera.
void place(ev::Voices& voices, const en::proto::WorldSnapshot& w) {
  if (!w.player) return;
  ev::Ear ear;
  ear.at = w.player->pos;
  if (w.camera) ear.right = {w.camera->view[0], w.camera->view[1], w.camera->view[2]};
  voices.place(ear, [&](en::proto::ChrHandle h) -> std::optional<std::array<float, 3>> {
    for (const en::proto::Chr& c : w.chars) {
      if (c.handle == h) return c.pos;
    }
    return std::nullopt;
  });
}

}  // namespace

std::wstring voices_folder(const Shell& s) {
  return s.paths.data.empty() ? std::wstring() : s.paths.data + L"\\voices";
}

void read_voices(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    const std::wstring root = voices_folder(s);
    if (root.empty()) return;
    auto read = std::make_unique<VoicesRead>();
    const std::uint64_t at = since_ms();
    std::vector<std::pair<std::wstring, std::uint64_t>> names;
    WIN32_FIND_DATAW found{};
    if (HANDLE h = FindFirstFileW((root + L"\\*.wav").c_str(), &found); h != INVALID_HANDLE_VALUE) {
      do {
        if ((found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) continue;
        names.emplace_back(found.cFileName, (std::uint64_t{found.nFileSizeHigh} << 32) | found.nFileSizeLow);
      } while (names.size() < ev::kRecordingsMost && FindNextFileW(h, &found) != FALSE);
      FindClose(h);
    }
    std::sort(names.begin(), names.end());
    std::size_t all = 0;
    for (const auto& [name, size] : names) {
      const std::wstring stem = name.substr(0, name.size() - 4);
      ev::Recording r;
      r.name = utf8_of(stem);
      r.is = size > ev::kSampleMaxBytes ? ev::Recording::Is::TooLarge : ev::Recording::Is::Unread;
      if (size <= ev::kSampleMaxBytes && all + size <= kAllMax) {
        if (const std::optional<std::string> wav = read_text(root + L"\\" + name, ev::kSampleMaxBytes)) {
          const std::optional<std::string> words = read_text(root + L"\\" + stem + L".txt", kWordsMax);
          r = ev::judge_recording(r.name, *wav, words ? std::string_view(*words) : std::string_view());
          if (r.sample) all += wav->size();
        }
      }
      read->files.push_back(std::move(r));
    }
    if (const std::optional<std::string> t = read_text(root + L"\\names.txt", kNamesMax)) read->names = ev::read_names(*t);
    const auto good =
        std::count_if(read->files.begin(), read->files.end(), [](const auto& r) { return r.sample != nullptr; });
    log(Line("voice_files")
            .num("files", read->files.size())
            .num("good", static_cast<std::uint64_t>(good))
            .num("ms", since_ms() - at));
    const std::unique_ptr<VoicesRead> older(s.voices_next.exchange(read.release(), std::memory_order_acq_rel));
    SetEvent(s.wake);
  });
}

bool voice_change(Shell& s, const en::shell::SettingsEdit& e) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    VoiceRun& v = run_of(s);
    en::shell::VoiceSettings now = v.settings;
    if (!en::shell::voice_edit(now, e)) return false;
    if (now == v.settings) return true;
    const bool volume_alone = [&] {
      en::shell::VoiceSettings same = v.settings;
      same.volume = now.volume;
      return same == now;
    }();
    v.settings = std::move(now);
    if (volume_alone) {
      if (v.voices) v.voices->volume(static_cast<double>(v.settings.volume) / 100.0);
      return true;
    }
    v.address = ev::check_server(v.settings.server);
    v.changed = true;
    return true;
  });
}

void voice_orders(Shell& s, const std::vector<en::proto::SpeechOrder>& orders) noexcept {
  if (orders.empty()) return;
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    VoiceRun& v = run_of(s);
    if (v.voices) v.voices->take(orders);
  });
}

void voice_core_gone(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    VoiceRun& v = run_of(s);
    if (v.voices) v.voices->forget_all();
    v.tell = true;
  });
}

const en::proto::SpeechNow* voice_tick(Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* latest,
                                       std::uint64_t now) noexcept {
  return en::proto::ffi_guard(
      en::proto::Component::DllMain, static_cast<const en::proto::SpeechNow*>(nullptr),
      [&]() -> const en::proto::SpeechNow* {
        VoiceRun& v = run_of(s);
        if (std::unique_ptr<VoicesRead> read{s.voices_next.exchange(nullptr, std::memory_order_acq_rel)}) {
          v.read = std::move(read);
          v.changed = true;
        }
        people_of(v, s, core);
        if (std::exchange(v.changed, false)) give(s, v);
        if (!v.voices) return nullptr;
        if (latest != nullptr) place(*v.voices, *latest);
        const bool moved = v.voices->poll(now);
        notes(v);
        return moved || std::exchange(v.tell, false) ? &v.voices->now() : nullptr;
      });
}

void voice_try(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    VoiceRun& v = run_of(s);
    if (v.address.base.empty()) return;
    if (!v.voices) {  // with voices off: made for the try, and nobody else speaks through it
      v.voices = std::make_unique<ev::Voices>(en::llm::make_default_transport_factory());
      HANDLE wake = s.wake;
      v.voices->set_notify([wake] { SetEvent(wake); });
      give(s, v);
    }
    v.voices->try_it(ov::kVoiceSays);
    notes(v);
  });
}

const char* voice_word(Shell& s, std::string_view persona) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, "unknown", [&]() -> const char* {
    const VoiceRun& v = run_of(s);
    if (!v.settings.on) return "off";
    if (v.address.base.empty()) return v.settings.server.empty() ? "no_server" : "server_too_far";
    if (!v.voices) return "not_begun";
    const std::vector<std::string>& voiced = v.voices->now().voiced;
    if (std::find(voiced.begin(), voiced.end(), persona) != voiced.end()) {
      return v.settings.volume == 0 ? "volume_0" : "asked";
    }
    return v.resting ? "server_rests" : "no_recording";
  });
}

std::string voice_own_host(Shell& s) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, std::string(), [&] {
    const VoiceRun& v = run_of(s);
    return v.address.base.empty() ? std::string() : en::shell::report_host(v.address.base);
  });
}

const en::overlay::VoiceFacts* voice_facts(Shell& s) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, static_cast<const en::overlay::VoiceFacts*>(nullptr),
                              [&]() -> const en::overlay::VoiceFacts* { return &run_of(s).facts; });
}

}  // namespace eldennet
