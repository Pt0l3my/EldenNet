#include "en/overlay/samples.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>

namespace en::overlay {

using nlohmann::json;

namespace {

constexpr std::uint32_t kLeastMs = 3'000, kMostMs = 30'000;  // what a sample may be (en-voice's client.hpp)

std::string seconds(std::uint32_t ms) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f s", static_cast<double>(ms) / 1000.0);
  return text;
}

std::string named(const SampleFacts::Person& p) {
  return p.name.empty() ? "Somebody unnamed (" + std::to_string(p.number) + ")" : p.name;
}

std::string counted(std::uint32_t n) {
  return n == 0 ? std::string("None") : std::to_string(n) + (n == 1 ? " recording" : " recordings");
}

const SampleFacts::Person* person_of(const SampleFacts& f, std::string_view id) {
  const auto it = std::find_if(f.people.begin(), f.people.end(), [&](const auto& p) { return p.id == id; });
  return it == f.people.end() ? nullptr : &*it;
}

// Where a row stands in the list, and what its group is called.
int rank_of(const SampleFacts::Person& p) {
  using Choice = SampleFacts::Choice;
  if (p.id == kVoiceYou) return 0;
  if (!p.ours) return 5;
  if (p.own_file || p.choice == Choice::File) return 1;
  if (p.choice == Choice::Player || p.choice == Choice::Other) return 2;
  return p.recordings == 0 ? 4 : 3;
}
constexpr const char* kGroups[] = {"Yourself", "Your own file", "Chosen by you", "Chosen by EldenNet",
                                   "No recording in your game", "Not among those who talk with you"};
// Of whom nothing is known yet: a file can be given to them all the same.
constexpr const char* kUnread = "Recordings not read yet";

// Whether somebody speaks with a voice of their own now, so that another may have it.
bool voiced(const SampleFacts::Person& p) {
  return p.ours && p.id != kVoiceYou && p.choice != SampleFacts::Choice::Other && (p.own_file || p.ready);
}

std::string name_of(const SampleFacts& f, std::string_view id) {
  const auto it = std::find_if(f.people.begin(), f.people.end(), [&](const auto& p) { return p.id == id; });
  return it == f.people.end() || it->name.empty() ? std::string("somebody else") : it->name;
}

// "0:12": where in a file something stands.
std::string clock(std::uint32_t ms) {
  char text[32];
  std::snprintf(text, sizeof text, "%u:%02u", ms / 60'000, ms / 1'000 % 60);
  return text;
}

std::optional<std::uint32_t> number(std::string_view text) {
  std::uint32_t n = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), n);
  return error == std::errc() && end == text.data() + text.size() && !text.empty() ? std::optional(n) : std::nullopt;
}

json column(const char* id, const char* label, json more = json::object()) {
  json c{{"id", id}, {"label", label}};
  c.update(more);
  return c;
}

}  // namespace

std::string sample_id(std::string_view person, std::uint32_t voice, std::uint32_t which) {
  return std::string(person) + "." + std::to_string(voice) + "." + std::to_string(which);
}

std::string voice_file_id(std::string_view person, std::uint32_t number) {
  return std::string(person) + ".file." + std::to_string(number);
}

std::string voice_like_id(std::string_view person, std::string_view other) {
  return std::string(person) + ".like." + std::string(other);
}

std::optional<SampleRequest> read_sample_id(std::string_view id) {
  if (const std::size_t at = id.find(".file."); at != id.npos && at != 0) {
    const auto file = number(id.substr(at + 6));
    if (!file || *file == 0) return std::nullopt;
    SampleRequest r;
    r.person = std::string(id.substr(0, at)), r.file = *file;
    return r;
  }
  if (const std::size_t at = id.find(".like."); at != id.npos && at != 0) {
    SampleRequest r;
    r.what = SampleRequest::What::Like;
    r.person = std::string(id.substr(0, at)), r.text = std::string(id.substr(at + 6));
    return r.text.empty() ? std::nullopt : std::optional(r);
  }
  const std::size_t last = id.rfind('.');
  if (last == id.npos || last == 0) return std::nullopt;
  const std::size_t mid = id.rfind('.', last - 1);
  if (mid == id.npos || mid == 0) return std::nullopt;
  const auto voice = number(id.substr(mid + 1, last - mid - 1)), which = number(id.substr(last + 1));
  if (!voice || !which) return std::nullopt;
  SampleRequest r;
  r.person = std::string(id.substr(0, mid)), r.voice = *voice, r.which = *which;
  return r;
}

