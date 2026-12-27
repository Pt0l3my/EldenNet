// Whom the Tarnished struck first (struck_first.hpp).
#include <doctest.h>

#include "en/core/struck_first.hpp"

using namespace en;
using namespace en::core;

namespace {

struct Look {
  StruckFirst first;
  Mono now = 1000;
  static constexpr proto::ChrHandle kWho{0x11};

  StruckFirst::When at(Mono later, bool hostile, std::optional<float> hp, bool dead = false) {
    now += later;
    BarkActor a;
    a.handle = kWho;
    a.hostile = hostile;
    a.hp = hp;
    a.dead = dead;
    first.step(std::span(&a, 1), now);
    return first.of(kWho, now);
  }
};
using When = StruckFirst::When;

}  // namespace

TEST_CASE("struck first: a blow, and a foe from then on: said as new for a while, then as what began it") {
  Look l;
  CHECK(l.at(0, false, 1.0f) == When::No);
  CHECK(l.at(100, false, 0.8f) == When::No);  // struck, and no foe yet
  CHECK(l.at(2000, true, 0.8f) == When::Now);
  CHECK(l.at(StruckFirst::kNowMs, true, 0.5f) == When::Now);
  CHECK(l.at(1, true, 0.5f) == When::Earlier);
  CHECK(l.at(50'000, true, 0.4f) == When::Earlier);
}

TEST_CASE("struck first: the blow and the turn in one look, or the health a look later") {
  Look one;
  one.at(0, false, 1.0f);
  CHECK(one.at(100, true, 0.9f) == When::Now);
  Look later;
  later.at(0, false, 1.0f);
  CHECK(later.at(100, true, 1.0f) == When::No);
  CHECK(later.at(100, true, 0.9f) == When::Now);
}

TEST_CASE("struck first: not one who turned with no blow before it, nor one who was a foe from the first look on") {
  Look turned;
  turned.at(0, false, 1.0f);
  CHECK(turned.at(100, true, 1.0f) == When::No);
  CHECK(turned.at(StruckFirst::kAfterMs + 1, true, 0.5f) == When::No);  // the fight's own blows
  Look old;
  old.at(0, false, 1.0f);
  old.at(100, false, 0.7f);
  CHECK(old.at(StruckFirst::kBlowMs + 1, true, 0.7f) == When::No);  // a blow of long ago
  Look foe;
  foe.at(0, true, 1.0f);
  CHECK(foe.at(100, true, 0.5f) == When::No);
  Look unread;
  unread.at(0, false, std::nullopt);
  CHECK(unread.at(100, true, std::nullopt) == When::No);
}

TEST_CASE("struck first: no side is no peace, but for one of the people we know, some of whom wait with none") {
  const auto crept_up_on = [](bool known) {
    StruckFirst f;
    BarkActor a;
    a.handle = proto::ChrHandle{0x11};
    a.ref.kind = known ? augur::ActorRef::Kind::Persona : augur::ActorRef::Kind::Card;
    a.sideless = true;
    a.hp = 1.0f;
    f.step(std::span(&a, 1), 1000);
    a.sideless = false;
    a.hostile = true;
    a.hp = 0.6f;
    f.step(std::span(&a, 1), 1100);
    return f.of(a.handle, 1100);
  };
  CHECK(crept_up_on(false) == When::No);
  CHECK(crept_up_on(true) == When::Now);

  // And one who was struck in peace stays so while the side is gone in between.
  StruckFirst f;
  BarkActor a;
  a.handle = proto::ChrHandle{0x11};
  a.ref.kind = augur::ActorRef::Kind::Card;
  a.hp = 1.0f;
  f.step(std::span(&a, 1), 1000);
  a.hostile = true;
  a.hp = 0.6f;
  f.step(std::span(&a, 1), 1100);
  REQUIRE(f.of(a.handle, 1100) == When::Now);
  a.hostile = false;
  a.sideless = true;
  f.step(std::span(&a, 1), 20'000);
  CHECK(f.of(a.handle, 20'000) == When::Earlier);
}

TEST_CASE("struck first: over with their peace, their death, a minute out of sight or the core's word") {
  const auto begun = [] {
    Look l;
    l.at(0, false, 1.0f);
    CHECK(l.at(100, true, 0.9f) == When::Now);
    return l;
  };
  Look peace = begun();
  CHECK(peace.at(100, false, 0.9f) == When::No);
  CHECK(peace.at(StruckFirst::kBlowMs + 1, true, 0.9f) == When::No);
  Look dead = begun();
  CHECK(dead.at(100, true, 0.0f, true) == When::No);
  Look gone = begun();
  gone.now += StruckFirst::kGoneMs + 1;
  gone.first.step({}, gone.now);
  CHECK(gone.at(0, true, 0.9f) == When::No);
  Look cleared = begun();
  cleared.first.clear();
  CHECK(cleared.first.of(Look::kWho, cleared.now) == When::No);
}

TEST_CASE("struck first: a crowd is kept to its bound, the one seen longest ago let go") {
  StruckFirst f;
  for (std::uint64_t h = 1; h <= StruckFirst::kMost + 20; ++h) {
    BarkActor a;
    a.handle = proto::ChrHandle{h};
    a.hp = 1.0f;
    f.step(std::span(&a, 1), h);
    a.hostile = true;
    a.hp = 0.5f;
    f.step(std::span(&a, 1), h);
  }
  CHECK(f.of(proto::ChrHandle{1}, 300) == When::No);
  CHECK(f.of(proto::ChrHandle{StruckFirst::kMost + 20}, 300) == When::Now);
}
