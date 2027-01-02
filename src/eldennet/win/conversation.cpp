// The first conversation's glue in the DLL (dll.hpp; WHY§364, part C): the content and its realm, read on T1 and
// loaded into the core on T6; and what each step of the core puts out for the conversation, on T6: its requests to
// en-llm's handle (ai.cpp), its cancels, its commits and its endings, in the log as words and numbers only.
//
// - The content: the shipped index and records are built into en-core (builtin_content), and the player's overrides
//   folder, %APPDATA%\EldenNet\overrides\ (DESIGN §11.4: the same paths, each file there replacing the shipped one
//   whole), is read by T1 on the main path, every .toml, .md and .j2 in it (records, indexes, prompts), each within
//   its cap. T6 loads them at its next wake. The content's warnings (en-core's, once it keeps them: a player's file past
//   a cap, and others) are logged by count and shown once as a notice that names the file, the key and the line, never
//   the text (NPC §4.7). Each load, and each file the read left out by its relative path, goes to the Content packs
//   page's projection (en-core's content_view.hpp; PAGES §4.6.9).
// - The folder while the game runs (ARCH §11.6): T10 watches it and makes the parts of what it now holds (watcher.cpp);
//   T6 takes them once no conversation is open. A file that refuses the load leaves the content before in use, and one
//   of the player's own that is refused leaves its version before; either is said in one notice.
// - The realm (part B, identity.hpp): the game's. The tests' own switch, ELDENNET_TEST_REALM=eval in the environment,
//   is taken by a probe build alone (the tests' DLL; CI refuses EN_PROBE in a release build) and refused by the
//   release DLL, which logs that it was asked: a test persona never resolves in a player's game, whatever their
//   overrides hold (NPC §2.1).
// - Nothing here writes chat or model text anywhere: a commit is logged by its kind and its numbers (PV rules).
#include <string>
#include <string_view>
#include <vector>

#include "dll.hpp"
#include "en/core/content.hpp"
#include "en/core/content_view.hpp"
#include "en/proto/ffi_guard.hpp"

namespace eldennet {

using en::shell::Line;
using en::shell::LogLevel;

namespace {

constexpr std::size_t kMaxLeftOut = 64;  // the files left out that the Content packs page names; the rest are counted
constexpr int kMaxDepth = 4;

// The tests' switch: ELDENNET_TEST_REALM=eval in the environment (only a probe build takes it).
bool eval_asked() {
  wchar_t buf[16];
  const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_REALM", buf, 16);
  return n == 4 && std::wstring_view(buf, n) == L"eval";
}

const char* kind_word(en::core::Commit::Kind k) noexcept {
  using K = en::core::Commit::Kind;
  switch (k) {
    case K::Started: return "started";
    case K::PlayerSaid: return "player_said";
    case K::NpcSaid: return "npc_said";
    case K::NpcPage: return "npc_page";
    case K::CutOff: return "cut_off";
    case K::Ended: return "ended";
  }
  return "none";
}

// The pack's kinds of file: records and indexes (.toml), prompts and their parts (.md, .j2).
bool content_file(const std::wstring& name) {
  for (const std::wstring_view ext : {std::wstring_view(L".toml"), std::wstring_view(L".md"), std::wstring_view(L".j2")}) {
    if (name.size() > ext.size() && std::wstring_view(name).substr(name.size() - ext.size()) == ext) return true;
  }
  return false;
}

// The core's content warnings, where its version keeps them (en-core's content_warnings(), from the first
// conversation's joining of parts A and B); none where it does not.
template <class C>
std::vector<en::core::ContentError> warnings_of(const C& core) {
  if constexpr (requires { core.content_warnings(); }) {
    return std::vector<en::core::ContentError>(core.content_warnings().begin(), core.content_warnings().end());
  } else {
    return {};
  }
}

// A path relative to the overrides folder, as the content holds it: UTF-8, '/'-separated; empty if it is not UTF-16.
std::string key_of(const std::wstring& rel) {
  std::string key = utf8_of(rel);
  for (char& c : key) c = c == '\\' ? '/' : c;
  return key;
}

// A file or folder left out, counted, and named on Content packs by its relative path in fixed words (never the text).
void leave_out(ContentRead& out, const std::wstring& rel, const char* words) {
  ++out.refused;
  if (out.left_out.size() < kMaxLeftOut) out.left_out.push_back(en::core::ContentError{key_of(rel), 0, words});
}

void read_folder(const std::wstring& root, const std::wstring& rel, int depth, en::core::FolderBudget& budget,
                 ContentRead& out) {
  WIN32_FIND_DATAW f{};
  const std::wstring pattern = root + (rel.empty() ? L"" : L"\\" + rel) + L"\\*";
  HANDLE h = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, 0);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    const std::wstring name = f.cFileName;
    if (name == L"." || name == L"..") continue;
    const std::wstring path = rel.empty() ? name : rel + L"\\" + name;
    if ((f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
      leave_out(out, path, "is a link, which is never followed");  // never out of the folder
    } else if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
      if (depth < kMaxDepth) {
        read_folder(root, path, depth + 1, budget, out);
      } else {
        leave_out(out, path, "is a folder nested too deep: four levels are read");
      }
    } else if (content_file(name)) {
      using Room = en::core::FolderBudget::Room;
      if (budget.room(0) == Room::Files) {
        leave_out(out, path, "is past the 256 files read");
        continue;
      }
      std::string key = key_of(path);
      std::optional<std::string> text = read_text(root + L"\\" + path, en::core::content_file_cap(key));
      if (!text || key.empty()) {
        leave_out(out, path, "could not be read");  // one past its cap is given, at its cap, for the load to refuse
        continue;
      }
      if (budget.room(text->size()) != Room::Yes) {
        leave_out(out, path, "is past the 8 MB read in all");
        continue;
      }
      budget.kept(text->size());
      out.overrides.push_back(
          en::core::ContentFile{std::move(key), std::move(*text), en::core::ContentOrigin::Override});
    }
  } while (FindNextFileW(h, &f));
  FindClose(h);
}

