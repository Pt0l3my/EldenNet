// When a change in a watched folder is acted on (settle.hpp; ARCH §11.6).
#include <doctest.h>

#include "en/shell/settle.hpp"

using en::shell::Settle;

TEST_CASE("settle: half a second after the last change, five after the first at the latest") {
  Settle s;
  CHECK_FALSE(s.due());
  CHECK_FALSE(s.take(10'000));
  s.changed(1'000);
  CHECK(s.due() == 1'500);
  s.changed(1'400);
  CHECK(s.due() == 1'900);
  CHECK_FALSE(s.take(1'899));
  CHECK(s.take(1'900));
  CHECK_FALSE(s.due());  // taken: nothing more until the next change
  CHECK_FALSE(s.take(9'000));

  for (std::uint64_t t = 20'000; t <= 26'000; t += 300) s.changed(t);
  CHECK(s.due() == 25'000);  // a folder that never rests is read all the same
  CHECK(s.take(25'000));
  s.changed(26'300);
  CHECK(s.due() == 26'800);
}
