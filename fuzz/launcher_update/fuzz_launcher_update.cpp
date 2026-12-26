// en_fuzz_launcher_update: what the launcher reads for its Updates page besides the zip file (en_fuzz_launcher_zip):
// the list that GitHub answers with (update.hpp's read_releases), and its own launcher.toml, which a player may edit
// (config.hpp); and, before the game starts, the graceui.toml of the folder GraceUI lies in (graceui.hpp). The first
// byte says which: odd, launcher.toml; even, GitHub's answer, or graceui.toml where it is 2 past a multiple of four.
// The rest is the text. A finding, besides an exception and any sanitizer report: a release whose page leads anywhere
// but to EldenNet's own on GitHub, or whose version or day is none; a "newest" that isn't; words for the page with a
// character no line should have; settings that, written, read back as others or with a complaint; or a list of
// GraceUI's files that holds no graceui.dll, too many, or one that lies outside the folder.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include "en/launcher/config.hpp"
#include "en/launcher/graceui.hpp"
#include "en/launcher/update.hpp"

namespace {

using namespace en::launcher;

constexpr std::string_view kRuns = "0.1.0-prealpha.14";

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

// Letters, digits, dots and dashes: all that a version has.
bool plain(std::string_view s) {
  for (const char c : s) {
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    if (!letter && !(c >= '0' && c <= '9') && c != '.' && c != '-') return false;
  }
  return !s.empty();
}

void words(const update::Found& f) {
  for (const std::string* s : {&f.title, &f.detail}) {
    if (s->size() > 200) fail("a line longer than the page has room for");
    for (const char c : *s) {
      if (static_cast<unsigned char>(c) < 0x20) fail("a control character in a line of the page");
    }
  }
}

void answer(std::string_view text) {
  const auto all = update::read_releases(text);
  words(update::text(all, kRuns));
  if (!all) return;
  for (const update::Release& r : *all) {
    if (!compare_versions(r.version, kRuns)) fail("a release whose version is none");
    if (!plain(r.tag) || r.page() != std::string(update::kPage) + "/tag/" + r.tag) {
      fail("a page that is not EldenNet's");
    }
    if (!r.day.empty() && !update::is_day(r.day)) fail("a day that is none");
    words(update::seen(r.version, kRuns, r.day));
  }
  const update::Release* const best = update::newest(*all);
  if ((best == nullptr) != all->empty()) fail("a list without a newest one");
  for (const update::Release& r : *all) {
    if (compare_versions(best->version, r.version).value_or(-1) < 0) fail("a newer one than the newest");
  }
}

void settings(std::string_view text) {
  const LauncherConfig c = read_config(text).config;
  if (c.copies.size() > kCopiesMost) fail("more copies of the game than are kept");
  const std::string written = config_text(c);
  const ConfigRead again = read_config(written);
  if (!again.problems.empty()) fail("the launcher complains of what it wrote itself");
  if (config_text(again.config) != written) fail("settings that don't come back as they were written");
  for (const CopySetting& copy : c.copies) {
    if (!copy.graceui) continue;
    LauncherConfig later = c;
    if (later.see_graceui(copy.exe, GraceVersion{})) fail("an older GraceUI remembered as the newest");
    if (later.newer_graceui(copy.exe, *copy.graceui)) fail("a GraceUI older than itself");
  }
}

void manifest(std::string_view text) {
  const auto m = read_graceui_toml(text);
  if (!m) {
    if (m.error().empty() || m.error().size() > 200) fail("a refusal that says nothing, or too much");
    return;
  }
  const std::filesystem::path folder("GraceUI");
  bool dll = false;
  if (m->files.size() > kGraceFilesMax) fail("more files than are taken");
  for (const GraceFile& f : m->files) {
    dll = dll || f.name == "graceui.dll";
    const std::filesystem::path at = grace_path(folder, f.name).lexically_normal();
    if (at.empty() || *at.begin() != folder || at == folder) fail("a file outside GraceUI's folder");
  }
  if (!dll) fail("a GraceUI without its dll");
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const std::string_view text(reinterpret_cast<const char*>(data) + 1, size - 1);
  if (data[0] % 2 != 0) {
    settings(text);
  } else if (data[0] % 4 == 2) {
    manifest(text);
  } else {
    answer(text);
  }
  return 0;
}
