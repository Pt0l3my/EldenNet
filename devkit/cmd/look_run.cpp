// eldennet-engine devkit map and devkit text: the map's and the text's checks (proposal 0013 §12.3).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "devkit_cmd.hpp"
#include "installed.hpp"
#include "map_check.hpp"
#include "say.hpp"
#include "shared.hpp"
#include "talk_lines.hpp"
#include "text_check.hpp"

namespace en::dk::cmd {
namespace {

namespace fs = std::filesystem;

struct Options {
  std::optional<fs::path> exe;
  std::string map_out, text_out;  // empty for what is not asked
  unsigned seconds = 60;
  std::vector<std::uint32_t> numbers;     // to look for in the event scripts
  std::optional<fs::path> talk;           // Lodestar's reports: one of them, or a folder with them
};
constexpr std::size_t kMostNumbers = 64;

// What the log has beyond the report: where in a file its reader stopped, and at what number. Of the text only where:
// what stands there may be a letter.
void say_fault(Word where, const std::optional<Fault>& fault) {
  if (fault) complain_of(where, *fault);
}
void say_text_fault(const std::optional<Fault>& fault) {
  if (fault) complain("a table or a file of tables: {} at {}", word_of(fault->kind), fault->at);
}

int look_at_map(const GameFiles& files, const OpenGame& game, const Options& o, bool& complete) {
  MapOptions options;
  options.tiles = std::chrono::seconds(o.seconds);
  options.tell = [](Word what) { say("{}", what); };
  MapCheck m = check_map(files, usual_plan(), options);
  m.game = &game;
  if (!o.numbers.empty()) {
    say("looking for {} numbers in the event scripts", o.numbers.size());
    m.scripts = check_scripts(*game.install, files, script_maps(), o.numbers, m.entities, usual_threads());
  }
  complete = m.complete();
  for (const MapCount& c : m.maps) {
    const Word file = c.fault ? Word("its file could not be read") : Word("its file was read");
    say("map {} {} {} {}: {}; {} parts, {} of {} pieces read, {} triangles", c.map.area, c.map.column,
        c.map.row, c.map.last, file, c.parts, c.pieces.read, c.pieces.named, c.pieces.triangles);
    say_fault("its file, the first fault", c.fault);
    say_fault("a piece, the first fault", c.pieces.refused.first);
    say_fault("a mesh, the first fault", c.pieces.mesh_fault);
  }
  for (const SquareCheck& s : m.squares) {
    say("area {}: ground under {} of {} points; at the borders half within {} mm, 95 in 100 within {} mm",
        s.map.area, s.covered, s.samples, s.edges.median_mm, s.edges.most_of_all_mm);
  }
  for (const ImageCount& i : m.images) {
    say("area {}: {} images in {} files, {} of another kind, {} refused", i.area, i.images, i.squares,
        i.odd, i.refused.all());
    say_fault("an image, the first fault", i.refused.first);
  }
  const TileCheck& t = m.tiles;
  say("tiles: {} in the list, {} mask files; {} opened, {} refused, {} kinds of image", t.files,
      t.mask_files, t.looked, t.refused.all(), t.kinds.size());
  say_fault("the list of tiles", t.fault);
  say_fault("the tiles' masks", t.mask_fault);
  say_fault("a tile, the first fault", t.refused.first);
  say("{} pictures of tiles unpacked in {} ms; the mean step of a colour from line to line, in hundredths: {} within a "
      "tile, {} to the right, {} to the next row, {} the wrong way round",
      t.joins.decoded, t.joins.micros / 1'000, t.joins.inside.mean(), t.joins.right.mean(), t.joins.above.mean(),
      t.joins.wrong_way.mean());
  say_fault("a tile's pixels, the first fault", t.joins.refused.first);
  if (m.scripts) {
    const ScriptCheck& s = *m.scripts;
    say("event scripts: {} there, {} read; {} of {} entity numbers of the maps above are in them", s.scripts, s.read,
        s.known_found, s.known);
    say_fault("an event script, the first fault", s.refused.first);
    if (s.proof() != ScriptProof::Good) say("so few of them that a number in 0 scripts says nothing");
    for (const NumberCount& n : s.numbers) say("number {}: in {} scripts, at {} places", n.number, n.scripts, n.places);
  }
  return put_report(write_report(m), map_vocabulary(), o.map_out);
}

int look_at_text(const GameFiles& files, const OpenGame& game, const Options& o, bool& complete) {
  say("reading the English text tables");
  std::optional<TalkLines> lines;
  if (o.talk) {
    say("looking for Lodestar's reports");
    lines = find_talk_lines(*o.talk);
    if (!lines->place) say("the place to look for them is not there");
    say("reports: {} there, {} of them can't be read, {} tell a line; {} different lines", lines->files, lines->refused,
        lines->with_lines, lines->numbers.size());
  }
  TextCheck t = check_text(files, std::move(lines));
  t.game = &game;
  complete = t.complete();
  std::uint64_t binders = 0, tables = 0, numbers = 0, without = 0;
  for (const TextBinderCount& b : t.binders) {
    binders += b.fault ? 0 : 1;
    tables += b.tables.size();
    for (const TableCount& c : b.tables) {
      numbers += c.numbers;
      without += c.without_text;
    }
    if (b.layer == TextLayer::Base || (b.fault && b.fault->kind != FaultKind::NotFound)) say_text_fault(b.fault);
    say_text_fault(b.refused.first);
  }
  say("text: {} tables in {} files; {} numbers, {} without a text", tables, binders, numbers, without);
  if (t.lines) {
    say("lines: {} of {} have a text, {} are in no table", t.lines->with_text, t.lines->found.numbers.size(),
        t.lines->nowhere);
    for (const LineCheck::Table& table : t.lines->tables) {
      say("table {}: {} lines with a text, {} without", table.number, table.with_text, table.without_text);
    }
  }
  return put_report(write_report(t), text_vocabulary(), o.text_out);
}

int run(const Options& o) {
  OpenGame game;
  if (const int bad = open_the_game(*o.exe, game); bad != 0) return bad;
  const GameFiles files(*game.install, game.oodle.get());
  bool map = true, text = true;
  if (!o.map_out.empty()) {
    if (const int bad = look_at_map(files, game, o, map); bad != 0) return bad;
  }
  if (!o.text_out.empty()) {
    if (const int bad = look_at_text(files, game, o, text); bad != 0) return bad;
  }
  say("{}; what was asked for is written",
      map && text ? Word("every file was read") : Word("there is something for us to look at"));
  return map && text ? 0 : 1;
}

int look(int argc, char** argv, bool map) {
  Options o;
  std::string out;
  Given given;
  for (int i = 0; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--help" || a == "-h") {
      show_usage(stdout);
      return 0;
    }
    if (a == "--ask") {
      given.ask = true;
    } else if (a == "--installed") {
      given.installed = true;
    } else if (a == "--out" || a == "--talk" || (map && (a == "--text" || a == "--seconds" || a == "--number"))) {
      if (i + 1 >= argc) return usage("an option needs a value");
      const std::string value = argv[++i];
      if (a == "--seconds") {
        const std::optional<unsigned> v = number(value, 3600);
        if (!v || *v == 0) return usage("a number is outside its range");
        o.seconds = *v;
      } else if (a == "--number") {
        const std::optional<unsigned> v = number(value, std::numeric_limits<unsigned>::max());
        if (!v || *v == 0 || o.numbers.size() == kMostNumbers) return usage("a number is outside its range");
        o.numbers.push_back(*v);
      } else if (a == "--talk") {
        o.talk = fs::path(value);
      } else {
        (a == "--out" ? out : o.text_out) = value;
      }
    } else if (a.rfind("--", 0) == 0) {
      return usage("an option it does not know");
    } else if (!given.exe) {
      given.exe = fs::path(a);
    } else {
      return usage("one executable at a time");
    }
  }
  if (given.ways() != 1 || out.empty()) return usage("one of <exe>, --installed and --ask, and --out, are needed");
  if (out == o.text_out) return usage("the two reports need a file each");
  (map ? o.map_out : o.text_out) = out;
  if (o.talk && o.text_out.empty()) return usage("--talk goes with the text's report, --text");
  show_disclosure(stdout);
  keep_log(out);
  if (const int none = find_executable(given); none != 0) return none;
  o.exe = std::move(given.exe);
  return run(o);
}

}  // namespace

int run_map(int argc, char** argv) { return look(argc, argv, true); }
int run_text(int argc, char** argv) { return look(argc, argv, false); }

}  // namespace en::dk::cmd
