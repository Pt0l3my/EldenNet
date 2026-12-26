#pragma once
// Tools › Devkit's facts for the tests and the previews: the reader open on an invented build, all of it readable,
// with an invented text shown, invented maps, an invented icon and an invented model.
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
  using Own = DevkitOwnWords;
  f.own.known = true;
  f.own.files = 300, f.own.words = 420'000, f.own.texts = 9'000;
  f.own.lines = f.own.names = 1;
  f.own.places = {{"personas/an_invented_one.toml", 40, 12, 7, 2, Own::Kind::Part},
                  {"encyclopedia/an_invented_place.toml", 3, 1, 6, 1, Own::Kind::Name}};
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
  f.models.known = true;
  f.models.count = 12;
  f.models.first = 40;
  f.models.views = 1;
  DevkitModels::Shown model;
  model.ask = {50, std::nullopt, 3, 1};
  model.has = true;
  model.before = 40;
  model.after = 60;
  model.size = {1'204, 2'050, 800};
  model.triangles = 1'500;
  model.pieces = {{DevkitFault::None, 700, 1'200, true}, {DevkitFault::None, 160, 300}};
  f.models.shown = std::move(model);
  return f;
}

}  // namespace en::overlay::test
