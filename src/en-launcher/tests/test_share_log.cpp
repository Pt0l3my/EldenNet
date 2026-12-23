// A log as it leaves the PC (share_log.hpp; O228): invented paths and names.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/launcher/share_log.hpp"

using namespace en::launcher;

namespace {
const std::vector<std::string> kNames = {"Someone", "DESK-01", "Zo\xC3\xAB"};
bool withheld(const std::string& line) {
  const SharedLog out = log_to_share(line, kNames);
  return out.withheld == 1 && out.text == kWithheldLine;
}
}  // namespace

TEST_CASE("a log to share: a line with a path, an address, an account or a name is withheld") {
  for (const char* line : {
           "LAUNCHER x file=C:\\Games\\a.dll t=1", "LAUNCHER x file=\"d:/games/a\"", "e:\\", "x \\\\server\\share",
           "x /home/", "x /Users/", "x \\Users\\", "x url=http://example.invalid/", "x id=76561190000000001",
           "x who=someone t=2", "SOMEONE", "x (Someone)", "x pc=desk-01", "x who=Zo\xC3\xAB."}) {
    CAPTURE(line);
    CHECK(withheld(line));
  }
}

TEST_CASE("a log to share: everything else stays, byte for byte") {
  const std::string log =
      "LAUNCHER begin version=0.1.0-lodestar.52 action=start t=2\r\n"
      "LAUNCHER read report=lodestar-found.json lint=clean problems=0 bytes=79299\r\n"
      "The time is 12:30, and a:b; someones, xSomeone and Some one are no names of ours\n"
      "x id=765611900000000012 n=7656119000000000 hash=5ef98124451b606d\n"
      "%APPDATA%\\EldenNet\\probe\n"
      "\n"
      "no line's end";
  const SharedLog out = log_to_share(log, kNames);
  CHECK(out.withheld == 0);
  CHECK(out.text == log);
  CHECK(log_to_share("", kNames).text.empty());
}

TEST_CASE("a log to share: the lines round a withheld one keep their places") {
  const SharedLog out = log_to_share("one\nC:\\a\ntwo\nx someone\n", kNames);
  CHECK(out.withheld == 2);
  const std::string gap(kWithheldLine);
  CHECK(out.text == "one\n" + gap + "\ntwo\n" + gap + "\n");
  // A name of one letter is not looked for: it would withhold half the log.
  CHECK(log_to_share("x a=1\n", std::vector<std::string>{"a", ""}).withheld == 0);
}
