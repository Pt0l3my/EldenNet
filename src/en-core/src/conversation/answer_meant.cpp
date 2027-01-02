#include "en/core/answer_meant.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/spelling.hpp"  // plain_letters
#include "en/prompt/environment.hpp"
#include "en/prompt/messages.hpp"

namespace en::core {
namespace {

using Words = std::vector<std::string>;

// Small letters and digits, without accents, as players type a name ("yes kale"); an apostrophe joins ("don't" is
// "dont"), all else parts.
Words words_of(std::string_view typed) {
  const std::string text = plain_letters(typed);
  Words out;
  std::string word;
  const auto end = [&] {
    if (!word.empty()) out.push_back(std::exchange(word, {}));
  };
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      word += c;
    } else if (c >= 'A' && c <= 'Z') {
      word += static_cast<char>(c - 'A' + 'a');
    } else if (c == '\'') {
      continue;
    } else if (text.compare(i, 3, "\xE2\x80\x99") == 0 || text.compare(i, 3, "\xE2\x80\x98") == 0) {  // curly ones
      i += 2;
    } else if (text.compare(i, 2, "\xE2\x80") == 0 || text.compare(i, 2, "\xE2\x81") == 0) {  // dashes, dots, quotes
      end();
      i += 2;
    } else if (static_cast<unsigned char>(c) >= 0x80) {
      word += c;  // a letter of another alphabet
    } else {
      end();
    }
  }
  end();
  return out;
}

bool begins(const Words& w, std::size_t at, const Words& with) {
  return !with.empty() && at + with.size() <= w.size() &&
         std::equal(with.begin(), with.end(), w.begin() + static_cast<std::ptrdiff_t>(at));
}

// How many words of the line the phrase takes from `at` on: all of its own, or none. Its words are plain ones.
std::size_t takes(const Words& line, std::size_t at, std::string_view phrase) {
  std::size_t n = 0;
  while (!phrase.empty()) {
    const std::size_t space = phrase.find(' ');
    if (at + n >= line.size() || line[at + n] != phrase.substr(0, space)) return 0;
    ++n;
    phrase = space == std::string_view::npos ? std::string_view() : phrase.substr(space + 1);
  }
  return n;
}

// The longest that fits, so that "no thank you" isn't a "no" with a rest.
std::size_t longest(const Words& line, std::size_t at, std::span<const std::string_view> of) {
  std::size_t n = 0;
  for (const std::string_view p : of) n = std::max(n, takes(line, at, p));
  return n;
}

constexpr auto kYes = std::to_array<std::string_view>({
    "yes", "yeah", "yep", "yea", "aye", "sure", "sure thing", "certainly", "of course", "indeed", "gladly", "agreed",
    "very well", "all right", "alright", "ok", "okay", "i do", "i will", "i shall", "i would", "i am", "i accept",
    "i agree", "id like that", "i would like that", "id love to", "i would love to", "so be it", "as you wish",
    "by all means", "absolutely", "with pleasure", "it is", "it would", "you may", "please do", "why not", "fine",
    "fine by me", "thats fine", "that is fine", "it is a deal", "its a deal", "deal", "definitely", "naturally",
});
// ("Not yet", "not now" and "not today" put it off: no answer by rule, unless one says so in its own words.)
constexpr auto kNo = std::to_array<std::string_view>({
    "no", "nope", "nah", "nay", "never", "not really", "not at all", "i do not",
    "i dont", "i will not", "i wont", "i would not", "i wouldnt", "i shall not", "i am not", "im not", "i refuse",
    "i decline", "i cannot", "i cant", "i would rather not", "id rather not", "rather not", "absolutely not",
    "certainly not", "of course not", "definitely not", "by no means", "no way", "not a chance", "out of the question",
    "i am not interested", "im not interested", "not interested", "it is not", "it isnt",
});
// Said beside a yes or a no, and nothing by itself.
constexpr auto kBeside = std::to_array<std::string_view>({
    "please", "thanks", "thank you", "many thanks", "my lady", "my lord", "lady", "lord", "sir", "madam", "friend",
    "my friend", "then", "well", "oh", "ah", "i think", "i think so", "i suppose", "i suppose so", "i guess", "just",
    "i say", "and",
});

