// launcher.toml (config.hpp).
#include "en/launcher/config.hpp"

#include <toml.hpp>

#include <algorithm>

#include "en/launcher/disk.hpp"
#include "en/launcher/steam.hpp"
#include "en/launcher/update.hpp"
#include "en/proto/toml_check.hpp"

namespace en::launcher {

namespace {

std::string toml_quoted(std::string_view s) {
  std::string out = "\"";
  for (const char c : s) {
    const auto byte = static_cast<unsigned char>(c);
    if (byte < 0x20 || byte == 0x7F) {  // TOML takes these only by their number, and a file by hand may name one
      constexpr std::string_view kHex = "0123456789ABCDEF";
      out += "\\u00";
      out.push_back(kHex[byte >> 4U]);
      out.push_back(kHex[byte & 0xFU]);
      continue;
    }
    if (c == '"' || c == '\\') out.push_back('\\');
    out.push_back(c);
  }
  out.push_back('"');
  return out;
}

constexpr std::size_t kPathMost = 2048;  // letters of a path or of one word handed to a starter
constexpr std::size_t kArgsMost = 16;

std::optional<std::string> text_of(const toml::table& t, std::string_view key) {
  auto s = t[key].value<std::string>();
  if (!s || s->empty() || s->size() > kPathMost) return std::nullopt;
  return s;
}

// One [[copies]] entry; nothing where it names no program.
std::optional<CopySetting> read_copy(const toml::table& t) {
  const auto exe = text_of(t, "exe");
  if (!exe) return std::nullopt;
  CopySetting c;
  c.exe = path_from_utf8(*exe);
  if (const auto file = text_of(t, "starter")) {
    Starter s;
    s.file = path_from_utf8(*file);
    if (const toml::array* args = t["starter_args"].as_array()) {
      for (const toml::node& a : *args) {
        const auto word = a.value<std::string>();
        if (word && word->size() <= kPathMost && s.args.size() < kArgsMost) s.args.push_back(*word);
      }
    }
    s.name = text_of(t, "starter_name").value_or(std::string{});
    s.shows = text_of(t, "starter_shows").value_or(std::string{});
    c.starter = std::move(s);
  }
  if (const auto v = text_of(t, "graceui")) c.graceui = read_grace_version(*v);
  return c;
}

}  // namespace

const CopySetting* LauncherConfig::copy(const std::filesystem::path& exe) const {
  const auto at = std::find_if(copies.begin(), copies.end(), [&](const CopySetting& c) { return same_copy(c.exe, exe); });
  return at == copies.end() ? nullptr : &*at;
}

CopySetting& LauncherConfig::keep(const std::filesystem::path& exe) {
  const auto at = std::find_if(copies.begin(), copies.end(), [&](const CopySetting& c) { return same_copy(c.exe, exe); });
  if (at != copies.end()) return *at;
  if (copies.size() >= kCopiesMost) copies.erase(copies.begin());
  copies.push_back(CopySetting{exe, std::nullopt, std::nullopt});
  return copies.back();
}

bool LauncherConfig::see_graceui(const std::filesystem::path& exe, const GraceVersion& there) {
  const CopySetting* const has = copy(exe);
  if (has != nullptr && has->graceui && *has->graceui >= there) return false;
  keep(exe).graceui = there;
  return true;
}

bool LauncherConfig::settle_graceui(const std::filesystem::path& exe, const GraceVersion& there) {
  CopySetting& c = keep(exe);
  if (c.graceui == there) return false;
  c.graceui = there;
  return true;
}

std::optional<GraceVersion> LauncherConfig::newer_graceui(const std::filesystem::path& exe,
                                                          const GraceVersion& there) const {
  const CopySetting* const has = copy(exe);
  return has != nullptr && has->graceui && *has->graceui > there ? has->graceui : std::nullopt;
}

ConfigRead read_config(std::string_view text) {
  ConfigRead r;
  // Until the file is read: whether its player turned the launcher's own look off can't be told, so nobody is asked.
  r.config.look_daily = false;
  r.config.file = ConfigFile::Refused;
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    r.problems.emplace_back("launcher.toml cannot be read safely: the defaults are used");
    return r;
  }
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    r.problems.emplace_back("launcher.toml is not valid TOML: the defaults are used");
    return r;
  }
  const toml::table& t = parsed.table();
  r.config.file = ConfigFile::Good;
  r.config.look_daily = !t.contains("look_for_updates");
  // Whole numbers are read as such and nothing else as one: the library's looser way casts a number like 4e62 unchecked.
  const bool before = t["schema"].value_exact<std::int64_t>().value_or(1) < 2;
  for (const auto& [key, value] : t) {
    const std::string_view k = key.str();
    if (k == "game") {
      if (const auto s = value.value<std::string>(); s && !s->empty()) {
        r.config.game = path_from_utf8(*s);
      } else {
        r.problems.emplace_back("launcher.toml: game is not a path");
      }
    } else if (k == "appid_method") {
      const auto s = value.value<std::string>();
      if (const auto m = s ? appid_method_named(*s) : std::nullopt) {
        if (!before || *m != AppidMethod::File) r.config.appid_method = *m;
      } else {
        r.problems.emplace_back("launcher.toml: appid_method is \"file\" or \"env\"");
      }
    } else if (k == "remove_after") {
      const auto s = value.value<std::string>();
      if (const auto m = s ? remove_after_named(*s) : std::nullopt) {
        r.config.remove_after = *m;
      } else {
        r.problems.emplace_back("launcher.toml: remove_after is \"window\", \"exit\" or \"never\"");
      }
    } else if (k == "notices_seen") {
      const auto n = value.value_exact<std::int64_t>();
      if (n && *n >= 0 && *n <= 0xFFFF) {
        r.config.notices_seen = static_cast<std::uint32_t>(*n);
      } else {
        r.problems.emplace_back("launcher.toml: notices_seen is a small whole number");
      }
    } else if (k == "at_once") {
      if (const auto b = value.value<bool>()) {
        r.config.at_once = *b;
      } else {
        r.problems.emplace_back("launcher.toml: at_once is true or false");
      }
    } else if (k == "look_for_updates") {
      if (const auto b = value.value<bool>()) {
        r.config.look_daily = *b;
      } else {
        r.problems.emplace_back("launcher.toml: look_for_updates is true or false");
      }
    } else if (k == "looked_on") {
      if (const auto s = value.value<std::string>(); s && update::is_day(*s)) {
        r.config.looked_on = *s;
      } else {
        r.problems.emplace_back("launcher.toml: looked_on is a day, as 2026-12-26");
      }
    } else if (k == "newest_seen") {
      if (const auto s = value.value<std::string>(); s && compare_versions(*s, "0.0.0")) {
        r.config.newest_seen = *s;
      } else {
        r.problems.emplace_back("launcher.toml: newest_seen is a version of EldenNet");
      }
    } else if (k == "copies") {
      const toml::array* all = value.as_array();
      bool good = all != nullptr;
      if (all != nullptr) {
        for (const toml::node& one : *all) {
          auto c = one.is_table() ? read_copy(*one.as_table()) : std::nullopt;
          if (!c || r.config.copies.size() >= kCopiesMost) {
            good = false;
          } else if (r.config.copy(c->exe) == nullptr) {
            r.config.copies.push_back(std::move(*c));
          }
        }
      }
      if (!good) r.problems.emplace_back("launcher.toml: a copy of the game could not be read and is left out");
    } else if (k != "schema") {
      r.problems.emplace_back("launcher.toml: an unknown setting is left alone");
    }
  }
  return r;
}

