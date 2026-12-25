#include "en/dk/messages.hpp"

#include <limits>
#include <span>
#include <type_traits>
#include <utility>

#include <nlohmann/json.hpp>

#include "en/proto/fixed.hpp"
#include "en/proto/json.hpp"

namespace en::dk::messages {
namespace {

using nlohmann::json;
using proto::Unexpected;

constexpr std::uint32_t kMost32 = std::numeric_limits<std::uint32_t>::max();
constexpr std::uint32_t kMostTile = kTileSide * kTileSide;

constexpr std::array<std::string_view, 12> kOutcomes = {"ok",        "not_found", "busy",        "io",
                                                        "malformed", "damaged",   "too_large",   "unsupported",
                                                        "no_key",    "no_oodle",  "stopped",     "failed"};
constexpr std::array<std::string_view, 3> kMaps = {"base", "under", "expansion"};
constexpr std::array<std::string_view, 2> kBinders = {"items", "menus"};
constexpr std::array<std::string_view, 1> kPictures = {"icons"};
constexpr std::array<std::string_view, 2> kQualities = {"high", "low"};
constexpr std::array<std::string_view, 11> kFormats = {"other", "bc1", "bc2",   "bc3",   "bc4", "bc5",
                                                       "bc6",   "bc7", "rgba8", "bgra8", "bgr8"};
constexpr std::array<std::string_view, 3> kHas = {"no_number", "no_text", "text"};
constexpr std::array<std::string_view, kParts> kPartNames = {"masks", "tiles",     "tile", "items",
                                                             "menus", "placement", "model"};
constexpr std::array<std::string_view, 7> kBroken = {"head_length", "body_length", "not_ours", "word",
                                                     "fields",      "range",       "body"};

template <class E, std::size_t N>
std::string_view name_of(const std::array<std::string_view, N>& names, E value) noexcept {
  const auto at = static_cast<std::size_t>(value);
  return at < N ? names[at] : std::string_view();
}

// The fields of one object, each asked for once. The first that isn't as it has to be is the answer; the end says
// whether there were others.
class Fields {
 public:
  explicit Fields(const json& object) : object_(&object) {}

  std::string_view word(const char* name) { return word(next(name)); }
  template <class E, std::size_t N>
  E one_of(const char* name, const std::array<std::string_view, N>& names) {
    return one_of<E>(next(name), names);
  }
  template <class E, std::size_t N>
  E one_of(const json* v, const std::array<std::string_view, N>& names) {
    const std::string_view w = word(v);
    for (std::size_t i = 0; i < N; ++i) {
      if (!broken_ && names[i] == w) return static_cast<E>(i);
    }
    wrong(Broken::Word);
    return E{};
  }
  std::uint32_t number(const char* name, std::uint32_t least = 0, std::uint32_t most = kMost32) {
    return whole(next(name), least, most);
  }
  std::int32_t below_zero_too(const char* name) { return either_sign(next(name)); }
  std::optional<std::int32_t> perhaps(const char* name) {
    const json* const v = next(name);
    if (v != nullptr && v->is_null()) return std::nullopt;
    return either_sign(v);
  }
  std::optional<std::uint32_t> perhaps_number(const char* name) {
    const json* const v = next(name);
    if (v != nullptr && v->is_null()) return std::nullopt;
    return whole(v, 0, kMost32);
  }
  bool flag(const char* name) {
    const json* const v = next(name);
    if (v == nullptr || !v->is_boolean()) return wrong(Broken::Fields), false;
    return v->get<bool>();
  }
  // Each number of a list, held to its bounds.
  std::vector<std::uint32_t> list(const json* v, std::size_t length, std::uint32_t most) {
    std::vector<std::uint32_t> out;
    if (v == nullptr || !v->is_array() || v->size() != length) return wrong(Broken::Fields), out;
    for (const json& one : *v) out.push_back(whole(&one, 0, most));
    return out;
  }
  const json* next(const char* name) {
    ++asked_;
    const auto it = object_->find(name);
    return it == object_->end() ? nullptr : &*it;
  }
  void wrong(Broken why) {
    if (!broken_) broken_ = why;
  }