enum class Leaning : std::uint8_t { None, Yes, No };

// The whole of a line as a yes or a no: nothing in it but words of the one kind, and what goes beside them.
Leaning leaning_of(const Words& line, const Words& name) {
  Leaning out = Leaning::None;
  for (std::size_t at = 0; at < line.size();) {
    const std::size_t y = longest(line, at, kYes), n = longest(line, at, kNo), b = longest(line, at, kBeside);
    if (std::max(y, n) > 0 && std::max(y, n) >= b) {
      const Leaning now = n >= y ? Leaning::No : Leaning::Yes;
      if (out != Leaning::None && out != now) return Leaning::None;  // "no, of course I will"
      out = now;
      at += std::max(y, n);
    } else if (b > 0) {
      at += b;
    } else if (std::find(name.begin(), name.end(), line[at]) != name.end()) {
      ++at;
    } else {
      return Leaning::None;
    }
  }
  return out;
}

constexpr auto kRefusing = std::to_array<std::string_view>({
    "no", "nay", "not", "never", "dont", "do not", "wont", "cannot", "cant", "refuse", "decline", "reject", "deny",
});
constexpr auto kAgreeing = std::to_array<std::string_view>({
    "yes", "aye", "accept", "agree", "certainly", "of course", "very well",
});

// What an answer of the game's leans to by its own first words, or by a refusing one among its first four.
Leaning answer_leans(const Words& answer) {
  const std::size_t head = std::min<std::size_t>(answer.size(), 4);
  for (std::size_t at = 0; at < head; ++at) {
    if (longest(answer, at, kRefusing) > 0) return Leaning::No;
  }
  return longest(answer, 0, kAgreeing) > 0 ? Leaning::Yes : Leaning::None;
}

constexpr auto kCardinals = std::to_array<std::string_view>(
    {"one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven"});

