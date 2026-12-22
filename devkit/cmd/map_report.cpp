// The report of the map's check, of the kind `devkit_map`: a closed vocabulary of whole numbers, booleans and fixed
// words. No key of it can hold a path, a name or a byte of a file.
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include "devkit_cmd.hpp"
#include "map_check.hpp"
#include "words.hpp"

namespace en::dk::cmd {
namespace {

using namespace words;
using gal::report::Writer;

constexpr std::array<std::string_view, 11> kFormats = {"other", "bc1", "bc2",   "bc3",   "bc4", "bc5",
                                                       "bc6",   "bc7", "rgba8", "bgra8", "bgr8"};
static_assert(static_cast<std::size_t>(PixelFormat::Bgr8) + 1 == kFormats.size());
constexpr std::array<std::string_view, 3> kProofs = {"untried", "weak", "good"};  // ScriptProof's

constexpr auto kKeys = std::to_array<Key>({
    B("complete"), U("millis"), O("game"), U("file_bytes"), B("has_version"), A("file_version", Type::Unsigned),
    U("archives"), U("usable"), B("oodle"), U("system_error"),
    // each map: its placement file, its pieces and how they are placed; heights in centimetres
    A("maps"), A("map", Type::Unsigned), W("fault", kFaultWords), U("version"), U("models"), U("parts"),
    A("parts_by_type", Type::Unsigned), O("pieces"), U("named"), U("read"), U("odd_names"), O("refused"), U("meshes"),
    U("faulty_meshes"), U("corners"), U("triangles"), U("coarser_sets"), S("low_cm"), S("high_cm"), O("placed"),
    U("at_origin"), U("near_origin"), U("farther"), U("as_numbered"), U("turned"), U("scaled"),
    // the ground of the two squares, and the levels of detail in one small tile of each
    A("squares"), U("samples"), U("covered"), U("edge_samples"), B("full"), O("edges"), O("far"), U("median_mm"),
    U("most_mm"), U("root_mean_square_mm"), U("largest_mm"), A("levels"), U("against"), O("steps"),
    // the areas' images: how many different values each channel holds, red, green and blue
    A("images"), U("area"), U("found"), U("pictures"), U("odd"), A("first_values", Type::Unsigned),
    A("second_values", Type::Unsigned),
    // the tiles
    O("tiles"), W("mask_fault", kFaultWords), U("files"), U("mask_files"), A("sheets"), U("sheet"), U("level"),
    U("places"), U("entries"), U("existing"), U("wanted"), U("there"), U("left_over"), U("left_over_places"),
    U("looked"), U("textures"), U("same_name"), U("bytes"), U("most_levels"), A("kinds"), W("format", kFormats),
    O("joins"), U("decoded"), U("micros"), O("inside"), O("right"), O("above"), O("wrong_way"), U("pairs"),
    U("points"), U("mean_hundredths"),
    U("code"), U("width"), U("height"), U("count"), U("other_kinds"),
    // the event scripts that hold the numbers that were asked about
    O("scripts"), U("asked"), U("in_archives"), U("common"), U("known"), U("known_found"), W("search", kProofs),
    A("numbers"), U("number"), U("in_scripts"), U("odd_places"), A("where"),
    // faults by their kind
    U("not_found"), U("busy"), U("io"), U("malformed"), U("damaged"), U("too_large"), U("unsupported"), U("no_key"),
    U("no_oodle"), U("stopped"),
});
constexpr gal::report::Vocabulary kVocabulary{"devkit_map", 1, kKeys};

void put_map(Writer& w, MapId map) {
  w.begin_array("map");
  for (const std::uint8_t n : {map.area, map.column, map.row, map.last}) w.number(n);
  w.end_array();
}

void put_span(Writer& w, const Span& s) {
  if (!s.any()) return;
  const auto cm = [](float metres) {
    return std::llround(std::clamp(static_cast<double>(metres), -1e7, 1e7) * 100);
  };
  w.signed_number("low_cm", cm(s.low));
  w.signed_number("high_cm", cm(s.high));
}

void put_steps(Writer& w, std::string_view key, const Steps::Sum& s) {
  w.begin_object(key);
  w.number("samples", s.samples);
  w.number("median_mm", s.median_mm);
  w.number("most_mm", s.most_of_all_mm);
  w.number("root_mean_square_mm", s.root_mean_square_mm);
  w.number("largest_mm", s.largest_mm);
  w.end_object();
}

void put(Writer& w, const MapCount& m) {
  w.begin_object();
  put_map(w, m.map);
  if (m.fault) {
    w.word("fault", to_string(m.fault->kind));
    return w.end_object();
  }
  w.number("version", m.version);
  w.number("models", m.models);
  w.number("parts", m.parts);
  w.begin_array("parts_by_type");
  for (const std::uint64_t n : m.by_type) w.number(n);
  w.end_array();
  const PieceCounts& p = m.pieces;
  w.begin_object("pieces");
  w.number("named", p.named);
  w.number("read", p.read);
  w.number("odd_names", p.odd_names);
  put_refused(w, p.refused);
  w.number("meshes", p.meshes);
  w.number("faulty_meshes", p.faulty_meshes);
  w.number("corners", p.corners);
  w.number("triangles", p.triangles);
  w.number("coarser_sets", p.coarser_sets);
  put_span(w, p.height);
  w.end_object();
  const PlacedCounts& c = m.placed;
  w.begin_object("placed");
  w.number("parts", c.parts);
  w.number("at_origin", c.at_origin);
  w.number("near_origin", c.near_origin);
  w.number("farther", c.farther);
  w.number("as_numbered", c.as_numbered);
  w.number("turned", c.turned);
  w.number("scaled", c.scaled);
  w.end_object();
  w.end_object();
}

void put(Writer& w, const TileCheck& t) {
  w.begin_object("tiles");
  if (t.fault) w.word("fault", to_string(t.fault->kind));
  if (t.mask_fault) w.word("mask_fault", to_string(t.mask_fault->kind));
  w.number("files", t.files);
  w.number("odd_names", t.odd_names);
  w.number("mask_files", t.mask_files);
  w.begin_array("sheets");
  for (const SheetCount& s : t.sheets) {
    w.begin_object();
    w.number("sheet", s.sheet);
    w.number("level", s.level);
    w.number("files", s.files);
    w.number("places", s.places);
    w.number("entries", s.entries);
    w.number("existing", s.existing);
    w.number("wanted", s.wanted);
    w.number("there", s.there);
    w.number("left_over", s.left_over);
    w.number("left_over_places", s.left_over_places);
    w.end_object();
  }
  w.end_array();
  w.number("looked", t.looked);
  put_refused(w, t.refused);
  w.number("textures", t.textures);
  w.number("same_name", t.same_name);
  w.number("bytes", t.bytes);
  w.number("most_levels", t.most_levels);
  w.begin_array("kinds");
  for (const TileCheck::Kind& k : t.kinds) {
    w.begin_object();
    w.word("format", kFormats[static_cast<std::size_t>(k.format)]);
    w.number("code", k.code);
    w.number("width", k.width);
    w.number("height", k.height);
    w.number("count", k.count);
    w.end_object();
  }
  w.end_array();
  w.number("other_kinds", t.other_kinds);
  w.begin_object("joins");
  w.number("looked", t.joins.tiles);
  w.number("decoded", t.joins.decoded);
  put_refused(w, t.joins.refused);
  w.number("micros", t.joins.micros);
  const auto put_joins = [&](std::string_view name, const JoinCheck::Steps& s) {
    w.begin_object(name);
    w.number("pairs", s.pairs);
    w.number("points", s.points);
    w.number("mean_hundredths", s.mean());
    w.end_object();
  };
  put_joins("inside", t.joins.inside);
  put_joins("right", t.joins.right);
  put_joins("above", t.joins.above);
  put_joins("wrong_way", t.joins.wrong_way);
  w.end_object();
  w.end_object();
}

void put(Writer& w, const ScriptCheck& s) {
  w.begin_object("scripts");
  w.number("asked", s.asked);
  w.number("in_archives", s.scripts);
  w.number("read", s.read);
  w.number("common", s.common);
  put_refused(w, s.refused);
  w.number("bytes", s.bytes);
  w.number("millis", s.millis);
  w.number("known", s.known);
  w.number("known_found", s.known_found);
  w.word("search", kProofs[static_cast<std::size_t>(s.proof())]);
  w.begin_array("numbers");
  for (const NumberCount& n : s.numbers) {
    w.begin_object();
    w.number("number", n.number);
    w.number("in_scripts", n.scripts);
    w.number("common", n.common);
    w.number("places", n.places);
    w.number("odd_places", n.odd_places);
    w.begin_array("where");
    for (const MapId map : n.maps) {
      w.begin_object();
      put_map(w, map);
      w.end_object();
    }
    w.end_array();
    w.end_object();
  }
  w.end_array();
  w.end_object();
}

}  // namespace

const gal::report::Vocabulary& map_vocabulary() noexcept { return kVocabulary; }

proto::Expected<std::string, gal::report::Problem> write_report(const MapCheck& m) {
  Writer w(kVocabulary);
  w.boolean("complete", m.complete());
  w.number("millis", m.millis);
  put_game(w, m.game);
  w.begin_array("maps");
  for (const MapCount& c : m.maps) put(w, c);
  w.end_array();
  w.begin_array("squares");
  for (const SquareCheck& s : m.squares) {
    w.begin_object();
    put_map(w, s.map);
    w.number("samples", s.samples);
    w.number("covered", s.covered);
    put_span(w, s.top);
    w.number("edge_samples", s.edge_samples);
    put_steps(w, "edges", s.edges);
    put_steps(w, "far", s.far);
    w.boolean("full", s.full);
    w.end_object();
  }
  w.end_array();
  w.begin_array("levels");
  for (const LevelCheck& l : m.levels) {
    w.begin_object();
    put_map(w, l.tile);
    w.number("against", l.against);
    put_steps(w, "steps", l.steps);
    w.end_object();
  }
  w.end_array();
  w.begin_array("images");
  for (const ImageCount& i : m.images) {
    w.begin_object();
    w.number("area", i.area);
    w.number("found", i.squares);
    w.number("pictures", i.images);
    w.number("odd", i.odd);
    put_refused(w, i.refused);
    constexpr std::array<std::string_view, 2> kWhich = {"first_values", "second_values"};
    for (std::size_t n = 0; n < kWhich.size(); ++n) {
      w.begin_array(kWhich[n]);
      for (const std::uint64_t v : i.values[n]) w.number(v);
      w.end_array();
    }
    w.end_object();
  }
  w.end_array();
  put(w, m.tiles);
  if (m.scripts) put(w, *m.scripts);
  return w.finish();
}

}  // namespace en::dk::cmd
