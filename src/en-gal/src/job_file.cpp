// The job files' one reader (job_file.hpp).
#include "en/gal/job_file.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <optional>
#include <utility>

#include "toml_reader.hpp"

namespace en::gal::job {

using proto::Unexpected;
using toml_read::Errors;
using toml_read::Table;

namespace {

// The extents are what the rounds have read of each object so far and no more: a file that wants more is a new kind of
// reading, which changes this table and is verified whole (JOB-FILES.md, section 8).
constexpr std::array<ObjectRule, kObjects> kRules{{
    {Object::Menus, "menus", 0x4000, 1, 0x1000, false, false, false, 0},
    {Object::Hud, "hud", 0x10000, 1, 0x1000, false, false, false, 0},
    {Object::Loading, "loading", 0x200, 1, 0x200, false, false, false, 0},
    {Object::GameState, "game_state", 0x1000, 1, 0, false, false, false, 0},
    {Object::WorldClock, "world_clock", 0x1000, 1, 0, false, false, false, 0},
    {Object::TalkRecord, "talk_record", 0x800, 1, 0, false, false, true, 0},
    {Object::SaveData, "save_data", 0x4000, 1, 0, true, true, true, 0},
    {Object::Sheet, "sheet", 0x4000, 1, 0, true, true, true, 0},
    {Object::Player, "player", 0x2000, 1, 0, false, false, true, 512},
    {Object::Parts, "parts", 0x1000, 32, 0, false, false, true, 128},
    {Object::NearParts, "near_parts", 0x1000, 32 * kNearFollowed, 0, false, false, true, 32},
    {Object::Near, "near", 0x2000, kNearFollowed, 0, false, false, true, 64},
}};
constexpr std::uint32_t kPartPlaces = 32;  // a character's parts, by their places in its holder

// The parts' watches may name one of them.
constexpr bool has_parts(Object o) noexcept { return o == Object::Parts || o == Object::NearParts; }

const ObjectRule* find_rule(std::string_view label) noexcept {
  for (const ObjectRule& r : kRules) {
    if (r.label == label) return &r;
  }
  return nullptr;
}

bool printable(std::string_view s) noexcept {
  return std::all_of(s.begin(), s.end(), [](char c) { return c >= 0x20 && c < 0x7F; });
}

// "line 12: step[2]": where a table begins, for a person to find.
std::string placed(const toml::node& node, const std::string& path) {
  return "line " + std::to_string(node.source().begin.line) + (path.empty() ? "" : ": " + path);
}

// Words the tester reads: printable, not blank at either end, at most `max` bytes.
std::string words(Table& t, std::string_view key, bool required, std::size_t max) {
  auto s = t.text(key, required);
  if (!s) return {};
  if (s->empty() || s->size() > max) {
    t.errors().add(t.where(key), "must be 1 to " + std::to_string(max) + " characters");
    return {};
  }
  if (!printable(*s) || s->front() == ' ' || s->back() == ' ') {
    t.errors().add(t.where(key), "must be plain printable text, with no space at either end");
    return {};
  }
  return std::move(*s);
}

std::optional<Object> object_of(std::string_view label, const std::string& where, Errors& errors) {
  if (const ObjectRule* r = find_rule(label)) return r->object;
  errors.add(where, "is no object a job may name");
  return std::nullopt;
}

// One of the searches for a marker: its first press, and the lines. Its presses come after those of the one before.
void read_marker(const toml::table& marker, const std::string& path, Errors& errors, const ReadOptions& options, JobFile& out) {
  Table m(marker, path, errors);
  JobFile::Marker one;
  const auto from = m.integer("from", true, 1, kMaxMarks);
  const toml::array* const at = m.array("at", true);
  if (at != nullptr) {
    const std::string where = m.where("at");
    std::size_t read = 0;
    for (std::size_t i = 0; at->size() == one.at.size() && i < at->size(); ++i) {
      const auto line = toml_read::integer_of(*at->get(i), toml_read::indexed(where, i), errors, 1, 16);
      if (line) one.at[read++] = static_cast<std::uint8_t>(*line);
    }
    const auto& a = one.at;
    if (at->size() != a.size()) {
      errors.add(where, "must be 4 lines");
    } else if (read == a.size() && (a[0] == a[1] || a[1] == a[2] || a[2] == a[3])) {
      errors.add(where, "must name another line at each press");
    } else if (read == a.size() && a[0] != a[2] && a[0] != a[3] && a[1] != a[3]) {
      errors.add(where, "must come back to a line");
    }
  }
  one.keys = m.boolean("keys", false).value_or(false);
  if (one.keys && out.turns) errors.add(m.where("keys"), "is not for a switch's search beside turns");
  one.window = m.boolean("window", false).value_or(false);
  one.shops = m.boolean("shops", false).value_or(false);
  if (one.window && out.turns) errors.add(m.where("window"), "is not for a switch's search beside turns");
  one.top = m.boolean("top", false).value_or(false);
  if (one.top && out.turns) errors.add(m.where("top"), "is not for a switch's search beside turns");
  if (one.top && one.window) errors.add(m.where("top"), "is not for a search from the window");
  one.own = m.boolean("own", false).value_or(false);
  for (const char* const which : {"shops", "own"}) {
    if ((which[0] == 's' ? one.shops : one.own) && !(one.keys && one.window)) errors.add(m.where(which), "needs keys and window");
  }
  if (one.own && one.shops) errors.add(m.where("own"), "is not for a search with shops");
  if (one.own && !options.allow_sheet) {
    errors.add(m.where("own"), "needs the owner's word: the start file does not carry --allow-sheet");
  }
  m.done();
  if (out.turns) {
    // Beside the view's search it is a switch's: shown and away, twice (lodestar_trial.hpp's Options::after).
    if (out.place[0] != 0) errors.add(path, "is not for a job with a place");
    if (one.at != std::array<std::uint8_t, 4>{1, 2, 1, 2}) errors.add(m.where("at"), "must be 1, 2, 1, 2 beside turns");
  }
  if (!from) return;
  one.from = static_cast<std::uint32_t>(*from);
  if (!out.markers.empty() && one.from < out.markers.back().from + one.at.size()) {
    errors.add(m.where("from"), "must come after the 4 presses of the one before");
  }
  out.markers.push_back(one);
}

void read_seek(const toml::table& t, const std::string& path, Errors& errors, const ReadOptions& options, JobFile& out) {
  Table seek(t, path, errors);
  out.tables = seek.boolean("tables", false).value_or(false);
  const auto entries_of = [&](Table& in, std::string_view key, std::vector<std::uint32_t>& into) {
    const toml::array* const list = in.array(key, false);
    if (list == nullptr) return;
    const std::string path_of = in.where(key);
    if (list->empty() || list->size() > kMaxNames) {
      errors.add(path_of, "must be 1 to " + std::to_string(kMaxNames) + " numbers");
      return;
    }
    if (!out.tables) {
      errors.add(path_of, "needs tables = true");
      return;
    }
    for (std::size_t i = 0; i < list->size(); ++i) {
      const std::string where = toml_read::indexed(path_of, i);
      const auto n = toml_read::integer_of(*list->get(i), where, errors, 0, kMaxNameEntry);
      if (!n) continue;
      const auto entry = static_cast<std::uint32_t>(*n);
      if (std::find(into.begin(), into.end(), entry) != into.end()) {
        errors.add(where, "is named twice");
      } else {
        into.push_back(entry);
      }
    }
  };
  entries_of(seek, "names", out.names);
  entries_of(seek, "ranges", out.ranges);
  entries_of(seek, "sheets", out.sheets);
  if (const toml::table* items = seek.table("items", false)) {
    Table i(*items, seek.where("items"), errors);
    JobFile::Items& of = out.items.emplace();
    constexpr std::array<std::string_view, proto::kItemKinds> kKinds{"goods", "weapons", "armour", "talismans", "ashes"};
    for (std::size_t k = 0; k < kKinds.size(); ++k) entries_of(i, kKinds[k], of.tables[k]);
    if (std::ranges::all_of(of.tables, [](const auto& t) { return t.empty(); })) {
      errors.add(seek.where("items"), "must name one kind's tables at least");
    }
    if (const toml::table* list = i.table("list", false)) {
      Table l(*list, i.where("list"), errors);
      const auto off = l.integer("off", true, 0, 0xFFFF);
      const auto step = l.integer("step", true, 8, 256);
      const auto len = l.integer("len", true, 1, GoodsList::kMost);
      const auto at = l.integer("at", false, 8, 0xFFFF);
      l.done();
      if (off && step && len) {
        of.list = {static_cast<std::uint32_t>(*off), static_cast<std::uint32_t>(*step), static_cast<std::uint32_t>(*len),
                   static_cast<std::uint32_t>(at.value_or(0))};
        if (of.list.off % 4 != 0 || of.list.step % 4 != 0) errors.add(i.where("list"), "off and step are multiples of 4");
        if (of.list.at % 8 != 0) errors.add(i.where("list"), "at is a multiple of 8");
      }
    }
    i.done();
    if (!options.allow_sheet) {
      errors.add(seek.where("items"), "needs the owner's word: the start file does not carry --allow-sheet");
    }
  }
  if (const toml::array* flags = seek.array("flags", false)) {
    const std::string path_of = seek.where("flags");
    if (flags->empty()) errors.add(path_of, "must name one range at least");
    for (std::size_t i = 0; i < flags->size(); ++i) {
      const std::string where = toml_read::indexed(path_of, i);
      const auto range = toml_read::range_of(*flags->get(i), where, errors, 1, 0xFFFF'FFFE);
      if (!range) continue;
      if (static_cast<std::uint64_t>(range->second - range->first) >= kMaxFlags - out.flags.size()) {
        errors.add(path_of, "must be " + std::to_string(kMaxFlags) + " flags at most, all ranges together");
        break;
      }
      for (std::int64_t id = range->first; id <= range->second; ++id) {
        const auto flag = static_cast<std::uint32_t>(id);
        if (std::find(out.flags.begin(), out.flags.end(), flag) != out.flags.end()) {
          errors.add(where, "holds a flag that is named twice");
          break;
        }
        out.flags.push_back(flag);
      }
    }
  }
  if (const toml::array* small = seek.array("small", false)) {
    const auto labels = toml_read::strings_of(*small, seek.where("small"), errors, 3, 32);
    for (std::size_t i = 0; labels && i < labels->size(); ++i) {
      const std::string where = toml_read::indexed(seek.where("small"), i);
      const auto object = object_of((*labels)[i], where, errors);
      if (!object) continue;
      if (rule_of(*object).small_span == 0) {
        errors.add(where, "is not an object whose small numbers are watched");
      } else if (std::find(out.small_numbers.begin(), out.small_numbers.end(), *object) != out.small_numbers.end()) {
        errors.add(where, "is named twice");
      } else {
        out.small_numbers.push_back(*object);
      }
    }
  }
  if (const toml::array* fields = seek.array("fields", false)) {
    const auto labels = toml_read::strings_of(*fields, seek.where("fields"), errors, kMaxFields, 64);
    if (labels && labels->empty()) errors.add(seek.where("fields"), "must name one field at least");
    for (std::size_t i = 0; labels && i < labels->size(); ++i) {
      const std::string where = toml_read::indexed(seek.where("fields"), i);
      const auto ask = layout_ask((*labels)[i]);
      if (!ask) {
        errors.add(where, "is no field a job may read through the table");
      } else if (layout_rule(ask->field).needs_word && !options.allow_sheet) {
        errors.add(where, "needs the owner's word: the start file does not carry --allow-sheet");
      } else if (std::find(out.fields.begin(), out.fields.end(), *ask) != out.fields.end()) {
        errors.add(where, "is named twice");
      } else {
        out.fields.push_back(*ask);
      }
    }
  }
  out.bodies = seek.boolean("bodies", false).value_or(false);
  if (out.bodies && out.fields.empty()) errors.add(seek.where("bodies"), "needs fields");
  // A list of npc rows, 1 to `most` of them, none named twice.
  const auto rows = [&](const char* key, std::size_t most, std::vector<std::uint32_t>& into) {
    const toml::array* const of = seek.array(key, false);
    if (of == nullptr) return false;
    const std::string where = seek.where(key);
    if (of->empty() || of->size() > most) errors.add(where, "must be 1 to " + std::to_string(most) + " npc rows");
    for (std::size_t i = 0; i < of->size() && i < most; ++i) {
      const std::string one = toml_read::indexed(where, i);
      const auto n = toml_read::integer_of(*of->get(i), one, errors, 1, 4'294'967'294);
      if (!n) continue;
      const auto row = static_cast<std::uint32_t>(*n);
      if (std::find(into.begin(), into.end(), row) != into.end()) errors.add(one, "is named twice");
      else into.push_back(row);
    }
    return true;
  };
  if (rows("bodies_of", kMaxBodiesOf, out.bodies_of) && !out.bodies) errors.add(seek.where("bodies_of"), "needs bodies");
  out.points = seek.boolean("points", false).value_or(false);
  if (const auto from = seek.integer("points_from", false, 8, 0xFF8)) {
    if (*from % 8 != 0) errors.add(seek.where("points_from"), "must be a multiple of 8");
    if (!out.points) errors.add(seek.where("points_from"), "needs points");
    out.points_from = static_cast<std::uint32_t>(*from);
  }
  if (rows("points_of", kMaxPointsOf, out.points_of) && !out.points) errors.add(seek.where("points_of"), "needs points");
  out.turns = seek.boolean("turns", false).value_or(false);
  if (const toml::array* const place = seek.array("place", false)) {
    const std::string where = seek.where("place");
    if (!out.turns) errors.add(where, "needs turns");
    if (place->size() != out.place.size()) errors.add(where, "must be 2 numbers, in whole pixels");
    for (std::size_t i = 0; place->size() == out.place.size() && i < place->size(); ++i) {
      const auto n = toml_read::integer_of(*place->get(i), toml_read::indexed(where, i), errors, -4096, 4096);
      if (n && *n == 0) errors.add(toml_read::indexed(where, i), "must not be 0: too much holds it");
      if (n) out.place[i] = static_cast<std::int32_t>(*n);
    }
  }
  if (const toml::array* const uses = seek.array("uses", false)) {
    const std::string where = seek.where("uses");
    if (uses->size() < 2 || uses->size() > kMaxUses) errors.add(where, "must be 2 to " + std::to_string(kMaxUses) + " places in an object");
    for (std::size_t i = 0; i < uses->size() && i < kMaxUses; ++i) {
      const std::string one = toml_read::indexed(where, i);
      // (From 0x80 on a place is four bytes in the code, which is what is looked for.)
      const auto n = toml_read::integer_of(*uses->get(i), one, errors, 0x80, 0xFFFFF);
      if (!n) continue;
      const auto place = static_cast<std::uint32_t>(*n);
      if (!out.uses.empty() && place <= out.uses.back()) errors.add(one, "must be past the one before");
      out.uses.push_back(place);
    }
  }
  if (const toml::array* const part = seek.array("part", false)) {
    const std::string where = seek.where("part");
    if (out.uses.empty()) errors.add(where, "needs uses");
    if (part->size() != 2) {
      errors.add(where, "must be 2 numbers: where the part stands in the object, and a byte within it");
    } else {
      // (The part's place is four bytes in the code, as those of `uses` are; its first bytes are its table's.)
      const auto at = toml_read::integer_of(*part->get(0), toml_read::indexed(where, 0), errors, 0x80, 0xFFFFF);
      const auto byte = toml_read::integer_of(*part->get(1), toml_read::indexed(where, 1), errors, 8, 0xFFFF);
      if (at && byte) out.part = std::array{static_cast<std::uint32_t>(*at), static_cast<std::uint32_t>(*byte)};
    }
  }
  if (const toml::node* marker = seek.node("marker", false)) {
    const std::string where = seek.where("marker");
    if (const toml::table* one = marker->as_table()) {
      read_marker(*one, where, errors, options, out);
    } else if (const toml::array* more = marker->as_array(); more != nullptr && !more->empty() && more->size() <= kMaxMarkers) {
      for (std::size_t i = 0; i < more->size(); ++i) {
        const std::string path = toml_read::indexed(where, i + 1);  // counted from 1, as a step is
        if (const toml::table* one = more->get(i)->as_table()) {
          read_marker(*one, path, errors, options, out);
        } else {
          errors.add(path, "must be a table");
        }
      }
      if (out.turns && more->size() > 1) errors.add(where, "must be one table beside turns");
    } else {
      errors.add(where, "must be a table, or 1 to " + std::to_string(kMaxMarkers) + " of them");
    }
  }
  out.talk_words = seek.boolean("talk_words", false).value_or(false);
  seek.done();
}

void read_watch(const toml::table& t, const std::string& path, Errors& errors, const ReadOptions& options,
                JobFile& out) {
  Table w(t, path, errors);
  const auto label = w.text("object", true);
  const auto from = w.integer("from", false, 0, 0xFFFF'FFFF);
  const auto span = w.integer("span", true, 0, 0xFFFF'FFFF);
  const bool behind = w.boolean("behind", false).value_or(false);
  const auto part = w.integer("part", false, 0, 0xFFFF);
  w.done();
  const auto object = label ? object_of(*label, w.where("object"), errors) : std::nullopt;
  if (!object || !span || (w.has("from") && !from)) return;
  const ObjectRule& rule = rule_of(*object);
  if (rule.needs_word && !options.allow_sheet) {
    errors.add(w.where("object"), "needs the owner's word: the start file does not carry --allow-sheet");
    return;
  }
  const std::uint64_t begin = static_cast<std::uint64_t>(from.value_or(0)), size = static_cast<std::uint64_t>(*span);
  if (begin % kSpanStep != 0 || size % kSpanStep != 0) {
    errors.add(path, "must begin and end at a multiple of " + std::to_string(kSpanStep));
    return;
  }
  if (size < kLeastSpan) {
    errors.add(w.where("span"), "must be at least " + std::to_string(kLeastSpan));
    return;
  }
  if (rule.from_start && begin != 0) {
    errors.add(w.where("from"), "must be 0: this object is read from its beginning");
    return;
  }
  if (begin + size > rule.extent) {
    errors.add(path, "goes past what may be read of this object, " + std::to_string(rule.extent) + " bytes");
    return;
  }
  if (behind && rule.behind == 0) {
    errors.add(w.where("behind"), "is not for this object");
    return;
  }
  if (part && (!has_parts(rule.object) || *part >= kPartPlaces)) {
    errors.add(w.where("part"), has_parts(rule.object) ? "is no part of this object" : "is not for this object");
    return;
  }
  Watch watch{*object, static_cast<std::uint32_t>(begin), static_cast<std::uint32_t>(size), behind, std::nullopt};
  if (part) watch.part = static_cast<std::uint32_t>(*part);
  for (const Watch& other : out.watches) {
    // (A watch of every part leaves out those that another watch names alone.)
    if (other.object == watch.object && other.part == watch.part && begin < std::uint64_t{other.from} + other.span && other.from < begin + size) {
      errors.add(path, "overlaps another watch of the same object");
      return;
    }
  }
  out.watches.push_back(watch);
}

std::optional<Ask> ask_of(std::string_view text) {
  if (text == "looks") return Ask{Expect::Looks, 0};
  if (text == "line") return Ask{Expect::Line, 0};
  if (text == "bar") return Ask{Expect::Bar, 0};
  if (text == "struck") return Ask{Expect::Struck, 0};
  if (text == "fewer") return Ask{Expect::Fewer, 0};
  if (text == "points:player") return Ask{Expect::Player, 0};
  if (text == "points:talker") return Ask{Expect::Talker, 0};
  for (const auto& [stage, what] : {std::pair(std::string_view("turned:"), Expect::Turned), std::pair(std::string_view("marker:"), Expect::Marker)}) {
    if (text.substr(0, stage.size()) != stage) continue;
    const std::uint32_t most = kTurnStages * (what == Expect::Marker ? static_cast<std::uint32_t>(kMaxMarkers) : 1);
    std::uint32_t n = 0;
    const auto [end, error] = std::from_chars(text.data() + stage.size(), text.data() + text.size(), n);
    if (error != std::errc() || end != text.data() + text.size() || text[stage.size()] == '0' || n > most) return std::nullopt;
    return Ask{what, n};
  }
  constexpr std::string_view changed = "changed:", field = "field:";
  const bool of_field = text.substr(0, field.size()) == field;
  if (!of_field && text.substr(0, changed.size()) != changed) return std::nullopt;
  text.remove_prefix(of_field ? field.size() : changed.size());
  std::uint32_t n = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), n);
  if (error != std::errc() || end != text.data() + text.size() || text.front() == '0' || n == 0) return std::nullopt;
  return Ask{of_field ? Expect::Field : Expect::Changed, n - 1};
}

template <class T, std::size_t N>
std::optional<T> one_of(const std::array<std::pair<std::string_view, T>, N>& words, std::string_view word) {
  for (const auto& [said, value] : words) {
    if (said == word) return value;
  }
  return std::nullopt;
}

constexpr std::array<std::pair<std::string_view, Trial>, 16> kTrials{{{"look", Trial::Look},
                                                                      {"row", Trial::Row},
                                                                      {"learn", Trial::Learn},
                                                                      {"text", Trial::Text},
                                                                      {"voice", Trial::Voice},
                                                                      {"both", Trial::Both},
                                                                      {"hush", Trial::Hush},
                                                                      {"hush_far", Trial::HushFar},
                                                                      {"hush_both", Trial::HushBoth},
                                                                      {"mute", Trial::Mute},
                                                                      {"mute_short", Trial::MuteShort},
                                                                      {"mute_both", Trial::MuteBoth},
                                                                      {"turn", Trial::Turn},
                                                                      {"turn_all", Trial::TurnAll},
                                                                      {"switch_off", Trial::SwitchOff},
                                                                      {"switch_hold", Trial::SwitchHold}}};
constexpr std::array<std::pair<std::string_view, SaveLook>, 4> kSaves{{{"first", SaveLook::First},
                                                                       {"again", SaveLook::Again},
                                                                       {"changed", SaveLook::Changed},
                                                                       {"back", SaveLook::Back}}};

// A step's part in a trial (O268). What a file may ask for is these words alone; where anything lies is never its to say.
void read_trial(Table& s, const ReadOptions& options, Errors& errors, const JobFile& before, Step& step) {
  if (!s.has("trial") && !s.has("save")) return;
  if (!options.allow_write) {
    errors.add(s.where(s.has("trial") ? "trial" : "save"),
               "needs the owner's word: the start file does not carry --allow-write");
  }
  const auto had = [&](const auto& is) { return std::any_of(before.steps.begin(), before.steps.end(), is); };
  if (const auto word = s.text("trial", false)) {
    const auto trial = one_of(kTrials, *word);
    if (!trial) {
      errors.add(s.where("trial"),
                 "must be look, row, learn, text, voice, both, hush, hush_far, hush_both, mute, mute_short, mute_both, "
                 "turn, turn_all, switch_off or switch_hold");
      return;
    }
    step.trial = *trial;
    if (before.marks() == 0) errors.add(s.where("trial"), "is only for a step after the first press");
    if (*trial == Trial::Look) {
      if (!step.wait || step.seconds > kMaxLookS) {
        errors.add(s.where("trial"), "look is only for a wait of at most " + std::to_string(kMaxLookS) + " seconds");
      }
    } else if (turns(*trial)) {
      if (!step.wait || step.seconds > kMaxTurnS) {
        errors.add(s.where("trial"), *word + " is only for a wait of at most " + std::to_string(kMaxTurnS) + " seconds");
      }
    } else if (switches(*trial)) {
      if (!step.wait || step.seconds > kMaxSwitchS) {
        errors.add(s.where("trial"), *word + " is only for a wait of at most " + std::to_string(kMaxSwitchS) + " seconds");
      }
    } else if (step.wait) {
      errors.add(s.where("trial"), "is only for a step of the tester's, but for look, turn, turn_all, switch_off and switch_hold");
    }
    if (*trial != Trial::Look && !turns(*trial) && !switches(*trial) && *trial != Trial::Row && *trial != Trial::Learn &&
        !had([](const Step& p) { return p.trial == Trial::Learn; })) {
      errors.add(s.where("trial"), "needs an earlier step that learns the talk");
    }
  }
  if (const auto word = s.text("save", false)) {
    const auto save = one_of(kSaves, *word);
    if (!save) {
      errors.add(s.where("save"), "must be first, again, changed or back");
      return;
    }
    step.save = *save;
    if (step.wait) errors.add(s.where("save"), "is only for a step of the tester's");
    const bool first = had([](const Step& p) { return p.save == SaveLook::First; });
    if ((*save == SaveLook::First) == first) {
      errors.add(s.where("save"), first ? "has a first one already" : "needs an earlier step with the first one");
    }
  }
  // The question of the compare is asked while a row is changed, and only then.
  if ((step.trial == Trial::Row) != (step.save == SaveLook::Changed)) {
    errors.add(s.where("trial"), "row and the save \"changed\" go together");
  }
}

void read_step(const toml::table& t, const std::string& path, const ReadOptions& options, Errors& errors,
               JobFile& out) {
  Table s(t, path, errors);
  Step step;
  step.wait = s.has("wait");
  if (step.wait == s.has("do")) {
    errors.add(path, "must have one of do and wait");
    return;
  }
  if (step.wait) {
    step.seconds = static_cast<std::uint32_t>(s.integer("wait", true, 1, kMaxWaitS).value_or(0));
    step.title = words(s, "title", true, kMaxTitle);
    step.detail = words(s, "detail", false, kMaxDetail);  // none: the program's own words for standing still
    step.mark = s.boolean("mark", false).value_or(false);
  } else {
    step.title = words(s, "do", true, kMaxTitle);
    step.detail = words(s, "detail", true, kMaxDetail);
    step.button = words(s, "button", true, kMaxButton);
    step.mark = true;
  }
  if (const toml::array* asked = s.array("expect", false)) {
    const auto list = toml_read::strings_of(*asked, s.where("expect"), errors, 4, 16);
    for (std::size_t i = 0; list && i < list->size(); ++i) {
      const std::string where = toml_read::indexed(s.where("expect"), i);
      const auto ask = ask_of((*list)[i]);
      if (!ask) {
        errors.add(where, "must be looks, line, bar, struck, fewer, changed:N or field:N");
      } else if (std::find(step.expect.begin(), step.expect.end(), *ask) != step.expect.end()) {
        errors.add(where, "is asked twice");
      } else {
        step.expect.push_back(*ask);
      }
    }
    if (!step.mark) errors.add(s.where("expect"), "is only for a step that ends with a mark");
  }
  read_trial(s, options, errors, out, step);
  s.done();
  out.steps.push_back(std::move(step));
}

// An array of tables, each read by `one`, with its line; none when the key is absent and not required.
template <class One>
void each(Table& root, std::string_view key, bool required, std::size_t max, Errors& errors, const One& one) {
  const toml::array* a = root.array(key, required);
  if (a == nullptr) return;
  if (a->empty() || a->size() > max) {
    errors.add(root.where(key), "must be 1 to " + std::to_string(max) + " tables");
    return;
  }
  for (std::size_t i = 0; i < a->size(); ++i) {
    const toml::node& n = *a->get(i);
    const std::string path = placed(n, toml_read::indexed(key, i + 1));  // counted from 1, as "changed:N" is
    if (const auto* t = n.as_table()) {
      one(*t, path);
    } else {
      errors.add(path, "must be a table");
    }
  }
}

// What both kinds of file share: plain text of at most kMaxFileBytes; the schema, the id and what it is about; [end].
bool plain_text(std::string_view text, Errors& errors) {
  if (text.size() > kMaxFileBytes) {
    errors.add("", "is larger than " + std::to_string(kMaxFileBytes >> 10) + " KiB");
    return false;
  }
  std::size_t line = 1;
  for (const char c : text) {
    if (c == '\n') ++line;
    if ((c < 0x20 && c != '\n' && c != '\r' && c != '\t') || c >= 0x7F) {
      errors.add("line " + std::to_string(line), "holds a byte that is not printable ASCII");
      return false;
    }
  }
  return true;
}

template <class File>
void read_name(Table& root, Errors& errors, File& out) {
  (void)root.integer("schema", true, 1, 1);
  if (const auto id = root.text("id", true)) {
    if (is_job_id(*id)) {
      out.id = *id;
    } else {
      errors.add("id", "must be 1 to " + std::to_string(kMaxId) + " of a-z, 0-9 and '-', with no '-' at either end");
    }
  }
  out.what = words(root, "what", true, kMaxWhat);
}

template <class File>
void read_end(Table& root, Errors& errors, File& out) {
  const toml::table* end = root.table("end", false);
  if (end == nullptr) return;
  Table e(*end, placed(*end, "end"), errors);
  out.end_title = words(e, "title", true, kMaxTitle);
  out.end_detail = words(e, "detail", true, kMaxDetail);
  e.done();
}

void read_play_step(const toml::table& t, const std::string& path, Errors& errors, StepsFile& out) {
  Table s(t, path, errors);
  PlayStep step;
  const bool wait = s.has("wait");
  step.title = words(s, "title", true, kMaxTitle);
  step.where = words(s, "where", false, kMaxPlace);
  step.task = words(s, "do", !wait, kMaxDetail);
  step.should = words(s, "should", false, kMaxPlace);
  if (wait) {
    step.wait_s = static_cast<std::uint32_t>(s.integer("wait", true, 1, kMaxWaitS).value_or(1));
  } else {
    step.button = words(s, "button", false, kMaxButton);
    step.minutes = static_cast<std::uint32_t>(s.integer("minutes", false, 1, kMaxMinutes).value_or(0));
  }
  s.done();
  out.steps.push_back(std::move(step));
}

}  // namespace

std::span<const ObjectRule> object_rules() noexcept { return kRules; }

const ObjectRule& rule_of(Object object) noexcept {
  for (const ObjectRule& r : kRules) {
    if (r.object == object) return r;
  }
  return kRules.front();  // every object has its row (a test holds the table to that)
}

std::uint32_t copies_of(const Watch& watch) noexcept {
  if (!watch.part) return rule_of(watch.object).copies;
  return watch.object == Object::NearParts ? kNearFollowed : 1;
}

std::uint32_t JobFile::marks() const noexcept {
  return static_cast<std::uint32_t>(std::count_if(steps.begin(), steps.end(), [](const Step& s) { return s.mark; }));
}

bool JobFile::needs_word() const noexcept {
  return items.has_value() ||
         std::any_of(watches.begin(), watches.end(), [](const Watch& w) { return rule_of(w.object).needs_word; }) ||
         std::any_of(fields.begin(), fields.end(), [](const LayoutAsk& f) { return layout_rule(f.field).needs_word; });
}

bool JobFile::writes() const noexcept {
  return std::any_of(steps.begin(), steps.end(),
                     [](const Step& s) { return s.trial != Trial::None || s.save != SaveLook::None; });
}

bool is_job_id(std::string_view id) noexcept {
  const auto plain = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); };
  if (id.empty() || id.size() > kMaxId || !plain(id.front()) || !plain(id.back())) return false;
  return std::all_of(id.begin(), id.end(), [&](char c) { return plain(c) || c == '-'; });
}

std::string folder_of(std::string_view id) { return is_job_id(id) ? "job-" + std::string(id) : std::string(); }

proto::Expected<JobFile, SchemaErrors> read_job(std::string_view text, const ReadOptions& options) {
  Errors errors("job file");
  if (!plain_text(text, errors)) return Unexpected{errors.take()};
  const auto document = toml_read::parse(text, errors);
  if (!document) return Unexpected{errors.take()};
  JobFile out;
  Table root(*document, "", errors);
  read_name(root, errors, out);
  if (const toml::table* seek = root.table("seek", false)) read_seek(*seek, placed(*seek, "seek"), errors, options, out);
  each(root, "watch", false, kMaxWatches, errors,
       [&](const toml::table& t, const std::string& path) { read_watch(t, path, errors, options, out); });
  each(root, "step", true, kMaxSteps, errors,
       [&](const toml::table& t, const std::string& path) { read_step(t, path, options, errors, out); });
  read_end(root, errors, out);
  root.done();
  if (!errors.empty()) return Unexpected{errors.take()};
  if (out.points && out.watches.empty()) errors.add("seek.points", "needs a [[watch]]");
  // The totals, once every part is right by itself.
  if (const std::uint32_t marks = out.marks(); marks == 0 || marks > kMaxMarks) {
    errors.add("step", "must have 1 to " + std::to_string(kMaxMarks) + " steps that end with a mark");
  }
  if (!out.markers.empty() && out.markers.back().from + out.markers.back().at.size() - 1 > out.marks()) {
    errors.add("seek.marker.from", "leaves fewer than 4 presses");
  }
  std::uint64_t look = 0;
  for (const Watch& w : out.watches) look += std::uint64_t{w.span} * copies_of(w);
  if (look > kMaxLookBytes) {
    errors.add("watch", "asks for more than " + std::to_string(kMaxLookBytes) + " bytes a look in all");
  }
  for (std::size_t i = 0; i < out.steps.size(); ++i) {
    for (const Ask& a : out.steps[i].expect) {
      if (a.what == Expect::Changed && a.watch >= out.watches.size()) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "names a watch the job does not have");
      }
      if (a.what == Expect::Field && a.watch >= out.fields.size()) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "names a field the job does not have");
      }
      if (a.what == Expect::Fewer && (!out.items || out.items->list.len == 0)) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "asks for the list of goods, and [seek.items] gives none");
      }
      if ((a.what == Expect::Player || a.what == Expect::Talker) && !out.points) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "asks for a body's points, and seek.points is not set");
      } else if (a.what == Expect::Player && !out.points_of.empty()) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "asks for the player's points, and seek.points_of leaves them out");
      } else if (a.what == Expect::Turned && !out.turns) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "asks for the numbers that turn, and seek.turns is not set");
      } else if (a.what == Expect::Marker && out.markers.empty()) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "asks for a list's marker, and there is no [seek.marker]");
      } else if (a.what == Expect::Marker && a.watch > out.markers.size() * kTurnStages) {
        errors.add(toml_read::indexed("step", i + 1) + ".expect", "asks for a marker's search that the job does not have");
      }
    }
  }
  if (!errors.empty()) return Unexpected{errors.take()};
  return out;
}

proto::Expected<StepsFile, SchemaErrors> read_steps(std::string_view text) {
  Errors errors("steps file");
  if (!plain_text(text, errors)) return Unexpected{errors.take()};
  const auto document = toml_read::parse(text, errors);
  if (!document) return Unexpected{errors.take()};
  StepsFile out;
  Table root(*document, "", errors);
  read_name(root, errors, out);
  each(root, "step", true, kMaxSteps, errors,
       [&](const toml::table& t, const std::string& path) { read_play_step(t, path, errors, out); });
  read_end(root, errors, out);
  root.done();
  if (!errors.empty()) return Unexpected{errors.take()};
  return out;
}

}  // namespace en::gal::job
