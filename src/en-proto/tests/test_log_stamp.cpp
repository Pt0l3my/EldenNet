// The stamp each row of the logs opens with (log_stamp.hpp).
#include <ostream>  // before doctest, which prints std::string_view through it
#include <string>

#include <doctest.h>

#include "en/proto/log_stamp.hpp"

using namespace en::proto;

TEST_CASE("a row's stamp: one form, taken off again, and a row without one as it is") {
  const LogTime at{2026, 3, 9, 1, 2, 5, 40};
  CHECK(time_text(at) == "2026-03-09 01:02:05.040");
  const std::string stamp = stamp_text(at);
  CHECK(stamp == "[2026-03-09 01:02:05.040] ");
  CHECK(stamp.size() == kStampForm.size());
  CHECK(stamped(stamp));
  CHECK(without_stamp(stamp + "ELDENNET boot t=0") == "ELDENNET boot t=0");
  CHECK(without_stamp("ELDENNET boot t=0") == "ELDENNET boot t=0");
  CHECK(without_stamp("[2026-03-09] ELDENNET boot t=0") == "[2026-03-09] ELDENNET boot t=0");
  CHECK_FALSE(stamped("[2026-03-09 01:02:05.040]"));  // cut short
  CHECK_FALSE(stamped(""));
}
