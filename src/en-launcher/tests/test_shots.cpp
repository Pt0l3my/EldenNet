// The foes watch's pictures (shots.hpp): which moment gets one, the caps, the names, the size.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "en/launcher/shots.hpp"
#include "en/proto/watch.hpp"

using namespace en::launcher;
namespace w = en::proto::watch;

TEST_CASE("shots: no limit by the second (K279), only a floor, and a moment inside it is counted as the rate's") {
  ShotPlan plan;
  CHECK(plan.ask(w::kMomentFlag, 10'000, true) == ShotVerdict::Take);
  plan.took(10'000, 50'000);
  CHECK(plan.ask(w::kMomentEpisodeClose, 10'040, true) == ShotVerdict::Rate);
  CHECK(plan.ask(w::kMomentMenu, 10'099, true) == ShotVerdict::Rate);
  CHECK(plan.ask(w::kMomentMenu, 10'100, true) == ShotVerdict::Take);
  plan.took(10'100, 60'000);
  CHECK(plan.counts().taken == 2);
  CHECK(plan.counts().rate == 2);
  CHECK(plan.counts().bytes == 110'000);
  plan.missed(3);
  CHECK(plan.counts().rate == 5);
}

TEST_CASE("shots: nothing while the game's window is not in front, counted and not pictured") {
  ShotPlan plan;
  CHECK(plan.ask(w::kMomentFlag, 1'000, false) == ShotVerdict::Away);
  CHECK(plan.ask(w::kMomentTest, 2'000, false) == ShotVerdict::Away);
  CHECK(plan.counts().away == 2);
  CHECK(plan.counts().taken == 0);
  CHECK(plan.ask(w::kMomentFlag, 2'100, true) == ShotVerdict::Take);  // none was taken: the rate does not hold it
}

TEST_CASE("shots: the run's cap in number, with a reserve kept for a flag's change and the player's health") {
  ShotLimits limits;
  limits.most = 5;
  limits.reserve = 2;
  ShotPlan plan(limits);
  std::uint64_t now = 0;
  for (int i = 0; i < 3; ++i) {
    now += 2'000;
    REQUIRE(plan.ask(w::kMomentEpisodeOpen, now, true) == ShotVerdict::Take);
    plan.took(now, 1'000);
  }
  now += 2'000;
  CHECK(plan.ask(w::kMomentEpisodeOpen, now, true) == ShotVerdict::Cap);  // the kind's own: three of five
  CHECK(plan.ask(w::kMomentMenu, now, true) == ShotVerdict::Cap);
  CHECK(plan.ask(w::kMomentLead, now, true) == ShotVerdict::Cap);
  CHECK(plan.ask(w::kMomentEpisode, now, true) == ShotVerdict::Cap);
  CHECK(plan.ask(w::kMomentFlag, now, true) == ShotVerdict::Take);
  plan.took(now, 1'000);
  now += 2'000;
  CHECK(plan.ask(w::kMomentHealthZero, now, true) == ShotVerdict::Take);
  plan.took(now, 1'000);
  now += 2'000;
  CHECK(plan.ask(w::kMomentFlag, now, true) == ShotVerdict::Cap);  // the run's: five of five
  CHECK(plan.ask(w::kMomentFlag, now, false) == ShotVerdict::Cap);  // the cap is said before the window
  CHECK(plan.counts().taken == 5);
  CHECK(plan.counts().cap == 6);
  CHECK(plan.counts().away == 0);
}

TEST_CASE("shots: the run's cap in size, whichever comes first") {
  ShotLimits limits;
  limits.bytes_most = 2'500;
  ShotPlan plan(limits);
  CHECK(plan.ask(w::kMomentFlag, 1'000, true) == ShotVerdict::Take);
  plan.took(1'000, 1'500);
  CHECK(plan.ask(w::kMomentFlag, 3'000, true) == ShotVerdict::Take);
  plan.took(3'000, 1'500);
  CHECK(plan.ask(w::kMomentFlag, 5'000, true) == ShotVerdict::Cap);
  CHECK(plan.counts().bytes == 3'000);
}

TEST_CASE("shots: the limits Engine ruled (K279): 1,200 and 300 MiB a run, a floor of 100 ms, 1,920 pixels") {
  const ShotLimits limits;
  CHECK(limits.most == 1200);
  CHECK(limits.bytes_most == 300ull * 1024 * 1024);
  CHECK(limits.gap_ms == 100);
  CHECK(limits.side == 1920);
  CHECK(limits.reserve == 60);
  // The reserve is for a flag's change and the main player's health at nothing: the two new kinds have none.
  ShotLimits small;
  small.most = 3;
  small.reserve = 2;
  ShotPlan plan(small);
  REQUIRE(plan.ask(w::kMomentSteady, 1'000, true) == ShotVerdict::Take);
  plan.took(1'000, 10);
  CHECK(plan.ask(w::kMomentSteady, 2'000, true) == ShotVerdict::Cap);
  CHECK(plan.ask(w::kMomentAfter, 2'000, true) == ShotVerdict::Cap);
  CHECK(plan.ask(w::kMomentFlag, 2'000, true) == ShotVerdict::Take);
}

TEST_CASE("shots: no picture while the round reads the system page, counted by a reason of its own (K279)") {
  ShotPlan plan;
  CHECK(plan.ask(w::kMomentMenu, 1'000, true, true) == ShotVerdict::Private);
  CHECK(plan.ask(w::kMomentFlag, 1'200, true, true) == ShotVerdict::Private);
  CHECK(plan.ask(w::kMomentTest, 1'300, false, true) == ShotVerdict::Private);  // said before the window, and the caps
  CHECK(plan.counts().kept_back == 3);
  CHECK(plan.counts().away == 0);
  CHECK(plan.counts().taken == 0);
  CHECK(plan.ask(w::kMomentMenu, 1'400, true, false) == ShotVerdict::Take);
  plan.took(1'400, 700);
  // A picture written and deleted again is no longer one taken; the moment is counted as kept back.
  plan.untook(700);
  CHECK(plan.counts().taken == 0);
  CHECK(plan.counts().bytes == 0);
  CHECK(plan.counts().kept_back == 4);
  plan.untook(5);  // nothing to take back: nothing goes below nothing
  CHECK(plan.counts().taken == 0);
  CHECK(plan.counts().bytes == 0);
  plan.waited(2, ShotVerdict::Private);
  CHECK(plan.counts().kept_back == 7);
  CHECK_FALSE(shot_kept_back_text().empty());
  CHECK(shot_blind_text().find("No picture is taken in this run") != std::string::npos);
  CHECK(shot_blind_text() != shot_kept_back_text());
  CHECK(shot_list_none_text(true).find("no picture is taken") != std::string::npos);
  CHECK(shot_list_none_text(false).find("the title") != std::string::npos);
}

TEST_CASE("shots: a picture is held until the round's next look, and deleted if that look reads the system page") {
  ShotHold hold;
  std::array<ShotHeld, ShotHold::kMost> out{};
  // Taken while the look count stood at 7: the same count settles nothing, whatever the bit.
  REQUIRE(hold.add(1, 7, 100));
  CHECK(hold.settle(7, true, out) == 0);
  CHECK(hold.size() == 1);
  // The next look reads no system page: it stays, and leaves the hold.
  CHECK(hold.settle(8, false, out) == 0);
  CHECK(hold.size() == 0);
  // Two taken at 8; look 9 reads the system page: both are to delete.
  REQUIRE(hold.add(2, 8, 200));
  REQUIRE(hold.add(3, 8, 300));
  REQUIRE(hold.add(4, 9, 400));  // taken after look 9 itself: waits for look 10
  CHECK(hold.settle(9, true, out) == 2);
  CHECK(out[0].id == 2);
  CHECK(out[0].bytes == 200);
  CHECK(out[1].id == 3);
  CHECK(hold.size() == 1);
  // The count may jump (the launcher turns less often than the round looks): any later look settles.
  CHECK(hold.settle(14, true, out) == 1);
  CHECK(out[0].id == 4);
  CHECK(hold.size() == 0);
  // No room: said, and nothing is held.
  for (std::uint32_t i = 0; i < ShotHold::kMost; ++i) REQUIRE(hold.add(10 + i, 20, 1));
  CHECK_FALSE(hold.add(99, 20, 1));
  CHECK(hold.settle(21, true, out) == ShotHold::kMost);
  CHECK(hold.size() == 0);
}

TEST_CASE("shots: a picture shows the game's drawn image: the sides of a window wider than 16:9 are cut (K279)") {
  // Sixteen to nine, and narrower or taller: the whole inside.
  CHECK(shot_image(1920, 1080).left == 0);
  CHECK(shot_image(1920, 1080).right == 1920);
  CHECK(shot_image(1920, 1080).bottom == 1080);
  CHECK(shot_image(1280, 1024).left == 0);
  CHECK(shot_image(1280, 1024).right == 1280);
  CHECK(shot_image(1080, 1920).right == 1080);
  CHECK(shot_image(1080, 1920).bottom == 1920);
  // Wider: the middle, as wide as the height asks for.
  CHECK(shot_image(2560, 1080).left == 320);
  CHECK(shot_image(2560, 1080).right == 2240);
  CHECK(shot_image(2560, 1080).top == 0);
  CHECK(shot_image(2560, 1080).bottom == 1080);
  CHECK(shot_image(3440, 1440).left == 440);
  CHECK(shot_image(3440, 1440).right == 3000);
  CHECK(shot_image(1300, 720).left == 10);
  CHECK(shot_image(1300, 720).right == 1290);
  // A width that does not split evenly: the odd pixel stays on the right side, outside.
  CHECK(shot_image(1283, 720).left == 1);
  CHECK(shot_image(1283, 720).right == 1281);
  // Nothing to picture.
  CHECK(shot_image(0, 720).right == 0);
  CHECK(shot_image(1280, 0).bottom == 0);
}

TEST_CASE("shots: the test picture keeps to the caps but not to the rate, and a failed one is counted") {
  ShotPlan plan;
  CHECK(plan.ask(w::kMomentTest, 5'000, true) == ShotVerdict::Take);
  plan.took(5'000, 1'000);
  CHECK(plan.ask(w::kMomentTest, 5'100, true) == ShotVerdict::Take);
  plan.failed();
  CHECK(plan.counts().failed == 1);
  CHECK(plan.counts().taken == 1);
}

TEST_CASE("shots: a file's name is the round's time and our own label, nothing else") {
  CHECK(shot_name(12'345, w::kMomentFlag) == "shot-000012345-flag.jpg");
  CHECK(shot_name(0, w::kMomentTest) == "shot-000000000-test.jpg");
  CHECK(shot_name(7'200'000, w::kMomentEpisodeClose) == "shot-007200000-episode_close.jpg");
  CHECK(shot_name(1'234'567'890'123ull, w::kMomentMenu) == "shot-1234567890123-menu.jpg");
  CHECK(shot_name(5, 77) == "shot-000000005-moment.jpg");
  CHECK(is_shot_name("shot-000012345-flag.jpg"));
  CHECK(is_shot_name("shot-1234567890123-menu.jpg"));
  CHECK(is_shot_name("shot-000000005-moment.jpg"));
  CHECK_FALSE(is_shot_name("shot-000012345-flag.png"));
  CHECK_FALSE(is_shot_name("shot-12345-flag.jpg"));
  CHECK_FALSE(is_shot_name("shot-000012345-holiday.jpg"));
  CHECK_FALSE(is_shot_name("shot-000012345-.jpg"));
  CHECK_FALSE(is_shot_name("photo-000012345-flag.jpg"));
  CHECK_FALSE(is_shot_name("lodestar-found.json"));
  CHECK_FALSE(is_shot_name(""));
}

TEST_CASE("shots: the longer side is at most what is asked, the shape is kept and nothing is enlarged") {
  CHECK(shot_size(1920, 1080, 1920).width == 1920);
  CHECK(shot_size(1920, 1080, 1920).height == 1080);
  CHECK(shot_size(3840, 2160, 1920).width == 1920);
  CHECK(shot_size(3840, 2160, 1920).height == 1080);
  CHECK(shot_size(1280, 720, 1920).width == 1280);
  CHECK(shot_size(1920, 1080, 960).width == 960);
  CHECK(shot_size(1920, 1080, 960).height == 540);
  CHECK(shot_size(3840, 2160, 960).width == 960);
  CHECK(shot_size(3840, 2160, 960).height == 540);
  CHECK(shot_size(2560, 1080, 960).height == 405);
  CHECK(shot_size(1080, 1920, 960).width == 540);
  CHECK(shot_size(1080, 1920, 960).height == 960);
  CHECK(shot_size(800, 600, 960).width == 800);
  CHECK(shot_size(800, 600, 960).height == 600);
  CHECK(shot_size(960, 540, 960).width == 960);
  CHECK(shot_size(5000, 3, 960).height == 1);
  CHECK(shot_size(0, 600, 960).width == 0);
  CHECK(shot_size(800, 0, 960).height == 0);
}

TEST_CASE("shots: a picture of one colour throughout is blank, and one with anything in it is not") {
  const std::uint32_t width = 200, height = 100;
  const std::size_t stride = 600 + 4;
  std::vector<std::uint8_t> pixels(stride * height, 0);
  CHECK(shot_blank(pixels, width, height, stride));
  for (auto& v : pixels) v = 3;  // a dark grey that is not quite black: still one colour
  CHECK(shot_blank(pixels, width, height, stride));
  // A bright block of thirty by thirty pixels: the grid meets it.
  for (std::uint32_t y = 40; y < 70; ++y) {
    for (std::uint32_t x = 90; x < 120; ++x) pixels[stride * y + x * 3 + 1] = 200;
  }
  CHECK_FALSE(shot_blank(pixels, width, height, stride));
  CHECK(shot_blank({}, 0, 0, 0));
  CHECK(shot_blank(pixels, width, height + 1, stride));  // fewer bytes than the size says: no picture
  CHECK(shot_blank(pixels, width, height, 100));         // a stride below the row
}

TEST_CASE("shots: the tester is told where the test picture is by the system's own name for the folder") {
  const std::string text = shot_test_text(false, "probe\\shots");
  CHECK(text.find("%APPDATA%\\EldenNet\\probe\\shots\\shot-000000000-test.jpg") != std::string::npos);
  CHECK(text.find("Open it before you play") != std::string::npos);
  CHECK(text.find("overlay") == std::string::npos);
  CHECK(shot_ready_text("steps\\play-9-1\\shots").find("%APPDATA%\\EldenNet\\steps\\play-9-1\\shots ;") != std::string::npos);
  CHECK(shot_test_text(true, "probe\\shots").find("overlay") != std::string::npos);
  CHECK(shot_none_text().find("without pictures") != std::string::npos);
  CHECK(shot_covered_text().find("no picture is taken while it does") != std::string::npos);
  CHECK(text.find(":\\") == std::string::npos);  // no drive, no path of anyone's
}

TEST_CASE("shots: another window over the game's means no picture; an overlay is told apart (K268)") {
  const ShotRect inside{100, 50, 740, 410};
  const auto above = [](ShotRect r) {
    ShotAbove a;
    a.rect = r;
    a.shown = true;
    return a;
  };
  CHECK(shot_cover(inside, {}) == ShotCover::Clear);
  // Beside the game's window, or touching its edge: not over it.
  const std::vector<ShotAbove> beside = {above({740, 0, 1024, 300}), above({0, 0, 100, 768}),
                                         above({100, 410, 740, 500}), above({0, 0, 1024, 50})};
  CHECK(shot_cover(inside, beside) == ShotCover::Clear);
  // One pixel of it is enough.
  CHECK(shot_cover(inside, std::vector<ShotAbove>{above({739, 409, 900, 600})}) == ShotCover::Covered);
  CHECK(shot_cover(inside, std::vector<ShotAbove>{above({0, 0, 1024, 768})}) == ShotCover::Covered);
  // A window that is not drawn covers nothing: not shown, cloaked, minimised, of no size.
  ShotAbove hidden = above({0, 0, 1024, 768});
  hidden.shown = false;
  ShotAbove cloaked = above({0, 0, 1024, 768});
  cloaked.cloaked = true;
  ShotAbove small = above({0, 0, 1024, 768});
  small.minimised = true;
  const ShotAbove none = above({300, 300, 300, 400});
  CHECK(shot_cover(inside, std::vector<ShotAbove>{hidden, cloaked, small, none}) == ShotCover::Clear);
  // The game's own windows are the game's; the launcher's panel, once the system leaves it out of copies, is in none.
  ShotAbove own = above({0, 0, 1024, 768});
  own.games_own = true;
  ShotAbove panel = above({594, 0, 1024, 200});
  panel.left_out = true;
  CHECK(shot_cover(inside, std::vector<ShotAbove>{own, panel}) == ShotCover::Clear);
  panel.left_out = false;  // the system would not: the panel covers like any other window
  CHECK(shot_cover(inside, std::vector<ShotAbove>{own, panel}) == ShotCover::Covered);
  // A layered window (an overlay) does not stop the picture, and is told; a plain one beside it still stops it.
  ShotAbove overlay = above({0, 0, 1024, 768});
  overlay.layered = true;
  CHECK(shot_cover(inside, std::vector<ShotAbove>{overlay}) == ShotCover::Layered);
  CHECK(shot_cover(inside, std::vector<ShotAbove>{overlay, beside[0]}) == ShotCover::Layered);
  CHECK(shot_cover(inside, std::vector<ShotAbove>{overlay, above({0, 0, 200, 200})}) == ShotCover::Covered);
  CHECK(shot_cover(inside, std::vector<ShotAbove>{above({0, 0, 200, 200}), overlay}) == ShotCover::Covered);
  // A window of the game's of no size has no inside to cover or to picture.
  CHECK(shot_cover({10, 10, 10, 10}, std::vector<ShotAbove>{above({0, 0, 1024, 768})}) == ShotCover::Clear);
}

TEST_CASE("shots: a moment before the test picture is counted by what the test picture waits for") {
  ShotPlan plan;
  plan.waited(2, ShotVerdict::Away);
  plan.waited(3, ShotVerdict::Covered);
  plan.waited(4, ShotVerdict::Failed);
  plan.covered();
  CHECK(plan.counts().away == 2);
  CHECK(plan.counts().covered == 4);
  CHECK(plan.counts().failed == 4);
  CHECK(plan.counts().taken == 0);
  CHECK(plan.ask(w::kMomentFlag, 500, true) == ShotVerdict::Take);  // none was taken: the rate holds nothing
}

TEST_CASE("shots: the key that asks for a picture says what came of it, each end in words of its own") {
  std::vector<std::string> said;
  for (const ShotVerdict v : {ShotVerdict::Take, ShotVerdict::Rate, ShotVerdict::Cap, ShotVerdict::Away,
                              ShotVerdict::Covered, ShotVerdict::Private, ShotVerdict::Failed}) {
    const std::string text = shot_said_text(v);
    CHECK(text.size() <= 60);  // one line of the list
    CHECK(text.starts_with(v == ShotVerdict::Take ? "Picture kept." : "No picture: "));
    CHECK(std::find(said.begin(), said.end(), text) == said.end());
    said.push_back(text);
  }
}