json samples_people_body(const SampleFacts& f) {
  std::vector<const SampleFacts::Person*> all;
  for (const SampleFacts::Person& p : f.people) {
    if (p.id == kVoiceYou || p.recordings != 0 || p.ours) all.push_back(&p);
  }
  const bool here = f.reader == SampleFacts::Reader::Here;
  std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) {
    if (rank_of(*a) != rank_of(*b)) return rank_of(*a) < rank_of(*b);
    if (a->name.empty() != b->name.empty()) return b->name.empty();
    return a->name.empty() ? a->number < b->number : a->name < b->name;
  });
  json rows = json::array();
  for (const SampleFacts::Person* p : all) {
    using Choice = SampleFacts::Choice;
    const bool unread = !here && p->recordings == 0;
    std::string count = p->id == kVoiceYou || unread ? std::string() : counted(p->recordings);
    if (p->files != 0) {
      count += (count.empty() ? "" : " · ") + std::to_string(p->files) +
               (p->files == 1 ? " file of yours" : " files of yours");
    }
    if (p->choice == Choice::Other) {
      count += (count.empty() ? "" : " · ") + std::string("The voice of ") + name_of(f, p->other);
    } else if (p->ours && !p->own_file && p->choice != Choice::None) {
      count += (count.empty() ? "" : " · ") + seconds(p->use_ms) + " in use";
    }
    if (count.empty()) count = p->id == kVoiceYou ? "No voice chosen" : "Not read yet";
    const int rank = rank_of(*p);
    rows.push_back(json{{"id", p->id}, {"name", named(*p)}, {"count", std::move(count)},
                        {"group", rank == 4 && unread ? kUnread : kGroups[rank]}});
  }
  return json{{"columns", json::array({column("name", "Name"), column("count", "Recordings")})},
              {"rows", std::move(rows)}};
}

