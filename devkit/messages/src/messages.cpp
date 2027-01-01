#include "en/dk/messages.hpp"

#include <algorithm>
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
constexpr std::array<std::string_view, 3> kKinds = {"part", "whole", "name"};  // of WordsFound::Place
constexpr std::array<std::string_view, 2> kWhere = {"own", "common"};           // of SilenceFound::Silent
constexpr std::array<std::string_view, 6> kFiles = {"other", "wav", "mp3", "xwm", "fuz", "ogg"};  // FileTaken::Kind
enum class ListKind : std::uint8_t { List, Box };
constexpr std::array<std::string_view, 2> kLists = {"list", "box"};  // ChoicesFound::List::box
constexpr std::array<std::string_view, 6> kLeads = {"unknown", "lines", "list", "leaves", "nothing", "calls"};
constexpr std::array<std::string_view, 3> kHas = {"no_number", "no_text", "text"};
constexpr std::array<std::string_view, kParts> kPartNames = {"masks", "tiles",     "tile", "items",
                                                             "menus", "placement", "model"};
constexpr std::array<std::string_view, 3> kOf = {"unknown", "silent", "talk"};
constexpr std::array<std::string_view, 11> kWhy = {"over",    "again", "round",    "waits",  "asks",     "flag",
                                                   "unclear", "odd",   "too_long", "choice", "elsewhere"};
