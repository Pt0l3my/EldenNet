#include "sheet_columns.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <utility>

namespace en::gal::lodestar {

namespace {

std::uint32_t d_at(std::span<const std::byte> bytes, std::size_t at) {
  std::uint32_t v = 0;
  if (at + 4 <= bytes.size()) std::memcpy(&v, bytes.data() + at, 4);
  return v;
}

bool holds(const SheetColumns::Text& t, std::int32_t id) {
  const auto it = std::partition_point(t.spans.begin(), t.spans.end(), [&](const auto& s) { return s[1] < id; });
  return it != t.spans.end() && (*it)[0] <= id;
}

std::uint32_t different(const std::array<std::uint64_t, 16>& seen) {
  std::uint32_t n = 0;
  for (const std::uint64_t w : seen) n += static_cast<std::uint32_t>(std::popcount(w));
  return n;
}

// Decimetres, as the report's numbers are: a place below nothing as its two's complement.
std::uint32_t decimetres(float v) {
  if (!std::isfinite(v) || std::fabs(v) > 1.0e8F) return SheetColumns::kNone;
  return static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(v * 10.0F)));
}

}  // namespace

void SheetColumns::begin(std::vector<Sheet> sheets, std::vector<Text> texts) {
  texts_ = std::move(texts);
  std::erase_if(texts_, [](const Text& t) { return t.spans.empty(); });
  if (texts_.size() > kMaxTexts) texts_.resize(kMaxTexts);
  sheets_.clear();
  for (Sheet& sheet : sheets) {
    State s;
    s.sheet = std::move(sheet);
    if (s.sheet.step < 4 || s.sheet.step > kChunk) s.sheet.ids.clear();
    if (!s.sheet.ids.empty()) {
      s.fields.resize(std::min<std::size_t>(s.sheet.step, kMaxRowBytes) / 4);
      s.by.assign(s.fields.size() * texts_.size(), 0);
    }
    sheets_.push_back(std::move(s));
  }
  next_arrival_ = next_sheet_ = next_line_ = next_wanted_ = 0;
  row_ = 0;
  places_.clear();
  wanted_.clear();
  places_told_.clear();
  answers_told_.clear();
  lit_told_.clear();
  groups_.clear();
  buf_.resize(kChunk);
  begun_ = true;
}

void SheetColumns::arrive(std::uint32_t press, std::uint32_t map, std::array<float, 3> pos) {
  if (arrivals_.size() < kMaxArrivals) arrivals_.push_back({press, map, pos});
}

void SheetColumns::line(std::uint32_t id) {
  if (id == 0 || id == kNone || lines_.size() >= kMaxLines) return;
  if (std::find(lines_.begin(), lines_.end(), id) == lines_.end()) lines_.push_back(id);
}

