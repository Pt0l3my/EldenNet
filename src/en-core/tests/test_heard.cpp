// Heard lines (heard.hpp; NPC §9.8; MEM §1.4): block 9's "just now" line, a fragment, cut to 25 tokens at a word
// boundary, or without its text when fewer than three words fit; a card named by its label after its article; the ring's
// selection (the persona's own lines left out, perceived lines only, one per speaker, newest first, at most three,
// "you" for a line addressed to it, expiry). Invented names and lines.
#include <doctest.h>

#include <algorithm>
#include <string>

#include "en/core/heard.hpp"
#include "en/prompt/messages.hpp"  // estimate_tokens

using namespace en;
using namespace en::core;

namespace {

augur::ActorRef persona(std::uint64_t h, std::uint32_t i) {
  return augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{h}, i, 0};
}

HeardLine line(std::uint64_t step, augur::ActorRef speaker, std::optional<augur::ActorRef> to, std::string text,
               std::vector<std::uint32_t> audience, std::string name, std::string to_name, Mono at) {
  augur::Event e;
  e.id = augur::EventId{step, 0};
  augur::NpcSaid s;
  s.speaker = speaker;
  s.to = to;
  s.text = std::make_shared<const std::string>(std::move(text));
  e.kind = std::move(s);
  for (const std::uint32_t p : audience) e.audience.push_back(augur::AudienceEntry{augur::PersonaId{p}});
  HeardLine l;
  l.ev = std::move(e);
  l.speaker_name = std::move(name);
  l.to_name = std::move(to_name);
  l.at = at;
  l.until = at + 6000;
  return l;
}

}  // namespace

TEST_CASE("heard_line: a fragment, whole when it fits; its own full stop left out; cut at a word with an ellipsis; bare when fewer than three fit") {
  CHECK(heard_line("Keeper", "the Tarnished", "Mind the road.") == "Keeper just said to the Tarnished: \"Mind the road\"");
  CHECK(heard_line("a castle soldier", "", "Stand fast!") == "a castle soldier just called out: \"Stand fast!\"");
  CHECK(heard_line("Keeper", "", "He said \"no\".") == "Keeper just called out: \"He said 'no'\"");
  CHECK(heard_line("Keeper", "", "Who goes there?") == "Keeper just called out: \"Who goes there?\"");
  CHECK(heard_line("Keeper", "", "If only...") == "Keeper just called out: \"If only...\"");
  const std::string cut =
      heard_line("Keeper", "Warden", "The oil runs low and the road grows longer every night I walk it alone.");
  CHECK(prompt::estimate_tokens(cut) <= kHeardLineTokens);
  CHECK(cut.rfind("Keeper just said to Warden: \"The oil runs low", 0) == 0);
  CHECK(cut.find("…\"") != std::string::npos);
  CHECK(cut.find(" …") == std::string::npos);  // cut at a word, the ellipsis on its last word
  const std::string bare = heard_line("A keeper of lamps on the old road", "a warden of the eastern gate",
                                      "The oil runs low and the road grows long.");
  CHECK(bare == "A keeper of lamps on the old road just said something to a warden of the eastern gate");
  CHECK(heard_line("A keeper of lamps on the old road and its lamps", "", "Rain comes soon, I think.") ==
        "A keeper of lamps on the old road and its lamps just called out");
  CHECK(heard_line("Keeper", "", "") == "Keeper just called out");
}

TEST_CASE("card_named: a common noun after its article, lowered; an all-caps label kept") {
  CHECK(card_named("Castle soldier") == "a castle soldier");
  CHECK(card_named("Academy soldier") == "an academy soldier");
  CHECK(card_named("Stranger") == "a stranger");
  CHECK(card_named("Ember warden") == "an ember warden");
  CHECK(card_named("AI") == "an AI");
}

TEST_CASE("Heard::just_now: perceived lines only, never its own, one per speaker, newest first, at most three") {
  Heard h;
  const auto k = persona(0x500, 0), w = persona(0x600, 1), x = persona(0x700, 2), y = persona(0x800, 3);
  h.add(line(1, w, std::nullopt, "First words.", {0}, "Warden", "", 1000));
  h.add(line(2, w, k, "Second words, to the keeper.", {0}, "Warden", "Keeper", 1100));
  h.add(line(3, k, w, "My own words.", {1}, "Keeper", "Warden", 1200));
  h.add(line(4, x, std::nullopt, "Unheard words.", {1}, "Smith", "", 1300));
  h.add(line(5, y, augur::ActorRef::player(), "To the Tarnished.", {0}, "Ferryman", "the Tarnished", 1400));
  h.add(line(6, x, std::nullopt, "Heard this time.", {0}, "Smith", "", 1500));
  h.add(line(7, augur::ActorRef{augur::ActorRef::Kind::Card, proto::ChrHandle{0x900}, 0, 0}, std::nullopt, "Hold!",
             {0}, "a castle soldier", "", 1600));
  const auto j = just_now_lines(h.lately(augur::PersonaId{0}, 1700), {});
  REQUIRE(j.size() == 3);
  CHECK(j[0] == "a castle soldier just called out: \"Hold!\"");
  CHECK(j[1] == "Smith just called out: \"Heard this time.\"");
  CHECK(j[2] == "Ferryman just said to the Tarnished: \"To the Tarnished.\"");
  // A line to the keeper names it "you"; the keeper's own line is never its "just now"; one line per speaker.
  Heard two;
  two.add(line(1, w, std::nullopt, "First words.", {0}, "Warden", "", 1000));
  two.add(line(2, w, k, "Second words, to the keeper.", {0}, "Warden", "Keeper", 1100));
  two.add(line(3, k, w, "My own words.", {0, 1}, "Keeper", "Warden", 1200));
  const auto mine = just_now_lines(two.lately(augur::PersonaId{0}, 1300), {});
  REQUIRE(mine.size() == 1);
  CHECK(mine[0] == "Warden just said to you: \"Second words, to the keeper\"");
  const auto theirs = just_now_lines(two.lately(augur::PersonaId{1}, 1300), {});
  REQUIRE(theirs.size() == 1);
  CHECK(theirs[0] == "Keeper just said to you: \"My own words\"");
  // Expired lines go.
  h.expire(1000 + 6000);
  CHECK(h.lines().size() == 6);
  CHECK(just_now_lines(h.lately(augur::PersonaId{1}, 7300), {}).empty());
}
