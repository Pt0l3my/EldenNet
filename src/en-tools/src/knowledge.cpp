// eldennet-engine lint --knowledge, golden --unlock, golden --pick and explain: the knowledge files' lints, the unlock
// golden (proposal 0006 §9.3, §9.4; en-core's units_lint.hpp), the pick golden (proposal 0010 §3 rule 5), the
// encyclopedia's (proposal 0015 §9) and the deriver's paths (proposal 0009 §2.3), over a content folder and the fixture
// flag states.
//
//   eldennet-engine explain --knowledge <content folder> --npc ID [--unit lore.<...>[#part]] [layers]
//   eldennet-engine explain --knowledge <content folder> --inside [--npc ID]... [layers]
//   eldennet-engine lint --knowledge <content folder> --states DIR [--release] [layers]
//   eldennet-engine golden [check|update] --unlock <content folder> --states DIR --golden FILE [--npc ID]...
//                                           [--per-npc] [layers]
//   eldennet-engine golden [check|update] --pick <content folder> --states DIR --cases FILE --golden FILE [layers]
//   eldennet-engine golden [check|update] --book <content folder> --states DIR --golden FILE [layers]
//
// --cases FILE: the pick's fixture turns, a TOML file of [[case]] tables: name, npc, state (a file of --states), and
// any of player, npc_last, shown, since, cued, region, nearby, lines, and [[case.event]] tables (kind, subject,
// object; `prompt = true` on the first for the event that prompted the line). Invented talk, in our own words.
//
// --npc ID: the golden covers these NPCs only (every NPC with a knowledge file when none is given).
//
// --inside: every tie from inside of a [belongs], each unit it opens beside the text written for one who is of the
// thing that the character is then given in the outside account's place, or "given as it stands" where the unit has
// no such text (Lore's e175.2: each is read as a sentence said to that character). A part another tie gives (its own
// tie) is listed only under that tie, and one the tie holds back but no path gives is "held back, never given"
// (Lore's e185). With --npc, those NPCs only. Unlike the lint, it prints the texts.
//
// Layers, for test content (each may be given more than once, read in order):
//   --overrides DIR     a folder laid over the content as the player's overrides are (a test catalogue, the fixtures)
//   --bind ID=FILE      a test-only persona: its row joins the index, its file is personas/ID.toml
//   --characters FILE   profiles with no stage track, until the content has its index of characters: a TOML file of
//                       [[character]] tables (id, at, home)
//
// lint prints every finding ("KN4 warn <file>:<line>: <key>: ...") and the errors of the content's own load; golden
// compares the unlock golden (or, with --pick, each case's lines: a standing line as `always`, a chosen one with its
// score) with FILE, or rewrites it.
//
// Exit codes: 0 no error (warnings and reports are printed), or the golden agrees or was written; 1 an error, or the
// golden differs; 2 a usage error, or an input that cannot be read.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <toml.hpp>

#include "en/core/content.hpp"
#include "en/core/core.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/speech_content.hpp"  // kLightPath
#include "en/core/units_lint.hpp"
#include "eval_run.hpp"    // read_content_folder
#include "golden_run.hpp"  // read_file

