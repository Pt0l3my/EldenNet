// A new version of EldenNet: see update.hpp.
#include "en/launcher/update.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>

#include "en/launcher/graceui.hpp"
#include "en/launcher/place.hpp"
#include "en/launcher/release_folder.hpp"
#include "en/launcher/sha256.hpp"
#include "en/launcher/steam.hpp"

namespace en::launcher::update {

namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::string_view kTop = "EldenNet/";  // the one folder a download holds

std::string text_of(const json& o, const char* key) {
  const auto it = o.find(key);
  return it != o.end() && it->is_string() ? it->get<std::string>() : std::string{};
}
bool flag_of(const json& o, const char* key) {
  const auto it = o.find(key);
  return it != o.end() && it->is_boolean() && it->get<bool>();
}

std::optional<std::array<std::uint8_t, 32>> read_digest(std::string_view s) {
  constexpr std::string_view kKind = "sha256:";
  if (!s.starts_with(kKind) || s.size() != kKind.size() + 64) return std::nullopt;
  std::array<std::uint8_t, 32> out{};
  for (std::size_t i = 0; i < 64; ++i) {
    const char c = s[kKind.size() + i];
    const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
    if (d < 0) return std::nullopt;
    out[i / 2] = static_cast<std::uint8_t>(out[i / 2] * 16 + d);
  }
  return out;
}

bool day(std::string_view s) {
  if (s.size() < 10) return false;
  for (std::size_t i = 0; i < 10; ++i) {
    if (i == 4 || i == 7 ? s[i] != '-' : s[i] < '0' || s[i] > '9') return false;
  }
  return true;
}

// The unpacked files are what the download's own list says: each of them as it was, and none that it doesn't name.
bool sound(const fs::path& top, const std::vector<zip::Entry>& entries) {
  const auto text = read_text(top / kHomeName / kSumsFile, 1u << 20);
  const auto sums = text ? read_sums(*text) : std::nullopt;
  if (!sums) return false;
  std::set<std::string> named{std::string(kHomeName) + "/" + kSumsFile};
  for (const SumLine& l : *sums) {
    const auto have = sha256_file(grace_path(top, l.name));
    if (!have || have->sha256 != l.sha256) return false;
    named.insert(l.name);
  }
  return std::all_of(entries.begin(), entries.end(), [&](const zip::Entry& e) {
    return e.folder || named.contains(e.name.substr(kTop.size()));
  });
}

zip::Fault write(const fs::path& file, const zip::Entry& e, const fs::path& to) {
  std::error_code ec;
  const fs::path at = grace_path(to, e.folder ? e.name.substr(0, e.name.size() - 1) : e.name);
  fs::create_directories(e.folder ? at : at.parent_path(), ec);
  if (ec) return zip::Fault::Refused;
  if (e.folder) return zip::Fault::None;
  std::ofstream out(at, std::ios::binary | std::ios::trunc);
  const zip::Fault f = zip::unpack(file, e, [&](std::span<const std::uint8_t> piece) {
    // SAFETY: bytes as characters, which may look at any object's bytes; only read, within the span.
    out.write(reinterpret_cast<const char*>(piece.data()), static_cast<std::streamsize>(piece.size()));
    return static_cast<bool>(out);
  });
  out.close();
  return f == zip::Fault::None && !out ? zip::Fault::Refused : f;
}

}  // namespace

std::string Release::page() const { return std::string(kPage) + "/tag/" + tag; }

std::optional<std::vector<Release>> read_releases(std::string_view text) {
  const json all = json::parse(text, nullptr, false);
  if (!all.is_array()) return std::nullopt;
  std::vector<Release> out;
  for (const json& one : all) {
    if (!one.is_object() || flag_of(one, "draft")) continue;
    Release r;
    r.tag = text_of(one, "tag_name");
    r.version = r.tag.starts_with('v') ? r.tag.substr(1) : r.tag;
    if (!compare_versions(r.version, "0.0.0")) continue;  // no version of ours, so no tag to make an address of either
    r.test = flag_of(one, "prerelease") || r.version.find('-') != std::string::npos;
    if (const std::string at = text_of(one, "published_at"); day(at)) r.day = at.substr(0, 10);
    if (const auto files = one.find("assets"); files != one.end() && files->is_array()) {
      for (const json& f : *files) {
        if (!f.is_object()) continue;
        if (const auto sum = read_digest(text_of(f, "digest"))) r.sums.push_back(*sum);
      }
    }
    out.push_back(std::move(r));
  }
  return out;
}

const Release* newest(const std::vector<Release>& all) {
  const Release* best = nullptr;
  for (const Release& r : all) {
    if (best == nullptr || compare_versions(best->version, r.version).value_or(0) < 0) best = &r;
  }
  return best;
}

