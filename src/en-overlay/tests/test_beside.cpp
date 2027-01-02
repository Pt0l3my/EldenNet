// The screen beside somebody (proposal 0024 §4): when it shows, the list GraceUI is given, and its place in each frame.
#include <doctest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

#include "en/overlay/beside.hpp"

namespace {

using namespace en;
using namespace en::overlay;
using beside::When;
using beside::Who;

proto::PersonMenu lampwright() {
  return proto::PersonMenu{proto::ChrHandle{7}, "Oswin the Lamplighter", {"See the lamps", "Ask after the ford"}};
}

// A camera 5 m behind the Tarnished, turned a quarter to the left, its rows as the game has them: right, up, forward, place.
proto::RenderFeed feed_at(std::uint64_t seq) {
  proto::RenderFeed f;
  f.seq = seq;
  f.view = {0, 0, 1, 0, 0, 1, 0, 0, -1, 0, 0, 0, 5, 2, 1, 1};
  f.fov_rad = 0.8f;
  f.aspect = 1.7f;
  f.camera_ok = true;
  f.self = {0, 0, 1};
  f.self_ok = true;
  proto::Head h;
  h.handle = proto::ChrHandle{7};
  h.present = true;
  h.pos = {-2, 0.5f, 1};
  REQUIRE(f.heads.try_push_back(h));
  return f;
}

std::vector<GraceUiPlace> g_given;
std::vector<GraceUiCapsule> g_front;  // what stood before the last one: copied within the call, as GraceUI does
GraceUiStatus g_answer = GRACEUI_OK;
GraceUiStatus take(GraceUiConsumer consumer, std::uint64_t panel, const GraceUiPlace* place) {
  CHECK(consumer == 3);
  CHECK(panel == 11);
  g_given.push_back(*place);
  g_front.assign(place->front, place->front + place->front_count);
  CHECK(place->front_size == sizeof(GraceUiCapsule));
  return g_answer;
}

}  // namespace

TEST_CASE("beside: the screen shows when the player asked for it") {
  proto::PersonMenu m = lampwright();
  const auto all = [&](std::optional<bool> asked) {
    return std::vector<bool>{beside::shows(When::Near, m, asked), beside::shows(When::Key, m, asked),
                             beside::shows(When::Never, m, asked)};
  };
  CHECK(all({}) == std::vector<bool>{false, false, false});  // some way off, and no key
  CHECK(all(true) == std::vector<bool>{true, true, false});
  m.at_hand = true;
  CHECK(all({}) == std::vector<bool>{true, false, false});
  CHECK(all(false) == std::vector<bool>{false, false, false});  // put away by the key
  // The chat box has no part in it: neither its opening nor its closing changes anything (the owner, 2027-01-02).
  for (const bool at_hand : {true, false}) {
    m.at_hand = at_hand;
    for (const std::optional<bool> asked : {std::optional<bool>{}, std::optional{true}, std::optional{false}}) {
      m.talking = false;
      const auto before = all(asked);
      m.talking = true;
      CHECK(all(asked) == before);
    }
  }
  m.open = 3;  // their goods, which the player asked to see: only "never" holds them back
  CHECK(all({}) == std::vector<bool>{true, true, false});
  CHECK(all(false) == std::vector<bool>{true, true, false});
  m.covered = true;  // and the game's own menu
  CHECK(all(true) == std::vector<bool>{false, false, false});
  m.covered = false;
  m.fight = true;  // and a fight
  CHECK(all(true) == std::vector<bool>{false, false, false});
}

