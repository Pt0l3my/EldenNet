// The dialogue prompt's renderer (NPC §7.1 to §7.3): dialogue_prompt.hpp has the rules, README.md here the data's
// names. Every en-prompt error is caught here and answered as a PromptError: a failed render sends nothing.
#include <algorithm>
#include <array>
#include <exception>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "en/core/asked_deed.hpp"
#include "en/core/dialogue_prompt.hpp"
#include "en/core/own_harm.hpp"
#include "en/core/remind.hpp"
#include "en/prompt/environment.hpp"
#include "en/prompt/messages.hpp"
#include "en/prompt/source.hpp"

namespace en::core {

using nlohmann::json;

namespace {

constexpr std::string_view kDialogueFolder = "prompts/dialogue";
constexpr std::string_view kRegisterFolder = "prompts/registers";

PromptError refusal(PromptRefusal why, std::string detail) { return PromptError{why, std::move(detail)}; }

// ---- The record's fields, their types checked ----

class Reader {
 public:
  Reader(const json& record, std::string_view persona) : record_(record), persona_(persona) {}

  // A text field at a dotted path: null when absent or null; an error when it is anything but text.
  json text(std::string_view path, bool phrase = false) {
    const json* v = at(path);
    if (v == nullptr || v->is_null()) return nullptr;
    if (!v->is_string()) return fail(path, "is not text");
    std::string s = v->get<std::string>();
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || (phrase && s.back() == '.'))) s.pop_back();
    while (!s.empty() && (s.front() == ' ' || s.front() == '\n')) s.erase(s.begin());
    return s.empty() ? json(nullptr) : json(std::move(s));
  }

  // A list of texts: [] when absent or null.
  json texts(std::string_view path) {
    const json* v = at(path);
    json out = json::array();
    if (v == nullptr || v->is_null()) return out;
    if (!v->is_array()) return fail(path, "is not a list");
    for (const json& e : *v) {
      if (!e.is_string()) return fail(path, "holds an entry that is not text");
      if (!e.get_ref<const std::string&>().empty()) out.push_back(e);
    }
    return out;
  }

  std::optional<std::int64_t> integer(std::string_view path) {
    const json* v = at(path);
    if (v == nullptr || v->is_null()) return std::nullopt;
    if (!v->is_number_integer()) {
      fail(path, "is not a whole number");
      return std::nullopt;
    }
    return v->get<std::int64_t>();
  }

  // True or false: false when absent or null.
  bool flag(std::string_view path) {
    const json* v = at(path);
    if (v == nullptr || v->is_null()) return false;
    if (!v->is_boolean()) {
      fail(path, "is not true or false");
      return false;
    }
    return v->get<bool>();
  }

  // voice.tics: [{text, max_per_conversation}] (or a bare text, its cap 1).
  void tics(json& texts, std::vector<std::uint8_t>& caps) {
    texts = json::array();
    const json* v = at("voice.tics");
    if (v == nullptr || v->is_null()) return;
    if (!v->is_array()) {
      fail("voice.tics", "is not a list");
      return;
    }
    for (const json& e : *v) {
      if (e.is_string()) {
        texts.push_back(e);
        caps.push_back(1);
        continue;
      }
      const auto t = e.is_object() ? e.find("text") : e.end();
      if (!e.is_object() || t == e.end() || !t->is_string()) {
        fail("voice.tics", "holds an entry with no text");
        return;
      }
      std::uint8_t cap = 1;
      if (const auto m = e.find("max_per_conversation"); m != e.end()) {
        if (!m->is_number_integer() || m->get<std::int64_t>() < 1 || m->get<std::int64_t>() > 255) {
          fail("voice.tics", "holds a max_per_conversation that is not a whole number from 1");
          return;
        }
        cap = static_cast<std::uint8_t>(m->get<std::int64_t>());
      }
      texts.push_back(*t);
      caps.push_back(cap);
    }
  }

  [[nodiscard]] const std::optional<PromptError>& error() const { return error_; }

 private:
  const json* at(std::string_view path) const {
    const json* v = &record_;
    std::size_t start = 0;
    while (start <= path.size()) {
      const std::size_t dot = path.find('.', start);
      const std::string key(path.substr(start, dot == std::string_view::npos ? std::string_view::npos : dot - start));
      if (!v->is_object()) return nullptr;
      const auto it = v->find(key);
      if (it == v->end()) return nullptr;
      v = &*it;
      if (dot == std::string_view::npos) break;
      start = dot + 1;
    }
    return v;
  }

  json fail(std::string_view path, const char* problem) {
    if (!error_) {
      error_ = refusal(PromptRefusal::Template,
                       "persona " + std::string(persona_) + ": the record's " + std::string(path) + " " + problem);
    }
    return nullptr;
  }

  const json& record_;
  std::string_view persona_;
  std::optional<PromptError> error_;
};

json turns(std::span<const Turn> ts) {
  json out = json::array();
  for (const Turn& t : ts) {
    if (t.text.empty()) continue;
    out.push_back({{"tarnished", t.who == Turn::Who::Tarnished}, {"text", t.text}});
  }
  return out;
}

json strings(const std::vector<std::string>& v) {
  json out = json::array();
  for (const std::string& s : v) {
    if (!s.empty()) out.push_back(s);
  }
  return out;
}

