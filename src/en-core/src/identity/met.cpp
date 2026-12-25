// Whom the Tarnished has met (met.hpp).
#include "en/core/met.hpp"

#include <algorithm>

namespace en::core {

bool MeetWatch::stayed(proto::ChrHandle h, Mono now) {
  auto it = std::find_if(near_.begin(), near_.end(), [&](const Near& n) { return n.handle == h; });
  if (it == near_.end()) {
    if (near_.size() < kMax) near_.push_back(Near{h, now, now});
    return false;
  }
  it->last = now;
  return now - it->since >= kStayMs;
}

void MeetWatch::swept(Mono now) {
  std::erase_if(near_, [&](const Near& n) { return n.last != now; });
}

}  // namespace en::core