namespace {

namespace fs = std::filesystem;
using namespace en;
using tools::read_content_folder;
using tools::read_file;

void knowledge_usage(bool golden) {
  if (golden) {
    std::fputs("usage: eldennet-engine golden [check|update] --pick <content folder> --states DIR --cases FILE --golden FILE\n",
               stderr);
  }
  std::fputs(golden ? "usage: eldennet-engine golden [check|update] --unlock <content folder> --states DIR --golden FILE\n"
                      "                              [--npc ID]... [--per-npc] [--overrides DIR]... [--bind ID=FILE]...\n"
                      "                              [--characters FILE]\n"
                      "       eldennet-engine golden [check|update] --book <content folder> --states DIR --golden FILE\n"
                    : "usage: eldennet-engine lint --knowledge <content folder> --states DIR [--release]\n"
                      "                            [--light-open FILE] [--overrides DIR]... [--bind ID=FILE]...\n"
                      "                            [--characters FILE]\n",
             stderr);
}

struct Args {
  std::string content, states, golden, characters;
  std::string cases;     // golden --pick: the fixture turns
  bool pick = false;
  bool book = false;     // golden --book: the encyclopedia's locked texts
  std::vector<std::string> overrides;
  std::vector<std::pair<std::string, std::string>> binds;
  std::vector<std::string> npcs;
  std::string unit;      // explain: a library reference
  std::vector<std::string> lines;  // explain --line: what the Tarnished types, for the names read in it
  bool explain = false;
  bool inside = false;   // explain --inside: every tie from inside, beside the text it gives
  std::string light_open;  // lint --light-open: the light check's keys that may stand in an open line (KN22)
  bool release = false;
  bool update = false;
  bool per_npc = false;  // golden update: write one file per character and an index (the form is kept afterwards)
};

struct World {
  std::vector<core::ContentFile> files;
  core::Knowledge knowledge;
  std::vector<core::LintState> states;
};

// The content with its layers, built; its states read. Prints what fails and returns the exit code.
std::optional<World> build(const Args& a, int& code) {
  code = 2;
  auto files = read_content_folder(a.content, core::ContentOrigin::Shipped);
  if (!files) {
    std::fprintf(stderr, "knowledge: %s\n", files.error().c_str());
    return std::nullopt;
  }
  for (const std::string& dir : a.overrides) {
    auto extra = read_content_folder(dir, core::ContentOrigin::Override);
    if (!extra) {
      std::fprintf(stderr, "knowledge: --overrides: %s\n", extra.error().c_str());
      return std::nullopt;
    }
    for (core::ContentFile& f : *extra) files->push_back(std::move(f));
  }
  for (const auto& [id, file] : a.binds) {
    const auto text = read_file(file, core::kContentFileMaxBytes);
    if (!text) {
      std::fputs("knowledge: --bind: the persona file cannot be read\n", stderr);
      return std::nullopt;
    }
    // Its row joins the last index given (an overrides folder's, else a copy of the content's laid over it).
    const std::string row = "\n[[persona]]\nid = \"" + id + "\"\nfile = \"personas/" + id + ".toml\"\n"
                            "npc_params = [ { param = 81900, form = \"default\", expect_name_id = 0, verified = true } ]\n"
                            "test_only = true\n";
    core::ContentFile* index = nullptr;
    for (core::ContentFile& f : *files) {
      if (f.path == core::kPersonaIndexPath) index = &f;
    }
    if (index == nullptr) {
      std::fputs("knowledge: --bind: the content has no index of personas\n", stderr);
      return std::nullopt;
    }
    if (index->origin == core::ContentOrigin::Shipped) {
      files->push_back(core::ContentFile{std::string(core::kPersonaIndexPath), index->text + row, core::ContentOrigin::Override});
    } else {
      index->text += row;
    }
    files->push_back(core::ContentFile{"personas/" + id + ".toml", *text, core::ContentOrigin::Override});
  }
  std::vector<core::KnowledgeSubject> characters;
  if (!a.characters.empty()) {
    const auto text = read_file(a.characters, core::kContentFileMaxBytes);
    toml::parse_result parsed = text ? toml::parse(*text) : toml::parse("");
    const toml::array* list = text && parsed ? parsed["character"].as_array() : nullptr;
    if (list == nullptr) {
      std::fputs("knowledge: --characters: a TOML file of [[character]] tables (id, at, home)\n", stderr);
      return std::nullopt;
    }
    for (const toml::node& n : *list) {
      const toml::table* t = n.as_table();
      if (t == nullptr) continue;
      core::KnowledgeSubject c;
      c.id = (*t)["id"].value_or(std::string());
      c.at = (*t)["at"].value_or(std::string());
      if (const toml::array* home = (*t)["home"].as_array()) {
        for (const toml::node& h : *home) c.home.push_back(h.value_or(std::string()));
      }
      characters.push_back(std::move(c));
    }
  }
  code = 1;
  auto pack = core::load_content(*files);
  if (!pack) {
    for (const core::ContentError& e : pack.error()) std::printf("error %s\n", core::describe(e).c_str());
    return std::nullopt;
  }
  auto knowledge = core::Knowledge::build(*pack, characters);
  if (!knowledge) {
    for (const core::ContentError& e : knowledge.error()) std::printf("error %s\n", core::describe(e).c_str());
    return std::nullopt;
  }
  World w{std::move(*files), std::move(*knowledge), {}};
  if (a.states.empty()) {  // explain reads no state
    code = 0;
    return w;
  }
  code = 2;
  std::error_code ec;
  std::vector<fs::path> state_files;
  for (fs::directory_iterator it(a.states, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_regular_file(ec) && it->path().extension() == ".toml") state_files.push_back(it->path());
  }
  if (ec || state_files.empty()) {
    std::fputs("knowledge: --states: a folder of fixture flag states (*.toml)\n", stderr);
    return std::nullopt;
  }
  std::sort(state_files.begin(), state_files.end());
  for (const fs::path& f : state_files) {
    const auto text = read_file(f.string(), core::kContentFileMaxBytes);
    auto fs_state = text ? w.knowledge.fixture(*text) : proto::Expected<core::FlagState, std::string>(proto::Unexpected{std::string()});
    if (!fs_state) {
      std::fprintf(stderr, "knowledge: --states: %s is no fixture flag state\n", f.filename().string().c_str());
      return std::nullopt;
    }
    w.states.push_back(core::LintState{f.stem().string(), std::move(*fs_state)});
  }
  code = 0;
  return w;
}

std::optional<Args> parse(int argc, char** argv, bool golden, bool explain = false) {
  Args a;
  a.explain = explain;
  for (int i = 1; i < argc; ++i) {
    const std::string s = argv[i];
    const bool more = i + 1 < argc;
    if (s == "--help" || s == "-h") return std::nullopt;
    if ((s == "--knowledge" || s == "--unlock") && more && a.content.empty()) {
      a.content = argv[++i];
    } else if (s == "--book" && more && golden && a.content.empty()) {
      a.content = argv[++i];
      a.book = true;
    } else if (s == "--pick" && more && golden && a.content.empty()) {
      a.content = argv[++i];
      a.pick = true;
    } else if (s == "--cases" && more && golden && a.cases.empty()) {
      a.cases = argv[++i];
    } else if (s == "--states" && more && a.states.empty()) {
      a.states = argv[++i];
    } else if (s == "--golden" && more && golden && a.golden.empty()) {
      a.golden = argv[++i];
    } else if (s == "--characters" && more && a.characters.empty()) {
      a.characters = argv[++i];
    } else if (s == "--overrides" && more) {
      a.overrides.emplace_back(argv[++i]);
    } else if (s == "--bind" && more) {
      const std::string bind = argv[++i];
      const auto eq = bind.find('=');
      if (eq == std::string::npos || eq == 0 || eq + 1 == bind.size()) return std::nullopt;
      a.binds.emplace_back(bind.substr(0, eq), bind.substr(eq + 1));
    } else if (s == "--npc" && more && (golden || explain)) {
      a.npcs.emplace_back(argv[++i]);
    } else if (s == "--unit" && more && explain && a.unit.empty()) {
      a.unit = argv[++i];
    } else if (s == "--line" && more && explain) {
      a.lines.emplace_back(argv[++i]);
    } else if (s == "--inside" && explain) {
      a.inside = true;
    } else if (s == "--light-open" && more && !golden && !explain && a.light_open.empty()) {
      a.light_open = argv[++i];
    } else if (s == "--release" && !golden) {
      a.release = true;
    } else if (s == "--per-npc" && golden) {
      a.per_npc = true;
    } else if (golden && (s == "check" || s == "update" || s == "--update")) {
      a.update = s != "check";
    } else {
      return std::nullopt;
    }
  }
  if (explain) {
    const bool ok = a.inside || !a.lines.empty() ? a.unit.empty() : a.npcs.size() == 1;
    return ok && !a.content.empty() && a.states.empty() ? std::optional(a) : std::nullopt;
  }
  if (a.content.empty() || a.states.empty() || (golden && a.golden.empty())) return std::nullopt;
  if (a.pick != !a.cases.empty() || (a.pick && (!a.npcs.empty() || a.per_npc))) return std::nullopt;
  return a;
}

// Our own diff of two goldens: the lines of one side the other lacks, under the header (and, for a text, the unit)
// they stand below.
void print_diff(const std::string& before, const std::string& now) {
  const auto lines = [](const std::string& text) {
    std::vector<std::string> out;
    std::string header, unit;
    std::size_t at = 0;
    while (at < text.size()) {
      const std::size_t end = std::min(text.find('\n', at), text.size());
      const std::string line = text.substr(at, end - at);
      at = end + 1;
      if (line.empty() || line[0] == '#') continue;
      if (line.rfind("== ", 0) == 0) {
        header = line;
      } else if (line[0] != ' ') {
        unit = line.substr(line.rfind(' ') + 1);
        out.push_back(header + "  " + line);
      } else {
        out.push_back(header + "  " + unit + ":" + line);
      }
    }
    return out;
  };
  const std::vector<std::string> a = lines(before), b = lines(now);
  for (const std::string& l : a) {
    if (std::find(b.begin(), b.end(), l) == b.end()) std::printf("- %s\n", l.c_str());
  }
  for (const std::string& l : b) {
    if (std::find(a.begin(), a.end(), l) == a.end()) std::printf("+ %s\n", l.c_str());
  }
}

// Whether a golden file is an index: its first line that is no comment starts with `@ `. (No line of the one-file
// form does.)
bool is_index(const std::string& text) {
  std::size_t at = 0;
  while (at < text.size()) {
    const std::size_t end = std::min(text.find('\n', at), text.size());
    if (end > at && text[at] != '#') return text.compare(at, 2, "@ ") == 0;
    at = end + 1;
  }
  return false;
}

// The files an index names, as written (`<folder>/<id>.txt`). An index names only files of its own shape: each line
// that is no comment is `@ <folder>/<id>.txt`, <id> in a persona id's characters (so no `..`, no absolute path and
// no other folder), in order by id. `bad` takes the number of the first line that is not (0: none).
std::vector<std::string> index_files(const std::string& text, std::string_view folder, std::size_t& bad) {
  std::vector<std::string> out;
  std::string last;
  std::size_t at = 0, number = 0;
  bad = 0;
  while (at < text.size()) {
    const std::size_t end = std::min(text.find('\n', at), text.size());
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    ++number;
    if (line.empty() || line[0] == '#') continue;
    const std::string head = "@ " + std::string(folder) + "/";
    const bool shaped = line.size() > head.size() + 4 && line.compare(0, head.size(), head) == 0 &&
                        line.compare(line.size() - 4, 4, ".txt") == 0;
    const std::string id = shaped ? line.substr(head.size(), line.size() - head.size() - 4) : std::string();
    const bool slug = !id.empty() && id.size() <= 64 && id[0] >= 'a' && id[0] <= 'z' &&
                      std::all_of(id.begin(), id.end(), [](char c) {
                        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
                      });
    if (!slug || id <= last) {
      if (bad == 0) bad = number;
      continue;
    }
    last = id;
    out.push_back(line.substr(2));
  }
  return out;
}

// The unlock golden as one file per character: FILE is the index, and the files stand in the folder beside it that
// bears its name without the extension. Update writes them and removes a file the old index names and the new one
// does not (nothing else in the folder is touched); check compares the index, then each file.
int golden_per_npc(const Args& args, const World& world, const std::optional<std::string>& before) {
  const fs::path index_path(args.golden);
  const std::string folder = index_path.stem().string();
  const fs::path dir = index_path.parent_path() / folder;
  const std::vector<std::string> npcs = core::unlock_npcs(world.knowledge, args.npcs);
  const std::string index = core::unlock_index(world.knowledge, folder, args.npcs);
  std::size_t bad = 0;
  const std::vector<std::string> listed = before ? index_files(*before, folder, bad) : std::vector<std::string>{};
  if (bad != 0) {
    std::fprintf(stderr, "golden: line %zu of the index is not `@ %s/<id>.txt`, in order by id\n", bad, folder.c_str());
    return 2;
  }
  const std::vector<std::string> now_listed = index_files(index, folder, bad);
  const auto one = [&](const std::string& npc) {
    const std::vector<std::string> only = {npc};
    return core::unlock_golden(world.knowledge, world.states, only);
  };
  if (args.update) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    for (const std::string& npc : npcs) {
      std::ofstream out(dir / (npc + ".txt"), std::ios::binary | std::ios::trunc);
      out << one(npc);
      if (!out) {
        std::fputs("golden: a golden file cannot be written\n", stderr);
        return 2;
      }
    }
    // A character that left the index leaves the folder: only a file the old index names (each `<folder>/<id>.txt`
    // by the check above), and nothing else.
    for (const std::string& old : listed) {
      if (std::find(now_listed.begin(), now_listed.end(), old) == now_listed.end()) {
        fs::remove(dir / old.substr(folder.size() + 1), ec);
      }
    }
    std::ofstream out(index_path, std::ios::binary | std::ios::trunc);
    out << index;
    if (!out) {
      std::fputs("golden: the golden file cannot be written\n", stderr);
      return 2;
    }
    std::printf("golden: wrote %s and %zu files beside it\n", args.golden.c_str(), npcs.size());
    return 0;
  }
  bool differs = false;
  // The index first: a character with no file, or a file with no character. With --npc the golden covers the NPCs
  // named and no others, as the one-file form does.
  if (before && *before != index) {
    for (const std::string& l : listed) {
      if (std::find(now_listed.begin(), now_listed.end(), l) == now_listed.end()) std::printf("- @ %s\n", l.c_str());
    }
    for (const std::string& l : now_listed) {
      if (std::find(listed.begin(), listed.end(), l) == listed.end()) std::printf("+ @ %s\n", l.c_str());
    }
    differs = true;
  }
  for (const std::string& npc : npcs) {
    const auto file = read_file((dir / (npc + ".txt")).string(), 4u * 1024 * 1024);
    const std::string now = one(npc);
    if (file && *file == now) continue;
    print_diff(file ? *file : std::string(), now);
    differs = true;
  }
  if (!differs) {
    std::printf("golden: %s agrees\n", args.golden.c_str());
    return 0;
  }
  std::puts("golden: the unlock golden differs (read the diff; golden update --unlock rewrites it)");
  return 1;
}

}  // namespace

