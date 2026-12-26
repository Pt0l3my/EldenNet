#include "own_words.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>
#include <system_error>
#include <utility>

#include "devkit_cmd.hpp"
#include "en/dk/bnd4.hpp"
#include "en/dk/text.hpp"
#include "shared.hpp"
#include "words.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using namespace words;

constexpr std::uint64_t kMaxFile = 8ull << 20;
constexpr std::size_t kMaxFiles = 20'000;
constexpr int kDeepest = 12;
constexpr auto kEndings = std::to_array<std::string_view>(
    {".toml", ".md", ".txt", ".prompt", ".j2", ".json", ".html", ".js", ".css", ".cpp", ".hpp", ".py"});

constexpr unsigned char at(std::string_view s, std::size_t i) noexcept {
  return i < s.size() ? static_cast<unsigned char>(s[i]) : 0;
}

bool is_text(const fs::path& path) {
  const fs::path::string_type name = path.filename().native();
  return std::any_of(kEndings.begin(), kEndings.end(), [&](std::string_view end) {
    return name.size() > end.size() && std::equal(end.rbegin(), end.rend(), name.rbegin(), [](char a, auto b) {
             return b == static_cast<fs::path::value_type>(a);
           });
  });
}

// A name as the report can hold it: small letters, digits and underscores, the first a letter.
std::string label_of(const fs::path& name) {
  std::string out;
  for (const auto c : name.native()) {
    if (out.size() == gal::report::kMaxLabelBytes) break;
    const auto is = [&](char from, char to) {
      return c >= static_cast<fs::path::value_type>(from) && c <= static_cast<fs::path::value_type>(to);
    };
    if (is('A', 'Z')) {
      out.push_back(static_cast<char>(static_cast<char>(c) - 'A' + 'a'));
    } else {
      out.push_back(is('a', 'z') || is('0', '9') ? static_cast<char>(c) : '_');
    }
  }
  if (out.empty() || out.front() < 'a' || out.front() > 'z') out.insert(0, 1, 'x');
  if (out.size() > gal::report::kMaxLabelBytes) out.pop_back();
  return out;
}

struct Source {
  fs::path path;
  std::vector<std::string> name;
};

void find_ours(const fs::path& place, std::vector<Source>& out, bool& cut) {
  std::error_code ec;
  if (fs::is_regular_file(place, ec)) {
    out.push_back({place, {label_of(place.filename())}});
    return;
  }
  std::vector<fs::path> found;
  fs::recursive_directory_iterator at(place, fs::directory_options::skip_permission_denied, ec), end;
  cut = cut || ec;
  for (; !ec && at != end; at.increment(ec)) {
    if (out.size() + found.size() == kMaxFiles) {
      cut = true;
      break;
    }
    const auto name = at->path().filename().native();
    if (at.depth() >= kDeepest || (!name.empty() && name.front() == static_cast<fs::path::value_type>('.'))) {
      at.disable_recursion_pending();
      continue;
    }
    std::error_code of_this;
    if (is_text(at->path()) && at->is_regular_file(of_this)) found.push_back(at->path());
  }
  cut = cut || ec;
  std::sort(found.begin(), found.end());  // the same number for a file, whatever order the system gives them in
  for (fs::path& path : found) {
    Source s{std::move(path), {}};
    for (const fs::path& part : s.path.lexically_relative(place)) s.name.push_back(label_of(part));
    out.push_back(std::move(s));
  }
}

constexpr auto kKeys = std::to_array<Key>({
    B("complete"), U("millis"), O("game"), U("file_bytes"), B("has_version"), A("file_version", Type::Unsigned),
    U("archives"), U("usable"), B("oodle"), U("system_error"),
    U("words_on_end"), U("files"), U("not_read"), B("cut"), U("own_words"),
    U("binders"), U("not_there"), U("tables"), U("texts"), W("fault", kFaultWords),
    A("found"), A("file", Type::Label), U("line"), U("word"), U("words"), B("whole"), B("name"),
});
constexpr gal::report::Vocabulary kVocabulary{"devkit_words", 1, kKeys, 4u << 20};
constexpr std::size_t kMostFound = 10'000;  // in the report; the log says how many there were

}  // namespace

const gal::report::Vocabulary& words_vocabulary() noexcept { return kVocabulary; }

