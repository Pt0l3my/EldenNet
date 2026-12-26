#include "en/overlay/voice.hpp"

#include <cstdio>
#include <utility>

namespace en::overlay {

using nlohmann::json;

namespace {

std::string seconds(std::uint32_t ms) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f s", static_cast<double>(ms) / 1000.0);
  return text;
}

std::string state_words(const VoiceFacts& f, bool waits) {
  if (!f.on) return "Voices are off: characters are read, not heard.";
  if (f.address == VoiceFacts::Address::None) return "Voices wait for the address of your speech server.";
  if (f.address == VoiceFacts::Address::Elsewhere) return voice_trouble_words(VoiceTrouble::Address);
  if (f.own == 0 && !f.everyone && waits) return "Nobody has a voice yet.";
  if (f.own == 0 && !f.everyone) {
    return "Nobody has a voice yet: put a recording into the folder, or name one of your server's voices under "
           "Advanced.";
  }
  std::string s;
  if (f.resting) {
    s = "Your speech server failed three times and is left alone for half a minute. " + voice_trouble_words(f.trouble);
    return s;
  }
  const std::string n = std::to_string(f.own) + (f.own == 1 ? " character" : " characters");
  if (f.everyone) {
    s = f.own == 0
            ? "Every character has the voice for everyone."
            : n + (f.own == 1 ? " has a voice" : " have voices") + " of their own, the others the voice for everyone.";
  } else {
    s = n + (f.own == 1 ? " has a voice." : " have voices.") + " The others are read.";
  }
  if (f.trouble != VoiceTrouble::None) s += " The last sentence failed. " + voice_trouble_words(f.trouble);
  if (f.no_device) s += " Windows has no sound device to play on.";
  if (f.usual_ms != 0) {
    s += " A sentence takes about " + seconds(f.usual_ms) + " to make";
    s += f.usual_ms > 2000 ? ": longer than the two seconds its words wait for it, so it may come after them." : ".";
  }
  return s;
}

std::string tried_words(const VoiceFacts& f) {
  switch (f.tried) {
    case VoiceFacts::Try::None:
      return {};
    case VoiceFacts::Try::Running:
      return "Your server is making the sentence.";
    case VoiceFacts::Try::Done:
      break;
  }
  if (f.try_trouble != VoiceTrouble::None) return voice_trouble_words(f.try_trouble);
  std::string s = "Made in " + seconds(f.try_took_ms) + ", " + seconds(f.try_length_ms) + " long";
  s += f.no_device ? ", but Windows has no sound device to play it on." : ": you should hear it now.";
  if (f.tried_as.empty()) s += " The voice is just one of those there are: Voice samples has a Try it for each character.";
  if (!f.on) s += " In play nobody speaks, though: Spoken voices is off.";
  return s;
}

std::string file_words(const VoiceFile& f) {
  using Is = VoiceFile::Is;
  switch (f.is) {
    case Is::NotSound:
      return "Not a WAV file EldenNet can read";
    case Is::TooShort:
      return "Too short: 3 seconds at least";
    case Is::TooLong:
      return "Too long: 30 seconds at most";
    case Is::TooLarge:
      return "Too large: 5 MB at most";
    case Is::Unread:
      return "Windows didn't let EldenNet read it";
    case Is::Good:
      break;
  }
  if (f.whose.empty() && !f.everyone) return "Nobody of this name";
  if (f.twice) return "Not used: another recording is theirs";
  char text[48];
  std::snprintf(text, sizeof text, "%.0f s, %s", f.seconds, f.words ? "with its words" : "without its words");
  return text;
}

}  // namespace

std::string voice_trouble_words(VoiceTrouble trouble) {
  switch (trouble) {
    case VoiceTrouble::None:
      return {};
    case VoiceTrouble::Stopped:
      return "It was stopped, for the settings changed.";
    case VoiceTrouble::Address:
      return "Give the address of a server on this PC or in your home network, as its window shows it: recordings go "
             "no farther than that.";
    case VoiceTrouble::NoConnection:
      return "Nothing answers at that address: is your speech server running?";
    case VoiceTrouble::TimedOut:
      return "Your server took too long over one sentence.";
    case VoiceTrouble::Busy:
      return "Your server is busy or still loading: try again in a moment.";
    case VoiceTrouble::Refused:
      return "Your server refused this PC: its own settings may not let it in, or it asks for a key, which EldenNet "
             "can't give a speech server yet.";
    case VoiceTrouble::NotFound:
      return "Something answers there, but not as a speech server EldenNet knows.";
    case VoiceTrouble::BadRequest:
      return "Your server refused the sentence: it may not know that voice or model.";
    case VoiceTrouble::Server:
      return "Your server failed over the sentence: its own window says why.";
    case VoiceTrouble::NoSound:
      return "Your server answered without any sound.";
    case VoiceTrouble::TooLarge:
      return "Your server's answer was far too long for one sentence.";
    case VoiceTrouble::NeedsSample:
      return "This server speaks only from a recording: put one into the folder first.";
    case VoiceTrouble::TakesNoSample:
      return "This server doesn't take a recording in a way EldenNet knows: name one of its own voices under Advanced.";
  }
  return {};
}

std::string voice_tried(const VoiceFacts& f, std::string_view person) {
  return f.tried_as == person ? tried_words(f) : std::string();
}

json voice_body(const VoiceFacts& f, std::string_view game, bool waits) {
  json rows = json::array();
  for (const VoiceFile& v : f.files) {
    rows.push_back(json{{"file", v.name + ".wav"},
                        {"whose", v.everyone ? std::string("Everyone else") : v.whose},
                        {"state", file_words(v)}});
  }
  json files{
      {"columns", json::array({json{{"id", "file"}, {"label", "File"}}, json{{"id", "whose"}, {"label", "Whose voice"}},
                               json{{"id", "state"}, {"label", "State"}}})},
      {"rows", std::move(rows)}};
  json tried = json::object();
  if (std::string s = voice_tried(f, {}); !s.empty()) tried["sentence"] = std::move(s);
  json names = json::object();
  if (f.names != 0) {
    names["sentence"] = std::to_string(f.names) + (f.names == 1 ? " name is" : " names are") +
                        " said as names.txt has " + (f.names == 1 ? "it." : "them.");
  }
  return json{{"sentence", state_words(f, waits)},
              {"game", game.empty() ? json::object() : json{{"sentence", game}}},
              {"tried", std::move(tried)},
              {"names", std::move(names)},
              {"files", std::move(files)}};
}

}  // namespace en::overlay
