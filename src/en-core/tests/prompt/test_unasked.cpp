// The own-initiative task block (unasked.hpp; NPC §7.8, §4.6): the motive lines, the task's addressee and length, the
// seed keys, the subjects' rotation, and lint W5 over the shipped content and over a task part that passes its cap.
#include <doctest.h>

#include <set>
#include <string>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/dialogue_prompt.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/unasked.hpp"

using namespace en;
using namespace en::core;

TEST_CASE(
    "the motive lines are ours and fixed; the task's addressee is code's, and n is 20, or the limit given below it") {
  CHECK(motive_line(OwnMotive::GreetPlayer, "", "") == "The Tarnished has just come near.");
  CHECK(motive_line(OwnMotive::GreetPlayer, "", "", "", true) == "The Tarnished has just come into view, some way off.");
  CHECK(motive_line(OwnMotive::StageTalk, "a word about the lamp", "", "", true) ==
        "The Tarnished is in view, some way off, and there is a matter you would speak of with them: a word about the lamp.");
  CHECK(motive_line(OwnMotive::StageTalk, "you would like a word about the lamp's oil", "") ==
        "The Tarnished is near, and there is a matter you would speak of with them: you would like a word about the "
        "lamp's oil.");
  CHECK(motive_line(OwnMotive::Autonomy, "", "the oil a lamp drinks") ==
        "A moment passes, and your thoughts may turn to the oil a lamp drinks.");
  CHECK(motive_line(OwnMotive::Autonomy, "", "") == "A moment passes.");
  const UnaskedTask greet = unasked_task(OwnMotive::GreetPlayer, "", "", 30);
  CHECK(greet.to_whom == " to the Tarnished");
  CHECK(greet.words == 20);
  CHECK(unasked_task(OwnMotive::StageTalk, "a word", "", 15).words == 15);
  CHECK(unasked_task(OwnMotive::Autonomy, "", "roads", 40).to_whom.empty());
  CHECK(seed_key(OwnMotive::GreetPlayer) == std::optional<std::string_view>("greet"));
  CHECK(seed_key(OwnMotive::StageTalk) == std::optional<std::string_view>("beckon"));
  CHECK_FALSE(seed_key(OwnMotive::Autonomy).has_value());
  CHECK(std::string(to_string(OwnMotive::StageTalk)) == "stage_talk");
  CHECK(std::string(to_string(OwnMotive::GreetPlayer)) == "greet_player");
  CHECK(std::string(to_string(OwnMotive::Autonomy)) == "autonomy");
  // A greeting to another persona (NPC §7.8: "{{ other }} is near you."), addressed to it, with no seed.
  CHECK(motive_line(OwnMotive::GreetNpc, "", "", "Warden") == "Warden is near you.");
  CHECK(motive_line(OwnMotive::Answer, "", "", "a warden") == "A warden has just said something you heard.");
  const UnaskedTask other = unasked_task(OwnMotive::GreetNpc, "", "", 30, "Warden", "Warden");
  CHECK(other.motive_line == "Warden is near you.");
  // What a prompt that words the motives itself reads: the motive by its name, and what its line names.
  CHECK(other.motive == "greet_npc");
  CHECK(other.about == "Warden");
  CHECK(unasked_task(OwnMotive::Autonomy, "a beckon", "a subject", 60).about == "a subject");
  CHECK(unasked_task(OwnMotive::StageTalk, "a beckon", "a subject", 60).about == "a beckon");
  CHECK(unasked_task(OwnMotive::GreetPlayer, "", "", 60).about.empty());
  CHECK(other.to_whom == " to Warden");
  CHECK_FALSE(seed_key(OwnMotive::GreetNpc).has_value());
  CHECK(std::string(to_string(OwnMotive::GreetNpc)) == "greet_npc");
  // The two of a companion who travels with the Tarnished with no body (O242): to the Tarnished, and with no seed.
  CHECK(motive_line(OwnMotive::NewLand, "", "", "Liurnia") ==
        "You have come with the Tarnished into a land new to this journey: Liurnia. You may remark on it.");
  CHECK(motive_line(OwnMotive::NewLand, "", "") ==
        "You have come with the Tarnished into a land new to this journey, and you may remark on it.");
  CHECK(motive_line(OwnMotive::TalkEnded, "", "", "Warden") ==
        "The Tarnished's talk with Warden has just ended. You heard it, and you may remark on it.");
  const UnaskedTask land = unasked_task(OwnMotive::NewLand, "", "", 30, "Liurnia", "the Tarnished");
  CHECK(land.to_whom == " to the Tarnished");
  CHECK(land.motive == "new_land");
  CHECK(land.about == "Liurnia");
  CHECK_FALSE(seed_key(OwnMotive::NewLand).has_value());
  CHECK_FALSE(seed_key(OwnMotive::TalkEnded).has_value());
  CHECK(std::string(to_string(OwnMotive::TalkEnded)) == "talk_ended");
  // A visit (O245): its line is the profile's words for what brought it, whole, and nothing else is named.
  const UnaskedTask visit = unasked_task(OwnMotive::Visit, "a beckon", "a subject", 30, "A star fell.", "the Tarnished");
  CHECK(visit.motive_line == "A star fell.");
  CHECK(visit.motive == "visit");
  CHECK(visit.about.empty());
  CHECK(visit.to_whom == " to the Tarnished");
  CHECK_FALSE(seed_key(OwnMotive::Visit).has_value());
  // A thought is said to no one, unless the caller names somebody: a companion's go to the Tarnished.
  CHECK(unasked_task(OwnMotive::Autonomy, "", "roads", 40, "", "the Tarnished").to_whom == " to the Tarnished");
}