ConfigRead read_config_file(const std::filesystem::path& file) {
  std::error_code ec;
  if (const auto text = read_text(file, kConfigMost)) return read_config(*text);
  ConfigRead r;
  if (std::filesystem::status(file, ec).type() == std::filesystem::file_type::not_found) return r;
  r.config.look_daily = false;
  const auto size = std::filesystem::file_size(file, ec);
  if (!ec && size > kConfigMost) {
    r.config.file = ConfigFile::Refused;
    r.problems.emplace_back("launcher.toml is too long: the defaults are used");
  } else {
    r.config.file = ConfigFile::Shut;
    r.problems.emplace_back("launcher.toml cannot be opened: the defaults are used, and nothing is kept this time");
  }
  return r;
}

bool may_write_config(const std::filesystem::path& file, const LauncherConfig& c) {
  if (c.file == ConfigFile::Good) return true;
  if (c.file == ConfigFile::Shut) return false;
  // Beside the one before first, which stays until this one is whole (and MinGW's library copies over no file at all).
  const std::filesystem::path old = file.parent_path() / "launcher.old.toml";
  const std::filesystem::path part = file.parent_path() / "launcher.old.toml.part";
  std::error_code ec;
  std::filesystem::remove(part, ec);
  std::filesystem::copy_file(file, part, ec);
  if (!ec) {
    put_on_disk(part);
    std::filesystem::rename(part, old, ec);
  }
  return !ec || std::filesystem::status(file, ec).type() == std::filesystem::file_type::not_found;
}

