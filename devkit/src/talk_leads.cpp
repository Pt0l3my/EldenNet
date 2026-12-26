#include "en/dk/talk_leads.hpp"

#include "talk_calls.hpp"

namespace en::dk {

TalkNow talk_leads() {
  TalkNow out;
  out.says_bank = kTalkDoes, out.says_kind = 1, out.if_bank = 5;
  // The list of answers, in its two forms, and the box with a question of its own.
  out.choices = {{23, kTalkDoes, 19, 20, {}}, {23, kTalkDoes, 149, 20, {}}, {22, kTalkDoes, 17, 0, {1, 2}}};
  // Somebody stands near and does nothing: the one with the talk is alive, sound and struck by nobody, no line is being
  // said, and neither the box nor a list is open.
  out.answers = {{1, 1}, {3, 0}, {5, 0}, {6, 100}, {12, 0}, {kTalkKeyAsked, 0}, {57, 1}, {58, 0}, {59, 0}};
  // What else more than one of the game's scripts asks before the talk's key (0013 §20.9). What these ask isn't known, but
  // LIKELY that it isn't so for somebody idle: for 19 and 27 a script leaves its work when the answer turns 1, and waits for
  // the 0 to go back to it. An asker that knows better says so with its question.
  for (const std::int64_t question : {0, 19, 26, 27, 52, 60, 205, 228, 229}) out.answers.push_back({question, 0});
  // How long, in seconds and in the game's own steps, of which LIKELY 30 make a second.
  out.clocks = {{103, 1}, {102, 30}};
  return out;
}

}  // namespace en::dk
