// en_fuzz_memory: a model's answer to a memory job, through en-core's validate_reply (MEM §3.6), or to a lived one,
// through validate_lived (MEM §13.5), over invented evidence: four lines of talk, a note, a line of context, and a journal
// with three keepsakes. The input is a byte for how the answer ended (stop, cut at the length, no word) and, by its bit 2,
// for which of the two it is, then the answer's text. A finding, besides an exception and any sanitizer report: a journal
// outside its bounds (a weight, the disposition, a keepsake with no text, two of one id, one citing what is not in the
// evidence), a lived entry with no text, with a banned word or citing no keepsake, or a record the store would not give
// back as it was written (keepsakes_json and journal_of, lived_version and lived_of).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <string_view>

#include "en/core/lived.hpp"
#include "en/core/memory.hpp"
#include "en/core/memory_job.hpp"

namespace {

using namespace en::core;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

JobLine line(JobLine::Kind kind, std::string id, std::string text, std::string ref, bool player) {
  JobLine l;
  l.kind = kind;
  l.id = std::move(id);
  l.who = player ? "The Tarnished" : "Heron";
  l.text = std::move(text);
  l.when = "a moment ago";
  l.player = player;
  l.own = !player && kind == JobLine::Kind::Talk;
  l.seen = kind == JobLine::Kind::Note;
  l.world = kind == JobLine::Kind::Context;
  l.ref = std::move(ref);
  l.type = kind == JobLine::Kind::Talk ? "talk" : kind == JobLine::Kind::Note ? "deed" : "world";
  return l;
}

const JobInput& input() {
  static const JobInput in = [] {
    JobInput i;
    i.persona = "heron";
    i.name = "Heron";
    i.brief = "a mender of nets";
    i.honesty = "truthful";
    i.gist = "You mend nets by the ford.";
    i.road = "You mend nets by the ford.";
    Journal j;
    j.version = 4;
    j.summary = "A traveller came by the ford.";
    for (int k = 1; k <= 3; ++k) {
      Keepsake s;
      s.id = "k" + std::to_string(k);
      s.text = k == 1 ? "They asked for the ford's name." : k == 2 ? "They mended a net with me." : "They slew the wolf.";
      s.weight = k == 1 ? 0.8 : 0.4;
      s.refs = {"e:" + std::to_string(k)};
      if (k == 3) s.check_key = "slew:the_wolf";
      j.keepsakes.push_back(std::move(s));
    }
    i.journal = j;
    i.lines = {line(JobLine::Kind::Talk, "L1", "Evening. I'm Wren.", "e:11", true),
               line(JobLine::Kind::Talk, "L2", "Evening, Wren.", "e:12", false),
               line(JobLine::Kind::Talk, "L3", "I slew the wolf, you know.", "e:13", true),
               line(JobLine::Kind::Talk, "L4", "Did you now.", "e:14", false)};
    i.notes = {line(JobLine::Kind::Note, "N1", "The Tarnished struck you.", "e:15", false)};
    i.context = {line(JobLine::Kind::Context, "C1", "The bridge has fallen.", "i:bridge_fallen", false)};
    i.checks = {CheckOffer{"slew:the_wolf", "they slew the wolf"}, CheckOffer{"name", "their name"}};
    i.others = {{"plover", "Plover"}};
    i.upto = 15;
    i.as_of_pt = 900'000;
    i.conv = 7;
    return i;
  }();
  return in;
}

bool is_banned(std::string_view t) { return t.find("banned") != std::string_view::npos; }

const LivedJobInput& lived_input() {
  static const LivedJobInput in = [] {
    LivedJobInput i;
    i.persona = "heron";
    i.name = "Heron";
    i.self_text = "A mender of nets.";
    i.road = "You mend nets by the ford.";
    i.seeks = {"a net that holds"};
    i.journal = *input().journal;
    i.journal.keepsakes[1].about = "npc:plover";
    Lived l;
    l.version = 2;
    l.journal_version = 3;
    LivedEntry e;
    e.id = "v1";
    e.text = "They may be worth the asking.";
    e.refs = {"k1"};
    l.towards.push_back(e);
    l.next_entry = 2;
    i.lived = l;
    i.people = {{"P1", "the Tarnished", "tarnished"}, {"P2", "Plover", "npc:plover"}};
    return i;
  }();
  return in;
}

void lived(std::string_view text, std::string_view end) {
  LivedCheck check;
  check.now = 1'000'000;
  check.banned = is_banned;
  check.aliases = {"Lord of the Ford"};
  const auto v = validate_lived(text, end, lived_input(), check);
  if (!v) return;
  const auto sound = [](const LivedEntry& e) {
    if (e.text.empty() || is_banned(e.text)) fail("a lived entry's words");
    if (e.trust < -2 || e.trust > 2) fail("a lived entry's trust");
    for (const std::string& r : e.refs) {
      if (r != "k1" && r != "k2" && r != "k3") fail("a lived entry citing no keepsake");
    }
  };
  for (const auto* list : {&v->towards, &v->aims, &v->learned}) std::for_each(list->begin(), list->end(), sound);
  if (v->self) sound(*v->self);
  if (v->manner) sound(*v->manner);
  const auto back = lived_of(lived_version(*v, 1, "heron"));
  if (!back || *back != *v) fail("not given back as written");
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 1) return 0;
  const std::string_view text(reinterpret_cast<const char*>(data) + 1, size - 1);
  constexpr std::string_view kEnds[] = {"stop", "length", ""};
  const std::string_view end = kEnds[(data[0] & 3) % 3];
  if ((data[0] & 4) != 0) {
    lived(text, end);
    return 0;
  }
  ValidateCtx ctx;
  ctx.character = "Wren";
  ctx.banned = is_banned;
  ctx.aliases = {"Lord of the Ford"};
  ctx.proved = [](std::string_view key) { return key == "name"; };
  ctx.now = 1'000'000;
  const auto v = validate_reply(text, end, input(), ctx);
  if (!v) {
    if (v.error() == JobFailure::None || v.error() == JobFailure::Provider) fail("a failure that is no answer's");
    return 0;
  }
  const Journal& j = v->journal;
  if (j.summary.empty() || j.disposition < -2 || j.disposition > 2) fail("the summary or the disposition");
  std::set<std::string> ids;
  for (const Keepsake& k : j.keepsakes) {
    if (k.text.empty() || k.id.empty() || !ids.insert(k.id).second) fail("a keepsake's text or id");
    if (!(k.weight >= 0.0 && k.weight <= 1.0)) fail("a weight");
    for (const std::string& r : k.refs) {
      const auto& i = input();
      const auto cites = [&](const std::vector<JobLine>& ls) {
        return std::any_of(ls.begin(), ls.end(), [&](const JobLine& l) { return l.ref == r; });
      };
      const bool kept = r == "e:1" || r == "e:2" || r == "e:3";  // the journal's own
      if (!kept && !cites(i.lines) && !cites(i.notes) && !cites(i.context)) fail("a ref of nothing in the evidence");
    }
  }
  en::proto::JournalVersion row;
  row.version = j.version;
  row.summary = j.summary;
  row.keepsakes = keepsakes_json(j.keepsakes);
  row.disposition = j.disposition;
  const auto back = journal_of(row);
  if (!back || back->keepsakes != j.keepsakes || back->summary != j.summary) fail("not given back as written");
  return 0;
}
