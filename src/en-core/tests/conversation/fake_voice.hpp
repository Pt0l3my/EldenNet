#pragma once
// A voice made up for the tests: how long a sentence takes to make and to say is the case's, on the case's own clock.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "en/core/voiced.hpp"

namespace en::core::test {

// A voice: each sentence is made in `make_ms` and said in `ms_a_letter` for each of its letters.
struct Voice {
  Mono make_ms = 200;
  std::uint32_t ms_a_letter = 60;
  bool fails = false;
  struct Line {
    std::string text;
    proto::SpeechId voice = 0;
    Mono asked = 0;
    std::optional<Mono> plays;
    std::uint32_t length = 0;
    bool dropped = false;
  };
  std::map<proto::SpeechId, Line> lines;
  std::vector<std::string> made, played, who;
  Mono free_at = 0;  // the end of what sounds
  int stops = 0, forgotten = 0;
  int unasked = 0;         // sentences of somebody's own accord
  bool cut_short = false;  // a voice was forgotten while it sounded

  void take(const std::vector<proto::SpeechOrder>& orders, Mono now) {
    for (const proto::SpeechOrder& o : orders) {
      switch (o.what) {
        case proto::SpeechOrder::What::Make:
          who.push_back(o.persona);
          made.push_back(o.text);
          unasked += o.unasked ? 1 : 0;
          lines[o.id] = Line{o.text, o.voice, now, {}, static_cast<std::uint32_t>(solid(o.text)) * ms_a_letter};
          break;
        case proto::SpeechOrder::What::Play: {
          Line& l = lines.at(o.id);
          CHECK(state(o.id, now).at == proto::SpeechState::At::Ready);
          l.plays = std::max(now, free_at);
          free_at = *l.plays + l.length;
          played.push_back(l.text);
          break;
        }
        case proto::SpeechOrder::What::Drop:
          lines.at(o.id).dropped = true;
          break;
        case proto::SpeechOrder::What::Stop:
          ++stops;
          free_at = now;
          for (auto& [id, l] : lines) {
            if (l.plays && now < *l.plays + l.length) l.plays.reset();
          }
          break;
        case proto::SpeechOrder::What::Forget:
          ++forgotten;
          if (now < free_at) cut_short = true;
          free_at = std::min(now, free_at);
          std::erase_if(lines, [&](const auto& l) { return l.second.voice == o.voice; });
          break;
      }
    }
  }
  proto::SpeechState state(proto::SpeechId id, Mono now) const {
    const Line& l = lines.at(id);
    proto::SpeechState s;
    s.id = id;
    if (fails) {
      s.at = proto::SpeechState::At::Failed;
    } else if (now < l.asked + make_ms) {
      s.at = proto::SpeechState::At::Making;
    } else {
      s.at = proto::SpeechState::At::Ready;
      s.length_ms = l.length;
      if (l.plays && now >= *l.plays) {
        s.heard_ms = static_cast<std::uint32_t>(std::min<Mono>(now - *l.plays, l.length));
        s.at = s.heard_ms >= l.length ? proto::SpeechState::At::Done : proto::SpeechState::At::Playing;
      }
    }
    return s;
  }
  std::vector<proto::SpeechState> states(Mono now) const {
    std::vector<proto::SpeechState> out;
    for (const auto& [id, l] : lines) {
      if (!l.dropped) out.push_back(state(id, now));
    }
    return out;
  }
};

}  // namespace en::core::test
