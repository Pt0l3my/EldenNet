#include "talk_words.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

#include "little.hpp"

namespace en::dk {
namespace {

// Leads, all of them. A byte below kPlain is the number that is 64 less.
enum Byte : std::uint8_t {
  kPlain = 0x80,
  kFloat = 0x80,
  kDouble = 0x81,
  kWhole = 0x82,
  kAsk = 0x84,  // asks the game something, with as many numbers as the byte is above this
  kAskEnd = 0x8b,
  kPlus = 0x8c,
  kMinusOne = 0x8d,  // turns a number's sign
  kMinus = 0x8e,
  kTimes = 0x8f,
  kDivide = 0x90,
  kAtMost = 0x91,
  kAtLeast = 0x92,
  kBelow = 0x93,
  kAbove = 0x94,
  kIs = 0x95,
  kIsNot = 0x96,
  kAnd = 0x98,
  kOr = 0x99,
  kNot = 0x9a,
  kEnd = 0xa1,
  kText = 0xa5,
  kGoOn = 0xa6,  // these two tell the game when it may leave off early, and change nothing
  kLeaveOff = 0xb7,
  kKeep = 0xa7,  // into one of eight places, and from there
  kFetch = 0xaf,
  kHanded = 0xb8,    // a number the machine was handed, by its turn
  kCalled = 0xb9,    // how the machine that was called stands: the number that it came back with, or that it is still at it
  kStillOut = 0xba,  // which this one stands for: "is it done" is the one held against the other
};
constexpr std::int64_t kFlag = 15;   // asks whether a flag is set
constexpr std::int64_t kCount = 47;  // LIKELY asks for the number in so many flags, from this one on: a flag, how many
static_assert(kFetch - kKeep == std::tuple_size_v<KeptPlaces> && kLeaveOff - kFetch == std::tuple_size_v<KeptPlaces>);
constexpr std::size_t kMostOnPile = 64;
constexpr std::size_t kMostOthers = 4096;

Condition known(bool so) { return Condition::nothing(so); }

std::optional<bool> compare(std::uint8_t how, double a, double b) {
  switch (how) {
    case kAtMost: return a <= b;
    case kAtLeast: return a >= b;
    case kBelow: return a < b;
    case kAbove: return a > b;
    case kIs: return a == b;
    case kIsNot: return a != b;
    default: return std::nullopt;
  }
}

// Something that is 1 when `c` is so and 0 when it isn't, held against a number.
Value held_against(std::uint8_t how, const Condition& c, double b) {
  const bool when_so = *compare(how, 1, b), when_not = *compare(how, 0, b);
  if (when_so == when_not) return known(when_so);
  return when_so ? c : c.turned();
}

Value held_against(std::uint8_t how, const CameBack& back, double b) {
  if (back.is == CameBack::Is::Out) return known(how == kIsNot);
  if (back.is == CameBack::Is::Untold) return Unknown{};
  Condition out{back.other, back.other};
  for (const auto& [number, ways] : back.with) (*compare(how, static_cast<double>(number), b) ? out.yes : out.no).join(ways);
  (how == kIsNot ? out.yes : out.no).join(Ways::free());  // as long as it is still at it
  return out;
}

// Whether a machine is still at it, or is done.
Value held_against_at_it(std::uint8_t how, const Value& what) {
  if (std::holds_alternative<StillAtIt>(what)) return known(*compare(how, 0, 0));
  const auto* back = std::get_if<CameBack>(&what);
  if (back != nullptr && back->is == CameBack::Is::Out) return known(*compare(how, 0, 0));
  if (how != kIs && how != kIsNot) return Unknown{};  // it is some number, and not known which
  if (back == nullptr) return std::holds_alternative<std::int64_t>(what) ? Value{known(how == kIsNot)} : Value{Unknown{}};
  if (back->is == CameBack::Is::Untold) return known(how == kIsNot);
  Condition done{back->other, Ways::free()};
  for (const auto& [number, ways] : back->with) done.yes.join(ways);
  return how == kIsNot ? done : done.turned();
}

std::uint8_t other_way_round(std::uint8_t how) noexcept {
  switch (how) {
    case kAtMost: return kAtLeast;
    case kAtLeast: return kAtMost;
    case kBelow: return kAbove;
    case kAbove: return kBelow;
    default: return how;
  }
}

// Of a number of any kind, of a clock as it stands, and of what is surely so, or surely not: 1 or 0.
std::optional<double> real(const Value& v) {
  if (const auto* n = std::get_if<std::int64_t>(&v)) return static_cast<double>(*n);
  if (const auto* part = std::get_if<double>(&v)) return *part;
  if (const auto* clock = std::get_if<Clock>(&v)) return clock->now;
  if (const auto* c = std::get_if<Condition>(&v); c != nullptr && c->yes.any() != c->no.any()) return c->yes.any() ? 1 : 0;
  return std::nullopt;
}

Value hold(std::uint8_t how, const Value& a, const Value& b) {
  if (std::holds_alternative<StillAtIt>(b)) return held_against_at_it(how, a);
  if (std::holds_alternative<StillAtIt>(a)) return held_against_at_it(other_way_round(how), b);
  const auto x = real(a), y = real(b);
  if (x && y) return known(*compare(how, *x, *y));
  if (!x && !y) return Unknown{};
  const Value& what = x ? b : a;
  const double with = x ? *x : *y;
  const std::uint8_t so = x ? other_way_round(how) : how;
  if (const auto* c = std::get_if<Condition>(&what)) return held_against(so, *c, with);
  if (const auto* back = std::get_if<CameBack>(&what)) return held_against(so, *back, with);
  return Unknown{};
}

// Numbers of the game's are 32 bits long; one that leaves them isn't known.
constexpr double kMost = 4'294'967'296.0;
Value within(double v) {
  if (!(v > -kMost && v < kMost)) return Unknown{};
  if (v != std::floor(v)) return v;
  return static_cast<std::int64_t>(v);
}

Value going(double now, double each_second) {
  if (each_second == 0) return within(now);
  if (!(std::abs(now) < kMost && std::abs(each_second) < kMost)) return Unknown{};
  return Clock{now, each_second};
}
// How far a value goes in a second: a number stands still.
double pace(const Value& v) {
  const auto* clock = std::get_if<Clock>(&v);
  return clock != nullptr ? clock->each_second : 0;
}

Value reckon(std::uint8_t how, const Value& a, const Value& b) {
  const auto x = real(a), y = real(b);
  if (!x || !y) return Unknown{};
  const double p = *x, q = *y;
  if (std::holds_alternative<Clock>(a) || std::holds_alternative<Clock>(b)) {  // which stays a clock where it can
    if (how == kPlus) return going(p + q, pace(a) + pace(b));
    if (how == kMinus) return going(p - q, pace(a) - pace(b));
    if (how == kTimes && (pace(a) == 0 || pace(b) == 0)) return going(p * q, pace(a) * q + pace(b) * p);
    if (how == kDivide && pace(b) == 0 && q != 0) return going(p / q, pace(a) / q);
    return Unknown{};
  }
  switch (how) {
    case kPlus: return within(p + q);
    case kMinus: return within(p - q);
    case kTimes: return within(p * q);
    default: return q == 0 ? Value{Unknown{}} : within(p / q);
  }
}

std::uint64_t mixed(const std::vector<std::int64_t>& numbers) noexcept {
  std::uint64_t mix = 0xcbf2'9ce4'8422'2325;
  for (const std::int64_t n : numbers) mix = (mix ^ static_cast<std::uint64_t>(n)) * 0x100'0000'01b3;
  return mix;
}

// What isn't known, where the value is such a one.
std::optional<Unknown> not_known(const Value& v) {
  if (const auto* unknown = std::get_if<Unknown>(&v)) return *unknown;
  if (const auto* back = std::get_if<CameBack>(&v); back != nullptr && back->is == CameBack::Is::Untold) return Unknown{};
  return std::nullopt;
}

TalkHow told(std::uint8_t how) noexcept {
  switch (how) {
    case kAtMost: return TalkHow::AtMost;
    case kAtLeast: return TalkHow::AtLeast;
    case kBelow: return TalkHow::Below;
    case kAbove: return TalkHow::Above;
    case kIs: return TalkHow::Same;
    default: return TalkHow::NotSame;
  }
}

// What has to be so for it not to be.
void turn(TalkHeld& h) noexcept {
  switch (h.how) {
    case TalkHow::Otherwise: return;
    case TalkHow::Same: h.how = TalkHow::NotSame; return;
    case TalkHow::NotSame: h.how = TalkHow::Same; return;
    case TalkHow::Above: h.how = TalkHow::AtMost; return;
    case TalkHow::AtLeast: h.how = TalkHow::Below; return;
    case TalkHow::Below: h.how = TalkHow::AtLeast; return;
    case TalkHow::AtMost: h.how = TalkHow::Above; return;
    case TalkHow::Bare: h.how = TalkHow::Same, h.with = 0; return;
  }
}
void turn(std::span<TalkHeld> all) noexcept {
  for (TalkHeld& h : all) turn(h);
  if (all.size() > 1) {  // not both is the one or the other, and the other way round
    for (TalkHeld& h : all) h.either = !h.either;
  }
}

}  // namespace

std::optional<std::int64_t> TalkWords::number(const Value& v) {
  if (const auto* n = std::get_if<std::int64_t>(&v)) return *n;
  return std::nullopt;
}

Condition TalkWords::so(const Value& v) {
  if (const auto n = real(v)) return known(*n != 0);
  if (const auto* c = std::get_if<Condition>(&v)) return *c;
  if (const auto* back = std::get_if<CameBack>(&v); back != nullptr && back->is == CameBack::Is::Either) {
    return std::get<Condition>(held_against(kIsNot, *back, 0));
  }
  return {};
}

struct TalkWords::Pile {
  // What a value was made from: all of `held` from here on, up to where the next one on the pile begins.
  struct From {
    std::size_t held = 0;
    bool so = false;  // it says whether something is so
  };
  std::vector<Value> values;
  std::vector<From> from;

