// eldennet-engine lexicon: the lint's lexicon (NPC §8.3; O107).
//
//   eldennet-engine lexicon fingerprint [--signature] [--toml]   words on standard input, one a line, to their
//                                                               fingerprints (the safety list's or the signature's)
//   eldennet-engine lexicon check [--content DIR]  the pack's banned.toml, safety.toml, signature.toml and
//                                                  lightcheck.toml, read as the lint and the seed lints read them
//   eldennet-engine lexicon light --plain FILE [--content DIR] [--out FILE]
//                                                  the light check's plain keys (O224), never shipped, to the pack's
//                                                  lexicon/lightcheck.toml, fingerprints only
//   eldennet-engine lexicon measure --results FILE [--content DIR] [--out FILE]
//                                                  the light check over a Jobrunner results file (K286 i): counts by
//                                                  model and persona, and the keys' short ids, as JSON
//
// fingerprint and light never write the words anywhere: not to a file, a log or their own output; a line fingerprint
// refuses is named by its number alone, and a key light refuses by its persona and index. Exit codes: 0 done; 1 a
// line or key refused (fingerprint's others still printed; light writes nothing) or a lexicon that fails its checks;
// 2 a usage error or a file that cannot be read or written.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <string>

#include <toml.hpp>

#include "en/core/light_check.hpp"
#include "en/core/speech_lint.hpp"
#include "en/proto/toml_check.hpp"
#include "eval_x1.hpp"
#include "golden_run.hpp"
#include "light_measure.hpp"
#include "prompt_fixture.hpp"

namespace {

namespace fs = std::filesystem;

constexpr const char* kUsage =
    "usage: eldennet-engine lexicon fingerprint [--signature] [--toml]\n"
    "       eldennet-engine lexicon check [--content <pack>]\n"
    "       eldennet-engine lexicon light --plain <file> [--content <pack>] [--out <file>]\n"
    "       eldennet-engine lexicon measure --results <file> [--content <pack>] [--out <file>]\n"
    "\n"
    "  fingerprint  reads words or short phrases (at most three words) from standard input, one a line, and prints\n"
    "               the safety list's fingerprint of each (O107): SHA-256, in hex, of \"eldennet.safety.v1:\" and the\n"
    "               word as the lint normalises it; sorted, without repeats, one a line (--toml: as entries of a TOML\n"
    "               list). With --signature, single coined words for lexicon/signature.toml instead (O161):\n"
    "               \"eldennet.signature.v1:\" and the one word, normalised the same way. The words are\n"
    "               written nowhere: not to a file, a log or this output. A line that normalises to no word or to\n"
    "               more than three (with --signature, more than one) is named by its number alone.\n"
    "  check        reads the pack's lexicon/banned.toml, safety.toml, signature.toml and lightcheck.toml\n"
    "               (--content, content/eldenring by default) as the lint reads them, and prints each list's size\n"
    "  light        reads the light check's plain keys (DESIGN §10.4; O224) from a TOML file that is never shipped,\n"
    "               a list of keys under each persona's id, each the forms of one word joined by '|' (\"word\",\n"
    "               \"two words\", \"stem*\", \"word|words\"; any form in a prompt silences the whole key), and\n"
    "               writes their fingerprints to the pack's lexicon/lightcheck.toml (--out to write elsewhere). A\n"
    "               persona the pack does not have, or a key that is not one, is named by persona and index alone,\n"
    "               and nothing is written; the keys appear nowhere: not in a file, a log or this output.\n"
    "  measure      reads a Jobrunner results file (results.jsonl) and runs each reply through the engine's speech\n"
    "               with the light check's keys of its persona (the second part of the line's id) that the line's own\n"
    "               messages leave live, as the game would (O224); prints, as JSON (--out to write it to a file), the\n"
    "               replies, the failures, the replies with keys left live and those it would catch, by server and\n"
    "               model and by persona, with each key's short id among the caught. Never a reply, a prompt or a\n"
    "               word: a line it cannot read is named by its number alone.\n";

int fingerprint(bool toml, bool signature) {
  std::set<std::string> out;
  std::string line;
  std::size_t number = 0;
  int status = 0;
  while (std::getline(std::cin, line)) {
    ++number;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.find_first_not_of(" \t") == std::string::npos) continue;
    const std::optional<std::string> fp =
        signature ? en::core::signature_fingerprint(line) : en::core::safety_fingerprint(line);
    line.assign(line.size(), '\0');  // the word is not kept past its fingerprint
    if (!fp) {
      std::fprintf(stderr, "lexicon: line %zu normalises to no word, or to more than %s: left out\n", number,
                   signature ? "one" : "three");
      status = 1;
      continue;
    }
    out.insert(*fp);
  }
  for (const std::string& fp : out) {
    if (toml) {
      std::printf("  \"%s\",\n", fp.c_str());
    } else {
      std::printf("%s\n", fp.c_str());
    }
  }
  std::fprintf(stderr, "lexicon: %zu fingerprint%s\n", out.size(), out.size() == 1 ? "" : "s");
  return status;
}

