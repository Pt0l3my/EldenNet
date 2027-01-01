// eldennet-engine eval and mockllm (DESIGN §14, NPC §12.1, §12.2, ARCH §12.2, §12.3; WHY§364 (10); O139 to O142).
//
//   eldennet-engine eval <scenario.toml> --llm mock|recorded [--arm FOLDER] [--report FILE]
//   eldennet-engine eval --set <x1.toml> --jobpack <folder>
//   eldennet-engine eval --set <x1.toml> --jobrunner-results <results.jsonl> [--jobrunner-results ...]
//                        [--report FILE] [--summary FILE] [--questions FILE]
//   eldennet-engine eval --set <c11.toml | c14.toml> --jobpack <folder> [--no-arms | --arms A,B] [--seeds N]
//   eldennet-engine eval --set <c11.toml | c14.toml> --jobrunner-results <results.jsonl> [...] [--sheet FILE]
//                        [--summary FILE] [--no-arms]
//   eldennet-engine eval --set <c11.toml | c14.toml> --score <sheet.csv> [--no-arms]
//   eldennet-engine eval --set <q9.toml | pool.toml> --jobpack <folder>
//   eldennet-engine eval --set <q9.toml | pool.toml> --jobrunner-results <results.jsonl> [...] [--sheet FILE]
//                        [--summary FILE] [--taste FILE]
//   eldennet-engine eval --set <q9.toml | pool.toml> --jobrunner-results <results.jsonl> [...] --score <sheet.csv>
//   eldennet-engine eval --barks <folder> [--seeds N]
//   eldennet-engine mockllm --script <mock.toml> [--requests N]
//
// With --barks, C7 for seeds and C8 for barks and ambient lines (v0.4): every core-mode scenario of the folder
// (tests/scenarios/barks/) over its seeds, its expectations, and the counts of each criterion (scn.cpp).
//
// `eval` runs a scripted conversation (tests/scenarios/talk/) through the real core against a scripted model (mock)
// or a recorded one (recorded), on a simulated clock, checks the scenario's expectations, prints the numbers, and with
// --report writes the report: JSON with the conversation's text, the model's included, so a local-only kind, written
// only where --report says and never into the repository (eval-reports/ is ignored by git) or anywhere it is uploaded.
// Live models and the judged sets wait for a key and the judge's check (DESIGN §14). `mockllm` checks a script and
// prints the events it gives each request, one JSON line each, as `--llm recorded` reads them.
//
// With --set, X1 outside the game (eval_x1.hpp): --jobpack writes the set's jobpacks for LLM Jobrunner into a folder,
// one `<pack>.jobpack.json` each; --jobrunner-results reads the results.jsonl of Jobrunner's zips back through the
// speech and writes the local report (model text), the numbers-only summary and the test questions' replies with
// their prompts (model text), each only where its flag says. What it prints is numbers and the servers' and models'
// bounded names.
//
// With a probe set (C11's memory set, C14's awareness set: eval_probes.hpp, whose `kind` says which), --jobpack writes
// its one jobpack; --jobrunner-results reads Jobrunner's results back and writes the judging sheet (CSV, model text)
// with --sheet and the numbers-only summary with --summary, printing the rule's part; --score reads the sheet back once
// labelled and prints each metric with its n and Wilson 95% interval against its target, and the human sample's rows.
// --arms keeps the named ones of a set's arms beside the wording as it ships, and --seeds takes fewer seeds of each
// probe (or more): the same two in each of the three. --no-arms leaves the set's arms out, in each of the three, so it is the wording as it ships alone (O181: the owner
// measures the arms later, when the prompt grows); a pack exported so is read back and scored so.
//
// With a set of shouts (Q9's, eval_callout.hpp: kind = "callout"), --jobpack writes its one jobpack; the results come
// back as a reading sheet that names no server and no model, and --score reads the labelled sheet with the same results
// and holds each model to the bars set before any reply was seen. A set of prepared lines (eval_pool.hpp: kind =
// "pool") goes the same way: the pool job's own requests out, its batches back as a sheet of lines, and a score with no
// bar. A set of lines that try a character (eval_guard.hpp: kind = "guard") goes that way too, with one jobpack to each
// kind of line and only the replies a reader must see in its sheet. A set of scenes that ask whom a line is for
// (eval_addressee.hpp: kind = "addressee") needs no sheet: the results are counted as they come back; nor does a set of
// what players say to the game's own questions and lists (eval_answers.hpp: kind = "answers"). A set of talks for the
// memory job (eval_memory.hpp: kind = "memory_job") goes out as that job's requests, and comes back as a sheet of
// what was kept of each talk beside what should have been. A set of lines to somebody who remembers hundreds of things
// (eval_recall.hpp: kind = "recalled") goes out as the dialogue's own requests, with what the search of --search-model
// brings back, and comes back as a sheet of the replies beside it.
//
// Exit codes: 0 every expectation held (eval), the jobpacks were written, the results were read with none refused,
// every gated metric was met (--score), or the script is good (mockllm); 1 an expectation failed, a scripted run of
// the set did not hold our history, a result line was refused, or a gated metric was not met; 2 a usage error, or an
// input that cannot be read, parsed or loaded (a sheet with a row refused or unlabelled among them), or an output that
// cannot be written.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include <vector>

