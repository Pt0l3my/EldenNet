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
constexpr const char* kGroups[] = {"Yourself", "With a custom voice", "Chosen by you", "Chosen by EldenNet",
                                   "No recording in your game", "Not among those who talk with you"};
// Of whom nothing is known yet: a custom voice can be given to them all the same.
constexpr const char* kUnread = "Recordings not read yet";

// Whether they speak from the custom voice they were given: one that can't be read leaves them as without it.
bool custom(const SampleFacts::Person& p) { return p.choice == SampleFacts::Choice::File && !p.unread; }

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
std::string stretch(const SampleFacts::File& x) { return clock(x.from_ms) + " to " + clock(x.to_ms); }

const SampleFacts::File* file_of(const SampleFacts& f, std::uint32_t number) {
  const auto it = std::ranges::find(f.files, number, &SampleFacts::File::number);
  return number == 0 || it == f.files.end() ? nullptr : &*it;
}

std::string quoted(const std::string& name) { return "“" + name + "”"; }

// Who was given a custom voice, those first who speak with it now; empty for nobody. Three at most by their names.
std::string users_of(const SampleFacts& f, std::uint32_t number) {
  std::string out;
  std::size_t n = 0;
  for (const bool on : {true, false}) {
    for (const SampleFacts::Person& p : f.people) {
      if (p.file != number || number == 0 || (p.choice == SampleFacts::Choice::File) != on || ++n > 3) continue;
      out += (out.empty() ? "" : ", ") + named(p) + (on ? "" : " (off)");
    }
  }
  return n > 3 ? out + " and " + std::to_string(n - 3) + " more" : out;
}