// Block 7's knowledge lines by certainty (MEM §5.5), the one that best meets the talk last, next to the Tarnished's
// line: in each group the `always` lines, then the talk's from the least to the best (the selection gives the best
// first); and the group that holds the best of all goes last (`kb.groups`, as the template prints them).
void regroup_knowledge(json& d) {
  struct Group {
    const char* name;
    json lines = json::array();
    std::size_t always = 0;                                      // how many of them stand whatever is said
    std::size_t best = std::numeric_limits<std::size_t>::max();  // the place of the talk's best line of them
  };
  std::array<Group, 3> groups = {{{.name = "know"}, {.name = "heard"}, {.name = "believe"}}};
  const json& lines = d["kb"]["lines"];
  for (std::size_t i = 0; i < lines.size(); ++i) {
    const json& l = lines[i];
    const std::string c = l["certainty"].get<std::string>();
    Group& g = groups[c == "fact" ? 0 : c == "belief" ? 2 : 1];
    g.lines.insert(g.lines.begin() + static_cast<std::ptrdiff_t>(g.always), l["text"]);
    if (l["topic"].get<bool>()) {
      g.best = std::min(g.best, i);
    } else {
      ++g.always;
    }
  }
  for (const Group& g : groups) d["kb"][g.name] = g.lines;
  std::stable_sort(groups.begin(), groups.end(), [](const Group& a, const Group& b) { return a.best > b.best; });
  json order = json::array();
  for (Group& g : groups) {
    if (!g.lines.empty()) order.push_back({{"held", g.name}, {"lines", std::move(g.lines)}});
  }
  d["kb"]["groups"] = std::move(order);
}

json standing(const Standing& s) {
  return {{"known", strings(s.known)}, {"heard", strings(s.heard)}, {"believed", strings(s.believed)}};
}

std::string_view reminder_name(const std::optional<HardList>& r) {
  if (!r) return "";
  switch (*r) {
    case HardList::Banned:
      return "banned";
    case HardList::Promise:
      return "promise";
    case HardList::Safety:
      return "safety";
    case HardList::Light:
      return "light";
  }
  return "";
}

// ---- Trimming ----

// Where each exchange of the history starts: at each of the Tarnished's lines (persona lines before the first form
// one).
std::vector<std::size_t> exchange_starts(const json& history) {
  std::vector<std::size_t> starts;
  for (std::size_t i = 0; i < history.size(); ++i) {
    if (i == 0 || history[i]["tarnished"].get<bool>()) starts.push_back(i);
  }
  return starts;
}

proto::Message to_proto(const prompt::Message& m) {
  proto::Message out;
  switch (m.role) {
    case prompt::Role::system:
      out.role = proto::Role::System;
      break;
    case prompt::Role::user:
      out.role = proto::Role::User;
      break;
    case prompt::Role::assistant:
      out.role = proto::Role::Assistant;
      break;
  }
  for (const prompt::Part& p : m.parts) out.parts.push_back(proto::Part{p.text, p.cache});
  proto::normalise(out);
  return out;
}

std::uint32_t tokens_of(const std::vector<prompt::Message>& messages) {
  return static_cast<std::uint32_t>(prompt::estimate_tokens(messages));
}

// Block 2's name (O196): the name as given, less a trailing title. The game's name may carry the title ("Boc the
// Seamster"), which block 2's clause names apart, so it is dropped when the name ends with it (compared without regard
// to ASCII case, spaces trimmed) after a space or a comma. A name that is only the title, or one the strip would leave
// empty, stays whole; so does every name of a persona with no title.
// "I should be going", "I'll be off now", "Until we meet again": takes the first such out of the words of a line. What
// stands beside it is looked at like the rest, so "I must go to the castle" stays a matter.
bool take_leave(std::vector<std::string>& words) {
  static constexpr std::array<std::string_view, 14> kWhole = {
      "until we meet again", "until we meet", "we will meet again", "we shall meet again", "well meet again",
      "i am off", "im off", "i am leaving", "im leaving", "i am going now", "im going now", "i bid you farewell",
      "i take my leave", "i will see you"};
  static constexpr std::array<std::string_view, 14> kMust = {
      "i must", "i should", "i have to", "i need to", "i ought to", "i had better", "id better", "i had best",
      "id best", "it is time to", "its time to", "i will", "ill", "i shall"};
  constexpr std::size_t kMeans = 11;  // from here on: "I will go" may be a yes, so a bare "go" asks for a "now"
  static constexpr std::array<std::string_view, 11> kGo = {
      "be going", "be off", "be on my way", "be leaving", "get going", "take my leave", "leave you to it",
      "leave you be", "leave you", "leave", "go"};
  constexpr std::size_t kBare = 9;
  const auto at = [&](std::size_t from, std::string_view phrase) -> std::size_t {  // its words; 0 where it isn't
    std::size_t n = 0;
    while (!phrase.empty()) {
      const std::size_t end = std::min(phrase.find(' '), phrase.size());
      if (from + n >= words.size() || words[from + n] != phrase.substr(0, end)) return 0;
      phrase.remove_prefix(std::min(end + 1, phrase.size()));
      ++n;
    }
    return n;
  };
  const auto take = [&](std::size_t from, std::size_t n) {
    const auto first = words.begin() + static_cast<std::ptrdiff_t>(from);
    words.erase(first, first + static_cast<std::ptrdiff_t>(n));
    return true;
  };
  for (std::size_t i = 0; i < words.size(); ++i) {
    for (const std::string_view whole : kWhole) {
      if (const std::size_t n = at(i, whole); n != 0) return take(i, n);
    }
    for (std::size_t m = 0; m < kMust.size(); ++m) {
      std::size_t n = at(i, kMust[m]);
      if (n == 0) continue;
      bool now = false;
      for (; i + n < words.size() && (words[i + n] == "now" || words[i + n] == "really"); ++n) now = true;
      for (std::size_t g = 0; g < kGo.size(); ++g) {
        const std::size_t k = at(i + n, kGo[g]);
        if (k == 0) continue;
        now = now || (i + n + k < words.size() && words[i + n + k] == "now");
        if (g >= kBare && m >= kMeans && !now) return false;
        return take(i, n + k);
      }
    }
  }
  return false;
}

