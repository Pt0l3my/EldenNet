#include "en/dk/characters.hpp"

#include "en/dk/paths.hpp"

namespace en::dk {

proto::Expected<std::vector<std::uint16_t>, Fault> characters_with_model(const GameFiles& files) {
  std::vector<std::uint16_t> out;
  for (std::uint16_t n = 0; n < 10'000; ++n) {
    const auto there = files.find(character_model_path(n));
    if (there) {
      out.push_back(n);
    } else if (there.error().kind != FaultKind::NotFound) {
      return proto::Unexpected{there.error()};
    }
  }
  return out;
}

}  // namespace en::dk