int run_lint_knowledge(int argc, char** argv) {
  const auto args = parse(argc, argv, false);
  if (!args) {
    knowledge_usage(false);
    return 2;
  }
  int code = 0;
  const auto world = build(*args, code);
  if (!world) return code;
  core::UnitLintOptions options;
  options.release = args->release;
  std::size_t errors = 0, warnings = 0, reports = 0;
  std::vector<core::UnitFinding> self_block, keys;
  // The rest of the content's rules, by the core's own load: the wording lints, the cards' and the profiles' seed
  // lines, the indexes. A folder that passes here loads in the game, so a profile is checked with no build.
  {
    core::Core core;
    const core::Realm realm = args->overrides.empty() && args->binds.empty() ? core::Realm::Game : core::Realm::Eval;
    for (const core::ContentError& e : core.load_content(world->files, realm)) {
      std::printf("error %s\n", core::describe(e).c_str());
      ++errors;
    }
    for (const core::ContentError& e : core.content_warnings()) {
      std::printf("warning %s\n", core::describe(e).c_str());
      ++warnings;
    }
    if (errors == 0) self_block = core::lint_self_block(core.directory().pack().personas, core.knowledge(), world->states);
    if (errors == 0 && !args->light_open.empty()) {
      const auto text = read_file(args->light_open, core::kContentFileMaxBytes);
      const auto known = text ? core::parse_light_open(*text) : std::nullopt;
      const auto first = std::find_if(world->states.begin(), world->states.end(),
                                      [](const core::LintState& s) { return s.name == "fresh"; });
      const auto file = std::find_if(world->files.rbegin(), world->files.rend(),
                                     [](const core::ContentFile& f) { return f.path == core::kLightPath; });
      if (!known || first == world->states.end() || file == world->files.rend()) {
        std::fputs("knowledge: --light-open: a TOML file of short ids by persona, a state named fresh, and the keys\n",
                   stderr);
        return 2;
      }
      const auto light = core::parse_light(file->text);  // the load above has read it
      if (light) {
        keys = core::lint_light_keys(*light, core.directory().pack().personas, core.knowledge(), *first, *known);
      }
    }
  }
  std::vector<core::UnitFinding> findings = core::lint_units(world->knowledge, world->states, options);
  for (core::UnitFinding& f : self_block) findings.push_back(std::move(f));
  for (core::UnitFinding& f : keys) findings.push_back(std::move(f));
  for (core::UnitFinding& f : core::lint_calls(world->files)) findings.push_back(std::move(f));
  if (args->release) {
    for (core::UnitFinding& f : core::lint_reviews(world->files)) findings.push_back(std::move(f));
    for (core::UnitFinding& f : core::lint_reach(world->files, world->knowledge.knowledge_files())) {
      findings.push_back(std::move(f));
    }
  }
  for (const core::UnitFinding& f : findings) {
    std::printf("%s\n", core::describe(f).c_str());
    (f.level == core::LintLevel::Error ? errors : f.level == core::LintLevel::Warn ? warnings : reports) += 1;
  }
  const core::KnowledgeFiles& files = world->knowledge.knowledge_files();
  std::printf("knowledge: %zu entries, %zu NPC files, %zu states: %zu errors, %zu warnings, %zu reports\n", files.entries.size(),
              files.npcs.size(), world->states.size(), errors, warnings, reports);
  return errors == 0 ? 0 : 1;
}

