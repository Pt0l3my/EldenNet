#include "en/voice/client.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <functional>
#include <map>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

#include "en/llm/sse.hpp"
#include "en/proto/base64.hpp"
#include "en/proto/base_url.hpp"
#include "en/proto/blake3.hpp"
#include "en/proto/json.hpp"
#include "en/voice/recordings.hpp"

namespace en::voice {
namespace {

using nlohmann::json;
using std::chrono::milliseconds;

constexpr std::size_t kTextMost = std::size_t{4} << 20;    // a page's description of itself
constexpr std::size_t kSoundMost = std::size_t{24} << 20;  // a minute of two channels of floats
constexpr std::size_t kEventMost = std::size_t{1} << 20;
constexpr milliseconds kLook{20};        // between two looks at `stop`
constexpr milliseconds kAskShort{6000};  // for what a server says of itself
constexpr milliseconds kSaidAtOnce{2000};  // a refusal within it has nothing to do with the sentence
constexpr std::string_view kFunction = "/generate_audio";
constexpr std::string_view kBarePrefix = "/gradio_api";  // where SkyrimNet looks for it
// Where the page's function takes the words, their language, the sample and the sample's second form (WHY§1874).
constexpr std::size_t kPageText = 1, kPageLanguage = 2, kPageSample = 3, kPageStored = 4, kPageFields = 27;

constexpr std::array kWays{SampleWay::VoiceRef, SampleWay::RefAudio, SampleWay::References};

bool same_text(std::string_view a, std::string_view b) noexcept {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
           return low(x) == low(y);
         });
}

Fault fault_of(int status) noexcept {
  if (status >= 200 && status < 300) return Fault::None;
  switch (status) {
    case 0: return Fault::NoConnection;
    case 401:
    case 403: return Fault::Refused;
    case 404:
    case 405: return Fault::NotFound;
    case 408: return Fault::TimedOut;
    case 413: return Fault::TooLarge;
    case 429:
    case 503: return Fault::Busy;
    default: return status >= 500 ? Fault::Server : Fault::BadRequest;
  }
}

Reply failed(Fault fault, int status = 0) {
  Reply out;
  out.fault = fault;
  out.status = status;
  return out;
}

struct Got {
  Fault fault = Fault::NoConnection;
  int status = 0;
  std::vector<llm::HttpHeader> headers;
  std::string body;

  [[nodiscard]] std::string_view header(std::string_view name) const noexcept {
    for (const llm::HttpHeader& h : headers) {
      if (same_text(h.name, name)) return h.value;
    }
    return {};
  }
  // The body as JSON; discarded when it is none.
  [[nodiscard]] json object() const {
    return proto::parse_json(body, proto::JsonLimits{.max_bytes = kTextMost, .max_depth = 32}).value;
  }
};

// A path in a URL: letters, digits and a few marks as they are, every other byte by its number.
std::string in_url(std::string_view path) {
  static constexpr std::string_view kHex = "0123456789ABCDEF";
  std::string out;
  for (const char c : path) {
    const auto b = static_cast<unsigned char>(c);
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                       std::string_view("/:._-~").find(c) != std::string_view::npos;
    if (plain) {
      out += c;
    } else {
      out += '%', out += kHex[b >> 4], out += kHex[b & 15u];
    }
  }
  return out;
}

// Whether a page's own word for a path or an event is one: nothing in it may lead a request elsewhere.
bool plain_name(std::string_view s, std::size_t most, std::string_view also) noexcept {
  return s.size() <= most && std::all_of(s.begin(), s.end(), [&](char c) {
           return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
                  also.find(c) != std::string_view::npos;
         });
}

std::string words_of(const json& v) { return v.is_string() ? v.get<std::string>() : std::string(); }

}  // namespace

std::string_view fault_name(Fault f) noexcept {
  switch (f) {
    case Fault::None: return "none";
    case Fault::Stopped: return "stopped";
    case Fault::Address: return "address";
    case Fault::NoConnection: return "no_connection";
    case Fault::TimedOut: return "timed_out";
    case Fault::Busy: return "busy";
    case Fault::Refused: return "refused";
    case Fault::NotFound: return "not_found";
    case Fault::BadRequest: return "bad_request";
    case Fault::Server: return "server";
    case Fault::NoSound: return "no_sound";
    case Fault::TooLarge: return "too_large";
    case Fault::NeedsSample: return "needs_sample";
    case Fault::TakesNoSample: return "takes_no_sample";
  }
  return "none";
}

