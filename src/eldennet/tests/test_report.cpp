// What a bug report must not hold of what the DLL knows (report.hpp): the names the PC knows its user and itself by,
// the playthrough's name and the player's own servers, and the saved file's name. Every name here is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/shell/report.hpp"
#include "en/shell/workshop.hpp"

using namespace en::shell;

TEST_CASE("report: the names looked for: whole, and each word of one of several, longest first; none that names nobody") {
  CHECK(report_names({"wick", "LANTERN-7741", "LANTERN-7741", "Wick Lanternson"}) ==
        std::vector<std::string>{"Wick Lanternson", "LANTERN-7741", "Lanternson", "wick"});
  CHECK(report_names({"User", "PC", "", "x", "Owner", "WORKGROUP"}).empty());
  CHECK(report_names({"Jo of Mere"}) == std::vector<std::string>{"Jo of Mere", "Mere"});  // no "Jo" and no "of" alone
}

TEST_CASE("report: a server's host, of its base address; this PC's own is none") {
  CHECK(report_host("http://llm.lantern.example:8080/v1") == "llm.lantern.example");
  CHECK(report_host("https://a.example") == "a.example");
  CHECK(report_host("https://wick:pass@a.example/v1") == "a.example");
  CHECK(report_host("http://localhost:1234/v1").empty());
  CHECK(report_host("http://[::1]:1234").empty());
  CHECK(report_host("a.example").empty());
  CHECK(report_host("").empty());
}

TEST_CASE("report: each masked as a word of its own, in either case, and nothing of it left") {
  ReportNever never;
  never.names = report_names({"wick", "Wick Lanternson", "LANTERN-7741"});
  never.hosts = {"llm.lantern.example"};
  never.tarnished = "Emberly";
  CHECK(report_masked("I am Wick Lanternson on lantern-7741, or WICK.", never) == "I am redacted on redacted, or redacted.");
  CHECK(report_masked("\\\\nas\\Wick Lanternson\\Saves", never) == "\\\\nas\\redacted\\Saves");
  CHECK(report_masked("http://LLM.lantern.example/v1", never) == "http://redacted/v1");
  CHECK(report_masked("Emberly's wickerwork", never) == std::string(kNameMask) + "'s wickerwork");  // no part of a word
  CHECK(report_masked("nothing of theirs", never) == "nothing of theirs");
  CHECK(report_masked("Emberly", {}) == "Emberly");  // nothing known, nothing masked
}

TEST_CASE("report: the name a file takes beside others of its day") {
  CHECK(report_file("eldennet-report-2026-11-25.txt", 1) == "eldennet-report-2026-11-25.txt");
  CHECK(report_file("eldennet-report-2026-11-25.txt", 2) == "eldennet-report-2026-11-25-2.txt");
  CHECK(report_file("odd", 3) == "odd");
}