// Whether a line is a greeting, thanks or a leave-taking and nothing more: at most eight words beside the leave, no
// question, each word one of these or of the persona's own name.
bool only_courtesy(std::string_view line, std::string_view name) {
  static constexpr std::array<std::string_view, 48> kWords = {
      "hello", "hi", "hey", "greetings", "greeting", "hail", "salutations", "good", "morning", "day", "afternoon",
      "evening", "night", "well", "met", "again", "farewell", "goodbye", "bye", "until", "next", "time", "then", "now",
      "for", "later", "see", "you", "soon", "take", "care", "be", "safe", "thanks", "thank", "thee", "kindly", "very",
      "much", "so", "my", "friend", "sir", "lady", "old", "there", "to", "and"};
  static constexpr std::array<std::string_view, 15> kSays = {  // one of these must be there: "so be it then" is none
      "hello", "hi", "hey", "greetings", "hail", "salutations", "morning", "evening", "afternoon", "night", "farewell",
      "goodbye", "bye", "thanks", "thank"};
  const auto words_of = [](std::string_view s) {
    std::vector<std::string> out(1);
    for (const char c : s) {
      if ((c >= 'a' && c <= 'z') || static_cast<unsigned char>(c) >= 0x80) {
        out.back() += c;
      } else if (c >= 'A' && c <= 'Z') {
        out.back() += static_cast<char>(c - 'A' + 'a');
      } else if (!out.back().empty() && c != '\'') {
        out.emplace_back();
      }
    }
    if (out.back().empty()) out.pop_back();
    return out;
  };
  if (line.find_first_of("?0123456789") != std::string_view::npos) return false;
  std::vector<std::string> words = words_of(line);
  const std::vector<std::string> own = words_of(name);
  const bool leaves = take_leave(words);
  const auto among = [](const auto& list, const std::string& w) {
    return std::find(list.begin(), list.end(), w) != list.end();
  };
  return (leaves || !words.empty()) && words.size() <= 8 &&
         std::all_of(words.begin(), words.end(),
                     [&](const std::string& w) { return among(kWords, w) || among(own, w); }) &&
         (leaves || std::any_of(words.begin(), words.end(), [&](const std::string& w) { return among(kSays, w); }) ||
          line.find("ell met") != std::string_view::npos || line.find("ee you") != std::string_view::npos);
}

std::string name_alone(std::string_view name, const json& title) {
  const auto trimmed = [](std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return s;
  };
  const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
  const std::string_view n = trimmed(name);
  if (!title.is_string()) return std::string(name);
  const std::string_view t = trimmed(title.get_ref<const std::string&>());
  if (t.empty() || n.size() <= t.size()) return std::string(name);
  const std::string_view tail = n.substr(n.size() - t.size());
  if (!std::equal(tail.begin(), tail.end(), t.begin(), [&](char a, char b) { return lower(a) == lower(b); })) {
    return std::string(name);
  }
  std::string_view rest = n.substr(0, n.size() - t.size());
  if (rest.back() != ' ' && rest.back() != ',') return std::string(name);  // no separator: part of a word
  while (!rest.empty() && (rest.back() == ' ' || rest.back() == ',')) rest.remove_suffix(1);
  return rest.empty() ? std::string(name) : std::string(rest);
}

}  // namespace

