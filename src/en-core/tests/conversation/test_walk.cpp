// A player who types, sends, closes, opens and walks about at random, while the model, the game and those near do as
// they like: no word typed is lost without a word, and the box never opens by itself. The box here does what the
// overlay's does with the model's (chat.cpp): its own text while it holds input, the core's draft as it opens. In the
// second kind of walk the two of the rig come and go too, within the talk key's reach, within hearing and beyond, so
// that the box opens with nobody in it as well (O255); there a line reaches only one who hears it, and one with `@` only
// its addressee. A failing walk is named by its number, and is the same each time. All data is invented.
#include <doctest.h>

#include <algorithm>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
using proto::CloseReason;
using proto::ConvState;

namespace {

std::set<std::string> words(const std::string& text) {
  std::istringstream in(text);
  std::set<std::string> out;
  for (std::string w; in >> w;) {
    if (w[0] == 'w') out.insert(w);
  }
  return out;
}

enum class Kind {
  Beside,  // the two stand by, but for one who goes and comes
  Roam,    // both walk in and out of reach and of hearing
};

class Walk {
 public:
  Walk(std::uint32_t seed, Kind kind) : rng_(seed), roam_(kind == Kind::Roam) {
    r.add(character(kWren, 4100, 4.0f, 40.0f));
    r.hears = std::vector<std::string>{"lantern_keeper", "wren"};
    if (roam_) {
      move(kKeeper);
      move(kWren);
    }
    r.decisions = pick(4) != 0;
    r.observer = pick(2) == 0;
    r.wait(3250);
    sync();
  }

  void go() {
    if (roam_ && pick(2) == 0) leave_text(pick(2) == 0 ? kKeeper : kWren);
    // Over soon enough that a text kept as it begins still stands at its end (kDraftMs).
    for (int i = 0; i < 60 && r.now < (roam_ ? 20000 : 32000); ++i) {
      const bool was = holding_;
      const std::string did = act();
      trail_ += did + "; ";
      sync();
      if (!was && holding_ && did != "key" && !key_) faults_.push_back("the box opened by itself after " + did);
      if (holding_) key_ = false;
    }
    settle();
  }

  [[nodiscard]] const std::vector<std::string>& faults() const { return faults_; }
  [[nodiscard]] const std::string& trail() const { return trail_; }

 private:
  std::uint32_t pick(std::uint32_t n) { return rng_() % n; }

  // Roaming: one of them somewhere else, and who hears by how far they are, as a voice carries.
  std::string move(proto::ChrHandle who) {
    static constexpr float kFar[] = {2.5f, 5.0f, 7.5f, 10.0f, 14.0f, 30.0f, 60.0f};
    static constexpr float kTurn[] = {5.0f, 40.0f, 170.0f};
    proto::Chr* c = r.find(who);
    if (c == nullptr) return {};
    c->dist_m = kFar[pick(7)];
    c->bearing_deg = kTurn[pick(3)];
    hear();
    return std::string(who == kKeeper ? "keeper" : "wren") + " to " + std::to_string(static_cast<int>(c->dist_m)) + " m";
  }
  void hear() {
    if (!roam_) return;
    std::vector<std::string> out;
    if (const proto::Chr* c = r.find(kKeeper); c != nullptr && c->dist_m <= 16.0f) out.emplace_back("lantern_keeper");
    if (const proto::Chr* c = r.find(kWren); c != nullptr && c->dist_m <= 16.0f) out.emplace_back("wren");
    r.hears = std::move(out);
  }

  // One of the two has a text of the player's waiting in their box before the walk begins.
  void leave_text(proto::ChrHandle who) {
    for (const proto::ChrHandle c : {kKeeper, kWren}) {
      r.find(c)->dist_m = c == who ? 2.5f : 30.0f;
      r.find(c)->bearing_deg = 5.0f;
    }
    hear();
    r.wait(3250);
    r.open();
    sync();
    if (holding_) {
      text_ = "w" + std::to_string(++typed_);
      trail_ += text_ + " left with the " + (who == kKeeper ? "keeper; " : "wren; ");
      release(CloseReason::Escape);
    }
    trail_ += move(kKeeper) + "; " + move(kWren) + "; ";
    r.snapshot();
    sync();
  }