std::string_view door_name(Door d) noexcept {
  return d == Door::Speech ? "speech" : d == Door::Page ? "page" : "find";
}

std::string_view sample_way_name(SampleWay w) noexcept {
  switch (w) {
    case SampleWay::Find: return "find";
    case SampleWay::None: return "none";
    case SampleWay::VoiceRef: return "voice_ref";
    case SampleWay::RefAudio: return "ref_audio";
    case SampleWay::References: return "references";
  }
  return "find";
}

ServerAddress check_server(std::string_view typed) {
  while (!typed.empty() && (typed.front() == ' ' || typed.front() == '\t')) typed.remove_prefix(1);
  while (!typed.empty() && (typed.back() == ' ' || typed.back() == '\t' || typed.back() == '/')) typed.remove_suffix(1);
  std::string url(typed);
  if (url.empty()) return {};
  if (url.find("://") == std::string::npos) url.insert(0, "http://");
  // A server that listens on every address of its PC says so by zeros, which is no address to call: this PC is.
  if (const std::size_t at = url.find("://0.0.0.0"); at != std::string::npos) url.replace(at + 3, 7, "localhost");
  for (const std::string_view end : {"/audio/speech", "/v1"}) {
    if (url.size() > end.size() && same_text(std::string_view(url).substr(url.size() - end.size()), end)) {
      url.resize(url.size() - end.size());
    }
  }
  const proto::BaseUrl base = proto::check_base_url(url);
  if (base.problem == proto::UrlProblem::PlainRemote) return {{}, true};
  if (base.problem != proto::UrlProblem::None) return {};
  if (!base.loopback && !proto::is_private_host(proto::host_of_url(base.url))) return {{}, true};
  // The model client's rule puts `/v1` to a bare address; here every call names its whole path, a page's having none.
  std::string plain = base.url;
  if (plain.ends_with("/v1")) plain.resize(plain.size() - 3);
  return {std::move(plain), false};
}

std::shared_ptr<const Sample> make_sample(std::string_view wav, std::string_view words, bool from_game) {
  if (wav.size() > kSampleMaxBytes) return nullptr;
  const std::optional<Sound> sound = read_wav(wav);
  if (!sound || sound->seconds() < kSampleMinS || sound->seconds() > kSampleMaxS) return nullptr;
  auto out = std::make_shared<Sample>();
  out->wav = write_wav(*sound);  // one plain form, whatever the file's
  out->words = std::string(words);
  out->length_ms = static_cast<std::uint32_t>(std::lround(sound->seconds() * 1000));
  out->from_game = from_game;
  const auto digits = [](std::string_view a, std::string_view b) {
    proto::Blake3 hash;
    hash.update(a);
    hash.update(b);
    static constexpr std::string_view kHex = "0123456789abcdef";
    const proto::Blake3::Digest d = hash.finish();
    std::string s;
    for (std::size_t i = 0; i < 8; ++i) s += kHex[d[i] >> 4], s += kHex[d[i] & 15u];
    return s;
  };
  out->id = digits(out->wav, out->words);
  out->sound = digits(out->wav, {});
  return out;
}

struct Client::Impl {
  Server server;
  std::shared_ptr<llm::TransportFactory> transport;
  std::shared_ptr<llm::Clock> clock;
  const std::atomic<bool>* stop = nullptr;

  Door door = Door::Find;
  SampleWay way = SampleWay::Find;
  std::string model;                           // the first the server names
  bool model_asked = false;
  std::string prefix;                          // the page's
  json fields;                                 // the page's function: each field's default
  std::map<std::string, std::string> uploads;  // whose sample and its sound, and where the page keeps it

  [[nodiscard]] llm::TimePoint in(milliseconds t) const { return clock->now() + t; }

