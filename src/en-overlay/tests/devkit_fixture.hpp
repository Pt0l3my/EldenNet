#pragma once
// Tools › Devkit's facts for the tests and the previews: the reader open on an invented build, all of it readable.
#include "en/overlay/devkit.hpp"

namespace en::overlay::test {

inline DevkitFacts devkit_fixture() {
  DevkitFacts f;
  f.state = DevkitFacts::State::Open;
  f.version = {{3, 14, 15, 0}};
  f.archives = f.usable = 9;
  f.lowered = true;
  f.checked = true;
  f.millis = 420;
  return f;
}

}  // namespace en::overlay::test
