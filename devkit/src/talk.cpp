#include "en/dk/talk.hpp"

#include <map>
#include <utility>

#include "little.hpp"

namespace en::dk {

using little::Bytes;
using little::fits;
using little::u32;
using little::u64;

namespace {

constexpr std::uint64_t kHead = 0x6c;      // every place counts from its end
constexpr std::uint64_t kMachinesAt = 24;  // in the inner head
constexpr std::uint64_t kPlace = 8;        // a branch's place
constexpr std::uint64_t kNowhere = ~std::uint64_t{0};
// What the six pairs of the head tell of, and how long a record of each is.
enum Kind : std::size_t { kInner, kMachine, kState, kBranch, kCall, kNumber, kKinds };
constexpr std::uint64_t kBytes[kKinds] = {0x48, 0x20, 0x48, 0x38, 0x18, 0x10};
constexpr std::uint64_t pair_at(std::size_t kind) noexcept { return 0x1c + kind * 8; }

proto::Unexpected<Fault> fault(FaultKind kind, std::uint64_t at, std::uint64_t value, std::uint64_t bound) {
  return proto::Unexpected{Fault{kind, at, value, bound}};
}

}  // namespace

// Reads what the machines lead to, and nothing else. Each branch is read once, however many states share it.
struct TalkReader {
  using Done = proto::Expected<bool, Fault>;

  Bytes b;  // from the head's end on
  const TalkLimits& limits;
  Talk out;
  std::map<std::uint64_t, std::uint32_t> state_at, branch_at;  // by their places in the file
  std::vector<std::pair<std::uint32_t, std::uint64_t>> open;   // branches still to be read, with their places
  std::uint64_t copied_ways = 0;                               // places of branches that only the copies of states have

  // A place and a count of records there. The place of nothing is anywhere.
  [[nodiscard]] Done holds(std::uint64_t at, std::uint64_t each, std::uint64_t so_far, std::uint64_t most) const {
    const std::uint64_t place = u64(b, at), count = u64(b, at + 8);
    if (count == 0) return true;
    if (count > most || so_far > most - count) return fault(FaultKind::TooLarge, kHead + at + 8, count, most);
    if (!fits(b, place, count, each)) return fault(FaultKind::Malformed, kHead + at, place, b.size());
    return true;
  }

  Done calls(std::uint64_t at, Talk::Range& into) {
    if (auto right = holds(at, kBytes[kCall], out.calls_.size(), limits.max_calls); !right) return right;
    const std::uint64_t place = u64(b, at), count = u64(b, at + 8);
    into = {static_cast<std::uint32_t>(out.calls_.size()), static_cast<std::uint32_t>(count)};
    for (std::uint64_t i = 0; i < count; ++i) {
      const std::uint64_t call = place + i * kBytes[kCall];
      if (auto right = holds(call + 8, kBytes[kNumber], out.numbers_.size(), limits.max_calls); !right) return right;
      const std::uint64_t numbers = u64(b, call + 8), many = u64(b, call + 16);
      out.calls_.push_back({static_cast<std::int32_t>(u32(b, call)),
                            static_cast<std::int32_t>(u32(b, call + 4)),
                            {static_cast<std::uint32_t>(out.numbers_.size()), static_cast<std::uint32_t>(many)}});
      for (std::uint64_t n = 0; n < many; ++n) {
        Bytes words;
        if (auto right = bytes(numbers + n * kBytes[kNumber], words); !right) return right;
        out.numbers_.push_back(words);
      }
    }
    return true;
  }

  Done bytes(std::uint64_t at, Bytes& into) {
    const std::uint64_t place = u64(b, at), count = u64(b, at + 8);
    if (count != 0 && !fits(b, place, count)) return fault(FaultKind::Malformed, kHead + at, place, b.size());
    into = count == 0 ? Bytes{} : b.subspan(static_cast<std::size_t>(place), static_cast<std::size_t>(count));
    return true;
  }