bool is_count(const std::string& w) {
  return std::find(kCardinals.begin(), kCardinals.end(), w) != kCardinals.end() ||
         std::all_of(w.begin(), w.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// Whether a question is put with a "not" in it.
bool denies(const Words& asks) {
  static constexpr auto kNots = std::to_array<std::string_view>(
      {"no", "not", "never", "nobody", "nothing", "none", "without", "cannot", "cant", "wont", "dont", "didnt", "doesnt",
       "isnt", "arent", "aint", "wasnt", "werent", "havent", "hasnt", "hadnt", "wouldnt", "couldnt", "shouldnt"});
  return std::any_of(asks.begin(), asks.end(), [](const std::string& w) {
    return std::find(kNots.begin(), kNots.end(), w) != kNots.end();
  });
}

// A line that is a number of an answer and nothing more: "2", "the second one", "number two", "the last". `counted`: the
// answers have numbers themselves, and "three" may be the three lamps of the first.
std::optional<std::size_t> by_number(const Words& line, std::size_t answers, bool counted) {
  static constexpr auto kOrdinals = std::to_array<std::string_view>(
      {"first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth", "eleventh"});
  static constexpr auto kNumbered = std::to_array<std::string_view>({"number", "answer", "option", "choice"});
  static constexpr auto kAround = std::to_array<std::string_view>(
      {"the", "please", "i", "ill", "id", "would", "will", "like", "choose", "take", "pick", "want", "say", "have"});
  const auto in = [](const auto& list, const std::string& w) {
    return std::find(list.begin(), list.end(), w) != list.end();
  };
  Words rest;
  for (const std::string& w : line) {
    if (!in(kAround, w)) rest.push_back(w);
  }
  std::optional<std::size_t> at;
  if (rest.size() == 2 && rest[1] == "one") rest.pop_back();  // "the second one"
  if (rest.size() == 1) {
    if (const auto o = std::find(kOrdinals.begin(), kOrdinals.end(), rest[0]); o != kOrdinals.end()) {
      at = static_cast<std::size_t>(o - kOrdinals.begin());
    } else if (rest[0] == "last") {
      at = answers - 1;
    } else if (answers == 2 && (rest[0] == "former" || rest[0] == "latter")) {
      at = rest[0] == "former" ? 0 : 1;
    }
  }
  if (!at) {  // a count by itself, or after "number": "I'll take one" is none
    const Words& w = line;
    const bool named = w.size() == 2 && in(kNumbered, w[0]);
    if (named || (w.size() == 1 && !counted)) {
      const std::string& n = w.back();
      if (const auto c = std::find(kCardinals.begin(), kCardinals.end(), n); c != kCardinals.end()) {
        at = static_cast<std::size_t>(c - kCardinals.begin());
      } else if (n.size() <= 2 && std::all_of(n.begin(), n.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        const std::size_t k = static_cast<std::size_t>(std::stoul(n));
        if (k > 0) at = k - 1;
      }
    }
  }
  return at && *at < answers ? at : std::nullopt;
}

// Said before an answer's own words by one who chooses it.
constexpr auto kChoosing = std::to_array<std::string_view>({
    "yes", "aye", "yeah", "sure", "ok", "okay", "all right", "alright", "very well", "of course", "certainly",
    "i will", "ill", "i shall", "i would like to", "id like to", "i would love to", "id love to", "i want to",
    "i wish to", "i choose to", "i would rather", "id rather", "i must", "i have to", "i need to", "i am here to",
    "im here to", "let me", "let us", "lets", "time to", "it is time to", "its time to", "now", "i choose", "i pick",
    "i take", "ill take", "i want", "i would like", "id like", "i", "the",
});
constexpr auto kAfter = std::to_array<std::string_view>({"now", "first", "today", "at once", "again", "if i may"});

// An answer whose own words the line has, and beside them nothing but that it is chosen: "I would like to see the lamps".
// Any other word may turn it: "I would sooner die than give the lamp away", "I leave that to you".
std::optional<std::size_t> by_words(const Words& line, const Words& name, const std::vector<Words>& answers) {
  const auto beside = [&](std::size_t from, std::size_t to, std::span<const std::string_view> some) {
    for (std::size_t at = from; at < to;) {
      const std::size_t n = std::max(longest(line, at, some), longest(line, at, kBeside));
      if (n > 0 && at + n <= to) at += n;
      else if (std::find(name.begin(), name.end(), line[at]) != name.end()) ++at;
      else return false;
    }
    return true;
  };
  std::optional<std::size_t> found;
  for (std::size_t i = 0; i < answers.size(); ++i) {
    const Words& a = answers[i];
    if (a.empty() || (a.size() == 1 && a[0].size() < 4)) continue;
    for (std::size_t at = 0; at + a.size() <= line.size(); ++at) {
      if (!begins(line, at, a) || !beside(0, at, kChoosing) || !beside(at + a.size(), line.size(), kAfter)) continue;
      if (found && *found != i) return std::nullopt;  // the words of two
      found = i;
    }
  }
  return found;
}

std::vector<proto::Message> render(std::string_view asks, std::string_view line, const proto::DecisionCall& call,
                                   std::span<const ContentFile> files) {
  std::map<std::string, std::string> mine;
  for (const ContentFile& f : files) {
    if (f.path.rfind("prompts/decisions/", 0) == 0) mine[f.path] = f.text;
  }
  if (!mine.contains(std::string(kAnswerTemplate))) return {};
  nlohmann::json options = nlohmann::json::array(), keys = nlohmann::json::array();
  for (const proto::DecisionOption& o : call.options) {
    keys.push_back(o.key);
    if (o.key != kNoAnswerKey) options.push_back({{"key", o.key}, {"text", o.text}});
  }
  const nlohmann::json context = {
      {"asks", std::string(asks)}, {"line", std::string(line)}, {"options", options}, {"keys", keys}};
  try {
    const prompt::Environment env(std::make_shared<const prompt::MemorySource>(std::move(mine)));
    std::vector<proto::Message> out;
    for (const prompt::Message& m : env.render(std::string(kAnswerTemplate), context)) {
      proto::Message msg;
      msg.role = m.role == prompt::Role::system ? proto::Role::System : proto::Role::User;
      for (const prompt::Part& p : m.parts) msg.parts.push_back(proto::Part{p.text, p.cache});
      proto::normalise(msg);
      out.push_back(std::move(msg));
    }
    return out;
  } catch (const std::exception&) {
    return {};  // the built-in layout: the call still goes, with the same records
  }
}

}  // namespace

std::optional<std::size_t> answer_meant(std::string_view line, std::span<const std::string> answers,
                                        std::string_view name, std::string_view asks) {
  const Words said = words_of(line);
  if (said.empty() || answers.empty()) return std::nullopt;
  std::vector<Words> offered;
  for (const std::string& a : answers) offered.push_back(words_of(a));
  std::optional<std::size_t> same;
  for (std::size_t i = 0; i < offered.size(); ++i) {
    if (offered[i] != said) continue;
    if (same) return std::nullopt;  // two answers of the same words
    same = i;
  }
  // "Yes?" is no yes, and "The second one?" chooses nothing. The same words as an answer that asks itself do.
  if (line.find('?') != std::string_view::npos && !(same && answers[*same].find('?') != std::string::npos)) {
    return std::nullopt;
  }
  if (same) return same;
  const bool counted = std::any_of(offered.begin(), offered.end(), [](const Words& a) {
    return std::any_of(a.begin(), a.end(), [](const std::string& w) { return is_count(w); });
  });
  if (const auto at = by_number(said, answers.size(), counted)) return at;
  if (answers.size() == 2 && !denies(words_of(asks))) {
    const Leaning first = answer_leans(offered[0]), second = answer_leans(offered[1]);
    // One of the two refuses and the other doesn't: that one is the yes, whatever its words.
    if ((first == Leaning::No) != (second == Leaning::No)) {
      const Leaning leaning = leaning_of(said, words_of(name));
      if (leaning != Leaning::None) return (leaning == Leaning::No) == (first == Leaning::No) ? 0 : 1;
    }
  }
  return by_words(said, words_of(name), offered);
}

std::optional<std::size_t> words_meant(std::string_view line, std::span<const std::string> answers,
                                       std::string_view name) {
  if (line.find('?') != std::string_view::npos) return std::nullopt;  // "Sell?" asks
  std::vector<Words> offered;
  for (const std::string& a : answers) offered.push_back(words_of(a));
  return by_words(words_of(line), words_of(name), offered);
}

proto::DecisionCall answer_call(std::string_view asks, std::span<const std::string> answers, std::string_view line,
                                std::span<const ContentFile> files) {
  proto::DecisionCall call;
  call.task = std::string(kAnswerTask);
  call.kind = proto::DecisionKind::Choice;
  call.question = "Which of these answers does the line give, if any?";
  if (!asks.empty()) call.state.push_back(proto::DecisionRecord{"the question", std::string(asks)});
  call.state.push_back(proto::DecisionRecord{"the line", std::string(line)});
  for (std::size_t i = 0; i < std::min(answers.size(), kAnswerOptionsMost); ++i) {
    call.options.push_back(proto::DecisionOption{std::to_string(i + 1), answers[i]});
  }
  call.options.push_back(proto::DecisionOption{std::string(kNoAnswerKey), "the line gives none of them"});
  call.rule = std::string(kNoAnswerKey);
  call.messages = render(asks, line, call, files);
  return call;
}

std::optional<std::size_t> answer_of(std::string_view key, std::size_t answers) noexcept {
  std::size_t n = 0;
  if (key.empty() || key.size() > 2) return std::nullopt;
  for (const char c : key) {
    if (c < '0' || c > '9') return std::nullopt;
    n = n * 10 + static_cast<std::size_t>(c - '0');
  }
  return n > 0 && n <= answers ? std::optional<std::size_t>(n - 1) : std::nullopt;
}

}  // namespace en::core