// eldennet-engine explain: why a character holds a line of the library, or why not (proposal 0009 §2.3).
// explain --inside (Lore's e175.1, e175.2): a tie from inside holds its units back on every other path and gives the
// character the text written for one who is of the thing, so each such text is listed under the character it is said
// to, with the tie's key and its criteria as written.
int explain_inside(const Args& args, const World& world) {
  const core::KnowledgeFiles& files = world.knowledge.knowledge_files();
  std::size_t ties = 0, texts = 0, as_stands = 0, held = 0, elsewhere = 0;
  for (const core::NpcKnowledge& n : files.npcs) {
    if (!n.belongs.given) continue;
    if (!args.npcs.empty() && std::find(args.npcs.begin(), args.npcs.end(), n.npc) == args.npcs.end()) continue;
    for (const core::Belonging& m : n.belongs.ties) {
      const core::LoreEntry* e = m.inside ? files.entry(m.to) : nullptr;
      if (e == nullptr) continue;
      const auto ei = static_cast<std::size_t>(e - files.entries.data());
      ++ties;
      std::string when;
      for (const std::string& c : m.when.source) when += (when.empty() ? "" : " | ") + c;
      for (std::size_t pi = 0; pi < e->parts.size(); ++pi) {
        const core::KnPart& p = e->parts[pi];
        if (!m.part.empty() && p.id != m.part) continue;
        // The reader's own paths say which tie gives the part: a path opened by this tie (its key; an always-open path
        // where the tie has no criteria), by another, or none (a part with an audience of its own is given only by a
        // tie to that part, so a tie to the whole holds it back and gives it nothing).
        const auto of_part = [&](const core::DerivedPath& d) { return d.entry == ei && d.lore_part == pi; };
        const bool mine = std::any_of(n.paths.begin(), n.paths.end(), [&](const core::DerivedPath& d) {
          return of_part(d) && (m.when.given ? d.gate == m.at : d.gate.empty());
        });
        const std::string head = n.npc + "  " + e->id + "#" + p.id + "  " + m.at + ", when " + (when.empty() ? "true" : when);
        if (!mine) {
          if (std::any_of(n.paths.begin(), n.paths.end(), of_part)) {
            ++elsewhere;  // listed under the tie that gives it
          } else {
            ++held;
            std::printf("%s: held back, never given\n", head.c_str());
          }
          continue;
        }
        bool any = false;
        for (const core::KnVersion& v : p.versions) {
          if (v.inside.empty()) continue;
          any = true;
          ++texts;
          std::printf("%s:\n    %s\n", head.c_str(), v.inside.c_str());
        }
        if (!any) {
          ++as_stands;
          std::printf("%s: given as it stands\n", head.c_str());
        }
      }
    }
  }
  std::printf("explain: %zu ties from inside, %zu texts given from inside, %zu units given as they stand, %zu held back and "
              "never given, %zu listed under another tie\n",
              ties, texts, as_stands, held, elsewhere);
  return 0;
}