namespace {

// "2026-12-26" as "26 December 2026".
std::string long_day(const std::string& d) {
  static constexpr auto kMonths =
      std::to_array<std::string_view>({"January", "February", "March", "April", "May", "June", "July", "August",
                                       "September", "October", "November", "December"});
  const int m = (d[5] - '0') * 10 + d[6] - '0';
  if (m < 1 || m > 12) return d;
  return (d[8] == '0' ? d.substr(9, 1) : d.substr(8, 2)) + " " + std::string(kMonths[static_cast<std::size_t>(m - 1)]) +
         " " + d.substr(0, 4);
}

}  // namespace

Found text(const std::optional<std::vector<Release>>& list, std::string_view running, std::uint32_t status) {
  if (!list && (status == 403 || status == 429)) {
    return {"GitHub asks to wait a while", "It was asked too often. Look again in an hour.", {}};
  }
  if (!list) return {"GitHub can't be reached", "Check the internet connection, then look again.", {}};
  const Release* const r = newest(*list);
  if (r == nullptr) return {"Nothing published yet", "EldenNet has no version on GitHub so far.", {}};
  Found f;
  f.page = r->page();
  const int by = compare_versions(r->version, running).value_or(0);
  const std::string on = r->day.empty() ? std::string{} : "Published on " + long_day(r->day) + ". ";
  const std::string kind = r->test ? "A test version." : "";
  if (by > 0) {
    f.title = "New: " + r->version;
    f.detail = on + kind;
  } else if (by == 0) {
    f.title = "You have the newest one";
    f.detail = on + kind;
  } else {
    f.title = "Yours is newer";
    f.detail = "The newest there is " + r->version + ".";
  }
  while (f.detail.ends_with(' ')) f.detail.pop_back();
  return f;
}

bool is_day(std::string_view t) noexcept {
  if (t.size() != 10 || t[4] != '-' || t[7] != '-') return false;
  for (const std::size_t i : {0, 1, 2, 3, 5, 6, 8, 9}) {
    if (t[i] < '0' || t[i] > '9') return false;
  }
  return true;
}

std::string day_of(std::string_view stamp) {
  if (stamp.size() < 8) return {};
  std::string d;
  d.append(stamp.substr(0, 4)).append("-").append(stamp.substr(4, 2)).append("-").append(stamp.substr(6, 2));
  return is_day(d) ? d : std::string{};
}

bool look_is_due(bool daily, std::string_view looked_on, std::string_view today) noexcept {
  return daily && is_day(today) && looked_on != today;
}

Found seen(std::string_view version, std::string_view running, const std::string& day) {
  if (compare_versions(version, running).value_or(0) <= 0) return {};
  return {"New: " + std::string(version), is_day(day) ? "EldenNet found it on " + long_day(day) + "." : std::string{},
          kPage};
}

std::string is_out(std::string_view version) {
  return "EldenNet " + std::string(version) + " is out. Updates, at the top, shows it.";
}

const char* to_string(Verdict v) noexcept {
  switch (v) {
    case Verdict::Newer:
      return "newer";
    case Verdict::Same:
      return "same";
    case Verdict::Older:
      return "older";
    case Verdict::NotOurs:
      return "not_ours";
    case Verdict::Damaged:
      return "damaged";
    case Verdict::NoRoom:
      return "no_room";
  }
  return "not_ours";
}

bool clear(const fs::path& home) {
  std::error_code ec;
  const fs::path at = home / kUnpackFolder;
  // A link of that name is somebody else's: it goes itself, and nothing that it leads to.
  fs::remove_all(at, ec);
  return !is_there(at);
}

Given take_in(const fs::path& file, const fs::path& home, std::string_view running, const VersionOf& version_of) {
  Given g;
  const zip::Listing l = zip::list(file);
  g.fault = l.fault;
  if (l.fault != zip::Fault::None) {
    if (l.fault == zip::Fault::Damaged || l.fault == zip::Fault::Unreadable) g.verdict = Verdict::Damaged;
    return g;
  }
  const auto holds = [&](std::string_view name) {
    return std::any_of(l.entries.begin(), l.entries.end(),
                       [&](const zip::Entry& e) { return e.name == std::string(kTop) + std::string(name); });
  };
  if (!std::all_of(l.entries.begin(), l.entries.end(), [](const zip::Entry& e) { return e.name.starts_with(kTop); }) ||
      !holds(kProgramFile) || !holds(std::string(kHomeName) + "/" + kSumsFile) || !holds("EldenNet/eldennet.dll")) {
    return g;
  }
  const auto refuse = [&](Verdict v) {
    g.verdict = v;
    (void)clear(home);
    return g;
  };
  const auto sum = sha256_file(file);
  if (!sum) return refuse(Verdict::Damaged);
  g.sha256 = sum->sha256;
  const fs::path to = home / kUnpackFolder;
  if (!clear(home)) return refuse(Verdict::NoRoom);
  for (const zip::Entry& e : l.entries) {
    g.fault = write(file, e, to);
    if (g.fault != zip::Fault::None) {
      return refuse(g.fault == zip::Fault::Refused ? Verdict::NoRoom : Verdict::Damaged);
    }
  }
  const fs::path top = to / "EldenNet";
  if (!sound(top, l.entries)) return refuse(Verdict::Damaged);
  // The library's version is the download's, as it is where EldenNet is put into a copy; the program has only to be ours.
  const auto version = version_of(top / kHomeName / "eldennet.dll");
  const auto told = version ? compare_versions(*version, running) : std::nullopt;
  if (!told || !version_of(top / kProgramFile)) return refuse(Verdict::NotOurs);
  g.version = *version;
  if (*told < 0) return refuse(Verdict::Older);
  g.verdict = *told > 0 ? Verdict::Newer : Verdict::Same;
  g.top = top;
  return g;
}