  // One exchange, whole; `enough` ends it early once the body holds what is wanted.
  Got exchange(std::string method, const std::string& path, std::string body, std::string_view kind, llm::TimePoint until,
               std::size_t most, const std::function<bool(std::string_view)>& enough = {}) {
    Got got;
    llm::HttpRequest request;
    request.method = std::move(method);
    request.url = server.base + path;
    request.body = std::move(body);
    request.connect_timeout = server.connect;
    if (!kind.empty()) request.headers.push_back({"Content-Type", std::string(kind)});
    const std::unique_ptr<llm::Transport> wire = transport->open();
    const int id = wire->start(request);
    std::vector<llm::TransportEvent> events;
    const auto end = [&](Fault f) {
      wire->cancel(id);
      got.fault = f;
      return got;
    };
    for (;;) {
      if (stop != nullptr && stop->load(std::memory_order_relaxed)) return end(Fault::Stopped);
      if (clock->now() >= until) return end(Fault::TimedOut);
      events.clear();
      wire->wait(kLook, events);
      for (llm::TransportEvent& e : events) {
        switch (e.kind) {
          case llm::TransportEventKind::Head:
            got.status = e.status;
            got.headers = std::move(e.headers);
            break;
          case llm::TransportEventKind::Data:
            if (got.body.size() + e.data.size() > most) return end(Fault::TooLarge);
            got.body += e.data;
            if (enough && enough(e.data)) return end(fault_of(got.status));
            break;
          case llm::TransportEventKind::Done:
            got.fault = fault_of(got.status);
            return got;
          case llm::TransportEventKind::Failed:
            got.fault = got.status == 0 ? Fault::NoConnection : Fault::Server;
            return got;
        }
      }
    }
  }

  Got get(const std::string& path, llm::TimePoint until, std::size_t most = kTextMost) {
    return exchange("GET", path, {}, {}, until, most);
  }
  Got post(const std::string& path, const json& body, llm::TimePoint until, std::size_t most) {
    return exchange("POST", path, body.dump(-1, ' ', false, json::error_handler_t::replace), "application/json", until,
                    most);
  }

  // What answers at the address. A page says what it is under /config; whoever has none is asked for speech outright.
  Fault find_door(llm::TimePoint until) {
    if (server.door == Door::Speech) {
      door = Door::Speech;
      return Fault::None;
    }
    const llm::TimePoint soon = std::min(until, in(kAskShort));
    const Got config = get("/config", soon);
    if (config.status == 0) return config.fault;
    if (config.fault == Fault::Stopped || config.fault == Fault::TimedOut) return config.fault;
    if (const json c = config.object(); config.fault == Fault::None && c.is_object()) {
      const std::string said = c.contains("api_prefix") ? words_of(c["api_prefix"]) : std::string();
      // Without its first slash it would run on from the address, and name another port or another PC.
      if ((said.empty() || said.starts_with('/')) && plain_name(said, 40, "/")) {
        const Got info = get(said + "/info", soon);
        if (info.fault == Fault::Stopped || info.fault == Fault::TimedOut) return info.fault;
        const json i = info.object();
        const json::json_pointer at("/named_endpoints/~1generate_audio/parameters");
        if (info.fault == Fault::None && i.is_object() && i.contains(at) && i[at].is_array() &&
            i[at].size() >= kPageFields) {
          prefix = said;
          fields = json::array();
          for (const json& p : i[at]) {
            fields.push_back(p.is_object() && p.contains("parameter_default") ? p["parameter_default"] : json());
          }
          door = Door::Page;
          return Fault::None;
        }
      }
    }
    // One that has the page's calls and no word of itself (SkyrimNet never asks): it wants a file where one is uploaded,
    // and whoever hasn't the call says that there is none.
    const Got bare = exchange("POST", std::string(kBarePrefix) + "/upload", "----\r\n",
                              "multipart/form-data; boundary=--", soon, kTextMost);
    if (bare.fault == Fault::Stopped || bare.fault == Fault::TimedOut) return bare.fault;
    if (bare.fault == Fault::None || bare.fault == Fault::BadRequest) {
      prefix = kBarePrefix;
      fields = json::array();
      for (std::size_t i = 0; i < kPageFields; ++i) fields.push_back(nullptr);
      door = Door::Page;
      return Fault::None;
    }
    if (server.door == Door::Page) return Fault::NotFound;
    door = Door::Speech;
    return Fault::None;
  }