int check(const fs::path& pack) {
  auto lex = en::tools::read_pack_lexicon(pack);
  if (!lex) {
    std::fprintf(stderr, "lexicon: %s\n", lex.error().c_str());
    return 1;
  }
  std::ifstream in(pack / "lexicon" / "signature.toml", std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "lexicon: the pack's lexicon/signature.toml cannot be read\n");
    return 1;
  }
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  const auto signature = en::core::parse_signature(text);
  if (!signature) {
    const en::core::LexiconError& e = signature.error();
    const std::string at = e.file + (e.line > 0 ? ":" + std::to_string(e.line) : std::string());
    std::fprintf(stderr, "lexicon: %s: %s\n", at.c_str(), e.problem.c_str());
    return 1;
  }
  std::ifstream lin(pack / "lexicon" / "lightcheck.toml", std::ios::binary);
  if (!lin) {
    std::fprintf(stderr, "lexicon: the pack's lexicon/lightcheck.toml cannot be read\n");
    return 1;
  }
  const std::string ltext((std::istreambuf_iterator<char>(lin)), std::istreambuf_iterator<char>());
  const auto light = en::core::parse_light(ltext);
  if (!light) {
    const en::core::LexiconError& e = light.error();
    const std::string at = e.file + (e.line > 0 ? ":" + std::to_string(e.line) : std::string());
    std::fprintf(stderr, "lexicon: %s: %s\n", at.c_str(), e.problem.c_str());
    return 1;
  }
  std::size_t keys = 0;
  for (const auto& [id, k] : light->personas) keys += k.keys();
  std::printf(
      "lexicon: banned %zu, promise %zu, wider %zu, refusals %zu, archaic %zu, interjections %zu, safety always %zu, "
      "safety gentle %zu, signature %zu, light %zu keys for %zu personas\n",
      lex->banned.size(), lex->promise.size(), lex->wider.size(), lex->refusals.size(), lex->archaic.size(),
      lex->interjections.size(), lex->safety_always.size(), lex->safety_gentle.size(), signature->size(), keys,
      light->personas.size());
  return 0;
}

