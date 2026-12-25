// The visits of a companion with no body (visits.hpp; O245).
#include "en/core/visits.hpp"

#include <algorithm>
#include <utility>

namespace en::core {

void VisitRun::moment(Moment m) {
  std::erase_if(moments_, [&](const Moment& x) { return x.on == m.on && x.is == m.is; });
  moments_.push_back(std::move(m));
}

void VisitRun::clear() noexcept {
  moments_.clear();
  here_.reset();
  since_.reset();
  again_ = 0;
}

void VisitRun::said(std::size_t persona, std::string line, const std::optional<proto::Clock>& clock, Mono at) {
  if (!visiting(persona) || here_->said) return;
  here_->said = at;
  here_->line = std::move(line);
  here_->clock = clock;
  moments_.clear();  // what else has just happened is past with it
}

bool VisitRun::may(const In& in, std::size_t persona) const {
  if (!in.on || in.cast == nullptr || persona >= in.cast->size()) return false;
  const Persona& p = in.cast->persona(persona);
  if (!p.presence || !p.presence->visits || !in.let || !in.let(*p.presence)) return false;
  const std::size_t stage = in.stage_of(persona);
  if (!p.presence->visits->at(p, stage)) return false;
  if (in.unread) {
    for (const std::size_t i : in.unread(persona)) {
      if (i > stage && !p.presence->visits->at(p, i) && !p.presence->at(p, i)) return false;
    }
  }
  const std::vector<std::string>& out_of = p.presence->visits->not_in;
  // A region that is not read may be one she never comes to.
  if (!out_of.empty() && (in.region.empty() || std::find(out_of.begin(), out_of.end(), in.region) != out_of.end())) {
    return false;
  }
  return (!in.bodied || !in.bodied(persona)) && (!in.wronged || !in.wronged(persona));
}

void VisitRun::step(const In& in) {
  if (!since_ || in.play < *since_) {  // the first step, or an older save of the same run
    since_ = in.play;
    again_ = 0;
  }
  std::erase_if(moments_, [&](const Moment& m) { return in.now >= m.at + VisitTimes::kMomentMs; });
  if (here_) {
    const bool with_her = in.talking && *in.talking == here_->persona;
    if (with_her) here_->talked = true;
    bool over = !may(in, here_->persona);
    if (!here_->said) {
      over = over || in.fight || in.other || in.talking.has_value() || in.now >= here_->came + VisitTimes::kComeMs;
      if (over) again_ = in.play + in.period_ms;
    } else if (!with_her) {  // a talk with her ends by its own rules, and the visit with it
      over = over || here_->talked || in.fight || in.other || in.talking.has_value() ||
             in.now >= *here_->said + VisitTimes::kStayMs;
    }
    if (over) here_.reset();
    return;
  }
  if (!in.calm || in.cast == nullptr || in.play < again_) return;
  for (std::size_t i = 0; i < in.cast->size(); ++i) {
    if (!may(in, i)) continue;
    // Assigned, not chosen by `?:`: GCC at -O1 (the check's own tree) warns of the empty one's number otherwise.
    std::optional<PlayMs> last;
    if (in.last) last = in.last(i);
    for (const VisitMoment& v : in.cast->persona(i).presence->visits->moments) {
      std::string land;
      if (v.on == VisitMoment::On::Quiet) {
        if (in.play < std::max(last.value_or(0), *since_) + VisitTimes::kQuiet * in.period_ms) continue;
      } else {
        if (last && in.play < *last + VisitTimes::kGap * in.period_ms) continue;
        const auto m = std::find_if(moments_.begin(), moments_.end(), [&](const Moment& x) {
          return x.on == v.on && (v.is.empty() || x.is == v.is);
        });
        if (m == moments_.end()) continue;
        land = m->land;
      }
      here_ = Here{};
      here_->persona = i;
      here_->words = visit_words(v, land);
      here_->came = in.now;
      return;
    }
  }
}

}  // namespace en::core
