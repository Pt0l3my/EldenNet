#include "en/dk/script.hpp"

#include <algorithm>
#include <numeric>

#include "little.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::fits;
using little::u32;
using little::u64;
using little::u8;

constexpr std::uint64_t kHeaderBytes = 0x90, kTablesAt = 0x10;
constexpr std::uint64_t kEventBytes = 0x30, kStepBytes = 0x20, kPutBytes = 0x20;
// The header's pairs of a count and a place, by their turn.
enum Table : std::uint32_t { kEvents = 0, kSteps = 1, kPuts = 4, kNumbers = 6 };

struct Place {
  std::uint64_t count = 0, at = 0;
};
Place table(Bytes b, Table which) noexcept {
  const std::uint64_t at = kTablesAt + std::uint64_t{which} * 16;
  return {u64(b, at), u64(b, at + 8)};
}

proto::Unexpected<Fault> fault(FaultKind kind, std::uint64_t at, std::uint64_t value, std::uint64_t bound) {
  return proto::Unexpected{Fault{kind, at, value, bound}};
}

// A part of a table, named by a count and by bytes from the table's beginning.
struct Part {
  std::uint32_t first = 0, count = 0;
  bool right = false;
};
Part part(std::uint64_t count, std::uint64_t bytes, std::uint64_t each, std::uint64_t all) noexcept {
  if (count == 0) return {0, 0, true};  // the place of nothing is anywhere
  const std::uint64_t first = bytes / each;
  if (bytes % each != 0 || first > all || count > all - first) return {};
  return {static_cast<std::uint32_t>(first), static_cast<std::uint32_t>(count), true};
}

}  // namespace

bool looks_like_script(Bytes file) noexcept { return little::begins(file, std::string_view("EVD\0", 4)); }

std::vector<std::uint64_t> script_header(Bytes file) {
  std::vector<std::uint64_t> out;
  if (!looks_like_script(file) || file.size() < kHeaderBytes) return out;
  for (std::uint64_t at = kTablesAt; at < kHeaderBytes; at += 8) out.push_back(u64(file, at));
  return out;
}

