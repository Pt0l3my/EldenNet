#include "text_check.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>
#include <utility>

#include "devkit_cmd.hpp"
#include "en/dk/bnd4.hpp"
#include "en/dk/text.hpp"
#include "words.hpp"

namespace en::dk::cmd {
namespace {

using Clock = std::chrono::steady_clock;
using namespace words;

// Half of a pair of 16-bit letters comes out of the reader as U+FFFD.
bool is_broken(std::string_view text) {
  return text.find("\xef\xbf\xbd") != std::string_view::npos || std::any_of(text.begin(), text.end(), [](char c) {
           return static_cast<unsigned char>(c) < 0x20 && c != '\n' && c != '\r' && c != '\t';
         });
}

TableCount count(std::uint32_t number, const TextTable& table) {
  TableCount out;
  out.number = number;
  out.numbers = table.numbers();
  out.without_text = table.without_text();
  table.each([&](std::int32_t n) {
    const auto text = table.text(n);
    if (!text) return;
    out.empty += text->empty() ? 1 : 0;
    out.broken += is_broken(*text) ? 1 : 0;
  });
  return out;
}

// Adds one table to what is known of the lines; `met` has a mark for each: 1 for its number, 2 for a text as well.
void look_up(const std::vector<std::int32_t>& lines, std::uint32_t number, const TextTable& table,
             std::vector<std::uint8_t>& met, LineCheck& out) {
  LineCheck::Table t{.number = number};
  for (std::size_t i = 0; i < lines.size(); ++i) {
    const TextTable::Has has = table.has(lines[i]);
    if (has == TextTable::Has::NoNumber) continue;
    met[i] |= has == TextTable::Has::Text ? 3 : 1;
    ++(has == TextTable::Has::Text ? t.with_text : t.without_text);
  }
  if (t.with_text + t.without_text != 0) out.tables.push_back(t);
}

constexpr std::array<std::string_view, 2> kBinders = {"items", "menus"};
constexpr std::array<std::string_view, 3> kLayers = {"base", "first", "second"};

constexpr auto kKeys = std::to_array<Key>({
    B("complete"), U("millis"), O("game"), U("file_bytes"), B("has_version"), A("file_version", Type::Unsigned),
    U("archives"), U("usable"), B("oodle"), U("system_error"),
    A("binders"), W("binder", kBinders), W("layer", kLayers), W("fault", kFaultWords), U("files"), O("refused"),
    A("tables"), U("table"), U("numbers"), U("without_text"), U("empty"), U("broken"),
    // the lines spoken in play, as Lodestar's reports on the same PC have them: counts of them and no number
    O("lines"), B("place"), U("reports"), U("bad_reports"), U("reports_with_lines"), U("odd_lines"), B("cut"),
    U("spoken"), U("with_text"), U("nowhere"),
    U("not_found"), U("busy"), U("io"), U("malformed"), U("damaged"), U("too_large"), U("unsupported"), U("no_key"),
    U("no_oodle"), U("stopped"),
});
constexpr gal::report::Vocabulary kVocabulary{"devkit_text", 1, kKeys};

}  // namespace

const gal::report::Vocabulary& text_vocabulary() noexcept { return kVocabulary; }

TextCheck check_text(const GameFiles& files, std::optional<TalkLines> lines, std::string_view language) {
  const Clock::time_point begin = Clock::now();
  TextCheck out;
  if (lines) out.lines.emplace().found = std::move(*lines);
  for (const TextLayer layer : {TextLayer::Base, TextLayer::First, TextLayer::Second}) {
    for (const TextBinder binder : {TextBinder::Items, TextBinder::Menus}) {
      TextBinderCount& c = out.binders.emplace_back();
      c.binder = binder;
      c.layer = layer;
      const auto bytes = files.read(text_path(language, binder, layer));
      if (!bytes) {
        c.fault = bytes.error();
        continue;
      }
      const auto opened = open_binder(*bytes);
      if (!opened) {
        c.fault = opened.error();
        continue;
      }
      c.files = opened->files().size();
      // The last layer's menus have every table of the layers before them (0013 §12.3), so it alone counts.
      LineCheck* const talk = binder == TextBinder::Menus && out.lines ? &*out.lines : nullptr;
      std::vector<std::uint8_t> met(talk != nullptr ? talk->found.numbers.size() : 0);
      if (talk != nullptr) talk->tables.clear();
      for (const Binder::File& f : opened->files()) {
        const auto table = TextTable::open(f.bytes);
        if (!table) {
          c.refused.add(table.error());
          continue;
        }
        c.tables.push_back(count(static_cast<std::uint32_t>(f.id), *table));
        if (talk != nullptr) look_up(talk->found.numbers, c.tables.back().number, *table, met, *talk);
      }
      if (talk != nullptr) {
        talk->layer = layer;
        talk->with_text = static_cast<std::uint64_t>(std::count(met.begin(), met.end(), std::uint8_t{3}));
        talk->nowhere = static_cast<std::uint64_t>(std::count(met.begin(), met.end(), std::uint8_t{0}));
      }
    }
  }
  out.millis = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count());
  return out;
}

// An expansion's binders may be missing: the base game's may not.
bool TextCheck::complete() const noexcept {
  return !binders.empty() && std::all_of(binders.begin(), binders.end(), [](const TextBinderCount& b) {
    if (b.fault) return b.layer != TextLayer::Base && b.fault->kind == FaultKind::NotFound;
    return !b.tables.empty() && b.refused.all() == 0;
  });
}

proto::Expected<std::string, gal::report::Problem> write_report(const TextCheck& t) {
  gal::report::Writer w(kVocabulary);
  w.boolean("complete", t.complete());
  w.number("millis", t.millis);
  put_game(w, t.game);
  w.begin_array("binders");
  for (const TextBinderCount& b : t.binders) {
    w.begin_object();
    w.word("binder", kBinders[static_cast<std::size_t>(b.binder)]);
    w.word("layer", kLayers[static_cast<std::size_t>(b.layer)]);
    if (b.fault) {
      w.word("fault", to_string(b.fault->kind));
    } else {
      w.number("files", b.files);
      put_refused(w, b.refused);
      w.begin_array("tables");
      for (const TableCount& c : b.tables) {
        w.begin_object();
        w.number("table", c.number);
        w.number("numbers", c.numbers);
        w.number("without_text", c.without_text);
        w.number("empty", c.empty);
        w.number("broken", c.broken);
        w.end_object();
      }
      w.end_array();
    }
    w.end_object();
  }
  w.end_array();
  if (t.lines) {
    const LineCheck& l = *t.lines;
    w.begin_object("lines");
    w.boolean("place", l.found.place);
    w.number("reports", l.found.files);
    w.number("bad_reports", l.found.refused);
    w.number("reports_with_lines", l.found.with_lines);
    w.number("odd_lines", l.found.odd);
    w.boolean("cut", l.found.cut);
    w.number("spoken", l.found.numbers.size());
    w.word("layer", kLayers[static_cast<std::size_t>(l.layer)]);
    w.number("with_text", l.with_text);
    w.number("nowhere", l.nowhere);
    w.begin_array("tables");
    for (const LineCheck::Table& table : l.tables) {
      w.begin_object();
      w.number("table", table.number);
      w.number("with_text", table.with_text);
      w.number("without_text", table.without_text);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }
  return w.finish();
}

}  // namespace en::dk::cmd