  // What was said, as it is committed: never to one who heard it neither as it was sent nor now, and a line with `@` to
  // its addressee alone.
  void listen() {
    for (; said_ < r.commits.size(); ++said_) {
      const Commit& c = r.commits[said_];
      if (c.kind != Commit::Kind::PlayerSaid) continue;
      for (const std::string& w : words(c.text)) {
        const Sent& s = sent_[w];
        if (!s.to.empty() && s.to != c.persona) faults_.push_back(w + " was for " + s.to + " and told to " + c.persona);
        const auto in = [&](const std::vector<std::string>& who) {
          return std::find(who.begin(), who.end(), c.persona) != who.end();
        };
        if (roam_ && !in(s.heard) && !in(*r.hears)) faults_.push_back(w + " was told to " + c.persona + ", who never heard it");
      }
    }
    const proto::ChatBox& b = r.last.ui.chat;
    if (b.view == proto::BoxView::Open && !b.callout && b.partner.empty() == r.conv.partner().has_value()) {
      faults_.push_back("the box's head does not go with whom it is for");
    }
  }

  // As the overlay takes each model.
  void sync() {
    listen();
    for (int i = 0; i < 4; ++i) {
      const proto::ChatBox& b = r.last.ui.chat;
      if (b.view != proto::BoxView::Open) {
        if (!holding_) return;
        holding_ = false;
        const std::string text = std::exchange(text_, {});
        r.close(CloseReason::Shut, text);
        continue;
      }
      if (!holding_) {
        holding_ = true;
        text_ = b.draft;
        conv_ = b.conv;
        returned_ = b.returned;
      } else if (b.conv != conv_) {
        text_ = b.draft + (b.draft.empty() || text_.empty() ? "" : " ") + text_;
        conv_ = b.conv;
      }
      if (b.returned != returned_) {
        returned_ = b.returned;
        text_ = b.returned_text;
      }
      return;
    }
  }

  void release(CloseReason why) {
    holding_ = false;
    const std::string text = std::exchange(text_, {});
    r.close(why, text);
  }

  // The newest chat request that neither ended nor was cancelled.
  std::optional<proto::RequestId> live() const {
    for (auto it = r.requests.rbegin(); it != r.requests.rend(); ++it) {
      if (it->kind() == proto::RequestKind::Decision) continue;
      if (done_.count(it->id) == 0 && std::find(r.cancels.begin(), r.cancels.end(), it->id) == r.cancels.end()) return it->id;
    }
    return std::nullopt;
  }

  void model(proto::EventKind kind, std::string text, proto::ErrorClass error = proto::ErrorClass::None) {
    const auto id = live();
    if (!id) return;
    proto::LlmEvent e;
    e.kind = kind;
    e.id = *id;
    e.text = std::move(text);
    if (kind == proto::EventKind::Ended) {
      proto::ChatResult c;
      c.error = error;
      e.chat = c;
      done_.insert(*id);
    }
    r.step(nullptr, &e);
  }