  // -- the call that most servers know ---------------------------------------------------------------------------------

  json speech_body(const Line& line, llm::TimePoint until) {
    if (server.model.empty() && !model_asked) {
      const Got got = get("/v1/models", std::min(until, in(kAskShort)));
      if (got.status != 0) model_asked = true;
      const json m = got.object();
      if (got.fault == Fault::None && m.is_object() && m.contains("data") && m["data"].is_array()) {
        for (const json& one : m["data"]) {
          if (!one.is_object() || !one.contains("id")) continue;
          if (model = words_of(one["id"]); !model.empty()) break;
        }
      }
    }
    json body = {{"input", line.text}, {"response_format", "wav"}};
    // The name of the call's first model, for a server that has none of its own to name and still wants the field.
    body["model"] = !server.model.empty() ? server.model : !model.empty() ? model : "tts-1";
    if (!line.sample && !line.voice.empty()) body["voice"] = line.voice;
    return body;
  }

  static void with_sample(json& body, SampleWay how, std::string_view wav, const std::string& words) {
    const std::string coded = proto::base64_encode(wav);
    const std::string url = "data:audio/wav;base64," + coded;
    if (how == SampleWay::VoiceRef) {
      body["voice_ref"] = {{"type", "base64"}, {"data", coded}};
      if (!words.empty()) body["reference_text"] = words;
    } else if (how == SampleWay::RefAudio) {
      body["ref_audio"] = url;
      if (!words.empty()) body["ref_text"] = words;
      body["task_type"] = "Base";
    } else if (how == SampleWay::References) {
      json one = {{"audio_path", url}};
      if (!words.empty()) one["text"] = words;
      body["references"] = json::array({std::move(one)});
    }
  }

  static Reply sound_in(const Got& got) {
    Reply out;
    out.fault = got.fault;
    out.status = got.status;
    if (got.fault != Fault::None) return out;
    std::optional<Sound> sound = read_wav(got.body);
    if (!sound) {
      const std::string_view kind = got.header("content-type"), said = got.header("x-audio-sample-rate");
      int rate = 0;
      std::from_chars(said.data(), said.data() + said.size(), rate);
      const bool raw = kind.starts_with("audio/pcm") || kind.starts_with("audio/l16") || kind.starts_with("audio/L16");
      if (rate > 0 || raw) sound = read_pcm(got.body, rate > 0 ? rate : 24000);
    }
    if (sound) {
      out.sound = std::move(*sound);
    } else {
      out.fault = Fault::NoSound;
    }
    return out;
  }

  Reply ask_speech(const json& body, llm::TimePoint until) {
    return sound_in(post("/v1/audio/speech", body, until, kSoundMost));
  }

  Reply speech(const Line& line, llm::TimePoint until) {
    const json plain = speech_body(line, until);
    if (!line.sample) return ask_speech(plain, until);
    const auto with = [&](SampleWay how) {
      json body = plain;
      with_sample(body, how, line.sample->wav, line.sample->words);
      return ask_speech(body, until);
    };
    if (way == SampleWay::None) return failed(Fault::TakesNoSample);
    if (way != SampleWay::Find) return with(way);
    // Which of the known ways the server reads: one that reads a field refuses a sample that is no sound, one that
    // doesn't know it speaks all the same. Whoever refuses all three refuses for some other reason, or reads several:
    // the first that then speaks from the good sample is taken.
    std::vector<SampleWay> read;
    for (const SampleWay how : kWays) {
      json body = plain;
      body["input"] = "Yes.";
      with_sample(body, how, "not a sound at all", "Yes.");
      const Reply r = ask_speech(body, until);
      if (r.fault == Fault::BadRequest || r.fault == Fault::Server) {
        read.push_back(how);
      } else if (r.fault != Fault::None && r.fault != Fault::NoSound) {
        return r;  // nothing learnt: it is busy, gone or stopped
      }
    }
    Reply last = failed(Fault::TakesNoSample);
    for (const SampleWay how : read) {
      last = with(how);
      if (last.fault == Fault::None) way = how;
      if (last.fault != Fault::BadRequest && last.fault != Fault::Server && last.fault != Fault::NoSound) return last;
    }
    if (read.empty()) way = SampleWay::None;
    return last;
  }

