// The reader and the core together: the own-thread task over the fake game's memory, each snapshot and lifecycle
// message given to a Core as the DLL gives it. The two sides have their own tests; here is what only both show: whether
// EldenNet is awake again after whatever a start, a load, a quit or a hiccup brings, for the right character, and
// whether a model call is ever allowed beside others.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/core.hpp"
#include "start_rig.hpp"

using namespace en::gal;
using namespace en::gal::test;
using en::core::Core;
using en::core::CoreInput;
using en::core::Outputs;
using en::core::Phase;

namespace {

struct Both {
  explicit Both(bool managers_classes = true, const BackendOptions& backend = own_thread_backend())
      : r(as_shipped(), managers_classes, backend) {
    r.on_published = [this] { published(); };
  }

  bool awake() const { return allowed && !core.state().dormant; }
  bool awake_for(std::string_view name) const {
    return core.state().phase == Phase::InWorld && awake() && core.playthrough() && core.playthrough()->name == name;
  }
  std::string how() const {
    const en::core::State& s = core.state();
    return std::string(to_string(s.phase)) + ", gate " + (s.gate_open ? "open" : "shut") +
           (s.dormant ? ", dormant" : ", awake") + ", for " +
           (core.playthrough() ? std::string(core.playthrough()->name.view()) : "nobody") + ", off: [" + r.off() + "]";
  }

  Start r;
  Core core;
  bool allowed = false;  // a model call, by the last snapshot's step
  std::function<void()> after;

  std::uint64_t ms() const { return r.now / 1000; }
  Outputs step(CoreInput&& in) {  // and what the core asks of the reader goes to it, as in the DLL
    Outputs out = core.step(std::move(in), ms());
    for (en::proto::GameCommand& c : out.game) r.io.push_command(std::move(c));
    return out;
  }

 private:
  void published() {
    for (; told_ < r.io.life_count; ++told_) (void)step(CoreInput{r.io.life[told_]});
    if (r.io.life_count == r.io.life.size()) r.io.life_count = told_ = 0;  // the rig's log is full: begun anew
    auto s = std::make_unique<en::proto::WorldSnapshot>(r.io.last());
    s->mono_ms = ms();
    allowed = step(CoreInput{std::move(s)}).ai_allowed;
    if (after) after();
  }
  std::size_t told_ = 0;
};

// The game changes something while a reading goes on: at any copy, with `per_million` chances in a million, one of the
// managers' statics is empty or another address for the next few copies. `settle` puts it back: the rig itself writes
// through the statics between the steps.
class Flicker {
 public:
  Flicker(FakeWorld& w, std::uint32_t seed, std::uint32_t per_million) : w_(w), rng_(seed), chances_(per_million) {
    for (const char* const m : kManagers) statics_.push_back(w.at(std::string("st_") + m));
    w.sys->fake_copier().before_copy = [this](std::uint64_t) { copy(); };
  }
  ~Flicker() { w_.sys->fake_copier().before_copy = nullptr; }
  Flicker(const Flicker&) = delete;
  Flicker& operator=(const Flicker&) = delete;

  void settle() {
    if (left_ != 0 && w_.mem.get<std::uint64_t>(at_) == put_) w_.mem.put<std::uint64_t>(at_, was_);
    left_ = 0;
  }
  void stop() { chances_ = 0; }

  std::uint64_t made = 0;

 private:
  void copy() {
    if (left_ != 0) {
      if (left_ == 1) settle();
      if (left_ != 0) --left_;
      return;
    }
    if (rng_() % 1'000'000 >= chances_) return;
    at_ = statics_[rng_() % statics_.size()];
    was_ = w_.mem.get<std::uint64_t>(at_);
    if (was_ == 0) return;
    put_ = rng_() % 3 == 0 ? was_ + 0x40 : 0;
    w_.mem.put<std::uint64_t>(at_, put_);
    left_ = 1 + rng_() % 40;
    ++made;
  }

  FakeWorld& w_;
  std::mt19937 rng_;
  std::uint32_t chances_;
  std::vector<std::uint64_t> statics_;
  std::uint64_t at_ = 0, was_ = 0, put_ = 0;
  std::uint32_t left_ = 0;
};

// Somebody to talk with: the tests' invented Wren on the first character's row, three metres off.
std::vector<en::core::ContentFile> with_wren() {
  std::vector<en::core::ContentFile> files = en::core::builtin_content();
  files.push_back({"identity/personas.toml", R"toml(schema = 1
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [ { param = 4100, form = "default", verified = true } ]
)toml",
                   en::core::ContentOrigin::Override});
  files.push_back({"personas/wren.toml", R"toml(id = "wren"
schema = 1
display_name_fallback = "Wren"
register = "colloquial"
pronouns = "she"
deflections = ["Not today.", "Ask the wind.", "That is mine to keep."]
[[stages]]
id = "base"
when = "true"
road = "You mend nets by the ford."
at = "limgrave"
state = "awake"
)toml",
                   en::core::ContentOrigin::Override});
  return files;
}

}  // namespace