  std::string act() {
    switch (pick(roam_ ? 34 : 26)) {
      case 0: case 1: case 2: case 3: case 4: {
        if (!holding_) break;
        const std::string w = "w" + std::to_string(++typed_);
        text_ += (text_.empty() ? "" : " ") + w;
        return "type " + w;
      }
      case 5: case 6: case 7: case 8: {
        if (!holding_ || text_.empty()) break;
        std::string line = std::exchange(text_, {});
        std::string to;
        const auto keys = r.last.ui.chat.heard_keys;
        const auto hears = [&](const std::string& id) { return std::find(keys.begin(), keys.end(), id) != keys.end(); };
        // A line given back begins with its addressee: sent again it is theirs, and stays in the box while they are gone.
        for (const auto& [name, id] : {std::pair{"@Wren ", "wren"}, std::pair{"@Lantern-Keeper ", "lantern_keeper"}}) {
          if (!line.starts_with(name)) continue;
          if (!hears(id)) {
            text_ = line;
            return "no send [" + line + "]";
          }
          line.erase(0, std::string_view(name).size());
          to = id;
          break;
        }
        if (line.empty()) break;
        if (to.empty() && pick(4) == 0) to = pick(3) == 0 ? "lantern_keeper" : "wren";
        if (!to.empty() && !hears(to)) to.clear();
        std::string late;  // they go in the moment the line is sent, before the box has shown it
        if (roam_ && !keys.empty() && pick(6) == 0) late = move(pick(2) == 0 ? kKeeper : kWren);
        // Beside who hears, those the box has just shown, and the one the talk is with: it goes on a while after they are
        // out of hearing.
        std::vector<std::string> heard = *r.hears;
        heard.insert(heard.end(), keys.begin(), keys.end());
        if (r.conv.partner()) heard.emplace_back(*r.conv.partner());
        for (const std::string& w : words(line)) sent_[w] = Sent{to, heard};
        const auto before = r.conv.queued();
        const bool leaves = pick(2) == 0;  // chat.stay off: the box goes with the line
        r.ui(proto::UiEvent{proto::UiEvent::Submit{line, to, leaves}});
        // A later line replaces the one that waits (NPC §6.3): that one is let go on purpose.
        if (before && r.conv.queued() && r.conv.queued() != before) {
          for (const std::string& w : words(*before)) let_go_.insert(w);
        }
        return (late.empty() ? "" : late + " as he does ") + "send [" + line + "]" + (to.empty() ? "" : " to " + to) +
               (leaves ? ", the box gone" : "");
      }
      case 9:
        if (!holding_) break;
        release(CloseReason::Escape);
        return "esc";
      case 10:
        if (!holding_ || pick(2) != 0) break;
        release(CloseReason::FocusLost);
        return "window";
      case 11: case 12: case 13:
        if (holding_) break;
        r.open();
        key_ = key_ || (r.last.key && r.last.key->what == "retarget");  // it opens once the page up has played out
        return "key";
      case 14: case 15: case 16:
        if (!live()) break;
        model(proto::EventKind::Delta, "One goes. Two stay. ");
        return "delta";
      case 17:
        if (!live()) break;
        model(proto::EventKind::Ended, "");
        return "reply ends";
      case 18:
        if (!live() || pick(2) != 0) break;
        model(proto::EventKind::Ended, "", proto::ErrorClass::Server);
        return "reply fails";
      case 19: case 20:
        if (r.decision() == nullptr) break;
        {
          const std::string key = pick(2) == 0 ? "A" : "B";
          r.picked(key);
          return "pick " + key;
        }
      case 21:
        r.snap.ui.talk_cam = !r.snap.ui.talk_cam;
        r.keeper(r.snap.ui.talk_cam ? 5.0f : 2.5f);
        hear();
        r.snapshot();
        return r.snap.ui.talk_cam ? "native" : "native over";
      case 22:
        r.snap.ui.hud = r.snap.ui.hud == proto::HudState::Default ? proto::HudState::HideAll : proto::HudState::Default;
        r.snapshot();
        return r.snap.ui.hud == proto::HudState::Default ? "shown" : "hidden";
      case 23:
        if (r.find(kWren) != nullptr) {
          r.remove(kWren);
          r.hears = std::vector<std::string>{"lantern_keeper"};
          hear();
          r.snapshot();
          return "wren goes";
        }
        r.add(character(kWren, 4100, 4.0f, 40.0f));
        r.hears = std::vector<std::string>{"lantern_keeper", "wren"};
        hear();
        r.snapshot();
        return "wren comes";
      case 24:
        r.gap_hold = r.dormant = !r.gap_hold;
        r.snapshot();
        return r.gap_hold ? "gap" : "gap over";
      case 25:
        if (pick(2) != 0) break;
        r.combat = !r.combat;
        r.snapshot();
        return r.combat ? "fight" : "fight over";
      case 26: case 27: case 28: case 29: {
        const std::string did = move(pick(2) == 0 ? kKeeper : kWren);
        if (did.empty()) break;
        r.snapshot();
        return did;
      }
      case 30:  // both off, and the key: the box with nobody in it
        r.keeper(30.0f);
        if (proto::Chr* c = r.find(kWren)) c->dist_m = pick(2) == 0 ? 12.0f : 30.0f;
        hear();
        r.snapshot();
        return "both off";
      case 31:
        if (pick(3) != 0) break;
        r.loading = !r.loading;
        r.snapshot();
        return r.loading ? "load" : "load over";
      case 32:  // an error inside EldenNet: the talk and the box are let go, and what was typed is not
        if (pick(4) != 0) break;
        if (holding_ && !text_.empty() && text_[0] != '@' && pick(2) == 0) {  // as a line is taken
          const std::string line = std::exchange(text_, {});
          r.fault(&(event_ = proto::UiEvent{proto::UiEvent::Submit{line}}));
          return "fault as he sends [" + line + "]";
        }
        if (holding_ && pick(2) == 0) {  // as the box is closed
          holding_ = false;
          const std::string text = std::exchange(text_, {});
          r.fault(&(event_ = proto::UiEvent{proto::UiEvent::Close{CloseReason::Escape, text, ""}}));
          return "fault as he closes [" + text + "]";
        }
        r.fault();
        return "fault";
      case 33:
        if (!holding_) break;
        r.ui(proto::UiEvent{proto::UiEvent::Typing{}});
        return "typing";
      default: break;
    }
    const Mono ms = 50 * (1 + pick(pick(3) == 0 ? 50 : 12));
    const bool was = holding_;
    for (Mono t = 0; t < ms; t += 50) {
      r.wait(50);
      sync();
      if (!was && holding_) break;
    }
    return "wait " + std::to_string(ms);
  }

  void calm() {
    r.gap_hold = r.dormant = r.combat = r.loading = false;
    r.snap.ui.talk_cam = false;
    r.snap.ui.hud = proto::HudState::Default;
    r.snapshot();
    sync();
  }