  [[nodiscard]] std::optional<Broken> end() {
    if (object_->size() != asked_) wrong(Broken::Fields);
    return broken_;
  }

  std::uint32_t whole(const json* v, std::uint32_t least, std::uint32_t most) {
    if (v == nullptr || !v->is_number_integer()) return wrong(Broken::Fields), 0;
    if (!v->is_number_unsigned()) return wrong(Broken::Range), 0;
    const auto n = v->get<std::uint64_t>();
    if (n < least || n > most) return wrong(Broken::Range), 0;
    return static_cast<std::uint32_t>(n);
  }

 private:
  std::string_view word(const json* v) {
    if (v == nullptr || !v->is_string()) return wrong(Broken::Fields), std::string_view();
    return v->get_ref<const std::string&>();
  }
  std::int32_t either_sign(const json* v) {
    if (v == nullptr || !v->is_number_integer()) return wrong(Broken::Fields), 0;
    constexpr auto kMost = std::numeric_limits<std::int32_t>::max();
    if (v->is_number_unsigned() && v->get<std::uint64_t>() > std::uint64_t{kMost}) return wrong(Broken::Range), 0;
    const auto n = v->get<std::int64_t>();
    if (n < std::numeric_limits<std::int32_t>::min()) return wrong(Broken::Range), 0;
    return static_cast<std::int32_t>(n);
  }

