#include "invented_talk.hpp"

#include <bit>
#include <array>
#include <string_view>
#include <utility>

namespace invented {
namespace {

void put(Bytes& b, std::uint64_t n, std::size_t bytes) {
  for (std::size_t i = 0; i < bytes; ++i) b.push_back(static_cast<std::byte>(static_cast<std::uint8_t>(n >> (8 * i))));
}
void append(Bytes& b, const Bytes& more) { b.insert(b.end(), more.begin(), more.end()); }

Words joined(std::initializer_list<Words> parts, std::initializer_list<std::uint8_t> end) {
  Words out;
  for (const Words& p : parts) append(out.bytes, p.bytes);
  for (const std::uint8_t e : end) put(out.bytes, e, 1);
  return out;
}

// The records, one table after the other, in the order in which they are met. A place is kept as the record's turn
// until it is known where the tables lie.
struct Tables {
  static constexpr std::array<std::size_t, 6> kBytes = {0x48, 0x20, 0x48, 0x38, 0x18, 0x10};
  struct Branch {
    std::int64_t to;
    std::size_t calls, call_count, within, within_count, words, word_count;
  };
  struct Call {
    TalkCall what;
    std::size_t numbers;
  };
  struct Number {
    std::size_t at, count;
  };
  std::vector<Branch> branches;
  std::vector<Call> calls;
  std::vector<Number> numbers;
  std::vector<std::size_t> places;  // of branches
  Bytes words;

