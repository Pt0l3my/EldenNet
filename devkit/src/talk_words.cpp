#include "talk_words.hpp"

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
  kStillOut = 0xb9,  // whether the machine that was called is still at it
  kCameBack = 0xba,
};
constexpr std::int64_t kFlag = 15;   // asks whether a flag is set
constexpr std::int64_t kCount = 47;  // LIKELY asks for the number in so many flags, from this one on: a flag, how many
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
  if (back.out) return how == kIs ? Value{known(false)} : Value{Unknown{}};
  Condition out{back.other, back.other};
  for (const auto& [number, ways] : back.with) (*compare(how, static_cast<double>(number), b) ? out.yes : out.no).join(ways);
  return out;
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

// Of a number of any kind, and of a clock as it stands.
std::optional<double> real(const Value& v) {
  if (const auto* n = std::get_if<std::int64_t>(&v)) return static_cast<double>(*n);
  if (const auto* part = std::get_if<double>(&v)) return *part;
  if (const auto* clock = std::get_if<Clock>(&v)) return clock->now;
  return std::nullopt;
}

Value hold(std::uint8_t how, const Value& a, const Value& b) {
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
Value within(double v) {
  constexpr double kMost = 4'294'967'296.0;
  if (!(v > -kMost && v < kMost)) return Unknown{};
  if (v != std::floor(v)) return v;
  return static_cast<std::int64_t>(v);
}

Value reckon(std::uint8_t how, const Value& a, const Value& b) {
  const auto x = real(a), y = real(b);
  // What is reckoned from a clock stands for that moment alone.
  if (!x || !y || std::holds_alternative<Clock>(a) || std::holds_alternative<Clock>(b)) return Unknown{};
  const double p = *x, q = *y;
  switch (how) {
    case kPlus: return within(p + q);
    case kMinus: return within(p - q);
    case kTimes: return within(p * q);
    default: return q == 0 ? Value{Unknown{}} : within(p / q);
  }
}

}  // namespace

Condition CameBack::is(std::int64_t number) const { return std::get<Condition>(held_against(kIs, *this, number)); }

std::optional<std::int64_t> TalkWords::number(const Value& v) {
  if (const auto* n = std::get_if<std::int64_t>(&v)) return *n;
  return std::nullopt;
}

Condition TalkWords::so(const Value& v) {
  if (const auto n = real(v)) return known(*n != 0);
  if (const auto* c = std::get_if<Condition>(&v)) return *c;
  if (const auto* back = std::get_if<CameBack>(&v); back != nullptr && !back->out) {
    return std::get<Condition>(held_against(kIsNot, *back, 0));
  }
  return {};
}

struct TalkWords::Pile {
  std::vector<Value> values;

  bool put(Value v) {
    if (values.size() >= kMostOnPile) return false;
    values.push_back(std::move(v));
    return true;
  }
  std::optional<Value> take() {
    if (values.empty()) return std::nullopt;
    Value v = std::move(values.back());
    values.pop_back();
    return v;
  }
};

void TalkWords::note(const Value& what, const Value& with) {
  const auto n = real(with);
  if (!n || std::holds_alternative<Clock>(with) || compared.size() >= kMostOthers || later.size() >= kMostOthers) return;
  if (const auto* clock = std::get_if<Clock>(&what)) {
    if (*n >= clock->now && clock->each_second > 0) later.push_back((*n - clock->now) / clock->each_second);
  }
  const auto* asked_for = std::get_if<Unknown>(&what);
  if (asked_for == nullptr || asked_for->question == 0) return;
  compared.emplace_back(asked_for->question, number(with));
}

