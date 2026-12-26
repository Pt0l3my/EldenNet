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
  if (!p.ours) return 4;
  if (p.own_file) return 0;
  return p.choice == SampleFacts::Choice::Player ? 1 : p.recordings == 0 ? 3 : 2;
}
constexpr const char* kGroups[] = {"Your own file", "Chosen by you", "Chosen by EldenNet", "No recording in your game",
                                   "Not among those who talk with you"};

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

std::optional<SampleRequest> read_sample_id(std::string_view id) {
  const std::size_t last = id.rfind('.');
  if (last == id.npos || last == 0) return std::nullopt;
  const std::size_t mid = id.rfind('.', last - 1);
  if (mid == id.npos || mid == 0) return std::nullopt;
  const auto voice = number(id.substr(mid + 1, last - mid - 1)), which = number(id.substr(last + 1));
  if (!voice || !which) return std::nullopt;
  return SampleRequest{SampleRequest::What::Hear, std::string(id.substr(0, mid)), *voice, *which};
}

json samples_people_body(const SampleFacts& f) {
  std::vector<const SampleFacts::Person*> all;
  for (const SampleFacts::Person& p : f.people) {
    if (p.recordings != 0 || p.own_file || (p.ours && f.reader == SampleFacts::Reader::Here)) all.push_back(&p);
  }
  std::stable_sort(all.begin(), all.end(), [](const auto* a, const auto* b) {
    if (rank_of(*a) != rank_of(*b)) return rank_of(*a) < rank_of(*b);
    if (a->name.empty() != b->name.empty()) return b->name.empty();
    return a->name.empty() ? a->number < b->number : a->name < b->name;
  });
  json rows = json::array();
  for (const SampleFacts::Person* p : all) {
    std::string count = counted(p->recordings);
    if (p->ours && !p->own_file && p->choice != SampleFacts::Choice::None)
      count += " · " + seconds(p->use_ms) + " in use";
    rows.push_back(
        json{{"id", p->id}, {"name", named(*p)}, {"count", std::move(count)}, {"group", kGroups[rank_of(*p)]}});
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
  std::string s;
  if (!p->ours) {
    s = "You can listen to them. EldenNet doesn't speak for " + (p->name.empty() ? std::string("them") : p->name) + ".";
  } else if (p->own_file) {
    s = "Your own file in the recordings' folder goes before these. Take it out there to have one of them.";
  } else if (p->recordings == 0) {
    s = "Your game holds no recording of theirs. Give them a voice with a file of your own in the recordings' folder.";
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
  if (p->ours && !p->own_file && p->unsure && p->recordings != 0) {
    s += " EldenNet isn't sure that all of these are theirs. Listen, and choose another if the voice is wrong.";
  }
  return json{
      {"sentence", std::move(s)},
      {"now", json{{"columns", json::array({column("words", "Words"), column("length", "Length", {{"numeric", true}}),
                                            column("by", "Chosen by")})},
                   {"rows", std::move(now)}}},
      {"tried", tried.empty() ? json::object() : json{{"sentence", std::move(tried)}}},
      {"samples", json{{"columns", json::array({column("words", "Words", {{"tag", "mark"}, {"tag_tone", "tone"}}),
                                                column("length", "Length", {{"numeric", true}})})},
                       {"rows", std::move(rows)}}}};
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
  if (p->own_file) return {};
  if (!f.on) return "Voices from your game are off, under Text-to-speech.";
  if (p->recordings == 0 || p->choice == SampleFacts::Choice::None) return "They have no recording to speak from yet.";
  return p->ready ? "" : "It is still being taken out of your game.";
}

std::string sample_refusal(const SampleFacts& f, const SampleRequest& r) {
  using What = SampleRequest::What;
  if (r.what == What::Again) return f.reader == SampleFacts::Reader::Reading ? "They are being read already." : "";
  const SampleFacts::Person* p = person_of(f, r.person);
  if (p == nullptr || f.open != r.person || !f.lines_there) return "Their recordings are still being read.";
  if (r.what == What::Hear && f.hearing) return "The last one is still being taken out of your game.";
  if (r.what != What::Hear && !p->ours) return "EldenNet doesn't speak for them.";
  if (r.what == What::Back) return {};
  const auto line = std::find_if(f.lines.begin(), f.lines.end(),
                                 [&](const auto& l) { return l.voice == r.voice && l.which == r.which; });
  if (line == f.lines.end()) return "This recording isn't there any more.";
  if (r.what == What::Use && line->millis < kLeastMs) return "Too short to speak from: 3 seconds at least.";
  if (r.what == What::Use && line->millis > kMostMs) return "Too long to speak from: 30 seconds at most.";
  return {};
}

}  // namespace en::overlay