std::vector<TextWord> words_of(std::string_view s) {
  std::vector<TextWord> out;
  std::uint32_t line = 1, place = 0;
  std::string word;
  std::uint32_t word_line = 1;
  const auto end_word = [&] {
    if (word.empty()) return;
    out.push_back({std::exchange(word, {}), word_line, ++place});
  };
  const auto letter = [&](unsigned char c) {
    if (word.empty()) word_line = line;
    word.push_back(static_cast<char>(c));
  };
  for (std::size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = at(s, i);
    if (c == '\n') {
      end_word();
      ++line;
      place = 0;
    } else if (c >= 'A' && c <= 'Z') {
      letter(static_cast<unsigned char>(c - 'A' + 'a'));
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      letter(c);
    } else if (c == '\'') {
      continue;
    } else if (c == '\\') {
      end_word();
      if (at(s, i + 1) != '\n') ++i;
    } else if (c < 0x80) {
      end_word();
    } else if (c == 0xe2 && at(s, i + 1) >= 0x80 && at(s, i + 1) <= 0x83) {  // general punctuation and what is by it
      const bool apostrophe = at(s, i + 1) == 0x80 && (at(s, i + 2) == 0x98 || at(s, i + 2) == 0x99);
      if (!apostrophe) end_word();
      i += 2;
    } else if (c == 0xc2 || (c == 0xe3 && at(s, i + 1) == 0x80)) {  // the marks above plain letters; wide marks
      end_word();
      i += c == 0xc2 ? 1 : 2;
    } else if (c == 0xc3) {  // the letters with accents: a capital is 0x20 below its small one
      const unsigned char d = at(s, ++i);
      letter(c);
      if (d != 0) letter(d >= 0x80 && d <= 0x9e && d != 0x97 ? static_cast<unsigned char>(d + 0x20) : d);
    } else {
      letter(c);
    }
  }
  end_word();
  return out;
}

bool reads_as_name(std::string_view s) {
  constexpr std::size_t kNameWords = 10;
  constexpr auto kClosing = std::to_array<std::string_view>(
      {" ", "\t", "\"", "'", ")", "]", "\xe2\x80\x99", "\xe2\x80\x9d", "\xc2\xbb", "\xc2\xa0"});
  constexpr auto kEnding = std::to_array<std::string_view>(
      {".", "!", "?", ",", ";", ":", "-", ">", "\xe2\x80\xa6", "\xe2\x80\x93", "\xe2\x80\x94", "\xe2\x80\x95"});
  const auto ends = [&](std::string_view with) { return s.ends_with(with); };
  while (true) {
    const auto closing = std::find_if(kClosing.begin(), kClosing.end(), ends);
    if (closing == kClosing.end()) break;
    s.remove_suffix(closing->size());
  }
  return s.find('\n') == std::string_view::npos && std::none_of(kEnding.begin(), kEnding.end(), ends) &&
         words_of(s).size() <= kNameWords;
}

void OwnWords::add(std::string_view text) {
  if (!all_.empty()) {
    all_.push_back(0);
    places_.push_back({});
  }
  for (TextWord& w : words_of(text)) {
    const auto [it, first] = numbers_.try_emplace(std::move(w.word), static_cast<std::uint32_t>(numbers_.size() + 1));
    all_.push_back(it->second);
    places_.push_back({files_, w.line, w.place});
    ++words_;
  }
  ++files_;
  sorted_out_ = false;
}

std::uint64_t OwnWords::key(const std::uint32_t* six) noexcept {
  std::uint64_t h = 0x9e3779b97f4a7c15ull;
  for (std::size_t i = 0; i < kWordsOnEnd; ++i) h = (h ^ six[i]) * 0x100000001b3ull + (h >> 29);
  return h;
}

void OwnWords::sort_out() {
  sixes_.clear();
  std::size_t on_end = 0;
  for (std::size_t i = 0; i < all_.size(); ++i) {
    on_end = all_[i] == 0 ? 0 : on_end + 1;
    if (on_end < kWordsOnEnd) continue;
    const std::size_t first = i + 1 - kWordsOnEnd;
    sixes_[key(&all_[first])].push_back(static_cast<std::uint32_t>(first));
  }
  sorted_out_ = true;
}

void OwnWords::compare(std::string_view text, std::uint64_t which) {
  if (!sorted_out_) sort_out();
  std::vector<std::uint32_t> theirs;
  for (const TextWord& w : words_of(text)) {
    const auto it = numbers_.find(w.word);
    theirs.push_back(it == numbers_.end() ? 0 : it->second);
  }
  for (std::size_t j = 0; j + kWordsOnEnd <= theirs.size(); ++j) {
    const auto met = sixes_.find(key(&theirs[j]));
    if (met == sixes_.end()) continue;
    for (const std::uint32_t p : met->second) {
      if (p > 0 && j > 0 && all_[p - 1] != 0 && all_[p - 1] == theirs[j - 1]) continue;  // told from its first word on
      std::uint32_t n = 0;
      while (p + n < all_.size() && j + n < theirs.size() && all_[p + n] != 0 && all_[p + n] == theirs[j + n]) ++n;
      if (n < kWordsOnEnd) continue;  // two sixes with one key
      Found& f = found_[p];
      if (n > f.words) f.whole = f.line = false;  // what was as long as it is no longer the longest
      if (n >= f.words && n == theirs.size()) {
        f.whole = true;
        f.line = f.line || !reads_as_name(text);
      }
      f.words = std::max(f.words, n);
      const auto at = std::lower_bound(f.texts.begin(), f.texts.end(), which);
      if (at == f.texts.end() || *at != which) f.texts.insert(at, which);
    }
  }
}

