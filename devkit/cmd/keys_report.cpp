// The report of the key check, of the kind `devkit_keys`: a closed vocabulary of whole numbers, booleans and fixed
// words, written and linted by en-gal's report.hpp. No key of it can hold a byte, a text or a name, and none says where
// in the file a key lies.
#include <array>
#include <string_view>

#include "devkit_cmd.hpp"
#include "key_check.hpp"

namespace en::dk::cmd {
namespace {

using gal::report::Key;
using gal::report::Type;
using gal::report::Writer;

constexpr std::array<std::string_view, 5> kBy = {"none", "plain", "text", "binary", "trial"};
constexpr std::array<std::string_view, 6> kExponent = {"e3", "e5", "e17", "e257", "e65537", "other"};
constexpr std::array<std::string_view, 3> kTrial = {"not_run", "cut", "whole"};
constexpr std::array<std::string_view, 3> kOrder = {"little", "big", "other"};
constexpr std::array<std::string_view, 5> kSection = {"headers", "code", "read_only", "writable", "outside"};

constexpr Key U(std::string_view name) { return Key{name, Type::Unsigned}; }
constexpr Key B(std::string_view name) { return Key{name, Type::Boolean}; }
constexpr Key O(std::string_view name) { return Key{name, Type::Object}; }
template <std::size_t N>
constexpr Key W(std::string_view name, const std::array<std::string_view, N>& words) {
  return Key{name, Type::Word, Type::Object, words};
}

constexpr auto kKeys = std::to_array<Key>({
    B("complete"), U("archives_opened"),
    // the executable
    O("image"), U("file_bytes"), B("has_version"), Key{"file_version", Type::Array, Type::Unsigned}, U("sections"),
    // the quick searches
    O("quick"), U("labels"), U("texts"), U("text_keys"), U("binary_keys"), U("refused"), U("kept"), B("full"),
    U("millis"),
    // the trial
    O("trial"), B("ran"), B("cut"), U("threads"), U("permille"), U("windows"), U("shaped"), U("varied"), U("coprime"),
    U("chance"), U("keys"), B("close_together"), B("evenly_spaced"),
    // each archive, by our own number: its place in the list
    Key{"archives", Type::Array, Type::Object}, U("number"), U("depth"), U("index_bytes"), U("data_bytes"),
    B("whole_blocks"), W("opened_by", kBy), W("tried", kTrial), U("blocks_opened"),
    O("key"), U("bits"), W("exponent", kExponent), W("order", kOrder), U("align"), W("section", kSection),
    // what its index says, held against the lead
    O("index"), B("holds"), B("magic"), U("version"), B("size_holds"), U("tail"), U("salt_length"), U("buckets"),
    U("buckets_in"), U("entry_bytes"), U("entries"), U("in_bucket"), U("same_hash"), U("data_in"), U("data_overlap"),
    U("stored_bytes"), U("own_size"), O("digests"), O("file_keys"), U("present"), U("shape_holds"), U("ranges"),
    U("empty"),
});
constexpr gal::report::Vocabulary kVocabulary{"devkit_keys", 1, kKeys};

template <std::size_t N, class E>
std::string_view word(const std::array<std::string_view, N>& words, E e) noexcept {
  const std::size_t i = static_cast<std::size_t>(e);
  return i < N ? words[i] : words[N - 1];
}

void part(Writer& w, std::string_view key, const PartFacts& f) {
  w.begin_object(key);
  w.number("present", f.present);
  w.number("shape_holds", f.holds);
  w.number("ranges", f.ranges);
  w.number("empty", f.empty);
  w.end_object();
}

void archive(Writer& w, std::size_t number, const ArchiveCheck& a) {
  w.begin_object();
  w.number("number", number);
  w.number("depth", a.depth);
  w.number("index_bytes", a.index_bytes);
  w.number("data_bytes", a.data_bytes);
  w.boolean("whole_blocks", a.whole_blocks);
  w.word("opened_by", word(kBy, a.by));
  w.word("tried", word(kTrial, a.trial));
  w.number("blocks_opened", a.blocks_opened);
  if (a.key_bits != 0) {
    w.begin_object("key");
    w.number("bits", a.key_bits);
    w.word("exponent", word(kExponent, a.exponent));
    if (a.by == OpenedBy::Trial) {
      w.word("order", a.order == NumberOrder::Big ? "big" : "little");
      w.number("align", a.align);
      w.word("section", word(kSection, a.section));
    }
    w.end_object();
  }
  if (a.opened()) {
    const IndexFacts& f = a.index;
    w.begin_object("index");
    w.boolean("holds", f.holds());
    w.boolean("magic", f.magic);
    w.word("order", word(kOrder, f.order));
    w.number("version", f.version);
    w.boolean("size_holds", f.size_holds);
    w.number("tail", f.tail);
    w.number("salt_length", f.salt_length);
    w.number("buckets", f.buckets);
    w.number("buckets_in", f.buckets_in);
    w.number("entry_bytes", f.entry_bytes);
    w.number("entries", f.entries);
    w.number("in_bucket", f.in_bucket);
    w.number("same_hash", f.same_hash);
    w.number("data_in", f.data_in);
    w.number("data_overlap", f.data_overlap);
    w.number("stored_bytes", f.stored_bytes);
    w.number("own_size", f.own_size);
    w.boolean("cut", f.cut);
    part(w, "digests", f.digest);
    part(w, "file_keys", f.key);
    w.end_object();
  }
  w.end_object();
}

}  // namespace

const gal::report::Vocabulary& keys_vocabulary() noexcept { return kVocabulary; }

proto::Expected<std::string, gal::report::Problem> write_report(const KeyCheck& c) {
  Writer w(kVocabulary);
  w.boolean("complete", c.complete());
  w.number("archives_opened", c.opened());
  w.begin_object("image");
  w.number("file_bytes", c.file_bytes);
  w.boolean("has_version", c.has_version);
  w.begin_array("file_version");
  for (const std::uint16_t v : c.file_version) w.number(v);
  w.end_array();
  w.number("sections", c.sections);
  w.end_object();

  w.begin_object("quick");
  w.number("labels", c.quick.labels);
  w.number("texts", c.quick.texts);
  w.number("text_keys", c.quick.text_keys);
  w.number("binary_keys", c.quick.binary_keys);
  w.number("refused", c.quick.refused);
  w.number("kept", c.quick_kept);
  w.boolean("full", c.quick.full);
  w.number("millis", c.quick_millis);
  w.end_object();

  w.begin_object("trial");
  w.boolean("ran", c.trial_ran);
  if (c.trial_ran) {
    w.boolean("cut", c.trial_cut);
    w.number("threads", c.trial_threads);
    w.number("permille", c.trial_permille);
    w.number("windows", c.trial.windows);
    w.number("shaped", c.trial.shaped);
    w.number("varied", c.trial.varied);
    w.number("coprime", c.trial.coprime);
    w.number("chance", c.trial.chance);
    w.number("keys", c.trial_keys);
    w.boolean("close_together", c.close_together);
    w.boolean("evenly_spaced", c.evenly_spaced);
    w.number("millis", c.trial_millis);
  }
  w.end_object();

  w.begin_array("archives");
  for (std::size_t i = 0; i < c.archives.size(); ++i) archive(w, i, c.archives[i]);
  w.end_array();
  return w.finish();
}

}  // namespace en::dk::cmd
