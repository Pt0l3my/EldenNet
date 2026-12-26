// The own-initiative task block's data (unasked.hpp; NPC §7.8, §4.6).
#include "en/core/unasked.hpp"

#include <algorithm>

#include "en/augur/rules.hpp"  // fnv1a64

namespace en::core {

const char* to_string(OwnMotive m) noexcept {
  switch (m) {
    case OwnMotive::StageTalk:
      return "stage_talk";
    case OwnMotive::GreetPlayer:
      return "greet_player";
    case OwnMotive::Autonomy:
      return "autonomy";
    case OwnMotive::Answer:
      return "answer";
    case OwnMotive::GreetNpc:
      return "greet_npc";
    case OwnMotive::SawKill:
      return "saw_kill";
    case OwnMotive::SawVictory:
      return "saw_victory";
    case OwnMotive::NewLand:
      return "new_land";
    case OwnMotive::TalkEnded:
      return "talk_ended";
    case OwnMotive::Visit:
      return "visit";
  }
  return "stage_talk";
}

std::string motive_line(OwnMotive m, std::string_view beckon, std::string_view subject, std::string_view speaker,
                        bool afar) {
  switch (m) {
    case OwnMotive::GreetPlayer:
      return afar ? "The Tarnished has just come into view, some way off." : "The Tarnished has just come near.";
    case OwnMotive::StageTalk:
      return std::string(afar ? "The Tarnished is in view, some way off" : "The Tarnished is near") +
             ", and there is a matter you would speak of with them: " + std::string(beckon) + ".";
    case OwnMotive::Autonomy:
      if (subject.empty()) return "A moment passes.";
      return "A moment passes, and your thoughts may turn to " + std::string(subject) + ".";
    case OwnMotive::Answer:
    case OwnMotive::GreetNpc: {
      std::string who(speaker.empty() ? std::string_view("Someone") : speaker);
      if (who[0] >= 'a' && who[0] <= 'z') who[0] = static_cast<char>(who[0] - 'a' + 'A');
      return who + (m == OwnMotive::Answer ? " has just said something you heard." : " is near you.");
    }
    case OwnMotive::SawKill:
    case OwnMotive::SawVictory:
      return "Something has just happened near you, and you may remark on it.";
    case OwnMotive::NewLand:
      return speaker.empty() ? "You have come with the Tarnished into a land new to this journey, and you may remark on it."
                             : "You have come with the Tarnished into a land new to this journey: " + std::string(speaker) +
                                   ". You may remark on it.";
    case OwnMotive::TalkEnded:  // its last lines stand in block 9 (core_own.cpp), or the moment is none
      return "The Tarnished's talk with " + std::string(speaker.empty() ? std::string_view("someone") : speaker) +
             " has just ended. You heard it, and you may remark on it.";
    case OwnMotive::Visit:  // the profile's own words for what brought it (content.hpp's VisitMoment)
      return std::string(speaker);
  }
  return {};
}

std::string late_fall_line(std::string_view foe) {
  return "Since you last stood beside the Tarnished they have brought down a great foe" +
         (foe.empty() ? std::string() : ", " + std::string(foe)) + ". You may remark on it.";
}

std::string late_land_line(std::string_view land) {
  return "Since you last stood beside the Tarnished they have come into a land new to this journey" +
         (land.empty() ? std::string() : ", " + std::string(land)) + ". You may remark on it.";
}

UnaskedTask unasked_task(OwnMotive m, std::string_view beckon, std::string_view subject,
                         std::uint32_t reply_words_max, std::string_view speaker, std::string_view to, bool afar) {
  UnaskedTask t;
  t.motive = to_string(m);
  t.about = m == OwnMotive::StageTalk  ? beckon
            : m == OwnMotive::Autonomy ? subject
            : m == OwnMotive::Visit    ? std::string_view()  // its line says it all
                                       : speaker;
  t.motive_line = motive_line(m, beckon, subject, speaker, afar);
  if (m == OwnMotive::Answer || m == OwnMotive::GreetNpc || m == OwnMotive::SawKill || m == OwnMotive::SawVictory) {
    const std::string_view whom = to.empty() ? speaker : to;
    t.to_whom = whom.empty() ? std::string() : " to " + std::string(whom);
  } else {
    t.to_whom = m != OwnMotive::Autonomy ? std::string(" to the Tarnished")
                : to.empty()             ? std::string()
                                         : " to " + std::string(to);
  }
  t.words = std::min(kUnaskedWordsMax, reply_words_max);
  return t;
}

std::optional<std::string_view> seed_key(OwnMotive m) noexcept {
  switch (m) {
    case OwnMotive::GreetPlayer:
      return std::string_view("greet");
    case OwnMotive::StageTalk:
      return std::string_view("beckon");
    case OwnMotive::Autonomy:
    case OwnMotive::Answer:
    case OwnMotive::GreetNpc:
    case OwnMotive::SawKill:
    case OwnMotive::SawVictory:
    case OwnMotive::NewLand:
    case OwnMotive::TalkEnded:
    case OwnMotive::Visit:
      return std::nullopt;
  }
  return std::nullopt;
}

std::optional<std::size_t> subject_index(std::size_t n, std::string_view persona, std::uint16_t journey,
                                         std::string_view profile_hash, std::uint64_t play_ms,
                                         std::uint64_t period_ms) noexcept {
  if (n == 0) return std::nullopt;
  const std::string key = std::string(persona) + "/" + std::to_string(journey);
  const std::uint64_t h = augur::fnv1a64(profile_hash, augur::fnv1a64(key));
  const std::uint64_t step = play_ms / std::max<std::uint64_t>(period_ms, 1);
  return static_cast<std::size_t>((h + step) % n);
}

}  // namespace en::core