  // -- the page of the Higgs servers made for SkyrimNet ----------------------------------------------------------------

  // Two who speak from one recording hand in two that differ, though no ear can tell: a server that keeps voices by
  // name may refuse a voice it knows under another (WHY§2083). The name's own bits go into the lowest bit of one sample
  // in 61, all through it. `wav` is make_sample's: a header of 44 bytes, then 16 bits a sample.
  static std::string own_copy(std::string_view wav, std::string_view called) {
    proto::Blake3 hash;
    hash.update(called);
    const proto::Blake3::Digest d = hash.finish();
    std::string out(wav);
    std::size_t n = 0;
    for (std::size_t at = 44; at + 1 < out.size(); at += 2 * 61, ++n) {
      const unsigned bit = (d[(n / 8) % d.size()] >> (n % 8)) & 1u;
      out[at] = static_cast<char>((static_cast<unsigned char>(out[at]) & 0xFEu) | bit);
    }
    return out;
  }

  Fault upload(const Sample& sample, const std::string& called, llm::TimePoint until, std::string& where) {
    const std::string key = called + '\n' + sample.sound;
    if (const auto it = uploads.find(key); it != uploads.end()) {
      where = it->second;
      return Fault::None;
    }
    // A mark that no sample holds: its own hash, and no sound is made of dashes.
    const std::string mark = "----eldennet" + sample.id;
    std::string body = "--" + mark + "\r\nContent-Disposition: form-data; name=\"files\"; filename=\"" + called +
                       ".wav\"\r\nContent-Type: audio/wav\r\n\r\n" + own_copy(sample.wav, called) + "\r\n--" + mark +
                       "--\r\n";
    const Got got = exchange("POST", prefix + "/upload", std::move(body), "multipart/form-data; boundary=" + mark, until,
                             kTextMost);
    if (got.fault != Fault::None) return got.fault;
    const json paths = got.object();
    if (!paths.is_array() || paths.empty() || words_of(paths[0]).empty()) return Fault::Server;
    where = words_of(paths[0]);
    uploads[key] = where;
    return Fault::None;
  }

  Reply page(const Line& line, llm::TimePoint until) {
    if (!line.sample) return failed(Fault::NeedsSample);
    std::string kept;
    const std::string called = voice_name(line.called.empty() ? std::string_view("EldenNet") : line.called);
    if (const Fault f = upload(*line.sample, called, until, kept); f != Fault::None) return failed(f);
    json data = fields;
    data[kPageText] = line.text;
    data[kPageLanguage] = "en-us";
    data[kPageSample] = {{"path", kept}, {"meta", {{"_type", "gradio.FileData"}}}};
    data[kPageStored] = nullptr;
    const std::string call = prefix + "/call" + std::string(kFunction);
    const Got asked = post(call, json{{"data", std::move(data)}}, until, kTextMost);
    if (asked.fault != Fault::None) return failed(asked.fault, asked.status);
    const json said = asked.object();
    const std::string event = said.is_object() && said.contains("event_id") ? words_of(said["event_id"]) : std::string();
    if (event.empty() || !plain_name(event, 80, "")) return failed(Fault::Server, asked.status);
    llm::SseParser stream(kEventMost);
    std::vector<llm::SseEvent> events;
    const auto ended = [&] {
      return std::any_of(events.begin(), events.end(),
                         [](const llm::SseEvent& e) { return e.type == "complete" || e.type == "error"; });
    };
    const Got told = exchange("GET", call + "/" + event, {}, {}, until, kTextMost, [&](std::string_view piece) {
      return !stream.feed(piece, events) || ended();
    });
    if (told.fault != Fault::None) return failed(told.fault, told.status);
    stream.finish(events);
    for (const llm::SseEvent& e : events) {
      if (e.type == "error") break;
      if (e.type != "complete") continue;
      const json made = proto::parse_json(e.data, proto::JsonLimits{.max_bytes = kEventMost, .max_depth = 32}).value;
      const bool named = made.is_array() && !made.empty() && made[0].is_object() && made[0].contains("path");
      const std::string file = named ? words_of(made[0]["path"]) : std::string();
      if (file.empty()) return failed(Fault::NoSound, told.status);
      return sound_in(get(prefix + "/file=" + in_url(file), until, kSoundMost));
    }
    return failed(Fault::Server, told.status);
  }

