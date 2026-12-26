// The launcher's texts (texts.hpp; ARCH §4.7, §4.8).
#include "en/launcher/texts.hpp"

namespace en::launcher {

std::string error_id(ErrorCode e) {
  const int n = static_cast<int>(e);
  return std::string("E") + (n < 10 ? "0" : "") + std::to_string(n);
}

std::string error_text(ErrorCode e, std::string_view s, std::uint32_t code) {
  const std::string str(s);
  const std::string num = std::to_string(code);
  switch (e) {
    case ErrorCode::E01:
      return "ELDEN RING was not found. Pick eldenring.exe, or start the launcher with --game \"<folder>\".";
    case ErrorCode::E02:
      return "Steam is not running. Start Steam, then run the EldenNet launcher again.";
    case ErrorCode::E03:
      return "ELDEN RING is already running. Close it, then start it again from this launcher.";
    case ErrorCode::E04:
      return "Easy Anti-Cheat is running (start_protected_game.exe). Close the game, then start it from this "
             "launcher.";
    case ErrorCode::E05:
      return "This game build (" + str +
             ") is not supported by this EldenNet version yet. Launch anyway? EldenNet will stay inactive until an "
             "update arrives.";
    case ErrorCode::E06:
      return "The launcher could not write steam_appid.txt into the game folder (" + str +
             "). Move the game to a folder you can write to.";
    case ErrorCode::E07:
      return "Your save could not be backed up (" + str + "). Continue without a backup?";
    case ErrorCode::E08:
      return "eldennet.dll was not found in the EldenNet folder beside EldenNet.exe (or at the --dll path). Unpack "
             "EldenNet's download into the game's folder again.";
    case ErrorCode::E09:
      return "The game could not be started: " + str + " (code " + num + ").";
    case ErrorCode::E10:
      return "EldenNet could not be loaded into the game: the " + str + " step failed (code " + num +
             "). The game was closed again. Antivirus software sometimes blocks this step: allow the "
             "launcher in that software, then try again. Start the game without EldenNet instead?";
    case ErrorCode::E11:
      return "EldenNet does not run under Proton yet.";
    case ErrorCode::E12:
      return "GraceUI, which shows EldenNet in the game, is missing or damaged: " + str +
             (code == kDeleteThatFile ? ". Delete that file. The game starts all the same."
                                      : ". The game starts, and EldenNet runs with nothing shown in the game. Unpack "
                                        "EldenNet's download into the game's folder again (see the install guide).");
    case ErrorCode::E13:
      return "The GraceUI in the game's folder is not the one this test package carries: " + str +
             ". This run would test the wrong GraceUI. Close this, copy the GraceUI folder from this package into the "
             "game's folder (the folder that holds eldenring.exe), replacing the one there, and start this run again.";
    case ErrorCode::E14:
      return "EldenNet's own files are incomplete: " + str +
             ". Unpack EldenNet's download into the game's folder again. Launch anyway? EldenNet will stay inactive.";
    case ErrorCode::E15:
      return str;  // place.hpp's sentences
    case ErrorCode::E16:
      return code == kTickToRemove
                 ? "\"Run this program as an administrator\" is ticked for this copy of the game, and Windows would not "
                   "start it without. Neither the game nor EldenNet needs it. EldenNet can turn it off for this copy; "
                   "nothing else about it changes."
                 : "Windows starts this copy of the game only as administrator, so EldenNet has to be started that way "
                   "too. Windows will ask you to allow it.";
    case ErrorCode::E17:
      return str;  // join_problem's sentence
  }
  return {};
}

ErrorCode start_failure(std::uint32_t windows_error) noexcept {
  return windows_error == 740 ? ErrorCode::E16 : ErrorCode::E09;
}

std::string join_problem(JoinEnd end, std::string_view file, std::uint32_t code) {
  const std::string name = "\"" + std::string(file) + "\"";
  switch (end) {
    case JoinEnd::Game:
    case JoinEnd::Stopped:  // the player's own wish
      break;
    case JoinEnd::OtherCopy:
      return name + " started another copy of the game than the one you chose. That copy plays on without EldenNet.";
    case JoinEnd::AntiCheat:
      return name + " starts the game with Easy Anti-Cheat, and EldenNet stays out of such a start. Choose a start file "
                    "that leaves it off, as those of mod loaders do.";
    case JoinEnd::NoGame:
      return name + " was started, and no game came up. Start it once without EldenNet to see whether it works.";
    case JoinEnd::NotStarted:
      return name + " could not be started (code " + std::to_string(code) + ").";
    case JoinEnd::NotReady:
      return "The game that " + name + " started ended before it had loaded.";
    case JoinEnd::Closed:
      return "The game that " + name + " started runs as administrator, so EldenNet can't join it. Turn off \"Run this "
             "program as an administrator\" for the game and for " + name + ".";
  }
  return {};
}

std::string error_action(ErrorCode e, std::uint32_t code) {
  switch (e) {
    case ErrorCode::E01:
      return "Open eldenring.exe…";
    case ErrorCode::E05:
    case ErrorCode::E14:
      return "Launch anyway (EldenNet stays inactive)";
    case ErrorCode::E07:
      return "Continue without a backup";
    case ErrorCode::E10:
      return "Start without EldenNet";
    case ErrorCode::E13:
      return "Start anyway";
    case ErrorCode::E16:
      return code == kTickToRemove ? "Turn it off and start" : "Start as administrator";
    default:
      return {};
  }
}

std::vector<Notice> notices() {
  return {
      {"EldenNet runs offline only.",
       "The game starts without Easy Anti-Cheat and cannot reach FromSoftware's servers. Never take a save you played "
       "with mods into online play."},
      {"You play on your own saves, and EldenNet backs them up.",
       "The last 10 copies are kept in %APPDATA%\\EldenNet\\save-backups. It never edits your save."},
      {"What you type is sent to the AI provider you choose.",
       "That may be a cloud service or a program on your own PC."},
      {"What characters say is generated by AI.", "FromSoftware did not write it, and it can be wrong."},
  };
}

const char* read_word(ReadStep s) noexcept {
  switch (s) {
    case ReadStep::Asked: return "asked";
    case ReadStep::Refused: return "refused";
    case ReadStep::Reading: return "reading";
    case ReadStep::LoadSave: return "load_save";
    case ReadStep::Done: return "done";
    case ReadStep::Stopped: return "stopped";
    case ReadStep::ReportsClean: return "reports_clean";
    case ReadStep::ReportsRefused: return "reports_refused";
    case ReadStep::ReportsMissing: return "reports_missing";
  }
  return "asked";
}

std::string read_text(ReadStep s, std::uint32_t named, std::uint32_t of, bool tasks) {
  const std::string count = std::to_string(named) + " of " + std::to_string(of);
  switch (s) {
    case ReadStep::Asked:
      return "The read-only round is on. The game starts now. Wait at the title screen: a panel beside the game "
             "lists what to do, and EldenNet calls nothing in the game.";
    case ReadStep::Refused:
      return "This eldennet.dll cannot run the read-only round (it is not the probe build, or EldenNet is turned off "
             "in settings.toml), so nothing will be read. Quit the game.";
    case ReadStep::Reading:
      return "EldenNet is reading the game as it is loaded. This takes about a minute. Stay at the title screen.";
    case ReadStep::LoadSave:
      if (!tasks) {
        return "Now load your save. " + count + " managers are named so far; the rest exist only in the world. Then "
               "play as you like: this round has no tasks and no time limit. Quit the game when you have had enough.";
      }
      return "Now load your save. " + count + " managers are named so far; the rest exist only in the world. Then "
             "follow the panel beside the game: it lists the tasks in order, each with its timer. Confirm a task "
             "of yours with the Pause key, or by a click on the panel's button.";
    case ReadStep::Done:
      // Every manager may exist at the title already: the reader is to be tried in the world all the same.
      if (!tasks) {
        return "All " + std::to_string(of) + " managers are named. If you have not loaded your save yet, load it now, "
               "and play as you like: this round has no tasks and no time limit.";
      }
      return "All " + std::to_string(of) + " managers are named. If you have not loaded your save yet, load it now, "
             "and follow the panel beside the game to its last task.";
    case ReadStep::Stopped:
      return "The round stopped early. Quit the game, and send the two logs.";
    case ReadStep::ReportsClean:
      return "Both files passed the check. Send lodestar-found.json and lodestar-table.toml from "
             "%APPDATA%\\EldenNet\\probe.";
    case ReadStep::ReportsRefused:
      return "A file did not pass the check. Do not send it; send the launcher's console output instead.";
    case ReadStep::ReportsMissing:
      return "A file is missing from %APPDATA%\\EldenNet\\probe. Send the launcher's console output instead.";
  }
  return {};
}

std::optional<ReadStep> read_step(proto::watch::ProbeRequest answer, proto::watch::InitState init, std::uint32_t named,
                                  std::uint32_t of, std::uint32_t passes) noexcept {
  using proto::watch::InitState;
  using proto::watch::ProbeRequest;
  if (answer == ProbeRequest::Refused) return ReadStep::Refused;
  if (answer != ProbeRequest::Accepted) {
    // No answer, but T1 is past Settings: a DLL that does not know --read, which runs as it always does.
    const bool past = init != InitState::None && init != InitState::Pin && init != InitState::Gate &&
                      init != InitState::Safety && init != InitState::Settings;
    return past ? std::optional<ReadStep>(ReadStep::Refused) : std::nullopt;
  }
  switch (init) {
    case InitState::Discover: return ReadStep::Reading;
    case InitState::Reader:
    case InitState::FirstReading:
    case InitState::Ready:
      if (passes == 0) return ReadStep::Reading;
      return of != 0 && named >= of ? ReadStep::Done : ReadStep::LoadSave;
    case InitState::Banner:
    case InitState::Inert:
    case InitState::Exit: return ReadStep::Stopped;
    default: return std::nullopt;
  }
}

bool table_text_clean(std::string_view text) noexcept {
  static constexpr std::string_view kKeys[] = {"method", "tool",   "tool_sha256", "round",  "date",     "leads",
                                               "id",     "kind",   "rva",         "vtables", "length",  "stride",
                                               "count",  "found_by", "witnesses", "digest", "verdict",  "checks",
                                               "status"};
  const auto label = [](std::string_view s) {
    if (s.empty() || s.size() > 48 || s[0] < 'a' || s[0] > 'z') return false;
    for (const char c : s) {
      if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    return true;
  };
  if (text.empty() || text.size() > (256u << 10)) return false;
  if (text.find("\"/") != std::string_view::npos || text.find("//") != std::string_view::npos) return false;
  std::size_t at = 0;
  while (at < text.size()) {
    std::size_t end = text.find('\n', at);
    if (end == std::string_view::npos) end = text.size();
    std::string_view line = text.substr(at, end - at);
    at = end + 1;
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty()) continue;
    if (line == "[provenance]") continue;
    if (line.size() > 7 && line.substr(0, 6) == "[item." && line.back() == ']') {
      if (!label(line.substr(6, line.size() - 7))) return false;
      continue;
    }
    const std::size_t eq = line.find(" = ");
    if (eq == std::string_view::npos) return false;
    const std::string_view key = line.substr(0, eq);
    bool known = false;
    for (const std::string_view k : kKeys) known = known || k == key;
    if (!known) return false;
    // A value: numbers, hex, lists, and quoted words of letters, digits and . _ + - / (a version label, a date, a
    // word of ours, a file of gal/ by its relative name). Nothing a path of a PC or a text could be written with.
    for (const char c : line.substr(eq + 3)) {
      const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == ' ' ||
                      c == ',' || c == '[' || c == ']' || c == '"' || c == '.' || c == '_' || c == '+' || c == '-' ||
                      c == '/';
      if (!ok) return false;
    }
  }
  return true;
}

}  // namespace en::launcher
