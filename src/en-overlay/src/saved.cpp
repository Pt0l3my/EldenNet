// The saved characters of the dashboard with the game closed (saved.hpp).
#include "en/overlay/saved.hpp"

#include <charconv>

#include "en/proto/log_stamp.hpp"

namespace en::overlay {
namespace {

using nlohmann::json;
using State = proto::db::SavedCharacter::State;

std::string slot_words(const SavedRow& r) { return "Slot " + std::to_string(r.slot + 1); }

std::string scope_id(const SavedFacts& f, std::size_t row) {
  return "c" + std::to_string(row) + "-" + std::to_string(f.opened);
}

// When it was last played, or nothing where the file's time could not be read.
std::string played_words(const SavedRow& r) { return r.played == LocalTime{} ? std::string() : time_words(r.played); }

std::string character_words(const SavedRow& r) {
  return slot_words(r) + " · Journey " + std::to_string(r.journey);
}

std::string_view state_words(State s, bool shown) noexcept {
  switch (s) {
    case State::Ready: return shown ? "Shown now" : "";
    case State::Older: return "Opens after you next play it";
    case State::Newer: return "Kept by a newer EldenNet";
    case State::Damaged: return "Cannot be read";
  }
  return "";
}

// A whole number at the front of `s`, which it takes off.
std::optional<std::uint64_t> take_number(std::string_view& s) {
  std::uint64_t v = 0;
  const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
  if (ec != std::errc() || p == s.data()) return std::nullopt;
  s.remove_prefix(static_cast<std::size_t>(p - s.data()));
  return v;
}

}  // namespace

LastGame last_game(std::string_view log, std::size_t most) {
  static constexpr std::string_view kSource = "ELDENNET ";
  LastGame out;
  while (!log.empty()) {
    const std::size_t end = log.find('\n');
    std::string_view line = log.substr(0, end);
    log.remove_prefix(end == std::string_view::npos ? log.size() : end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    line = proto::without_stamp(line);
    if (!line.starts_with(kSource)) continue;
    line.remove_prefix(kSource.size());
    std::uint64_t t = 0;
    if (const std::size_t at = line.rfind(" t="); at != std::string_view::npos) {
      std::string_view rest = line.substr(at + 3);
      if (const auto n = take_number(rest); n && rest.empty()) {
        t = *n;
        line = line.substr(0, at);
      }
    }
    if (line.starts_with("boot ")) out = {};  // another start: what came before is not the last game's
    if (line.starts_with("gate ")) {
      if (const std::size_t at = line.find(" game="); at != std::string_view::npos) {
        const std::string_view v = line.substr(at + 6);
        out.build = std::string(v.substr(0, v.find(' ')));
      }
    }
    out.lines.emplace_back(t, std::string(line));
    if (out.lines.size() > most * 2 + 64) {  // the newest alone are kept, a few at a time
      out.lines.erase(out.lines.begin(), out.lines.end() - static_cast<std::ptrdiff_t>(most));
    }
  }
  if (out.lines.size() > most) {
    out.lines.erase(out.lines.begin(), out.lines.end() - static_cast<std::ptrdiff_t>(most));
  }
  return out;
}

json saved_body(const SavedFacts& f) {
  json rows = json::array();
  for (std::size_t i = 0; i < f.rows.size(); ++i) {
    const SavedRow& r = f.rows[i];
    json row = {{"id", "c" + std::to_string(i)}, {"slot", slot_words(r)}};
    if (std::string played = played_words(r); !played.empty()) row["played"] = std::move(played);
    if (r.state == State::Ready) {  // of a file that is not opened, only when it was last played is sure
      row["journey"] = "Journey " + std::to_string(r.journey);
      row["time"] = play_clock(r.play_ms);
    }
    if (const std::string_view now = state_words(r.state, f.shown == i); !now.empty()) row["now"] = now;
    rows.push_back(std::move(row));
  }
  const auto column = [](std::string_view id, std::string_view label) { return json{{"id", id}, {"label", label}}; };
  return json{{"columns", json::array({column("slot", "Save slot"), column("journey", "Journey"),
                                       column("time", "Play time"), column("played", "Last played"),
                                       column("now", "Now")})},
              {"rows", std::move(rows)}};
}

json saved_scope(const SavedFacts& f, const MemoryFacts* memory) {
  json choices = json::array();
  json out = json::object();
  const auto choice = [&](std::string id, std::string label) {
    choices.push_back(json{{"id", std::move(id)}, {"label", std::move(label)}});
  };
  // Its journeys once they are here, the one it is on first. The labels are short: the header is as wide as the longest,
  // on a narrow window too. How old what they show is stands in the lamp's panel (saved_shown).
  const bool open = f.shown && *f.shown < f.rows.size() && memory != nullptr && memory->loaded &&
                    memory->journey(memory->current) != nullptr;
  if (open) {
    const SavedRow& r = f.rows[*f.shown];
    out["current"] = std::to_string(memory->current);
    choice(std::to_string(memory->current), slot_words(r) + " · Journey " + std::to_string(memory->current));
    for (const JourneyFacts& j : memory->journeys) {
      if (j.journey == memory->current || choices.size() >= 32) continue;
      choice(std::to_string(j.journey), slot_words(r) + " · Journey " + std::to_string(j.journey));
    }
  } else if (f.shown && *f.shown < f.rows.size()) {
    out["current"] = scope_id(f, *f.shown);
  }
  for (std::size_t i = 0; i < f.rows.size() && choices.size() < 32; ++i) {  // GraceUI reads 32 (D254)
    if (f.rows[i].state != State::Ready || (open && f.shown == i)) continue;
    choice(scope_id(f, i), character_words(f.rows[i]));
  }
  out["choices"] = std::move(choices);
  return out;
}

std::string saved_shown(const SavedFacts& f) {
  if (!f.shown || *f.shown >= f.rows.size()) return {};
  const SavedRow& r = f.rows[*f.shown];
  const std::string played = played_words(r);
  return slot_words(r) + (played.empty() ? "" : ", last played " + played);
}

std::optional<std::size_t> saved_pick(const SavedFacts& f, std::string_view topic) {
  const std::size_t slash = topic.rfind('/');
  if (slash == std::string_view::npos) return std::nullopt;
  std::string_view id = topic.substr(slash + 1);
  if (!id.starts_with('c')) return std::nullopt;
  id.remove_prefix(1);
  const auto row = take_number(id);
  if (!row || !id.starts_with('-')) return std::nullopt;
  id.remove_prefix(1);
  const auto opened = take_number(id);
  if (!opened || !id.empty() || *opened != f.opened) return std::nullopt;
  if (*row >= f.rows.size() || f.rows[*row].state != State::Ready || f.shown == static_cast<std::size_t>(*row)) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(*row);
}

}  // namespace en::overlay