// The next chunk of a sheet's rows: every field of each. False: cut.
bool SheetColumns::count(const Copy& copy, State& s) {
  const auto rows = static_cast<std::uint32_t>(s.sheet.ids.size());
  const std::uint32_t n = std::min(static_cast<std::uint32_t>(kChunk / s.sheet.step), rows - s.done);
  const std::span<std::byte> chunk(buf_.data(), std::size_t{n} * s.sheet.step);
  const Read got = copy(s.sheet.at + std::uint64_t{s.done} * s.sheet.step, chunk);
  if (got == Read::Cut) return false;
  if (got == Read::Refused) {
    s.failed = true;
    rank(s);
    return true;
  }
  for (std::uint32_t r = 0; r < n; ++r) {
    for (std::size_t f = 0; f < s.fields.size(); ++f) {
      const auto v = static_cast<std::int32_t>(d_at(chunk, std::size_t{r} * s.sheet.step + f * 4));
      Field& c = s.fields[f];
      if (v <= 0) {
        ++c.nothing;
        continue;
      }
      bool any = false;
      for (std::size_t t = 0; t < texts_.size(); ++t) {
        if (!holds(texts_[t], v)) continue;
        ++s.by[f * texts_.size() + t];
        any = true;
      }
      if (!any) {
        ++c.other;
        continue;
      }
      ++c.held;
      const std::uint32_t bit = (static_cast<std::uint32_t>(v) * 0x9E37'79B1u) >> 22;
      c.seen[bit / 64] |= std::uint64_t{1} << (bit % 64);
    }
  }
  s.done += n;
  if (s.done >= rows) rank(s);
  return true;
}

bool SheetColumns::flag(const Flags& ask, std::uint32_t id, std::uint32_t& state) {
  state = kNone;
  const std::uint32_t number = id / 1000;
  auto it = std::partition_point(groups_.begin(), groups_.end(), [&](const Group& g) { return g.number < number; });
  if (it == groups_.end() || it->number != number) {
    if (groups_.size() >= kMaxGroups) return true;
    Group g;
    g.number = number;
    const Read got = ask(number, g.states);
    if (got == Read::Cut) return false;
    g.there = got == Read::Ok;
    it = groups_.insert(it, g);
  }
  if (it->there) state = (std::to_integer<std::uint32_t>(it->states[id % 1000 / 8]) >> (7 - id % 8)) & 1u;
  return true;
}

// The next chunk of a sheet's rows: every field as a flag's number. A field is left alone once its numbers are mostly
// of no flag. False: cut (the groups asked for so far are kept, so the chunk is soon through).
bool SheetColumns::flags(const Ways& ways, State& s) {
  const auto rows = static_cast<std::uint32_t>(s.sheet.ids.size());
  const std::uint32_t n = std::min({static_cast<std::uint32_t>(kChunk / s.sheet.step), rows - s.flags_done, kFlagRows});
  const std::span<std::byte> chunk(buf_.data(), std::size_t{n} * s.sheet.step);
  const Read got = ways.copy(s.sheet.at + std::uint64_t{s.flags_done} * s.sheet.step, chunk);
  if (got == Read::Cut) return false;
  std::vector<Field> now = s.fields;
  for (std::uint32_t r = 0; got == Read::Ok && r < n; ++r) {
    for (std::size_t f = 0; f < now.size(); ++f) {
      const std::uint32_t id = d_at(chunk, std::size_t{r} * s.sheet.step + f * 4);
      if (static_cast<std::int32_t>(id) <= 0 || now[f].no_flags()) continue;
      std::uint32_t state = kNone;
      if (!flag(ways.flags, id, state)) return false;
      ++(state == kNone ? now[f].no_flag : state != 0 ? now[f].set : now[f].unset);
      const std::uint32_t bit = (id * 0x9E37'79B1u) >> 22;
      if (state != kNone) now[f].flags[bit / 64] |= std::uint64_t{1} << (bit % 64);
    }
  }
  s.fields = std::move(now);
  s.flags_done += n;
  if (s.flags_done < rows) return true;
  for (std::uint32_t f = 0; f < s.fields.size() && s.flags.size() < kFieldsTold; ++f) {
    const Field& c = s.fields[f];
    if (!c.no_flags() && different(c.flags) >= kLeastFlags) s.flags.push_back(f);
  }
  return true;
}

// The fields that hold texts' numbers: of what is a number in them, half at the least; most different numbers first.
void SheetColumns::rank(State& s) const {
  s.best.clear();
  for (std::uint32_t f = 0; f < s.fields.size(); ++f) {
    if (s.fields[f].held >= kLeastHeld && s.fields[f].held >= s.fields[f].other) s.best.push_back(f);
  }
  std::stable_sort(s.best.begin(), s.best.end(), [&](std::uint32_t x, std::uint32_t y) {
    const std::uint32_t a = different(s.fields[x].seen), b = different(s.fields[y].seen);
    return a != b ? a > b : s.fields[x].held > s.fields[y].held;
  });
  if (s.best.size() > kFieldsTold) s.best.resize(kFieldsTold);
}

// A chunk of a sheet's rows against where the player stood at one press. A row places itself by the map's number, as
// the character has it (order 0) or byte by byte from its first (order 1: the row's fourth byte is not looked at), and
// by three floats side by side. The open country is a board of squares: the number's second and third bytes count them
// east and north, and a place is measured from its square's middle (round 39's tape: where the player rode over a border,
// the place went 256 metres back as the count went one up). So a row in a square beside the player's may be nearer than
// any in it, and is told by orders 2 and 3, as 0 and 1. Elsewhere the third byte is nothing. False: cut.
bool SheetColumns::near(const Copy& copy) {
  // The flags are asked for afresh at each arrival: one may have changed since the last, and another character may have
  // been loaded (round 41: its graces were told by the first one's flags).
  if (next_sheet_ == 0 && row_ == 0) groups_.clear();
  const Arrival& a = arrivals_[next_arrival_];
  State& s = sheets_[next_sheet_];
  const auto rows = static_cast<std::uint32_t>(s.sheet.ids.size());
  const std::array<std::byte, 3> bytes{static_cast<std::byte>(a.map >> 24), static_cast<std::byte>(a.map >> 16),
                                       static_cast<std::byte>(a.map >> 8)};
  // Whether a row's three numbers name a square at most two steps from the player's own, and how far off its middle is.
  const auto beside = [&bytes](std::byte area, std::byte east, std::byte north) -> std::optional<std::array<float, 2>> {
    if (area != bytes[0] || bytes[2] == std::byte{0} || north == std::byte{0}) return std::nullopt;
    const int x = std::to_integer<int>(east) - std::to_integer<int>(bytes[1]);
    const int z = std::to_integer<int>(north) - std::to_integer<int>(bytes[2]);
    if ((x == 0 && z == 0) || std::abs(x) > 2 || std::abs(z) > 2) return std::nullopt;
    return std::array<float, 2>{kSquare * static_cast<float>(x), kSquare * static_cast<float>(z)};
  };
  if (row_ < rows) {
    const std::uint32_t step = s.sheet.step, n = std::min(static_cast<std::uint32_t>(kChunk / step), rows - row_);
    const std::span<std::byte> chunk(buf_.data(), std::size_t{n} * step);
    const Read got = copy(s.sheet.at + std::uint64_t{row_} * step, chunk);
    if (got == Read::Cut) return false;
    for (std::uint32_t r = 0; got == Read::Ok && r < n; ++r) {
      const std::span<const std::byte> row = chunk.subspan(std::size_t{r} * step, step);
      struct Map {
        std::uint32_t at = 0, order = 0;
        std::array<float, 2> off{};  // of its square's middle from that of the player's, east and north
      };
      std::array<Map, 4> maps{};
      std::size_t map_n = 0;
      for (std::uint32_t m = 0; m + 4 <= step && map_n < maps.size(); ++m) {
        if (m % 4 == 0 && d_at(row, m) == a.map) {
          maps[map_n++] = {m, 0, {}};
        } else if (std::equal(bytes.begin(), bytes.end(), row.begin() + m)) {
          maps[map_n++] = {m, 1, {}};
        } else if (const auto off = beside(row[m], row[m + 1], row[m + 2])) {
          maps[map_n++] = {m, 3, *off};
        } else if (const auto word = m % 4 == 0 ? beside(row[m + 3], row[m + 2], row[m + 1]) : std::nullopt) {
          maps[map_n++] = {m, 2, *word};
        }
      }
      if (map_n == 0) continue;
      for (std::uint32_t p = 0; p + 12 <= step; p += 4) {
        for (std::size_t m = 0; m < map_n; ++m) {
          float far = 0;
          bool is = true;
          for (std::uint32_t k = 0; is && k < 3; ++k) {
            const float d = std::bit_cast<float>(d_at(row, p + 4 * k)) + (k == 1 ? 0.0F : maps[m].off[k / 2]) - a.pos[k];
            is = std::fabs(d) <= kNear;  // (nothing that is no number is)
            far += d * d;
          }
          if (!is) continue;
          const auto it = std::find_if(places_.begin(), places_.end(), [&](const Place& x) {
            return x.map_at == maps[m].at && x.order == maps[m].order && x.pos_at == p;
          });
          if (it == places_.end()) {
            if (places_.size() < kPlacesKept) places_.push_back({maps[m].at, maps[m].order, p, row_ + r, 1, far});
          } else {
            ++it->rows;
            if (far < it->far) {
              it->far = far;
              it->row = row_ + r;
            }
          }
        }
      }
    }
    row_ += n;
    if (row_ < rows) return true;
  }
  // The sheet is through: the nearest rows, each place's own; and the texts of the nearest of all.
  std::stable_sort(places_.begin(), places_.end(), [](const Place& x, const Place& y) { return x.far < y.far; });
  for (std::size_t i = 0; i < places_.size() && i < kPlacesTold; ++i) {
    const Place& p = places_[i];
    for (const std::uint32_t v : {a.press, static_cast<std::uint32_t>(next_sheet_), p.map_at, p.order, p.pos_at,
                                  s.sheet.ids[p.row], decimetres(std::sqrt(p.far)), p.rows}) {
      places_told_.push_back(v);
    }
  }
  std::vector<std::uint32_t> near_rows;
  for (std::size_t i = 0; i < places_.size() && i < kPlacesTold && near_rows.size() < kRowsAnswered; ++i) {
    if (std::find(near_rows.begin(), near_rows.end(), places_[i].row) != near_rows.end()) continue;
    near_rows.push_back(places_[i].row);
    wanted_.push_back({kArrival, a.press, static_cast<std::uint32_t>(next_sheet_), places_[i].row, 0, 0});
  }
  places_.clear();
  row_ = 0;
  if (++next_sheet_ == sheets_.size()) {
    next_sheet_ = 0;
    ++next_arrival_;
  }
  return true;
}

// A line spoken, by every sheet: the row of its number, or the last one below it.
void SheetColumns::line_rows(std::uint32_t id) {
  for (std::uint32_t k = 0; k < sheets_.size(); ++k) {
    const auto& ids = sheets_[k].sheet.ids;
    const auto it = std::upper_bound(ids.begin(), ids.end(), id);
    if (it == ids.begin()) continue;
    const auto row = static_cast<std::uint32_t>(it - ids.begin() - 1);
    wanted_.push_back({kLine, id, k, row, id - ids[row], 0});
  }
}

// One field of one wanted row: a text's, then of an arrival's row the flags'. False: cut.
bool SheetColumns::answer(const Ways& ways) {
  Wanted& w = wanted_[next_wanted_];
  const State& s = sheets_[w.sheet];
  const auto tell = [&](std::uint32_t at, std::uint32_t text, std::uint32_t length) {
    for (const std::uint32_t v : {w.what, w.which, w.sheet, s.sheet.ids[w.row], w.behind, at, text, length}) {
      answers_told_.push_back(v);
    }
  };
  const std::size_t texts = std::min(s.best.size(), kFieldsAnswered);
  const std::size_t flags = w.what == kArrival ? s.flags.size() : 0;
  if (w.behind != 0 || texts + flags == 0) {  // no row of its own, or nothing to tell of it: where it stands is all
    tell(kNone, kNone, kNone);
    ++next_wanted_;
    return true;
  }
  const std::uint32_t at = 4 * (w.field < texts ? s.best[w.field] : s.flags[w.field - texts]);
  std::array<std::byte, 4> raw{};
  const Read got = ways.copy(s.sheet.at + std::uint64_t{w.row} * s.sheet.step + at, raw);
  if (got == Read::Cut) return false;
  const auto id = static_cast<std::int32_t>(d_at(raw, 0));
  if (w.field < texts) {
    // The first table that has a string for it; else the first that has the number.
    std::uint32_t text = kNone, length = kNone;
    for (std::size_t t = 0; got == Read::Ok && id > 0 && length == kNone && t < texts_.size(); ++t) {
      if (!holds(texts_[t], id)) continue;
      std::uint32_t n = kNone;
      if (ways.units(texts_[t].entry, id, n) == Read::Cut) return false;
      if (n != kNone || text == kNone) text = texts_[t].entry;
      length = n;
    }
    tell(at, text, length);
  } else {
    std::uint32_t state = kNone;
    if (got == Read::Ok && id > 0 && !flag(ways.flags, static_cast<std::uint32_t>(id), state)) return false;
    for (const std::uint32_t v : {w.which, w.sheet, s.sheet.ids[w.row], at, state}) lit_told_.push_back(v);
  }
  if (++w.field == texts + flags) ++next_wanted_;
  return true;
}

bool SheetColumns::step(const Ways& ways) {
  if (!begun_) return false;
  for (State& s : sheets_) {
    if (!s.failed && s.done < s.sheet.ids.size()) return count(ways.copy, s);
  }
  for (State& s : sheets_) {
    if (ways.flags && s.flags_done < s.sheet.ids.size()) return flags(ways, s);
  }
  if (next_wanted_ < wanted_.size()) return answer(ways);
  if (next_line_ < lines_.size()) {
    line_rows(lines_[next_line_++]);
    return true;
  }
  if (!sheets_.empty() && next_arrival_ < arrivals_.size()) return near(ways.copy);
  return false;
}

TablesSheets SheetColumns::told() const {
  TablesSheets out;
  for (std::uint32_t k = 0; k < sheets_.size(); ++k) {
    const State& s = sheets_[k];
    const auto rows = static_cast<std::uint32_t>(s.sheet.ids.size());
    for (const std::uint32_t v : {s.sheet.entry, rows, s.sheet.step, s.done, static_cast<std::uint32_t>(s.best.size())}) {
      out.sheets.push_back(v);
    }
    if (!s.failed && s.done < rows) ++out.left;
    for (const std::uint32_t f : s.best) {
      const Field& c = s.fields[f];
      for (const std::uint32_t v : {k, f * 4, c.nothing, c.held, c.other, different(c.seen)}) out.fields.push_back(v);
      // The three tables that hold most of its numbers.
      std::vector<std::array<std::uint32_t, 2>> by;
      for (std::size_t t = 0; t < texts_.size(); ++t) {
        if (const std::uint32_t n = s.by[f * texts_.size() + t]; n != 0) by.push_back({n, texts_[t].entry});
      }
      std::stable_sort(by.begin(), by.end(), [](const auto& x, const auto& y) { return x[0] > y[0]; });
      by.resize(3, {0, kNone});
      for (const auto& [n, entry] : by) {
        out.fields.push_back(entry);
        out.fields.push_back(n);
      }
    }
  }
  for (std::uint32_t k = 0; k < sheets_.size(); ++k) {
    for (const std::uint32_t f : sheets_[k].flags) {
      const Field& c = sheets_[k].fields[f];
      for (const std::uint32_t v : {k, f * 4, c.set, c.unset, c.no_flag, different(c.flags)}) out.flags.push_back(v);
    }
  }
  for (const Arrival& a : arrivals_) {
    for (const std::uint32_t v : {a.press, a.map, decimetres(a.pos[0]), decimetres(a.pos[1]), decimetres(a.pos[2])}) {
      out.arrivals.push_back(v);
    }
  }
  out.places = places_told_;
  out.answers = answers_told_;
  out.lit = lit_told_;
  out.lines = static_cast<std::uint32_t>(lines_.size());
  out.left += static_cast<std::uint32_t>((arrivals_.size() - next_arrival_) + (lines_.size() - next_line_) +
                                         (wanted_.size() - next_wanted_));
  return out;
}

}  // namespace en::gal::lodestar