  const json* object_;
  std::size_t asked_ = 0;
  std::optional<Broken> broken_;
};

std::size_t length_at(const std::array<char, kLengthsBytes>& bytes, std::size_t at) noexcept {
  std::uint32_t out = 0;
  for (std::size_t i = 0; i < 4; ++i) out |= std::uint32_t{static_cast<unsigned char>(bytes[at + i])} << (8 * i);
  return out;
}

proto::Expected<Lengths, Broken> lengths(const std::array<char, kLengthsBytes>& bytes, std::size_t most) noexcept {
  const Lengths out{length_at(bytes, 0), length_at(bytes, 4)};
  if (out.head == 0 || out.head > kMostHead) return Unexpected{Broken::HeadLength};
  if (out.body > most) return Unexpected{Broken::BodyLength};
  return out;
}

// The head as an object, when it is written as this library writes one: so a field given twice, a space or another way
// to write a number is none of ours.
proto::Expected<json, Broken> object_of(std::string_view head) {
  proto::ParsedJson parsed = proto::parse_json(head, {kMostHead, 4});
  if (!parsed.ok() || !parsed.value.is_object() || parsed.value.dump() != head) return Unexpected{Broken::NotOurs};
  return std::move(parsed.value);
}

std::string with_lengths(const json& head, std::string_view body) {
  const std::string text = head.dump();
  std::string out;
  out.reserve(kLengthsBytes + text.size() + body.size());
  for (const std::size_t length : {text.size(), body.size()}) {
    for (unsigned i = 0; i < 4; ++i) out += static_cast<char>(length >> (8 * i) & 0xff);
  }
  return out += text, out += body;
}

bool is_label(std::string_view label) noexcept {
  for (const char c : label) {
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (!letter && c != '.' && c != '-' && c != '+') return false;
  }
  return !label.empty() && label.size() <= kMostLabel;
}

// A body where none belongs is a broken rule too.
template <class Message, class All>
proto::Expected<All, Broken> finished(Fields& fields, Message message, std::optional<Broken> body) {
  if (const auto broken = fields.end()) return Unexpected{*broken};
  if (body) return Unexpected{*body};
  return All{std::move(message)};
}

std::optional<Broken> none(std::string_view body) noexcept {
  return body.empty() ? std::nullopt : std::optional(Broken::BodyLength);
}

json list_of(const std::array<std::uint32_t, 4>& numbers) { return json(numbers); }
template <class T>
json or_null(const std::optional<T>& n) {
  return n ? json(*n) : json(nullptr);
}

// One image of a pack: its format, its two sides, its levels and those stored. The name is the body's.
PackFound::Image image_of(Fields& f, const json& v) {
  PackFound::Image out;
  if (!v.is_array() || v.size() != 5) return f.wrong(Broken::Fields), out;
  out.format = f.one_of<PackFound::Format>(&v[0], kFormats);
  out.width = f.whole(&v[1], 0, kMostSide);
  out.height = f.whole(&v[2], 0, kMostSide);
  out.levels = f.whole(&v[3], 0, kMostLevels);
  out.stored = f.whole(&v[4], 0, kMostStored);
  if (out.levels != 0 &&
      (out.width == 0 || out.height == 0 || out.stored == 0 || out.levels != levels_of(out.width, out.height))) {
    f.wrong(Broken::Range);
  }
  return out;
}

// The images' names, a line each: none has a control character of its own.
std::optional<Broken> read_names(std::string_view body, std::vector<PackFound::Image>& images) {
  if (!proto::valid_utf8(body)) return Broken::Body;
  for (PackFound::Image& image : images) {
    const std::size_t end = body.find('\n');
    if (end == std::string_view::npos) return Broken::Body;
    image.name = std::string(body.substr(0, end));
    for (const char c : image.name) {
      if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return Broken::Body;
    }
    body.remove_prefix(end + 1);
  }
  return none(body);
}

}  // namespace

std::string_view to_string(Outcome outcome) noexcept { return name_of(kOutcomes, outcome); }
std::string_view to_string(Broken broken) noexcept { return name_of(kBroken, broken); }

proto::Expected<Lengths, Broken> question_lengths(const std::array<char, kLengthsBytes>& bytes) noexcept {
  return lengths(bytes, kMostAsked);
}
proto::Expected<Lengths, Broken> answer_lengths(const std::array<char, kLengthsBytes>& bytes) noexcept {
  return lengths(bytes, kMostAnswered);
}

proto::Expected<Question, Broken> read_question(std::string_view head, std::string_view body) {
  if (body.size() > kMostAsked) return Unexpected{Broken::BodyLength};
  const auto object = object_of(head);
  if (!object) return Unexpected{object.error()};
  Fields f(*object);
  const std::string_view word = f.word("t");
  if (word == "open") {
    f.number("v", kVersion, kVersion);
    std::optional<Broken> wrong;
    if (body.empty() || body.find('\0') != std::string_view::npos || !proto::valid_utf8(body)) wrong = Broken::Body;
    return finished<Open, Question>(f, Open{std::string(body)}, wrong);
  }
  if (word == "check") return finished<Check, Question>(f, Check{f.number("id", 1)}, none(body));
  if (word == "maps") return finished<Maps, Question>(f, Maps{f.number("id", 1)}, none(body));
  if (word == "tile") {
    Tile q;
    q.id = f.number("id", 1);
    q.map = f.one_of<Map>("map", kMaps);
    q.level = f.number("level", 0, kPlaces.size() - 1);
    q.column = f.number("column", 0, kPlaces[q.level] - 1);
    q.row = f.number("row", 0, kPlaces[q.level] - 1);
    return finished<Tile, Question>(f, q, none(body));
  }
  if (word == "tables") {
    Tables q;
    q.id = f.number("id", 1);
    q.binder = f.one_of<Binder>("binder", kBinders);
    return finished<Tables, Question>(f, q, none(body));
  }
  if (word == "text") {
    Text q;
    q.id = f.number("id", 1);
    q.binder = f.one_of<Binder>("binder", kBinders);
    q.table = static_cast<std::int32_t>(f.number("table", 0, std::numeric_limits<std::int32_t>::max()));
    q.number = f.below_zero_too("number");
    return finished<Text, Question>(f, q, none(body));
  }
  if (word == "packs") {
    Packs q;
    q.id = f.number("id", 1);
    q.kind = f.one_of<Pictures>("kind", kPictures);
    return finished<Packs, Question>(f, q, none(body));
  }
  if (word == "pack") {
    Pack q;
    q.id = f.number("id", 1);
    q.kind = f.one_of<Pictures>("kind", kPictures);
    q.number = f.number("number");
    return finished<Pack, Question>(f, q, none(body));
  }
  if (word == "image") {
    Image q;
    q.id = f.number("id", 1);
    q.kind = f.one_of<Pictures>("kind", kPictures);
    q.number = f.number("number");
    q.image = f.number("image", 0, kMostImages - 1);
    q.level = f.number("level", 0, kMostLevels - 1);
    q.column = f.number("column", 0, tiles_along(kMostSide, q.level) - 1);
    q.row = f.number("row", 0, tiles_along(kMostSide, q.level) - 1);
    return finished<Image, Question>(f, q, none(body));
  }
  return Unexpected{Broken::Word};
}

proto::Expected<Answer, Broken> read_answer(std::string_view head, std::string_view body) {
  if (body.size() > kMostAnswered) return Unexpected{Broken::BodyLength};
  const auto object = object_of(head);
  if (!object) return Unexpected{object.error()};
  Fields f(*object);
  const std::string_view word = f.word("t");
  if (word == "ready") {
    Ready a;
    f.number("v", kVersion, kVersion);
    a.label = f.word("label");
    if (!is_label(a.label)) f.wrong(Broken::Range);
    if (const json* const game = f.next("game"); game == nullptr || !game->is_null()) {
      const auto numbers = f.list(game, 4, 0xffff);
      if (numbers.size() == 4) a.game = {numbers[0], numbers[1], numbers[2], numbers[3]};
    }
    a.archives = f.number("archives");
    a.usable = f.number("usable");
    a.oodle = f.one_of<Outcome>("oodle", kOutcomes);
    a.lowered = f.flag("lowered");
    if (a.usable > a.archives) f.wrong(Broken::Range);
    return finished<Ready, Answer>(f, std::move(a), none(body));
  }
  if (word == "check") {
    Checked a;
    a.id = f.number("id", 1);
    a.millis = f.number("millis");
    const json* const parts = f.next("parts");
    if (parts == nullptr || !parts->is_object()) return Unexpected{Broken::Fields};
    Fields p(*parts);
    for (std::size_t i = 0; i < kParts; ++i) a.parts[i] = p.one_of<Outcome>(kPartNames[i].data(), kOutcomes);
    if (const auto broken = p.end()) f.wrong(*broken);
    return finished<Checked, Answer>(f, a, none(body));
  }
  if (word == "maps") {
    MapsFound a;
    a.id = f.number("id", 1);
    constexpr std::uint32_t kMost = kPlaces[0] * kPlaces[0];
    a.base = f.number("base", 0, kMost);
    a.under = f.number("under", 0, kMost);
    a.expansion = f.number("expansion", 0, kMost);
    return finished<MapsFound, Answer>(f, a, none(body));
  }
  if (word == "tile") {
    TileDrawn a;
    a.id = f.number("id", 1);
    a.seen = f.number("seen", 0, kMostTile);
    std::optional<Broken> wrong;
    if (body.size() != (a.seen == 0 ? 0 : kTileBytes)) wrong = Broken::BodyLength;
    a.pixels = std::string(body);
    return finished<TileDrawn, Answer>(f, std::move(a), wrong);
  }
  if (word == "tables") {
    TablesFound a;
    a.id = f.number("id", 1);
    a.refused = f.number("refused");
    const json* const tables = f.next("tables");
    if (tables == nullptr || !tables->is_array()) return Unexpected{Broken::Fields};
    if (tables->size() > kMostTables) return Unexpected{Broken::Range};
    for (const json& table : *tables) {
      const auto n = f.list(&table, 3, kMost32);
      if (n.size() != 3) break;
      if (n[0] > std::uint32_t{std::numeric_limits<std::int32_t>::max()} || n[2] > n[1]) f.wrong(Broken::Range);
      a.tables.push_back({static_cast<std::int32_t>(n[0]), n[1], n[2]});
    }
    return finished<TablesFound, Answer>(f, std::move(a), none(body));
  }
  if (word == "text") {
    TextFound a;
    a.id = f.number("id", 1);
    a.has = f.one_of<TextFound::Has>("has", kHas);
    a.before = f.perhaps("before");
    a.after = f.perhaps("after");
    std::optional<Broken> wrong;
    if (a.has != TextFound::Has::Text) wrong = none(body);
    if (!wrong && !proto::valid_utf8(body)) wrong = Broken::Body;
    a.text = std::string(body);
    return finished<TextFound, Answer>(f, std::move(a), wrong);
  }
  if (word == "packs") {
    PacksFound a;
    a.id = f.number("id", 1);
    a.packs = f.number("packs");
    a.first = f.perhaps_number("first");
    if (a.first.has_value() != (a.packs != 0)) f.wrong(Broken::Range);
    return finished<PacksFound, Answer>(f, a, none(body));
  }
  if (word == "pack") {
    PackFound a;
    a.id = f.number("id", 1);
    if (const json* const quality = f.next("quality"); quality == nullptr || !quality->is_null()) {
      a.quality = f.one_of<PackFound::Quality>(quality, kQualities);
    }
    a.why = f.one_of<Outcome>("why", kOutcomes);
    a.before = f.perhaps_number("before");
    a.after = f.perhaps_number("after");
    a.more = f.number("more");
    const json* const images = f.next("images");
    if (images == nullptr || !images->is_array()) return Unexpected{Broken::Fields};
    if (images->size() > kMostImages) return Unexpected{Broken::Range};
    for (const json& image : *images) a.images.push_back(image_of(f, image));
    if ((!a.quality || a.why != Outcome::Ok) && (!a.images.empty() || a.more != 0)) f.wrong(Broken::Range);
    if (!a.quality && a.why != Outcome::Ok) f.wrong(Broken::Range);
    const auto wrong = read_names(body, a.images);
    return finished<PackFound, Answer>(f, std::move(a), wrong);
  }
  if (word == "image") {
    ImageDrawn a;
    a.id = f.number("id", 1);
    a.seen = f.number("seen", 0, kMostTile);
    std::optional<Broken> wrong;
    if (body.size() != (a.seen == 0 ? 0 : kTileBytes)) wrong = Broken::BodyLength;
    a.pixels = std::string(body);
    return finished<ImageDrawn, Answer>(f, std::move(a), wrong);
  }
  if (word == "fault") {
    Fault a;
    a.id = f.number("id");
    a.why = f.one_of<Outcome>("why", kOutcomes);
    if (a.why == Outcome::Ok) f.wrong(Broken::Word);
    return finished<Fault, Answer>(f, a, none(body));
  }
  return Unexpected{Broken::Word};
}

std::string bytes_of(const Question& question) {
  return std::visit(
      [](const auto& q) -> std::string {
        using Q = std::decay_t<decltype(q)>;
        if constexpr (std::is_same_v<Q, Open>) {
          return with_lengths({{"t", "open"}, {"v", kVersion}}, q.executable);
        } else if constexpr (std::is_same_v<Q, Check>) {
          return with_lengths({{"t", "check"}, {"id", q.id}}, {});
        } else if constexpr (std::is_same_v<Q, Maps>) {
          return with_lengths({{"t", "maps"}, {"id", q.id}}, {});
        } else if constexpr (std::is_same_v<Q, Tile>) {
          return with_lengths({{"t", "tile"}, {"id", q.id}, {"map", name_of(kMaps, q.map)}, {"level", q.level},
                               {"column", q.column}, {"row", q.row}}, {});
        } else if constexpr (std::is_same_v<Q, Tables>) {
          return with_lengths({{"t", "tables"}, {"id", q.id}, {"binder", name_of(kBinders, q.binder)}}, {});
        } else if constexpr (std::is_same_v<Q, Text>) {
          return with_lengths({{"t", "text"}, {"id", q.id}, {"binder", name_of(kBinders, q.binder)},
                               {"table", q.table}, {"number", q.number}}, {});
        } else if constexpr (std::is_same_v<Q, Packs>) {
          return with_lengths({{"t", "packs"}, {"id", q.id}, {"kind", name_of(kPictures, q.kind)}}, {});
        } else if constexpr (std::is_same_v<Q, Pack>) {
          return with_lengths({{"t", "pack"}, {"id", q.id}, {"kind", name_of(kPictures, q.kind)},
                               {"number", q.number}}, {});
        } else {
          static_assert(std::is_same_v<Q, Image>);
          return with_lengths({{"t", "image"}, {"id", q.id}, {"kind", name_of(kPictures, q.kind)},
                               {"number", q.number}, {"image", q.image}, {"level", q.level}, {"column", q.column},
                               {"row", q.row}}, {});
        }
      },
      question);
}

std::string bytes_of(const Answer& answer) {
  return std::visit(
      [](const auto& a) -> std::string {
        using A = std::decay_t<decltype(a)>;
        if constexpr (std::is_same_v<A, Ready>) {
          return with_lengths({{"t", "ready"}, {"v", kVersion}, {"label", a.label},
                               {"game", a.game ? list_of(*a.game) : json(nullptr)}, {"archives", a.archives},
                               {"usable", a.usable}, {"oodle", to_string(a.oodle)}, {"lowered", a.lowered}}, {});
        } else if constexpr (std::is_same_v<A, Checked>) {
          json parts = json::object();
          for (std::size_t i = 0; i < kParts; ++i) parts[std::string(kPartNames[i])] = to_string(a.parts[i]);
          return with_lengths({{"t", "check"}, {"id", a.id}, {"millis", a.millis}, {"parts", std::move(parts)}}, {});
        } else if constexpr (std::is_same_v<A, MapsFound>) {
          return with_lengths({{"t", "maps"}, {"id", a.id}, {"base", a.base}, {"under", a.under},
                               {"expansion", a.expansion}}, {});
        } else if constexpr (std::is_same_v<A, TileDrawn>) {
          return with_lengths({{"t", "tile"}, {"id", a.id}, {"seen", a.seen}}, a.pixels);
        } else if constexpr (std::is_same_v<A, TablesFound>) {
          json tables = json::array();
          for (const auto& t : a.tables) tables.push_back(json::array({t.table, t.numbers, t.texts}));
          return with_lengths({{"t", "tables"}, {"id", a.id}, {"refused", a.refused}, {"tables", std::move(tables)}},
                              {});
        } else if constexpr (std::is_same_v<A, TextFound>) {
          return with_lengths({{"t", "text"}, {"id", a.id}, {"has", name_of(kHas, a.has)},
                               {"before", or_null(a.before)}, {"after", or_null(a.after)}}, a.text);
        } else if constexpr (std::is_same_v<A, PacksFound>) {
          return with_lengths({{"t", "packs"}, {"id", a.id}, {"packs", a.packs}, {"first", or_null(a.first)}}, {});
        } else if constexpr (std::is_same_v<A, PackFound>) {
          json images = json::array();
          std::string names;
          for (const auto& i : a.images) {
            images.push_back(json::array({name_of(kFormats, i.format), i.width, i.height, i.levels, i.stored}));
            names += i.name, names += '\n';
          }
          return with_lengths({{"t", "pack"}, {"id", a.id},
                               {"quality", a.quality ? json(name_of(kQualities, *a.quality)) : json(nullptr)},
                               {"why", name_of(kOutcomes, a.why)}, {"before", or_null(a.before)},
                               {"after", or_null(a.after)}, {"images", std::move(images)}, {"more", a.more}}, names);
        } else if constexpr (std::is_same_v<A, ImageDrawn>) {
          return with_lengths({{"t", "image"}, {"id", a.id}, {"seen", a.seen}}, a.pixels);
        } else {
          static_assert(std::is_same_v<A, Fault>);
          return with_lengths({{"t", "fault"}, {"id", a.id}, {"why", to_string(a.why)}}, {});
        }
      },
      answer);
}

std::uint32_t id_of(const Question& question) noexcept {
  return std::visit([](const auto& q) -> std::uint32_t {
    if constexpr (requires { q.id; }) return q.id;
    else return 0;
  }, question);
}
std::uint32_t id_of(const Answer& answer) noexcept {
  return std::visit([](const auto& a) -> std::uint32_t {
    if constexpr (requires { a.id; }) return a.id;
    else return 0;
  }, answer);
}

}  // namespace en::dk::messages