  bool put(Value v, From f) {
    if (values.size() >= kMostOnPile) return false;
    values.push_back(std::move(v)), from.push_back(f);
    return true;
  }
  std::optional<Value> take() {
    if (values.empty()) return std::nullopt;
    Value v = std::move(values.back());
    values.pop_back(), from.pop_back();
    return v;
  }
  [[nodiscard]] From last(std::size_t back = 0) const { return from[from.size() - 1 - back]; }
};

// `a` and `b` are what is compared, and what each was made from.
void TalkWords::hold_against(std::uint8_t how, const Value& a, std::size_t from_a, bool so_a, const Value& b,
                             std::size_t from_b, bool so_b) {
  const std::span<TalkHeld> all(held);
  const auto left = all.subspan(from_a, from_b - from_a), right = all.subspan(from_b);
  if (left.empty() && right.empty()) return;
  const bool alone = left.empty() || right.empty();
  const auto with = left.empty() ? real(a) : right.empty() ? real(b) : std::nullopt;
  const auto its = left.empty() ? right : left;
  if (left.empty()) how = other_way_round(how);
  if (alone && its.size() == 1 && its[0].how == TalkHow::Bare) {  // the number may be one that isn't known
    its[0].how = told(how), its[0].with = with;
  } else if (with && (left.empty() ? so_b : so_a)) {
    if (!*compare(how, 1, *with) && *compare(how, 0, *with)) turn(its);
  } else {
    for (TalkHeld& h : all.subspan(from_a)) h.how = TalkHow::Otherwise, h.with.reset();
  }
}

void TalkWords::note(const Value& what, const Value& with) {
  const auto n = real(with);
  if (!n || std::holds_alternative<Condition>(with) || compared.size() >= kMostOthers || later.size() >= kMostOthers) return;
  if (const auto* clock = std::get_if<Clock>(&what)) {
    const double away = *n - clock->now, each = clock->each_second - pace(with);
    if (each != 0 && away / each >= 0) later.push_back(away / each);
  }
  if (std::holds_alternative<Clock>(with)) return;
  const auto* asked_for = std::get_if<Unknown>(&what);
  if (asked_for == nullptr || asked_for->question == 0) return;
  compared.emplace_back(asked_for->question, number(with));
}

void TalkWords::lack(std::uint8_t byte) {
  if (!lacks || lacks->why == TalkHalt::Unclear) lacks = Lack{TalkHalt::Unclear, byte};
}

Value TalkWords::cleared(Value v, std::uint8_t byte) {
  // What it was worked out from is told already where that wasn't known.
  if (std::holds_alternative<Unknown>(v) && !lacks) lack(byte);
  return v;
}

Value TalkWords::opened(Value v, std::uint8_t how, const Value& a, const Value& b) const {
  if (known_ == nullptr || !known_->open || !std::holds_alternative<Unknown>(v)) return v;
  const auto left = not_known(a), right = not_known(b);
  if (left && !right) return known_->open({left->question, left->given, told(how), real(b)});
  if (right && !left) return known_->open({right->question, right->given, told(other_way_round(how)), real(a)});
  return known_->open({0, 0, TalkHow::Otherwise, std::nullopt});
}

Condition TalkWords::holds(const Value& v) {
  if (const auto asked_for = not_known(v); asked_for && known_ != nullptr && known_->open) {
    return known_->open({asked_for->question, asked_for->given, TalkHow::Bare, std::nullopt});
  }
  if (const auto* back = std::get_if<CameBack>(&v); back != nullptr && back->is == CameBack::Is::Out && !lacks) {
    lacks = Lack{TalkHalt::Unclear, static_cast<std::int64_t>(TalkUnclear::Out)};
  }
  return so(v);
}

std::optional<Value> TalkWords::work_out(std::span<const std::byte> words) {
  lacks.reset(), once.clear();
  Pile pile;
  std::size_t at = 0;
  while (at < words.size()) {
    const auto byte = little::u8(words, at++);
    stopped = byte;
    const Pile::From here{held.size()};
    const auto more = [&](std::size_t bytes) { return words.size() - at >= bytes; };
    bool right = true;
    if (byte < kPlain) {
      right = pile.put(std::int64_t{byte} - 64, here);
    } else if (byte == kFloat && more(4)) {
      right = pile.put(within(little::f32(words, at)), here);
      at += 4;
    } else if (byte == kDouble && more(8)) {
      right = pile.put(within(std::bit_cast<double>(little::u64(words, at))), here);
      at += 8;
    } else if (byte == kWhole && more(4)) {
      right = pile.put(std::int64_t{static_cast<std::int32_t>(little::u32(words, at))}, here);
      at += 4;
    } else if (byte >= kAsk && byte <= kAskEnd) {
      std::vector<std::int64_t> given;
      Pile::From from = here;
      for (int i = byte - kAsk; right && i > 0; --i) {
        if (!pile.from.empty()) from = pile.last();
        const auto one = pile.take();
        right = one.has_value();
        if (one) given.push_back(number(*one).value_or(0));
      }
      if (!pile.from.empty()) from = pile.last();
      const auto what = pile.take();
      if (!right || !what) return std::nullopt;
      const auto its_number = number(*what);
      // What its own numbers are asked for stands beside it, and is held against nothing that is known.
      for (std::size_t i = from.held; i < held.size(); ++i) held[i].how = TalkHow::Otherwise, held[i].with.reset();
      if (from.held == held.size()) from = here;
      if (its_number && known_ == nullptr && held.size() < kMostOthers) {
        const bool flags = its_number == kFlag && given.size() == 1 && given[0] > 0;
        held.push_back({*its_number, flags ? static_cast<std::uint32_t>(given[0]) : 0, TalkHow::Bare, std::nullopt, false});
      }
      if (its_number == kFlag && given.size() == 1 && given[0] > 0) {
        const auto its = static_cast<std::uint32_t>(given[0]);
        asked.push_back(its);
        if (known_ == nullptr) {
          right = pile.put(Condition::of(its, true), from);
        } else {
          const auto set = known_->flag ? known_->flag(its) : std::nullopt;
          if (!set) lacks = Lack{TalkHalt::Flag, its};
          right = pile.put(set           ? Value{std::int64_t{*set}}
                           : known_->open ? Value{Condition::of(its, true)}
                                          : Value{Unknown{}}, from);
        }
      } else {
        // The last number given is the first one taken.
        if (its_number == kCount && given.size() == 2 && given[1] > 0 && given[0] > 0 && given[0] <= 32) {
          counted.push_back(static_cast<std::uint32_t>(given[1]));
        }
        if (its_number && others.size() < kMostOthers) {
          for (const std::int64_t n : given) others.emplace_back(*its_number, n);
        }
        if (its_number && questions.size() < kMostOthers) {
          questions.emplace_back(*its_number, static_cast<std::uint32_t>(given.size()));
        }
        const auto clock = known_ != nullptr && known_->clock && its_number ? known_->clock(*its_number) : std::nullopt;
        const auto answer =
            known_ != nullptr && known_->other && its_number && !clock ? known_->other(*its_number, given) : TalkKnown::Answer{};
        right = pile.put(clock ? Value{*clock} : answer.with ? Value{*answer.with} : Value{Unknown{its_number.value_or(0), mixed(given)}},
                         from);
        if (!its_number) {
          lack(byte);
        } else if (!clock && !answer.with) {
          lacks = Lack{answer.lacks, *its_number};
        } else if (!clock && answer.once) {
          once.insert(*its_number);
        }
      }
    } else if ((byte >= kPlus && byte <= kIsNot && byte != kMinusOne) || byte == kAnd || byte == kOr) {
      if (pile.values.size() < 2) return std::nullopt;
      const Pile::From from_b = pile.last(), from_a = pile.last(1);
      const auto b = pile.take(), a = pile.take();
      if (byte == kAnd || byte == kOr) {
        Condition both = known(byte == kAnd);
        both.add(holds(*a), byte == kAnd), both.add(holds(*b), byte == kAnd);
        if (byte == kOr && from_a.held < from_b.held && from_b.held < held.size()) {
          for (std::size_t i = from_a.held; i < held.size(); ++i) held[i].either = true;
        }
        right = pile.put(std::move(both), {from_a.held, true});
      } else if (byte >= kAtMost) {
        note(*a, *b), note(*b, *a);
        hold_against(byte, *a, from_a.held, from_a.so, *b, from_b.held, from_b.so);
        right = pile.put(opened(cleared(hold(byte, *a, *b), byte), byte, *a, *b), {from_a.held, true});
      } else {
        for (std::size_t i = from_a.held; i < held.size(); ++i) held[i].how = TalkHow::Otherwise, held[i].with.reset();
        right = pile.put(cleared(reckon(byte, *a, *b), byte), {from_a.held});
      }
    } else if (byte == kNot || byte == kMinusOne) {
      if (pile.values.empty()) return std::nullopt;
      const Pile::From from = pile.last();
      const auto a = pile.take();
      const auto its = std::span(held).subspan(from.held);
      if (byte == kNot) {
        turn(its);
        right = pile.put(holds(*a).turned(), {from.held, true});
      } else {
        for (TalkHeld& h : its) h.how = TalkHow::Otherwise, h.with.reset();
        right = pile.put(cleared(reckon(kMinus, std::int64_t{0}, *a), byte), {from.held});
      }
    } else if (byte == kText) {
      while (more(2) && little::u16(words, at) != 0) at += 2;
      if (!more(2)) return std::nullopt;
      at += 2;
      right = pile.put(Unknown{}, here);
      lack(byte);
    } else if (byte >= kKeep && byte < kFetch) {
      if (pile.values.empty()) return std::nullopt;
      const auto its = std::span(held).subspan(pile.last().held);
      places()[byte - kKeep] = Kept{pile.values.back(), true, lacks, once, {its.begin(), its.end()}, pile.last().so};  // and it stays
    } else if (byte >= kFetch && byte < kLeaveOff) {
      const Kept& kept = places()[byte - kFetch];
      if (held.size() < kMostOthers) held.insert(held.end(), kept.held.begin(), kept.held.end());
      right = pile.put(kept.value, {here.held, kept.so});
      once.insert(kept.once.begin(), kept.once.end());
      if (!kept.there) {
        lack(byte);
      } else if (kept.lacks && (!lacks || lacks->why == TalkHalt::Unclear)) {
        lacks = kept.lacks;
      }
    } else if (byte == kHanded) {
      if (pile.values.empty()) return std::nullopt;
      const Pile::From from = pile.last();
      const auto which = pile.take();
      const auto n = number(*which);
      const bool there = n && *n >= 0 && static_cast<std::uint64_t>(*n) < given_.size();
      const auto handed = there ? given_[static_cast<std::size_t>(*n)] : std::nullopt;
      const auto part = there && !handed && known_ != nullptr && known_->part ? known_->part(static_cast<std::size_t>(*n))
                                                                              : std::nullopt;
      right = pile.put(handed ? Value{*handed} : part ? Value{*part} : Value{Unknown{}}, from);
      if (!handed && !part) lack(byte);
    } else if (byte == kCalled) {
      if (tells_called && held.size() < kMostOthers) held.push_back({kAsksCalled, 0, TalkHow::Bare, std::nullopt, false});
      right = pile.put(back_ ? *back_ : Value{Unknown{}}, here);
      if (!back_ || not_known(*back_)) lack(byte);
    } else if (byte == kStillOut) {
      right = pile.put(StillAtIt{}, here);
    } else if (byte == kEnd) {
      break;
    } else if (byte != kGoOn && byte != kLeaveOff) {
      return std::nullopt;
    }
    if (!right) return std::nullopt;
  }
  stopped = kEnd;
  if (pile.values.size() != 1) return std::nullopt;
  return pile.take();
}

}  // namespace en::dk
