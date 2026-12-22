// The report of the match, of the kind `devkit_check`: a closed vocabulary of whole numbers, booleans and fixed words,
// written and linted by en-gal's report.hpp. No key of it can hold a path, a name or a byte of a file.
#include <array>
#include <string_view>

#include "devkit_cmd.hpp"
#include "match.hpp"

namespace en::dk::cmd {
namespace {

using gal::report::Key;
using gal::report::Type;
using gal::report::Writer;

// The faults' names, in FaultKind's order.
constexpr std::array<std::string_view, 10> kFaults = {"not_found", "busy",        "io",     "malformed", "damaged",
                                                      "too_large", "unsupported", "no_key", "no_oodle",  "stopped"};
constexpr std::array<std::string_view, 2> kOver = {"stored", "decrypted"};
constexpr std::array<std::string_view, 3> kSalt = {"none", "before", "after"};
static_assert(static_cast<std::size_t>(FaultKind::Stopped) + 1 == kFaults.size());

constexpr Key U(std::string_view name) { return Key{name, Type::Unsigned}; }
constexpr Key B(std::string_view name) { return Key{name, Type::Boolean}; }
constexpr Key O(std::string_view name) { return Key{name, Type::Object}; }
constexpr Key A(std::string_view name, Type element = Type::Object) { return Key{name, Type::Array, element}; }
template <std::size_t N>
constexpr Key W(std::string_view name, const std::array<std::string_view, N>& words) {
  return Key{name, Type::Word, Type::Object, words};
}

constexpr auto kKeys = std::to_array<Key>({
    B("complete"), O("image"), U("file_bytes"), B("has_version"), A("file_version", Type::Unsigned), U("threads"),
    U("open_millis"),
    // each archive, by our own number
    A("archives"), U("number"), B("usable"), W("fault", kFaults), U("found"),
    // the unpacked copy
    O("copy"), U("files"), U("odd_names"), B("cut"), U("folders_dropped"), U("folders_added"), U("tried"),
    // every file looked up
    O("look_ups"), U("asked"), U("missing"), U("in_more"), U("as_own"), U("as_stored"), U("shorter"), U("other_size"),
    U("own_over"), O("refused"), U("millis"),
    // where a file's own size comes from
    O("sizes"), U("looked"), U("from_index"), U("from_packed"), U("nowhere"), O("packings"), U("kraken"), U("deflate"),
    U("zstd"), U("other"), U("odd_header"), U("binders"),
    // an even sample held against the copy, with the game closed and again while it ran
    O("closed"), O("running"), B("ran"), B("game_running"), O("compared"), U("encrypted"), U("bytes"), U("same"),
    U("same_filled"), U("other_bytes"), U("other_both"), U("unreadable"), U("too_large"), U("read_micros"),
    A("digests"), W("over", kOver), W("salt", kSalt), U("held"),
    O("oodle"), B("loaded"), U("system_error"), U("unpacked"), U("failed"), U("packed_bytes"), U("unpacked_bytes"),
    U("unpack_micros"), O("opened_binders"), U("inner_files"),
    // faults by their kind
    U("not_found"), U("busy"), U("io"), U("malformed"), U("damaged"), U("unsupported"), U("no_key"), U("no_oodle"),
    U("stopped"),
});
constexpr gal::report::Vocabulary kVocabulary{"devkit_check", 1, kKeys};

void refused(Writer& w, const FaultCounts& f) {
  w.begin_object("refused");
  for (std::size_t i = 0; i < f.of.size(); ++i) {
    if (f.of[i] != 0) w.number(kFaults[i], f.of[i]);
  }
  w.end_object();
}

void part(Writer& w, std::string_view key, const MatchPart& p) {
  w.begin_object(key);
  w.boolean("ran", p.ran);
  if (p.ran) {
    const Compared& c = p.compared;
    w.boolean("game_running", p.game_running);
    w.begin_object("compared");
    w.number("files", c.files);
    w.number("encrypted", c.encrypted);
    w.number("bytes", c.bytes);
    w.number("same", c.same);
    w.number("same_filled", c.same_filled);
    w.number("other_size", c.other_size);
    w.number("other_bytes", c.other_bytes);
    w.number("other_both", c.other_both);
    w.number("unreadable", c.unreadable);
    w.number("too_large", c.too_large);
    refused(w, c.refused);
    w.number("read_micros", c.read_micros);
    w.number("millis", c.millis);
    w.end_object();
    w.begin_array("digests");
    for (std::size_t i = 0; i < kDigestWays; ++i) {
      const DigestWay way = digest_way(i);
      w.begin_object();
      w.word("over", kOver[way.decrypted ? 1 : 0]);
      w.word("salt", kSalt[static_cast<std::size_t>(way.salt)]);
      w.number("tried", c.digest_tried[i]);
      w.number("held", c.digest_held[i]);
      w.end_object();
    }
    w.end_array();
    w.number("unpacked", c.unpacked);
    w.number("failed", c.not_unpacked);
    w.number("packed_bytes", c.packed_bytes);
    w.number("unpacked_bytes", c.unpacked_bytes);
    w.number("unpack_micros", c.unpack_micros);
    w.begin_object("opened_binders");
    w.number("files", c.binders);
    w.number("inner_files", c.binder_files);
    refused(w, c.binder_refused);
    w.end_object();
  }
  w.end_object();
}

}  // namespace

const gal::report::Vocabulary& check_vocabulary() noexcept { return kVocabulary; }

proto::Expected<std::string, gal::report::Problem> write_report(const Match& m) {
  Writer w(kVocabulary);
  w.boolean("complete", m.complete());
  w.begin_object("image");
  w.number("file_bytes", m.file_bytes);
  w.boolean("has_version", m.has_version);
  w.begin_array("file_version");
  for (const std::uint16_t v : m.file_version) w.number(v);
  w.end_array();
  w.end_object();
  w.number("threads", m.threads);
  w.number("open_millis", m.open_millis);

  w.begin_array("archives");
  for (std::size_t i = 0; i < m.archives.size(); ++i) {
    w.begin_object();
    w.number("number", i);
    w.boolean("usable", !m.archives[i]);
    if (m.archives[i]) w.word("fault", to_string(m.archives[i]->kind));
    w.number("found", i < m.look_ups.by_archive.size() ? m.look_ups.by_archive[i] : 0);
    w.end_object();
  }
  w.end_array();

  w.begin_object("copy");
  w.number("files", m.copy_files);
  w.number("odd_names", m.copy_unsupported);
  w.boolean("cut", m.copy_cut);
  w.number("folders_dropped", static_cast<std::uint64_t>(m.shift.folders > 0 ? m.shift.folders : 0));
  w.number("folders_added", static_cast<std::uint64_t>(m.shift.folders < 0 ? -m.shift.folders : 0));
  w.number("tried", m.shift.tried);
  w.number("found", m.shift.found);
  w.end_object();

  const LookUps& l = m.look_ups;
  w.begin_object("look_ups");
  w.number("asked", l.asked);
  w.number("found", l.found);
  w.number("missing", l.missing);
  w.number("in_more", l.in_more);
  w.number("as_own", l.as_own);
  w.number("as_stored", l.as_stored);
  w.number("shorter", l.shorter);
  w.number("other_size", l.other_size);
  w.number("own_over", l.own_over);
  refused(w, l.refused);
  w.boolean("cut", l.cut);
  w.number("millis", l.millis);
  w.end_object();

  const SizeCounts& s = m.sizes;
  w.begin_object("sizes");
  w.number("looked", s.looked);
  w.number("from_index", s.from_index);
  w.number("from_packed", s.from_packed);
  w.number("nowhere", s.nowhere);
  w.begin_object("packings");
  w.number("kraken", s.packings[static_cast<std::size_t>(Packing::Kraken)]);
  w.number("deflate", s.packings[static_cast<std::size_t>(Packing::Deflate)]);
  w.number("zstd", s.packings[static_cast<std::size_t>(Packing::Zstd)]);
  w.number("other", s.packings[static_cast<std::size_t>(Packing::Other)]);
  w.end_object();
  w.number("odd_header", s.odd_header);
  w.number("binders", s.binders);
  refused(w, s.refused);
  w.boolean("cut", s.cut);
  w.number("millis", s.millis);
  w.end_object();

  w.begin_object("oodle");
  w.boolean("loaded", !m.oodle);
  if (m.oodle) w.number("system_error", m.oodle->value);
  w.end_object();

  part(w, "closed", m.closed);
  part(w, "running", m.running);
  return w.finish();
}

}  // namespace en::dk::cmd