  Done branches(std::uint64_t at, Talk::Range& into) {
    if (auto right = holds(at, kPlace, out.ways_on_.size(), limits.max_branches); !right) return right;
    const std::uint64_t place = u64(b, at), count = u64(b, at + 8);
    into = {static_cast<std::uint32_t>(out.ways_on_.size()), static_cast<std::uint32_t>(count)};
    for (std::uint64_t i = 0; i < count; ++i) {
      const std::uint64_t branch = u64(b, place + i * kPlace);
      if (!fits(b, branch, 1, kBytes[kBranch]))
        return fault(FaultKind::Malformed, kHead + place + i * kPlace, branch, b.size());
      const auto [known, fresh] = branch_at.emplace(branch, static_cast<std::uint32_t>(branch_at.size()));
      if (fresh) {
        if (branch_at.size() > limits.max_branches) {
          return fault(FaultKind::TooLarge, kHead + at, branch_at.size(), limits.max_branches);
        }
        open.emplace_back(known->second, branch);
      }
      out.ways_on_.push_back(known->second);
    }
    return true;
  }

  Done branch(std::uint32_t which, std::uint64_t at) {
    if (out.branches_.size() <= which) out.branches_.resize(branch_at.size());
    Talk::Branch read;
    const std::uint64_t to = u64(b, at);
    if (to != kNowhere) {
      if (const auto state = state_at.find(to); state != state_at.end()) {
        read.to = state->second;
      } else {
        ++out.amiss_, out.differs_ |= 1u << (Talk::kMayDiffer - 1);
      }
    }
    if (auto right = calls(at + 8, read.calls); !right) return right;
    if (auto right = branches(at + 24, read.within); !right) return right;
    if (auto right = bytes(at + 40, read.words); !right) return right;
    out.branches_[which] = read;
    return true;
  }

  // Behind a machine's states stands one more: the one it begins with again, with a list of its branches of its own. Its
  // place is told only by the last state's end, so what stands there counts only when it is such a copy.
  [[nodiscard]] bool copy_behind(const Talk::Machine& m, std::uint64_t begins, std::uint64_t behind) {
    if (state_at.contains(behind) || !fits(b, behind, 1, kBytes[kState])) return false;
    for (std::uint64_t i = 24; i < kBytes[kState]; ++i) {  // the same calls
      if (b[static_cast<std::size_t>(begins + i)] != b[static_cast<std::size_t>(behind + i)]) return false;
    }
    const Talk::Range its = out.states_[m.begins].branches;
    const std::uint64_t place = u64(b, behind + 8), count = u64(b, behind + 16);
    if (count != its.count || (count != 0 && !fits(b, place, count, kPlace))) return false;
    for (std::uint32_t i = 0; i < its.count; ++i) {
      const auto branch = branch_at.find(u64(b, place + i * kPlace));
      if (branch == branch_at.end() || branch->second != out.ways_on_[its.first + i]) return false;
    }
    return true;
  }