int run_explain(int argc, char** argv) {
  const auto args = parse(argc, argv, false, true);
  if (!args) {
    std::fputs("usage: eldennet-engine explain --knowledge <content folder> --npc ID [--unit lore.<...>[#part]]\n"
               "                               [--overrides DIR]... [--bind ID=FILE]... [--characters FILE]\n"
               "       eldennet-engine explain --knowledge <content folder> --inside [--npc ID]... [layers]\n"
               "       eldennet-engine explain --knowledge <content folder> --line TEXT... [layers]\n",
               stderr);
    return 2;
  }
  int code = 0;
  const auto world = build(*args, code);
  if (!world) return code;
  if (args->inside) return explain_inside(*args, *world);
  if (!args->lines.empty()) {  // the names and other words the pick reads in a line typed in a hurry (LineRead)
    for (const std::string& line : args->lines) {
      std::string read;
      const core::LineRead as = world->knowledge.line_read(line);
      for (const auto* some : {&as.names, &as.slips}) {
        for (const core::NameReading& r : *some) {
          read += (read.empty() ? "" : ", ") + ("\"" + r.typed + "\" read as \"" + r.name + "\"");
        }
      }
      std::printf("%s: %s\n", line.c_str(), read.empty() ? "as typed" : read.c_str());
    }
    // It runs before a reply's first word: how long the longest of them takes (a Release build's figure counts).
    const std::string& longest = *std::max_element(args->lines.begin(), args->lines.end(),
                                                   [](const auto& a, const auto& b) { return a.size() < b.size(); });
    constexpr int kTimes = 200;
    std::size_t read = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < kTimes; ++i) {
      const core::LineRead as = world->knowledge.line_read(longest);
      read += as.names.size() + as.slips.size();
    }
    const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - start;
    std::printf("explain: %zu lines; the longest, %zu words, took %.0f us (the mean of %d; %zu words read in it)\n",
                args->lines.size(), core::topic_words(longest).size(), took.count() / kTimes, kTimes, read / kTimes);
    return 0;
  }
  const core::KnowledgeFiles& files = world->knowledge.knowledge_files();
  const core::NpcKnowledge* n = files.npc(args->npcs[0]);
  if (n == nullptr) {
    std::fprintf(stderr, "explain: %s has no knowledge file\n", args->npcs[0].c_str());
    return 2;
  }
  std::optional<core::LoreRef> ref;
  if (!args->unit.empty()) {
    ref = core::parse_lore_ref(args->unit);
    if (!ref || files.entry(ref->entry) == nullptr) {
      std::fprintf(stderr, "explain: --unit: %s names no entry of the library\n", args->unit.c_str());
      return 2;
    }
  }
  const auto joined = [](const std::vector<std::string>& words) {
    std::string out;
    for (const std::string& w : words) out += (out.empty() ? "" : ", ") + w;
    return out.empty() ? std::string("none") : out;
  };
  const auto name = [&](std::size_t entry, std::size_t part) { return files.entries[entry].id + "#" + files.entries[entry].parts[part].id; };
  const auto wanted = [&](std::size_t entry, std::size_t part) {
    return !ref || (files.entries[entry].id == ref->entry && (ref->part.empty() || files.entries[entry].parts[part].id == ref->part));
  };
  if (!n->belongs.given) {
    // A hand-made file: each unit by the segment that links it.
    std::size_t shown = 0;
    for (const core::LinkedUnit& l : n->linked) {
      if (!wanted(l.entry, l.lore_part)) continue;
      const core::Segment& seg = n->segments[l.segment];
      std::printf("%-7s %s  linked by hand in segment %s\n", seg.certainty ? core::to_string(*seg.certainty) : "-",
                  name(l.entry, l.lore_part).c_str(), seg.id.c_str());
      ++shown;
    }
    std::printf("explain: %s links by hand (no [belongs]): %zu of its %zu units shown\n", n->npc.c_str(), shown, n->linked.size());
    return 0;
  }
  const core::Belongs& be = n->belongs;
  std::vector<std::string> also, ties;
  for (const core::Belonging& m : be.also) {
    also.push_back((!m.race.empty() ? "race:" + m.race : !m.faction.empty() ? "faction:" + m.faction : "kind:" + m.kind) + " (" + m.at + ")");
  }
  for (const core::Belonging& m : be.ties) {
    ties.push_back(m.to + (m.part.empty() ? "" : "#" + m.part) + (m.as.empty() ? "" : "/" + m.as) + (m.inside ? ", inside" : "") + " (" + m.at + ")");
  }
  std::printf("explain: %s\n  ground: %s\n  been: %s\n  heard: %s\n  kinds: %s\n  also: %s\n  ties: %s\n", n->npc.c_str(),
              be.ground_given ? joined(be.ground).c_str() : "its persona's home", joined(be.been).c_str(),
              joined(be.heard).c_str(), joined(be.kinds).c_str(), joined(also).c_str(), joined(ties).c_str());
  if (be.apart) std::printf("  apart: it holds nothing of what everyone knows\n");
  if (!be.without.empty()) std::printf("  without: %s\n", joined(be.without).c_str());
  std::size_t shown = 0;
  for (const core::DerivedPath& p : n->paths) {
    if (!wanted(p.entry, p.lore_part)) continue;
    std::printf("%-7s %s  by %s%s%s\n", core::to_string(p.certainty), name(p.entry, p.lore_part).c_str(), p.by.c_str(),
                p.gate.empty() ? "" : ", behind ", p.gate.c_str());
    ++shown;
  }
  if (ref) {
    // What of the reference no path gives, with the audience it would have had to meet.
    for (std::size_t ei = 0; ei < files.entries.size(); ++ei) {
      const core::LoreEntry& e = files.entries[ei];
      for (std::size_t pi = 0; pi < e.parts.size(); ++pi) {
        if (!wanted(ei, pi)) continue;
        const bool held = std::any_of(n->paths.begin(), n->paths.end(), [&](const core::DerivedPath& p) { return p.entry == ei && p.lore_part == pi; });
        if (held) continue;
        std::vector<std::string> audience;
        for (const core::Audience& a : e.parts[pi].known_to.empty() ? e.known_to : e.parts[pi].known_to) {
          audience.push_back(core::to_string(a) + (a.certainty == core::Certainty::Fact ? "" : std::string("~") + core::to_string(a.certainty)));
        }
        const auto inside = std::find_if(be.ties.begin(), be.ties.end(), [&](const core::Belonging& m) {
          return m.inside && m.to == e.id && (m.part.empty() || m.part == e.parts[pi].id);
        });
        const std::string unit = e.id + "#" + e.parts[pi].id;
        const bool kept = std::any_of(be.without.begin(), be.without.end(), [&](const std::string& w) { return w == e.id || w == unit; });
        const std::string why = e.about == n->npc      ? std::string("the entry tells of this character")
                                : kept                 ? std::string("kept from it by belongs.without")
                                : inside != be.ties.end() ? "held back by " + inside->at + ", an involvement from inside, and never given"
                                                          : "it meets none of the audience: " + joined(audience);
        std::printf("-       %s  not held: %s%s\n", name(ei, pi).c_str(), why.c_str(),
                    e.category == "places" && audience.empty() ? " (nor is the region its ground, been, heard or a neighbour)" : "");
      }
    }
  }
  std::printf("explain: %zu paths shown of %zu, to %zu units of the library's %zu entries\n", shown, n->paths.size(), n->linked.size(),
              files.entries.size());
  return 0;
}