proto::Expected<json, PromptError> dialogue_data(const DialogueContext& context) {
  const std::string persona = context.persona.empty() ? std::string("(unnamed)") : std::string(context.persona);
  if (context.record == nullptr)
    return proto::Unexpected{refusal(PromptRefusal::NoRecord, "persona " + persona + ": no record")};
  if (!context.record->is_object()) {
    return proto::Unexpected{refusal(PromptRefusal::Template, "persona " + persona + ": the record is not an object")};
  }
  Reader r(*context.record, persona);
  json p;
  p["identity"] = r.text("stage.identity");
  // Whether that field gives a name itself ("You are …"); one that only describes gets the name before it (O254).
  p["identity_names"] = p["identity"].is_string() && p["identity"].get_ref<const std::string&>().starts_with("You are ");
  p["title"] = r.text("title", true);  // O196: block 2 tells the model it is a title, not part of the name
  p["role"] = r.text("public.role", true);
  p["summary"] = r.text("public.summary");
  p["appearance"] = r.text("public.appearance");
  p["what_they_are"] = r.text("public.what_they_are", true);  // O193: block 2, as a stranger sees it
  p["personality"] = r.text("private.personality");
  p["young"] = r.flag("young");  // a child: block 3 says so (NPC §3.1)
  p["honesty"] = r.text("private.honesty", true);
  p["claims"] = r.text("private.claims");
  p["seeks"] = r.texts("private.seeks");
  p["ties"] = r.texts("private.ties");
  p["allegiance"] = r.text("private.allegiance", true);  // O193: block 3, as it would say it to a stranger
  p["ground"] = r.text("private.ground", true);  // a character's `home` (NPC §4.5); a persona's place is its stage's
  p["style"] = r.text("voice.style");
  p["examples"] = r.texts("voice.examples");
  p["cadence"] = r.text("voice.cadence");
  p["diction"] = r.text("voice.diction");
  p["deflection"] = r.text("voice.deflection");
  p["openers"] = r.texts("voice.openers");
  std::vector<std::uint8_t> tic_caps;
  json tics;
  r.tics(tics, tic_caps);
  p["tics"] = tics;
  p["instructions"] = r.text("instructions");
  const json address = r.texts("address_forms");
  p["address"] = address.empty() ? json(nullptr) : address.front();
  json also = json::array();
  for (std::size_t i = 1; i < address.size(); ++i) also.push_back(address[i]);
  p["address_also"] = also;
  json stage;
  stage["road"] = r.text("stage.road");
  stage["where"] = r.text("stage.where", true);
  stage["left"] = context.left_its_place;
  if (context.left_its_place || !context.visiting.empty()) stage["where"] = nullptr;
  stage["visiting"] = context.visiting.empty() ? json(nullptr) : json(std::string(context.visiting));
  stage["mood"] = r.text("stage.mood", true);
  stage["gist"] = r.text("stage.gist");
  const json register_name = r.text("register");
  const json pronoun = r.text("pronouns");
  const std::optional<std::int64_t> words = r.integer("reply_words_max");
  const json does = r.texts("does");  // the deeds the game itself has it do (asked_deed.hpp)
  if (r.error()) return proto::Unexpected{*r.error()};

  json d;
  d["persona"] = std::move(p);
  d["stage"] = std::move(stage);
  d["name"] = std::string(context.name);
  d["name_alone"] = name_alone(context.name, d["persona"]["title"]);  // block 2's: no trailing title (O196)
  std::string reg = register_name.is_null() ? std::string("formal") : register_name.get<std::string>();
  if (std::find(kRegisters.begin(), kRegisters.end(), reg) == kRegisters.end()) {
    return proto::Unexpected{
        refusal(PromptRefusal::Template, "persona " + persona + ": the record's register is not one of the five")};
  }
  d["register"] = reg;
  const std::string pr = pronoun.is_null() ? std::string("they") : pronoun.get<std::string>();
  const char* possessive = pr == "he"     ? "his"
                           : pr == "she"  ? "her"
                           : pr == "it"   ? "its"
                           : pr == "they" ? "their"
                                          : nullptr;
  if (possessive == nullptr) {
    return proto::Unexpected{
        refusal(PromptRefusal::Template, "persona " + persona + ": the record's pronouns is not he, she, they or it")};
  }
  d["pronoun"] = pr;
  d["possessive"] = possessive;
  const bool reply = context.unasked == nullptr && context.taken == nullptr;
  const Passage* passage = reply ? context.passage : nullptr;
  const std::int64_t words_max = std::clamp<std::int64_t>(words.value_or(40), 10, 60);
  d["words_max"] = passage != nullptr ? words_for(*passage, static_cast<std::uint16_t>(words_max)) : words_max;
  d["passage"] = passage != nullptr ? passage->text() : std::string();
  d["standing"] = {{"tied", standing(context.tied)}, {"land", standing(context.land)}};
  d["earlier"] = turns(context.earlier);
  d["earlier_moved_on"] = context.earlier_moved_on;
  d["history"] = turns(context.history);
  // Block 8's parts (memory.hpp), each keepsake with its weight and protection for the trim (MEM §4.4).
  json tarnished = {{"shown", context.tarnished != nullptr}, {"looks", ""}, {"facts", json::array()},
                    {"disposition", ""},     {"feeling", ""},
                    {"lived", json::array()},
                    {"summary", ""},  {"settled", json::array()},
                    {"seen", json::array()}, {"proved", json::array()},
                    {"said", json::array()}, {"heard", json::array()}, {"others", json::array()},
                    {"reminded", json::array()},
                    {"spoken", false}};
  if (const TarnishedBlock* t = context.tarnished) {
    tarnished["looks"] = t->looks;
    tarnished["spoken"] = t->spoken;
    tarnished["facts"] = t->facts;
    tarnished["disposition"] = t->disposition;
    tarnished["feeling"] = t->feeling;
    tarnished["lived"] = t->lived;
    tarnished["summary"] = t->summary;
    tarnished["settled"] = t->settled;
    const auto lines = [](const std::vector<TarnishedBlock::Line>& g) {
      json a = json::array();
      for (const auto& l : g) {
        a.push_back({{"text", l.text}, {"weight", l.weight}, {"protect", l.protect}, {"fallen", l.fallen},
                     {"whose", l.whose.empty() ? std::string() : " (" + l.whose + ")"}});
      }
      return a;
    };
    tarnished["seen"] = lines(t->seen);
    tarnished["proved"] = lines(t->proved);
    tarnished["said"] = lines(t->said);
    tarnished["heard"] = lines(t->heard);
    tarnished["others"] = lines(t->others);
    tarnished["reminded"] = lines(t->reminded);
  }
  d["tarnished"] = std::move(tarnished);
  // Block 7's knowledge lines: `kb.lines` keeps the selection's order for the trim; the three groups are what the
  // template prints (regroup_knowledge).
  json kb_lines = json::array();
  for (const KnowledgeText& l : context.knowledge) {
    if (l.text.empty()) continue;
    kb_lines.push_back({{"certainty", l.certainty}, {"text", l.text}, {"topic", l.topic}});
  }
  d["kb"] = {{"lines", std::move(kb_lines)}};
  regroup_knowledge(d);
  d["asked"] = {{"unknown", json::array()}};
  for (const std::string& title : context.asked_unknown) d["asked"]["unknown"].push_back(title);
  json self = json::array();
  for (const std::string& l : context.self_lines) {
    if (!l.empty()) self.push_back(l);
  }
  d["persona"]["self"] = std::move(self);
  d["since_line"] = context.since_line;
  d["cue"] = {{"why", context.cue_why}, {"short", context.cue_short}, {"label", context.cue_label},
              {"line", context.cue_line}};
  const Scene& s = context.scene;
  json nearby = json::array();
  for (const std::string& n : s.nearby) {
    if (!n.empty() && nearby.size() < 4) nearby.push_back(n);
  }
  json just_now = json::array();
  for (const std::string& n : s.just_now) {
    if (!n.empty() && just_now.size() < 3) just_now.push_back(n);
  }
  d["scene"] = {{"place", s.place},    {"time_word", s.time_word}, {"weather_word", s.weather_word},
                {"nearby", nearby},    {"tarnished", s.tarnished}, {"before", s.before},
                {"just_now", just_now}, {"you_now", s.you_now}};
  json recap = json::array();
  const std::size_t from = context.recap.size() > 3 ? context.recap.size() - 3 : 0;
  for (std::size_t i = from; i < context.recap.size(); ++i) {
    if (!context.recap[i].empty()) recap.push_back(context.recap[i]);
  }
  d["recap"] = recap;
  // Lines that only greet, thank or take leave take nothing for granted, so block 11 leaves the Recall ask out
  // (the owner's reading of the prompts, 2026-12-25; O181).
  d["pleasantry"] = !context.recap.empty() &&
                    std::all_of(context.recap.begin(), context.recap.end(),
                                [&](const std::string& l) { return only_courtesy(l, context.name); });
  // One that speaks of ending or hurting themselves comes before everything else of the turn (own_harm.hpp).
  d["earnest"] = std::any_of(context.recap.begin(), context.recap.end(), speaks_of_own_harm);
  // And one that asks for a deed no talk can do: which (asked_deed.hpp), or empty; the newest that does counts. A deed
  // the game itself has them do is none (the record's `does`).
  d["asked_deed"] = "";
  for (auto line = context.recap.rbegin(); line != context.recap.rend(); ++line) {
    const std::string_view deed = name_of(asked_deed(*line));
    if (deed.empty()) continue;
    const bool its_own = std::any_of(does.begin(), does.end(), [&](const json& e) { return e == json(deed); });
    if (!its_own) d["asked_deed"] = deed;
    break;
  }
  // Block 11 carries one tic note at most, the newest (WHY§388): the tally's `spent`, else the last tic at its cap.
  const auto at_cap = [&](std::size_t i) {
    return i < tics.size() && i < context.tally.tics.size() && context.tally.tics[i] >= tic_caps[i];
  };
  std::optional<std::size_t> newest;
  if (context.tally.spent && at_cap(*context.tally.spent)) {
    newest = *context.tally.spent;
  } else {
    for (std::size_t i = 0; i < tics.size(); ++i) {
      if (at_cap(i)) newest = i;
    }
  }
  json spent = json::array();
  if (newest) spent.push_back(tics[*newest]);
  d["spent_tics"] = spent;
  // The persona's ready-made words are lent on a turn, never shown in a standing block (the owner's test, 2026-12-25:
  // offered there as "may", an opener came in nearly every reply): an opener on one turn in five, a saying on one in
  // eight and once a talk, never both, and none for a line of the persona's own or one that has a passage to tell.
  const auto spoken = static_cast<std::uint32_t>(
      std::count_if(context.history.begin(), context.history.end(),
                    [](const Turn& t) { return t.who == Turn::Who::Persona; }));
  const auto on = [&](std::uint32_t every, std::uint32_t step) {
    return (context.talk * step + spoken) % every == every - 1;
  };
  const json& openers = d["persona"]["openers"];  // the record moved there above
  const LintTally& tally = context.tally;
  d["lent_opener"] = nullptr;
  d["lent_saying"] = nullptr;
  if (reply && passage == nullptr) {
    if (!openers.empty() && (!tally.opener || tally.since_opener >= 2) && on(5, 3)) {
      std::size_t i = (context.talk + spoken / 5) % openers.size();
      if (tally.opener && *tally.opener == i) i = (i + 1) % openers.size();
      d["lent_opener"] = openers[i];
    } else if (!tics.empty() && on(8, 5) &&
               std::all_of(tally.tics.begin(), tally.tics.end(), [](std::uint8_t n) { return n == 0; })) {
      d["lent_saying"] = tics[context.talk % tics.size()];
    }
  }
  d["reminder"] = std::string(reminder_name(context.reminder));
  d["actions_block"] = "";  // the seams for actions (DESIGN §13): empty in v1
  d["actions_tail"] = "";
  // The own-initiative task (unasked.hpp; NPC §7.8): its names always present, empty for a reply.
  const UnaskedTask none;
  const UnaskedTask& u = context.unasked != nullptr ? *context.unasked : none;
  d["unasked"] = {{"motive", u.motive},           {"about", u.about}, {"motive_line", u.motive_line},
                  {"to_whom", u.to_whom}, {"words", context.unasked ? u.words : 0}};
  // And the game's own line in the person's own words (taken_task.hpp; proposal 0018 §4).
  const TakenTask no_line;
  const TakenTask& t = context.taken != nullptr ? *context.taken : no_line;
  d["taken"] = {{"words", t.words}, {"again", t.again}, {"after", t.after}, {"answered", t.answered}, {"most", t.most}};
  return d;
}

