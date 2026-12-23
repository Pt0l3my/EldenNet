// AugurView::classify since v0.4 (core.hpp, who.hpp; ARCH §8.1): the Tarnished, a persona as before, a card with its
// variant, and everyone else Mute; a speech.toml entry that keeps a persona from remembering keeps it out of
// audiences. Every character is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

struct View {
  Predicates predicates;
  ContentPack pack;
  Identity identity;
  Directory directory;
  IdCache cache;
  AugurView view{predicates};

  explicit View(const std::vector<ContentFile>& files, Realm realm = Realm::Eval) {
    pack = pack_of(files);
    std::vector<ContentError> warnings;
    auto id = Identity::build(pack, lexicon_of(pack), realm, hostile_teams(), 1, warnings);
    REQUIRE(id.has_value());
    identity = std::move(*id);
    directory = Directory::build(pack, realm, predicates);
    view.player = proto::ChrHandle{1};
    view.directory = &directory;
    view.identity = &identity;
    view.cache = &cache;
  }
};

}  // namespace

TEST_CASE("classify: a card with its variant, a persona as before, the Tarnished, and the rest Mute") {
  View v(verified_godrick());
  const CardSet& cards = v.identity.cards();
  const auto godrick = cards.index("godrick_soldier");
  const auto nameless = cards.index("nameless_soldier");
  REQUIRE(godrick);
  REQUIRE(nameless);
  const augur::Subject soldier = v.view.classify(npc(0x900, 43110100, kFriendly));
  CHECK(soldier.kind == augur::Subject::Kind::Card);
  CHECK(soldier.card.index == *godrick);
  CHECK(soldier.variant == pick_variant(cards.cards[*godrick], 0x900));
  const augur::Subject stranger = v.view.classify(npc(0x901, 43210100, kHostile));  // a militiaman's range: a lead
  CHECK(stranger.kind == augur::Subject::Kind::Card);
  CHECK(stranger.card.index == *nameless);
  const augur::Subject keeper = v.view.classify(npc(0x902, 81100, kFriendly));
  CHECK(keeper.kind == augur::Subject::Kind::Persona);
  CHECK(keeper.persona.index == *v.directory.find("lantern_keeper"));
  CHECK(keeper.chat);
  CHECK(v.view.classify(npc(0x903, 777000, kFriendly)).kind == augur::Subject::Kind::Mute);
  CHECK(v.view.classify(npc(1, 0, kFriendly)).kind == augur::Subject::Kind::Player);
  // A bar holder is still its card (its lines are combat lines only, rule (a)).
  (void)v.view.boss.bars.try_push_back(proto::BossBar{proto::ChrHandle{0x900}, 904100, 0});
  CHECK(v.view.classify(npc(0x900, 43110100, kFriendly)).kind == augur::Subject::Kind::Card);
  // Without a loaded identity (before any load), personas alone resolve, as in v0.3.
  v.view.identity = nullptr;
  CHECK(v.view.classify(npc(0x900, 43110100, kFriendly)).kind == augur::Subject::Kind::Mute);
  CHECK(v.view.classify(npc(0x902, 81100, kFriendly)).kind == augur::Subject::Kind::Persona);
}

TEST_CASE("classify: a persona that speech.toml keeps from remembering does not perceive") {
  const std::string entry =
      "[[entry]]\nmatch = { persona = \"lantern_keeper\" }\nperceivable = true\n"
      "may_speak = true\nmay_remember = false\n";
  View quiet(verified_godrick({over("identity/speech.toml", shipped_text("identity/speech.toml") + entry)}));
  const augur::PersonaId keeper{static_cast<std::uint32_t>(*quiet.directory.find("lantern_keeper"))};
  CHECK_FALSE(quiet.view.persona_may_perceive(keeper));
  View plain(verified_godrick());
  CHECK(plain.view.persona_may_perceive(keeper));
}