std::optional<Value> TalkWords::work_out(std::span<const std::byte> words) {
  Pile pile;
  std::size_t at = 0;
  while (at < words.size()) {
    const auto byte = little::u8(words, at++);
    stopped = byte;
    const auto more = [&](std::size_t bytes) { return words.size() - at >= bytes; };
    bool right = true;
    if (byte < kPlain) {
      right = pile.put(std::int64_t{byte} - 64);
    } else if (byte == kFloat && more(4)) {
      right = pile.put(within(little::f32(words, at)));
      at += 4;
    } else if (byte == kDouble && more(8)) {
      right = pile.put(within(std::bit_cast<double>(little::u64(words, at))));
      at += 8;
    } else if (byte == kWhole && more(4)) {
      right = pile.put(std::int64_t{static_cast<std::int32_t>(little::u32(words, at))});
      at += 4;
    } else if (byte >= kAsk && byte <= kAskEnd) {
      std::vector<std::int64_t> given;
      for (int i = byte - kAsk; right && i > 0; --i) {
        const auto one = pile.take();
        right = one.has_value();
        if (one) given.push_back(number(*one).value_or(0));
      }
      const auto what = pile.take();
      if (!right || !what) return std::nullopt;
      const auto its_number = number(*what);
      if (its_number == kFlag && given.size() == 1 && given[0] > 0) {
        const auto its = static_cast<std::uint32_t>(given[0]);
        asked.push_back(its);
        if (known_ == nullptr) {
          right = pile.put(Condition::of(its, true));
        } else {
          const auto set = known_->flag(its);
          right = pile.put(set ? Value{std::int64_t{*set}} : Value{Unknown{}});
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
        const auto answer = known_ != nullptr && its_number && !clock ? known_->other(*its_number) : std::nullopt;
        right = pile.put(clock ? Value{*clock} : answer ? Value{*answer} : Value{Unknown{its_number.value_or(0)}});
        if (!its_number) lacks = byte;
      }
    } else if ((byte >= kPlus && byte <= kIsNot && byte != kMinusOne) || byte == kAnd || byte == kOr) {
      const auto b = pile.take(), a = pile.take();
      if (!a || !b) return std::nullopt;
      if (byte == kAnd || byte == kOr) {
        Condition both = known(byte == kAnd);
        both.add(so(*a), byte == kAnd), both.add(so(*b), byte == kAnd);
        right = pile.put(std::move(both));
      } else {
        if (byte >= kAtMost) note(*a, *b), note(*b, *a);
        right = pile.put(byte < kAtMost ? reckon(byte, *a, *b) : hold(byte, *a, *b));
      }
    } else if (byte == kNot || byte == kMinusOne) {
      const auto a = pile.take();
      if (!a) return std::nullopt;
      if (byte == kNot) {
        right = pile.put(so(*a).turned());
      } else {
        const auto n = std::holds_alternative<Clock>(*a) ? std::nullopt : real(*a);
        right = pile.put(n ? within(-*n) : Value{Unknown{}});
      }
    } else if (byte == kText) {
      while (more(2) && little::u16(words, at) != 0) at += 2;
      if (!more(2)) return std::nullopt;
      at += 2;
      right = pile.put(Unknown{});
      lacks = byte;
    } else if (byte >= kKeep && byte < kKeep + kept_.size()) {
      if (pile.values.empty()) return std::nullopt;
      kept_[byte - kKeep] = pile.values.back();  // and it stays on the pile
    } else if (byte >= kFetch && byte < kFetch + kept_.size()) {
      right = pile.put(kept_[byte - kFetch]);
      fetched = true;
    } else if (byte == kHanded) {
      const auto turn = pile.take();
      if (!turn) return std::nullopt;
      const auto n = number(*turn);
      const bool there = n && *n >= 0 && static_cast<std::uint64_t>(*n) < given_.size();
      const auto handed = there ? given_[static_cast<std::size_t>(*n)] : std::nullopt;
      const auto part = there && !handed && known_ != nullptr && known_->part ? known_->part(static_cast<std::size_t>(*n))
                                                                              : std::nullopt;
      right = pile.put(handed ? Value{*handed} : part ? Value{*part} : Value{Unknown{}});
      if (!handed && !part) lacks = byte;
    } else if (byte == kStillOut) {
      const bool told = known_ != nullptr && known_->out;
      right = pile.put(told ? Value{std::int64_t{*known_->out}} : Value{Unknown{}});
      if (!told) lacks = byte;
    } else if (byte == kCameBack) {
      right = pile.put(back_ ? Value{*back_} : Value{Unknown{}});
      if (!back_) lacks = byte;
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