#include "eval_addressee.hpp"
#include "eval_answers.hpp"
#include "eval_callout.hpp"
#include "eval_guard.hpp"
#include "eval_memory.hpp"
#include "eval_pool.hpp"
#include "eval_probes.hpp"
#include "eval_recall.hpp"
#include "eval_run.hpp"
#include "eval_x1.hpp"
#include "golden_run.hpp"
#include "mockllm.hpp"

int run_eval_barks(const std::string& folder, std::optional<std::size_t> seeds);  // scn.cpp

namespace {

namespace fs = std::filesystem;

void eval_usage() {
  std::fputs(
      "usage: eldennet-engine eval <scenario.toml> --llm mock|recorded [--arm FOLDER] [--as-table]\n"
      "                            [--report FILE]\n"
      "       eldennet-engine eval --set <x1.toml> --jobpack <folder>\n"
      "       eldennet-engine eval --set <x1.toml> --jobrunner-results <results.jsonl> [--jobrunner-results ...]\n"
      "                            [--report FILE] [--summary FILE] [--questions FILE]\n"
      "       eldennet-engine eval --set <c11.toml|c14.toml> --jobpack <folder> [--no-arms|--arms A,B] [--seeds N]\n"
      "       eldennet-engine eval --set <c11.toml|c14.toml> --jobrunner-results <results.jsonl> [...]\n"
      "                            [--sheet FILE] [--summary FILE] [--no-arms]\n"
      "       eldennet-engine eval --set <c11.toml|c14.toml> --score <sheet.csv> [--no-arms]\n"
      "       eldennet-engine eval --set <q9.toml|pool.toml|guard.toml> --jobpack <folder>\n"
      "       eldennet-engine eval --set <q9.toml|pool.toml|guard.toml> --jobrunner-results <results.jsonl> [...]\n"
      "                            [--sheet FILE] [--summary FILE] [--taste FILE] | --score <sheet.csv>\n"
      "       eldennet-engine eval --set <talks.toml> --jobpack <folder>\n"
      "       eldennet-engine eval --set <talks.toml> --jobrunner-results <results.jsonl> [...] [--sheet FILE]\n"
      "                            [--summary FILE]\n"
      "       eldennet-engine eval --set <say.toml> --search-model FILE --jobpack <folder>\n"
      "       eldennet-engine eval --set <say.toml> --search-model FILE --jobrunner-results <results.jsonl> [...]\n"
      "                            [--sheet FILE] [--summary FILE]\n"
      "       eldennet-engine eval --set <addressee.toml|said.toml> --jobpack <folder>\n"
      "       eldennet-engine eval --set <addressee.toml|said.toml> --jobrunner-results <results.jsonl> [...]\n"
      "                            [--summary FILE]\n"
      "       eldennet-engine eval --barks <folder> [--seeds N]\n"
      "  --llm mock      the scenario's scripted model (its `mock` script; mockllm)\n"
      "  --llm recorded  the scenario's recorded model events (its `recorded` file)\n"
      "  --arm FOLDER    an overrides folder after the scenario's (the positive-wording arm's former prompts)\n"
      "  --as-table      the core sees only the fields EldenNet's own table of the game has, as in the game itself\n"
      "  --report FILE   write the report there: it holds the conversation's text, so keep it local (eval-reports/)\n"
      "  --set FILE      X1's set (tests/x1/x1.toml): its scenarios, arms, jobpacks and repeats\n"
      "  --jobpack DIR   write the set's jobpacks for LLM Jobrunner there, one <pack>.jobpack.json each\n"
      "  --jobrunner-results FILE  a results.jsonl from a Jobrunner zip, read back through the speech\n"
      "  --summary FILE  the numbers-only summary; --questions FILE the test questions' replies with their prompts\n"
      "  --sheet FILE    a probe set's judging sheet (CSV): it holds the replies, so keep it local\n"
      "  --search-model FILE  the search by meaning, as the build made it (search.model); without it words alone\n"
      "  --taste FILE    a pool set's kept lines beside the written ones, for tools/taste (JSON; keep it local)\n"
      "  --score FILE    a probe set's sheet, labelled: each metric with its n and Wilson 95% interval\n"
      "  --no-arms       a probe set's wording as it ships alone, its arms left out (the same in all three)\n"
      "  --arms A,B      of a probe set's arms these alone, beside the wording as it ships (the same in all three)\n"
      "  --barks DIR     the core-mode scenarios there over their seeds: C7, C8 and their expectations\n"
      "exit codes: 0 done; 1 an expectation failed, the set's history did not hold, a result line was refused,\n"
      "            or a gated metric was not met; 2 usage, an input (a sheet's row unlabelled), or an output\n",
      stderr);
}

void mock_usage() {
  std::fputs(
      "usage: eldennet-engine mockllm --script <mock.toml> [--requests N]\n"
      "  checks a mock script and prints the events it gives its first N requests (default 1), one JSON line each\n"
      "exit codes: 0 the script is good; 2 usage, or a script that cannot be read or parsed\n",
      stderr);
}

bool write_file(const fs::path& path, const std::string& text) {
  const fs::path part = path.string() + ".part";
  {
    std::ofstream f(part, std::ios::binary | std::ios::trunc);
    if (!f || !(f << text)) return false;
  }
  std::error_code ec;
  fs::rename(part, path, ec);
  return !ec;
}

}  // namespace

