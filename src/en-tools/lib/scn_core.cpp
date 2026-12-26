// The scenario DSL's core mode (scn_core.hpp; NPC §9.6; v0.4 slice 2).
#include "scn_core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

#include "en/core/companions.hpp"
#include "en/core/core.hpp"
#include "en/core/speech_sanitizer.hpp"
#include "content_once.hpp"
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

std::optional<std::string> verify_card(std::vector<core::ContentFile>& files, const std::string& id) {
  const std::string path = "archetypes/" + id + ".toml";
  auto text = text_of(files, path);
  if (!text) return "card names no card file: " + id;
  if (text->find("match = {") != std::string::npos && text->find("verified = true, evidence = [\"") != std::string::npos) {
    return std::nullopt;  // the shipped card says so itself, by a round in the game
  }
  constexpr std::string_view kLead = "verified = false, evidence = []";
  const std::size_t at = text->find(kLead);
  if (at == std::string::npos) return "card " + id + ": its match is not an unverified lead";
  text->replace(at, kLead.size(), "verified = true, evidence = " + std::string(kCi));
  put_override(files, path, std::move(*text));
  return std::nullopt;
}

std::optional<std::uint32_t> card_row(const core::Identity& identity, std::string_view id) {
  const core::Card* c = identity.cards().find(id);
  if (c == nullptr) return std::nullopt;
  if (!c->match.params.empty()) return c->match.params.front();
  if (!c->match.ranges.empty()) return c->match.ranges.front().first;
  return std::nullopt;
}