int run_golden_unlock(int argc, char** argv) {
  const auto args = parse(argc, argv, true);
  if (!args) {
    knowledge_usage(true);
    return 2;
  }
  int code = 0;
  const auto world = build(*args, code);
  if (!world) return code;
  // One file per character when the golden is already an index, or an update asks for that form.
  const auto existing = read_file(args->golden, 4u * 1024 * 1024);
  if (!args->book && ((existing && is_index(*existing)) || (args->update && args->per_npc))) {
    return golden_per_npc(*args, *world, existing);
  }
  const std::string now = args->book ? core::book_golden(world->knowledge, world->states)
                                     : core::unlock_golden(world->knowledge, world->states, args->npcs);
  if (args->update) {
    std::ofstream out(args->golden, std::ios::binary | std::ios::trunc);
    out << now;
    if (!out) {
      std::fputs("golden: the golden file cannot be written\n", stderr);
      return 2;
    }
    std::printf("golden: wrote %s\n", args->golden.c_str());
    return 0;
  }
  const auto before = read_file(args->golden, 4u * 1024 * 1024);
  if (!before) {
    std::fputs("golden: the golden file cannot be read (golden update writes it)\n", stderr);
    return 2;
  }
  if (*before == now) {
    std::printf("golden: %s agrees\n", args->golden.c_str());
    return 0;
  }
  print_diff(*before, now);
  std::printf("golden: the %s golden differs (read the diff; golden update rewrites it)\n", args->book ? "encyclopedia's" : "unlock");
  return 1;
}

