#include "en/core/taken_pace.hpp"

#include <algorithm>

namespace en::core {

std::optional<std::uint32_t> TakenPace::given(std::uint32_t line) const {
  const auto at = std::find_if(given_.begin(), given_.end(), [&](const Hush& h) { return h.line == line; });
  return at == given_.end() ? std::nullopt : std::optional(at->ms);
}

bool TakenPace::look(std::uint32_t line, Mono now) {
  if (line == line_) return false;
  const bool hurried = stands_ && now - since_ + kSoonerMs < static_cast<Mono>(*stands_);
  line_ = line;
  since_ = now;
  stands_ = line != 0 ? given(line) : std::nullopt;
  if (line != 0) begun_.push_back(line);
  return hurried;
}

std::vector<Hush> TakenPace::plan(std::span<const Passage> passages, std::span<const std::uint32_t> lengths_ms,
                                  Mono now) {
  std::vector<Hush> out;
  if (!lengths_ms.empty()) {
    const auto [least, most] = std::minmax_element(lengths_ms.begin(), lengths_ms.end());
    const std::int64_t brief = *least, extra = std::int64_t{*most} - brief;
    // How much of ours the game's lines so far leave uncovered; below 0, they stand longer. (Mono has no sign.)
    std::int64_t open = 0;
    for (const Passage& p : passages) {
      open += static_cast<std::int64_t>(p.ours_ms);
      std::vector<std::size_t> ahead;  // places in `out`, of those that haven't begun
      for (const std::uint32_t line : p.lines) {
        const bool begun = std::find(begun_.begin(), begun_.end(), line) != begun_.end();
        if (line == line_ && stands_) {
          open -= std::max<std::int64_t>(std::int64_t{*stands_} - static_cast<std::int64_t>(now - since_), 0);
        }
        if (!begun) {
          ahead.push_back(out.size());
          open -= brief;
        }
        out.push_back(Hush{line, begun ? given(line).value_or(*least) : *least});
      }
      for (auto at = ahead.rbegin(); at != ahead.rend() && open > 0 && extra > 0; ++at) {
        out[*at].ms = *most;
        open -= extra;
      }
    }
  }
  given_ = out;
  return out;
}

void TakenPace::clear() { *this = {}; }

}  // namespace en::core