// T6: the folder's changes since the last load, as T10 made them; true when their parts were taken.
bool take_next(Shell& s, en::core::Core& core) {
  if (ContentNext* n = s.content_next.exchange(nullptr, std::memory_order_acq_rel)) s.content_waiting.reset(n);
  if (!s.content_waiting || core.conversation().state() != en::proto::ConvState::Closed) return false;
  const FolderRead standing = profiles_standing(s.content_waiting->again.files, s.content_waiting->read_at);
  if (standing == FolderRead::Wait) return false;
  const std::unique_ptr<ContentNext> n = std::move(s.content_waiting);
  if (standing == FolderRead::Older) {
    s.watch_ask.store(true, std::memory_order_release);
    if (s.watch_wake != nullptr) SetEvent(s.watch_wake);
    return false;
  }
  en::core::record_left_out(s.content_view, n->left_out);
  // The files in use again, after a read that was refused: the page is to say that they load.
  const bool down = s.content_view.reloads.empty() || !s.content_view.reloads.front().ok;
  if (standing == FolderRead::Same && !down) return false;
  const bool ok = static_cast<bool>(n->again.parts);
  const std::vector<en::core::ContentError> errors =
      ok ? std::vector<en::core::ContentError>{} : std::move(n->again.parts.error());
  if (ok) core.take_content(std::move(*n->again.parts));
  en::core::record_load(s.content_view, n->again.files, errors, core, n->realm, since_ms(),
                        en::proto::ReloadLayer::Overrides, n->again.held);
  const std::vector<en::core::ContentError> warnings = ok ? warnings_of(core) : std::vector<en::core::ContentError>{};
  log(Line("content_load").word("why", "files").flag("ok", ok).num("files", n->again.files.size())
          .num("errors", errors.size()).num("warnings", warnings.size()).num("held", n->again.held.size()),
      ok && n->again.held.empty() ? LogLevel::Info : LogLevel::Warn);
  // One notice, in the content layer's fixed words (draft words, for review); never the same one twice in a row.
  std::string text;
  if (!ok) {
    text = "EldenNet could not load a content file, so the earlier content stays in use: " +
           en::core::describe(errors.front());
  } else if (!n->again.held.empty()) {
    text = "EldenNet could not use a file of yours, so its earlier version stays in use: " +
           en::core::describe(en::core::to_content_error(n->again.held.front()));
  } else if (!warnings.empty()) {
    text = "EldenNet content warning: " + en::core::describe(warnings.front());
  }
  if (text != s.content_said) {
    s.content_said = text;
    s.content_notice = std::move(text);  // empty: one not yet shown is out of date
  }
  if (ok) profiles_loaded(s, core, std::move(n->again.files), n->realm, std::move(n->last));
  return ok;
}

}  // namespace

