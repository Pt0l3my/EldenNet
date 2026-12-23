// Tools › Event monitor's two tables (monitor.hpp).
#include "en/overlay/monitor.hpp"

#include <algorithm>
#include <array>

namespace en::overlay {

namespace {

using nlohmann::json;
using proto::LineFate;
using Words = std::pair<std::string_view, std::string_view>;

constexpr std::array<Words, 17> kMoments{{
    {"player_fell", "You fell"},
    {"ally_fell", "One of theirs fell"},
    {"foe_fell", "A foe of theirs fell"},
    {"struck_hard", "Struck hard"},
    {"low_hp", "Badly hurt"},
    {"engaged", "A fight began"},
    {"foe_fled", "A foe fled"},
    {"foe_healed", "A foe healed"},
    {"idle", "A quiet moment"},
    {"stage_talk", "Something to tell you"},
    {"greet_player", "Greeting you"},
    {"autonomy", "A thought aloud"},
    {"greet_npc", "Greeting another"},
    {"answer", "Answering another"},
    {"saw_kill", "Saw a kill"},
    {"saw_victory", "Saw a victory"},
    {"addressed", "Answering your call"},
}};

constexpr std::string_view kGamesOwn = "The game's own lines may play near here";

constexpr std::array<Words, 33> kReasons{{
    {"gate:hud", "A menu or a scene was up"},
    {"gate:banner", "A banner was up"},
    {"gate:conversation", "A conversation was open, or only just over"},
    {"gate:allowed", "Switched off for them"},
    {"gate:boss", "A great fight was on"},
    {"gate:sleep", "Others were asleep near them"},
    {"gate:native_talk", "The game's own talk was on near here"},
    {"gate:before_s3", kGamesOwn},
    {"gate:persona_near", kGamesOwn},
    {"gate:scripted_near", kGamesOwn},
    {"gate:scripted", kGamesOwn},
    {"gate:not_in_fight", "They were not in the fight"},
    {"gate:idle_range", "Too far, too near, or not a calm moment"},
    {"gate:concealed", "They could not see you"},
    {"gate:confidence", "EldenNet was not sure enough of what happened"},
    {"gate:stage", "Not one to speak up now"},
    {"gate:hostile", "They were hostile to you"},
    {"gate:fight", "A fight was on"},
    {"pace:cooldown", "Said too lately"},
    {"pace:asked", "The same line was already asked for"},
    {"pace:gap", "Too soon after the last line"},
    {"pace:group_gap", "Too soon after their group's last line"},
    {"pace:window", "Enough lines for now"},
    {"late", "Its moment passed"},
    {"expired", "Its moment passed"},
    {"another", "Another line came first"},
    {"offscreen", "They were out of view"},
    {"epoch", "A box or a menu opened"},
    {"interrupted", "Something interrupted it"},
    {"gone", "They were gone"},
    {"silence", "The model chose to say nothing"},
    {"failed", "The model's answer failed"},
    {"ring", "You walked away"},
}};

template <std::size_t N>
std::string_view find(const std::array<Words, N>& words, std::string_view id) noexcept {
  const auto it = std::find_if(words.begin(), words.end(), [&](const Words& w) { return w.first == id; });
  return it == words.end() ? std::string_view{} : it->second;
}

const char* result_words(LineFate::Result r) noexcept {
  switch (r) {
    case LineFate::Result::Waiting: return "Waiting";
    case LineFate::Result::Played: return "Played";
    case LineFate::Result::Dropped: return "Not shown";
    case LineFate::Result::Refused: return "Held back";
  }
  return "";
}

const char* source_words(LineFate::Source s) noexcept {
  switch (s) {
    case LineFate::Source::None: return "";
    case LineFate::Source::Written: return "Written";
    case LineFate::Source::Prepared: return "Prepared";
    case LineFate::Source::Live: return "Model";
  }
  return "";
}

json column(std::string_view id, std::string_view label) { return json{{"id", id}, {"label", label}}; }

}  // namespace

std::string moment_words(std::string_view trigger) {
  const std::string_view w = find(kMoments, trigger);
  return std::string(w.empty() ? trigger : w);
}

std::string reason_words(std::string_view why, std::uint64_t left_ms) {
  if (why.empty()) return {};
  const std::string_view w = find(kReasons, why);
  std::string out(w.empty() ? std::string_view("Its moment was over") : w);
  if (left_ms != 0) {
    const std::uint64_t s = (left_ms + 999) / 1000;
    out += s < 120 ? " (" + std::to_string(s) + " s left)" : " (" + std::to_string((s + 59) / 60) + " min left)";
  }
  return out;
}

json decisions_body(const MemoryFacts* f) {
  json rows = json::array();
  if (f != nullptr && f->loaded) {
    const JourneyFacts* journey = f->journey(f->current);
    for (const LineFate& x : f->fates) {
      if (x.journey != f->current) continue;
      const std::string who = seen_name(x.who, journey);
      if (x.own && who == "Someone") continue;
      if (x.trigger == "stage_talk" && x.result != LineFate::Result::Played) continue;
      const std::uint64_t left = x.until_play_ms > x.t_play_ms ? x.until_play_ms - x.t_play_ms : 0;
      std::string why = reason_words(x.why, left);
      if (x.times > 1) why += ", " + std::to_string(x.times) + " times";
      rows.push_back(json{{"id", std::to_string(rows.size())},
                          {"when", play_clock(x.t_play_ms)},
                          {"who", who},
                          {"moment", moment_words(x.trigger)},
                          {"result", result_words(x.result)},
                          {"why", std::move(why)},
                          {"source", source_words(x.source)}});
    }
  }
  return json{{"columns", json::array({column("who", "Who"), column("moment", "Moment"), column("result", "Result"),
                                       column("why", "Why"), column("when", "Play time"),
                                       column("source", "Source")})},
              {"rows", std::move(rows)}};
}

json events_body(const MemoryFacts* f) {
  json rows = json::array();
  if (f != nullptr && f->loaded) {
    const JourneyFacts* journey = f->journey(f->current);
    for (const proto::SeenEvent& e : f->seen.all) {
      if (e.journey != f->current) continue;
      auto [who, what] = seen_words(e, journey);
      if (who.empty()) continue;
      rows.push_back(json{{"id", std::to_string(rows.size())},
                          {"when", play_clock(e.t_play_ms)},
                          {"who", std::move(who)},
                          {"what", std::move(what)},
                          {"sort", seen_sort(e.kind)}});
    }
  }
  return json{{"columns", json::array({column("when", "Play time"), column("who", "Who"), column("what", "What"),
                                       column("sort", "Kind")})},
              {"rows", std::move(rows)}};
}

}  // namespace en::overlay
