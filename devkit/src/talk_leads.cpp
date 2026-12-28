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
  // 14 stands beside 19, 26 and 27 in the 352 scripts that ask for the key, each held against 0; 9 and 203, held against 1,
  // are in the frame that 319 and 320 share.
  for (const std::int64_t question : {0, 9, 14, 19, 26, 27, 52, 60, 203, 205, 228, 229}) {
    out.answers.push_back({question, 0});
  }
  // How long, in seconds and in the game's own steps, of which LIKELY 30 make a second.
  out.clocks = {{103, 1}, {102, 30}};
  for (const TalkAnswer& a : out.answers) out.passing.push_back(a.question);
  for (const TalkClock& c : out.clocks) out.passing.push_back(c.question);
  // This one stands in 320 of 365 scripts, and so LIKELY belongs to the frame that all of them share.
  out.passing.push_back(202);
  // Of the calls with two numbers, those that in no script were small, a flag, or a text's or a line's. 22, in 71 scripts, is
  // LIKELY for buying and 46, in 43, for selling; each of the others is in 1 to 6.
  out.opens = {22, 46, 111, 142, 143, 144, 148};
  out.common = {62, 80, 119, 120, 138, 139};  // in 302 to 360 scripts
  return out;
}

}  // namespace en::dk
