// The scenario DSL's core mode (scn_core.hpp; NPC §9.6; v0.4 slice 2).
#include "scn_core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

#include "en/core/core.hpp"
#include "en/core/speech_sanitizer.hpp"
#include "eval_run.hpp"

namespace en::tools {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kBuild = "2.7.2.0-ww";  // the shipped checks record's build
constexpr std::string_view kCi = "[\"ci: the scenario's own record\"]";

std::optional<std::string> text_of(const std::vector<core::ContentFile>& files, std::string_view path) {
  for (auto it = files.rbegin(); it != files.rend(); ++it) {
    if (it->path == path) return it->text;
  }
  return std::nullopt;
}

void put_override(std::vector<core::ContentFile>& files, const std::string& path, std::string text) {
  std::erase_if(
      files, [&](const core::ContentFile& f) { return f.path == path && f.origin == core::ContentOrigin::Override; });
  files.push_back(core::ContentFile{path, std::move(text), core::ContentOrigin::Override});
}

std::string entry(bool verified) {
  return verified ? "{ verified = true, evidence = " + std::string(kCi) + " }" : "{ verified = false, evidence = [] }";
}

// The checks record for the scenario's build, written afresh from its `check` lines.
proto::Expected<std::string, std::string> checks_text(const Scenario& sc) {
  bool observer = false, last_hit = false, pairs = false, turned = false, crouch = false, invisible = false;
  std::vector<std::string> detector, status, sleep;
  for (const std::string& c : sc.checks) {
    const auto after = [&](std::string_view prefix) -> std::optional<std::string> {
      if (c.rfind(prefix, 0) != 0 || c.size() == prefix.size()) return std::nullopt;
      return c.substr(prefix.size());
    };
    if (c == "s3.observer")
      observer = true;
    else if (const auto k = after("s3.detector."))
      detector.push_back(*k);
    else if (c == "s7.npc_last_hit_by")
      last_hit = true;
    else if (c == "s7.team_pairs")
      pairs = true;
    else if (c == "s7.turned")
      turned = true;
    else if (const auto k = after("s8.status."))
      status.push_back(*k);
    else if (const auto k = after("s8.sleep."))
      sleep.push_back(*k);
    else if (c == "conceal.crouching")
      crouch = true;
    else if (c == "conceal.invisible")
      invisible = true;
    else
      return proto::Unexpected{"check names no check a scenario may set: " + c};
  }
  const auto table = [](const std::vector<std::string>& keys) {
    std::string out = "{";
    for (std::size_t i = 0; i < keys.size(); ++i) {
      out += (i > 0 ? ", \"" : " \"") + keys[i] + "\" = " + entry(true);
    }
    return out + (keys.empty() ? "}" : " }");
  };
  std::string t = "schema = 1\nbuild = \"" + std::string(kBuild) + "\"\n\n[s3]\nobserver = " + entry(observer) +
                  "\ndetector = " + table(detector) + "\n\n[s7]\nnpc_last_hit_by = " + entry(last_hit) +
                  "\nteam_pairs = " + entry(pairs) + "\nturned = " + entry(turned) +
                  "\n\n[s8]\nstatus = " + table(status) + "\nsleep = " + table(sleep) +
                  "\n\n[conceal]\ncrouching = " + entry(crouch) + "\ninvisible = " + entry(invisible) +
                  "\n\n[s1]\ninvader = { verified = false, chr_type = [], evidence = [] }\n"
                  "spirit_summon = { verified = false, chr_type = [], evidence = [] }\n";
  return t;
}

bool contains(const std::vector<std::string>& v, std::string_view s) {
  return std::find(v.begin(), v.end(), s) != v.end();
}

}  // namespace

proto::Expected<std::vector<core::ContentFile>, std::string> core_content(const Scenario& sc, const fs::path& folder) {
  std::vector<core::ContentFile> files = core::builtin_content();
  if (sc.content) {
    auto extra = read_content_folder(folder / *sc.content, core::ContentOrigin::Override);
    if (!extra) return proto::Unexpected{"content: " + extra.error()};
    for (core::ContentFile& f : *extra) files.push_back(std::move(f));
  }
  std::vector<std::string> cards = sc.verified_cards;
  for (const std::string& c : sc.scripted_none) {
    if (!contains(cards, c)) cards.push_back(c);
  }
  for (const std::string& id : cards) {
    const std::string path = "archetypes/" + id + ".toml";
    auto text = text_of(files, path);
    if (!text) return proto::Unexpected{"card names no card file: " + id};
    if (contains(sc.verified_cards, id)) {
      const std::string from = "verified = false, evidence = []";
      const std::size_t at = text->find(from);
      if (at == std::string::npos) return proto::Unexpected{"card " + id + ": its match is not an unverified lead"};
      text->replace(at, from.size(), "verified = true, evidence = " + std::string(kCi));
    }
    if (contains(sc.scripted_none, id)) {
      const std::string from = "scripted = \"unknown\"";
      const std::size_t at = text->find(from);
      if (at == std::string::npos) return proto::Unexpected{"card " + id + ": it is not recorded unknown"};
      text->replace(at, from.size(), "scripted = \"none\"");
    }
    put_override(files, path, std::move(*text));
  }
  auto checks = checks_text(sc);
  if (!checks) return proto::Unexpected{checks.error()};
  put_override(files, "checks/" + std::string(kBuild) + ".toml", std::move(*checks));
  return files;
}