std::wstring overrides_folder(const Shell& s) {
  return s.paths.data.empty() ? std::wstring() : s.paths.data + L"\\overrides";
}

void read_overrides(const Shell& s, ContentRead& out) {
  const std::wstring root = overrides_folder(s);
  if (root.empty()) return;
  const DWORD attributes = GetFileAttributesW(root.c_str());
  out.folder = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
  en::core::FolderBudget budget;
  if (out.folder) read_folder(root, L"", 0, budget, out);
}

void read_content(Shell& s) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    auto* c = new ContentRead();  // handed to T6, which keeps it for the process (R14)
    read_overrides(s, *c);
    const bool asked = eval_asked();
    if (asked && kProbeBuild) c->realm = en::core::Realm::Eval;
    if (asked) {
      log(Line("realm").word("asked", "eval").flag("accepted", kProbeBuild).flag("probe_build", kProbeBuild),
          kProbeBuild ? LogLevel::Info : LogLevel::Warn);
    }
    log(Line("content").flag("overrides", c->folder).num("files", c->overrides.size()).num("refused", c->refused)
            .word("realm", c->realm == en::core::Realm::Eval ? "eval" : "game"));
    auto* from = new ContentRead(*c);  // T10's own copy: the folder is watched from what was read here
    s.content.store(c, std::memory_order_release);
    SetEvent(s.wake);
    s.watch_from.store(from, std::memory_order_release);
    if (s.watch_wake != nullptr) SetEvent(s.watch_wake);
  });
}

bool content_tick(Shell& s, en::core::Core& core) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, false, [&] {
    ContentRead* c = s.content.exchange(nullptr, std::memory_order_acq_rel);
    if (c == nullptr) return take_next(s, core);
    std::vector<en::core::ContentFile> files = en::core::builtin_content();
    for (const en::core::ContentFile& f : c->overrides) files.push_back(f);
    const std::vector<en::core::ContentError> errors = core.load_content(files, c->realm);
    // Content packs (PAGES §4.6.9): what the read left out, then this load.
    en::core::record_left_out(s.content_view, c->left_out);
    en::core::record_load(s.content_view, files, errors, core, c->realm, since_ms(), en::proto::ReloadLayer::All);
    if (errors.empty()) profiles_loaded(s, core, files, c->realm);  // the profile editor's checks and loads
    const std::vector<en::core::ContentError> warnings = warnings_of(core);
    // The errors by count alone: their words name the file's keys, and the log takes words of its own shape only.
    log(Line("content_load").flag("ok", errors.empty()).num("files", files.size()).num("errors", errors.size())
            .num("personas", core.directory().size()).num("bound", core.directory().index().rows())
            .num("warnings", warnings.size()).num("disabled", core.directory().pack().disabled_personas.size())
            .flag("checks", !s.build_key.empty() && core.identity().checks().record(s.build_key).build == s.build_key),
        errors.empty() && warnings.empty() ? LogLevel::Info : LogLevel::Warn);
    // Shown to the player once (NPC §4.7): the first warning's file, key and line in fixed words, and how many more.
    // Draft words, for review.
    const std::vector<en::core::ContentError>& shown = !errors.empty() ? errors : warnings;
    if (!shown.empty()) {
      std::string text = std::string(!errors.empty() ? "EldenNet could not load a content file: "
                                                     : "EldenNet content warning: ") +
                         en::core::describe(shown.front());
      if (shown.size() > 1) text += " (and " + std::to_string(shown.size() - 1) + " more)";
      s.content_said = text;
      s.content_notice = std::move(text);
    }
    c->overrides.clear();
    return true;
  });
}