// Which of block 11's forms a context asks for.
enum class TaskForm : std::uint8_t { Reply, Unasked, Taken };
TaskForm form_of(const DialogueContext& c) noexcept {
  return c.taken != nullptr ? TaskForm::Taken : c.unasked != nullptr ? TaskForm::Unasked : TaskForm::Reply;
}
constexpr std::array<std::string_view, 3> kTaskParts = {"11_task", "11_unasked", "11_taken"};

struct DialoguePrompt::Impl {
  explicit Impl(std::shared_ptr<const prompt::TemplateSource> source) : env(std::move(source)) {}
  prompt::Environment env;
  std::array<std::string, kBlockCount> parts;  // each block's template name
  std::array<std::string, 3> tasks;            // by form: block 11's others, if the pack has them (NPC §7.8)

  // A block's messages; none for a block that renders nothing (a clause left out whole, §7.1), which en-prompt answers
  // as an error of its own, after rendering, for a prompt that it is not here. An own line renders nothing for block 10
  // and its task part for block 11.
  std::vector<prompt::Message> block(std::size_t i, const json& data, TaskForm form = TaskForm::Reply) const {
    const bool own = form != TaskForm::Reply;
    if (own && i == static_cast<std::size_t>(Block::Recap)) return {};
    const std::string& other = tasks[static_cast<std::size_t>(form)];
    const bool task = own && i == static_cast<std::size_t>(Block::Task);
    if (task && other.empty()) {
      throw std::runtime_error("prompts/dialogue/ has no part " +
                               std::string(kTaskParts[static_cast<std::size_t>(form)]));
    }
    try {
      return env.render(task ? other : parts[i], data);
    } catch (const prompt::TemplateError& e) {
      if (e.message() == "the prompt rendered no messages" && e.trace().empty()) return {};
      throw;
    }
  }
};