// What else those users_of names may be looked for by (O278).
std::vector<std::string> also_of(const SampleFacts& f, std::uint32_t number) {
  std::vector<std::string> out;
  for (const SampleFacts::Person& p : f.people) {
    if (number != 0 && p.file == number) out.insert(out.end(), p.also.begin(), p.also.end());
  }
  return out;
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

std::string voice_file_id(std::uint32_t number, std::string_view person) {
  return (person.empty() ? std::string() : std::string(person) + ".") + "file." + std::to_string(number);
}

std::string voice_like_id(std::string_view person, std::string_view other) {
  return std::string(person) + ".like." + std::string(other);
}

std::optional<SampleRequest> read_sample_id(std::string_view id) {
  const std::size_t of = id.starts_with("file.") ? 0 : id.find(".file.");
  if (of != id.npos && (of != 0 || id.front() != '.')) {
    const auto file = number(id.substr(id.find("file.", of) + 5));
    if (!file || *file == 0) return std::nullopt;
    SampleRequest r;
    r.person = std::string(id.substr(0, of)), r.file = *file;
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
    const SampleFacts::File* const given = p->choice == Choice::File ? file_of(f, p->file) : nullptr;
    if (given != nullptr) {
      count += (count.empty() ? "" : " · ") + quoted(given->name) + (p->unread ? " can't be read" : "");
    } else if (p->choice == Choice::Other) {
      count += (count.empty() ? "" : " · ") + std::string("The voice of ") + name_of(f, p->other);
    } else if (p->ours && !p->own_file && p->choice != Choice::None) {
      count += (count.empty() ? "" : " · ") + seconds(p->use_ms) + " in use";
    }
    if (count.empty()) count = p->id == kVoiceYou ? "No voice chosen" : "Not read yet";
    const int rank = rank_of(*p);
    rows.push_back(json{{"id", p->id}, {"name", named(*p)}, {"count", std::move(count)},
                        {"group", rank == 4 && unread ? kUnread : kGroups[rank]}});
    if (!p->also.empty()) rows.back()["also"] = p->also;  // for the search alone: no column names it (O278)
  }
  return json{{"columns", json::array({column("name", "Name"), column("count", "Recordings")})},
              {"rows", std::move(rows)}};
}

json voice_custom_body(const SampleFacts& f) {
  json rows = json::array();
  std::size_t at = 0;
  for (const SampleFacts::File& x : f.files) {
    const std::string who = users_of(f, x.number);
    json row{{"id", voice_file_id(x.number)},
             {"name", x.name},
             {"length", clock(x.length_ms)},
             {"stretch", stretch(x)},
             {"used", who.empty() ? std::string("Nobody yet") : who},
             {"ms", x.length_ms},
             {"at", at++}};
    if (x.parts > 1) row["part"] = row["id"];
    if (x.unread) row["mark"] = "Can't be read", row["tone"] = "ember";
    if (std::vector<std::string> also = also_of(f, x.number); !also.empty()) row["also"] = std::move(also);
    rows.push_back(std::move(row));
  }
  // Their folder, for the player to fill by hand: the way in the game's own menu, which takes no file.
  const std::string full = file_refusal(f);
  const std::string words = !f.from_folder.empty() ? "From the folder: " + f.from_folder
                            : !full.empty()        ? full
                            : "Sound files you put into this folder are taken while this page is open.";
  return json{{"files", json{{"columns", json::array({column("name", "Voice", {{"tag", "mark"}, {"tag_tone", "tone"}}),
                                                      column("used", "Used by"),
                                                      column("stretch", "Made from"),
                                                      column("length", "Length", {{"numeric", true}})})},
                             {"rows", std::move(rows)}}},
              {"folder", json{{"columns", json::array({column("words", "Or by hand")})},
                              {"rows", json::array({json{{"id", kCustomFolder}, {"words", words}}})}}}};
}

json voice_library_body(const SampleFacts& f) {
  json choices = json::array();
  for (const SampleFacts::File& x : f.files) {
    const std::string who = users_of(f, x.number);
    std::string note = clock(x.length_ms) + (x.unread ? " · can't be read just now" : "");
    if (!who.empty() && note.size() + who.size() < 110) note += " · " + who;
    choices.push_back(json{{"value", voice_file_id(x.number)}, {"label", x.name}, {"note", std::move(note)}});
  }
  return json{{"choices", std::move(choices)},
              {"empty", "No custom voice yet. Add one under Voice › Custom voice samples."}};
}

json samples_person_body(const SampleFacts& f, std::string_view id, std::string tried) {
  const SampleFacts::Person* p = person_of(f, id);
  if (p == nullptr || f.open != id || !f.lines_there) return json::object();
  using Choice = SampleFacts::Choice;
  const bool you = id == kVoiceYou;
  const SampleFacts::File* const given = file_of(f, p->file);
  // One voice is in use, whatever else there is: the custom one, another's, the file in the recordings' folder, or one
  // of the recordings, in this order.
  json now = json::array();
  const auto in_use = [&](std::string words, std::string length, const char* by) {
    json row{{"id", std::string(id)}, {"words", std::move(words)}, {"length", std::move(length)}, {"by", by}};
    if (p->choice != Choice::EldenNet && p->choice != Choice::None) row["back"] = std::string(id);
    now.push_back(std::move(row));
  };
  if (custom(*p) && given != nullptr) {
    const std::string says = given->words.empty() ? "" : ": " + given->words;
    in_use(given->name + says, seconds(given->to_ms - given->from_ms), "You");
  } else if (p->choice == Choice::Other) {
    in_use("The voice of " + name_of(f, p->other), "", "You");
  } else if (p->own_file) {
    in_use("Your own file in the recordings' folder", "", "You");
  }
  const bool before = !now.empty();
  json rows = json::array(), others = json::array();
  std::size_t at = 0;
  for (const SampleFacts::Line& l : f.lines) {
    const std::string words = l.words.empty() ? std::string("(Its words aren't known)") : l.words;
    json row{{"id", sample_id(id, l.voice, l.which)},
             {"words", words},
             {"length", seconds(l.millis)},
             {"ms", l.millis},
             {"at", at++}};
    if (l.in_use && !before) {
      row["mark"] = "In use";
      row["tone"] = "gold";
      in_use(words, seconds(l.millis), p->picked ? "You" : "EldenNet");
    } else if (p->ours && l.millis >= kLeastMs && l.millis <= kMostMs) {
      row["use"] = row["id"];
    }
    rows.push_back(std::move(row));
  }
  if (you) {
    std::vector<const SampleFacts::Person*> all;
    for (const SampleFacts::Person& o : f.people) {
      if (voiced(o)) all.push_back(&o);
    }
    std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) { return a->name < b->name; });
    for (const SampleFacts::Person* o : all) {
      json row{{"id", voice_like_id(id, o->id)}, {"name", named(*o)}};
      if (p->choice == Choice::Other && p->other == o->id) {
        row["mark"] = "In use", row["tone"] = "gold";
      } else {
        row["use"] = row["id"];
      }
      others.push_back(std::move(row));
    }
  }
  std::string s;
  if (p->choice == Choice::File && p->unread) {
    s = you ? "Your custom voice can't be read just now, so your lines aren't spoken."
            : "The custom voice can't be read just now, so they speak as without it.";
    s += " Turn it off and on again to try once more.";
  } else if (custom(*p)) {
    s = !p->ready ? "The custom voice is being read."
        : you     ? "Your lines are spoken with this custom voice."
                  : "Their answers are made with this custom voice.";
  } else if (p->choice == Choice::Other) {
    s = "Your lines are spoken with this voice.";
  } else if (you) {
    s = "Your lines aren't spoken. Choose a custom voice, or take another's, and they will be.";
  } else if (!p->ours) {
    s = "You can listen to them. EldenNet doesn't speak for " + (p->name.empty() ? std::string("them") : p->name) + ".";
  } else if (p->own_file) {
    s = "Your own file in the recordings' folder goes before the recordings of your game. Take it out there to have "
        "one of them.";
  } else if (p->recordings == 0) {
    s = f.reader == SampleFacts::Reader::Here
            ? "Your game holds no recording of theirs. A custom voice makes them heard."
            : "Your game's recordings haven't been read yet. A custom voice makes them heard without them.";
  } else if (!f.on) {
    s = "Voices from your game are off, under Text-to-speech: nobody speaks from these.";
  } else if (now.empty()) {
    s = "None of these is longer than 3 seconds and shorter than 10, so EldenNet chose none. You can choose one.";
  } else if (!p->ready) {
    s = f.server || p->picked ? "It is being taken out of your game."
                              : "It is taken out of your game once you give a speech server.";
  } else {
    s = "Their answers are made with the voice of the recording in use.";
  }
  // Said of nobody else: that somebody shares a voice with them is the story's to tell, never the page's.
  if (p->ours && !before && p->unsure && p->recordings != 0) {
    s += " EldenNet isn't sure that all of these are theirs. Listen, and choose another if the voice is wrong.";
  }
  if (tried.empty()) tried = "Try it has your speech server say a sentence in this voice.";
  const bool sounds = !now.empty();  // there is a voice to try
  json b{
      {"id", std::string(id)},
      {"sentence", std::move(s)},
      {"now", json{{"columns", json::array({column("words", "Voice"), column("length", "Length", {{"numeric", true}}),
                                            column("by", "Chosen by")})},
                   {"rows", std::move(now)}}},
      {"tried", sounds ? json{{"sentence", std::move(tried)}} : json::object()},
      {"samples", json{{"columns", json::array({column("words", "Words", {{"tag", "mark"}, {"tag_tone", "tone"}}),
                                                column("length", "Length", {{"numeric", true}})})},
                       {"rows", std::move(rows)}}}};
  if (you) b.erase("samples");
  if (p->ours) {
    // The one they were given, on or off; and what the choosing window marks as chosen.
    json row = json::array();
    if (given != nullptr) {
      row.push_back(json{{"id", voice_file_id(given->number, id)},
                         {"name", given->name},
                         {"length", clock(given->length_ms)},
                         {"on", p->choice == Choice::File ? "On" : "Off"}});
      if (given->unread) row[0]["mark"] = "Can't be read", row[0]["tone"] = "ember";
    }
    b["custom"] = json{{"columns", json::array({column("name", "Voice", {{"tag", "mark"}, {"tag_tone", "tone"}}),
                                                column("length", "Length", {{"numeric", true}}),
                                                column("on", "In use", {{"switch", {{"command", kFileTurn},
                                                                                    {"key", "id"},
                                                                                    {"on", "On"},
                                                                                    {"off", "Off"}}}})})},
                       {"rows", std::move(row)}};
    b["file"] = given != nullptr ? voice_file_id(given->number) : std::string();
  }
  if (p->ours && given != nullptr) {
    b["says"] = json{{"sentence", stretch(*given) + ": " + (given->words.empty() ? "not written yet." : given->words)}};
    if (given->parts > 1) {
      b["part"] = json{{"columns", json::array({column("stretch", "From, to"), column("which", "Part")})},
                       {"rows", json::array({json{{"id", voice_file_id(given->number)},
                                                  {"part", voice_file_id(given->number)},
                                                  {"stretch", stretch(*given)},
                                                  {"which", std::to_string(given->part + 1) + " of " +
                                                                std::to_string(given->parts)}}})}};
    }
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
  if (custom(*p)) return p->ready ? "" : "The custom voice is still being read.";
  if (p->choice == Choice::Other) return {};
  if (p->id == kVoiceYou) {
    return p->unread ? "Your custom voice can't be read just now. Turn it off and on again to try once more."
                     : "You have no voice yet: choose a custom voice, or take another's.";
  }
  if (p->own_file) return {};
  if (!f.on) return "Voices from your game are off, under Text-to-speech.";
  if (p->recordings == 0 || (p->use_ms == 0 && !p->ready)) return "They have no recording to speak from yet.";
  return p->ready ? "" : "It is still being taken out of your game.";
}