  Reply once(const Line& line, llm::TimePoint until) {
    if (door == Door::Find) {
      if (const Fault f = find_door(until); f != Fault::None) return failed(f);
    }
    return door == Door::Page ? page(line, until) : speech(line, until);
  }
};

Client::Client(Server server, std::shared_ptr<llm::TransportFactory> transport, std::shared_ptr<llm::Clock> clock)
    : impl_(std::make_unique<Impl>()) {
  impl_->way = server.sample_way;
  impl_->server = std::move(server);
  impl_->transport = std::move(transport);
  impl_->clock = clock ? std::move(clock) : llm::system_clock();
}

Client::~Client() = default;

Door Client::door() const noexcept { return impl_->door; }
SampleWay Client::sample_way() const noexcept { return impl_->way; }

Reply Client::speak(const Line& line, const std::atomic<bool>* stop) noexcept {
  Impl& me = *impl_;
  const llm::TimePoint start = me.clock->now();
  Reply out;
  try {
    // Whatever wrote the address, no sentence and no sample leaves the player's home.
    const ServerAddress to = check_server(me.server.base);
    if (to.base.empty() || !me.transport) return failed(Fault::Address);
    me.server.base = to.base;
    if (line.text.find_first_not_of(" \t\r\n") == std::string::npos) return failed(Fault::NoSound);
    me.stop = stop;
    const llm::TimePoint until = start + me.server.timeout;
    out = me.once(line, until);
    if (out.fault == Fault::Server) {
      me.uploads.clear();  // a server that was started anew has none of them
      // That is said at once. One that worked at the sentence for seconds and then broke down has mostly run past its
      // end, and may again: the player and the sentences after it are waiting (WHY§2082), unless nobody asked.
      if (line.unasked || me.clock->now() - start < kSaidAtOnce) out = me.once(line, until);
    }
    if (out.fault == Fault::NoConnection || out.fault == Fault::NotFound) {
      me.door = Door::Find;  // another program may answer there next time
      me.model_asked = false;
      me.uploads.clear();
    }
    if (out.fault == Fault::None) {
      trim_silence(out.sound);
      if (out.sound.samples.empty()) out.fault = Fault::NoSound;
    }
  } catch (...) {
    out = failed(Fault::Server);
  }
  me.stop = nullptr;
  out.took = std::chrono::duration_cast<milliseconds>(me.clock->now() - start);
  return out;
}

std::vector<std::string> Client::voices(const std::atomic<bool>* stop) noexcept {
  std::vector<std::string> out;
  Impl& me = *impl_;
  try {
    const ServerAddress to = check_server(me.server.base);
    if (to.base.empty() || !me.transport) return out;
    me.server.base = to.base;
    me.stop = stop;
    const Got got = me.get("/v1/audio/voices", me.in(kAskShort));
    me.stop = nullptr;
    json v = got.fault == Fault::None ? got.object() : json();
    if (v.is_object()) {
      for (const char* key : {"voices", "data", "uploaded_voices"}) {
        if (v.contains(key) && v[key].is_array()) {
          json list = v[key];
          v = std::move(list);
          break;
        }
      }
    }
    if (!v.is_array()) return out;
    for (const json& one : v) {
      std::string name = words_of(one);
      for (const char* key : {"id", "name", "voice_id"}) {
        if (name.empty() && one.is_object() && one.contains(key)) name = words_of(one[key]);
      }
      if (!name.empty() && name.size() <= 128 && out.size() < 512) out.push_back(std::move(name));
    }
  } catch (...) {
    me.stop = nullptr;
  }
  return out;
}

}  // namespace en::voice
