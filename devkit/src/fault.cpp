#include "en/dk/fault.hpp"

namespace en::dk {

const char* to_string(FaultKind kind) noexcept {
  switch (kind) {
    case FaultKind::NotFound: return "not_found";
    case FaultKind::Busy: return "busy";
    case FaultKind::Io: return "io";
    case FaultKind::Malformed: return "malformed";
    case FaultKind::Damaged: return "damaged";
    case FaultKind::TooLarge: return "too_large";
    case FaultKind::Unsupported: return "unsupported";
    case FaultKind::NoKey: return "no_key";
    case FaultKind::NoOodle: return "no_oodle";
    case FaultKind::Stopped: return "stopped";
  }
  return "malformed";
}

std::string describe(const Fault& fault) {
  std::string s = to_string(fault.kind);
  s += " (at " + std::to_string(fault.at) + ": " + std::to_string(fault.value);
  if (fault.bound != 0) s += " against " + std::to_string(fault.bound);
  return s + ")";
}

}  // namespace en::dk