  Number say(const Words& w) {
    const std::size_t at = words.size();
    append(words, w.bytes);
    put(words, 0xa1, 1);
    return {at, words.size() - at};
  }
  std::size_t say(const std::vector<TalkCall>& list) {
    const std::size_t first = calls.size();
    for (const TalkCall& c : list) {
      calls.push_back({c, numbers.size()});
      for (const Words& n : c.numbers) numbers.push_back(say(n));
    }
    return first;
  }
  std::size_t say(const std::vector<TalkBranch>& list, std::size_t first_state) {
    std::vector<std::size_t> its;
    for (const TalkBranch& b : list) {
      const std::size_t which = branches.size();
      branches.push_back({});
      const std::size_t within = say(b.within, first_state), called = say(b.calls);
      const Number asks = say(b.words);
      branches[which] = {b.to < 0 ? -1 : static_cast<std::int64_t>(first_state) + b.to,
                         called,
                         b.calls.size(),
                         within,
                         b.within.size(),
                         asks.at,
                         asks.count};
      its.push_back(which);
    }
    const std::size_t first = places.size();
    places.insert(places.end(), its.begin(), its.end());
    return first;
  }
};

}  // namespace

Words plain(std::int64_t n) {
  Words out;
  if (n >= -64 && n < 64) {
    put(out.bytes, static_cast<std::uint64_t>(n + 64), 1);
  } else {
    put(out.bytes, 0x82, 1), put(out.bytes, static_cast<std::uint64_t>(n), 4);
  }
  return out;
}
Words part(float n) {
  Words out;
  put(out.bytes, 0x80, 1), put(out.bytes, std::bit_cast<std::uint32_t>(n), 4);
  return out;
}
Words flag(std::int64_t n) { return flag(plain(n)); }
Words flag(const Words& n) { return joined({plain(15), n}, {0x85}); }
Words elsewise() { return joined({plain(5), plain(1), plain(2)}, {0x86}); }
Words ask(std::int64_t question) { return joined({plain(question)}, {0x84}); }
Words ask(std::int64_t question, const Words& given) { return joined({plain(question), given}, {0x85}); }
Words still_out() { return joined({}, {0xb9, 0xba, 0x95}); }
Words handed(std::int64_t turn) { return joined({plain(turn)}, {0xb8}); }
Words came_back() { return joined({}, {0xb9}); }
Words with(std::uint8_t what, const Words& a, const Words& b) { return joined({a, b}, {what}); }
Words is(const Words& a, std::int64_t n) { return with(0x95, a, plain(n)); }
Words both(const Words& a, const Words& b) { return with(0x98, a, b); }
Words either(const Words& a, const Words& b) { return with(0x99, a, b); }
Words no(const Words& a) { return joined({a}, {0x9a}); }
Words kept(std::uint8_t place, const Words& a) { return joined({a}, {static_cast<std::uint8_t>(0xa7 + place)}); }
Words fetched(std::uint8_t place) { return joined({}, {static_cast<std::uint8_t>(0xaf + place)}); }

Bytes talk(const std::vector<TalkMachine>& machines) {
  Tables t;
  struct State {
    std::size_t branches, branch_count, begins, begin_count, ends, end_count, lasts, last_count;
  };
  std::vector<State> states;  // each machine's, and behind them the one it begins with again
  for (const TalkMachine& m : machines) {
    const std::size_t first = states.size();
    for (const TalkState& s : m.states) {
      const std::size_t branches = t.say(s.branches, first), begins = t.say(s.begins), ends = t.say(s.ends),
                        lasts = t.say(s.lasts);
      states.push_back(
          {branches, s.branches.size(), begins, s.begins.size(), ends, s.ends.size(), lasts, s.lasts.size()});
    }
    if (m.states.empty()) continue;
    State copy = states[first + static_cast<std::size_t>(m.begins)];
    const std::vector<std::size_t> its(t.places.begin() + static_cast<std::ptrdiff_t>(copy.branches),
                                       t.places.begin() + static_cast<std::ptrdiff_t>(copy.branches + copy.branch_count));
    copy.branches = t.places.size();
    t.places.insert(t.places.end(), its.begin(), its.end());
    states.push_back(copy);
  }
  constexpr auto kBytes = Tables::kBytes;
  const std::array<std::size_t, 6> counts = {
      1, machines.size(), states.size(), t.branches.size(), t.calls.size(), t.numbers.size()};
  std::array<std::size_t, 7> at{};
  for (std::size_t i = 0; i < 6; ++i) at[i + 1] = at[i] + kBytes[i] * counts[i];
  const std::size_t places_at = at[6], words_at = places_at + 8 * t.places.size(), end = words_at + t.words.size();

  Bytes b;
  for (const char c : std::string_view("fsSL")) put(b, static_cast<std::uint8_t>(c), 1);
  for (const std::size_t n : {std::size_t{1}, std::size_t{3}, std::size_t{3}, std::size_t{0x54}, end, std::size_t{6}})
    put(b, n, 4);
  for (std::size_t i = 0; i < 6; ++i) put(b, kBytes[i], 4), put(b, counts[i], 4);
  put(b, places_at, 4), put(b, t.places.size(), 4), put(b, end, 4);
  while (b.size() < 0x6c) put(b, 0, 4);

  put(b, 1, 4), put(b, 77, 4), put(b, 78, 4), put(b, 79, 4), put(b, 80, 4), put(b, 0, 4);
  put(b, at[1], 8), put(b, machines.size(), 8), put(b, end, 8), put(b, 0, 8), put(b, 0, 8), put(b, 0, 8);
  const auto range = [&](std::size_t table, std::size_t each, std::size_t first, std::size_t count) {
    put(b, count == 0 ? ~std::uint64_t{0} : table + each * first, 8), put(b, count, 8);
  };
  std::size_t first = 0;
  for (const TalkMachine& m : machines) {
    put(b, static_cast<std::uint64_t>(m.number), 8), range(at[2], kBytes[2], first, m.states.size());
    put(b, at[2] + kBytes[2] * (first + m.begins), 8);
    first += m.states.empty() ? 0 : m.states.size() + 1;
  }
  for (std::size_t s = 0; s < states.size(); ++s) {
    const State& its = states[s];
    put(b, s, 8), range(places_at, 8, its.branches, its.branch_count),
        range(at[4], kBytes[4], its.begins, its.begin_count);
    range(at[4], kBytes[4], its.ends, its.end_count), range(at[4], kBytes[4], its.lasts, its.last_count);
  }
  for (const Tables::Branch& r : t.branches) {
    put(b, r.to < 0 ? ~std::uint64_t{0} : at[2] + kBytes[2] * static_cast<std::size_t>(r.to), 8);
    range(at[4], kBytes[4], r.calls, r.call_count), range(places_at, 8, r.within, r.within_count);
    put(b, words_at + r.words, 8), put(b, r.word_count, 8);
  }
  for (const Tables::Call& c : t.calls) {
    put(b, static_cast<std::uint32_t>(c.what.bank), 4), put(b, static_cast<std::uint32_t>(c.what.kind), 4);
    range(at[5], kBytes[5], c.numbers, c.what.numbers.size());
  }
  for (const Tables::Number& n : t.numbers) put(b, words_at + n.at, 8), put(b, n.count, 8);
  for (const std::size_t p : t.places) put(b, at[3] + kBytes[3] * p, 8);
  append(b, t.words);
  return b;
}

std::vector<TalkMachine> framed(std::int32_t kind, std::int64_t part) {
  constexpr std::int64_t kTop = 0x7fff'ffff;
  constexpr std::int64_t kFar = 1, kDead = 3, kStruck = 5, kBroken = 12, kHelpUp = 14, kGuest = 19, kGone = 26, kFallen = 27;
  constexpr std::int64_t kKey = 56, kLineOver = 57, kSeconds = 103, kLast = 202, kThere = 203;
  constexpr std::int32_t kBegins = 119, kOver = 120;
  constexpr int kGoesThrough = 20;
  const auto called = [](int n) { return kTop - n; };
  const auto call = [](int n, std::vector<Words> numbers = {}) {
    return TalkCall{6, static_cast<std::int32_t>(kTop - n), std::move(numbers)};
  };
  const auto back = [](std::int64_t number) { return TalkCall{7, -1, {plain(number)}}; };
  const auto says = [&](const Words& line) { return TalkCall{1, kind, {line, plain(-1)}}; };
  const auto to = [](int state, Words words = plain(1)) { return TalkBranch{std::move(words), state}; };
  const auto does = [](std::vector<TalkCall> calls, std::vector<TalkBranch> branches = {}) {
    return TalkState{std::move(branches), std::move(calls)};
  };
  const auto waits = [](std::vector<TalkBranch> branches) { return TalkState{std::move(branches)}; };
  const Words done = no(still_out());
  const auto clear = [&] {
    return both(both(is(ask(kHelpUp), 0), is(ask(kGuest), 0)), both(is(ask(kFallen), 0), is(ask(kGone), 0)));
  };
  const auto held = [&] { return either(flag(handed(1)), both(flag(handed(2)), no(flag(handed(3))))); };
  const auto far = [&](std::int64_t metres) { return with(0x94, ask(kFar), plain(metres)); };
  std::vector<TalkMachine> all = {
      {1, {waits({to(1, with(0x94, ask(kSeconds), plain(1)))}),
           does({call(0)}, {to(2, is(ask(kGone), 1))}), does({call(6)}, {to(1, is(ask(kGone), 0))})}},
      {called(0), {does({call(1)}, {to(1, is(ask(kDead), 1)), to(2, is(ask(kGuest), 1))}), does({}),
                   waits({to(0, is(ask(kGuest), 0))})}},
      {called(1), {does({call(2)}, {to(1, is(came_back(), 1)), to(0, done), to(1, is(ask(kStruck), 1))}),
                   does({says(plain(700))}, {to(0, is(ask(kLineOver), 1))})}},
      {called(2), {does({call(3, {plain(6000), plain(6001), plain(6000), plain(6000)})},
                        {to(2, is(came_back(), 1)), to(1, done), to(2, far(10))}),
                   does({part != 0 ? call(kGoesThrough, {plain(part), plain(part)}) : call(4)}, {to(2, is(came_back(), 0)), to(3, done), to(2, far(12)), to(2, is(ask(kBroken), 6))}),
                   does({back(0)}), does({back(1)})}},
      // The key: when nothing stands in its way and a flag allows it, which is looked at again beside the key itself.
      {called(3), {waits({to(1, clear())}), waits({to(2, held())}),
                   waits({to(0, no(clear())), to(0, no(held())), to(3, is(ask(kKey, handed(0)), 1))}),
                   does({back(0)})}},
      {called(4), {waits({to(1, no(flag(10))), to(2)}), does({call(5, {plain(100), plain(10)})}, {to(3, done)}),
                   does({call(5, {plain(200), plain(11)})}, {to(3, done)}), does({back(0)})}},
      {called(5), {does({says(handed(0))}, {to(1, is(ask(kLineOver), 1))}),
                   does({{1, 11, {handed(1), plain(1)}}, says(with(0x8c, handed(0), plain(10)))},
                        {to(2, is(ask(kLineOver), 1))}),
                   does({back(0)})}},
      {called(6), {waits({to(0, is(ask(kGone), 0))})}},
  };
  if (part == 0) return all;
  all.push_back({called(kGoesThrough), {waits({to(1, is(ask(kThere, handed(1)), 1)), to(3)}),
                             does({{1, kBegins, {handed(1)}}}, {to(2, with(0x95, ask(kLast), handed(0)))}), does({back(0)}),
                             does({back(0)})}});
  all.push_back({part, {does({call(4)}, {to(1, done)}), does({{1, kOver, {plain(part)}}, back(0)})}});
  return all;
}

}  // namespace invented
