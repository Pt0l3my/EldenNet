// The game's own filmed scenes, told by the camera's angle and place (scene.hpp; DESIGN §8.7).
#include <doctest.h>

#include "en/core/scene.hpp"

namespace en::core {
namespace {

// Looks ten a second, as the reader's own thread gives them: the camera's angle and how far it is from the
// Tarnished's head, who stands or walks along x.
struct Film {
  FilmedScene scene;
  Mono t = 1000;
  float x = 0;

  bool look(float fov, float away, float step = 0, bool camera = true, bool player = true) {
    t += 100;
    x += step;
    proto::WorldSnapshot s;
    s.mono_ms = t;
    if (player) {
      s.player.emplace();
      s.player->pos = {x, 5.0f, 0.0f};
    }
    if (camera) {
      proto::CameraView c;
      c.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 5.0f + kSceneHeadM, away, 1};
      c.fov_rad = fov;
      c.aspect = 16.0f / 9.0f;
      s.camera = c;
    }
    return scene.look(s);
  }
  // How many of the next `n` looks were held.
  int held(int n, float fov, float away, float step = 0, bool camera = true) {
    int k = 0;
    for (int i = 0; i < n; ++i) k += look(fov, away, step, camera) ? 1 : 0;
    return k;
  }
};

constexpr float kPlay = 0.84f;    // the narrowest seen in play
constexpr float kFilmed = 0.35f;  // most of the filmed scene on the tape

TEST_CASE("scene: the game's narrow camera far from the Tarnished is a filmed scene, and a second more") {
  Film f;
  CHECK(f.held(50, kPlay, 4.0f) == 0);  // play, standing or not
  CHECK(f.held(50, kPlay, 4.0f, 0.4f) == 0);
  CHECK(f.held(3, kFilmed, 9.0f) == 0);  // not before it has held for 0.3 s
  CHECK(f.held(400, kFilmed, 9.0f) == 400);
  CHECK(f.held(10, 0.05f, 30.0f) == 10);  // narrower still, on a face far away
  CHECK(f.held(20, kPlay, 4.0f) == 11);   // the look that ends it, and a second more
  CHECK(f.held(50, kPlay, 4.0f) == 0);
}

TEST_CASE("scene: the angle alone is none: a drawn bow, and a camera that comes near for a moment") {
  Film f;
  CHECK(f.held(100, 0.5f, 1.2f) == 0);  // over the Tarnished's shoulder, for as long as it likes
  CHECK(f.held(2, 0.5f, 3.0f) == 0);    // swinging out for 0.2 s is none either
  CHECK(f.held(20, 0.5f, 1.2f) == 0);
  CHECK(f.held(2, 0.5f, 3.0f) == 0);  // nor do two such add up

  Film g;
  CHECK(g.held(20, kFilmed, 9.0f) == 17);
  CHECK(g.held(10, kFilmed, 1.0f) == 10);  // a cut to the Tarnished's own face
  CHECK(g.held(20, kFilmed, 9.0f) == 20);
  CHECK(g.held(40, kFilmed, 1.0f) == 21);  // it stays there: over after a second, and one more is held
}

TEST_CASE("scene: whoever walks about in a narrow view is playing, until the view widens") {
  Film f;
  CHECK(f.held(10, 0.6f, 4.0f) == 7);  // a player's own narrow view, standing: taken for a scene
  CHECK(f.held(40, 0.6f, 4.0f, 0.3f) == 19);  // until they have walked for two seconds
  CHECK(f.held(100, 0.6f, 4.0f) == 0);        // and then never, standing again included
  CHECK(f.held(5, kPlay, 4.0f) == 0);
  CHECK(f.held(10, 0.6f, 4.0f) == 7);  // a new narrow stretch is judged anew

  Film g;  // the game placing them elsewhere in the scene, and a body's breath, are no walking
  CHECK(g.held(10, kFilmed, 9.0f) == 7);
  for (int i = 0; i < 40; ++i) CHECK(g.look(kFilmed, 9.0f, i % 2 == 0 ? 12.0f : -12.0f));
  CHECK(g.held(100, kFilmed, 9.0f, 0.01f) == 100);
}

TEST_CASE("scene: a look without a camera changes nothing for a second; without the Tarnished none begins") {
  Film f;
  CHECK(f.held(20, kFilmed, 9.0f) == 17);
  CHECK(f.held(5, 0, 0, 0, false) == 5);
  CHECK(f.held(5, kFilmed, 9.0f) == 5);
  CHECK(f.held(40, 0, 0, 0, false) == 21);  // the camera gone for good: over after a second, and one more is held

  Film g;
  int held = 0;
  for (int i = 0; i < 30; ++i) held += g.look(kFilmed, 9.0f, 0, true, false) ? 1 : 0;
  CHECK(held == 0);

  Film h;
  CHECK(h.held(20, kFilmed, 9.0f) == 17);
  h.scene.clear();  // a loading screen
  CHECK(h.held(3, kFilmed, 9.0f) == 0);
}

}  // namespace
}  // namespace en::core