std::vector<Stretch> OwnWords::stretches() const {
  std::vector<std::uint32_t> begins;
  begins.reserve(found_.size());
  for (const auto& [p, f] : found_) begins.push_back(p);
  std::sort(begins.begin(), begins.end());
  std::vector<Stretch> out;
  std::uint64_t end = 0;
  for (const std::uint32_t p : begins) {
    const Found& f = found_.at(p);
    if (std::uint64_t{p} + f.words <= end) continue;
    end = std::uint64_t{p} + f.words;
    const Place& at = places_[p];
    out.push_back({at.file, at.line, at.place, f.words, static_cast<std::uint32_t>(f.texts.size()), f.whole,
                   f.whole && !f.line});
  }
  return out;
}

WordsCheck check_words(const GameFiles& files, const std::vector<fs::path>& ours, std::string_view language) {
  const Clock::time_point begin = Clock::now();
  WordsCheck out;
  std::vector<Source> sources;
  for (const fs::path& place : ours) find_ours(place, sources, out.cut);
  OwnWords own;
  for (Source& s : sources) {
    const auto bytes = read_file(s.path, kMaxFile);
    // SAFETY: a byte vector's storage seen as characters, its own length.
    own.add(bytes ? std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()) : std::string_view{});
    out.ours.push_back({std::move(s.name), bytes.has_value()});
  }
  out.own_words = own.words();
  const auto met = [&](const Fault& fault) {
    if (!out.fault) out.fault = fault;
  };
  for (const TextLayer layer : {TextLayer::Base, TextLayer::First, TextLayer::Second}) {
    for (const TextBinder binder : {TextBinder::Items, TextBinder::Menus}) {
      const auto bytes = files.read(text_path(language, binder, layer));
      if (!bytes) {
        ++out.not_there;
        // An expansion's binders may be missing: the base game's may not.
        if (layer == TextLayer::Base || bytes.error().kind != FaultKind::NotFound) met(bytes.error());
        continue;
      }
      const auto opened = open_binder(*bytes);
      if (!opened) {
        met(opened.error());
        continue;
      }
      ++out.binders;
      for (const Binder::File& f : opened->files()) {
        const auto table = TextTable::open(f.bytes);
        if (!table) {
          met(table.error());
          continue;
        }
        ++out.tables;
        // An expansion's binder holds the base game's tables again: the same text has the same three numbers there.
        const std::uint64_t where = (std::uint64_t{static_cast<std::uint32_t>(f.id)} << 33) |
                                    (std::uint64_t{binder == TextBinder::Menus} << 32);
        table->each([&](std::int32_t n) {
          const auto text = table->text(n);
          if (!text || text->empty()) return;
          ++out.texts;
          own.compare(*text, where | static_cast<std::uint32_t>(n));
        });
      }
    }
  }
  out.stretches = own.stretches();
  out.millis = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count());
  return out;
}

bool WordsCheck::complete() const noexcept {
  return !cut && !fault && texts != 0 && !ours.empty() &&
         std::all_of(ours.begin(), ours.end(), [](const OwnFile& f) { return f.read; });
}

proto::Expected<std::string, gal::report::Problem> write_report(const WordsCheck& c) {
  gal::report::Writer w(kVocabulary);
  w.boolean("complete", c.complete());
  w.number("millis", c.millis);
  put_game(w, c.game);
  w.number("words_on_end", kWordsOnEnd);
  w.number("files", c.ours.size());
  w.number("not_read", static_cast<std::uint64_t>(
                           std::count_if(c.ours.begin(), c.ours.end(), [](const OwnFile& f) { return !f.read; })));
  w.boolean("cut", c.cut || c.stretches.size() > kMostFound);
  w.number("own_words", c.own_words);
  w.number("binders", c.binders);
  w.number("not_there", c.not_there);
  w.number("tables", c.tables);
  w.number("texts", c.texts);
  if (c.fault) w.word("fault", to_string(c.fault->kind));
  w.begin_array("found");
  for (std::size_t i = 0; i < std::min(c.stretches.size(), kMostFound); ++i) {
    const Stretch& s = c.stretches[i];
    w.begin_object();
    w.begin_array("file");
    for (const std::string& part : c.ours[s.file].name) w.label(part);
    w.end_array();
    w.number("line", s.line);
    w.number("word", s.place);
    w.number("words", s.words);
    w.number("texts", s.texts);
    w.boolean("whole", s.whole);
    w.boolean("name", s.name);
    w.end_object();
  }
  w.end_array();
  return w.finish();
}

}  // namespace en::dk::cmd
