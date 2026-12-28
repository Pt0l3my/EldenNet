#pragma once
// Stand-ins for the player's speech servers (WHY§1874), and invented sounds.
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "en/proto/base64.hpp"
#include "en/voice/sound.hpp"
#include "local_server.hpp"

namespace en::voice::test {

using llm::test::Connection;
using llm::test::LocalServer;
using llm::test::SeenRequest;
using nlohmann::json;

// A tone of `seconds`, with `quiet` seconds of silence at both ends.
inline Sound tone(double seconds, int rate = 24000, double loud = 0.3, double quiet = 0.0) {
  Sound s;
  s.rate = rate;
  const auto silent = static_cast<std::size_t>(quiet * rate), n = static_cast<std::size_t>(seconds * rate);
  s.samples.assign(silent, 0);
  for (std::size_t i = 0; i < n; ++i) {
    s.samples.push_back(static_cast<std::int16_t>(32767.0 * loud * std::sin(static_cast<double>(i) * 440.0 * 6.2831853 / rate)));
  }
  s.samples.insert(s.samples.end(), silent, 0);
  return s;
}

inline std::string answer(int status, std::string_view kind, std::string_view body, std::string_view more = {}) {
  return "HTTP/1.1 " + std::to_string(status) + " X\r\nContent-Type: " + std::string(kind) +
         "\r\nContent-Length: " + std::to_string(body.size()) + "\r\n" + std::string(more) + "\r\n" + std::string(body);
}

// A server of the call that most know. `reads` is the field in which it takes a sample, "" for one that takes none.
struct SpeechStandIn {
  std::string reads;
  std::atomic<int> fail_first{0};  // answers 500 so many times
  std::atomic<int> status{200};
  std::atomic<int> wait_ms{0};
  std::atomic<int> sound_ms{500};
  bool raw = false;
  std::mutex mutex;
  std::vector<json> asked;
  LocalServer server{[this](Connection& c, const SeenRequest& r) { return serve(c, r); }};

  [[nodiscard]] std::string base() const { return "http://localhost:" + std::to_string(server.port()); }

  bool serve(Connection& c, const SeenRequest& r) {
    if (r.target == "/v1/models") {
      c.send(answer(200, "application/json", R"({"data":[{"id":"invented-voice-model"}]})"));
      return true;
    }
    if (r.target == "/v1/audio/voices") {
      c.send(answer(200, "application/json", R"({"voices":["harbour",{"id":"quarry"},{"name":"mill"},7]})"));
      return true;
    }
    if (r.target != "/v1/audio/speech") {
      c.send(answer(404, "application/json", R"({"detail":"Not Found"})"));
      return true;
    }
    const json body = json::parse(r.body);
    {
      const std::lock_guard lock(mutex);
      asked.push_back(body);
    }
    if (wait_ms > 0 && c.closed_by_client(std::chrono::milliseconds(wait_ms))) return false;
    if (fail_first > 0) {
      --fail_first;
      c.send(answer(500, "application/json", "{}"));
      return true;
    }
    if (status != 200) {
      c.send(answer(status, "application/json", "{}"));
      return true;
    }
    if (!reads.empty() && body.contains(reads)) {
      std::string coded;
      if (reads == "voice_ref") coded = body[reads]["data"].get<std::string>();
      if (reads == "ref_audio") coded = body[reads].get<std::string>();
      if (reads == "references") coded = body[reads][0]["audio_path"].get<std::string>();
      if (const auto comma = coded.find(','); comma != std::string::npos) coded = coded.substr(comma + 1);
      const auto wav = proto::base64_decode(coded);
      if (!wav || !read_wav(*wav)) {
        c.send(answer(400, "application/json", R"({"error":"no sound"})"));
        return true;
      }
    }
    const Sound s = tone(sound_ms / 1000.0, 24000, 0.3, 0.4);
    if (raw) {
      const std::string wav = write_wav(s);
      c.send(answer(200, "audio/pcm", std::string_view(wav).substr(44), "X-Audio-Sample-Rate: 24000\r\n"));
    } else {
      c.send(answer(200, "audio/wav", write_wav(s)));
    }
    return true;
  }
};

// The page of the Higgs servers made for SkyrimNet.
struct PageStandIn {
  std::string prefix = "/gradio_api";
  bool bare = false;  // takes SkyrimNet's calls and says nothing of itself
  std::atomic<bool> fails{false};
  std::atomic<bool> forgets{false};  // was started anew: the next call finds no sample
  std::atomic<int> works_ms{0};      // at a sentence, before it answers
  std::atomic<int> calls{0};
  std::atomic<int> uploads{0};
  std::mutex mutex;
  std::string last_upload;
  json last_data;
  LocalServer server{[this](Connection& c, const SeenRequest& r) { return serve(c, r); }};

  [[nodiscard]] std::string base() const { return "http://localhost:" + std::to_string(server.port()); }

  bool serve(Connection& c, const SeenRequest& r) {
    const std::string call = prefix + "/call/generate_audio";
    if (bare && (r.target == "/config" || r.target == prefix + "/info")) {
      c.send(answer(404, "application/json", R"({"error":"not found"})"));
    } else if (r.target == "/config") {
      c.send(answer(200, "application/json", json{{"version", "5.9.1"}, {"api_prefix", prefix}}.dump()));
    } else if (r.target == prefix + "/info") {
      json fields = json::array();
      for (int i = 0; i < 29; ++i) fields.push_back({{"parameter_name", "p" + std::to_string(i)}, {"parameter_default", i}});
      json info;
      info["named_endpoints"]["/generate_audio"]["parameters"] = fields;
      c.send(answer(200, "application/json", info.dump()));
    } else if (r.target == prefix + "/upload" && r.body.find("filename=") == std::string::npos) {
      c.send(answer(400, "application/json", R"({"error":"no file"})"));
    } else if (r.target == prefix + "/upload") {
      const std::lock_guard lock(mutex);
      last_upload = r.body;
      c.send(answer(200, "application/json", json::array({"kept/sample " + std::to_string(++uploads) + ".wav"}).dump()));
    } else if (r.target == call) {
      ++calls;
      const std::lock_guard lock(mutex);
      last_data = json::parse(r.body)["data"];
      c.send(answer(200, "application/json", R"({"event_id":"ab12"})"));
    } else if (r.target == call + "/ab12") {
      const bool lost = forgets.exchange(false);
      c.send("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\nevent: heartbeat\ndata: null\n\n");
      std::this_thread::sleep_for(std::chrono::milliseconds(works_ms));
      if (fails || lost) {
        c.send("event: error\ndata: null\n\n");
      } else {
        c.send("event: complete\ndata: [{\"path\": \"made/a sound.wav\", \"url\": \"http://elsewhere.invalid/x\"}]\n\n");
      }
      return false;
    } else if (r.target == prefix + "/file=made/a%20sound.wav") {
      c.send(answer(200, "audio/wav", write_wav(tone(0.5, 24000, 0.3, 0.2))));
    } else {
      c.send(answer(404, "application/json", "{}"));
    }
    return true;
  }
};

}  // namespace en::voice::test