std::string text(const Given& g, std::string_view running, const std::vector<Release>* list) {
  std::string out;
  switch (g.verdict) {
    case Verdict::Newer:
      out = "EldenNet " + g.version + ", newer than yours.";
      break;
    case Verdict::Same:
      out = "EldenNet " + g.version + ", the version you have. Putting it in place mends damaged files.";
      break;
    case Verdict::Older:
      return "EldenNet " + g.version + " is older than yours (" + std::string(running) +
             "). To go back to it, unpack it into a folder of its own.";
    case Verdict::NotOurs:
      return "This isn't a zip file of EldenNet that can be used here. Give the file as you downloaded it.";
    case Verdict::Damaged:
      return "This file is damaged or not complete. Download it again.";
    case Verdict::NoRoom:
      return "The file couldn't be unpacked beside EldenNet.exe. Check that there is room on the disk and that the "
             "folder can be written, then try again.";
  }
  if (list == nullptr) {
    return out + " To see whether it is the file published on GitHub, press Look for a new version.";
  }
  const bool published = std::any_of(list->begin(), list->end(), [&](const Release& r) {
    return std::find(r.sums.begin(), r.sums.end(), g.sha256) != r.sums.end();
  });
  return out + (published ? " It is the file published on GitHub."
                          : " It isn't a file published on GitHub: use it only if you know who gave it to you.");
}

Done put(const fs::path& top, const fs::path& home, GraceFor whose, const VersionOf& version_of) {
  Done d;
  d.eldennet = install_eldennet(top, home, version_of);
  if (d.ok()) d.graceui = install_graceui(top / "GraceUI", home / "GraceUI", whose);
  return d;
}

namespace {
// Why the GraceUI that came with it isn't there; nothing where it is, or where none came.
const char* grace_missing(GraceStep s) noexcept {
  switch (s) {
    case GraceStep::Failed:
      return "Windows still uses the one there";
    case GraceStep::CarriedBad:
      return "it is damaged";
    case GraceStep::KeptLink:
      return "its folder is a link";
    default:
      return nullptr;
  }
}
}  // namespace

bool Done::whole() const noexcept { return ok() && grace_missing(graceui.step) == nullptr; }

std::string text(const Done& d) {
  if (d.ok()) {
    std::string out = "EldenNet is now " + d.eldennet.to + ".";
    if (const char* const why = grace_missing(d.graceui.step)) {
      out += " Its GraceUI isn't in place (" + std::string(why) + "): unpack the download into a new folder.";
    }
    if (!d.eldennet.aside.empty()) {
      out += " The old folder held files that are not EldenNet's: they are in " + d.eldennet.aside + ", beside it.";
    }
    return out;
  }
  if (d.eldennet.step != HomeStep::Failed) {
    return "The new version could not be put in place, and the one you had is unchanged. Unpack the download by hand into "
           "a new folder.";
  }
  if (const std::string_view at = d.eldennet.failed_at; at == "program" || at == "in_use") {
    return "EldenNet.exe could not be replaced: it is still running, or the file or its folder is write-protected. Close "
           "the game and every EldenNet window, then try the update again.";
  }
  return "The new version could not be put in place, and the one you had is unchanged. Close the game and every EldenNet "
         "window, then try again.";
}

namespace {
constexpr const char* kToldFile = "told.txt";
}

bool tell(const fs::path& home, const Told& t) {
  std::ofstream out(home / kUnpackFolder / kToldFile, std::ios::binary | std::ios::trunc);
  out << (t.good ? "good\n" : "bad\n") << t.text;
  out.close();
  return static_cast<bool>(out);
}

std::optional<Told> told(const fs::path& home) {
  const auto text = read_text(home / kUnpackFolder / kToldFile, 4096);
  if (!text) return std::nullopt;
  const std::size_t line = text->find('\n');
  if (line == std::string::npos) return std::nullopt;
  const std::string_view word = std::string_view(*text).substr(0, line);
  if ((word != "good" && word != "bad") || line + 1 == text->size()) return std::nullopt;
  return Told{word == "good", text->substr(line + 1)};
}

}  // namespace en::launcher::update