TEST_CASE("seam: a start, a journey, a quit and a second character, whose sheet comes a second late") {
  Both b;
  Start& r = b.r;
  r.title();
  r.seconds(8);
  CHECK(b.core.state().phase == Phase::Title);
  CHECK(b.core.state().dormant);
  r.load();
  r.seconds(10);
  CHECK_MESSAGE(b.awake_for("Tess Wayfarer"), b.how());
  r.load(5);
  r.seconds(10);
  CHECK_MESSAGE(b.awake_for("Tess Wayfarer"), b.how());
  CHECK(b.core.state().playthroughs == 1);  // a journey is no new playthrough
  r.title();
  r.seconds(8);
  CHECK(b.core.state().phase == Phase::Title);
  CHECK_FALSE(b.core.playthrough().has_value());
  r.load(5);
  r.seconds(1);
  r.put_name(u"Second");
  r.seconds(10);
  CHECK_MESSAGE(b.awake_for("Second"), b.how());
}

TEST_CASE("seam: in a good world any manager may be gone for a while, and EldenNet is awake again") {
  for (const double gone : {0.1, 0.4, 2.0}) {
    for (const char* const item : kManagers) {
      CAPTURE(gone);
      CAPTURE(std::string(item));
      Both b;
      b.r.good_world();
      b.r.w.hide({item});
      b.r.seconds(gone);
      b.r.w.show();
      b.r.seconds(10);
      CHECK_MESSAGE(b.awake_for("Tess Wayfarer"), b.how());
      CHECK(b.core.state().playthroughs == 1);
    }
  }
}

TEST_CASE("seam: a number of the screen or the HUD that no round has met does not end the world") {
  for (const char* const item : {"menus", "hud"}) {
    CAPTURE(std::string(item));
    Both b;
    b.r.good_world();
    bool left = false;
    b.after = [&] { left = left || b.core.state().phase != Phase::InWorld; };
    const std::uint64_t at = b.r.w.instance(item) + 0x8;
    const auto was = b.r.w.mem.get<std::uint32_t>(at);
    b.r.w.mem.put<std::uint32_t>(at, 9);
    b.r.seconds(2);
    b.r.w.mem.put<std::uint32_t>(at, was);
    b.r.seconds(10);
    CHECK_FALSE(left);
    CHECK_MESSAGE(b.awake_for("Tess Wayfarer"), b.how());
  }
}

TEST_CASE("seam: what the game changes while it is read does not put EldenNet to sleep") {
  // One reading in a hundred, in a quiet quarter of an hour. Each dropped one would be a gap, and a gap shuts the gate
  // for five seconds (ARCH §5.1): it would be awake for little more than half of the time.
  Both b;
  Start& r = b.r;
  r.good_world();
  const std::uint64_t slot = r.w.at("st_characters");
  const std::uint64_t manager = r.w.instance("characters");
  std::mt19937 rng(7);
  int torn_now = 0;
  r.w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (torn_now == 2) {  // the game puts it back
      r.w.mem.put<std::uint64_t>(slot, manager);
      torn_now = 0;
    }
    if (torn_now == 1 && address == slot) torn_now = 2;  // seen changed by the look at the end of the reading
    if (torn_now == 0 && address == r.w.near && rng() % 100 == 0) {
      torn_now = 1;
      r.w.mem.put<std::uint64_t>(slot, 0);
    }
  };
  std::uint64_t asleep = 0;
  b.after = [&] { asleep += b.awake() ? 0 : 1; };
  const std::uint64_t torn = r.task.status().torn.load();
  r.seconds(900);
  r.w.sys->fake_copier().before_copy = nullptr;
  CHECK(r.task.status().torn.load() > torn + 50);
  CHECK(asleep == 0);
}