constexpr std::array<std::string_view, 8> kHow = {"otherwise", "same",  "not",     "above",
                                                  "at_least",  "below", "at_most", "bare"};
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
  std::optional<std::int32_t> perhaps(const char* name) { return perhaps(next(name)); }
  std::optional<std::int32_t> perhaps(const json* v) {
    if (v != nullptr && v->is_null()) return std::nullopt;
    return either_sign(v);
  }
  std::optional<std::uint32_t> perhaps_number(const char* name) { return perhaps_number(next(name)); }
  std::optional<std::uint32_t> perhaps_number(const json* v) {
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
  // A list with at most so many entries; none where it is anything else.
  const json* up_to(const json* v, std::size_t most) {
    if (v == nullptr || !v->is_array()) return wrong(Broken::Fields), nullptr;
    if (v->size() > most) return wrong(Broken::Range), nullptr;
    return v;
  }
  std::vector<std::uint32_t> numbers(const json* v, std::size_t length, std::uint32_t most, bool rising,
                                     std::uint32_t least = 1) {
    std::vector<std::uint32_t> out;
    if (up_to(v, length) == nullptr) return out;
    for (const json& one : *v) {
      const std::uint32_t n = whole(&one, least, most);
      if (rising && !out.empty() && n <= out.back()) wrong(Broken::Range);
      out.push_back(n);
    }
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

  std::int32_t either_sign(const json* v) {
    if (v == nullptr || !v->is_number_integer()) return wrong(Broken::Fields), 0;
    constexpr auto kMost = std::numeric_limits<std::int32_t>::max();
    if (v->is_number_unsigned() && v->get<std::uint64_t>() > std::uint64_t{kMost}) return wrong(Broken::Range), 0;
    const auto n = v->get<std::int64_t>();
    if (n < std::numeric_limits<std::int32_t>::min()) return wrong(Broken::Range), 0;
    return static_cast<std::int32_t>(n);
  }

 private:
  std::string_view word(const json* v) {
    if (v == nullptr || !v->is_string()) return wrong(Broken::Fields), std::string_view();
    return v->get_ref<const std::string&>();
  }

  const json* object_;
  std::size_t asked_ = 0;
  std::optional<Broken> broken_;
};

std::uint32_t word_at(std::string_view bytes, std::size_t at) noexcept {
  std::uint32_t out = 0;
  for (std::size_t i = 0; i < 4; ++i) out |= std::uint32_t{static_cast<unsigned char>(bytes[at + i])} << (8 * i);
  return out;
}

proto::Expected<Lengths, Broken> lengths(const std::array<char, kLengthsBytes>& bytes, std::size_t most) noexcept {
  const std::string_view both(bytes.data(), bytes.size());
  const Lengths out{word_at(both, 0), word_at(both, 4)};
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

ModelFound model_of(Fields& f) {
  ModelFound out;
  out.id = f.number("id", 1);
  out.has = f.flag("has");
  out.why = f.one_of<Outcome>("why", kOutcomes);
  out.before = f.perhaps_number("before");
  out.after = f.perhaps_number("after");
  const auto size = f.list(f.next("size"), out.size.size(), kMostLength);
  std::copy(size.begin(), size.end(), out.size.begin());
  out.triangles = f.number("triangles");
  out.more = f.number("more");
  if (const json* const pieces = f.up_to(f.next("pieces"), kMostPieces)) {
    for (const json& v : *pieces) {
      if (!v.is_array() || v.size() != 4) {
        f.wrong(Broken::Fields);
        break;
      }
      ModelFound::Piece piece;
      piece.why = f.one_of<Outcome>(&v[0], kOutcomes);
      piece.corners = f.whole(&v[1], 0, kMost32), piece.triangles = f.whole(&v[2], 0, kMost32);
      if (v[3].is_boolean()) piece.coloured = v[3].get<bool>();
      else f.wrong(Broken::Fields);
      if (piece.why != Outcome::Ok && (piece.corners != 0 || piece.triangles != 0 || piece.coloured)) f.wrong(Broken::Range);
      out.pieces.push_back(piece);
    }
  }
  if (!out.has && out.why != Outcome::Ok) f.wrong(Broken::Range);
  const bool nothing = out.size == decltype(out.size){} && out.triangles == 0 && out.pieces.empty() && out.more == 0;
  if ((!out.has || out.why != Outcome::Ok) && !nothing) f.wrong(Broken::Range);
  return out;
}

// A tile of a picture that may have none.
template <class Drawn>
proto::Expected<Answer, Broken> drawn_of(Fields& f, std::string_view body) {
  Drawn a;
  a.id = f.number("id", 1);
  a.seen = f.number("seen", 0, kMostTile);
  std::optional<Broken> wrong;
  if (body.size() != (a.seen == 0 ? 0 : kTileBytes)) wrong = Broken::BodyLength;
  a.pixels = std::string(body);
  return finished<Drawn, Answer>(f, std::move(a), wrong);
}

proto::Expected<Answer, Broken> small_of(Fields& f, std::string_view body) {
  SmallDrawn a;
  a.id = f.number("id", 1);
  a.width = f.number("width", 1, kSmallSides.back());
  a.height = f.number("height", 1, kSmallSides.back());
  const std::uint32_t pixels = a.width * a.height;
  a.seen = f.number("seen", 0, pixels);
  std::optional<Broken> wrong;
  if (body.size() != (a.seen == 0 ? 0 : std::size_t{pixels} * 4)) wrong = Broken::BodyLength;
  a.pixels = std::string(body);
  return finished<SmallDrawn, Answer>(f, std::move(a), wrong);
}

constexpr std::uint32_t kMostRow = std::numeric_limits<std::int32_t>::max();

using Why = LinesFound::Why;
// What the run stopped at, told with a question and a flag alone.
void check_asks(Fields& f, Why why, const std::optional<std::uint32_t>& asks) {
  if (asks.has_value() != (why == Why::Asks || why == Why::Flag)) f.wrong(Broken::Range);
}

// Whose talk is asked for, and what is known.
template <class Asked>
Asked talk_asked(Fields& f) {
  Asked q;
  q.id = f.number("id", 1);
  q.talk = f.number("talk", 0, kMostRow);
  q.map = f.number("map");
  q.entity = f.number("entity");
  q.row = f.number("row", 0, kMostRow);
  // One of the two ways, and a body has its map.
  const bool body = q.map != 0 && (q.entity != 0 || q.row != 0);
  if (q.talk != 0 ? (q.map != 0 || q.entity != 0 || q.row != 0) : !body) f.wrong(Broken::Range);
  q.on = f.numbers(f.next("on"), kMostFlags, kMost32, true);
  q.off = f.numbers(f.next("off"), kMostFlags, kMost32, true);
  if (q.on.size() + q.off.size() > kMostFlags) f.wrong(Broken::Range);
  for (const std::uint32_t flag : q.off) {
    if (std::binary_search(q.on.begin(), q.on.end(), flag)) f.wrong(Broken::Range);
  }
  if (const json* const known = f.up_to(f.next("known"), kMostKnown); known != nullptr) {
    for (const json& one : *known) {
      if (!one.is_array() || one.size() != 2) {
        f.wrong(Broken::Fields);
        break;
      }
      const Lines::Known k{f.whole(&one[0], 0, kMost32), f.either_sign(&one[1])};
      if (!q.known.empty() && k.question <= q.known.back().question) f.wrong(Broken::Range);
      q.known.push_back(k);
    }
  }
  return q;
}
template <class Asked>
json talk_fields(const Asked& q, const char* word) {
  json known = json::array();
  for (const auto& k : q.known) known.push_back(json::array({k.question, k.with}));
  return {{"t", word}, {"id", q.id}, {"talk", q.talk}, {"map", q.map}, {"entity", q.entity}, {"row", q.row},
          {"on", q.on}, {"off", q.off}, {"known", std::move(known)}};
}

Lines lines_of(Fields& f) {
  Lines q = talk_asked<Lines>(f);
  if (const json* const chosen = f.up_to(f.next("chosen"), kMostChosen); chosen != nullptr) {
    for (const json& one : *chosen) q.chosen.push_back(f.either_sign(&one));
  }
  return q;
}

// The head is flat, since what is read there may not lie deep: the lists, then the ways between them, the rows and what
// belongs to a row, each entry with the place of its list or its row in front. The body has the words of the boxes, and
// then those of the rows.
ChoicesFound choices_of(Fields& f, std::string_view body, std::optional<Broken>& wrong) {
  ChoicesFound a;
  a.id = f.number("id", 1);
  a.of = f.one_of<LinesFound::Of>("of", kOf);
  a.talk = f.number("talk", 0, kMostRow);
  // Each entry of a list whose first number is a place, below `places`: entry(it, the place).
  const auto each = [&f](const char* name, std::size_t most, std::size_t length, std::size_t places, auto&& entry) {
    const json* const all = f.up_to(f.next(name), most);
    if (all == nullptr) return;
    std::uint32_t last = 0;
    for (const json& one : *all) {
      if (!one.is_array() || one.size() != length) return f.wrong(Broken::Fields);
      if (places == 0) return f.wrong(Broken::Range);
      const std::uint32_t at = f.whole(&one[0], 0, static_cast<std::uint32_t>(places) - 1);
      if (at < last) f.wrong(Broken::Range);
      last = at;
      entry(one, at);
    }
  };
  std::size_t at = 0;
  const auto words = [&](const json& bytes, bool may) {
    const std::size_t length = f.whole(&bytes, 0, may ? static_cast<std::uint32_t>(kMostRowWords) : 0);
    if (length > body.size() - at) return wrong = Broken::BodyLength, std::string();
    std::string out(body.substr(at, length));
    at += length;
    if (!proto::valid_utf8(out)) wrong = Broken::Body;
    return out;
  };
  if (const json* const lists = f.up_to(f.next("lists"), kMostLists); lists != nullptr) {
    for (const json& one : *lists) {
      if (!one.is_array() || one.size() != 5 || !one[1].is_boolean()) {
        f.wrong(Broken::Fields);
        break;
      }
      ChoicesFound::List l;
      l.box = f.one_of<ListKind>(&one[0], kLists) == ListKind::Box;
      l.first = one[1].get<bool>();
      l.says = f.perhaps(&one[2]);
      if (l.says && !l.box) f.wrong(Broken::Range);
      l.words = words(one[3], l.says.has_value());
      l.mark = f.whole(&one[4], 0, kMost32);
      a.lists.push_back(std::move(l));
    }
  }
  each("under", kMostUnder, 3, a.lists.size(), [&](const json& one, std::uint32_t list) {
    const ChoicesFound::Under u{f.whole(&one[1], 0, static_cast<std::uint32_t>(a.lists.size()) - 1), f.either_sign(&one[2])};
    auto& all = a.lists[list].under;
    if (u.list == list) f.wrong(Broken::Range);
    if (!all.empty() && std::pair(u.list, u.answer) <= std::pair(all.back().list, all.back().answer)) f.wrong(Broken::Range);
    all.push_back(u);
  });
  std::vector<std::pair<std::uint32_t, std::size_t>> rows;  // the list of each, and its place there
  each("rows", kMostRows, 6, a.lists.size(), [&](const json& one, std::uint32_t list) {
    ChoicesFound::Row r;
    r.answer = f.either_sign(&one[1]);
    r.text = f.perhaps(&one[2]);
    if (!one[3].is_boolean()) return f.wrong(Broken::Fields);
    r.sure = one[3].get<bool>();
    r.words = words(one[4], r.sure && r.text);
    r.leads = f.one_of<ChoicesFound::Leads>(&one[5], kLeads);
    rows.emplace_back(list, a.lists[list].rows.size());
    a.lists[list].rows.push_back(std::move(r));
  });
  const auto row = [&](std::uint32_t n) -> ChoicesFound::Row& { return a.lists[rows[n].first].rows[rows[n].second]; };
  each("asks", kMostRowsAsk, 2, rows.size(), [&](const json& one, std::uint32_t n) {
    ChoicesFound::Row& r = row(n);
    const std::uint32_t question = f.whole(&one[1], 0, kMost32);
    if (r.sure || r.asks.size() == kMostRowAsks || (!r.asks.empty() && question <= r.asks.back())) f.wrong(Broken::Range);
    r.asks.push_back(question);
  });
  each("opens", kMostOpens, 5, rows.size(), [&](const json& one, std::uint32_t n) {
    if (!one[4].is_boolean()) return f.wrong(Broken::Fields);
    row(n).opens.push_back({f.whole(&one[1], 0, kMost32), f.either_sign(&one[2]), f.either_sign(&one[3]), one[4].get<bool>()});
  });
  a.needs = f.numbers(f.next("needs"), kMostFlags, kMost32, true);
  a.more = f.flag("more");
  for (const auto& l : a.lists) {
    if (l.rows.empty() || (!l.first && l.under.empty())) f.wrong(Broken::Range);
    if (!l.words.empty() && std::none_of(l.rows.begin(), l.rows.end(), [](const auto& r) { return r.sure; })) f.wrong(Broken::Range);
  }
  if ((a.talk != 0) != (a.of == LinesFound::Of::Talk)) f.wrong(Broken::Range);
  if (a.talk == 0 && (!a.lists.empty() || !a.needs.empty() || a.more)) f.wrong(Broken::Range);
  if (!wrong && at != body.size()) wrong = Broken::BodyLength;
  return a;
}

LinesFound found_of(Fields& f) {
  LinesFound a;
  a.id = f.number("id", 1);
  a.of = f.one_of<LinesFound::Of>("of", kOf);
  a.talk = f.number("talk", 0, kMostRow);
  a.lines = f.numbers(f.next("lines"), kMostLines, kMostRow, false);
  a.why = f.one_of<Why>("why", kWhy);
  a.asks = f.perhaps_number("asks");
  check_asks(f, a.why, a.asks);
  if (const json* const behind = f.up_to(f.next("behind"), kMostOffers); behind != nullptr) {
    for (const json& one : *behind) {
      if (!one.is_array() || one.size() != 5) {
        f.wrong(Broken::Fields);
        break;
      }
      LinesFound::Offer o;
      o.answer = f.either_sign(&one[0]);
      o.text = f.perhaps(&one[1]);
      o.why = f.one_of<Why>(&one[2], kWhy);
      o.asks = f.perhaps_number(&one[3]);
      check_asks(f, o.why, o.asks);
      o.lines = f.numbers(&one[4], kMostLines, kMostRow, false);
      a.behind.push_back(std::move(o));
    }
  }
  if (const json* const stays = f.up_to(f.next("stays"), kMostStays); stays != nullptr) {
    for (const json& one : *stays) {
      if (!one.is_array() || one.size() != 5 || !one[0].is_boolean()) {
        f.wrong(Broken::Fields);
        break;
      }
      LinesFound::Stay s;
      s.calling = one[0].get<bool>();
      s.question = f.whole(&one[1], 0, kMost32);
      s.how = f.one_of<LinesFound::Stay::How>(&one[2], kHow);
      if (!one[3].is_null()) s.with = f.whole(&one[3], 0, kMostWith);
      s.times = f.whole(&one[4], 1, kMost32);
      a.stays.push_back(s);
    }
  }
  a.needs = f.numbers(f.next("needs"), kMostFlags, kMost32, true);
  a.more = f.flag("more");
  if (!a.behind.empty() && a.why != Why::Choice) f.wrong(Broken::Range);
  if (!a.stays.empty() && a.why != Why::Waits && a.why != Why::Round) f.wrong(Broken::Range);
  if ((a.talk != 0) != (a.of == LinesFound::Of::Talk)) f.wrong(Broken::Range);
  // Without a talk there is nothing to tell.
  if (a.of != LinesFound::Of::Talk && (!a.lines.empty() || a.why != Why::Over || !a.needs.empty() || a.more)) f.wrong(Broken::Range);
  return a;
}

std::int32_t number_at(std::string_view bytes, std::size_t at) noexcept {
  return static_cast<std::int32_t>(word_at(bytes, at));
}
void add_number(std::string& bytes, std::int32_t n) {
  for (unsigned i = 0; i < 4; ++i) bytes += static_cast<char>(static_cast<std::uint32_t>(n) >> (8 * i) & 0xff);
}

// The images' names, a line each: none has a control character of its own.
// A list of numbers above 0, each more than the one before, from `at` on, which moves past it.
template <class T>
bool read_rising(std::string_view body, std::size_t& at, std::uint32_t length, std::vector<T>& out) {
  if (length > kMostBodies || body.size() - at < std::size_t{length} * 4) return false;
  out.reserve(length);
  for (std::uint32_t i = 0; i < length; ++i, at += 4) {
    const std::int32_t n = number_at(body, at);
    if (n <= (out.empty() ? 0 : static_cast<std::int32_t>(out.back()))) return false;
    out.push_back(static_cast<T>(n));
  }
  return true;
}
// Each speaker: the key, the two counts, how many rows and, in the upper half of the same number, how many talks; then these.
constexpr std::size_t kSpeakerBytes = 16;
std::optional<Broken> read_speakers(std::string_view body, std::vector<SpeakersFound::Speaker>& speakers) {
  for (std::size_t at = 0; at < body.size();) {
    if (body.size() - at < kSpeakerBytes || speakers.size() == kMostSpeakers) return Broken::BodyLength;
    SpeakersFound::Speaker s{word_at(body, at), word_at(body, at + 4), word_at(body, at + 8), {}, {}};
    const std::uint32_t lengths = word_at(body, at + 12);
    at += kSpeakerBytes;
    if (!speakers.empty() && s.key <= speakers.back().key) return Broken::Body;
    if (s.recordings == 0 || s.recordings > kMostSayingsOfOne || s.fitting > s.recordings) return Broken::Body;
    if (!read_rising(body, at, lengths & 0xffff, s.rows) || !read_rising(body, at, lengths >> 16, s.talks)) return Broken::Body;
    speakers.push_back(std::move(s));
  }
  return std::nullopt;
}
std::string speakers_of(const std::vector<SpeakersFound::Speaker>& speakers) {
  std::string out;
  const auto add = [&out](std::uint32_t n) { add_number(out, static_cast<std::int32_t>(n)); };
  for (const auto& s : speakers) {
    add(s.key), add(s.recordings), add(s.fitting);
    add(static_cast<std::uint32_t>(s.rows.size() | s.talks.size() << 16));
    for (const std::int32_t row : s.rows) add_number(out, row);
    for (const std::uint32_t talk : s.talks) add(talk);
  }
  return out;
}

bool is_language(std::string_view word) noexcept {
  return word.size() == 5 && std::all_of(word.begin(), word.end(), [](char c) { return c >= 'a' && c <= 'z'; });
}

// Each saying in the head, with how many bytes of the body are its words and how many rows it has: of each saying the rows
// stand in the body first, and then the words.
SaysFound says_of(Fields& f, std::string_view body, std::optional<Broken>& wrong) {
  SaysFound a;
  a.id = f.number("id", 1);
  a.total = f.number("total", 0, kMostSayingsOfOne);
  a.language = std::string(f.word("language"));
  if (!is_language(a.language)) f.wrong(Broken::Word);
  std::size_t at = 0;
  if (const json* const sayings = f.up_to(f.next("sayings"), kMostSayings); sayings != nullptr) {
    for (const json& one : *sayings) {
      if (!one.is_array() || one.size() != 6 || !one[3].is_boolean()) {
        f.wrong(Broken::Fields);
        break;
      }
      SaysFound::Saying s;
      s.voice = static_cast<std::int32_t>(f.whole(&one[0], 1, kMostRow));
      s.which = f.whole(&one[1], 0, kMostWhich - 1);
      s.millis = f.whole(&one[2], 1, kMostMillis);
      s.sure = one[3].get<bool>();
      const std::size_t bytes = f.whole(&one[4], 0, static_cast<std::uint32_t>(kMostAnswered));
      if (!a.sayings.empty()) {
        const SaysFound::Saying& last = a.sayings.back();
        if (std::pair(s.voice, s.which) <= std::pair(last.voice, last.which)) f.wrong(Broken::Range);
      }
      if (!read_rising(body, at, f.whole(&one[5], 0, static_cast<std::uint32_t>(kMostBodies)), s.rows)) {
        wrong = Broken::Body;
        break;
      }
      if (bytes > body.size() - at) {
        wrong = Broken::BodyLength;
        break;
      }
      s.words = std::string(body.substr(at, bytes)), at += bytes;
      if (!proto::valid_utf8(s.words)) wrong = Broken::Body;
      a.sayings.push_back(std::move(s));
    }
  }
  if (a.sayings.size() > a.total) f.wrong(Broken::Range);
  if (!wrong && at != body.size()) wrong = Broken::BodyLength;
  return a;
}

SilenceFound silence_of(Fields& f) {
  SilenceFound a;
  a.id = f.number("id", 1);
  if (const json* const voices = f.up_to(f.next("voices"), kMostSilent); voices != nullptr) {
    for (const json& one : *voices) {
      if (!one.is_array() || one.size() != 3) {
        f.wrong(Broken::Fields);
        break;
      }
      const SilenceFound::Silent v{static_cast<std::int32_t>(f.whole(&one[0], 1, kMostRow)), f.whole(&one[1], 1, kMostMillis),
                                   f.one_of<SilenceFound::Where>(&one[2], kWhere)};
      if (!a.voices.empty()) {
        const SilenceFound::Silent& last = a.voices.back();
        if (v.millis > last.millis || (v.millis == last.millis && v.where <= last.where)) f.wrong(Broken::Range);
      }
      a.voices.push_back(v);
    }
  }
  return a;
}

bool is_own_name(std::string_view name) noexcept {
  return !name.empty() && name.size() <= kMostOwnName && std::all_of(name.begin(), name.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' ||
           c == '-' || c == '/';
  });
}

WordsFound words_of(Fields& f) {
  WordsFound a;
  a.id = f.number("id", 1);
  a.files = f.number("files");
  a.words = f.number("words");
  a.texts = f.number("texts");
  a.lines = f.number("lines");
  a.names = f.number("names");
  a.millis = f.number("millis");
  if (const json* const places = f.up_to(f.next("places"), kMostAlike)) {
    for (const json& one : *places) {
      if (!one.is_array() || one.size() != 6 || !one[0].is_string() ) {
        f.wrong(Broken::Fields);
        break;
      }
      WordsFound::Place p;
      p.file = one[0].get<std::string>();
      if (!is_own_name(p.file)) f.wrong(Broken::Word);
      p.line = f.whole(&one[1], 1, kMost32), p.word = f.whole(&one[2], 1, kMost32);
      p.words = f.whole(&one[3], kLeastAlike, kMost32);
      p.texts = f.whole(&one[4], 1, kMost32);
      p.kind = f.one_of<WordsFound::Kind>(&one[5], kKinds);
      if (!a.places.empty() && a.places.back().kind == WordsFound::Kind::Name && p.kind != WordsFound::Kind::Name) {
        f.wrong(Broken::Range);
      }
      a.places.push_back(std::move(p));
    }
  }
  const auto lines = static_cast<std::size_t>(std::count_if(
      a.places.begin(), a.places.end(), [](const auto& p) { return p.kind != WordsFound::Kind::Name; }));
  if (lines != std::min<std::size_t>(a.lines, kMostAlike) ||
      a.places.size() - lines != std::min<std::size_t>(a.names, kMostAlike - lines)) {
    f.wrong(Broken::Range);
  }
  return a;
}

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
  if (word == "no_game") {
    f.number("v", kVersion, kVersion);
    return finished<NoGame, Question>(f, NoGame{}, none(body));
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
  if (word == "small") {
    Small q;
    q.id = f.number("id", 1);
    q.kind = f.one_of<Pictures>("kind", kPictures);
    q.number = f.number("number");
    q.side = f.number("side", kSmallSides.front(), kSmallSides.back());
    if (std::find(kSmallSides.begin(), kSmallSides.end(), q.side) == kSmallSides.end()) f.wrong(Broken::Range);
    return finished<Small, Question>(f, q, none(body));
  }
  if (word == "pictured") {
    Pictured q;
    q.id = f.number("id", 1);
    q.kind = f.one_of<Pictures>("kind", kPictures);
    q.numbers = f.numbers(f.next("numbers"), kMostPictured, kMost32, true, 0);
    return finished<Pictured, Question>(f, std::move(q), none(body));
  }
  if (word == "models") {
    Models q;
    q.id = f.number("id", 1);
    return finished<Models, Question>(f, q, none(body));
  }
  if (word == "model") {
    Model q;
    q.id = f.number("id", 1);
    q.number = f.number("number");
    return finished<Model, Question>(f, q, none(body));
  }
  if (word == "view") {
    View q;
    q.id = f.number("id", 1);
    q.number = f.number("number");
    q.piece = f.perhaps_number("piece");
    q.turn = f.number("turn", 0, kViewTurns - 1);
    q.tilt = f.below_zero_too("tilt");
    q.level = f.number("level", 0, kViewLevels - 1);
    q.column = f.number("column", 0, view_tiles(q.level) - 1);
    q.row = f.number("row", 0, view_tiles(q.level) - 1);
    if (q.piece.value_or(0) >= kMostPieces || q.tilt < -kViewTilts || q.tilt > kViewTilts) f.wrong(Broken::Range);
    return finished<View, Question>(f, q, none(body));
  }
  if (word == "lines") {
    Lines q = lines_of(f);
    return finished<Lines, Question>(f, std::move(q), none(body));
  }
  if (word == "choices") {
    Choices q = talk_asked<Choices>(f);
    return finished<Choices, Question>(f, std::move(q), none(body));
  }
  if (word == "speakers") return finished<Speakers, Question>(f, Speakers{f.number("id", 1)}, none(body));
  if (word == "says") {
    Says q;
    q.id = f.number("id", 1);
    q.key = f.number("key");
    q.from = f.number("from", 0, kMostSayingsOfOne - 1);
    q.count = f.number("count", 1, kMostSayings);
    return finished<Says, Question>(f, q, none(body));
  }
  if (word == "sound") {
    Sound q;
    q.id = f.number("id", 1);
    q.voice = static_cast<std::int32_t>(f.number("voice", 1, kMostRow));
    q.which = f.number("which", 0, kMostWhich - 1);
    q.from = f.number("from", 0, kMostSamples - 1);
    return finished<Sound, Question>(f, q, none(body));
  }
  if (word == "silence") {
    Silence q;
    q.id = f.number("id", 1);
    q.voice = static_cast<std::int32_t>(f.number("voice", 1, kMostRow));
    return finished<Silence, Question>(f, q, none(body));
  }
  if (word == "words") return finished<Words, Question>(f, Words{f.number("id", 1)}, none(body));
  if (word == "file") {
    File q;
    q.id = f.number("id", 1);
    q.total = f.number("total", 1, kMostFile);
    q.from = f.number("from", 0, kMostFile - 1);
    std::optional<Broken> wrong;
    if (body.empty() || q.from >= q.total || body.size() > q.total - q.from) wrong = Broken::BodyLength;
    q.bytes = std::string(body);
    return finished<File, Question>(f, std::move(q), wrong);
  }
  if (word == "file_sound") {
    FileSound q;
    q.id = f.number("id", 1);
    q.from = f.number("from", 0, kMostFileSamples - 1);
    return finished<FileSound, Question>(f, q, none(body));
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
  if (word == "tile") return drawn_of<TileDrawn>(f, body);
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
  if (word == "image") return drawn_of<ImageDrawn>(f, body);
  if (word == "view") return drawn_of<ViewDrawn>(f, body);
  if (word == "small") return small_of(f, body);
  if (word == "pictured") {
    PicturedFound a;
    a.id = f.number("id", 1);
    a.numbers = f.numbers(f.next("numbers"), kMostPictured, kMost32, true, 0);
    return finished<PicturedFound, Answer>(f, std::move(a), none(body));
  }
  if (word == "models") {
    ModelsFound a;
    a.id = f.number("id", 1);
    a.models = f.number("models");
    a.first = f.perhaps_number("first");
    if (a.first.has_value() != (a.models != 0)) f.wrong(Broken::Range);
    return finished<ModelsFound, Answer>(f, a, none(body));
  }
  if (word == "model") {
    ModelFound a = model_of(f);
    return finished<ModelFound, Answer>(f, std::move(a), none(body));
  }
  if (word == "words") {
    WordsFound a = words_of(f);
    return finished<WordsFound, Answer>(f, std::move(a), none(body));
  }
  if (word == "lines") {
    LinesFound a = found_of(f);
    return finished<LinesFound, Answer>(f, std::move(a), none(body));
  }
  if (word == "choices") {
    std::optional<Broken> wrong;
    ChoicesFound a = choices_of(f, body, wrong);
    return finished<ChoicesFound, Answer>(f, std::move(a), wrong);
  }
  if (word == "speakers") {
    SpeakersFound a;
    a.id = f.number("id", 1);
    a.unread = f.number("unread");
    a.more = f.flag("more");
    const auto wrong = read_speakers(body, a.speakers);
    return finished<SpeakersFound, Answer>(f, std::move(a), wrong);
  }
  if (word == "says") {
    std::optional<Broken> wrong;
    SaysFound a = says_of(f, body, wrong);
    return finished<SaysFound, Answer>(f, std::move(a), wrong);
  }
  if (word == "sound") {
    SoundFound a;
    a.id = f.number("id", 1);
    a.rate = f.number("rate", 0, kMostRate);
    a.total = f.number("total", 0, std::max(kMostSamples, kMostFileSamples));
    if ((a.rate == 0) != (a.total == 0)) f.wrong(Broken::Range);
    std::optional<Broken> wrong;
    const std::size_t samples = body.size() / 2;
    if (body.size() % 2 != 0 || samples > kMostSamplesAtOnce || samples > a.total) wrong = Broken::BodyLength;
    a.sound = std::string(body);
    return finished<SoundFound, Answer>(f, std::move(a), wrong);
  }
  if (word == "silence") {
    SilenceFound a = silence_of(f);
    return finished<SilenceFound, Answer>(f, std::move(a), none(body));
  }
  if (word == "file") {
    FileTaken a;
    a.id = f.number("id", 1);
    a.whole = f.flag("whole");
    a.kind = f.one_of<FileTaken::Kind>("kind", kFiles);
    a.why = f.one_of<Outcome>("why", kOutcomes);
    a.rate = f.number("rate", 0, kMostRate);
    a.channels = f.number("channels", 0, 255);
    a.total = f.number("total", 0, kMostFileSamples);
    a.longer = f.flag("longer");
    const bool sound = a.whole && a.why == Outcome::Ok;
    if (sound != (a.total != 0) || (a.longer && a.total != kMostFileSamples)) f.wrong(Broken::Range);
    if (sound && (a.rate < kLeastFileRate || a.channels == 0 || a.channels > kMostFileChannels)) f.wrong(Broken::Range);
    if (!a.whole && a != FileTaken{.id = a.id}) f.wrong(Broken::Range);
    return finished<FileTaken, Answer>(f, a, none(body));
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
        } else if constexpr (std::is_same_v<Q, NoGame>) {
          return with_lengths({{"t", "no_game"}, {"v", kVersion}}, {});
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
        } else if constexpr (std::is_same_v<Q, Small>) {
          return with_lengths({{"t", "small"}, {"id", q.id}, {"kind", name_of(kPictures, q.kind)},
                               {"number", q.number}, {"side", q.side}}, {});
        } else if constexpr (std::is_same_v<Q, Pictured>) {
          return with_lengths({{"t", "pictured"}, {"id", q.id}, {"kind", name_of(kPictures, q.kind)},
                               {"numbers", q.numbers}}, {});
        } else if constexpr (std::is_same_v<Q, Models>) {
          return with_lengths({{"t", "models"}, {"id", q.id}}, {});
        } else if constexpr (std::is_same_v<Q, Model>) {
          return with_lengths({{"t", "model"}, {"id", q.id}, {"number", q.number}}, {});
        } else if constexpr (std::is_same_v<Q, View>) {
          return with_lengths({{"t", "view"}, {"id", q.id}, {"number", q.number}, {"piece", or_null(q.piece)},
                               {"turn", q.turn}, {"tilt", q.tilt}, {"level", q.level}, {"column", q.column},
                               {"row", q.row}}, {});
        } else if constexpr (std::is_same_v<Q, Lines>) {
          json fields = talk_fields(q, "lines");
          fields["chosen"] = q.chosen;
          return with_lengths(fields, {});
        } else if constexpr (std::is_same_v<Q, Choices>) {
          return with_lengths(talk_fields(q, "choices"), {});
        } else if constexpr (std::is_same_v<Q, Speakers>) {
          return with_lengths({{"t", "speakers"}, {"id", q.id}}, {});
        } else if constexpr (std::is_same_v<Q, Says>) {
          return with_lengths({{"t", "says"}, {"id", q.id}, {"key", q.key}, {"from", q.from}, {"count", q.count}}, {});
        } else if constexpr (std::is_same_v<Q, Sound>) {
          return with_lengths({{"t", "sound"}, {"id", q.id}, {"voice", q.voice}, {"which", q.which}, {"from", q.from}}, {});
        } else if constexpr (std::is_same_v<Q, Silence>) {
          return with_lengths({{"t", "silence"}, {"id", q.id}, {"voice", q.voice}}, {});
        } else if constexpr (std::is_same_v<Q, Words>) {
          return with_lengths({{"t", "words"}, {"id", q.id}}, {});
        } else if constexpr (std::is_same_v<Q, File>) {
          return with_lengths({{"t", "file"}, {"id", q.id}, {"total", q.total}, {"from", q.from}}, q.bytes);
        } else if constexpr (std::is_same_v<Q, FileSound>) {
          return with_lengths({{"t", "file_sound"}, {"id", q.id}, {"from", q.from}}, {});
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
        } else if constexpr (std::is_same_v<A, SmallDrawn>) {
          return with_lengths({{"t", "small"}, {"id", a.id}, {"width", a.width}, {"height", a.height},
                               {"seen", a.seen}}, a.pixels);
        } else if constexpr (std::is_same_v<A, PicturedFound>) {
          return with_lengths({{"t", "pictured"}, {"id", a.id}, {"numbers", a.numbers}}, {});
        } else if constexpr (std::is_same_v<A, ModelsFound>) {
          return with_lengths({{"t", "models"}, {"id", a.id}, {"models", a.models}, {"first", or_null(a.first)}}, {});
        } else if constexpr (std::is_same_v<A, ModelFound>) {
          json pieces = json::array();
          for (const auto& p : a.pieces) {
            pieces.push_back(json::array({name_of(kOutcomes, p.why), p.corners, p.triangles, p.coloured}));
          }
          return with_lengths({{"t", "model"}, {"id", a.id}, {"has", a.has}, {"why", name_of(kOutcomes, a.why)},
                               {"before", or_null(a.before)}, {"after", or_null(a.after)}, {"size", a.size},
                               {"triangles", a.triangles}, {"pieces", std::move(pieces)}, {"more", a.more}}, {});
        } else if constexpr (std::is_same_v<A, ViewDrawn>) {
          return with_lengths({{"t", "view"}, {"id", a.id}, {"seen", a.seen}}, a.pixels);
        } else if constexpr (std::is_same_v<A, LinesFound>) {
          json behind = json::array();
          for (const auto& o : a.behind) {
            behind.push_back(json::array({o.answer, or_null(o.text), name_of(kWhy, o.why), or_null(o.asks), o.lines}));
          }
          json stays = json::array();
          for (const auto& s : a.stays) {
            stays.push_back(json::array({s.calling, s.question, name_of(kHow, s.how), or_null(s.with), s.times}));
          }
          return with_lengths({{"t", "lines"}, {"id", a.id}, {"of", name_of(kOf, a.of)}, {"talk", a.talk},
                               {"lines", a.lines}, {"why", name_of(kWhy, a.why)}, {"asks", or_null(a.asks)},
                               {"behind", std::move(behind)}, {"stays", std::move(stays)}, {"needs", a.needs},
                               {"more", a.more}}, {});
        } else if constexpr (std::is_same_v<A, ChoicesFound>) {
          json lists = json::array(), under = json::array(), rows = json::array(), asks = json::array(), opens = json::array();
          std::string words;
          for (const auto& l : a.lists) {
            lists.push_back(json::array({name_of(kLists, l.box ? ListKind::Box : ListKind::List), l.first, or_null(l.says),
                                         l.words.size(), l.mark}));
            words += l.words;
          }
          for (std::size_t l = 0; l < a.lists.size(); ++l) {
            for (const auto& u : a.lists[l].under) under.push_back(json::array({l, u.list, u.answer}));
            for (const auto& r : a.lists[l].rows) {
              for (const std::uint32_t question : r.asks) asks.push_back(json::array({rows.size(), question}));
              for (const auto& o : r.opens) opens.push_back(json::array({rows.size(), o.kind, o.first, o.last, o.sure}));
              rows.push_back(json::array({l, r.answer, or_null(r.text), r.sure, r.words.size(), name_of(kLeads, r.leads)}));
              words += r.words;
            }
          }
          return with_lengths({{"t", "choices"}, {"id", a.id}, {"of", name_of(kOf, a.of)}, {"talk", a.talk},
                               {"lists", std::move(lists)}, {"under", std::move(under)}, {"rows", std::move(rows)},
                               {"asks", std::move(asks)}, {"opens", std::move(opens)}, {"needs", a.needs},
                               {"more", a.more}}, words);
        } else if constexpr (std::is_same_v<A, SpeakersFound>) {
          return with_lengths({{"t", "speakers"}, {"id", a.id}, {"unread", a.unread}, {"more", a.more}},
                              speakers_of(a.speakers));
        } else if constexpr (std::is_same_v<A, SaysFound>) {
          json sayings = json::array();
          std::string words;
          for (const auto& s : a.sayings) {
            sayings.push_back(json::array({s.voice, s.which, s.millis, s.sure, s.words.size(), s.rows.size()}));
            for (const std::int32_t row : s.rows) add_number(words, row);
            words += s.words;
          }
          return with_lengths({{"t", "says"}, {"id", a.id}, {"total", a.total}, {"language", a.language},
                               {"sayings", std::move(sayings)}}, words);
        } else if constexpr (std::is_same_v<A, SoundFound>) {
          return with_lengths({{"t", "sound"}, {"id", a.id}, {"rate", a.rate}, {"total", a.total}}, a.sound);
        } else if constexpr (std::is_same_v<A, SilenceFound>) {
          json voices = json::array();
          for (const auto& v : a.voices) voices.push_back(json::array({v.voice, v.millis, name_of(kWhere, v.where)}));
          return with_lengths({{"t", "silence"}, {"id", a.id}, {"voices", std::move(voices)}}, {});
        } else if constexpr (std::is_same_v<A, WordsFound>) {
          json places = json::array();
          for (const auto& p : a.places) {
            places.push_back(json::array({p.file, p.line, p.word, p.words, p.texts, name_of(kKinds, p.kind)}));
          }
          return with_lengths({{"t", "words"}, {"id", a.id}, {"files", a.files}, {"words", a.words},
                               {"texts", a.texts}, {"lines", a.lines}, {"names", a.names},
                               {"places", std::move(places)}, {"millis", a.millis}}, {});
        } else if constexpr (std::is_same_v<A, FileTaken>) {
          return with_lengths({{"t", "file"}, {"id", a.id}, {"whole", a.whole}, {"kind", name_of(kFiles, a.kind)},
                               {"why", name_of(kOutcomes, a.why)}, {"rate", a.rate}, {"channels", a.channels},
                               {"total", a.total}, {"longer", a.longer}}, {});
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