std::vector<std::string> c7_problems(std::string_view text) {
  std::vector<std::string> out;
  if (text.empty()) out.emplace_back("empty");
  if (text.size() > core::kBarkMaxBytes) out.emplace_back("over 120 bytes");
  const core::SpeechSanitizer sanitizer;
  auto stream = sanitizer.open(core::SanitizeContext{});
  std::vector<core::Sentence> sentences;
  const core::Flow flow = stream->feed(text, sentences);
  stream->finish(sentences);
  if (flow != core::Flow::More || stream->intent()) out.emplace_back("a trailer or a run-on");
  std::string joined;
  for (const core::Sentence& s : sentences) {
    if (!s.removed.empty()) out.emplace_back("markup or characters the sanitizer takes out");
    joined += (joined.empty() ? "" : " ") + s.text;
  }
  std::string want(text);
  for (std::size_t at = want.find("\xE2\x80\xA6"); at != std::string::npos; at = want.find("\xE2\x80\xA6", at)) {
    want.replace(at, 3, "...");
  }
  if (joined != want) out.emplace_back("changed by the sanitizer");
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<std::string> c8_problems(const Scenario& sc, const core::BarkNote& n, const proto::WorldSnapshot& seen) {
  std::vector<std::string> out;
  const std::string at = n.trigger + ": ";
  const proto::Chr* who = nullptr;
  for (const proto::Chr& c : seen.chars) {
    if (c.handle == n.speaker) who = &c;
  }
  if (who == nullptr) {
    out.push_back(at + "a speaker that is gone");
  } else if (who->dead) {
    out.push_back(at + "a dead speaker");
  } else if (who->asleep == true) {
    out.push_back(at + "an asleep speaker");
  }
  if (n.kind_key.rfind("card:", 0) != 0 && n.kind_key.rfind("persona:", 0) != 0) {
    out.push_back(at + "a speaker with no voice");
  }
  if (seen.ui.banner && (n.trigger != "player_fell" || *seen.ui.banner == 5)) out.push_back(at + "over a banner");
  if (seen.ui.popup_talk_id || seen.ui.talk_cam) out.push_back(at + "over a native talk");
  if (contains(sc.off, n.trigger)) out.push_back(at + "a reaction turned off");
  const std::string card = n.kind_key.rfind("card:", 0) == 0 ? n.kind_key.substr(5) : std::string();
  const bool cleared =
      contains(sc.checks, "s3.detector." + n.kind_key) || (!card.empty() && contains(sc.scripted_none, card));
  if (seen.boss.active && !cleared) out.push_back(at + "in a boss fight, a kind not cleared by S3");
  if (n.cls != core::LineClass::Combat && !card.empty() && !contains(sc.checks, "s8.sleep." + n.kind_key)) {
    out.push_back(at + "a calm line of a card before S8");
  }
  return out;
}

proto::Expected<CoreRun, std::string> run_core_mode(const Scenario& sc, const fs::path& folder,
                                                    std::uint64_t line_seed) {
  if (!sc.core) return proto::Unexpected{std::string("the scenario is not in the core mode")};
  auto files = core_content(sc, folder);
  if (!files) return proto::Unexpected{files.error()};
  core::Core core;
  if (const auto errors = core.load_content(*files, core::Realm::Eval); !errors.empty()) {
    return proto::Unexpected{"the content does not load: " + core::describe(errors.front())};
  }
  core.set_game_build(std::string(kBuild));
  core::Behaviour behaviour;
  for (const std::string& id : sc.off) {
    const auto r = core::reaction_of(id);
    if (!r) return proto::Unexpected{"off names no reaction of the catalogue: " + id};
    behaviour.reactions.at(*r).on = false;
  }
  if (const auto bad = core.set_behaviour(behaviour)) return proto::Unexpected{"the settings are refused: " + *bad};
  core.set_line_seed(line_seed);
  const CardRow rows = [&](std::string_view id) -> std::optional<std::uint32_t> {
    const core::Card* c = core.identity().cards().find(id);
    if (c == nullptr) return std::nullopt;
    if (!c->match.params.empty()) return c->match.params.front();
    if (!c->match.ranges.empty()) return c->match.ranges.front().first;
    return std::nullopt;
  };
  auto sim = simulate(sc, 0, 0, &rows);
  if (!sim) return proto::Unexpected{"line " + std::to_string(sim.error().line) + ": " + sim.error().problem};
  CoreRun run;
  run.names = sim->names;
  // C7 over every seed of every card loaded.
  for (const core::Card& card : core.identity().cards().cards) {
    for (const auto& [key, lines] : card.seed) {
      for (std::size_t i = 0; i < lines.size(); ++i) {
        ++run.seeds_checked;
        for (const std::string& p : c7_problems(lines[i])) {
          run.c7.push_back("seed " + card.id + "." + key + "[" + std::to_string(i) + "]: " + p);
        }
      }
    }
  }
  std::vector<std::pair<std::uint64_t, std::uint64_t>> stalls;
  for (const Action& a : sc.actions) {
    if (a.verb != "stall") continue;
    std::uint64_t ms = 0;
    if (!a.args.empty()) ms = static_cast<std::uint64_t>(std::strtoull(a.args[0].c_str(), nullptr, 10));
    stalls.emplace_back(a.at, a.at + ms);
  }
  const auto stalled = [&](std::uint64_t t) {
    return std::any_of(stalls.begin(), stalls.end(), [&](const auto& s) { return t >= s.first && t < s.second; });
  };
  std::optional<proto::WorldSnapshot> seen;  // the last snapshot the core processed
  std::vector<proto::BarkView> unacked;
  std::set<std::uint32_t> queued;
  const auto c8 = [&](const core::BarkNote& n) {
    if (!seen) return;
    for (const std::string& p : c8_problems(sc, n, *seen)) run.c8.push_back(std::to_string(n.at) + " ms, " + p);
  };
  const auto collect = [&](core::Outputs& o) {
    for (augur::Event& e : o.events) run.events.push_back(std::move(e));
    for (core::BarkNote& n : o.barks) {
      if (n.what == core::BarkNote::What::Shown) {
        for (const std::string& p : c7_problems(n.text)) run.c7.push_back(std::to_string(n.at) + " ms: " + p);
        c8(n);
        run.shown.push_back(ShownLine{n, name_of(run.names, n.speaker.raw)});
      }
      run.notes.push_back(std::move(n));
    }
    for (const proto::BarkView& v : o.ui.barks) {
      if (!v.shown && queued.insert(v.id).second) unacked.push_back(v);
    }
  };
  for (Step& st : sim->steps) {
    auto* snap = std::get_if<std::unique_ptr<proto::WorldSnapshot>>(&st.input.payload);
    if (snap != nullptr && *snap) {
      // The stand-in surface's frame at this step's time, before the snapshot: each new line drawn, or dropped late.
      if (!stalled(st.now)) {
        std::vector<proto::BarkView> now;
        now.swap(unacked);
        for (const proto::BarkView& v : now) {
          proto::UiEvent ui = st.now >= v.deadline_ms
                                  ? proto::UiEvent{proto::UiEvent::BarkDropped{v.id, proto::BarkDrop::Late}}
                                  : proto::UiEvent{proto::UiEvent::BarkShown{v.id, st.now}};
          core::Outputs o = core.step(core::CoreInput{std::move(ui)}, st.now);
          collect(o);
        }
      }
      seen = **snap;
    }
    core::Outputs o = core.step(std::move(st.input), st.now);
    collect(o);
  }
  return run;
}

namespace {

bool line_matches(const Expect& x, const core::BarkNote& n, const std::string& speaker) {
  for (const auto& [k, v] : x.fields) {
    if (k == "trigger" && n.trigger != v) return false;
    if (k == "speaker" && speaker != v) return false;
    if (k == "class" && core::to_string(n.cls) != v) return false;
    if (k == "why" && n.why != v) return false;
  }
  return true;
}

}  // namespace

std::vector<std::string> check_lines(const Scenario& sc, const CoreRun& run) {
  std::vector<std::string> failures;
  for (const Expect& x : sc.expects) {
    if (x.what < Expect::What::Line) continue;
    const std::string where = "scn: line " + std::to_string(x.line) + ": ";
    std::vector<const ShownLine*> hits;
    for (const ShownLine& l : run.shown) {
      if (!line_matches(x, l.note, l.speaker)) continue;
      if (x.within && (l.note.at < x.within->first || l.note.at > x.within->second)) continue;
      hits.push_back(&l);
    }
    switch (x.what) {
      case Expect::What::Line: {
        if (x.counted) {
          if (hits.size() < x.counted->first || hits.size() > x.counted->second) {
            failures.push_back(where + std::to_string(hits.size()) + " lines matched, " +
                               std::to_string(x.counted->first) + ".." + std::to_string(x.counted->second) +
                               " expected");
          }
        } else if (!x.of_kind.empty()) {
          const auto ev = std::find_if(run.events.begin(), run.events.end(),
                                       [&](const augur::Event& e) { return augur::kind_name(e.kind) == x.of_kind; });
          if (ev == run.events.end()) {
            failures.push_back(where + "no " + x.of_kind + " to measure from");
            break;
          }
          const auto first =
              std::find_if(hits.begin(), hits.end(), [&](const ShownLine* l) { return l->note.at >= ev->t_mono_ms; });
          if (first == hits.end()) {
            failures.push_back(where + "no line matched after the first " + x.of_kind);
          } else if ((*first)->note.at - ev->t_mono_ms > x.ms) {
            failures.push_back(where + "the line came " + std::to_string((*first)->note.at - ev->t_mono_ms) +
                               " ms after the first " + x.of_kind);
          }
        } else if (hits.empty()) {
          failures.push_back(where + "no line matched");
        }
        break;
      }
      case Expect::What::NoLine:
        if (!hits.empty()) {
          failures.push_back(where + std::to_string(hits.size()) + " lines matched, none expected (the first at " +
                             std::to_string(hits.front()->note.at) + " ms)");
        }
        break;
      case Expect::What::Dropped: {
        std::size_t n = 0;
        for (const core::BarkNote& d : run.notes) {
          if (d.what == core::BarkNote::What::Dropped && line_matches(x, d, name_of(run.names, d.speaker.raw))) ++n;
        }
        if (n < x.counted->first || n > x.counted->second) {
          failures.push_back(where + std::to_string(n) + " lines dropped, " + std::to_string(x.counted->first) + ".." +
                             std::to_string(x.counted->second) + " expected");
        }
        break;
      }
      case Expect::What::Lines: {
        std::vector<const ShownLine*> lines;
        for (const ShownLine& l : run.shown) {
          if ((x.except.empty() || l.note.trigger != x.except) && line_matches(x, l.note, l.speaker))
            lines.push_back(&l);
        }
        if (x.rule == "gap") {
          for (std::size_t i = 1; i < lines.size(); ++i) {
            if (lines[i]->note.at - lines[i - 1]->note.at < x.ms) {
              failures.push_back(where + "two lines " + std::to_string(lines[i]->note.at - lines[i - 1]->note.at) +
                                 " ms apart, at " + std::to_string(lines[i]->note.at) + " ms");
              break;
            }
          }
        } else if (x.rule == "window") {
          for (std::size_t i = 0; i < lines.size(); ++i) {
            std::size_t in = 0;
            for (std::size_t j = 0; j <= i; ++j) {
              if (lines[i]->note.at - lines[j]->note.at < x.ms) ++in;
            }
            if (in > x.max) {
              failures.push_back(where + std::to_string(in) + " lines within " + std::to_string(x.ms) + " ms, at " +
                                 std::to_string(lines[i]->note.at) + " ms");
              break;
            }
          }
        } else if (x.rule == "group_gap") {
          for (std::size_t i = 0; i < lines.size(); ++i) {
            for (std::size_t j = 0; j < i; ++j) {
              const auto& a = lines[j]->note;
              const auto& b = lines[i]->note;
              if (a.cls == core::LineClass::Combat && b.cls == core::LineClass::Combat && a.group == b.group &&
                  b.at - a.at < x.ms) {
                failures.push_back(where + "one group twice within " + std::to_string(b.at - a.at) + " ms");
                i = lines.size();
                break;
              }
            }
          }
        } else if (x.rule == "expiry") {
          for (const ShownLine* l : lines) {
            if (l->note.at >= l->note.deadline) {
              failures.push_back(where + "a line shown at its deadline or after, at " + std::to_string(l->note.at) +
                                 " ms");
            }
          }
          for (const core::BarkNote& d : run.notes) {
            if (d.what == core::BarkNote::What::Dropped && d.why == "late" &&
                line_matches(x, d, name_of(run.names, d.speaker.raw))) {
              failures.push_back(where + "a line dropped late, at " + std::to_string(d.at) + " ms");
            }
          }
        } else if (x.rule == "p95" && !lines.empty()) {
          std::vector<std::uint64_t> lat;
          for (const ShownLine* l : lines) lat.push_back(l->note.at - l->note.event_mono);
          std::sort(lat.begin(), lat.end());
          const std::size_t k = static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(lat.size()))) - 1;
          if (lat[k] > x.ms) {
            failures.push_back(where + "the 95th percentile is " + std::to_string(lat[k]) + " ms");
          }
        }
        break;
      }
      default:
        break;
    }
  }
  return failures;
}

}  // namespace en::tools
