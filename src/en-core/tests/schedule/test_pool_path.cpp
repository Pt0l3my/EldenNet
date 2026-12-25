// Bark pools, part (b) (pool_path.hpp; NPC §9.5; S13.2.a slice 9): the cache a card variant at a time, a key's lines
// and the idle fallback over weather and time; the path's requests from its own sequence numbers, the retirements once
// a content load, a variant read once a session, a pools file that is off or missing stopping every request, and
// nothing asked before the shell's word. Every card, hash and line here is invented.
#include <doctest.h>

#include <string>
#include <variant>
#include <vector>

#include "en/core/cards.hpp"
#include "en/core/pool_path.hpp"

using namespace en;
using namespace en::core;
namespace db = proto::db;

namespace {

db::PoolRows rows(std::string card, std::string hash, std::string variant,
                  std::vector<std::pair<std::string, std::string>> lines) {
  db::PoolRows r;
  r.card = std::move(card);
  r.card_hash = std::move(hash);
  r.variant = std::move(variant);
  std::int64_t id = 1;
  for (auto& [ctx_key, text] : lines) {
    r.lines.push_back(db::PoolLineRow{id++, r.card + "@" + r.card_hash + "/" + r.variant + "/" + ctx_key, text});
  }
  return r;
}

Card card(std::string id, std::string hash) {
  Card c;
  c.id = std::move(id);
  c.hash = std::move(hash);
  return c;
}

template <class T>
const T* op(const proto::DbRequest& r) {
  return std::get_if<T>(&r.op);
}

}  // namespace

TEST_CASE("pool cache: a variant's lines by key, oldest first, with their ids; a fill replaces that variant alone") {
  PoolCache cache;
  cache.fill(rows("marsh_raider", "0a1b2c3d", "bow",
                  {{"engaged/vs:tarnished", "Loose at will."},
                   {"engaged/vs:tarnished", "There, in the reeds."},
                   {"foe_fled/vs:tarnished", "Let it run."}}));
  cache.fill(rows("marsh_raider", "0a1b2c3d", "blade", {{"engaged/vs:tarnished", "Close in."}}));
  CHECK(cache.size() == 4);
  const auto bow = cache.lines("marsh_raider@0a1b2c3d/bow/engaged/vs:tarnished");
  REQUIRE(bow.size() == 2);
  CHECK(bow[0].text == "Loose at will.");
  CHECK(bow[1].text == "There, in the reeds.");
  CHECK(bow[0].generated);
  CHECK(bow[0].id == pool_line_id(1));
  CHECK(bow[1].id == pool_line_id(2));
  CHECK(bow[0].id != bow[1].id);
  CHECK(pool_line_id(1) != seed_line_id("pool", "1", 0));
  CHECK(pool_line_id(0) != 0);
  CHECK(cache.lines("marsh_raider@0a1b2c3d/bow/engaged/vs:other").empty());
  CHECK(cache.lines("marsh_raider@0a1b2c3d/blade/engaged/vs:tarnished").size() == 1);

  // The bow's lines again, fewer: the blade's stay; a row outside the variant's prefix is never taken.
  db::PoolRows again = rows("marsh_raider", "0a1b2c3d", "bow", {{"engaged/vs:tarnished", "Draw."}});
  again.lines.push_back(db::PoolLineRow{9, "marsh_raider@0a1b2c3d/bowman/engaged/vs:tarnished", "Not this one."});
  cache.fill(again);
  CHECK(cache.size() == 2);
  CHECK(cache.lines("marsh_raider@0a1b2c3d/bow/foe_fled/vs:tarnished").empty());
  CHECK(cache.lines("marsh_raider@0a1b2c3d/bowman/engaged/vs:tarnished").empty());
  CHECK(cache.lines("marsh_raider@0a1b2c3d/blade/engaged/vs:tarnished").size() == 1);

  // Never more than 16 a key, whatever the answer holds.
  std::vector<std::pair<std::string, std::string>> many;
  for (int i = 0; i < 20; ++i) many.emplace_back("struck_hard/vs:tarnished", "Line " + std::to_string(i) + ".");
  cache.fill(rows("marsh_raider", "0a1b2c3d", "bow", many));
  CHECK(cache.lines("marsh_raider@0a1b2c3d/bow/struck_hard/vs:tarnished").size() == db::kPoolKeyLines);
  cache.clear();
  CHECK(cache.size() == 0);
  CHECK(cache.lines("marsh_raider@0a1b2c3d/blade/engaged/vs:tarnished").empty());
}

TEST_CASE("pool cache: the idle fallback, {r}:{t}:{w} then {r}:{t}:- then {r}:-:-, and the key itself for none") {
  PoolCache cache;
  const std::string at = "marsh_raider@0a1b2c3d/bow/idle/";
  cache.fill(rows("marsh_raider", "0a1b2c3d", "bow",
                  {{"idle/fenland:night:rain", "Wet again."},
                   {"idle/fenland:night:-", "Quiet tonight."},
                   {"idle/fenland:-:-", "Same mud as ever."}}));
  auto [k1, l1] = cache.idle(at + "fenland:night:rain");
  CHECK(k1 == at + "fenland:night:rain");
  REQUIRE(l1.size() == 1);
  CHECK(l1[0].text == "Wet again.");
  auto [k2, l2] = cache.idle(at + "fenland:night:fog");
  CHECK(k2 == at + "fenland:night:-");
  REQUIRE(l2.size() == 1);
  CHECK(l2[0].text == "Quiet tonight.");
  auto [k3, l3] = cache.idle(at + "fenland:day:-");
  CHECK(k3 == at + "fenland:-:-");
  REQUIRE(l3.size() == 1);
  CHECK(l3[0].text == "Same mud as ever.");
  auto [k4, l4] = cache.idle(at + "fenland:-:-");
  CHECK(k4 == at + "fenland:-:-");
  CHECK(l4.size() == 1);
  auto [k5, l5] = cache.idle(at + "hills:day:-");
  CHECK(k5 == at + "hills:day:-");
  CHECK(l5.empty());
  auto [k6, l6] = cache.idle("not a key");
  CHECK(k6 == "not a key");
  CHECK(l6.empty());
}

