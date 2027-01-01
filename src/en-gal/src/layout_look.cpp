// Which fields of the contract a focused job may ask EldenNet's reader for, and by what label (layout_look.hpp). The job
// files' reader asks it for the launcher and for the DLL alike; the readings are ErBackend::layout_look's.
#include <charconv>

#include "en/gal/layout_look.hpp"

namespace en::gal {

using roles::Cls;
using roles::Fld;
using roles::Kind;

LayoutRule layout_rule(Fld field) noexcept {
  const roles::FieldSpec& spec = roles::spec(field);
  switch (spec.kind) {
    case Kind::Int:
    case Kind::Ptr:
    case Kind::Bit:
    case Kind::F32: break;
    default: return {};
  }
  switch (spec.cls) {
    case Cls::Characters:
    case Cls::Character:
    case Cls::PlayerCharacter:
    case Cls::Parts:
    case Cls::Vitals:
    case Cls::Motion:
    case Cls::Reaction:
    case Cls::Grip:
    case Cls::GripNode:
    case Cls::Animation:
    case Cls::Speech:
    case Cls::Settings:
    case Cls::GameState:
    case Cls::FieldArea:
    case Cls::Session:
    case Cls::Hud:
    case Cls::HudLeads:
    case Cls::Menus:
    case Cls::Popup:
    case Cls::Windows:
    case Cls::Window:
    case Cls::WindowList:
    case Cls::WindowQuestion:
    case Cls::WindowGoods:
    case Cls::GoodsCells:
    case Cls::WindowKinds:
    case Cls::KindsRow:
    case Cls::AmountDesk:
    case Cls::AmountBox:
    case Cls::Amount:
    case Cls::Loading:
    case Cls::WorldClock:
    case Cls::Camera:
    case Cls::View:
    case Cls::Messages:
    case Cls::ParamStore:
    case Cls::TalkWorld:
    case Cls::TalkRecord:
    case Cls::SpeechA:
    case Cls::SpeechB: return {1, false};
    case Cls::SaveData:
    case Cls::PlayerData:
    case Cls::Bag: return {1, true};
    case Cls::ItemId: return {64, true};
    case Cls::PlayerSlot: return {6, false};
    case Cls::BossBar: return {8, false};
    default: return {};
  }
}

std::optional<LayoutAsk> layout_ask(std::string_view text) noexcept {
  std::uint32_t element = 0;
  bool indexed = false;
  if (const std::size_t open = text.find('['); open != std::string_view::npos) {
    if (text.back() != ']') return std::nullopt;
    const std::string_view digits = text.substr(open + 1, text.size() - open - 2);
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), element);
    if (digits.empty() || (digits.size() > 1 && digits.front() == '0') || error != std::errc() ||
        end != digits.data() + digits.size()) {
      return std::nullopt;
    }
    indexed = true;
    text = text.substr(0, open);
  }
  const std::size_t dot = text.find('.');
  if (dot == std::string_view::npos) return std::nullopt;
  for (std::size_t i = 0; i < roles::kFldCount; ++i) {
    const auto field = static_cast<Fld>(i);
    const roles::FieldSpec& spec = roles::spec(field);
    if (spec.name != text.substr(dot + 1) || roles::label(spec.cls) != text.substr(0, dot)) continue;
    const LayoutRule rule = layout_rule(field);
    // A class in an array is asked by its element, any other without one.
    if (rule.elements == 0 || indexed != (rule.elements > 1) || element >= rule.elements) return std::nullopt;
    return LayoutAsk{field, element};
  }
  return std::nullopt;
}

std::string label(const LayoutAsk& ask) {
  const roles::FieldSpec& spec = roles::spec(ask.field);
  std::string out = std::string(roles::label(spec.cls)) + "." + std::string(spec.name);
  if (layout_rule(ask.field).elements > 1) out += "[" + std::to_string(ask.element) + "]";
  return out;
}

}  // namespace en::gal