  // Every reply let through and every pick made, a quarter of a second at a time.
  void play_out(int quarters) {
    for (int i = 0; i < quarters; ++i) {
      if (r.decision() != nullptr) r.picked("A");
      if (live()) {
        model(proto::EventKind::Delta, "So. ");
        model(proto::EventKind::Ended, "");
      }
      r.wait(250);
      sync();
    }
  }

  // The world quiet again, every reply let through, the box shut: then what each of the two would find in it.
  void settle() {
    trail_ += "| ";
    calm();
    play_out(40);
    if (holding_) release(CloseReason::Escape);
    play_out(4);
    if (r.conv.state() != ConvState::Closed) {
      // The box closed by its window, or gone with its line: open it again, and shut it.
      r.open();
      sync();
      if (holding_) release(CloseReason::Escape);
      play_out(40);
    }
    if (r.conv.state() != ConvState::Closed) faults_.push_back("never over");
    std::set<std::string> told;
    for (const Commit& c : r.of(Commit::Kind::PlayerSaid)) told.merge(words(c.text));
    std::set<std::string> found = let_go_;
    found.insert(told.begin(), told.end());
    std::vector<proto::ChrHandle> boxes{kKeeper, kWren};
    if (roam_) boxes.insert(boxes.begin(), proto::ChrHandle{});  // the box with nobody in it first: its text is anybody's
    for (const proto::ChrHandle who : boxes) {
      r.remove(kKeeper);
      r.remove(kWren);
      if (who != proto::ChrHandle{}) r.add(character(who, who == kKeeper ? 81100 : 4100, 2.5f, 5.0f));
      if (roam_) hear(); else r.hears.reset();
      r.wait(3500);
      r.open();
      sync();
      if (!holding_) {
        faults_.push_back("the box does not open at the end");
        continue;
      }
      for (const std::string& w : words(text_)) {
        if (told.count(w) != 0) faults_.push_back(w + " was told and is still in the box");
      }
      found.merge(words(text_));
      release(CloseReason::Escape);
      r.wait(250);
    }
    for (int i = 1; i <= typed_; ++i) {
      if (found.count("w" + std::to_string(i)) == 0) faults_.push_back("w" + std::to_string(i) + " is lost");
    }
    if (live()) faults_.push_back("a request is still live with no conversation");
  }

  struct Sent {
    std::string to;                  // with `@`: its addressee
    std::vector<std::string> heard;  // who heard as it was sent
  };

  Rig r;
  std::mt19937 rng_;
  bool roam_ = false;
  std::size_t said_ = 0;              // the commits looked at
  std::map<std::string, Sent> sent_;  // each word by its newest sending
  bool holding_ = false;
  bool key_ = false;  // the talk key was pressed for another, whose box is to come
  std::string text_;
  proto::UiEvent event_;
  proto::ConvId conv_ = 0;
  std::uint32_t returned_ = 0;
  int typed_ = 0;
  std::set<std::string> let_go_;
  std::set<proto::RequestId> done_;
  std::vector<std::string> faults_;
  std::string trail_;
};

// A number from the environment, or `other` where it has none. MSVC's library marks getenv unsafe (config.cpp).
std::uint32_t number(const char* name, std::uint32_t other) {
#ifdef _MSC_VER
  char* value = nullptr;
  std::size_t size = 0;
  if (_dupenv_s(&value, &size, name) != 0 || value == nullptr) return other;
  const auto n = static_cast<std::uint32_t>(std::atoi(value));
  std::free(value);
  return n;
#else
  const char* value = std::getenv(name);
  return value != nullptr ? static_cast<std::uint32_t>(std::atoi(value)) : other;
#endif
}

void walk(Kind kind) {
  const std::uint32_t one = number("EN_WALK", 0);  // with EN_WALKS the first of so many, and alone that one
  const std::uint32_t from = one != 0 ? one : 1;
  const std::uint32_t n = number("EN_WALKS", one != 0 ? 1 : 200);
  std::size_t bad = 0;
  for (std::uint32_t seed = from; seed < from + n; ++seed) {
    Walk w(seed, kind);
    w.go();
    if (w.faults().empty()) continue;
    std::string all;
    for (const std::string& f : w.faults()) all += f + ", ";
    if (++bad <= 12) MESSAGE("walk ", seed, ": ", all, "\n    ", w.trail());
  }
  CHECK(bad == 0);
}

}  // namespace

TEST_CASE("a player at random: no word typed is lost without a word, and the box never opens by itself") {
  walk(Kind::Beside);
}

TEST_CASE("a player at random among people who come and go: nor from the box with nobody in it (O255)") {
  walk(Kind::Roam);
}
