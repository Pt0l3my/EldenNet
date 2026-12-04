// Speaking up: the motive (speak.hpp; MEM §12.14).
#include "en/core/speak.hpp"

namespace en::core {

std::optional<std::int64_t> fold_trusted(const BeckonInput& in) noexcept {
  std::optional<std::int64_t> t_s;
  if (in.stage_pt) {
    t_s = in.stage_pt;  // a StageChanged recorded live: the knowledge subscriber makes none before the first frame
  } else if (in.base && in.frame_pt && in.frame_at_start) {
    t_s = in.frame_pt;
  }
  if (!t_s) return std::nullopt;
  if (in.forgot_pt && *in.forgot_pt >= *t_s - kTalkSettleMs) return std::nullopt;
  return t_s;
}

std::optional<Beckon> beckons(const BeckonInput& in) {
  if (!in.have_frame || in.beckon.empty() || in.conscious != Conscious::Awake) return std::nullopt;
  const std::optional<std::int64_t> t_s = fold_trusted(in);
  const bool by_flag = in.talked && *in.talked != Tri::F;  // U counts as talked
  const bool by_fold = t_s && in.talk_end_pt && *in.talk_end_pt >= *t_s - kTalkSettleMs;
  const bool unseen = !in.talked && !t_s;  // talks before the record are unseen
  if (by_flag || by_fold || unseen) return std::nullopt;
  return Beckon{std::string(in.stage), std::string(in.beckon)};
}

}  // namespace en::core