proto::Expected<std::vector<core::ContentFile>, std::string> core_content(const Scenario& sc, const fs::path& folder) {
  std::vector<core::ContentFile> files = core::builtin_content();
  if (sc.content) {
    auto extra = read_content_folder(folder / *sc.content, core::ContentOrigin::Override);
    if (!extra) return proto::Unexpected{"content: " + extra.error()};
    for (core::ContentFile& f : *extra) files.push_back(std::move(f));
  }
  for (const std::string& id : sc.verified_cards) {
    if (const auto bad = verify_card(files, id)) return proto::Unexpected{*bad};
  }
  for (const std::string& id : sc.scripted_none) {
    const std::string path = "archetypes/" + id + ".toml";
    auto text = text_of(files, path);
    if (!text) return proto::Unexpected{"card names no card file: " + id};
    if (text->find("scripted = \"none\"") != std::string::npos) continue;  // the shipped card says so itself
    const std::string from = "scripted = \"unknown\"";
    const std::size_t at = text->find(from);
    if (at == std::string::npos) return proto::Unexpected{"card " + id + ": it is not recorded unknown"};
    text->replace(at, from.size(), "scripted = \"none\"");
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

std::vector<std::string> c8_problems(const Scenario& sc, const core::BarkNote& n, const proto::WorldSnapshot& seen,
                                     const augur::WorldModel* world) {
  std::vector<std::string> out;
  const std::string at = n.trigger + ": ";
  const proto::Chr* who = nullptr;
  for (const proto::Chr& c : seen.chars) {
    if (c.handle == n.speaker) who = &c;
  }
  if (who == nullptr) {  // one who travels along with no body stands in no list (O242)
    if (!core::companion_of(n.speaker)) out.push_back(at + "a speaker that is gone");
  } else if (who->dead) {
    out.push_back(at + "a dead speaker");
  } else if (who->asleep == true) {
    out.push_back(at + "an asleep speaker");
  }
  const bool profile = n.kind_key.rfind("persona:", 0) == 0 || n.kind_key.rfind("character:", 0) == 0;  // NPC §4.5
  if (n.kind_key.rfind("card:", 0) != 0 && !profile) {
    out.push_back(at + "a speaker with no voice");
  }
  if (seen.ui.banner && (n.trigger != "player_fell" || *seen.ui.banner == 5)) out.push_back(at + "over a banner");
  if (seen.ui.popup_talk_id || seen.ui.talk_cam) out.push_back(at + "over a native talk");
  if (contains(sc.off, n.trigger)) out.push_back(at + "a reaction turned off");
  const std::string card = n.kind_key.rfind("card:", 0) == 0 ? n.kind_key.substr(5) : std::string();
  const bool cleared =
      contains(sc.checks, "s3.detector." + n.kind_key) || (!card.empty() && contains(sc.scripted_none, card));
  if (seen.boss.active && !cleared) out.push_back(at + "in a boss fight, a kind not cleared by S3");
  const bool answers = n.trigger == core::kAddressed;  // to the player's own call-out, which waits for no S8 (O44)
  if (n.cls != core::LineClass::Combat && !answers && !card.empty() &&
      !contains(sc.checks, "s8.sleep." + n.kind_key)) {
    out.push_back(at + "a calm line of a card before S8");
  }
  if (answers && seen.boss.active) out.push_back(at + "an answer to a call-out in a boss fight");
  // C8's own-line rows (DESIGN §8.9; NPC §5.9): a persona's own line waits for S3's observer, never comes from a
  // hostile speaker or in a boss fight, and one addressed to the Tarnished shows only within range.talk_m, or a few steps
  // beyond it for a line asked for within it (own_lines.cpp).
  if (n.id >= core::kOwnViewIds) {
    if (!profile) out.push_back(at + "an own line from a speaker with no profile");
    if (!contains(sc.checks, "s3.observer")) out.push_back(at + "an own line before S3's observer");
    if (who != nullptr && world != nullptr && world->hostile(*who)) out.push_back(at + "an own line from a hostile");
    if (seen.boss.active) out.push_back(at + "an own line in a boss fight");
    if (n.trigger != "autonomy" && who != nullptr && seen.player) {
      const float dx = who->pos[0] - seen.player->pos[0], dy = who->pos[1] - seen.player->pos[1],
                  dz = who->pos[2] - seen.player->pos[2];
      if (std::sqrt(dx * dx + dy * dy + dz * dz) > core::Behaviour{}.range.talk_m + core::kVisitAddM + 0.5f) {
        out.push_back(at + "an addressed own line beyond range.talk_m");
      }
    }
  }
  return out;
}

std::string echo_line(const proto::ChatRequest& request) {
  std::string task;
  for (const proto::Message& m : request.messages) {
    if (m.role != proto::Role::User) continue;
    task.clear();
    for (const proto::Part& p : m.parts) task += p.text;
  }
  // A call-out's (NPC §9.7): the first four words of what was called.
  constexpr std::string_view kCalled = "calls out to the speaker: \"";
  const auto four = [](std::string_view s) {
    std::size_t cut = 0;
    for (int word = 0; word < 4 && cut != std::string_view::npos; ++word) cut = s.find(' ', word == 0 ? 0 : cut + 1);
    return std::string(s.substr(0, cut));
  };
  if (const std::size_t at = task.find(kCalled); at != std::string::npos) {
    const std::string_view line = std::string_view(task).substr(at + kCalled.size());
    std::string said = four(line.substr(0, line.find_first_of("\"?.!,")));
    if (!said.empty() && said[0] >= 'A' && said[0] <= 'Z') said[0] = static_cast<char>(said[0] - 'A' + 'a');
    return "You call, " + said + ".";  // no capital inside the line: the line checks read one as a name
  }
  // A card's own live line (NPC §9.9): the first four words of its thought, when it has one, since a card's lines are
  // short.
  constexpr std::string_view kThought = "Their thoughts may turn to ";
  if (task.find("The moment: ") == 0) {
    const std::size_t at = task.find(kThought);
    if (at == std::string::npos) return "A long watch, this one.";
    const std::string_view subject = std::string_view(task).substr(at + kThought.size());
    return "Ah, " + four(subject.substr(0, subject.find_first_of(".,"))) + ".";
  }
  constexpr std::string_view kLead = "Your turn, unasked:\n";
  const std::size_t lead = task.find(kLead);
  if (lead == std::string::npos) return "Well met.";
  std::string motive = task.substr(lead + kLead.size());
  motive = motive.substr(0, motive.find('\n'));
  while (!motive.empty() && motive.back() == '.') motive.pop_back();
  const auto after = [&](std::string_view key) -> std::optional<std::string> {
    const std::size_t k = motive.find(key);
    if (k == std::string::npos) return std::nullopt;
    return motive.substr(k + key.size());
  };
  // A remark on a deed (NPC §9.2): what block 9 says was just seen, its first line, so that the scenario shows it there.
  if (motive.rfind("Something has just happened", 0) == 0 || motive.rfind("Since you last stood", 0) == 0) {
    constexpr std::string_view kNow = "Just now: ";
    for (const proto::Message& m : request.messages) {
      for (const proto::Part& p : m.parts) {
        const std::size_t at = p.text.find(kNow);
        if (at == std::string::npos) continue;
        const std::string_view line = std::string_view(p.text).substr(at + kNow.size());
        return "I saw it: " + std::string(line.substr(0, line.find_first_of(";.\n"))) + ".";
      }
    }
    return "I saw nothing.";
  }
  if (const auto s = after("your thoughts may turn to ")) return "I think on " + *s + ".";
  if (const auto s = after("speak of with them: ")) return "A matter for you: " + *s + ".";
  if (motive.rfind("A moment passes", 0) == 0) return "The road is quiet.";
  return "Well met.";
}

proto::Expected<CoreRun, std::string> run_core_mode(const Scenario& sc, const fs::path& folder,
                                                    std::uint64_t line_seed) {
  if (!sc.core) return proto::Unexpected{std::string("the scenario is not in the core mode")};
  auto files = core_content(sc, folder);
  if (!files) return proto::Unexpected{files.error()};
  std::vector<core::ContentError> errors;
  const auto content = content_once(*files, core::Realm::Eval, errors);
  if (!content) return proto::Unexpected{"the content does not load: " + core::describe(errors.front())};
  core::Core core;
  core.take_content(*content);
  core.set_game_build(std::string(kBuild));
  core::Behaviour behaviour;
  for (const std::string& id : sc.off) {
    const auto r = core::reaction_of(id);
    if (!r) return proto::Unexpected{"off names no reaction of the catalogue: " + id};
    behaviour.reactions.at(*r).on = false;
  }
  if (const auto bad = core.set_behaviour(behaviour)) return proto::Unexpected{"the settings are refused: " + *bad};
  core.set_line_seed(line_seed);
  const CardRow rows = [&](std::string_view id) { return card_row(core.identity(), id); };
  // The flags the scenario sets (`at <ms> set_flag <alias> on|off`), by the catalogue's numbers.
  struct FlagStep {
    std::uint64_t at = 0;
    std::uint32_t id = 0;
    bool on = false;
  };
  std::vector<FlagStep> flag_steps;
  for (const Action& a : sc.actions) {
    if (a.verb != "set_flag") continue;
    const std::vector<core::CatalogueFlag>& all = core.knowledge().catalogue().flags;
    const auto f = std::find_if(all.begin(), all.end(), [&](const core::CatalogueFlag& x) { return x.alias == a.args[0]; });
    if (f == all.end() || f->id == 0) return proto::Unexpected{"set_flag names no number of the flag catalogue: " + a.args[0]};
    flag_steps.push_back({a.at, f->id, a.args[1] == "on"});
  }
  CoreRun run;
  // Those who are there with no body (companions.hpp) are never spawned: a scene names each by the profile's own id.
  for (std::size_t i = 0; i < core.directory().size(); ++i) {
    const core::Persona& p = core.directory().persona(i);
    if (p.presence) set_name(run.names, core::companion_handle(i).raw, p.id);
  }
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
  // The stand-in model (`model`, and `at <ms> model <answer>` to change it): its answer to each own line's call comes
  // on the next snapshot's step, as one delta and the end.
  std::vector<std::pair<std::uint64_t, std::string>> models{{0, sc.model}};
  for (const Action& a : sc.actions) {
    if (a.verb == "model" && !a.args.empty()) models.emplace_back(a.at, a.args[0]);
  }
  const auto model_at = [&](std::uint64_t t) {
    std::string m;
    for (const auto& [at, x] : models) {
      if (at <= t) m = x;
    }
    return m;
  };
  struct Answer {
    proto::RequestId id = 0;
    std::string mode;
    std::string text;
  };
  std::vector<Answer> answers;
  bool watch_seen = false;  // the core asked for its flags (`flags on`), on whichever step it did
  const auto note_watch = [&watch_seen](const core::Outputs& o) {
    for (const proto::GameCommand& c : o.game) {
      if (std::holds_alternative<proto::GameCommand::SetWatchFlags>(c.payload)) watch_seen = true;
    }
  };
  std::optional<proto::PageId> own_page;  // an own line's page waiting for the stand-in surface
  std::set<std::uint32_t> pages_seen;
  if (!sc.model.empty()) {
    note_watch(core.step(core::CoreInput{proto::NetHealth{true}}, 0));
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
  // The player's call-outs (`at <ms> call <words>`): the talk key at the first snapshot from then on; if it opens a
  // call-out's box, the words, and the surface's close after them; any other box is closed with Escape.
  std::vector<std::pair<std::uint64_t, std::string>> shouts;
  for (const Action& a : sc.actions) {
    if (a.verb != "call") continue;
    std::string line;
    for (const std::string& word : a.args) line += (line.empty() ? "" : " ") + word;
    shouts.emplace_back(a.at, std::move(line));
  }
  std::size_t next_shout = 0;
  std::optional<proto::WorldSnapshot> seen;  // the last snapshot the core processed
  std::vector<proto::BarkView> unacked;
  std::set<std::uint32_t> queued;
  const auto c8 = [&](const core::BarkNote& n) {
    if (!seen) return;
    for (const std::string& p : c8_problems(sc, n, *seen, &core.augur().world())) {
      run.c8.push_back(std::to_string(n.at) + " ms, " + p);
    }
  };
  std::uint64_t now_t = 0;
  const auto collect = [&](core::Outputs& o) {
    for (const proto::LlmRequest& r : o.requests) {
      const auto* chat = std::get_if<proto::ChatRequest>(&r.body);
      if (chat == nullptr || r.id < core::kOwnLineRequests || r.id >= core::kMemoryRequests) continue;
      const std::string mode = model_at(now_t);
      if (!mode.empty()) answers.push_back(Answer{r.id, mode, mode == "echo" ? echo_line(*chat) : std::string(".")});
    }
    if (o.ui.page && o.ui.page->id.conv == 0 && pages_seen.insert(o.ui.page->id.reply).second) {
      own_page = o.ui.page->id;
    }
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
  const auto play = [&](Step st) {
    now_t = st.now;
    auto* snap = std::get_if<std::unique_ptr<proto::WorldSnapshot>>(&st.input.payload);
    if (snap != nullptr && *snap) {
      // The game task's flag frame: every watched flag valid, and false until the scenario sets it.
      if (sc.flags && watch_seen) {
        const core::WatchList& wl = core.watch_list();
        proto::FlagFrame f;
        f.watch_version = wl.version;
        for (std::size_t i = 0; i < wl.ids.size() && i < f.valid.size(); ++i) {
          f.valid.set(i);
          bool on = false;
          for (const FlagStep& x : flag_steps) {
            if (x.at <= st.now && x.id == wl.ids[i]) on = x.on;
          }
          if (on) f.bits.set(i);
        }
        (*snap)->flags = f;
      }
      // The stand-in model's answers to the calls of the last step.
      std::vector<Answer> due;
      due.swap(answers);
      for (const Answer& a : due) {
        if (a.mode != "fail") {
          proto::LlmEvent d;
          d.kind = proto::EventKind::Delta;
          d.id = a.id;
          d.text = a.text;
          core::Outputs o = core.step(core::CoreInput{std::move(d)}, st.now);
          collect(o);
        }
        proto::LlmEvent e;
        e.kind = proto::EventKind::Ended;
        e.id = a.id;
        e.chat = proto::ChatResult{};
        if (a.mode == "fail") e.chat->error = proto::ErrorClass::Server;
        e.chat->text = a.mode == "fail" ? std::string() : a.text;
        core::Outputs o = core.step(core::CoreInput{std::move(e)}, st.now);
        collect(o);
      }
      // The stand-in surface draws an own line's page on this frame.
      if (own_page && !stalled(st.now)) {
        const proto::PageId id = *own_page;
        own_page.reset();
        core::Outputs o = core.step(core::CoreInput{proto::UiEvent{proto::UiEvent::PageShown{id, st.now}}}, st.now);
        collect(o);
      }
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
    note_watch(o);
    collect(o);
    if (snap == nullptr) return;
    for (; next_shout < shouts.size() && shouts[next_shout].first <= st.now; ++next_shout) {
      const auto tell = [&](proto::UiEvent e) {
        core::Outputs told = core.step(core::CoreInput{std::move(e)}, st.now);
        collect(told);
        return told.ui.chat;
      };
      const proto::ChatBox box = tell(proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}});
      if (box.view != proto::BoxView::Open) continue;
      if (box.callout) (void)tell(proto::UiEvent{proto::UiEvent::Submit{shouts[next_shout].second}});
      (void)tell(proto::UiEvent{proto::UiEvent::Close{
          box.callout ? proto::CloseReason::Shut : proto::CloseReason::Escape, std::string(), std::string()}});
    }
  };
  if (const auto e = simulate_each(sc, 0, 0, &rows, run.names, play)) {
    return proto::Unexpected{"line " + std::to_string(e->line) + ": " + e->problem};
  }
  run.fates = core.fates();
  return run;
}

namespace {

bool line_matches(const Expect& x, const core::BarkNote& n, const std::string& speaker) {
  for (const auto& [k, v] : x.fields) {
    if (k == "trigger" && n.trigger != v) return false;
    if (k == "speaker" && speaker != v) return false;
    if (k == "class" && core::to_string(n.cls) != v) return false;
    if (k == "why" && n.why != v) return false;
    if (k == "has") {
      std::string words = v;
      std::replace(words.begin(), words.end(), '_', ' ');
      if (n.text.find(words) == std::string::npos) return false;
    }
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
