// A fighter's line as the fight goes (fight_lines.hpp; NPC §9.5, O262).
#include "en/core/fight_lines.hpp"

#include <array>

namespace en::core {

namespace {

// Of sixteen, by moment: cries, short sentences, threats, calls to its own, questions.
using Share = std::array<std::uint8_t, 5>;

constexpr Share share_of(Reaction r) noexcept {
  switch (r) {
    case Reaction::StruckHard:
    case Reaction::LowHp: return {6, 5, 3, 1, 1};
    case Reaction::AllyFell: return {3, 6, 3, 3, 1};
    case Reaction::Engaged: return {2, 4, 5, 3, 2};
    case Reaction::FoeFled:
    case Reaction::FoeHealed: return {1, 5, 7, 0, 3};
    default: return {3, 7, 5, 0, 1};
  }
}

}  // namespace

const char* to_string(FightShape v) noexcept {
  switch (v) {
    case FightShape::Cry: return "cry";
    case FightShape::Short: return "short";
    case FightShape::Threat: return "threat";
    case FightShape::Call: return "call";
    case FightShape::Ask: return "ask";
  }
  return "short";
}

FightShape fight_shape(Reaction moment, std::size_t mates, LineRng& rng) noexcept {
  const Share share = share_of(moment);
  std::size_t at = rng.below(16);
  for (std::size_t i = 0; i < share.size(); ++i) {
    if (at < share[i]) {
      const auto shape = static_cast<FightShape>(i);
      return shape == FightShape::Call && mates == 0 ? FightShape::Short : shape;
    }
    at -= share[i];
  }
  return FightShape::Short;
}

proto::Expected<std::vector<proto::Message>, std::string> fight_messages(std::span<const ContentFile> files,
                                                                        const FightAsk& ask) {
  const nlohmann::json one = {{"shape", to_string(ask.shape)},
                              {"may_name", ask.may_name},
                              {"struck_first", word(ask.struck_first)},
                              {"state", ask.moment.state},
                              {"near", ask.moment.mates},
                              {"just_now", ask.moment.just_now},
                              {"ring", ask.moment.ring}};
  PoolPromptInput in;
  in.card = ask.card;
  in.variant = ask.variant;
  in.persona = ask.persona;
  in.key = ask.key;
  in.recent = ask.said;
  in.one = &one;
  return pool_messages(files, in);
}

}  // namespace en::core
