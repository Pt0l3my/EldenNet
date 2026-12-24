#pragma once
// Tools › Devkit's facts for the tests and the previews: the reader open on an invented build, all of it readable,
// with an invented text shown, invented maps and an invented icon.
#include <utility>

#include "en/overlay/devkit.hpp"

namespace en::overlay::test {

inline DevkitFacts devkit_fixture() {
  DevkitFacts f;
  f.state = DevkitFacts::State::Open;
  f.version = {{3, 14, 15, 0}};
  f.archives = f.usable = 9;
  f.lowered = true;
  f.opened = 1;
  f.checked = true;
  f.millis = 420;
  for (auto& binder : f.texts.binders) binder.known = true;
  f.texts.tables = {{DevkitBinder::Items, 10, 40, 30}, {DevkitBinder::Items, 11, 5, 0}, {DevkitBinder::Menus, 10, 3, 3}};
  DevkitTexts::Shown shown;
  shown.ask = {DevkitBinder::Items, 10, 1000};
  shown.has = DevkitTexts::Shown::Has::Text;
  shown.after = 1010;
  shown.text = "An invented text,\nin two lines.";
  f.texts.shown = std::move(shown);
  f.map.known = true;
  f.map.places = {700, 300, 1};
  f.pictures.known = true;
  f.pictures.count = 1200;
  f.pictures.first = 1;
  f.pictures.turn = 1;
  DevkitPictures::Shown picture;
  picture.ask = {100, 0};
  picture.has = true;
  picture.before = 99;
  picture.images = {{"an_invented_icon", "BC7", 1024, 1024, 3, 1, true}};
  f.pictures.shown = std::move(picture);
  return f;
}

}  // namespace en::overlay::test