TEST_CASE("the subjects' rotation: one a period, the whole list in n periods, the same for the same inputs") {
  constexpr std::uint64_t kPeriod = 120000;
  CHECK_FALSE(subject_index(0, "lantern_keeper", 1, "abc", 0, kPeriod).has_value());
  std::set<std::size_t> seen;
  std::optional<std::size_t> last;
  for (std::uint64_t k = 0; k < 3; ++k) {
    const auto i = subject_index(3, "lantern_keeper", 1, "abc", 5000 + k * kPeriod, kPeriod);
    REQUIRE(i.has_value());
    CHECK(*i < 3);
    if (last) CHECK(*i == (*last + 1) % 3);
    last = i;
    seen.insert(*i);
    // Within one period the subject holds.
    CHECK(subject_index(3, "lantern_keeper", 1, "abc", 5000 + k * kPeriod + 1000, kPeriod) == i);
  }
  CHECK(seen.size() == 3);
  // The key and the profile hash place the start: across a few personas the starts are not all the same.
  std::set<std::size_t> starts;
  for (const char* p : {"a", "b", "c", "d", "e", "f", "g", "h"}) starts.insert(*subject_index(3, p, 1, "abc", 0, kPeriod));
  CHECK(starts.size() > 1);
  CHECK(subject_index(3, "x", 1, "abc", 0, 0).has_value());  // a zero period counts as 1 ms
}

TEST_CASE("W5: the shipped personas' largest task blocks are within 120; a task part that passes the cap is refused") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto speech = load_speech(*pack);
  REQUIRE(speech.has_value());
  REQUIRE(speech->prompt->has_unasked());
  std::vector<ContentError> errors, warnings;
  lint_unasked_tasks(*pack, *speech->prompt, errors, warnings);
  CHECK(errors.empty());
  CHECK(warnings.empty());
  // The Lantern-Keeper's quest-business block, as NPC §7.8 measured it (about 96), and within the cap.
  for (const Persona& p : pack->personas) {
    if (p.id != "lantern_keeper") continue;
    const nlohmann::json record = p.resolved(0, false);
    const UnaskedTask task =
        unasked_task(OwnMotive::StageTalk, "you would like a word about the lamp's oil", "", kUnaskedWordsMax);
    DialogueContext c;
    c.persona = p.id;
    c.record = &record;
    c.name = p.display_name_fallback;
    c.unasked = &task;
    const auto tokens = speech->prompt->block_tokens(c, Block::Task);
    REQUIRE(tokens.has_value());
    CHECK(*tokens > 40);
    CHECK(*tokens <= kUnaskedCap);
  }
  // With what they opened with the last times, each as long as a line may be, there is room for it (WHY§2120).
  for (const Persona& p : pack->personas) {
    if (p.id != "lantern_keeper") continue;
    const nlohmann::json record = p.resolved(0, false);
    UnaskedTask task = unasked_task(OwnMotive::GreetPlayer, "", "", kUnaskedWordsMax);
    DialogueContext c;
    c.persona = p.id;
    c.record = &record;
    c.name = p.display_name_fallback;
    c.unasked = &task;
    const auto rendered = [&] {
      auto r = speech->prompt->render(c);
      REQUIRE(r.has_value());
      return r->messages.back().joined();
    };
    CHECK(rendered().find("spoken up") == std::string::npos);
    task.before = {"Back again, are you?", "Mind the ford."};
    CHECK(rendered().find("You have spoken up of late with: \"Back again, are you?\" \"Mind the ford.\" Say another "
                          "thing now, and begin it otherwise.") != std::string::npos);
    task.before.assign(kOpenedKept, "Twenty words that a lone keeper of lamps may well say to a stranger on the old "
                                    "road when the night is cold.");
    const auto tokens = speech->prompt->block_tokens(c, Block::Task);
    REQUIRE(tokens.has_value());
    CHECK(*tokens <= kUnaskedCap + kOpenedRoom);
  }
  // Padded past the cap, every shipped and test persona is an error naming W5 and the motive.
  std::vector<ContentFile> files = builtin_content();
  for (ContentFile& f : files) {
    if (f.path != "prompts/dialogue/11_unasked.j2") continue;
    std::string pad;
    for (int i = 0; i < 60; ++i) pad += " Keep to the road and the lamp.";
    f.text += pad;
  }
  auto padded = load_content(files);
  REQUIRE(padded.has_value());
  auto bad = load_speech(*padded);
  REQUIRE_FALSE(bad.has_value());
  bool w5 = false;
  for (const ContentError& e : bad.error()) {
    if (describe(e).find("W5: the own-line task block (stage_talk at stages[0])") != std::string::npos) w5 = true;
  }
  CHECK(w5);
}