namespace {

// One fixture turn of the pick golden: who speaks, at which state, what was said and how things stand.
struct PickCase {
  std::string name, npc, state;
  std::vector<std::string> player, shown, since;
  std::string npc_last, cued;
  core::TurnSituation situation;
  std::size_t lines = core::kKnowledgeLinesDefault;
};

bool plain_name(std::string_view s) {
  return !s.empty() && s.size() <= 64 && std::all_of(s.begin(), s.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

// The cases file, read strictly: a key it does not know, a value of the wrong kind or a name given twice is an error.
proto::Expected<std::vector<PickCase>, std::string> read_cases(const std::string& text) {
  toml::parse_result parsed = toml::parse(text);
  if (!parsed) return proto::Unexpected{std::string("is no TOML: ") + std::string(parsed.error().description())};
  const toml::table& root = parsed.table();
  const toml::array* list = root["case"].as_array();
  if (list == nullptr || root.size() != 1) return proto::Unexpected{std::string("holds [[case]] tables and nothing else")};
  std::vector<PickCase> out;
  for (std::size_t i = 0; i < list->size(); ++i) {
    const std::string at = "case[" + std::to_string(i) + "]";
    const toml::table* t = (*list)[i].as_table();
    if (t == nullptr) return proto::Unexpected{at + ": is a table"};
    PickCase c;
    bool bad = false;
    const auto text_of = [&](const toml::node& n, std::string& into) {
      if (const auto v = n.value<std::string>(); v && n.is_string()) {
        into = *v;
      } else {
        bad = true;
      }
    };
    const auto texts_of = [&](const toml::node& n, std::vector<std::string>& into) {
      const toml::array* a = n.as_array();
      if (a == nullptr) {
        bad = true;
        return;
      }
      for (const toml::node& e : *a) text_of(e, into.emplace_back());
    };
    for (const auto& [key, node] : *t) {
      const std::string_view k = key.str();
      if (k == "name") {
        text_of(node, c.name);
      } else if (k == "npc") {
        text_of(node, c.npc);
      } else if (k == "state") {
        text_of(node, c.state);
      } else if (k == "player") {
        texts_of(node, c.player);
      } else if (k == "npc_last") {
        text_of(node, c.npc_last);
      } else if (k == "shown") {
        texts_of(node, c.shown);
      } else if (k == "since") {
        texts_of(node, c.since);
      } else if (k == "cued") {
        text_of(node, c.cued);
      } else if (k == "region") {
        text_of(node, c.situation.region);
      } else if (k == "nearby") {
        texts_of(node, c.situation.nearby);
      } else if (k == "lines") {
        const auto v = node.value<std::int64_t>();
        if (!node.is_integer() || !v || *v < 1 || *v > 16) return proto::Unexpected{at + ".lines: is 1 to 16"};
        c.lines = static_cast<std::size_t>(*v);
      } else if (k == "event") {
        const toml::array* events = node.as_array();
        if (events == nullptr) return proto::Unexpected{at + ".event: is [[case.event]] tables"};
        for (std::size_t e = 0; e < events->size(); ++e) {
          const std::string eat = at + ".event[" + std::to_string(e) + "]";
          const toml::table* et = (*events)[e].as_table();
          if (et == nullptr) return proto::Unexpected{eat + ": is a table"};
          core::SituationEvent ev;
          bool prompt = false;
          for (const auto& [ekey, enode] : *et) {
            const std::string_view ek = ekey.str();
            if (ek == "kind") {
              text_of(enode, ev.kind);
            } else if (ek == "subject") {
              text_of(enode, ev.subject);
            } else if (ek == "object") {
              text_of(enode, ev.object);
            } else if (ek == "prompt" && enode.is_boolean()) {
              prompt = enode.value_or(false);
            } else {
              return proto::Unexpected{eat + "." + std::string(ek) + ": is no key of an event (kind, subject, object, prompt)"};
            }
          }
          if (ev.kind.empty()) return proto::Unexpected{eat + ".kind: is missing"};
          if (prompt && e != 0) return proto::Unexpected{eat + ".prompt: only the first event prompts the line"};
          if (prompt) {
            c.situation.prompt = std::move(ev);
          } else {
            c.situation.recent.push_back(std::move(ev));
          }
        }
      } else {
        return proto::Unexpected{at + "." + std::string(k) + ": is no key of a case"};
      }
      if (bad) return proto::Unexpected{at + "." + std::string(k) + ": is of the wrong kind"};
    }
    if (!plain_name(c.name)) return proto::Unexpected{at + ".name: is lower-case letters, digits and underscores"};
    if (c.npc.empty() || c.state.empty()) return proto::Unexpected{at + ": names its npc and its state"};
    if (std::any_of(out.begin(), out.end(), [&](const PickCase& o) { return o.name == c.name; })) {
      return proto::Unexpected{at + ".name: is given twice"};
    }
    out.push_back(std::move(c));
  }
  if (out.empty()) return proto::Unexpected{std::string("holds no case")};
  return out;
}

}  // namespace

int run_golden_pick(int argc, char** argv) {
  const auto args = parse(argc, argv, true);
  if (!args || !args->pick) {
    knowledge_usage(true);
    return 2;
  }
  int code = 0;
  const auto world = build(*args, code);
  if (!world) return code;
  const auto text = read_file(args->cases, core::kContentFileMaxBytes);
  if (!text) {
    std::fputs("golden: --cases: the file cannot be read\n", stderr);
    return 2;
  }
  const auto cases = read_cases(*text);
  if (!cases) {
    std::fprintf(stderr, "golden: --cases: %s\n", cases.error().c_str());
    return 2;
  }
  std::string now =
      "# The pick golden (proposal 0010 §3 rule 5): for each fixture turn of the cases file, the lines the turn shows, in\n"
      "# order: a standing line as `always`, a chosen one with its score. `eldennet-engine golden update --pick` writes it.\n";
  for (const PickCase& c : *cases) {
    const auto subject = world->knowledge.subject(c.npc);
    const auto state = std::find_if(world->states.begin(), world->states.end(),
                                    [&](const core::LintState& s) { return s.name == c.state; });
    if (!subject || state == world->states.end()) {
      std::fprintf(stderr, "golden: --cases: %s: %s\n", c.name.c_str(),
                   !subject ? "its npc has no knowledge file" : "its state is no file of --states");
      return 2;
    }
    core::TurnTalk talk;
    talk.player = c.player;
    talk.npc_last = c.npc_last;
    talk.shown_last = c.shown;
    talk.since = c.since;
    talk.cued = c.cued;
    talk.situation = &c.situation;
    talk.lines = c.lines;
    now += "\n== " + c.name + ": " + c.npc + " at " + c.state + "\n";
    for (const core::KnowledgeLine& l :
         world->knowledge.knowledge_lines(*subject, state->state, world->knowledge.derive(state->state), talk)) {
      std::string head = l.topic ? "=" + std::to_string(l.score) : std::string("always");
      head.resize(8, ' ');
      std::string certainty(core::to_string(l.certainty));
      certainty.resize(8, ' ');
      now += head + certainty + (l.offer ? "+" : "") + l.id + "\n";
    }
  }
  if (args->update) {
    std::ofstream out(args->golden, std::ios::binary | std::ios::trunc);
    out << now;
    if (!out) {
      std::fputs("golden: the golden file cannot be written\n", stderr);
      return 2;
    }
    std::printf("golden: wrote %s\n", args->golden.c_str());
    return 0;
  }
  const auto before = read_file(args->golden, 4u * 1024 * 1024);
  if (!before) {
    std::fputs("golden: the golden file cannot be read (golden update --pick writes it)\n", stderr);
    return 2;
  }
  if (*before == now) {
    std::printf("golden: %s agrees\n", args->golden.c_str());
    return 0;
  }
  print_diff(*before, now);
  std::puts("golden: the pick golden differs (read the diff; golden update --pick rewrites it)");
  return 1;
}