TEST_CASE("pool path: nothing before the shell's word; then retirements once a load and each variant read once") {
  const std::vector<Card> cards = {card("marsh_raider", "0a1b2c3d"), card("hill_guard", "11223344")};
  PoolPath path;
  std::vector<proto::DbRequest> out;
  path.set_cards(cards);
  path.saw(cards[0], "bow");
  path.pump(out);
  CHECK(out.empty());
  CHECK(path.asked() == 0);

  path.attach(true);
  path.saw(cards[0], "bow");
  path.saw(cards[0], "bow");
  path.saw(cards[1], "-");
  path.pump(out);
  REQUIRE(out.size() == 4);
  REQUIRE(op<db::PoolRetire>(out[0]) != nullptr);
  CHECK(op<db::PoolRetire>(out[0])->card == "marsh_raider");
  CHECK(op<db::PoolRetire>(out[0])->card_hash == "0a1b2c3d");
  CHECK(op<db::PoolRetire>(out[1])->card == "hill_guard");
  REQUIRE(op<db::PoolQuery>(out[2]) != nullptr);
  CHECK(op<db::PoolQuery>(out[2])->variant == "bow");
  CHECK(op<db::PoolQuery>(out[3])->card == "hill_guard");
  CHECK(op<db::PoolQuery>(out[3])->variant == "-");
  for (std::size_t i = 0; i < out.size(); ++i) CHECK(out[i].seq == db::kPoolSeq + i);
  CHECK(path.asked() == 2);
  CHECK(path.answered() == 0);

  // Answers come back by sequence number; another number is not the pools'.
  CHECK(path.on_result(proto::DbResult{out[0].seq, db::Done{}}, 0));
  CHECK(path.on_result(proto::DbResult{out[1].seq, db::Done{}}, 0));
  CHECK(path.on_result(proto::DbResult{out[2].seq, rows("marsh_raider", "0a1b2c3d", "bow",
                                                        {{"engaged/vs:tarnished", "Loose at will."}})}, 0));
  CHECK_FALSE(path.on_result(proto::DbResult{out[2].seq, db::Done{}}, 0));  // answered already
  CHECK_FALSE(path.on_result(proto::DbResult{7, db::Done{}}, 0));
  CHECK(path.answered() == 1);
  CHECK(path.cache().lines("marsh_raider@0a1b2c3d/bow/engaged/vs:tarnished").size() == 1);
  // A query's own fault leaves the pools on.
  CHECK(path.on_result(proto::DbResult{out[3].seq, db::Failed{db::Fault::Busy}}, 0));
  CHECK_FALSE(path.off());

  // The same load: nothing again. A new load: the cache empties, every card retires again, variants are read again.
  out.clear();
  path.saw(cards[0], "bow");
  path.pump(out);
  CHECK(out.empty());
  path.set_cards(cards);
  CHECK(path.cache().size() == 0);
  path.saw(cards[0], "bow");
  path.pump(out);
  REQUIRE(out.size() == 3);
  CHECK(op<db::PoolRetire>(out[0]) != nullptr);
  CHECK(op<db::PoolQuery>(out[2]) != nullptr);
}

TEST_CASE("pool path: a pools file off or missing stops every request for the session, and seeds serve") {
  const std::vector<Card> cards = {card("marsh_raider", "0a1b2c3d")};
  for (const bool tripped : {true, false}) {
    CAPTURE(tripped);
    PoolPath path;
    path.attach(true);
    path.set_cards(cards);  // attached first: the retirement waits in the queue
    std::vector<proto::DbRequest> out;
    path.pump(out);
    REQUIRE(out.size() == 1);
    path.saw(cards[0], "bow");  // queued, not yet sent
    if (tripped) {
      CHECK(path.on_result(proto::DbResult{out[0].seq, db::PoolsOff{db::Fault::IoErr}}, 0));
      CHECK(path.off() == db::Fault::IoErr);
    } else {
      CHECK(path.on_result(proto::DbResult{out[0].seq, db::Failed{db::Fault::NotOpen}}, 0));
      CHECK(path.off() == db::Fault::NotOpen);
    }
    out.clear();
    path.saw(cards[0], "blade");
    path.pump(out);
    CHECK(out.empty());  // the queued query was dropped with the rest
    path.set_cards(cards);
    path.pump(out);
    CHECK(out.empty());
  }
  // The shell taking its word back drops what waits.
  PoolPath path;
  path.attach(true);
  path.set_cards(cards);
  path.attach(false);
  std::vector<proto::DbRequest> out;
  path.pump(out);
  CHECK(out.empty());
}