bool sample_ours(const SampleFacts& f, std::string_view person) {
  const SampleFacts::Person* p = person_of(f, person);
  return p != nullptr && p->ours;
}

std::string file_refusal(const SampleFacts& f) {
  return f.files.size() < kFilesMost ? "" : "200 voices are the most EldenNet keeps. Remove one first.";
}

std::string file_end_words(const FileEnded& how) {
  switch (how.end) {
    case FileEnd::Kept:
      return "Added as " + quoted(how.name) + "." +
             (how.cut ? " Its best " + clock(how.length_ms) + " are kept." : "") +
             (how.longer ? " Only its first ten minutes were read." : "");
    case FileEnd::NotKept:
      return "Added as " + quoted(how.name) +
             ", but it couldn't be saved on this PC yet. EldenNet tries again while the game runs.";
    case FileEnd::NotSound:
      return "This is no sound file that EldenNet can read. WAV, MP3, OGG, XWM and FUZ files are.";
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
      return "200 voices are the most EldenNet keeps. Remove one first.";
    case FileEnd::NoReader:
      return "EldenNet's program that reads sound files is missing. Close the game, start EldenNet.exe in the folder "
             "you unpacked and press Launch: it puts back what is missing.";
    case FileEnd::Stopped:
      return "The program that reads sound files stopped. Try once more; if it stops again, another file may work.";
  }
  return {};
}