void conversation_out(Shell& s, const en::core::Core& core, en::core::Outputs& out) noexcept {
  en::proto::ffi_guard(en::proto::Component::DllMain, [&] {
    // The talk key, before what it opened: a press that opens nothing may say nothing on the screen. Whom it was for by
    // the content's own id; with no one, the nearest character's row, which the content may not know.
    if (out.filmed) log(Line("filmed").flag("on", *out.filmed));  // a scene of the game's own (scene.hpp)
    for (const en::core::CalledNote& n : out.called) {  // to a fight, or gone from it again (Lodestar's round 53)
      log(Line("called").flag("here", n.here).word("who", n.who.empty() ? std::string_view("none") : std::string_view(n.who))
              .num("row", n.row).num("type", n.type).flag("near", !n.followed));
    }
    if (out.spoke) log(Line("not_silent").num("row", *out.spoke));  // recorded as having no line of the game's own
    for (const en::core::TakenNote& n : out.taken) {  // the game's own talk (O267), in numbers alone
      Line l("game_talk");
      l.word("what", en::core::to_string(n.what)).flag("ok", n.ok);
      l.num("lines", n.lines).num("more", n.more).num("ms", n.ms);
      log(l);
    }
    for (const en::core::QuestionNote& n : out.question) {  // the game's question or list (O286), in numbers alone
      log(Line("game_question").word("what", en::core::to_string(n.what)).flag("ok", n.ok).num("id", n.id).num("n", n.n)
              .num("ms", n.ms));
    }
    for (const en::core::WayNote& n : out.way) {  // the way to the game's own page for the player (0024 §10)
      log(Line("way").word("what", en::core::to_string(n.what)).num("ms", n.ms));
    }
    for (const en::core::BuyNote& n : out.bought) {  // one good bought or sold in one go: never which, nor for how much
      log(Line(n.selling ? "sell" : "buy")
              .word("what", en::core::to_string(n.what))
              .word("end", n.end ? en::core::to_string(*n.end) : std::string_view("none"))
              .num("ms", n.ms));
    }
    lines_want(s, out.talk_want);
#if EN_HAND
    hand_want(out.hide_lines);
#endif
#if EN_HAND_TURN
    turn_want(out.turn);
#endif
    rows_want(s, out.rows_want);
#if EN_ANSWERS
    answer_want(out.choose, out.ui.chat);
    open_want(out.open_talk, out.ui);
    goods_want(out.buy);
#endif
    if (out.key) {
      Line l("key");
      l.word("what", out.key->what).word("who", out.key->who.empty() ? std::string_view("none") : std::string_view(out.key->who));
      if (out.key->row != 0) {
        l.num("row", out.key->row).num("model", out.key->model)
            .num("dm", static_cast<std::uint64_t>(std::clamp(out.key->m, 0.0f, 1000.0f) * 10.0f));
      }
      log(l);
    }
    for (const en::proto::RequestId id : out.cancels) ai_cancel(s, id);
    voice_orders(s, core, out.voice);
    // The model calls' record (en-core's calls.hpp): each request's row and the pages shown, before the requests go,
    // so that one the model client does not take ends its row.
    en::core::record_step(s.calls, out, since_ms());
    for (en::proto::LlmRequest& r : out.requests) (void)ai_submit(s, std::move(r));
    for (const en::core::Commit& c : out.commits) {
      // A commit by its kind and numbers: its text is chat, never for the log (PV rules).
      Line l("commit");
      l.word("kind", kind_word(c.kind)).num("conv", c.conv);
      if (c.kind == en::core::Commit::Kind::NpcSaid || c.kind == en::core::Commit::Kind::NpcPage ||
          c.kind == en::core::Commit::Kind::CutOff) {
        l.num("reply", c.reply).num("page", c.page);
      }
      if (c.kind == en::core::Commit::Kind::PlayerSaid || c.kind == en::core::Commit::Kind::NpcSaid ||
          c.kind == en::core::Commit::Kind::NpcPage) {
        l.num("chars", c.text.size());
      }
      if (c.kind == en::core::Commit::Kind::PlayerSaid && !c.chosen.empty()) {
        // Whose the line was and by what sign (NPC §9.2); a character the player wrote is never named.
        l.word("who", c.own ? std::string_view("own") : std::string_view(c.persona));
        l.word("chosen", c.chosen).num("of", c.of);
      }
      if (c.kind == en::core::Commit::Kind::NpcSaid) l.word("voice", voice_word(s, c.persona));
      if (c.kind == en::core::Commit::Kind::Ended) {
        l.word("reason", en::core::to_string(c.reason)).num("player_lines", c.player_lines);
        l.num("committed", c.committed);
      }
      log(l);
    }
    if (const auto& h = out.answer_held; h) {
      log(Line("answer_held").word("what", h->what).word("by", h->by).num("ms", h->ms));
    }
    if (out.ended) log(Line("conversation").word("ended", en::core::to_string(*out.ended)));
  });
}

}  // namespace eldennet