// The light check over a results file (light_measure.hpp): its summary to standard output or `out`.
int measure(const fs::path& results, const fs::path& pack, const std::optional<fs::path>& out) {
  std::ifstream lin(pack / "lexicon" / "lightcheck.toml", std::ios::binary);
  if (!lin) {
    std::fprintf(stderr, "lexicon: the pack's lexicon/lightcheck.toml cannot be read\n");
    return 2;
  }
  const std::string ltext((std::istreambuf_iterator<char>(lin)), std::istreambuf_iterator<char>());
  const auto list = en::core::parse_light(ltext);
  if (!list) {
    const en::core::LexiconError& e = list.error();
    const std::string at = e.file + (e.line > 0 ? ":" + std::to_string(e.line) : std::string());
    std::fprintf(stderr, "lexicon: %s: %s\n", at.c_str(), e.problem.c_str());
    return 1;
  }
  const auto text = en::tools::read_file(results.string(), en::tools::kResultsFileMax);
  if (!text) {
    std::fprintf(stderr, "lexicon: the results file cannot be read, or is past its bound\n");
    return 2;
  }
  auto tap = en::tools::builtin_speech_tap();
  if (!tap) {
    std::fprintf(stderr, "lexicon: %s\n", tap.error().c_str());
    return 2;
  }
  const en::tools::LightMeasure m = en::tools::light_measure(*list, **tap, *text);
  for (const std::size_t n : m.refused) std::fprintf(stderr, "lexicon: line %zu: not a results line; left out\n", n);
  const std::string body = m.summary.dump(2) + "\n";
  if (!out) {
    std::fputs(body.c_str(), stdout);
    return 0;
  }
  std::ofstream f(*out, std::ios::binary | std::ios::trunc);
  if (!f || !(f << body)) {
    std::fprintf(stderr, "lexicon: the summary cannot be written\n");
    return 2;
  }
  return 0;
}

// The light check's plain keys to the pack's fingerprints. Nothing is written unless every persona and key passes.
int light(const fs::path& plain, const fs::path& pack, const fs::path& out) {
  std::ifstream in(plain, std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "lexicon: the plain keys cannot be read\n");
    return 2;
  }
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (const auto unsafe = en::proto::unsafe_for_toml(text, en::proto::TomlText::Gal)) {
    std::fprintf(stderr, "lexicon: the plain keys are refused before they are parsed (line %zu)\n", unsafe->line);
    return 1;
  }
  toml::parse_result parsed = toml::parse(text);
  text.assign(text.size(), '\0');  // the keys are not kept past their fingerprints
  if (!parsed) {
    std::fprintf(stderr, "lexicon: the plain keys are not valid TOML (line %zu)\n",
                 static_cast<std::size_t>(parsed.error().source().begin.line));
    return 1;
  }
  en::core::LightList list;
  int status = 0;
  std::size_t total = 0;
  for (auto&& [k, v] : parsed.table()) {
    const std::string persona(k.str());
    const toml::array* a = v.as_array();
    if (a == nullptr) {
      std::fprintf(stderr, "lexicon: %s is not a list of keys\n", persona.c_str());
      status = 1;
      continue;
    }
    std::error_code ec;
    if (!fs::is_regular_file(pack / "personas" / (persona + ".toml"), ec)) {
      std::fprintf(stderr, "lexicon: %s is not a persona of the pack\n", persona.c_str());
      status = 1;
      continue;
    }
    en::core::LightKeys keys;
    for (std::size_t i = 0; i < a->size(); ++i) {
      // A key is the forms of one word, "form|form|form" (L1 §11); each form a word, a phrase or a stem.
      const auto* s = a->get(i)->as_string();
      std::vector<std::string> group;
      bool ok = s != nullptr;
      for (std::string_view rest = ok ? std::string_view(s->get()) : std::string_view(); ok;) {
        const std::size_t bar = rest.find('|');
        const std::optional<en::core::LightKey> key = en::core::light_key(rest.substr(0, bar));
        if (!key) {
          ok = false;
          break;
        }
        (key->stem ? keys.stems : keys.words).push_back(key->fingerprint);
        group.push_back(key->fingerprint);
        if (bar == std::string_view::npos) break;
        rest.remove_prefix(bar + 1);
      }
      if (!ok) {
        std::fprintf(stderr, "lexicon: %s[%zu] is not a key (forms joined by '|', each a word, a phrase of at most "
                             "%zu words, or a stem of at least %zu letters with '*')\n",
                     persona.c_str(), i, en::core::kLightPhraseWords, en::core::kLightStemMin);
        status = 1;
        continue;
      }
      if (group.size() > 1) {
        std::sort(group.begin(), group.end());
        keys.groups.push_back(std::move(group));
      }
    }
    for (std::vector<std::string>* l : {&keys.words, &keys.stems}) {
      std::sort(l->begin(), l->end());
      if (std::adjacent_find(l->begin(), l->end()) != l->end()) {
        std::fprintf(stderr, "lexicon: %s holds a form twice\n", persona.c_str());
        status = 1;
      }
    }
    std::sort(keys.groups.begin(), keys.groups.end());
    if (keys.empty()) {
      std::fprintf(stderr, "lexicon: %s has no key\n", persona.c_str());
      status = 1;
      continue;
    }
    total += keys.keys();
    list.set(persona, std::move(keys));
  }
  if (status != 0) {
    std::fprintf(stderr, "lexicon: nothing written\n");
    return status;
  }
  const std::string written = en::core::write_light(list);
  if (!en::core::parse_light(written)) {
    std::fprintf(stderr, "lexicon: the written list does not read back: nothing written\n");
    return 1;
  }
  std::ofstream o(out, std::ios::binary | std::ios::trunc);
  if (!o || !(o << written)) {
    std::fprintf(stderr, "lexicon: the light list cannot be written\n");
    return 2;
  }
  std::fprintf(stderr, "lexicon: %zu keys for %zu personas\n", total, list.personas.size());
  return 0;
}

}  // namespace