proto::Expected<Script, Fault> Script::open(Bytes b, const ScriptLimits& limits) {
  if (b.size() < kHeaderBytes || !looks_like_script(b)) return fault(FaultKind::Malformed, 0, b.size(), kHeaderBytes);
  if (u8(b, 4) != 0) return fault(FaultKind::Unsupported, 4, u8(b, 4), 0);
  if (u8(b, 5) != 0xff) return fault(FaultKind::Unsupported, 5, u8(b, 5), 0xff);
  if (u32(b, 0x0c) > b.size()) return fault(FaultKind::Malformed, 0x0c, u32(b, 0x0c), b.size());
  const Place events = table(b, kEvents), steps = table(b, kSteps), puts = table(b, kPuts), numbers = table(b, kNumbers);
  struct Bound {
    Place place;
    Table which;
    std::uint64_t each, most;
  };
  for (const Bound& t : {Bound{events, kEvents, kEventBytes, limits.max_events},
                         Bound{steps, kSteps, kStepBytes, limits.max_steps},
                         Bound{puts, kPuts, kPutBytes, limits.max_puts}}) {
    const std::uint64_t at = kTablesAt + std::uint64_t{t.which} * 16;
    if (t.place.count > t.most) return fault(FaultKind::TooLarge, at, t.place.count, t.most);
    if (!fits(b, t.place.at, t.place.count, t.each)) return fault(FaultKind::Malformed, at + 8, t.place.at, b.size());
  }
  if (!fits(b, numbers.at, numbers.count)) {
    return fault(FaultKind::Malformed, kTablesAt + std::uint64_t{kNumbers} * 16, numbers.at, b.size());
  }
  const Bytes all = b.subspan(static_cast<std::size_t>(numbers.at), static_cast<std::size_t>(numbers.count));

  Script out;
  out.version_ = u32(b, 8);
  out.amiss_ += events.at == kHeaderBytes ? 0 : 1;
  out.amiss_ += steps.at == events.at + events.count * kEventBytes ? 0 : 1;

  out.steps_.reserve(static_cast<std::size_t>(steps.count));
  for (std::uint64_t i = 0; i < steps.count; ++i) {
    const std::uint64_t at = steps.at + i * kStepBytes, bytes = u64(b, at + 8);
    // The upper half of the place's eight bytes isn't read: a step without numbers may have any place at all.
    const std::uint64_t place = u32(b, at + 16);
    if (bytes != 0 && !fits(all, place, bytes)) return fault(FaultKind::Malformed, at + 16, place, numbers.count);
    out.steps_.push_back({u32(b, at), u32(b, at + 4),
                          bytes == 0 ? Bytes{} : all.subspan(static_cast<std::size_t>(place), static_cast<std::size_t>(bytes))});
  }
  out.puts_.reserve(static_cast<std::size_t>(puts.count));
  for (std::uint64_t i = 0; i < puts.count; ++i) {
    const std::uint64_t at = puts.at + i * kPutBytes, step = u64(b, at), to = u64(b, at + 8), from = u64(b, at + 16);
    const std::uint32_t bytes = u32(b, at + 24);
    for (const std::uint64_t v : {step, to, from}) {
      if (v > limits.max_steps) return fault(FaultKind::Malformed, at, v, limits.max_steps);
    }
    out.puts_.push_back({static_cast<std::uint32_t>(step), static_cast<std::uint32_t>(to),
                         static_cast<std::uint32_t>(from), bytes});
  }
  out.events_.reserve(static_cast<std::size_t>(events.count));
  std::uint32_t next_step = 0, next_put = 0;
  std::uint64_t all_steps = 0, all_puts = 0;  // no two events share any, so a file can't make its reader go round
  for (std::uint64_t i = 0; i < events.count; ++i) {
    const std::uint64_t at = events.at + i * kEventBytes, number = u64(b, at);
    if (number > 0xffff'ffff) return fault(FaultKind::Malformed, at, number, 0xffff'ffff);
    const Part its_steps = part(u64(b, at + 8), u64(b, at + 16), kStepBytes, steps.count);
    if (!its_steps.right) return fault(FaultKind::Malformed, at + 8, u64(b, at + 8), steps.count);
    const Part its_puts = part(u64(b, at + 24), u64(b, at + 32), kPutBytes, puts.count);
    if (!its_puts.right) return fault(FaultKind::Malformed, at + 24, u64(b, at + 24), puts.count);
    all_steps += its_steps.count, all_puts += its_puts.count;
    if (all_steps > steps.count) return fault(FaultKind::Malformed, at + 8, all_steps, steps.count);
    if (all_puts > puts.count) return fault(FaultKind::Malformed, at + 24, all_puts, puts.count);
    const Event e{static_cast<std::uint32_t>(number), its_steps.first, its_steps.count, its_puts.first, its_puts.count};
    for (const Put& p : out.puts_of(e)) {
      if (p.step >= e.steps || !fits(out.steps_[e.first_step + p.step].numbers, p.to, p.bytes)) {
        return fault(FaultKind::Malformed, at + 32, p.step, e.steps);
      }
    }
    out.amiss_ += e.steps != 0 && e.first_step != next_step ? 1 : 0;
    out.amiss_ += e.puts != 0 && e.first_put != next_put ? 1 : 0;
    if (e.steps != 0) next_step = e.first_step + e.steps;
    if (e.puts != 0) next_put = e.first_put + e.puts;
    out.events_.push_back(e);
  }
  out.amiss_ += next_step == steps.count ? 0 : 1;
  out.amiss_ += next_put == puts.count ? 0 : 1;
  out.by_number_.resize(out.events_.size());
  std::iota(out.by_number_.begin(), out.by_number_.end(), 0u);
  std::stable_sort(out.by_number_.begin(), out.by_number_.end(), [&](std::uint32_t x, std::uint32_t y) {
    return out.events_[x].number < out.events_[y].number;
  });
  return out;
}

const Script::Event* Script::find(std::uint32_t number) const noexcept {
  const auto at = std::lower_bound(by_number_.begin(), by_number_.end(), number,
                                   [&](std::uint32_t place, std::uint32_t n) { return events_[place].number < n; });
  return at == by_number_.end() || events_[*at].number != number ? nullptr : &events_[*at];
}

}  // namespace en::dk