TEST_CASE(
    "seam: random starts, loads and quits, with others about and hiccups: never a call beside others, awake at the "
    "end") {
  std::uint64_t calls = 0, wrong = 0, flickers = 0;
  for (std::uint32_t seed = 1; seed <= 60; ++seed) {
    CAPTURE(seed);
    std::mt19937 rng(seed);
    const auto roll = [&](std::size_t n) { return static_cast<std::size_t>(rng() % n); };
    Both b(seed % 2 == 0);
    Start& r = b.r;
    Flicker flicker(r.w, seed, seed % 3 == 0 ? 5000 : seed % 3 == 1 ? 500 : 0);
    enum class Where { Nothing, Title, Loading, World } where = Where::Nothing;
    std::size_t players = 0;
    b.after = [&] {
      const bool fine = where == Where::Title || (where == Where::World && players == 1);
      calls += b.allowed ? 1 : 0;
      wrong += b.allowed && !fine ? 1 : 0;
    };
    const auto steps = [&](std::size_t n) {
      for (; n != 0; --n) {
        r.steps(1);
        flicker.settle();
      }
    };
    const std::uint64_t roster = r.w.instance("characters");
    const std::uint64_t set = r.w.mem.alloc(0x100);
    const auto put_players = [&](std::size_t n) {
      players = n;
      for (std::size_t i = 0; i < 4; ++i)
        r.w.mem.put<std::uint64_t>(set + 8 * i, i >= n ? 0 : i == 0 ? r.w.player : r.w.npcs[i]);
      r.w.mem.put<std::uint64_t>(roster + 0x38, set);
      r.w.mem.put<std::uint32_t>(roster + 0x40, 4);
    };
    constexpr std::array<const char16_t*, 3> kNames = {u"One", u"Two", u"Three"};
    constexpr std::array<std::string_view, 3> kTold = {"One", "Two", "Three"};
    std::size_t who = 0;
    const auto title = [&] {
      where = Where::Title;
      r.title();
      who = roll(3);
      r.put_name(kNames[who]);
    };
    const auto loading = [&] {
      where = Where::Loading;
      r.w.loading();
      steps(3 + roll(200));
    };
    const auto world = [&](std::size_t n) {
      where = Where::World;
      r.w.show();
      r.w.world();
      put_players(n);
    };

    for (const char* const m : kManagers) r.w.hide({m});
    steps(roll(90));
    r.w.show();
    title();
    steps(roll(200));
    for (int part = 0; part < 6; ++part) {
      if (where == Where::Title || roll(3) != 0) {
        loading();
        world(roll(4) == 0 ? 2 + roll(2) : 1);
      } else {
        title();
      }
      for (int k = 0; k < 4; ++k) {
        const char* const manager = kManagers[roll(kManagers.size())];
        const std::string_view item = manager;
        const std::size_t what =
            roll(6);  // gone, or of an unknown number, for a while; a player comes or goes; nothing
        const bool gone = what == 0;
        const bool odd = what == 1 && (item == "menus" || item == "hud");
        const std::uint64_t at = odd ? r.w.instance(manager) + 0x8 : 0;
        const std::uint32_t was = odd ? r.w.mem.get<std::uint32_t>(at) : 0;
        if (gone) r.w.hide({manager});
        if (odd) r.w.mem.put<std::uint32_t>(at, 9);
        if (what == 2 && where == Where::World) put_players(1 + roll(2));
        steps(roll(2) == 0 ? 1 + roll(12) : 30 + roll(200));
        if (odd) r.w.mem.put<std::uint32_t>(at, was);
        const bool not_at_title =
            item == "characters" || item == "hud" || item == "game_state" || item == "world_clock";
        if (gone && !(where == Where::Title && not_at_title)) r.w.show({manager});
      }
    }
    if (where == Where::Title) loading();
    world(1);
    flicker.stop();
    steps(20 * 30);
    flickers += flicker.made;
    CHECK_MESSAGE(b.awake_for(kTold[who]), b.how());
  }
  CHECK(wrong == 0);
  CHECK(calls > 10'000);  // and it was awake for much of the time
  CHECK(flickers > 1'000);
}

TEST_CASE("seam: the shipped content's flags, in a tree as large as the game's, with many characters near") {
  // Three groups in the rig's tree hid what the game's would do: a flag frame looks for each group from the root, and a
  // reading that runs out of copies is dropped whole. One in four was, and the gate never opened.
  // With the old budget it wakes all the same, and tells the flags once it has remembered where they are.
  const std::uint32_t shipped = own_thread_backend().budget.copies;
  for (const auto& [many, copies] : {std::pair{false, shipped}, {true, shipped}, {false, 512u}, {true, 512u}}) {
    CAPTURE(many);
    CAPTURE(copies);
    BackendOptions backend = own_thread_backend();
    backend.budget.copies = copies;
    Both b(true, backend);
    Start& r = b.r;
    REQUIRE(b.core.load_content(en::core::builtin_content(), en::core::Realm::Game).empty());
    const std::vector<std::uint32_t>& ids = b.core.watch_list().ids;
    REQUIRE(ids.size() > 100);
    flags_as_many_as_the_games(r.w, ids);
    const std::size_t people = many ? 48 : r.w.npcs.size();  // as many as a reading looks at
    for (std::size_t i = 0; r.w.npcs.size() < people; ++i) r.w.npcs.push_back(r.w.npcs[i]);
    r.title();
    r.seconds(5);
    r.load();
    for (std::size_t i = 0; i < people; ++i)
      r.w.mem.put<float>(r.w.near + 0x10 * i + 8, 3.0F + 0.5F * static_cast<float>(i));
    // The most copies of a reading, and of one without the flags; the list that the last flags are of.
    std::uint32_t most = 0, plain = 0, told = 0;
    b.after = [&] {
      const std::uint32_t took = r.task.backend().reader().copies();
      most = std::max(most, took);
      if (!r.io.last().flags) plain = std::max(plain, took);
      if (r.io.last().flags) told = r.io.last().flags->watch_version;
    };
    r.seconds(10);
    CHECK_MESSAGE(b.awake_for("Tess Wayfarer"), b.how());
    int asleep = 0;
    const std::uint32_t most_at_first = most;
    most = plain = 0;
    for (int i = 0; i < 30 * 30; ++i) {
      r.steps(1);
      asleep += b.awake() ? 0 : 1;
    }
    CHECK(asleep == 0);
    const TaskStatus& st = r.task.status();
    CHECK(st.abandoned.load() < 5);  // a load's second sighting, and no more
    if (many && copies != shipped) {
      CHECK(st.flags_short.load() > 80);  // no room for them beside so many: given up, and the reading stands
      continue;
    }
    CHECK(st.flag_frames.load() > 80);  // one in four of some ten a second
    CHECK(told == b.core.watch_list().version);
    // The nodes are remembered: a group costs its node and its block, and one of them the way from the root as well. The
    // groups are the list's own: a flag's number without its last three digits.
    std::vector<std::uint32_t> groups;
    for (const std::uint32_t id : ids) groups.push_back(id / 1000);
    std::sort(groups.begin(), groups.end());
    groups.erase(std::unique(groups.begin(), groups.end()), groups.end());
    CHECK_MESSAGE(most <= plain + 2 * groups.size() + 24, most);
    // As much again to spare: the tables grow, and the game's tree is no flatter than this one.
    CHECK_MESSAGE(std::max(most, most_at_first) * 2 <= shipped, most_at_first);
  }
}

TEST_CASE("seam: the talk key opens the box on whoever stands there, in a look that caught the near list out of order") {
  // The reader runs beside the game, whose list of who is near is filled anew and then sorted (K1150, K1155).
  Both b;
  Start& r = b.r;
  REQUIRE(b.core.load_content(with_wren(), en::core::Realm::Game).empty());
  (void)b.step(CoreInput{en::proto::NetHealth{true}});
  const std::uint64_t roster = r.w.instance("characters");
  r.w.mem.put<std::uint64_t>(r.w.instance("hud") + 0x10, 0);  // no boss's bar
  r.good_world();
  r.seconds(5);
  const auto entry = [&](std::uint64_t i, std::uint64_t body, float far) {
    r.w.mem.put<std::uint64_t>(r.w.near + 0x10 * i, body);
    r.w.mem.put<float>(r.w.near + 0x10 * i + 0x8, far);
  };
  std::string what = "opened";
  SUBCASE("the list in order") {}
  SUBCASE("one far off stands first") {
    entry(0, r.w.npcs[2], 90.0F);
    entry(1, r.w.npcs[1], 7.0F);
    entry(2, r.w.npcs[0], 3.0F);
  }
  SUBCASE("they are not on it yet") {
    entry(0, r.w.npcs[1], 7.0F);
    entry(1, r.w.npcs[2], 11.0F);
    r.w.mem.put<std::uint64_t>(roster + 0x28, r.w.near + 0x20);
  }
  SUBCASE("the list is empty") { r.w.mem.put<std::uint64_t>(roster + 0x28, r.w.near); }
  SUBCASE("they have gone for good") {
    r.w.mem.put<std::uint64_t>(roster + 0x28, r.w.near);
    r.seconds(1);
    what = "free";  // a box with nobody in it (O255)
  }
  const std::uint64_t looks = r.io.published;
  while (r.io.published == looks) r.steps(1);  // one look at it as it now stands
  const Outputs out = b.step(CoreInput{en::proto::UiEvent{en::proto::UiEvent::OpenChat{en::proto::OpenVia::TalkKey}}});
  REQUIRE(out.key.has_value());
  CHECK_MESSAGE(out.key->what == what, out.key->what);
  CHECK(out.key->who == (what == "opened" ? "wren" : ""));
  CHECK(out.ui.chat.view == en::proto::BoxView::Open);
}