DialoguePrompt::DialoguePrompt(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
DialoguePrompt::~DialoguePrompt() = default;

proto::Expected<std::unique_ptr<DialoguePrompt>, PromptError> DialoguePrompt::load(
    const std::map<std::string, std::string>& templates) {
  try {
    std::map<std::string, std::string> mine;
    for (const auto& [name, text] : templates) {
      if (name.rfind("prompts/", 0) == 0 || name.rfind("prompts\\", 0) == 0) mine.emplace(name, text);
    }
    auto source = std::make_shared<const prompt::MemorySource>(std::move(mine));
    auto impl = std::make_unique<Impl>(source);
    const std::optional<std::vector<std::string>> files = source->files(kDialogueFolder);
    if (!files) return proto::Unexpected{refusal(PromptRefusal::Template, "the pack has no prompts/dialogue/")};
    for (const std::string& f : *files) {
      const std::string_view base = std::string_view(f).substr(f.rfind('/') + 1);
      // Block 11's other forms, the own-initiative task (NPC §7.8) and the game's own line (proposal 0018 §4), are
      // parts of their own, optional.
      std::size_t form = 0;
      for (std::size_t i = 1; i < kTaskParts.size(); ++i) form = base.rfind(kTaskParts[i], 0) == 0 ? i : form;
      if (form != 0) {
        if (!impl->tasks[form].empty()) {
          return proto::Unexpected{refusal(PromptRefusal::Template,
                                           "prompts/dialogue/ has two parts " + std::string(kTaskParts[form]))};
        }
        impl->tasks[form] = f.find('/') == std::string::npos ? std::string(kDialogueFolder) + "/" + f : f;
        continue;
      }
      const std::size_t underscore = base.find('_');
      const std::string_view number = base.substr(0, underscore == std::string_view::npos ? 0 : underscore);
      bool known = false;
      for (std::size_t i = 0; i < kBlockCount; ++i) {
        if (kBlocks[i].number != number) continue;
        if (!impl->parts[i].empty()) {
          return proto::Unexpected{
              refusal(PromptRefusal::Template, "prompts/dialogue/ has two parts " + std::string(number))};
        }
        impl->parts[i] = f.find('/') == std::string::npos ? std::string(kDialogueFolder) + "/" + f : f;
        known = true;
      }
      const bool numbered = !number.empty() && number.front() >= '0' && number.front() <= '9';
      if (!known && numbered) {
        return proto::Unexpected{refusal(
            PromptRefusal::Template,
            "prompts/dialogue/ has a part " + std::string(number) + " that is no block of the dialogue prompt")};
      }
    }
    for (std::size_t i = 0; i < kBlockCount; ++i) {
      if (impl->parts[i].empty()) {
        return proto::Unexpected{
            refusal(PromptRefusal::Template, "prompts/dialogue/ has no part " + std::string(kBlocks[i].number))};
      }
    }
    for (const std::string_view r : kRegisters) {
      const std::string name = std::string(kRegisterFolder) + "/" + std::string(r);
      if (source->find(name + ".md") != prompt::TemplateSource::Entry::file) {
        return proto::Unexpected{refusal(PromptRefusal::Template, "the pack has no " + name + ".md")};
      }
    }
    // The dialogue folder against the data's names, every branch: an unknown name is an error at load.
    const json sample = {{"stage", json::object()}};
    DialogueContext probe;
    probe.persona = "lint";
    probe.record = &sample;
    auto data = dialogue_data(probe);
    if (!data) return proto::Unexpected{data.error()};
    std::vector<prompt::Finding> findings = impl->env.lint(kDialogueFolder, &*data);
    for (const std::string_view r : kRegisters) {  // named by a computed name, so the folder's lint does not reach them
      if (!findings.empty()) break;
      findings = impl->env.lint(std::string(kRegisterFolder) + "/" + std::string(r) + ".md", &*data);
    }
    if (!findings.empty()) {
      return proto::Unexpected{refusal(PromptRefusal::Template, prompt::to_string(findings.front()))};
    }
    return std::unique_ptr<DialoguePrompt>(new DialoguePrompt(std::move(impl)));
  } catch (const prompt::TemplateError& e) {
    return proto::Unexpected{refusal(PromptRefusal::Template, e.what())};
  } catch (const std::exception& e) {
    return proto::Unexpected{
        refusal(PromptRefusal::Template, std::string("the templates could not load: ") + e.what())};
  }
}

proto::Expected<RenderedPrompt, PromptError> DialoguePrompt::render(const DialogueContext& context) const {
  auto r = report(context);
  if (!r) return proto::Unexpected{std::move(r.error())};
  return std::move(r->prompt);
}

proto::Expected<std::uint32_t, PromptError> DialoguePrompt::block_tokens(const DialogueContext& context,
                                                                         Block block) const {
  auto data = dialogue_data(context);
  if (!data) return proto::Unexpected{std::move(data.error())};
  const std::string persona = context.persona.empty() ? std::string("(unnamed)") : std::string(context.persona);
  try {
    return tokens_of(impl_->block(static_cast<std::size_t>(block), *data, form_of(context)));
  } catch (const std::exception& e) {
    return proto::Unexpected{refusal(PromptRefusal::Template, "persona " + persona + ": " + e.what())};
  }
}

bool DialoguePrompt::has_unasked() const noexcept {
  return !impl_->tasks[static_cast<std::size_t>(TaskForm::Unasked)].empty();
}
bool DialoguePrompt::has_taken() const noexcept {
  return !impl_->tasks[static_cast<std::size_t>(TaskForm::Taken)].empty();
}

proto::Expected<PromptReport, PromptError> DialoguePrompt::report(const DialogueContext& context) const {
  auto data_or = dialogue_data(context);
  if (!data_or) return proto::Unexpected{std::move(data_or.error())};
  json data = std::move(*data_or);
  const std::string persona = context.persona.empty() ? std::string("(unnamed)") : std::string(context.persona);
  try {
    std::array<std::vector<prompt::Message>, kBlockCount> blocks;
    std::array<std::uint32_t, kBlockCount> tokens{};
    const TaskForm form = form_of(context);
    const auto render_block = [&](std::size_t i) {
      blocks[i] = impl_->block(i, data, form);
      tokens[i] = tokens_of(blocks[i]);
    };
    for (std::size_t i = 0; i < kBlockCount; ++i) render_block(i);
    const auto assembled = [&] {
      std::vector<prompt::Message> all;
      for (const Block at : kPromptOrder) {
        const std::vector<prompt::Message>& b = blocks[static_cast<std::size_t>(at)];
        all.insert(all.end(), b.begin(), b.end());
      }
      return prompt::merge_same_role(std::move(all));
    };
    PromptReport report;
    constexpr std::size_t kHistory = static_cast<std::size_t>(Block::History);
    constexpr std::size_t kScene = static_cast<std::size_t>(Block::Scene);
    // One step of block 6's trim: the previous conversation's oldest line, else this one's oldest exchange.
    const auto trim_history = [&]() -> bool {
      json& earlier = data["earlier"];
      if (!earlier.empty()) {
        earlier.erase(earlier.begin());
        ++report.earlier_trimmed;
        return true;
      }
      json& history = data["history"];
      const std::vector<std::size_t> starts = exchange_starts(history);
      if (starts.size() <= kKeptExchanges) return false;
      history.erase(history.begin(), history.begin() + static_cast<std::ptrdiff_t>(starts[1]));
      ++report.exchanges_trimmed;
      return true;
    };
    // One step of block 8's trim (MEM §4.4): what is remembered of others first, the lightest last in it, then the
    // lightest keepsake that is not the protected one, then of what the moment brings back the farthest from it.
    constexpr std::size_t kTarnished = static_cast<std::size_t>(Block::Tarnished);
    const auto trim_tarnished = [&]() -> bool {
      if (json& others = data["tarnished"]["others"]; !others.empty()) {
        others.erase(others.size() - 1);
        return true;
      }
      json* group = nullptr;
      std::size_t at = 0;
      for (const char* g : {"seen", "proved", "said", "heard"}) {
        json& lines = data["tarnished"][g];
        for (std::size_t i = lines.size(); i-- > 0;) {
          if (lines[i]["protect"].get<bool>()) continue;
          if (group == nullptr || lines[i]["weight"].get<double>() < (*group)[at]["weight"].get<double>()) {
            group = &lines;
            at = i;
          }
          break;
        }
      }
      if (group == nullptr) {
        json& reminded = data["tarnished"]["reminded"];
        if (reminded.empty()) return false;
        reminded.erase(reminded.begin());
        return true;
      }
      group->erase(group->begin() + static_cast<std::ptrdiff_t>(at));
      return true;
    };
    // One step of block 7's trim (NPC §7.3, priority 3): the last of the lines the talk chose. The since-line, the
    // cue and the `always` lines are never trimmed.
    constexpr std::size_t kKnowledge = static_cast<std::size_t>(Block::Knowledge);
    const auto trim_topic = [&]() -> bool {
      json& lines = data["kb"]["lines"];
      for (std::size_t i = lines.size(); i-- > 0;) {
        if (!lines[i]["topic"].get<bool>()) continue;
        lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(i));
        regroup_knowledge(data);
        ++report.topics_trimmed;
        return true;
      }
      return false;
    };
    const auto trim_nearby = [&]() -> bool {
      json& nearby = data["scene"]["nearby"];
      if (nearby.empty()) return false;
      nearby.erase(nearby.end() - 1);
      ++report.nearby_trimmed;
      return true;
    };
    while (tokens[kHistory] > kBlocks[kHistory].cap && trim_history()) render_block(kHistory);
    while (tokens[kScene] > kBlocks[kScene].cap && trim_nearby()) render_block(kScene);
    while (tokens[kKnowledge] > kBlocks[kKnowledge].cap && trim_topic()) render_block(kKnowledge);
    std::vector<prompt::Message> all = assembled();
    const json& note = data["persona"]["instructions"];
    const std::uint32_t note_room = note.is_string() && !note.get_ref<const std::string&>().empty() ? kNoteRoom : 0;
    // What the moment brings back has room of its own, a memory's for each, so that nothing else is cut for it.
    const std::uint32_t memory_room = kRemindedRoom * static_cast<std::uint32_t>(data["tarnished"]["reminded"].size());
    while (tokens_of(all) > kPromptTarget + note_room + memory_room) {
      if (trim_history()) {
        render_block(kHistory);
      } else if (trim_tarnished()) {
        render_block(kTarnished);
      } else if (trim_topic()) {
        render_block(kKnowledge);
      } else if (trim_nearby()) {
        render_block(kScene);
      } else {
        break;
      }
      all = assembled();
    }
    const std::uint32_t total = tokens_of(all);
    if (total > kPromptHardCap + note_room + memory_room) {
      return proto::Unexpected{refusal(PromptRefusal::OverCap, "persona " + persona + ": about " +
                                                                   std::to_string(total) + " tokens after every trim")};
    }
    for (std::size_t i = 0; i < kBlockCount; ++i) {
      // Block 11's other forms have caps of their own (NPC §7.8).
      const bool task = kBlocks[i].block == Block::Task;
      const std::uint32_t cap = task && form == TaskForm::Taken     ? kTakenCap
                                : task && form == TaskForm::Unasked ? kUnaskedCap
                                : kBlocks[i].cap + (kBlocks[i].block == Block::Voice ? note_room : 0) +
                                      (kBlocks[i].block == Block::Tarnished ? memory_room : 0) +
                                      (task && context.passage != nullptr ? kPassageRoom : 0) +
                                      (task && !data["asked_deed"].get_ref<const std::string&>().empty() ? kDeedRoom : 0);
      report.blocks[i] = BlockReport{kBlocks[i].block, tokens[i], tokens[i] > cap};
    }
    for (const prompt::Message& m : all) report.prompt.messages.push_back(to_proto(m));
    report.prompt.tokens = total;
    report.prompt.topics_trimmed = report.topics_trimmed;
    return report;
  } catch (const prompt::TemplateError& e) {
    return proto::Unexpected{refusal(PromptRefusal::Template, "persona " + persona + ": " + e.what())};
  } catch (const std::exception& e) {
    return proto::Unexpected{refusal(PromptRefusal::Template, "persona " + persona + ": " + e.what())};
  }
}

}  // namespace en::core