std::string sample_refusal(const SampleFacts& f, const SampleRequest& r) {
  using What = SampleRequest::What;
  if (r.what == What::Again) return f.reader == SampleFacts::Reader::Reading ? "They are being read already." : "";
  if (r.what == What::Hear && f.hearing) return "The last one is still being read.";
  if (r.file != 0) {
    const SampleFacts::File* const file = file_of(f, r.file);
    if (file == nullptr) return "This voice isn't there any more.";
    if (r.what == What::Part) return file->parts < 2 ? "It has only this part that a voice can be made from." : "";
    if (r.what == What::Hear || r.what == What::Remove) return {};
  }
  const SampleFacts::Person* p = person_of(f, r.person);
  if (r.what == What::Hear || r.what == What::Use) {
    if (p == nullptr || f.open != r.person || !f.lines_there) return "Their recordings are still being read.";
  }
  if (r.what != What::Hear && (p == nullptr || !p->ours)) return "EldenNet doesn't speak for them.";
  switch (r.what) {
    case What::Back:
    case What::Choose:
      return {};
    case What::Turn:
    case What::TakeOff:
      return p->file == r.file ? "" : "They have another voice by now.";
    case What::Words:
      return file_of(f, p->file) != nullptr ? "" : "No custom voice is chosen here: choose one first.";
    case What::Like: {
      const SampleFacts::Person* const other = person_of(f, r.text);
      if (r.person != kVoiceYou) return "Only your own lines can have another's voice.";
      return other != nullptr && voiced(*other) ? "" : "They have no voice to give yet.";
    }
    default:
      break;
  }
  const auto line = std::find_if(f.lines.begin(), f.lines.end(),
                                 [&](const auto& l) { return l.voice == r.voice && l.which == r.which; });
  if (line == f.lines.end()) return "This recording isn't there any more.";
  if (r.what == What::Use && line->millis < kLeastMs) return "Too short to speak from: 3 seconds at least.";
  if (r.what == What::Use && line->millis > kMostMs) return "Too long to speak from: 30 seconds at most.";
  return {};
}

}  // namespace en::overlay