int run_lexicon(int argc, char** argv) {
  if (argc < 2) {
    std::fputs(kUsage, stderr);
    return 2;
  }
  const std::string sub = argv[1];
  if (sub == "--help" || sub == "-h") {
    std::fputs(kUsage, stdout);
    return 0;
  }
  if (sub == "fingerprint") {
    bool toml = false;
    bool signature = false;
    for (int i = 2; i < argc; ++i) {
      const std::string a = argv[i];
      if (a == "--toml") {
        toml = true;
      } else if (a == "--signature") {
        signature = true;
      } else if (a == "--help" || a == "-h") {
        std::fputs(kUsage, stdout);
        return 0;
      } else {
        std::fputs(kUsage, stderr);
        return 2;
      }
    }
    return fingerprint(toml, signature);
  }
  if (sub == "check") {
    fs::path pack = fs::path("content") / "eldenring";
    for (int i = 2; i < argc; ++i) {
      const std::string a = argv[i];
      if (a == "--content" && i + 1 < argc) {
        pack = argv[++i];
      } else if (a == "--help" || a == "-h") {
        std::fputs(kUsage, stdout);
        return 0;
      } else {
        std::fputs(kUsage, stderr);
        return 2;
      }
    }
    return check(pack);
  }
  if (sub == "light") {
    fs::path pack = fs::path("content") / "eldenring";
    std::optional<fs::path> plain;
    std::optional<fs::path> out;
    for (int i = 2; i < argc; ++i) {
      const std::string a = argv[i];
      if (a == "--plain" && i + 1 < argc) {
        plain = argv[++i];
      } else if (a == "--content" && i + 1 < argc) {
        pack = argv[++i];
      } else if (a == "--out" && i + 1 < argc) {
        out = argv[++i];
      } else if (a == "--help" || a == "-h") {
        std::fputs(kUsage, stdout);
        return 0;
      } else {
        std::fputs(kUsage, stderr);
        return 2;
      }
    }
    if (!plain) {
      std::fputs(kUsage, stderr);
      return 2;
    }
    return light(*plain, pack, out.value_or(pack / "lexicon" / "lightcheck.toml"));
  }
  if (sub == "measure") {
    fs::path pack = fs::path("content") / "eldenring";
    std::optional<fs::path> results;
    std::optional<fs::path> out;
    for (int i = 2; i < argc; ++i) {
      const std::string a = argv[i];
      if (a == "--results" && i + 1 < argc) {
        results = argv[++i];
      } else if (a == "--content" && i + 1 < argc) {
        pack = argv[++i];
      } else if (a == "--out" && i + 1 < argc) {
        out = argv[++i];
      } else if (a == "--help" || a == "-h") {
        std::fputs(kUsage, stdout);
        return 0;
      } else {
        std::fputs(kUsage, stderr);
        return 2;
      }
    }
    if (!results) {
      std::fputs(kUsage, stderr);
      return 2;
    }
    return measure(*results, pack, out);
  }
  std::fputs(kUsage, stderr);
  return 2;
}