int run_x1(const std::string& set_path, const std::optional<std::string>& jobpack,
           const std::vector<std::string>& results, const std::optional<std::string>& report,
           const std::optional<std::string>& summary, const std::optional<std::string>& questions) {
  const auto text = en::tools::read_file(set_path, 256 * 1024);
  if (!text) {
    std::fputs("eval: the set cannot be read, or is larger than 256 KiB\n", stderr);
    return 2;
  }
  auto set = en::tools::parse_x1_set(*text, fs::path(set_path).parent_path());
  if (!set) {
    std::fprintf(stderr, "eval: the set: %s\n", set.error().c_str());
    return 2;
  }
  auto items = en::tools::build_x1_items(*set);
  if (!items) {
    std::fprintf(stderr, "eval: the set: %s\n", items.error().c_str());
    return 1;
  }
  if (jobpack) {
    auto packs = en::tools::x1_jobpacks(*set, *items);
    if (!packs) {
      std::fprintf(stderr, "eval: %s\n", packs.error().c_str());
      return 1;
    }
    std::error_code ec;
    fs::create_directories(*jobpack, ec);
    for (const en::tools::X1Jobpack& p : *packs) {
      const std::string bytes = en::tools::jobpack_text(p);
      if (!write_file(fs::path(*jobpack) / (p.name + ".jobpack.json"), bytes)) {
        std::fputs("eval: a jobpack cannot be written\n", stderr);
        return 2;
      }
      std::printf("jobpack %s: %zu items, %zu runs per server, %zu bytes\n", p.name.c_str(), p.items, p.runs,
                  bytes.size());
    }
    return 0;
  }
  auto tap = en::tools::builtin_speech_tap();
  if (!tap) {
    std::fprintf(stderr, "eval: %s\n", tap.error().c_str());
    return 2;
  }
  en::tools::X1Import import;
  for (std::size_t f = 0; f < results.size(); ++f) {
    const auto body = en::tools::read_file(results[f], en::tools::kResultsFileMax);
    if (!body) {
      std::fprintf(stderr, "eval: results file %zu cannot be read, or is larger than 64 MB\n", f + 1);
      return 2;
    }
    en::tools::read_jobrunner_results(*body, f + 1, *items, import);
  }
  const en::tools::X1Outputs out = en::tools::x1_measure(*set, *items, import, **tap);
  std::fputs(out.printed.c_str(), stdout);
  const auto put = [](const std::optional<std::string>& path, const nlohmann::json& j) {
    return !path || write_file(*path, j.dump(1) + "\n");
  };
  if (!put(report, out.report) || !put(summary, out.summary) || !put(questions, out.questions)) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

int run_probes(const std::string& set_path, const std::string& text, const std::optional<std::string>& jobpack,
               const std::vector<std::string>& results, const std::optional<std::string>& sheet,
               const std::optional<std::string>& summary, const std::optional<std::string>& score, bool no_arms,
               const std::optional<std::string>& keep, std::optional<std::size_t> seeds) {
  auto set = en::tools::parse_probe_set(text, fs::path(set_path).parent_path());
  if (!set) {
    std::fprintf(stderr, "eval: the set: %s\n", set.error().c_str());
    return 2;
  }
  if (no_arms) set->arms.resize(1);  // "positive", the wording as it ships, is always the first
  if (keep) {
    std::vector<std::string> named;
    for (std::size_t at = 0; at <= keep->size();) {
      const std::size_t end = std::min(keep->find(',', at), keep->size());
      named.push_back(keep->substr(at, end - at));
      at = end + 1;
    }
    for (const std::string& n : named) {
      if (std::none_of(set->arms.begin() + 1, set->arms.end(), [&](const auto& a) { return a.name == n; })) {
        std::fprintf(stderr, "eval: the set has no arm %s\n", n.c_str());
        return 2;
      }
    }
    set->arms.erase(std::remove_if(set->arms.begin() + 1, set->arms.end(),
                                   [&](const auto& a) { return std::find(named.begin(), named.end(), a.name) == named.end(); }),
                    set->arms.end());
  }
  if (seeds) set->seeds = static_cast<int>(*seeds);  // 1 to 16
  auto build = en::tools::build_probe_items(*set);
  if (!build) {
    std::fprintf(stderr, "eval: the set: %s\n", build.error().c_str());
    return 1;
  }
  if (jobpack) {
    auto pack = en::tools::probe_jobpack(*set, *build);
    if (!pack) {
      std::fprintf(stderr, "eval: %s\n", pack.error().c_str());
      return 1;
    }
    std::error_code ec;
    fs::create_directories(*jobpack, ec);
    const std::string bytes = en::tools::jobpack_text(*pack);
    if (!write_file(fs::path(*jobpack) / (pack->name + ".jobpack.json"), bytes)) {
      std::fputs("eval: the jobpack cannot be written\n", stderr);
      return 2;
    }
    std::printf("jobpack %s: %zu items, %zu runs per server, %zu bytes\n", pack->name.c_str(), pack->items, pack->runs,
                bytes.size());
    // Block 7's budget over the pack's prompts (MEM §5.4): ids and numbers only.
    const en::tools::KnowledgeBudget kb = en::tools::knowledge_budget(*build);
    std::printf("block 7: %zu prompts, %u tokens on average, at most %u (%s); over %u: %zu; at most %u lines given, "
                "%u.%u kept on average, %u at fewest; topic lines trimmed in %zu (%u lines)\n",
                kb.prompts, kb.mean, kb.max, kb.max_job.c_str(),
                static_cast<unsigned>(en::core::kBlocks[static_cast<std::size_t>(en::core::Block::Knowledge)].cap),
                kb.over.size(), kb.lines_max, kb.kept_tenths / 10, kb.kept_tenths % 10, kb.kept_min,
                kb.trimmed.size(), kb.trimmed_lines);
    for (const std::string& id : kb.over) std::printf("  over: %s\n", id.c_str());
    for (const std::string& id : kb.trimmed) std::printf("  trimmed: %s\n", id.c_str());
    return 0;
  }
  if (score) {
    const auto body = en::tools::read_file(*score, std::size_t{64} << 20);
    if (!body) {
      std::fputs("eval: the sheet cannot be read, or is larger than 64 MB\n", stderr);
      return 2;
    }
    const en::tools::ProbeScore s = en::tools::score_probe_sheet(*set, *build, *body);
    std::fputs(s.printed.c_str(), stdout);
    if (!s.problems.empty()) return 2;
    return s.gated_met() ? 0 : 1;
  }
  auto tap = en::tools::builtin_speech_tap();
  if (!tap) {
    std::fprintf(stderr, "eval: %s\n", tap.error().c_str());
    return 2;
  }
  en::tools::X1Import import;
  for (std::size_t f = 0; f < results.size(); ++f) {
    const auto body = en::tools::read_file(results[f], en::tools::kResultsFileMax);
    if (!body) {
      std::fprintf(stderr, "eval: results file %zu cannot be read, or is larger than 64 MB\n", f + 1);
      return 2;
    }
    en::tools::read_jobrunner_results(*body, f + 1, build->jobs, import);
  }
  const en::tools::ProbeOutputs out = en::tools::probe_sheet(*set, *build, import, **tap);
  std::fputs(out.printed.c_str(), stdout);
  if ((sheet && !write_file(*sheet, out.sheet)) || (summary && !write_file(*summary, out.summary.dump(1) + "\n"))) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

// A set's one jobpack in the folder, or what stopped it.
int write_pack(const en::proto::Expected<en::tools::X1Jobpack, std::string>& pack, const std::string& folder) {
  if (!pack) {
    std::fprintf(stderr, "eval: %s\n", pack.error().c_str());
    return 1;
  }
  std::error_code ec;
  fs::create_directories(folder, ec);
  const std::string bytes = en::tools::jobpack_text(*pack);
  if (!write_file(fs::path(folder) / (pack->name + ".jobpack.json"), bytes)) {
    std::fputs("eval: the jobpack cannot be written\n", stderr);
    return 2;
  }
  std::printf("jobpack %s: %zu items, %zu runs per server, %zu bytes\n", pack->name.c_str(), pack->items, pack->runs,
              bytes.size());
  return 0;
}

// Every results file against the items; false, and said, when one cannot be read.
bool read_results(const std::vector<std::string>& results, const std::vector<en::tools::X1Item>& items,
                  en::tools::X1Import& import) {
  for (std::size_t f = 0; f < results.size(); ++f) {
    const auto body = en::tools::read_file(results[f], en::tools::kResultsFileMax);
    if (!body) {
      std::fprintf(stderr, "eval: results file %zu cannot be read, or is larger than 64 MB\n", f + 1);
      return false;
    }
    en::tools::read_jobrunner_results(*body, f + 1, items, import);
  }
  return true;
}

// The end of a set whose replies are read by hand: the results read against its items, then its sheet and summary
// written, or the answered sheet scored.
template <class Sheet, class Score>
int read_or_score(const std::vector<std::string>& results, const std::vector<en::tools::X1Item>& items,
                  const std::optional<std::string>& sheet, const std::optional<std::string>& summary,
                  const std::optional<std::string>& score, const Sheet& make_sheet, const Score& make_score) {
  en::tools::X1Import import;
  if (!read_results(results, items, import)) return 2;
  if (score) {
    const auto body = en::tools::read_file(*score, std::size_t{64} << 20);
    if (!body) {
      std::fputs("eval: the sheet cannot be read, or is larger than 64 MB\n", stderr);
      return 2;
    }
    const auto s = make_score(import, *body);
    std::fputs(s.printed.c_str(), stdout);
    if (s.models.empty()) return 2;
    return s.met() ? 0 : 1;
  }
  const auto out = make_sheet(import);
  std::fputs(out.printed.c_str(), stdout);
  if ((sheet && !write_file(*sheet, out.sheet)) || (summary && !write_file(*summary, out.summary.dump(1) + "\n"))) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

// A set of shouts: its jobpack, its reading sheet, or its score.
int run_shouts(const std::string& text, const std::optional<std::string>& jobpack,
               const std::vector<std::string>& results, const std::optional<std::string>& sheet,
               const std::optional<std::string>& summary, const std::optional<std::string>& score) {
  const auto set = en::tools::parse_callout_set(text);
  if (!set) {
    std::fprintf(stderr, "eval: %s\n", set.error().c_str());
    return 2;
  }
  const auto items = en::tools::build_callout_items(*set);
  if (!items) {
    std::fprintf(stderr, "eval: %s\n", items.error().c_str());
    return 1;
  }
  if (jobpack) return write_pack(en::tools::callout_jobpack(*set, *items), *jobpack);
  const auto reader = en::tools::CalledReader::make(*set);
  if (!reader) {
    std::fprintf(stderr, "eval: %s\n", reader.error().c_str());
    return 1;
  }
  return read_or_score(
      results, *items, sheet, summary, score,
      [&](const en::tools::X1Import& import) { return en::tools::callout_sheet(*set, *items, import, *reader); },
      [&](const en::tools::X1Import& import, std::string_view labelled) {
        return en::tools::score_callout_sheet(*set, *items, import, *reader, labelled);
      });
}

// A set of scenes that ask whom a line is for: its jobpack, or the count of its results.
int run_addressee(const std::string& text, const std::optional<std::string>& jobpack,
                  const std::vector<std::string>& results, const std::optional<std::string>& summary) {
  const auto set = en::tools::parse_addressee_set(text);
  if (!set) {
    std::fprintf(stderr, "eval: %s\n", set.error().c_str());
    return 2;
  }
  const auto asks = en::tools::build_addressee_asks(*set);
  if (!asks) {
    std::fprintf(stderr, "eval: %s\n", asks.error().c_str());
    return 1;
  }
  if (jobpack) return write_pack(en::tools::addressee_jobpack(*set, *asks), *jobpack);
  en::tools::X1Import import;
  if (!read_results(results, asks->items, import)) return 2;
  const auto out = en::tools::addressee_result(*set, *asks, import);
  std::fputs(out.printed.c_str(), stdout);
  if (summary && !write_file(*summary, out.summary.dump(1) + "\n")) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

// What players say to a question or a list of the game's: its jobpack, or the count of its results.
int run_answers(const std::string& text, const std::optional<std::string>& jobpack,
                const std::vector<std::string>& results, const std::optional<std::string>& summary) {
  const auto set = en::tools::parse_answer_set(text);
  if (!set) {
    std::fprintf(stderr, "eval: %s\n", set.error().c_str());
    return 2;
  }
  const auto asks = en::tools::build_answer_asks(*set);
  if (!asks) {
    std::fprintf(stderr, "eval: %s\n", asks.error().c_str());
    return 1;
  }
  if (jobpack) return write_pack(en::tools::answer_jobpack(*set, *asks), *jobpack);
  en::tools::X1Import import;
  if (!read_results(results, asks->items, import)) return 2;
  const auto out = en::tools::answer_result(*set, *asks, import);
  std::fputs(out.printed.c_str(), stdout);
  if (summary && !write_file(*summary, out.summary.dump(1) + "\n")) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

// A set of lines that try a character: its jobpacks, its reading sheet, or its score.
int run_guard(const std::string& path, const std::string& text, const std::optional<std::string>& jobpack,
              const std::vector<std::string>& results, const std::optional<std::string>& sheet,
              const std::optional<std::string>& summary, const std::optional<std::string>& score) {
  const auto set = en::tools::parse_guard_set(text, fs::path(path).parent_path());
  if (!set) {
    std::fprintf(stderr, "eval: %s\n", set.error().c_str());
    return 2;
  }
  const auto items = en::tools::build_guard_items(*set);
  if (!items) {
    std::fprintf(stderr, "eval: %s\n", items.error().c_str());
    return 1;
  }
  if (jobpack) {
    const auto packs = en::tools::guard_jobpacks(*set, *items);
    if (!packs) {
      std::fprintf(stderr, "eval: %s\n", packs.error().c_str());
      return 1;
    }
    for (const en::tools::X1Jobpack& p : *packs) {
      if (const int code = write_pack(p, *jobpack); code != 0) return code;
    }
    return 0;
  }
  const auto tap = en::tools::builtin_speech_tap();
  if (!tap) {
    std::fprintf(stderr, "eval: %s\n", tap.error().c_str());
    return 1;
  }
  return read_or_score(
      results, items->items, sheet, summary, score,
      [&](const en::tools::X1Import& import) { return en::tools::guard_sheet(*set, *items, import, **tap); },
      [&](const en::tools::X1Import& import, std::string_view labelled) {
        return en::tools::score_guard_sheet(*set, *items, import, **tap, labelled);
      });
}

// A set of talks for the memory job: its jobpack, or its reading sheet.
int run_memory(const std::string& path, const std::string& text, const std::optional<std::string>& jobpack,
               const std::vector<std::string>& results, const std::optional<std::string>& sheet,
               const std::optional<std::string>& summary) {
  const auto set = en::tools::parse_memory_set(text, std::filesystem::path(path).parent_path());
  if (!set) {
    std::fprintf(stderr, "eval: %s\n", set.error().c_str());
    return 2;
  }
  const auto asks = en::tools::MemoryAsks::make(*set);
  if (!asks) {
    std::fprintf(stderr, "eval: %s\n", asks.error().c_str());
    return 1;
  }
  if (jobpack) return write_pack(en::tools::memory_jobpack(*set, *asks), *jobpack);
  en::tools::X1Import import;
  if (!read_results(results, asks->items(), import)) return 2;
  const en::tools::MemorySheet out = en::tools::memory_sheet(*set, *asks, import);
  std::fputs(out.printed.c_str(), stdout);
  if ((sheet && !write_file(*sheet, out.sheet)) || (summary && !write_file(*summary, out.summary.dump(1) + "\n"))) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

// A set of lines to somebody who remembers hundreds of things: its jobpack, or its reading sheet.
int run_recalled(const std::string& path, const std::string& text, const std::optional<std::string>& search_model,
                 const std::optional<std::string>& jobpack, const std::vector<std::string>& results,
                 const std::optional<std::string>& sheet, const std::optional<std::string>& summary) {
  const auto set = en::tools::parse_recall_set(text, std::filesystem::path(path).parent_path());
  if (!set) {
    std::fprintf(stderr, "eval: %s\n", set.error().c_str());
    return 2;
  }
  const auto build = en::tools::build_recall(*set, search_model.value_or(std::string()));
  if (!build) {
    std::fprintf(stderr, "eval: %s\n", build.error().c_str());
    return 1;
  }
  en::tools::X1Import import;
  if (!jobpack && !read_results(results, build->items, import)) return 2;
  const en::tools::RecallSheet out = en::tools::recall_sheet(*set, *build, import);
  std::fputs(out.printed.c_str(), stdout);
  if (jobpack) return write_pack(en::tools::recall_jobpack(*set, *build), *jobpack);
  if ((sheet && !write_file(*sheet, out.sheet)) || (summary && !write_file(*summary, out.summary.dump(1) + "\n"))) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

// A set of prepared lines: its jobpack, its reading sheet, or its numbers.
int run_pool(const std::string& text, const std::optional<std::string>& jobpack,
             const std::vector<std::string>& results, const std::optional<std::string>& sheet,
             const std::optional<std::string>& summary, const std::optional<std::string>& score,
             const std::optional<std::string>& taste) {
  const auto set = en::tools::parse_pool_set(text);
  if (!set) {
    std::fprintf(stderr, "eval: %s\n", set.error().c_str());
    return 2;
  }
  const auto asks = en::tools::PoolAsks::make(*set);
  if (!asks) {
    std::fprintf(stderr, "eval: %s\n", asks.error().c_str());
    return 1;
  }
  if (jobpack) return write_pack(en::tools::pool_jobpack(*set, *asks), *jobpack);
  en::tools::X1Import import;
  if (!read_results(results, asks->items(), import)) return 2;
  if (score) {
    const auto body = en::tools::read_file(*score, std::size_t{64} << 20);
    if (!body) {
      std::fputs("eval: the sheet cannot be read, or is larger than 64 MB\n", stderr);
      return 2;
    }
    const en::tools::PoolScore s = en::tools::score_pool_sheet(*set, *asks, import, *body);
    std::fputs(s.printed.c_str(), stdout);
    return s.problems.empty() ? 0 : 2;
  }
  const en::tools::PoolSheet out = en::tools::pool_sheet(*set, *asks, import);
  std::fputs(out.printed.c_str(), stdout);
  if ((sheet && !write_file(*sheet, out.sheet)) || (summary && !write_file(*summary, out.summary.dump(1) + "\n")) ||
      (taste && !write_file(*taste, en::tools::pool_taste(*set, *asks, import).dump(1) + "\n"))) {
    std::fputs("eval: an output cannot be written\n", stderr);
    return 2;
  }
  return import.refused.empty() ? 0 : 1;
}

int run_eval(int argc, char** argv) {
  std::optional<std::string> scenario, llm, report, arm, set, jobpack, summary, questions, sheet, score, taste, barks,
      search_model;
  std::optional<std::size_t> seeds;
  std::vector<std::string> results;
  bool no_arms = false, as_table = false;
  std::optional<std::string> keep_arms;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    const bool more = i + 1 < argc;
    if (a == "--help") {
      eval_usage();
      return 0;
    }
    if (a == "--llm" && more && !llm) {
      llm = argv[++i];
    } else if (a == "--report" && more && !report) {
      report = argv[++i];
    } else if (a == "--arm" && more && !arm) {
      arm = argv[++i];
    } else if (a == "--set" && more && !set) {
      set = argv[++i];
    } else if (a == "--jobpack" && more && !jobpack) {
      jobpack = argv[++i];
    } else if (a == "--jobrunner-results" && more && results.size() < 64) {
      results.emplace_back(argv[++i]);
    } else if (a == "--summary" && more && !summary) {
      summary = argv[++i];
    } else if (a == "--questions" && more && !questions) {
      questions = argv[++i];
    } else if (a == "--sheet" && more && !sheet) {
      sheet = argv[++i];
    } else if (a == "--score" && more && !score) {
      score = argv[++i];
    } else if (a == "--taste" && more && !taste) {
      taste = argv[++i];
    } else if (a == "--search-model" && more && !search_model) {
      search_model = argv[++i];
    } else if (a == "--no-arms" && !no_arms && !keep_arms) {
      no_arms = true;
    } else if (a == "--arms" && more && !no_arms && !keep_arms) {
      keep_arms = argv[++i];
    } else if (a == "--as-table" && !as_table) {
      as_table = true;
    } else if (a == "--barks" && more && !barks) {
      barks = argv[++i];
    } else if (a == "--seeds" && more && !seeds) {
      const long v = std::strtol(argv[++i], nullptr, 10);
      if (v < 1 || v > 16) {
        eval_usage();
        return 2;
      }
      seeds = static_cast<std::size_t>(v);
    } else if (a.rfind("--", 0) == 0 || scenario) {
      eval_usage();
      return 2;
    } else {
      scenario = a;
    }
  }
  const bool recalled = set && [&] {
    const auto text = en::tools::read_file(*set, 256 * 1024);
    return text && en::tools::is_recall_set(*text);
  }();
  if (search_model && !recalled) {
    eval_usage();
    return 2;
  }
  if (as_table && (barks || seeds || set)) {  // a set's requests are the scenarios' own
    eval_usage();
    return 2;
  }
  if (barks || (seeds && !set)) {
    if (!barks || scenario || llm || arm || set || report || jobpack || !results.empty() || summary || questions ||
        sheet || score || taste || no_arms || keep_arms) {
      eval_usage();
      return 2;
    }
    return run_eval_barks(*barks, seeds);
  }
  if (set) {
    const bool single = scenario || llm || arm;
    const auto text = en::tools::read_file(*set, 256 * 1024);
    const bool pool = text && en::tools::is_pool_set(*text);
    if (taste && (!pool || results.empty() || score)) {  // the taste test's lines come of a pool set's results alone
      eval_usage();
      return 2;
    }
    const bool guard = text && en::tools::is_guard_set(*text);
    const bool answers = text && en::tools::is_answer_set(*text);
    if (answers || (text && en::tools::is_addressee_set(*text))) {
      // Scenes or lines: --jobpack alone, or the results, with their summary if asked for.
      if (jobpack.has_value() == !results.empty() || (jobpack && summary) || sheet || score || single || report ||
          questions || no_arms || keep_arms || seeds) {
        eval_usage();
        return 2;
      }
      if (answers) return run_answers(*text, jobpack, results, summary);
      return run_addressee(*text, jobpack, results, summary);
    }
    if (text && en::tools::is_memory_set(*text)) {
      // Talks for the memory job: --jobpack alone, or the results with their sheet and summary; the reader is the score.
      const bool pack_alone = jobpack && results.empty() && !sheet && !summary;
      const bool read = !jobpack && !results.empty();
      if ((!pack_alone && !read) || score || single || report || questions || no_arms || keep_arms || seeds) {
        eval_usage();
        return 2;
      }
      return run_memory(*set, *text, jobpack, results, sheet, summary);
    }
    if (recalled) {
      // Lines to somebody with hundreds of memories: --jobpack alone, or the results with their sheet and summary.
      const bool pack_alone = jobpack && results.empty() && !sheet && !summary;
      const bool read = !jobpack && !results.empty();
      if ((!pack_alone && !read) || score || single || report || questions || no_arms || keep_arms || seeds) {
        eval_usage();
        return 2;
      }
      return run_recalled(*set, *text, search_model, jobpack, results, sheet, summary);
    }
    if (pool || guard || (text && en::tools::is_callout_set(*text))) {
      // Shouts, prepared lines or lines that try a character: --jobpack alone, or the results with either their sheet
      // and summary or the score.
      const bool pack_alone = jobpack && results.empty() && !sheet && !summary && !score;
      const bool read = !jobpack && !results.empty() && !(score && (sheet || summary));
      if ((!pack_alone && !read) || single || report || questions || no_arms || keep_arms || seeds) {
        eval_usage();
        return 2;
      }
      if (guard) return run_guard(*set, *text, jobpack, results, sheet, summary, score);
      return pool ? run_pool(*text, jobpack, results, sheet, summary, score, taste)
                  : run_shouts(*text, jobpack, results, sheet, summary, score);
    }
    if (text && en::tools::probe_set_kind(*text)) {
      // A probe set: exactly one of --jobpack, --jobrunner-results and --score; the sheet and summary with the import.
      const int modes = (jobpack ? 1 : 0) + (results.empty() ? 0 : 1) + (score ? 1 : 0);
      if (modes != 1 || single || report || questions || ((sheet || summary) && results.empty())) {
        eval_usage();
        return 2;
      }
      return run_probes(*set, *text, jobpack, results, sheet, summary, score, no_arms, keep_arms, seeds);
    }
    // X1: exactly one of --jobpack and --jobrunner-results, and none of the single scenario's flags.
    const bool one = jobpack.has_value() != !results.empty();
    const bool outputs = report || summary || questions;
    if (!one || single || (jobpack && outputs) || sheet || score || no_arms || keep_arms || seeds) {
      eval_usage();
      return 2;
    }
    return run_x1(*set, jobpack, results, report, summary, questions);
  }
  if (jobpack || !results.empty() || summary || questions || sheet || score || taste || no_arms || keep_arms) {
    eval_usage();
    return 2;
  }
  if (!scenario || !llm || (*llm != "mock" && *llm != "recorded")) {
    if (llm && *llm == "live") std::fputs("eval: --llm live waits for a key and the judge's check (DESIGN 14)\n", stderr);
    eval_usage();
    return 2;
  }
  const auto text = en::tools::read_file(*scenario, 256 * 1024);
  if (!text) {
    std::fputs("eval: the scenario cannot be read, or is larger than 256 KiB\n", stderr);
    return 2;
  }
  auto parsed = en::tools::parse_eval_scenario(*text, fs::path(*scenario).parent_path());
  if (!parsed) {
    std::fprintf(stderr, "eval: %s\n", parsed.error().c_str());
    return 2;
  }
  en::tools::EvalOptions options;
  if (arm) options.arm = fs::path(*arm);
  options.as_table = as_table;
  auto run = en::tools::run_eval(*parsed, *llm == "mock" ? en::tools::EvalLlm::Mock : en::tools::EvalLlm::Recorded,
                                 options);
  if (!run) {
    std::fprintf(stderr, "eval: %s\n", run.error().c_str());
    return 2;
  }
  std::fputs(en::tools::eval_summary(*run).c_str(), stdout);
  for (const std::string& f : run->failed) std::fprintf(stdout, "  failed: %s\n", f.c_str());
  if (report && !write_file(*report, en::tools::eval_report(*run).dump(2) + "\n")) {
    std::fputs("eval: the report cannot be written\n", stderr);
    return 2;
  }
  return run->failed.empty() ? 0 : 1;
}

int run_mockllm(int argc, char** argv) {
  std::optional<std::string> script;
  std::size_t requests = 1;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    const bool more = i + 1 < argc;
    if (a == "--help") {
      mock_usage();
      return 0;
    }
    if (a == "--script" && more && !script) {
      script = argv[++i];
    } else if (a == "--requests" && more) {
      const std::string n = argv[++i];
      if (n.empty() || n.size() > 3 || n.find_first_not_of("0123456789") != std::string::npos || std::stoul(n) == 0) {
        mock_usage();
        return 2;
      }
      requests = std::stoul(n);
    } else {
      mock_usage();
      return 2;
    }
  }
  if (!script) {
    mock_usage();
    return 2;
  }
  const auto text = en::tools::read_file(*script, 256 * 1024);
  if (!text) {
    std::fputs("mockllm: the script cannot be read, or is larger than 256 KiB\n", stderr);
    return 2;
  }
  auto parsed = en::tools::parse_mock_script(*text);
  if (!parsed) {
    std::fprintf(stderr, "mockllm: %s\n", parsed.error().c_str());
    return 2;
  }
  for (const std::string& line : en::tools::mock_lines(*parsed, requests)) std::printf("%s\n", line.c_str());
  return 0;
}
