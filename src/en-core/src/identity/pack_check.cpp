// The identity pack's check (pack_check.hpp; NPC §2.6).
#include "en/core/pack_check.hpp"

namespace en::core {

PackCheck check_pack(std::span<const CheckedRow> rows, const NpcNames& names) {
  PackCheck c;
  if (rows.empty() || !names.readable()) return c;
  bool any = false;
  for (const CheckedRow& r : rows) {
    switch (names.known(r.param)) {
      case NpcNames::Known::Waiting: c.held.push_back(r.param); continue;
      case NpcNames::Known::NoAnswer: continue;
      case NpcNames::Known::Missing:
      case NpcNames::Known::Read: break;
    }
    any = true;
    const bool misses = names.name_id_of(r.param) != r.expect_name_id;
    if (misses && r.own) {
      c.own_refused.push_back(r);
    } else if (misses) {
      c.refused.push_back(r.param);
    }
    if (r.character) continue;
    ++c.checked;
    if (misses) ++c.missed;
  }
  if (!c.held.empty()) {
    c.state = PackCheck::State::Checking;
  } else if (c.checked >= PackCheck::kMinChecked &&
             static_cast<double>(c.missed) > PackCheck::kMaxMissed * static_cast<double>(c.checked)) {
    c.state = PackCheck::State::Failed;
  } else if (any) {
    c.state = PackCheck::State::Ok;
  }
  return c;
}

std::string_view to_string(PackCheck::State s) noexcept {
  switch (s) {
    case PackCheck::State::Unchecked: return "unchecked";
    case PackCheck::State::Checking: return "checking";
    case PackCheck::State::Ok: return "ok";
    case PackCheck::State::Failed: return "failed";
  }
  return "";
}

}  // namespace en::core