  Done machines(std::uint64_t at, std::uint64_t count) {
    std::vector<std::uint64_t> states;  // their places
    for (std::uint64_t i = 0; i < count; ++i) {
      const std::uint64_t machine = at + i * kBytes[kMachine];
      if (auto right = holds(machine + 8, kBytes[kState], states.size(), limits.max_states); !right) return right;
      const std::uint64_t place = u64(b, machine + 8), many = u64(b, machine + 16);
      Talk::Machine m;
      m.number = static_cast<std::int64_t>(u64(b, machine));
      m.states = {static_cast<std::uint32_t>(states.size()), static_cast<std::uint32_t>(many)};
      for (std::uint64_t s = 0; s < many; ++s) {
        // no two machines share a state
        if (!state_at.emplace(place + s * kBytes[kState], static_cast<std::uint32_t>(states.size())).second) {
          return fault(FaultKind::Malformed, kHead + machine + 8, place, b.size());
        }
        states.push_back(place + s * kBytes[kState]);
      }
      if (many != 0) {
        const auto first = state_at.find(u64(b, machine + 24));
        if (first == state_at.end() || first->second < m.states.first) {
          return fault(FaultKind::Malformed, kHead + machine + 24, u64(b, machine + 24), b.size());
        }
        m.begins = first->second;
      }
      out.machines_.push_back(m);
    }
    for (const std::uint64_t s : states) {
      Talk::State state;
      if (auto right = branches(s + 8, state.branches); !right) return right;
      if (auto right = calls(s + 24, state.begins); !right) return right;
      if (auto right = calls(s + 40, state.ends); !right) return right;
      if (auto right = calls(s + 56, state.lasts); !right) return right;
      out.states_.push_back(state);
    }
    for (const Talk::Machine& m : out.machines_) {
      if (m.states.count == 0) continue;
      const std::uint64_t last = states[m.states.first + m.states.count - 1];
      if (!copy_behind(m, states[m.begins], last + kBytes[kState])) continue;
      ++out.copies_, copied_ways += out.states_[m.begins].branches.count;
    }
    while (!open.empty()) {
      const auto [which, place] = open.back();
      open.pop_back();
      if (auto right = branch(which, place); !right) return right;
    }
    return true;
  }
};

bool looks_like_talk(Bytes file) noexcept { return little::begins(file, "fsSL") || little::begins(file, "fSSL"); }

std::vector<std::uint32_t> talk_head(Bytes file) {
  std::vector<std::uint32_t> out;
  if (!looks_like_talk(file) || file.size() < kHead) return out;
  for (std::uint64_t at = 0; at < kHead; at += 4) out.push_back(u32(file, at));
  return out;
}

proto::Expected<Talk, Fault> Talk::open(Bytes file, const TalkLimits& limits) {
  if (file.size() < kHead || !looks_like_talk(file)) return fault(FaultKind::Malformed, 0, file.size(), kHead);
  if (!little::begins(file, "fsSL")) return fault(FaultKind::Unsupported, 0, u32(file, 0), 0);
  for (std::size_t kind = 0; kind < kKinds; ++kind) {
    if (u32(file, pair_at(kind)) != kBytes[kind]) {
      return fault(FaultKind::Unsupported, pair_at(kind), u32(file, pair_at(kind)), kBytes[kind]);
    }
  }
  TalkReader read{file.subspan(static_cast<std::size_t>(kHead)), limits, {}, {}, {}, {}, 0};
  if (read.b.size() < kBytes[kInner]) return fault(FaultKind::Malformed, kHead, file.size(), kHead + kBytes[kInner]);
  if (auto right = read.holds(kMachinesAt, kBytes[kMachine], 0, limits.max_machines); !right) {
    return proto::Unexpected{right.error()};
  }
  const std::uint64_t many = u64(read.b, kMachinesAt + 8);
  if (auto right = read.machines(u64(read.b, kMachinesAt), many); !right) return proto::Unexpected{right.error()};

  Talk& out = read.out;
  out.version_ = u32(file, 8);
  auto as_known = [&, bit = 0u](bool right) mutable {
    out.amiss_ += right ? 0 : 1;
    out.differs_ |= (right ? 0u : 1u) << bit++;
  };
  as_known(u32(file, 4) == 1 && u32(file, 0x0c) == out.version_ && u32(file, 0x10) == 0x54 &&
           u32(file, 0x18) == kKinds);
  as_known(u32(file, 0x14) <= read.b.size());
  as_known(u32(file, pair_at(kInner) + 4) == 1);
  as_known(u32(file, pair_at(kMachine) + 4) == many);
  as_known(u32(file, pair_at(kState) + 4) == out.states_.size() + out.copies_);
  as_known(u32(file, pair_at(kBranch) + 4) == out.branches_.size());
  as_known(u32(file, pair_at(kCall) + 4) == out.calls_.size());
  as_known(u32(file, pair_at(kNumber) + 4) == out.numbers_.size());
  as_known(u32(file, 0x50) == out.ways_on_.size() + read.copied_ways);
  return std::move(out);
}

}  // namespace en::dk