json samples_person_body(const SampleFacts& f, std::string_view id, std::string tried) {
  const SampleFacts::Person* p = person_of(f, id);
  if (p == nullptr || f.open != id || !f.lines_there) return json::object();
  using Choice = SampleFacts::Choice;
  json now = json::array(), rows = json::array();
  std::size_t at = 0;
  for (const SampleFacts::Line& l : f.lines) {
    const std::string words = l.words.empty() ? std::string("(Its words aren't known)") : l.words;
    json row{{"id", sample_id(id, l.voice, l.which)},
             {"words", words},
             {"length", seconds(l.millis)},
             {"ms", l.millis},
             {"at", at++}};
    if (l.in_use) {
      row["mark"] = "In use";
      row["tone"] = "gold";
      now.push_back(json{{"id", std::string(id)},
                         {"words", words},
                         {"length", seconds(l.millis)},
                         {"by", p->choice == Choice::Player ? "You" : "EldenNet"}});
    }
    rows.push_back(std::move(row));
  }
  json files = json::array(), part = json::array(), others = json::array();
  for (const SampleFacts::File& x : f.files) {
    json row{{"id", voice_file_id(id, x.number)},
             {"file", "File " + std::to_string(x.number)},
             {"length", clock(x.length_ms)},
             {"words", x.words}};
    if (x.unread) row["mark"] = "Can't be read", row["tone"] = "ember";
    if (x.in_use) {
      if (!x.unread) row["mark"] = "In use", row["tone"] = "gold";
      now.push_back(json{{"id", std::string(id)},
                         {"words", "File " + std::to_string(x.number) + (x.words.empty() ? "" : ": " + x.words)},
                         {"length", seconds(x.to_ms - x.from_ms)},
                         {"by", "You"}});
      part.push_back(json{{"id", voice_file_id(id, x.number)},
                          {"part", clock(x.from_ms) + " to " + clock(x.to_ms)},
                          {"which", std::to_string(x.part + 1) + " of " + std::to_string(x.parts)},
                          {"words", x.words.empty() ? std::string("(Not written yet)") : x.words}});
    }
    files.push_back(std::move(row));
  }
  const bool you = id == kVoiceYou;
  if (p->choice == Choice::Other) {
    now = json::array({json{{"id", std::string(id)}, {"words", "The voice of " + name_of(f, p->other)}, {"length", ""},
                            {"by", "You"}}});
  }
  if (you) {
    std::vector<const SampleFacts::Person*> all;
    for (const SampleFacts::Person& o : f.people) {
      if (voiced(o)) all.push_back(&o);
    }
    std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) { return a->name < b->name; });
    for (const SampleFacts::Person* o : all) {
      json row{{"id", voice_like_id(id, o->id)}, {"name", named(*o)}};
      if (p->choice == Choice::Other && p->other == o->id) row["mark"] = "In use", row["tone"] = "gold";
      others.push_back(std::move(row));
    }
  }
  std::string s;
  if (you && now.empty()) {
    s = "Your lines aren't spoken. Give yourself a voice with a file of your own, or take another's, and they will be.";
  } else if (p->choice == Choice::File) {
    s = you ? "Your lines are spoken with the voice of the file in use."
            : "Their answers are made with the voice of your file in use.";
    if (!p->ready) {
      s = p->unread ? "The file you chose can't be read just now. Press Use on it to try again, or choose another."
                    : "Your file is being read.";
    }
  } else if (p->choice == Choice::Other) {
    s = "Your lines are spoken with this voice.";
  } else if (!p->ours) {
    s = "You can listen to them. EldenNet doesn't speak for " + (p->name.empty() ? std::string("them") : p->name) + ".";
  } else if (p->own_file) {
    s = "Your own file in the recordings' folder goes before these. Take it out there to have one of them.";
  } else if (p->recordings == 0) {
    s = f.reader == SampleFacts::Reader::Here
            ? "Your game holds no recording of theirs. A file of your own gives them a voice."
            : "Your game's recordings haven't been read yet. A file of your own gives them a voice without them.";
  } else if (!f.on) {
    s = "Voices from your game are off, under Text-to-speech: nobody speaks from these.";
  } else if (now.empty()) {
    s = "None of these is longer than 3 seconds and shorter than 10, so EldenNet chose none. You can choose one.";
  } else if (!p->ready) {
    s = f.server || p->choice == Choice::Player ? "It is being taken out of your game."
                                                : "It is taken out of your game once you give a speech server.";
  } else {
    s = "Their answers are made with the voice of the recording in use.";
  }
  // Said of nobody else: that somebody shares a voice with them is the story's to tell, never the page's.
  if (p->ours && !p->own_file && p->unsure && p->recordings != 0 && p->choice != Choice::File) {
    s += " EldenNet isn't sure that all of these are theirs. Listen, and choose another if the voice is wrong.";
  }
  json b{
      {"id", std::string(id)},
      {"sentence", std::move(s)},
      {"now", json{{"columns", json::array({column("words", "Words"), column("length", "Length", {{"numeric", true}}),
                                            column("by", "Chosen by")})},
                   {"rows", std::move(now)}}},
      {"tried", tried.empty() ? json::object() : json{{"sentence", std::move(tried)}}},
      {"samples", json{{"columns", json::array({column("words", "Words", {{"tag", "mark"}, {"tag_tone", "tone"}}),
                                                column("length", "Length", {{"numeric", true}})})},
                       {"rows", std::move(rows)}}}};
  if (you) b.erase("samples");
  if (p->ours) {
    b["files"] = json{{"columns", json::array({column("file", "File", {{"tag", "mark"}, {"tag_tone", "tone"}}),
                                               column("length", "Length", {{"numeric", true}}),
                                               column("words", "What it says")})},
                      {"rows", std::move(files)}};
    // Their folder, for the player to fill by hand: the way in the game's own menu, which takes no file.
    const std::string full = file_refusal(f, id);
    const std::string words = !f.from_folder.empty() ? "From the folder: " + f.from_folder
                              : !full.empty()        ? full
                              : you ? "Sound files you put into your folder are taken while this page is open."
                                    : "Sound files you put into their folder are taken while this page is open.";
    b["folder"] = json{{"columns", json::array({column("words", "Or by hand")})},
                       {"rows", json::array({json{{"id", std::string(id)}, {"words", words}}})}};
  }
  if (!part.empty()) {
    b["part"] = json{{"columns", json::array({column("part", "From, to"), column("which", "Part"),
                                              column("words", "What it says")})},
                     {"rows", std::move(part)}};
  }
  if (!others.empty()) {
    b["others"] = json{{"columns", json::array({column("name", "Name", {{"tag", "mark"}, {"tag_tone", "tone"}})})},
                       {"rows", std::move(others)}};
  }
  return b;
}

std::string samples_words(const SampleFacts& f) {
  if (!f.on) return "Off: a character speaks only from a recording of your own, or with the voice for everyone else.";
  switch (f.reader) {
    case SampleFacts::Reader::Waiting:
      return f.server ? "Your game's recordings are read in a moment."
                      : "Your game's recordings wait for a speech server.";
    case SampleFacts::Reader::Reading:
      return "Your game's recordings are being read: a few seconds, once for each version of the game.";
    case SampleFacts::Reader::None:
      return "Your game's recordings can't be read. Voice samples has a button to try again.";
    case SampleFacts::Reader::Here:
      break;
  }
  const auto have =
      std::count_if(f.people.begin(), f.people.end(), [](const auto& p) { return p.ours && p.recordings != 0; });
  const auto ready = std::count_if(f.people.begin(), f.people.end(), [](const auto& p) { return p.ours && p.ready; });
  std::string s = std::to_string(have) + " of those who talk with you have a voice in your game";
  if (f.server && ready < have) s += ", " + std::to_string(ready) + " of them taken out so far";
  return s + ". Voice samples shows them all.";
}