TEST_CASE("beside: the key shows it and puts it away, for as long as the person is there") {
  beside::Asked key;
  std::optional<proto::PersonMenu> m;
  key.press(false);  // nobody there
  key.look(m, 1000);
  CHECK_FALSE(key.asked());
  m = lampwright();
  key.look(m, 1100);
  CHECK_FALSE(key.asked());
  key.press(false);
  CHECK(key.asked() == true);
  key.press(true);
  CHECK(key.asked() == false);
  key.press(false);
  key.look(std::nullopt, 1200);  // their list read again
  key.look(std::nullopt, 1200 + beside::Asked::kGoneMs - 200);
  CHECK(key.asked() == true);
  key.look(m, 1200 + beside::Asked::kGoneMs - 150);
  CHECK(key.asked() == true);
  key.look(std::nullopt, 60'000);  // walked off
  key.look(m, 60'100);
  CHECK_FALSE(key.asked());
  key.press(false);
  m->body = proto::ChrHandle{8};  // somebody else
  key.look(m, 60'200);
  CHECK_FALSE(key.asked());
}

TEST_CASE("beside: the list has the name over what they can be asked, within GraceUI's limits") {
  proto::PersonMenu m = lampwright();
  nlohmann::json list = nlohmann::json::parse(beside::list_of(m));
  CHECK(list["title"] == "Oswin the Lamplighter");
  CHECK(list["back"] == false);
  REQUIRE(list["rows"].size() == 2);
  CHECK(list["rows"][0]["label"] == "See the lamps");
  CHECK(list["rows"][1]["label"] == "Ask after the ford");
  CHECK(list["rows"][0]["id"] != list["rows"][1]["id"]);

  std::string eighty, more;
  for (int i = 0; i < 80; ++i) eighty += "\u00e9";
  more = eighty + "\u00e9";
  m.name = eighty;
  CHECK(nlohmann::json::parse(beside::list_of(m))["title"] == eighty);  // characters are counted, not bytes
  m.name = more;
  CHECK(nlohmann::json::parse(beside::list_of(m))["title"] == eighty.substr(0, 79 * 2) + "\u2026");
}

TEST_CASE("beside: the goods get a button where the game's own page may be opened, and the row pressed is a good's") {
  const std::string goods = R"({"choose":false,"rows":[{"id":"g105","label":"Brass lamp"}],"title":"Wares"})";
  const auto list = nlohmann::json::parse(beside::to_buy(goods));
  CHECK_FALSE(list.contains("choose"));
  CHECK(list["press"] == "Buy in the shop");
  CHECK(list["press"].get<std::string>().size() <= 24);  // GraceUI's most
  CHECK(list["rows"][0]["id"] == "g105");
  const auto own = nlohmann::json::parse(beside::to_buy(goods, true));
  CHECK(own["press"] == "Sell in the shop");  // the player's own
  CHECK(own["press"].get<std::string>().size() <= 24);
  CHECK(nlohmann::json::parse(beside::to_buy(goods, false, true))["press"] == "Buy");  // where the press buys it
  CHECK(nlohmann::json::parse(beside::to_buy(goods, true, true))["press"] == "Sell in the shop");
  // A row that goes another way than the rest says so itself, and only where the press buys or sells at all.
  const std::string two = R"({"choose":false,"rows":[{"here":true,"id":"g1"},{"id":"g2"},{"here":true,"id":"g3"}]})";
  const auto sold = nlohmann::json::parse(beside::to_buy(two, true, true));
  CHECK(sold["press"] == "Sell in the shop");
  CHECK(sold["rows"][0]["press_word"] == "Sell one");
  CHECK_FALSE(sold["rows"][1].contains("press_word"));
  CHECK(sold["rows"][2]["press_word"] == "Sell one");
  CHECK(beside::to_buy(two, true).find("press_word") == std::string::npos);
  const std::string swap = R"({"choose":false,"rows":[{"id":"g1"},{"here":false,"id":"g2"}]})";  // not for runes
  const auto bought = nlohmann::json::parse(beside::to_buy(swap, false, true));
  CHECK(bought["press"] == "Buy");
  CHECK_FALSE(bought["rows"][0].contains("press_word"));
  CHECK(bought["rows"][1]["press_word"] == "Buy in the shop");
  CHECK(beside::to_buy(swap).find("press_word") == std::string::npos);
  CHECK(beside::to_buy(R"({"title":"Wares"})") == R"({"title":"Wares"})");
  // Goods that fill a list whole keep it: without a button rather than refused.
  const std::string full = R"({"choose":false,"title":")" + std::string(GRACEUI_LIST_BYTES_MAX - 28, 'a') + "\"}";
  REQUIRE(full.size() <= GRACEUI_LIST_BYTES_MAX);
  CHECK(beside::to_buy(full, true) == full);
  CHECK(beside::good_of("g105") == 105u);
  CHECK(beside::good_of("g0") == 0u);
  for (const char* no : {"", "g", "e1", "105", "g1x", "g-1", "g99999999999"}) {
    CAPTURE(std::string(no));
    CHECK_FALSE(beside::good_of(no));
  }
  CHECK(beside::entry_of("e0") == 0u);
  CHECK(beside::entry_of("e12") == 12u);
  for (const char* no : {"", "e", "g1", "1", "e1x", "e-1", "e99999999999"}) {
    CAPTURE(std::string(no));
    CHECK_FALSE(beside::entry_of(no));
  }
}

TEST_CASE("beside: its place is the camera's, their feet's and the Tarnished's of the same frame") {
  const proto::RenderFeed f = feed_at(42);
  const auto p = beside::place_of(f, Who{11, proto::ChrHandle{7}, 0.0f});
  REQUIRE(p);
  CHECK(p->size == sizeof(GraceUiPlace));
  CHECK(p->object_size == 1.0f);  // as large as they are, near and far
  CHECK(beside::place_of(f, Who{11, proto::ChrHandle{7}, 0.0f, 0.5f})->object_size ==
        0.5f);  // the player's size for it
  CHECK(p->frame == 42);
  CHECK(p->camera[0] == 5.0f);
  CHECK(p->camera_right[2] == 1.0f);
  CHECK(p->camera_up[1] == 1.0f);
  CHECK(p->camera_forward[0] == -1.0f);
  CHECK(p->fov_y == 0.8f);
  CHECK(p->aspect == 0.0f);  // the display's own, as the words over people's heads have it
  CHECK(p->world_up[1] == 1.0f);
  CHECK(p->beside[0] == -2.0f);
  CHECK(p->beside[1] == 0.5f);
  CHECK(p->faces[2] == 1.0f);
  CHECK(p->beside_height == doctest::Approx(1.7));
  CHECK(p->beside_radius == 0.0f);
  // Somebody large: as tall as they are, and the screen stands clear of them.
  const auto large = beside::place_of(f, Who{11, proto::ChrHandle{7}, 7.2f});
  REQUIRE(large);
  CHECK(large->beside_height == doctest::Approx(7.2));
  CHECK(large->beside_radius > 1.8f);

  // Without one of the three there is no place: GraceUI hides the screen by itself.
  proto::RenderFeed g = f;
  g.camera_ok = false;
  CHECK_FALSE(beside::place_of(g, Who{11, proto::ChrHandle{7}}));
  g = f;
  g.self_ok = false;
  CHECK_FALSE(beside::place_of(g, Who{11, proto::ChrHandle{7}}));
  g = f;
  g.heads[0].present = false;
  CHECK_FALSE(beside::place_of(g, Who{11, proto::ChrHandle{7}}));
  CHECK_FALSE(beside::place_of(f, Who{11, proto::ChrHandle{8}}));
  CHECK_FALSE(beside::place_of(f, Who{0, proto::ChrHandle{7}}));
  g = f;
  g.view[8] = 0.0f;  // a camera with no direction, as while a world loads
  CHECK_FALSE(beside::place_of(g, Who{11, proto::ChrHandle{7}}));
}

TEST_CASE(
    "beside: the screen of somebody who can't turn faces the Tarnished as far round as a head turns, and no farther") {
  constexpr float kDeg = std::numbers::pi_v<float> / 180.0f;
  proto::RenderFeed f = feed_at(42);
  f.heads[0].pos = {10.0f, 0.5f, 20.0f};
  f.heads[0].way = 30.0f * kDeg;
  f.heads[0].way_known = true;
  // The Tarnished 4 m off, so many degrees round from where they look; and how far round the screen then faces.
  const auto faces = [&](float round, bool follows) {
    const float way = f.heads[0].way + round * kDeg;
    f.self = {10.0f - 4.0f * std::sin(way), 1.25f, 20.0f - 4.0f * std::cos(way)};
    const auto p = beside::place_of(f, Who{11, proto::ChrHandle{7}, 0.0f, 1.0f, follows});
    REQUIRE(p);
    CHECK(p->faces[1] == 1.25f);
    CHECK(std::hypot(10.0f - p->faces[0], 20.0f - p->faces[2]) == doctest::Approx(4.0).epsilon(0.001));
    return std::remainder(std::atan2(10.0f - p->faces[0], 20.0f - p->faces[2]) - f.heads[0].way, 360.0f * kDeg) / kDeg;
  };
  for (const float round : {0.0f, 40.0f, -65.0f, 69.0f})
    CHECK(faces(round, false) == doctest::Approx(round).epsilon(0.01));
  CHECK(faces(95.0f, false) == doctest::Approx(69.9).epsilon(0.01));
  CHECK(faces(179.0f, false) == doctest::Approx(69.9).epsilon(0.01));
  CHECK(faces(-120.0f, false) == doctest::Approx(-69.9).epsilon(0.01));
  CHECK(faces(140.0f, true) == doctest::Approx(140.0).epsilon(0.01));  // somebody who turns, or a screen in use
  f.heads[0].way_known = false;                                        // and where nobody knows how they look
  CHECK(faces(140.0f, false) == doctest::Approx(140.0).epsilon(0.01));
  // So near that no way can be told.
  f.heads[0].way_known = true;
  f.self = {10.0f, 0.5f, 20.1f};
  CHECK(beside::place_of(f, Who{11, proto::ChrHandle{7}, 0.0f, 1.0f, false})->faces[2] == 20.1f);
}

TEST_CASE("beside: each feed gives a place, and none for nobody") {
  g_given.clear();
  g_answer = GRACEUI_OK;
  beside::Stand s;
  s.who(Who{11, proto::ChrHandle{7}});
  s.frame(feed_at(1));
  CHECK(g_given.empty());  // GraceUI isn't there yet
  s.through(take, 3);
  s.frame(feed_at(2));
  s.frame(feed_at(3));
  REQUIRE(g_given.size() == 2);
  CHECK(g_given[1].frame == 3);
  s.who(Who{});
  s.frame(feed_at(4));
  CHECK(g_given.size() == 2);
  s.who(Who{11, proto::ChrHandle{7}});
  g_answer = GRACEUI_REFUSED;
  s.frame(feed_at(5));
  CHECK(s.counts().placed == 2);
  CHECK(s.counts().refused == 1);
}

TEST_CASE("beside: the Tarnished stands before the screen with each place, as the feed has them") {
  g_given.clear();
  g_answer = GRACEUI_OK;
  beside::Stand s;
  s.through(take, 3);
  s.who(Who{11, proto::ChrHandle{7}});
  proto::RenderFeed f = feed_at(1);
  s.frame(f);
  CHECK(g_front.empty());  // not read, or not whole: the screen is drawn over them, as it always was
  CHECK(g_given.back().front == nullptr);
  REQUIRE(f.figure.try_push_back(proto::Rod{{0, 1, 1}, {0, 1.5f, 1}, 0.17f}));
  REQUIRE(f.figure.try_push_back(proto::Rod{{0, 1.5f, 1}, {0.1f, 1.7f, 1}, 0.12f}));
  f.seq = 2;
  s.frame(f);
  REQUIRE(g_front.size() == 2);
  CHECK(g_front[0].a[1] == 1.0f);
  CHECK(g_front[0].b[1] == 1.5f);
  CHECK(g_front[0].radius == 0.17f);
  CHECK(g_front[1].b[0] == 0.1f);  // in the feed's order: each rod is the same part of them from place to place
}