std::string config_note(ConfigFile file) {
  switch (file) {
    case ConfigFile::Good: break;
    case ConfigFile::Refused:
      return "The launcher's settings couldn't be read, so these are the defaults. Your file will be kept as "
             "launcher.old.toml.";
    case ConfigFile::Shut:
      return "The launcher's settings couldn't be opened, so these are the defaults. What you change now isn't kept.";
  }
  return {};
}

std::string config_text(const LauncherConfig& c) {
  std::string out =
      "# EldenNet's launcher settings (ARCH 4.1, 4.5, 4.8). The launcher writes this file; you may edit it.\n"
      "schema = 3\n";
  if (c.game) {
    out += "# The copy of the game to start: its executable or folder.\ngame = " + toml_quoted(path_to_utf8(*c.game)) + "\n";
  }
  out += "# How the game starts without Easy Anti-Cheat: \"env\" (nothing is written) or \"file\" (steam_appid.txt "
         "beside the game, for a moment).\n";
  out += std::string("appid_method = \"") + to_string(c.appid_method) + "\"\n";
  out += "# When the launcher removes a steam_appid.txt it created: \"window\", \"exit\" or \"never\".\n";
  out += std::string("remove_after = \"") + to_string(c.remove_after) + "\"\n";
  out += "# The first-screen notices' version you chose not to see again.\nnotices_seen = " +
         std::to_string(c.notices_seen) + "\n";
  out += std::string("# Start that copy at once, without the window (hold Shift to see it).\nat_once = ") +
         (c.at_once ? "true" : "false") + "\n";
  out += std::string("# Look on GitHub for a new version, once a day at most, as the window opens.\nlook_for_updates = ") +
         (c.look_daily ? "true" : "false") + "\n";
  if (!c.looked_on.empty()) out += "looked_on = " + toml_quoted(c.looked_on) + "\n";
  if (!c.newest_seen.empty()) out += "newest_seen = " + toml_quoted(c.newest_seen) + "\n";
  if (!c.copies.empty()) {
    out += "# The copies of the game you know of, what starts each besides EldenNet, and the newest GraceUI seen "
           "there.\n";
  }
  for (const CopySetting& copy : c.copies) {
    out += "[[copies]]\nexe = " + toml_quoted(path_to_utf8(copy.exe)) + "\n";
    if (copy.graceui) out += "graceui = " + toml_quoted(to_text(*copy.graceui)) + "\n";
    if (!copy.starter) continue;
    out += "starter = " + toml_quoted(path_to_utf8(copy.starter->file)) + "\n";
    if (!copy.starter->args.empty()) {
      out += "starter_args = [";
      for (std::size_t i = 0; i < copy.starter->args.size(); ++i) {
        out += (i == 0 ? "" : ", ") + toml_quoted(copy.starter->args[i]);
      }
      out += "]\n";
    }
    if (!copy.starter->name.empty()) out += "starter_name = " + toml_quoted(copy.starter->name) + "\n";
    if (!copy.starter->shows.empty()) out += "starter_shows = " + toml_quoted(copy.starter->shows) + "\n";
  }
  return out;
}

}  // namespace en::launcher