std::string sample_try_refusal(const SampleFacts& f, std::string_view person) {
  const SampleFacts::Person* p = person_of(f, person);
  if (p == nullptr || !p->ours) return "EldenNet doesn't speak for them.";
  using Choice = SampleFacts::Choice;
  if (p->choice == Choice::File) {
    return p->ready ? "" : p->unread ? "Your file can't be read just now. Press Use on it to try again."
                                     : "Your file is still being read.";
  }
  if (p->choice == Choice::Other) return {};
  if (p->id == kVoiceYou) return "You have no voice yet: add a file of your own, or take another's.";
  if (p->own_file) return {};
  if (!f.on) return "Voices from your game are off, under Text-to-speech.";
  if (p->recordings == 0 || p->choice == Choice::None) return "They have no recording to speak from yet.";
  return p->ready ? "" : "It is still being taken out of your game.";
}

bool sample_ours(const SampleFacts& f, std::string_view person) {
  const SampleFacts::Person* p = person_of(f, person);
  return p != nullptr && p->ours;
}

std::string file_refusal(const SampleFacts& f, std::string_view person) {
  const SampleFacts::Person* p = person_of(f, person);
  if (p == nullptr) return "Nobody EldenNet knows is meant.";
  if (!p->ours) return "EldenNet doesn't speak for them.";
  if (p->files >= kFilesMost) return "20 files are the most one character can have. Remove one first.";
  return {};
}

std::string file_end_words(const FileEnded& how, bool you) {
  const std::string file = "File " + std::to_string(how.number), voice = you ? "your voice" : "their voice";
  switch (how.end) {
    case FileEnd::InUse:
      return file + " is " + voice + " from now on." +
             (how.cut ? " Its best " + clock(how.length_ms) + " are kept." : "") +
             (how.longer ? " Only its first ten minutes were read." : "");
    case FileEnd::NotKept:
      return file + " is " + voice + " now, but it couldn't be saved on this PC yet. EldenNet tries again while the game runs.";
    case FileEnd::NotSound:
      return "This is no sound file that EldenNet can read. WAV, MP3, XWM and FUZ files are.";
    case FileEnd::NoDecoder:
      return "Windows on this PC has nothing to read this kind of sound with. The same sound as an MP3 or a WAV works.";
    case FileEnd::OtherWav:
      return "This WAV is packed in a way that isn't read. Saved as a plain WAV of 16 bits, or as an MP3, it works.";
    case FileEnd::Damaged:
      return "No sound in it can be read. The file may be cut off or damaged.";
    case FileEnd::TooLarge:
      return "The file is larger than 32 MB. A minute of one voice speaking is plenty.";
    case FileEnd::NoVoice:
      return "Nobody is heard speaking in it for 3 seconds on end.";
    case FileEnd::Full:
      return "20 files are the most one character can have. Remove one first.";
    case FileEnd::NoReader:
      return "EldenNet's program that reads sound files is missing. Close the game, start EldenNet.exe in the folder you "
             "unpacked and press Launch: it puts back what is missing.";
    case FileEnd::Stopped:
      return "The program that reads sound files stopped. Try once more; if it stops again, another file may work.";
  }
  return {};
}

std::string sample_refusal(const SampleFacts& f, const SampleRequest& r) {
  using What = SampleRequest::What;
  if (r.what == What::Again) return f.reader == SampleFacts::Reader::Reading ? "They are being read already." : "";
  const SampleFacts::Person* p = person_of(f, r.person);
  if (p == nullptr || f.open != r.person || !f.lines_there) return "Their recordings are still being read.";
  if (r.what == What::Hear && f.hearing) return "The last one is still being read.";
  if (r.what != What::Hear && !p->ours) return "EldenNet doesn't speak for them.";
  if (r.what == What::Back) return {};
  if (r.what == What::Like) {
    const SampleFacts::Person* const other = person_of(f, r.text);
    if (r.person != kVoiceYou) return "Only your own lines can have another's voice.";
    return other != nullptr && voiced(*other) ? "" : "They have no voice to give yet.";
  }
  if (r.what == What::Words || r.file != 0) {
    const auto file = std::find_if(f.files.begin(), f.files.end(), [&](const auto& x) {
      return r.what == What::Words ? x.in_use : x.number == r.file;
    });
    if (file == f.files.end()) {
      return r.what == What::Words ? "None of your files is in use: choose one first."
                                   : "This file isn't there any more.";
    }
    return r.what == What::Part && file->parts < 2 ? "It has only this part that a voice can be made from." : "";
  }
  const auto line = std::find_if(f.lines.begin(), f.lines.end(),
                                 [&](const auto& l) { return l.voice == r.voice && l.which == r.which; });
  if (line == f.lines.end()) return "This recording isn't there any more.";
  if (r.what == What::Use && line->millis < kLeastMs) return "Too short to speak from: 3 seconds at least.";
  if (r.what == What::Use && line->millis > kMostMs) return "Too long to speak from: 30 seconds at most.";
  return {};
}

}  // namespace en::overlay
