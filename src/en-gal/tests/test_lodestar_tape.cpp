// The tape of the twenty-ninth round (lodestar_trial.hpp's TapeSeek) on
// invented objects: what it takes out before anything is kept, what it writes,
// and that a reader of its format gets the memory back without the text.
#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <string>

#include "en/gal/lodestar.hpp"
#include "en/gal/lodestar_trial.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;

namespace {

using Tape = lodestar::TapeSeek;

void put16(std::vector<std::byte>& bytes, std::size_t at, std::u16string_view text) {
  std::memcpy(bytes.data() + at, text.data(), text.size() * 2);
}
std::uint32_t field(const std::vector<std::byte>& bytes, std::size_t at) {
  std::uint32_t v = 0;
  std::memcpy(&v, bytes.data() + at, 4);
  return v;
}
bool holds(std::span<const std::byte> hay, std::span<const std::byte> needle) {
  return std::search(hay.begin(), hay.end(), needle.begin(), needle.end()) != hay.end();
}
bool holds16(std::span<const std::byte> hay, std::u16string_view text) {
  return holds(hay, std::as_bytes(std::span<const char16_t>(text.data(), text.size())));
}
bool holds8(std::span<const std::byte> hay, std::string_view text) {
  return holds(hay, std::as_bytes(std::span<const char>(text.data(), text.size())));
}

// A reader of the tape's format, written from its description alone.
struct Replay {
  struct Target {
    std::uint32_t span = 0;
    std::uint16_t parent = 0xFFFF, word = 0, alias = 0xFFFF;
    std::uint64_t at = 0;
    std::uint32_t got = 0, moves = 0, ats = 0;
    std::vector<std::uint32_t> fields;
    std::vector<Tape::Run> runs;
    std::vector<std::uint16_t> spared;                 // the words spared as pointers, as last told
    std::vector<std::vector<std::uint16_t>> spared_told;
    std::vector<std::vector<Tape::Run>> runs_told;
    std::vector<std::uint16_t> noisy;
    std::vector<std::pair<std::uint16_t, std::size_t>> still, stirs;  // the field, the looks so far
    std::vector<std::size_t> read_at;                                 // the looks in which it was read
    std::map<std::uint16_t, std::vector<std::uint32_t>> values;  // by field: every value written
    bool restless = false;
  };
  std::vector<Tape::Root> roots;
  std::vector<Target> targets;
  std::vector<std::uint32_t> look_ms, mark_ms, took_us;
  std::vector<std::uint8_t> look_spans;
  std::vector<std::vector<Tape::Near>> nears;
  std::vector<Tape::Summons> summons;
  std::vector<std::uint16_t> arenas;
  std::vector<Tape::Keep> keeps;
  std::uint64_t image_base = 0, image_size = 0;
  bool ended = false, bad = false;
  std::uint32_t why = 0;
  std::size_t lean_at = 0;  // the looks so far when the tape went lean (0: never)
  // The checker's page rule, kept as the checker keeps it: the pages the records hold a target on, moved at each
  // address record, and the spared words that pointed outside the image into a page held by none when they were told.
  std::map<std::uint64_t, int> held;
  std::size_t spared_unheld = 0;
  void hold(std::uint64_t at, std::uint32_t got, int by) {
    if (at == 0 || got == 0) return;
    for (std::uint64_t page = at >> 12; page <= (at + got - 1) >> 12; ++page) {
      if ((held[page] += by) <= 0) held.erase(page);
    }
  }

  explicit Replay(std::span<const std::byte> tape) {
    std::size_t i = 0;
    const auto u = [&](std::size_t n) {
      std::uint64_t v = 0;
      if (i + n > tape.size()) {
        bad = true;
        i = tape.size();
        return v;
      }
      std::memcpy(&v, tape.data() + i, n);
      i += n;
      return v;
    };
    const char magic[8] = {'E', 'N', 'T', 'A', 'P', 'E', 0, 1};
    if (tape.size() < 40 || std::memcmp(tape.data(), magic, 8) != 0) {
      bad = true;
      return;
    }
    i = 8;
    if (u(4) != Tape::kSchema) bad = true;
    const std::size_t head = u(4);
    image_base = u(8);
    image_size = u(8);
    const std::size_t n_roots = u(4);
    for (std::size_t r = 0; r < n_roots && !bad; ++r) {
      Tape::Root root;
      for (std::uint32_t* v :
           {&root.kind, &root.id, &root.rva, &root.part, &root.offset, &root.span, &root.depth, &root.share,
            &root.hot}) {
        *v = static_cast<std::uint32_t>(u(4));
      }
      roots.push_back(root);
      Target t;
      t.span = root.span;
      t.fields.assign(root.span / 4, 0);
      targets.push_back(std::move(t));
    }
    if (i != head) bad = true;
    while (i < tape.size() && !bad) {
      switch (static_cast<std::uint8_t>(u(1))) {
        case Tape::kLook:
          look_ms.push_back(static_cast<std::uint32_t>(u(4)));
          look_spans.push_back(static_cast<std::uint8_t>(u(1)));
          break;
        case Tape::kMark:
          mark_ms.push_back(static_cast<std::uint32_t>(u(4)));
          if (u(1) != mark_ms.size()) bad = true;
          break;
        case Tape::kTarget: {
          if (u(2) != targets.size()) bad = true;
          Target t;
          t.parent = static_cast<std::uint16_t>(u(2));
          t.word = static_cast<std::uint16_t>(u(2));
          t.span = Tape::kChildSpan;
          t.fields.assign(t.span / 4, 0);
          if (t.parent >= targets.size()) bad = true;
          targets.push_back(std::move(t));
          break;
        }
        case Tape::kAt: {
          const std::size_t k = u(2);
          const std::uint64_t at = u(8);
          const auto got = static_cast<std::uint32_t>(u(4));
          const auto alias = static_cast<std::uint16_t>(u(2));
          if (k >= targets.size()) {
            bad = true;
            break;
          }
          Target& t = targets[k];
          if (at != t.at) {
            std::fill(t.fields.begin(), t.fields.end(), 0);
            t.runs.clear();
            t.spared.clear();
            ++t.moves;
          }
          ++t.ats;
          hold(t.at, t.got, -1);
          t.at = at;
          t.got = got;
          t.alias = alias;
          hold(t.at, t.got, 1);
          break;
        }
        case Tape::kChanges: {
          const std::size_t k = u(2), n = u(2);
          if (k >= targets.size()) {
            bad = true;
            break;
          }
          for (std::size_t c = 0; c < n && !bad; ++c) {
            const auto f = static_cast<std::uint16_t>(u(2));
            const auto v = static_cast<std::uint32_t>(u(4));
            if (f >= targets[k].fields.size()) {
              bad = true;
              break;
            }
            targets[k].fields[f] = v;
            targets[k].values[f].push_back(v);
          }
          break;
        }
        case Tape::kRuns: {
          const std::size_t k = u(2), n = u(2);
          if (k >= targets.size()) {
            bad = true;
            break;
          }
          targets[k].runs.clear();
          for (std::size_t c = 0; c < n; ++c) {
            Tape::Run r;
            r.offset = static_cast<std::uint16_t>(u(2));
            r.length = static_cast<std::uint16_t>(u(2));
            r.kind = static_cast<std::uint8_t>(u(1));
            targets[k].runs.push_back(r);
          }
          targets[k].runs_told.push_back(targets[k].runs);
          break;
        }
        case Tape::kNear: {
          std::vector<Tape::Near> now(u(1));
          for (Tape::Near& n : now) {
            n.handle = u(8);
            n.at = u(8);
            n.entity = static_cast<std::uint32_t>(u(4));
            n.param = static_cast<std::uint32_t>(u(4));
            const auto raw = static_cast<std::uint32_t>(u(4));
            std::memcpy(&n.distance, &raw, 4);
            n.flags = static_cast<std::uint8_t>(u(1));
          }
          nears.push_back(std::move(now));
          break;
        }
        case Tape::kSummons: {
          Tape::Summons s;
          const std::uint64_t flags = u(1);
          s.list = (flags & 1) != 0;
          s.head = (flags & 2) != 0;
          s.groups = static_cast<std::uint32_t>(u(4));
          s.count = static_cast<std::uint32_t>(u(4));
          s.listed = static_cast<std::uint32_t>(u(1));
          for (std::uint32_t c = 0; c < s.listed && c < s.handles.size(); ++c) s.handles[c] = u(8);
          summons.push_back(s);
          break;
        }
        case Tape::kNoisy: {
          const std::size_t k = u(2);
          const auto f = static_cast<std::uint16_t>(u(2));
          if (k >= targets.size())
            bad = true;
          else
            targets[k].noisy.push_back(f);
          break;
        }
        case Tape::kStillNow:
        case Tape::kStirs: {
          const bool stop = static_cast<std::uint8_t>(tape[i - 1]) == Tape::kStillNow;
          const std::size_t k = u(2);
          const auto f = static_cast<std::uint16_t>(u(2));
          if (k >= targets.size())
            bad = true;
          else
            (stop ? targets[k].still : targets[k].stirs).emplace_back(f, look_ms.size());
          break;
        }
        case Tape::kLean:
          lean_at = look_ms.size();
          break;
        case Tape::kArena:
          arenas.push_back(static_cast<std::uint16_t>(u(2)));
          break;
        case Tape::kKeep: {
          Tape::Keep keep;
          keep.root = static_cast<std::uint32_t>(u(2));
          keep.offset = static_cast<std::uint32_t>(u(2));
          keep.size = static_cast<std::uint32_t>(u(2));
          if (keep.root >= roots.size()) bad = true;
          keeps.push_back(keep);
          break;
        }
        case Tape::kSpared: {
          const std::size_t k = u(2), n = u(2);
          std::vector<std::uint16_t> words;
          for (std::size_t c = 0; c < n; ++c) words.push_back(static_cast<std::uint16_t>(u(2)));
          if (k >= targets.size()) {
            bad = true;
          } else {
            for (const std::uint16_t w : words) {
              const Target& told = targets[k];
              if (static_cast<std::size_t>(w) * 2 + 1 >= told.fields.size()) continue;
              const std::uint64_t value = told.fields[w * 2] | (std::uint64_t{told.fields[w * 2 + 1]} << 32);
              const bool in_image = value >= image_base && value < image_base + image_size;
              if (!in_image && !held.contains(value >> 12)) ++spared_unheld;
            }
            targets[k].spared = words;
            targets[k].spared_told.push_back(std::move(words));
          }
          break;
        }
        case Tape::kRead: {
          const std::size_t n = u(2);
          std::vector<std::uint16_t> seen;
          for (std::size_t c = 0; c < n; ++c) seen.push_back(static_cast<std::uint16_t>(u(2)));
          for (const std::uint16_t k : seen) {
            if (k >= targets.size()) {
              bad = true;
            } else {
              targets[k].read_at.push_back(look_ms.size());
            }
          }
          break;
        }
        case Tape::kRestlessNow: {
          const std::size_t k = u(2);
          if (k >= targets.size())
            bad = true;
          else
            targets[k].restless = true;
          break;
        }
        case Tape::kTook:
          took_us.push_back(static_cast<std::uint32_t>(u(4)));
          break;
        case Tape::kEnd:
          (void)u(4);
          why = static_cast<std::uint32_t>(u(1));
          ended = true;
          break;
        default:
          bad = true;
          break;
      }
    }
  }
  // The target made behind `parent`'s word, or the count of targets.
  [[nodiscard]] std::size_t child(std::size_t parent, std::uint16_t word) const {
    for (std::size_t k = roots.size(); k < targets.size(); ++k) {
      if (targets[k].parent == parent && targets[k].word == word) return k;
    }
    return targets.size();
  }
};

}  // namespace

TEST_CASE(
    "the tape takes text out of a copy: runs zeroed and told by place "
    "and length, the name with no length") {
  std::vector<std::byte> bytes(0x200);
  put16(bytes, 0x10, u"Hello there");          // a run of eleven units
  put16(bytes, 0x40, u"Zed");                  // the name
  std::memcpy(bytes.data() + 0x60, "Zed", 3);  // and as bytes
  const std::uint32_t number = 0x12345678, small = 0x41;
  std::memcpy(bytes.data() + 0x80, &number, 4);
  std::memcpy(bytes.data() + 0x84, &small,
              4);                                      // one letter's value alone: a number, kept
  std::memcpy(bytes.data() + 0x90, "c0000_talk", 10);  // ASCII
  const char16_t east[] = {0x4E00, 0x4E8C, 0x4E09, 0x56DB};
  std::memcpy(bytes.data() + 0xB0, east, 8);
  put16(bytes, 0xC0, u"Hi");  // two units: not a run by the rule, kept
  const std::uint64_t pointer = 0x0000'7FF6'1234'5678ull;
  std::memcpy(bytes.data() + 0xD0, &pointer, 8);
  put16(bytes, 0x101, u"odd place");     // at an odd byte
  put16(bytes, 0x140, u"Zed says Zed");  // the name inside a text
  std::vector<Tape::Run> runs;
  const std::u16string name = u"Zed";
  const Tape::Scrubbed s = Tape::scrub(bytes, name, runs);
  CHECK(s.name == 4);  // UTF-16 alone, as bytes, and twice inside the text
  CHECK(s.wide == 4);  // the eleven units, the far-eastern four, the odd one,
                       // what is left of the text
  CHECK(s.narrow == 1);
  CHECK(s.more == 0);
  CHECK(field(bytes, 0x80) == number);
  CHECK(field(bytes, 0x84) == small);
  std::uint64_t kept = 0;
  std::memcpy(&kept, bytes.data() + 0xD0, 8);
  CHECK(kept == pointer);
  CHECK(holds16(bytes, u"Hi"));
  for (const std::u16string_view gone : {u"Hello", u"Zed", u"odd", u"says"}) CHECK_FALSE(holds16(bytes, gone));
  CHECK_FALSE(holds8(bytes, "Zed"));
  CHECK_FALSE(holds8(bytes, "talk"));
  CHECK(field(bytes, 0xB0) == 0);
  const auto run = [&](std::uint16_t offset) -> const Tape::Run* {
    const auto it = std::find_if(runs.begin(), runs.end(), [&](const Tape::Run& r) { return r.offset == offset; });
    return it != runs.end() ? &*it : nullptr;
  };
  REQUIRE(run(0x10) != nullptr);
  CHECK(run(0x10)->length == 11);
  CHECK(run(0x10)->kind == 1);
  CHECK(run(0x40) == nullptr);  // the name leaves no run and no length
  CHECK(run(0x60) == nullptr);
  REQUIRE(run(0x90) != nullptr);
  CHECK(run(0x90)->length == 10);
  CHECK(run(0x90)->kind == 0);
  REQUIRE(run(0xB0) != nullptr);
  CHECK(run(0xB0)->kind == 2);
  REQUIRE(run(0x101) != nullptr);
  CHECK(run(0x101)->length == 9);
  // What is left of the text around the name: " says " between the two, six
  // units, not the text's own length.
  REQUIRE(run(0x146) != nullptr);
  CHECK(run(0x146)->length == 6);
  CHECK(std::is_sorted(runs.begin(), runs.end(),
                       [](const Tape::Run& a, const Tape::Run& b) { return a.offset < b.offset; }));

  // The account id: eight bytes by the prefix of their upper half, then its
  // lower half wherever it stands alone; and digits on end are text, letters or
  // none.
  std::vector<std::byte> acc(0x100);
  const std::uint64_t id = (std::uint64_t{Tape::kAccountPrefix} << 32) | 0x03C4B5A6u;
  const std::uint32_t low = 0x03C4B5A6u, beside = 0x5555AAAAu;
  std::memcpy(acc.data() + 0x10, &id, 8);
  std::memcpy(acc.data() + 0x18, &beside, 4);
  std::memcpy(acc.data() + 0x41, &low,
              4);  // the lower half alone, at an odd byte
  std::memcpy(acc.data() + 0x60, "12345678901234567", 17);
  put16(acc, 0x80, u"98765432109876543");
  std::memcpy(acc.data() + 0xC0, "1234567",
              7);  // seven digits: a number's bytes, kept
  Tape::Accounts accounts;
  const Tape::Scrubbed a = Tape::scrub(acc, name, runs, &accounts);
  CHECK(a.account == 1);
  CHECK(a.account_low == 1);
  CHECK(accounts.n == 1);
  CHECK(field(acc, 0x10) == 0);
  CHECK(field(acc, 0x14) == 0);
  CHECK(field(acc, 0x18) == beside);
  CHECK(field(acc, 0x40) == 0);
  CHECK(field(acc, 0x44) == 0);
  CHECK_FALSE(holds8(acc, "1234567890"));
  CHECK_FALSE(holds16(acc, u"98765432"));
  CHECK(holds8(acc, "1234567"));
  CHECK(a.narrow == 1);
  CHECK(a.wide == 1);
  // A second copy holds only the lower half: it goes too, by what the first
  // copy taught.
  std::vector<std::byte> later(0x20);
  std::memcpy(later.data() + 0x08, &low, 4);
  CHECK(Tape::scrub(later, name, runs, &accounts).account_low == 1);
  CHECK(field(later, 0x08) == 0);
  // A small number before the prefix is not learned: it would take every such
  // number with it.
  std::vector<std::byte> tiny(0x20);
  const std::uint64_t not_id = (std::uint64_t{Tape::kAccountPrefix} << 32) | 1u;
  std::memcpy(tiny.data() + 0x08, &not_id, 8);
  Tape::Accounts none;
  CHECK(Tape::scrub(tiny, name, runs, &none).account == 1);
  CHECK(none.n == 0);
  CHECK(field(tiny, 0x08) == 0);

  // A name of one unit goes only where it stands alone.
  std::vector<std::byte> one(0x40);
  put16(one, 0x08, u"Q");
  const std::uint32_t q_and_more = 0x00520051;  // 'Q' then 'R': not alone
  std::memcpy(one.data() + 0x20, &q_and_more, 4);
  const std::u16string q = u"Q";
  CHECK(Tape::scrub(one, q, runs).name == 1);
  CHECK(field(one, 0x08) == 0);
  CHECK(field(one, 0x20) == q_and_more);

  // What stands against a run goes with it: two units at an even byte and a third whose upper byte begins a run
  // at an odd byte are no run by themselves; the odd run is taken out whole, back to the zero before it, and they
  // go with it (and whatever a taking out uncovers is taken by the next round).
  std::vector<std::byte> edge(0x40);
  put16(edge, 0x10, u"AB");
  edge[0x14] = std::byte{0x43};
  put16(edge, 0x15, u"DEF");
  const std::u16string nobody = u"Zed";
  const Tape::Scrubbed twice = Tape::scrub(edge, nobody, runs);
  CHECK(twice.wide >= 1);
  CHECK(std::all_of(edge.begin(), edge.end(), [](std::byte b) { return b == std::byte{0}; }));

  // Fail closed on a script the rule does not know (Engine's K36): a run, once found, goes from the zero before it
  // to the zero that ends it. A path whose folder is named in Georgian, which starts no run of its own, goes whole,
  // as one run of its whole length.
  std::vector<std::byte> path(0x200);
  const std::u16string_view georgian = u"Games\\\u10D0\u10D1\u10D2\u10D3\u10D4\\Saved";
  put16(path, 0x20, georgian);
  // The same in plain bytes, the folder's name in bytes that do not print.
  const std::string_view plain = "Games\\\xE1\x83\x90\xE1\x83\x91\\Saved";
  std::memcpy(path.data() + 0x80, plain.data(), plain.size());
  // A number that stands against a text with no zero between goes with it, and counts in its length.
  const std::uint16_t against = 0x1234;
  std::memcpy(path.data() + 0xDE, &against, 2);
  put16(path, 0xE0, u"Open the gate");
  // The scripts that start a run of their own from four units on: Thai, Arabic, Hebrew, Devanagari. (Thai's bytes
  // also read as letters of the Latin ranges at the odd byte before them, and go by that rule first.) Three units
  // alone are kept, as two of a Latin script are.
  put16(path, 0x120, u"\u0E01\u0E02\u0E04\u0E07");
  put16(path, 0x140, u"\u0627\u0644\u0633\u0644\u0627\u0645");
  put16(path, 0x160, u"\u05E9\u05DC\u05D5\u05DD");
  put16(path, 0x180, u"\u0928\u092E\u0938\u094D\u0924\u0947");
  put16(path, 0x1A0, u"\u0627\u0644\u0633");
  const std::uint32_t number_kept = 0xCAFE0001u;
  std::memcpy(path.data() + 0x1C0, &number_kept, 4);
  const Tape::Scrubbed whole = Tape::scrub(path, nobody, runs);
  CHECK(std::all_of(path.begin(), path.begin() + 0x1A0, [](std::byte b) { return b == std::byte{0}; }));
  CHECK(holds16(path, u"\u0627\u0644\u0633"));
  CHECK(field(path, 0x1C0) == number_kept);
  CHECK(whole.wide == 6);
  CHECK(whole.narrow == 1);
  REQUIRE(run(0x20) != nullptr);
  CHECK(run(0x20)->length == georgian.size());
  CHECK(run(0x20)->kind == 1);
  REQUIRE(run(0x80) != nullptr);
  CHECK(run(0x80)->length == plain.size());
  CHECK(run(0x80)->kind == 0);
  REQUIRE(run(0xDE) != nullptr);
  CHECK(run(0xDE)->length == 14);
  CHECK(run(0xE0) == nullptr);
  REQUIRE(run(0x11F) != nullptr);
  CHECK(run(0x11F)->kind == 1);
  for (const std::uint16_t at : {0x140, 0x160, 0x180}) {
    REQUIRE(run(at) != nullptr);
    CHECK(run(at)->kind == 2);
  }
  CHECK(run(0x1A0) == nullptr);
}

TEST_CASE(
    "in game: the tape writes what changed with its values, follows "
    "pointers, and holds no text and no name") {
  // Invented objects. The save data points to a sheet with the name. The menus'
  // object: a state at 0x90, a counter at 0x100 that changes at every look, and
  // at 0x08 a pane whose word 0x10 leads to a block with a line of text and a
  // number. A second static stands in for a talk's object: its word 0x18 leads
  // to a talk while one goes on, and the talk holds who is spoken to. The main
  // player's object holds the name too, and one of its parts a number.
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200);
  const std::uint64_t menus = w.mem.alloc(0x1000), pane = w.mem.alloc(0x800), block = w.mem.alloc(0x800);
  const std::uint64_t talks = w.mem.alloc(0x400), talk = w.mem.alloc(0x800), other = w.mem.alloc(0x800);
  const std::uint64_t manager = w.mem.alloc(0x100), hero = w.mem.alloc(0x800), holder = w.mem.alloc(0x100);
  const std::uint64_t part = w.mem.alloc(0x400), early = w.mem.alloc(0x800);
  const std::u16string name = u"Wanderer";
  // What the talks' object points to from the first look takes its root's share of one; the talk comes later.
  w.mem.put<std::uint64_t>(talks + 0x08, early);
  w.mem.put<std::uint32_t>(early + 0x10, 9);
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  w.mem.put<std::uint64_t>(w.at("st_game_state"), talks);
  w.mem.put<std::uint64_t>(w.at("st_characters"), manager);
  w.mem.put<std::uint64_t>(menus + 0x08, pane);
  w.mem.put<std::uint64_t>(menus + 0x28,
                           pane);  // the same object by a second word
  w.mem.put<std::uint64_t>(menus + 0x30,
                           0x0000'0001'0000'0000ull);  // a number that looks like an address
  w.mem.put<std::uint64_t>(menus + 0x38,
                           w.at("st_menus"));  // the image's own: not followed
  w.mem.put<std::uint64_t>(pane + 0x10, block);
  w.mem.put_utf16(block + 0x20, u"The forge is warm today.");
  w.mem.put<std::uint32_t>(block + 0x100, 77);
  w.mem.put<std::uint64_t>(manager + 0x40, hero);
  w.mem.put<std::uint64_t>(hero + 0x30, holder);
  w.mem.put<std::uint64_t>(holder + 2 * 8, part);
  w.mem.put_utf16(hero + 0x100, name);
  w.mem.put<std::uint32_t>(hero + 0x200, 0xABCD0123u);
  w.mem.put<std::uint32_t>(part + 0x10, 500);
  // The account id in the main player's object, and its lower half alone in the
  // part.
  const std::uint32_t account_low = 0x03C4B5A6u;
  w.mem.put<std::uint64_t>(hero + 0x300, (std::uint64_t{Tape::kAccountPrefix} << 32) | account_low);
  w.mem.put<std::uint32_t>(part + 0x20, account_low);
  // And the lower half alone where the first look reads it before it has met the whole id.
  w.mem.put<std::uint32_t>(block + 0x108, account_low);
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.manager_slot = rva(w.at("st_characters"));
  o.main_player_word = 0x40;
  o.parts_at = 0x30;
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.name_units = 16;
  o.roots = {{Tape::kStatic, 1010, rva(w.at("st_menus")), 0, 0, 0x1000, 2, 8},
             {Tape::kStatic, 1016, rva(w.at("st_game_state")), 0, 0, 0x400, 1, 1},
             {Tape::kPlayer, 0, 0, 0, 0, 0x800, 0, 0},
             {Tape::kPart, 0, 0, 2, 0, 0x400, 0, 0},
             {Tape::kStretch, 1006, rva(w.at("st_characters")), 0, 0x40, 0x40, 0, 0}};
  o.first_span = 1;
  o.last_span = 3;
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 70'000'000;
  std::uint32_t counter = 0;
  std::vector<std::byte> tape;
  bool ticking = true;
  const auto run = [&](int tenths) {
    for (int i = 0; i < tenths; ++i) {
      now += 100'000;
      if (ticking) w.mem.put<std::uint32_t>(menus + 0x100, ++counter);
      reader.begin_tick();
      if (seek.due(now)) {
        seek.step(gt, reader, now);
        seek.took(1234);
      }
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  run(20);
  CHECK(seek.found().looks == 0);  // nothing before the first mark
  seek.mark(now);
  run(10);
  CHECK(seek.found().looks == 0);  // and nothing before the name reads: no sheet yet
  CHECK(seek.found().held == 10);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, name);
  const Tape::Near a{0x0000'0011'5A5A'0001ull, 0x7FF0'1234'5000ull, 7654321, 30000001};
  const Tape::Near b{0x0000'0011'6B6B'0002ull, 0x7FF0'1234'6000ull, 7654322, 30000002};
  const Tape::Near nears[] = {a, b};
  seek.nearby(nears);
  seek.nearby(nears);  // the same again: told once
  run(40);
  seek.mark(now);  // a talk, after the first looks have settled
  w.mem.put<std::uint64_t>(talks + 0x18, talk);
  w.mem.put<std::uint32_t>(talk + 0x08, a.entity);
  w.mem.put<std::uint8_t>(menus + 0x92, 3);
  w.mem.put_utf16(block + 0x20, u"Hammer and tongs.");
  Tape::Summons sm;
  sm.list = true;
  sm.count = 3;
  sm.groups = 2;
  sm.listed = 2;
  sm.handles[0] = a.handle;
  sm.handles[1] = b.handle;
  seek.summons(sm);
  run(30);
  w.mem.put<std::uint64_t>(talks + 0x18, 0);  // over
  w.mem.put<std::uint8_t>(menus + 0x92, 1);
  run(20);
  w.mem.put<std::uint64_t>(talks + 0x18,
                           other);  // a second talk by the same word: the same target, a new address
  w.mem.put<std::uint64_t>(talks + 0x20,
                           talk);  // and a second word: the root's share is one, so no target for it
  run(60);
  const std::uint32_t stopped = seek.found().looks;
  ticking = false;  // the counter rests for three seconds, and goes on
  run(30);
  const std::uint32_t went_on = seek.found().looks;
  ticking = true;
  run(60);
  seek.mark(now);  // the last
  run(40);

  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  CHECK_FALSE(f.full);
  CHECK(f.held == 10);
  CHECK(f.looks >= 240);
  CHECK(f.looks_by[1] >= 38);
  CHECK(f.looks_by[2] >= 195);
  CHECK(f.roots == 5);
  CHECK(f.targets == 10);       // the pane, its second word, the block, the early one and the talk
  CHECK(f.targets_late == 1);   // the talk: it was not there at first, and the later share took it
  CHECK(f.targets_more > 0);    // the second word of the talks' object
  CHECK(f.first_again);         // the first look met the account id and was made again
  CHECK(f.cut == 0);
  CHECK(f.lean_look == 0);
  // A copy that is what it was at the look before is passed over: nothing is taken out of it again.
  CHECK(f.skipped > f.looks);
  CHECK(f.name_hits >= 1);
  CHECK(f.name_hits < f.looks);
  CHECK(f.wide_runs >= 2);
  CHECK(f.noisy_fields == 1);  // the counter
  CHECK(f.changes_noise > 0);
  CHECK(f.tape_bytes == tape.size());
  CHECK(f.refused > 0);  // the number that looks like an address was tried, and made no target

  // No text and no name anywhere on the tape.
  for (const std::u16string_view text : {u"forge", u"warm", u"Hammer", u"tongs", u"Wander", u"ander"}) {
    CHECK_FALSE(holds16(tape, text));
  }
  CHECK_FALSE(holds8(tape, "Wanderer"));
  // Nor the account id, whole or by its lower half; the report's counts say
  // that one was met, at the first look.
  CHECK_FALSE(holds(tape, std::as_bytes(std::span<const std::uint32_t, 1>(&account_low, 1))));
  CHECK(f.accounts == 1);
  CHECK(f.account_look == 1);
  CHECK(f.account_hits >= 1);
  CHECK(f.account_low_hits >= 2);

  const Replay r(tape);
  REQUIRE_FALSE(r.bad);
  CHECK(r.ended);
  CHECK(r.why == 0);
  CHECK(r.image_base == w.base);
  REQUIRE(r.roots.size() == 5);
  CHECK(r.roots[1].id == 1016);
  CHECK(r.roots[4].offset == 0x40);
  REQUIRE(r.targets.size() == 10);
  CHECK(r.look_ms.size() == f.looks);
  CHECK(r.took_us.size() >= f.looks);
  CHECK(r.took_us.front() == 1234);
  CHECK(f.look_us_most == 1234);
  REQUIRE(r.mark_ms.size() == 3);
  CHECK(r.mark_ms[0] == 0);
  CHECK(r.mark_ms[1] == 5000);
  CHECK(r.look_spans.front() == 1);
  CHECK(r.look_spans.back() == 3);
  // The menus' object: the state's values in order, the counter as noise after
  // its count.
  const Replay::Target& m = r.targets[0];
  CHECK(m.at == menus);
  CHECK(m.got == 0x1000);
  REQUIRE(m.values.count(0x90 / 4) == 1);
  CHECK(m.values.at(0x90 / 4) == std::vector<std::uint32_t>{3u << 16, 1u << 16});
  REQUIRE(m.noisy.size() == 1);
  CHECK(m.noisy[0] == 0x100 / 4);
  // The counter is noise, and still its rest shows: where it stopped changing and where it went on, by the look.
  REQUIRE(m.still.size() == 1);
  REQUIRE(m.stirs.size() == 1);
  CHECK(m.still[0].first == 0x100 / 4);
  CHECK(m.still[0].second == stopped + Tape::kStill);
  CHECK(m.stirs[0].first == 0x100 / 4);
  CHECK(m.stirs[0].second == went_on + 1);
  CHECK(f.noise_turns == 2);
  CHECK(f.noise_turns_more == 0);
  // It changed at every look; its first value went with the first pass, which the account id began again.
  CHECK(m.values.at(0x100 / 4).size() == Tape::kHot / Tape::kHeatUp - 1);
  CHECK(m.fields[0x08 / 4] == static_cast<std::uint32_t>(pane));
  // The pane behind its first word; the second word leads to the same object
  // and says so, with no copy of its own.
  const std::size_t pane_k = r.child(0, 0x08 / 8);
  REQUIRE(pane_k < r.targets.size());
  CHECK(r.targets[pane_k].at == pane);
  CHECK(r.targets[pane_k].got == 0x800);
  const std::size_t twin_k = r.child(0, 0x28 / 8);
  REQUIRE(twin_k < r.targets.size());
  CHECK(r.targets[twin_k].at == pane);
  CHECK(r.targets[twin_k].got == 0);
  CHECK(r.targets[twin_k].alias == pane_k);
  CHECK(r.targets[twin_k].values.empty());
  CHECK(r.child(0, 0x30 / 8) == r.targets.size());
  CHECK(r.child(0, 0x38 / 8) == r.targets.size());
  // The block, a second step behind: its number, and the text as a place and
  // two lengths.
  const std::size_t block_k = r.child(pane_k, 0x10 / 8);
  REQUIRE(block_k < r.targets.size());
  const Replay::Target& bl = r.targets[block_k];
  CHECK(bl.at == block);
  CHECK(bl.fields[0x100 / 4] == 77);
  CHECK(bl.fields[0x108 / 4] == 0);  // the account id's lower half, read before the whole id was met
  REQUIRE(r.child(1, 0x08 / 8) < r.targets.size());
  CHECK(r.targets[r.child(1, 0x08 / 8)].fields[0x10 / 4] == 9);
  for (std::size_t at = 0x20; at < 0x60; at += 4) CHECK(bl.fields[at / 4] == 0);
  REQUIRE(bl.runs_told.size() == 2);
  REQUIRE(bl.runs_told[0].size() == 1);
  CHECK(bl.runs_told[0][0] == Tape::Run{0x20, 24, 1});
  CHECK(bl.runs_told[1][0] == Tape::Run{0x20, 17, 1});
  // The talk behind the second static: there while it went on, with who was
  // spoken to; gone after; and the next talk under the same target, cleared: a
  // new address, and nothing of the first talk left in it.
  const std::size_t talk_k = r.child(1, 0x18 / 8);
  REQUIRE(talk_k < r.targets.size());
  const Replay::Target& t = r.targets[talk_k];
  CHECK(t.ats == 3);
  CHECK(t.at == other);
  REQUIRE(t.values.count(0x08 / 4) == 1);
  CHECK(t.values.at(0x08 / 4) == std::vector<std::uint32_t>{a.entity});
  CHECK(t.fields[0x08 / 4] == 0);
  CHECK(r.child(1, 0x20 / 8) == r.targets.size());
  CHECK(r.targets[1].values.at(0x18 / 4) ==
        std::vector<std::uint32_t>{static_cast<std::uint32_t>(talk), 0, static_cast<std::uint32_t>(other)});
  // The main player's object: the name's place reads zero and leaves no run; a
  // number beside it is kept.
  const Replay::Target& h = r.targets[2];
  CHECK(h.at == hero);
  for (std::size_t at = 0x100; at < 0x110; at += 4) CHECK(h.fields[at / 4] == 0);
  CHECK(h.fields[0x200 / 4] == 0xABCD0123u);
  CHECK(h.runs.empty());
  CHECK(r.targets[3].fields[0x10 / 4] == 500);
  CHECK(h.fields[0x300 / 4] == 0);
  CHECK(h.fields[0x304 / 4] == 0);
  CHECK(r.targets[3].fields[0x20 / 4] == 0);
  CHECK(r.targets[4].at == manager + 0x40);
  CHECK(r.targets[4].fields[0] == static_cast<std::uint32_t>(hero));
  // The near characters once, with their ids; the reader's reading of the
  // spirits once.
  REQUIRE(r.nears.size() == 1);
  REQUIRE(r.nears[0].size() == 2);
  CHECK(r.nears[0][1].entity == b.entity);
  CHECK(r.nears[0][0].handle == a.handle);
  REQUIRE(r.summons.size() == 1);
  CHECK(r.summons[0].count == 3);
  CHECK(r.summons[0].handles[1] == b.handle);

  // The report holds the tape's counts and nothing of a value.
  lodestar::Found found;
  found.tape = f;
  const auto text = lodestar::write_report(found);
  REQUIRE(text.has_value());
  CHECK(text->find("\"tape_looks\"") != std::string::npos);
  CHECK(text->find("7654321") == std::string::npos);
}

TEST_CASE(
    "in game: the tape stops when it is full, and a pointer that never "
    "rests keeps only its address") {
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200), menus = w.mem.alloc(0x400);
  std::vector<std::uint64_t> temps;
  for (int i = 0; i < 4; ++i) {
    temps.push_back(w.mem.alloc(0x800));
    w.mem.put<std::uint32_t>(temps.back() + 0x10, 100 + static_cast<std::uint32_t>(i));
  }
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, u"Wanderer");
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.roots = {{Tape::kStatic, 1010, rva(w.at("st_menus")), 0, 0, 0x400, 1, 4}};
  o.first_span = 1;
  o.last_span = 2;
  const auto play = [&](Tape& seek, int tenths, std::vector<std::byte>& tape) {
    GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
    const auto gt = en::proto::GameThread::issue();
    std::uint64_t now = 10'000'000;
    seek.mark(now);
    for (int i = 0; i < tenths; ++i) {
      now += 100'000;
      w.mem.put<std::uint64_t>(menus + 0x08, temps[static_cast<std::size_t>(i) % temps.size()]);
      reader.begin_tick();
      if (seek.due(now)) seek.step(gt, reader, now);
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  {
    Tape seek(o);
    std::vector<std::byte> tape;
    play(seek, 400, tape);
    const lodestar::TapeFound f = seek.found();
    CHECK(f.restless == 1);
    const Replay r(tape);
    REQUIRE_FALSE(r.bad);
    REQUIRE(r.targets.size() == 2);
    CHECK(r.targets[1].restless);
    // Its values while it was followed, its address alone after, and in the end
    // not even that.
    CHECK(r.targets[1].values.at(0x10 / 4).size() ==
          Tape::kMoveHot / Tape::kMoveUp - 1);  // a new address at every look
    CHECK(r.targets[1].ats == Tape::kNoise);
    CHECK(r.targets[0].noisy.size() == 1);  // the word itself is noise
  }
  std::uint32_t rest_looks = 0;
  {
    Tape::Options small = o;
    small.max_bytes = 2000;
    Tape seek(small);
    std::vector<std::byte> tape;
    play(seek, 400, tape);
    const lodestar::TapeFound f = seek.found();
    CHECK(f.full);
    CHECK(f.done);
    // At three quarters the tape goes lean: the root, which is no core root, rests, and the tape lasts longer.
    CHECK(f.lean_look > 0);
    CHECK(f.looks < 200);
    rest_looks = f.looks;
    CHECK(tape.size() < 2000 + 4096);
    const Replay r(tape);
    REQUIRE_FALSE(r.bad);
    CHECK(r.ended);
    CHECK(r.why == 1);
    CHECK(r.lean_at == f.lean_look);
    CHECK(r.targets[0].ats == 1);
  }
  {
    // A core root is followed to the tape's end.
    Tape::Options core = o;
    core.max_bytes = 2000;
    core.roots[0].share = Tape::kCoreShare;
    Tape seek(core);
    std::vector<std::byte> tape;
    play(seek, 400, tape);
    const lodestar::TapeFound f = seek.found();
    CHECK(f.full);
    CHECK(f.lean_look > 0);
    CHECK(f.looks < rest_looks);
  }
}

TEST_CASE(
    "in game: the tape keeps its pace by what a reading costs: the core roots at every look, the rest in turn") {
  // A reading that costs half a thousandth of a second, as an ask-first copy does on a real PC: 160 readings pay
  // for a look. The menus' object leads to 400 objects (the core ring), a second static to 20 (the other ring), and
  // the stretch to two.
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200), menus = w.mem.alloc(0x1000);
  const std::uint64_t rest = w.mem.alloc(0x400), manager = w.mem.alloc(0x100);
  std::vector<std::uint64_t> many, few, listed;
  for (int i = 0; i < 400; ++i) {
    many.push_back(w.mem.alloc(0x800));
    w.mem.put<std::uint32_t>(many.back() + 0x10, 1000 + static_cast<std::uint32_t>(i));
    w.mem.put<std::uint64_t>(menus + 0x100 + static_cast<std::uint64_t>(i) * 8, many.back());
  }
  for (int i = 0; i < 20; ++i) {
    few.push_back(w.mem.alloc(0x800));
    w.mem.put<std::uint64_t>(rest + 0x40 + static_cast<std::uint64_t>(i) * 8, few.back());
  }
  for (int i = 0; i < 2; ++i) {
    listed.push_back(w.mem.alloc(0x800));
    w.mem.put<std::uint64_t>(manager + 0x40 + static_cast<std::uint64_t>(i) * 8, listed.back());
  }
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, u"Wanderer");
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  w.mem.put<std::uint64_t>(w.at("st_game_state"), rest);
  w.mem.put<std::uint64_t>(w.at("st_characters"), manager);
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.roots = {{Tape::kStatic, 1010, rva(w.at("st_menus")), 0, 0, 0x1000, 1, 512},
             {Tape::kStatic, 0, rva(w.at("st_game_state")), 0, 0, 0x400, 1, 32},
             {Tape::kStretch, 1006, rva(w.at("st_characters")), 0, 0x40, 0x40, 1, 8}};
  o.first_span = 0;  // from its making, before any mark
  o.last_span = 3;
  o.hot_span = 2;
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{65536, 64u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 10'000'000;
  std::vector<std::byte> tape;
  const auto run = [&](int tenths) {
    for (int i = 0; i < tenths; ++i) {
      now += 100'000;
      reader.begin_tick();
      const std::uint64_t before = seek.found().copies;
      if (seek.due(now)) {
        seek.step(gt, reader, now);
        seek.took((seek.found().copies - before) * 500);
      }
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  run(60);  // the targets are made and read once, each in its turn
  const lodestar::TapeFound built = seek.found();
  CHECK(built.targets == 3 + 400 + 20 + 2);
  CHECK(built.passes >= 2);
  CHECK(built.read_us >= 480);
  CHECK(built.read_us <= 520);
  seek.mark(now);
  run(40);
  w.mem.put<std::uint32_t>(many[333] + 0x10, 4242);  // a change far down the turn
  const std::uint32_t changed_at = seek.found().looks;
  run(40);
  seek.mark(now);  // the span from which all behind the stretch is read at every look
  run(40);
  seek.mark(now);
  run(40);
  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  CHECK(f.cut == 0);
  const Replay r(tape);
  REQUIRE_FALSE(r.bad);
  REQUIRE(r.targets.size() == 425);
  const std::size_t looks = r.look_ms.size();
  CHECK(looks == f.looks);
  // The tape's clock began at its first look, before any mark.
  CHECK(r.look_spans.front() == 0);
  REQUIRE(r.mark_ms.size() == 3);
  CHECK(r.mark_ms[0] >= 5900);
  std::uint64_t readings = 0;
  for (const Replay::Target& t : r.targets) readings += t.read_at.size();
  CHECK(readings == f.readings);
  // The core roots at every look.
  CHECK(r.targets[0].read_at.size() == looks);
  CHECK(r.targets[2].read_at.size() == looks);
  // What stands behind the menus' object in turn: 120 readings a look for 400 targets, so each every fourth look
  // or so, and never left longer.
  for (const std::size_t k : {r.child(0, 0x100 / 8), r.child(0, (0x100 + 333 * 8) / 8), r.child(0, (0x100 + 399 * 8) / 8)}) {
    REQUIRE(k < r.targets.size());
    const std::vector<std::size_t>& at = r.targets[k].read_at;
    REQUIRE(at.size() >= looks / 6);
    CHECK(at.size() <= looks / 3 + 2);
    for (std::size_t i = 1; i < at.size(); ++i) CHECK(at[i] - at[i - 1] <= 5);
  }
  // The change is on the tape within a pass of when it was made.
  const Replay::Target& c = r.targets[r.child(0, (0x100 + 333 * 8) / 8)];
  REQUIRE(c.values.count(0x10 / 4) == 1);
  CHECK(c.values.at(0x10 / 4) == std::vector<std::uint32_t>{1333, 4242});
  CHECK(c.fields[0x10 / 4] == 4242);
  (void)changed_at;
  // The other ring has a quarter of a look's readings: enough here for all of it at every look once it is built.
  const std::size_t few_k = r.child(1, 0x40 / 8);
  REQUIRE(few_k < r.targets.size());
  CHECK(r.targets[few_k].read_at.size() >= looks - 20);
  // Behind the stretch: in turn at first, at every look from the span the round names.
  const std::size_t listed_k = r.child(2, 0);
  REQUIRE(listed_k < r.targets.size());
  const std::vector<std::size_t>& la = r.targets[listed_k].read_at;
  std::size_t hot = 0;
  for (std::size_t i = 0; i < looks; ++i) hot += r.look_spans[i] >= 2 ? 1 : 0;
  std::size_t in_hot = 0;
  for (const std::size_t at : la) in_hot += at >= 1 && r.look_spans[at - 1] >= 2 ? 1 : 0;
  CHECK(hot >= 50);
  CHECK(in_hot == hot);
  CHECK(la.size() < looks);
  CHECK(f.passes >= looks / 5);
  CHECK(f.passes_rest >= looks - 20);
}

TEST_CASE("in game: the name's own field is cut by its place, and a watch is compared over each step") {
  // Invented objects. The sheet is a root itself, as a job file may ask for it: its name's field is 16 units at 0x9C,
  // with two units of an older, longer name behind the end of today's, and a number straight after the field. A
  // world's object has a place at 0x20 and a clock at 0x40 that ticks at every look; a third is never there.
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200), state = w.mem.alloc(0x200);
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(w.at("st_game_state"), state);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  constexpr std::uint32_t kNameAt = 0x9C, kUnits = 16;
  w.mem.put_utf16(sheet + kNameAt, u"Ana");
  w.mem.put<std::uint16_t>(sheet + kNameAt + 5 * 2, u'Q');  // what an older name left
  w.mem.put<std::uint16_t>(sheet + kNameAt + 6 * 2, u'z');
  w.mem.put<std::uint32_t>(sheet + kNameAt + kUnits * 2, 0x00020001u);  // the next field: not the name's
  w.mem.put<std::uint32_t>(sheet + 0x40, 60);
  w.mem.put<std::uint32_t>(state + 0x20, 11);
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = kNameAt;
  o.name_units = kUnits;
  o.roots = {{Tape::kBehind, 1001, rva(w.at("st_save_data")), 0, 0x10, 0x200, 0, 0, Tape::kHotAlways},
             {Tape::kStatic, 1016, rva(w.at("st_game_state")), 0, 0, 0x200, 0, 0, Tape::kHotAlways},
             {Tape::kBehind, 1016, rva(w.at("st_game_state")), 0, 0x100, 0x80, 0, 0, Tape::kHotAlways}};
  o.compare = {0, 1, 2};
  o.late_ms[0] = 2'000;
  o.late_ms[1] = 3'000;  // two seconds and a wait
  o.late_ms[2] = 2'000;
  o.first_span = 0;
  o.last_span = 5;
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 70'000'000;
  std::uint32_t clock = 0;
  std::vector<std::byte> tape;
  const auto run = [&](int tenths) {
    for (int i = 0; i < tenths; ++i) {
      now += 100'000;
      w.mem.put<std::uint32_t>(state + 0x40, ++clock);
      reader.begin_tick();
      if (seek.due(now)) seek.step(gt, reader, now);
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  const auto moved = [&](std::size_t watch, std::uint32_t span) { return ((seek.found().moved[watch] >> span) & 1u) != 0; };
  run(60);  // span 0: the clock becomes noise; nothing else changes
  seek.mark(now);
  CHECK_FALSE(moved(1, 0));
  run(10);
  w.mem.put<std::uint32_t>(state + 0x20, 12);  // span 1: the place changes
  run(10);
  CHECK(moved(1, 1));
  CHECK_FALSE(moved(0, 1));
  seek.mark(now);
  run(10);
  w.mem.put<std::uint32_t>(state + 0x20, 13);  // span 2: changes, and is back at the press
  run(10);
  CHECK(moved(1, 2));
  w.mem.put<std::uint32_t>(state + 0x20, 12);
  run(2);
  CHECK_FALSE(moved(1, 2));
  seek.mark(now);
  run(15);
  CHECK_FALSE(moved(0, 2));
  w.mem.put<std::uint32_t>(sheet + 0x40, 61);  // a second and a half after the press: still that step's
  run(2);
  CHECK(moved(0, 2));
  CHECK(moved(0, 3));
  seek.mark(now);
  run(25);
  w.mem.put<std::uint32_t>(sheet + 0x40, 62);  // two and a half after it, with none allowed: the next step's alone
  run(5);
  CHECK(moved(0, 3));  // (from the change in its own span, which stood at its end)
  CHECK(moved(0, 4));
  CHECK_FALSE(moved(1, 3));
  CHECK_FALSE(moved(1, 4));
  seek.mark(now);
  run(30);
  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  REQUIRE(f.moved.size() == 3);
  CHECK(f.moved[2] == 0);  // an object that is never there: never yes
  // The name: cut at every whole copy of the sheet, and neither it nor what an older one left is on the tape; the
  // number after the field is, whole.
  CHECK(f.name_cuts >= 1);
  CHECK(f.name_hits >= 1);
  CHECK_FALSE(holds16(tape, u"Ana"));
  const auto value = [&](std::uint32_t v) {
    std::array<std::byte, 4> raw{};
    std::memcpy(raw.data(), &v, 4);
    return std::search(tape.begin(), tape.end(), raw.begin(), raw.end()) != tape.end();
  };
  CHECK(value(0x00020001u));
  CHECK_FALSE(value((std::uint32_t{u'z'} << 16) | u'Q'));  // (the two share a word where the field starts at 0x9C)
  CHECK_FALSE(value(std::uint32_t{u'z'}));
  CHECK_FALSE(value(std::uint32_t{u'Q'} << 16));
}

TEST_CASE("in game: the tape is held in memory until the main player's object was read, and begins again there") {
  // The account id's lower half stands alone in the menus' object from the start; the main player's object, with
  // the whole id in it, is made a second and a half after the tape. Nothing reaches the file before the time the
  // round names, so the tape begins again when the id is met and the lower half is on no byte of it.
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200), menus = w.mem.alloc(0x400);
  const std::uint64_t manager = w.mem.alloc(0x100), hero = w.mem.alloc(0x800);
  const std::uint32_t account_low = 0x03C4B5A6u;
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, u"Wanderer");
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  w.mem.put<std::uint64_t>(w.at("st_characters"), manager);
  w.mem.put<std::uint32_t>(menus + 0x108, account_low);
  w.mem.put<std::uint32_t>(menus + 0x10, 7);
  w.mem.put<std::uint64_t>(hero + 0x300, (std::uint64_t{Tape::kAccountPrefix} << 32) | account_low);
  w.mem.put<std::uint32_t>(hero + 0x200, 0xABCD0123u);
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.manager_slot = rva(w.at("st_characters"));
  o.main_player_word = 0x40;
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.roots = {{Tape::kStatic, 1010, rva(w.at("st_menus")), 0, 0, 0x400, 1, 512},
             {Tape::kPlayer, 0, 0, 0, 0, 0x800, 0, 512}};
  o.first_span = 0;
  o.last_span = 2;
  o.hold_us = 5'000'000;
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 20'000'000;
  std::vector<std::byte> tape;
  const auto run = [&](int tenths) {
    for (int i = 0; i < tenths; ++i) {
      now += 100'000;
      reader.begin_tick();
      if (seek.due(now)) seek.step(gt, reader, now);
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  run(15);
  CHECK(seek.found().looks == 15);
  CHECK(seek.found().accounts == 0);
  CHECK(tape.size() <= 8 + 28 + 2 * 36);  // the head at most: both rings have been round, and the tape is held
  w.mem.put<std::uint64_t>(manager + 0x40, hero);
  run(1);
  CHECK(seek.found().first_again);
  CHECK(seek.found().looks == 0);
  seek.mark(now);
  run(20);
  CHECK(tape.size() <= 8 + 28 + 2 * 36);  // 3.6 s: still held
  run(20);
  CHECK(tape.size() > 8 + 28 + 2 * 36);  // 5.6 s, and the player's object was read: handed over
  seek.mark(now);
  run(30);
  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  CHECK(f.accounts == 1);
  CHECK(f.accounts_late == 0);
  CHECK(f.account_look == 1);
  CHECK(f.account_low_hits >= 1);
  CHECK_FALSE(holds(tape, std::as_bytes(std::span<const std::uint32_t, 1>(&account_low, 1))));
  const Replay r(tape);
  REQUIRE_FALSE(r.bad);
  CHECK(r.look_ms.size() == f.looks);
  REQUIRE(r.mark_ms.size() == 2);
  CHECK(r.mark_ms[0] == 1500);  // the tape's clock is not begun again: the mark by the first look of all
  REQUIRE(r.targets.size() == 2);
  CHECK(r.targets[0].fields[0x10 / 4] == 7);
  CHECK(r.targets[0].fields[0x108 / 4] == 0);
  CHECK(r.targets[1].fields[0x200 / 4] == 0xABCD0123u);
  CHECK(r.targets[1].fields[0x300 / 4] == 0);
  CHECK(r.targets[1].fields[0x304 / 4] == 0);

  // Where the player's object never comes, the tape is handed over at four times the time.
  FakeWorld w2;
  w2.world();
  const std::uint64_t save2 = w2.mem.alloc(0x100), sheet2 = w2.mem.alloc(0x200), menus2 = w2.mem.alloc(0x400);
  w2.mem.put<std::uint64_t>(w2.at("st_save_data"), save2);
  w2.mem.put<std::uint64_t>(save2 + 0x10, sheet2);
  w2.mem.put_utf16(sheet2 + 0x9C, u"Wanderer");
  w2.mem.put<std::uint64_t>(w2.at("st_menus"), menus2);
  w2.mem.put<std::uint32_t>(menus2 + 0x10, 7);
  Tape::Options o2 = o;
  o2.image = &w2.sys->image();
  o2.image_base = w2.base;
  o2.image_size = w2.sys->image().size();
  o2.manager_slot = static_cast<std::uint32_t>(w2.at("st_characters") - w2.base);
  o2.save_slot = static_cast<std::uint32_t>(w2.at("st_save_data") - w2.base);
  o2.roots[0].rva = static_cast<std::uint32_t>(w2.at("st_menus") - w2.base);
  o2.hold_us = 1'000'000;
  Tape lone(o2);
  GuardedReader reader2(*w2.sys, ReadBudget{4096, 8u << 20});
  std::size_t got = 0;
  int handed = 0;
  for (int i = 1; i <= 60 && handed == 0; ++i) {
    now += 100'000;
    reader2.begin_tick();
    if (lone.due(now)) lone.step(gt, reader2, now);
    got += lone.drain().size();
    if (got > 8 + 28 + 2 * 36) handed = i;
  }
  CHECK(handed >= 40);
  CHECK(handed <= 42);
}

// ---- The thirtieth round's (Engine's ruling K81, WHY§1146) ----

TEST_CASE("the tape's rule spares a named field and a word that is a pointer, and nothing of the name or the account") {
  std::vector<std::byte> bytes(0x200);
  // A number that reads as ASCII between two more such: the named field is the middle four bytes.
  std::memcpy(bytes.data() + 0x4E, "qwErtyuiopasdf", 14);
  // Four far-eastern units, then a word that holds an address and reads as two more.
  const char16_t east[] = {0x4E00, 0x4E01, 0x4E02, 0x4E03};
  std::memcpy(bytes.data() + 0x100, east, 8);
  const std::uint64_t pointer = 0x0000'0001'4E2A'30C0ull, odd = 0x0000'0001'4E2A'30C4ull, far = 0x0000'0009'4E2A'30C0ull;
  std::memcpy(bytes.data() + 0x108, &pointer, 8);
  // The same again where the word's value is no multiple of 8, and where its region is not known.
  std::memcpy(bytes.data() + 0x140, east, 8);
  std::memcpy(bytes.data() + 0x148, &odd, 8);
  std::memcpy(bytes.data() + 0x180, east, 8);
  std::memcpy(bytes.data() + 0x188, &far, 8);
  // A pointer that the rule leaves alone anyway is never asked about.
  const std::uint64_t plain = 0x0000'0001'0000'1000ull;
  std::memcpy(bytes.data() + 0x1C0, &plain, 8);
  // The name inside a named field, and the account id: neither is spared.
  put16(bytes, 0x20, u"Zed");
  const std::uint64_t id = (std::uint64_t{Tape::kAccountPrefix} << 32) | 0x03C4B5A6u;
  std::memcpy(bytes.data() + 0x30, &id, 8);
  const std::vector<Tape::Keep> keeps = {{0, 0x50, 4}, {0, 0x20, 8}, {0, 0x30, 8}};
  struct Asked {
    std::vector<std::uint64_t> values;
  } asked;
  Tape::Spare spare;
  spare.fields = keeps;
  spare.self = &asked;
  spare.pointer = [](void* self, std::uint64_t value) {
    static_cast<Asked*>(self)->values.push_back(value);
    return (value >> 32) == 1;
  };
  std::vector<Tape::Run> runs;
  Tape::Accounts accounts;
  const std::u16string name = u"Zed";
  const std::vector<std::byte> before = bytes;
  const Tape::Scrubbed s = Tape::scrub(bytes, name, runs, &accounts, &spare);
  // The named field holds its bytes; what stood round it and was text is gone.
  CHECK(std::memcmp(bytes.data() + 0x50, "Erty", 4) == 0);
  CHECK_FALSE(holds8(bytes, "uiopasdf"));
  // The pointer is spared, and told; the far-eastern units before it are not.
  CHECK(std::memcmp(bytes.data() + 0x108, &pointer, 8) == 0);
  CHECK(field(bytes, 0x100) == 0);
  CHECK(field(bytes, 0x104) == 0);
  REQUIRE(spare.words.size() == 1);
  CHECK(spare.words[0] == 0x108 / 8);
  // No multiple of 8: never asked about, and taken out. A region not known: asked about, and taken out.
  CHECK(field(bytes, 0x148) == 0);
  CHECK(field(bytes, 0x188) == 0);
  CHECK(std::find(asked.values.begin(), asked.values.end(), odd) == asked.values.end());
  CHECK(std::find(asked.values.begin(), asked.values.end(), far) != asked.values.end());
  CHECK(std::find(asked.values.begin(), asked.values.end(), plain) == asked.values.end());
  CHECK(std::memcmp(bytes.data() + 0x1C0, &plain, 8) == 0);
  // The name and the account id went first, named field or not.
  CHECK(s.name >= 1);
  CHECK(s.account == 1);
  CHECK_FALSE(holds16(bytes, u"Zed"));
  CHECK(field(bytes, 0x30) == 0);
  CHECK(field(bytes, 0x34) == 0);
  CHECK_FALSE(spare.waits);
  // What the checker does: with the named fields and the spared words zeroed, the rule finds nothing more.
  std::vector<std::byte> again = bytes;
  for (const Tape::Keep& keep : keeps) std::fill_n(again.begin() + keep.offset, keep.size, std::byte{0});
  for (const std::uint16_t w : spare.words) std::fill_n(again.begin() + w * 8, 8, std::byte{0});
  std::vector<Tape::Run> none;
  const Tape::Scrubbed t = Tape::scrub(again, name, none);
  CHECK(t.wide + t.narrow + t.name + t.account + t.account_low == 0);
  // Without anything to spare the rule is what it was: all of it goes.
  std::vector<std::byte> plainly = before;
  (void)Tape::scrub(plainly, name, none, &accounts);
  CHECK(field(plainly, 0x50) == 0);
  CHECK(field(plainly, 0x108) == 0);
}

TEST_CASE("in game: the thirtieth round's tape spares pointers, reads its hot roots whole at every look, follows the "
          "nearest characters and guards its buffers") {
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200);
  // The list is pointed to a little way in, so that the pointer's low unit is not zero wherever the heap put it.
  const std::uint64_t menus = w.mem.alloc(0x400), list = w.mem.alloc(0x1000) + 0x600, listed = w.mem.alloc(0x800);
  const std::uint64_t camera = w.mem.alloc(0x100), view = w.mem.alloc(0x100);
  const std::uint64_t manager = w.mem.alloc(0x100), hero = w.mem.alloc(0x800), hero_holder = w.mem.alloc(0x100);
  const std::uint64_t lead = w.mem.alloc(0x400), behind_lead = w.mem.alloc(0x800);
  const std::u16string name = u"Wanderer";
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, name);
  w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
  w.mem.put<std::uint64_t>(w.at("st_camera"), camera);
  w.mem.put<std::uint64_t>(w.at("st_characters"), manager);
  w.mem.put<std::uint64_t>(w.at("st_hud"), lead);
  w.mem.put<std::uint64_t>(manager + 0x40, hero);
  w.mem.put<std::uint64_t>(hero + 0x30, hero_holder);
  // The menus' object: four far-eastern units, and straight after them the pointer to a list. Under the old rule
  // the pointer went with the run, and the list was never followed.
  const char16_t east[] = {0x4E00, 0x4E01, 0x4E02, 0x4E03};
  for (std::size_t i = 0; i < 4; ++i) w.mem.put<std::uint16_t>(menus + 0x100 + i * 2, east[i]);
  // A run goes out to the zero that ends it: that is in the pointer's upper half.
  w.mem.put<std::uint64_t>(menus + 0x108, list);
  w.mem.put<std::uint32_t>(list + 0x10, 3);
  w.mem.put<std::uint64_t>(list + 0x20, listed);
  w.mem.put<std::uint32_t>(listed + 0x18, 41);
  // A count the layout names, in the middle of bytes that read as ASCII.
  for (std::size_t i = 0; i < 14; ++i) w.mem.put<std::uint8_t>(menus + 0x4E + i, static_cast<std::uint8_t>('a' + i));
  // The view behind the camera's pointer: a number at 0x50.
  w.mem.put<std::uint64_t>(camera + 0x08, view);
  w.mem.put<float>(view + 0x50, 0.75f);
  // A lead static with one object behind it.
  w.mem.put<std::uint64_t>(lead + 0x30, behind_lead);
  w.mem.put<std::uint32_t>(behind_lead + 0x28, 4);
  // Five characters near, each with a holder of parts and a part at the holder's third word.
  struct Chr {
    std::uint64_t at = 0, holder = 0, part = 0;
  };
  std::array<Chr, 10> chrs{};
  for (std::size_t i = 0; i < chrs.size(); ++i) {
    chrs[i] = {w.mem.alloc(0x400), w.mem.alloc(0x100), w.mem.alloc(0x100)};
    w.mem.put<std::uint64_t>(chrs[i].at + 0x30, chrs[i].holder);
    w.mem.put<std::uint64_t>(chrs[i].holder + 3 * 8, chrs[i].part);
    w.mem.put<std::uint32_t>(chrs[i].at + 0x1C4, static_cast<std::uint32_t>(0x100 + i));
    w.mem.put<float>(chrs[i].part + 0x70, static_cast<float>(10 * (i + 1)));
  }
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.manager_slot = rva(w.at("st_characters"));
  o.main_player_word = 0x40;
  o.parts_at = 0x30;
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.name_units = 16;
  const std::uint32_t hot = Tape::kHotAlways;
  o.roots = {{Tape::kStatic, 1010, rva(w.at("st_menus")), 0, 0, 0x400, 2, 8, hot},           // 0
             {Tape::kBehind, 1013, rva(w.at("st_camera")), 0, 0x08, 0x100, 0, 0, hot},       // 1
             {Tape::kStatic, 1020, rva(w.at("st_hud")), 0, 0, 0x400, 1, 4, hot},             // 2
             {Tape::kNearOne, 0, 0, 0, 0, 0x400, 0, 0, hot},                                 // 3
             {Tape::kNearPart, 0, 0, 0, 3, 0x100, 0, 0, hot},                                // 4
             {Tape::kNearOne, 0, 0, 1, 0, 0x400, 0, 0, hot},                                 // 5
             {Tape::kPlayer, 0, 0, 0, 0, 0x800, 0, 0, 0},                                    // 6
             {Tape::kNearOne, 0, 0, 3, 0, 0x400, 0, 0, hot},                                 // 7
             {Tape::kNearOne, 0, 0, 2, 0, 0x400, 0, 0, hot}};                                // 8
  o.keep = {{0, 0x50, 4}, {1, 0x50, 8}, {19, 0, 4}};  // the last names no root: dropped
  o.spare_pointers = true;
  o.pay_always = true;
  o.every_us = 50'000;
  o.look_us = 40'000;
  o.first_span = 1;
  o.last_span = 2;
  struct Clock {
    std::uint64_t now = 0;
  } clock;
  o.clock_self = &clock;
  o.clock = [](void* self) { return static_cast<Clock*>(self)->now += 3; };
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 70'000'000;
  std::vector<std::byte> tape;
  std::uint32_t counter = 0;
  // Two numbers move at every look: one in a field of the view that the layout names, one in the lead's object.
  const auto run = [&](int twentieths, bool moving = true) {
    for (int i = 0; i < twentieths; ++i) {
      now += 50'000;
      if (moving) {
        w.mem.put<std::uint32_t>(behind_lead + 0x40, ++counter);
        w.mem.put<std::uint32_t>(view + 0x54, counter);
      }
      reader.begin_tick();
      if (seek.due(now)) {
        seek.step(gt, reader, now);
        seek.took(900);
      }
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  const auto near_of = [&](std::size_t i, float distance, std::uint8_t flags = 0) {
    Tape::Near n;
    n.handle = 0x0000'0011'0000'0000ull + i + 1;
    n.at = chrs[i].at;
    n.entity = static_cast<std::uint32_t>(7000 + i);
    n.param = static_cast<std::uint32_t>(30000000 + i);
    n.distance = distance;
    n.flags = flags;
    return n;
  };
  seek.mark(now);
  // Told in the list's order, which is not by distance: the third is the nearest, then the first.
  std::vector<Tape::Near> nears = {near_of(0, 4.0f, 1), near_of(1, 9.0f), near_of(2, 1.5f, 1), near_of(3, 30.0f, 2),
                                   near_of(4, 12.0f)};
  seek.nearby(nears);
  run(40);
  const std::uint32_t looks_first = seek.found().looks;
  // The nearest walks off to the fourth place of five: it keeps its slot. Then it is told no more: the slot goes
  // to the nearest that has none.
  nears[2].distance = 11.0f;
  seek.nearby(nears);
  run(20);
  nears.erase(nears.begin() + 2);
  seek.nearby(nears);
  run(20);
  // A sixth comes nearest of all while every slot is held by one of the five: the two nearest always have a slot,
  // and the slot whose character stands furthest gives way.
  nears.push_back(near_of(5, 0.5f, 1));
  seek.nearby(nears);
  run(20);
  // One is summoned: a slot is theirs whatever the distance (package 57), and the one who stands furthest gives way.
  nears.push_back(near_of(6, 40.0f, 4));
  seek.nearby(nears);
  run(20);
  // One that the job names comes, whom the near list leaves out: a slot is theirs too, within 100 m. Not one of the
  // same row further off, nor one whose distance was not read.
  nears.push_back(near_of(7, 60.0f, 8 | 16));
  nears.push_back(near_of(8, -1.0f, 8 | 16));
  nears.push_back(near_of(9, 300.0f, 8 | 16));
  seek.nearby(nears);
  run(20);
  seek.mark(now);
  // (The tape ends two seconds after its last mark: the numbers come to rest before that.)
  run(25);
  run(35, false);

  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  CHECK(f.looks >= 95);
  CHECK(looks_first >= 38);  // twenty looks a second
  CHECK(f.cut == 0);
  CHECK(f.kept_fields == 2);
  CHECK(f.arenas >= 1);
  CHECK(f.spared_words >= 1);
  CHECK(f.guard_tests >= 1);
  CHECK(f.guard_words >= 2 + 7 * 7);
  CHECK(f.guards_broken == 0);
  CHECK(f.copy_us > 0);
  CHECK(f.scrub_us > 0);
  CHECK(f.always_readings > f.looks * 6);
  CHECK(f.slot_changes == 8);  // four filled, one filled again, one given up to the nearest, to the summoned, to the named
  CHECK(f.tape_bytes == tape.size());

  const Replay r(tape);
  REQUIRE_FALSE(r.bad);
  REQUIRE(r.ended);
  REQUIRE(r.roots.size() == 9);
  CHECK(r.roots[0].hot == hot);
  CHECK(r.roots[6].hot == 0);
  REQUIRE(r.keeps.size() == 2);
  CHECK(r.keeps[0].root == 0);
  CHECK(r.keeps[0].offset == 0x50);
  CHECK(r.keeps[1].root == 1);
  REQUIRE_FALSE(r.arenas.empty());
  CHECK(std::find(r.arenas.begin(), r.arenas.end(), static_cast<std::uint16_t>(menus >> 32)) != r.arenas.end());
  // The pointer after the far-eastern units is spared and followed: the list and what it lists are on the tape.
  const Replay::Target& root = r.targets[0];
  CHECK(root.fields[0x100 / 4] == 0);
  const std::uint64_t kept = std::uint64_t{root.fields[0x108 / 4]} | (std::uint64_t{root.fields[0x10C / 4]} << 32);
  CHECK(kept == list);
  REQUIRE(root.spared.size() == 1);
  CHECK(root.spared[0] == 0x108 / 8);
  const std::size_t list_k = r.child(0, 0x108 / 8);
  REQUIRE(list_k < r.targets.size());
  CHECK(r.targets[list_k].fields[0x10 / 4] == 3);
  const std::size_t listed_k = r.child(list_k, 0x20 / 8);
  REQUIRE(listed_k < r.targets.size());
  CHECK(r.targets[listed_k].fields[0x18 / 4] == 41);
  // The named count keeps its bytes; the letters round it are gone.
  std::uint32_t count = 0;
  std::memcpy(&count, "cdef", 4);
  CHECK(root.fields[0x50 / 4] == count);
  CHECK(root.fields[0x54 / 4] == 0);
  CHECK(root.fields[0x58 / 4] == 0);
  // The view behind the camera's pointer, with its number.
  CHECK(r.targets[1].at == view);
  float fov = 0;
  std::memcpy(&fov, &r.targets[1].fields[0x50 / 4], 4);
  CHECK(fov == doctest::Approx(0.75f));
  // A hot root and all behind it are read at every look: the lead's object, whose counter moves at every look.
  const std::size_t behind_k = r.child(2, 0x30 / 8);
  REQUIRE(behind_k < r.targets.size());
  CHECK(r.targets[behind_k].read_at.size() + 2 >= r.look_ms.size());
  CHECK(r.targets[2].read_at.size() == r.look_ms.size());
  CHECK(r.targets[list_k].read_at.size() + 2 >= r.look_ms.size());
  // A number that moves at every look. In a field the layout names it is never noise: every value is on the tape.
  // Elsewhere in a target read at every look it is noise after two dozen changes on end, and from then on one
  // value in ten is written, and the value it comes to rest at.
  const Replay::Target& seen = r.targets[1];
  CHECK(seen.noisy.empty());
  REQUIRE(seen.values.count(0x54 / 4) == 1);
  CHECK(seen.values.at(0x54 / 4).size() + 3 >= counter);
  CHECK(seen.fields[0x54 / 4] == counter);
  const Replay::Target& ticking = r.targets[behind_k];
  REQUIRE(ticking.noisy.size() == 1);
  CHECK(ticking.noisy[0] == 0x40 / 4);
  REQUIRE(ticking.values.count(0x40 / 4) == 1);
  CHECK(ticking.values.at(0x40 / 4).size() >= 24 + 8);
  CHECK(ticking.values.at(0x40 / 4).size() <= 24 + 16);
  CHECK(ticking.fields[0x40 / 4] == counter);
  CHECK(f.noise_sampled >= 8);
  CHECK(f.noise_rested == 1);
  // The near slots: the nearest first (the third told), then the first told; the nearest keeps its slot when it
  // is fourth of five, and gives it up when it is told no more.
  CHECK(r.targets[3].moves == 3);
  CHECK(r.targets[3].at == chrs[5].at);  // the furthest (the only one without a slot before) gave way to the nearest
  CHECK(r.targets[5].at == chrs[0].at);
  CHECK(r.targets[5].moves == 1);
  CHECK(r.targets[7].at == chrs[6].at);  // the summoned, 40 m off, in the place of the furthest
  CHECK(r.targets[7].moves == 2);
  const auto followed = [&](std::size_t i) {
    return std::count_if(r.targets.begin(), r.targets.end(), [&](const Replay::Target& t) { return t.at == chrs[i].at; });
  };
  CHECK(followed(7) == 1);
  CHECK(followed(8) == 0);
  CHECK(followed(9) == 0);
  CHECK_FALSE(r.targets[3].restless);
  CHECK(r.targets[4].at == chrs[5].part);
  float pos = 0;
  std::memcpy(&pos, &r.targets[4].fields[0x70 / 4], 4);
  CHECK(pos == doctest::Approx(60.0f));
  CHECK(r.targets[3].fields[0x1C4 / 4] == 0x105);
  // The near record: all told, with the distance and the bits.
  REQUIRE(r.nears.size() == 6);
  REQUIRE(r.nears[0].size() == 5);
  CHECK(r.nears[0][2].distance == doctest::Approx(1.5f));
  CHECK(r.nears[0][2].flags == 1);
  CHECK(r.nears[0][3].flags == 2);
  CHECK(r.nears[2].size() == 4);
  CHECK(r.nears[3].size() == 5);
  REQUIRE(r.nears[4].size() == 6);
  CHECK(r.nears[4][5].flags == 4);
  REQUIRE(r.nears[5].size() == 9);
  CHECK(r.nears[5][6].flags == 24);
  // No text and no name anywhere.
  CHECK_FALSE(holds8(tape, "ghijklmn"));
  CHECK_FALSE(holds16(tape, u"Wander"));
}

TEST_CASE("in game: the thirty-first round's tape holds the character at hand through the talk, and seats a "
          "character whose distance reads negative first") {
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t manager = w.mem.alloc(0x100), hero = w.mem.alloc(0x800), hero_holder = w.mem.alloc(0x100);
  const std::uint64_t prompt = w.mem.alloc(0x400);
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200);
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, u"Wanderer");
  w.mem.put<std::uint64_t>(w.at("st_characters"), manager);
  w.mem.put<std::uint64_t>(w.at("st_hud"), prompt);
  w.mem.put<std::uint64_t>(manager + 0x40, hero);
  w.mem.put<std::uint64_t>(hero + 0x30, hero_holder);
  struct Chr {
    std::uint64_t at = 0, holder = 0, part = 0;
  };
  std::array<Chr, 4> chrs{};
  for (std::size_t i = 0; i < chrs.size(); ++i) {
    chrs[i] = {w.mem.alloc(0x400), w.mem.alloc(0x100), w.mem.alloc(0x100)};
    w.mem.put<std::uint64_t>(chrs[i].at + 0x30, chrs[i].holder);
    w.mem.put<std::uint64_t>(chrs[i].holder + 3 * 8, chrs[i].part);
    w.mem.put<std::uint32_t>(chrs[i].at + 0x1C4, static_cast<std::uint32_t>(0x200 + i));
    w.mem.put<float>(chrs[i].part + 0x70, static_cast<float>(5 * (i + 1)));
  }
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.manager_slot = rva(w.at("st_characters"));
  o.main_player_word = 0x40;
  o.parts_at = 0x30;
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.name_units = 16;
  o.hand_rva = rva(w.at("st_hud"));
  o.hand_offset = 0x148;
  const std::uint32_t hot = Tape::kHotAlways;
  const std::uint32_t hand = static_cast<std::uint32_t>(Tape::kHandSlot);
  o.roots = {{Tape::kNearOne, 0, 0, hand, 0, 0x400, 0, 0, hot},   // 0: the character at hand
             {Tape::kNearPart, 0, 0, hand, 3, 0x100, 0, 0, hot},  // 1: its part
             {Tape::kNearOne, 0, 0, 0, 0, 0x400, 0, 0, hot},      // 2: the first near slot
             {Tape::kNearOne, 0, 0, 1, 0, 0x400, 0, 0, hot},      // 3: the second
             {Tape::kPlayer, 0, 0, 0, 0, 0x800, 0, 0, 0}};        // 4
  o.spare_pointers = true;
  o.pay_always = true;
  o.every_us = 50'000;
  o.look_us = 40'000;
  o.first_span = 1;
  o.last_span = 2;
  struct Clock {
    std::uint64_t now = 0;
  } clock;
  o.clock_self = &clock;
  o.clock = [](void* self) { return static_cast<Clock*>(self)->now += 3; };
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 70'000'000;
  std::vector<std::byte> tape;
  const auto run = [&](int twentieths) {
    for (int i = 0; i < twentieths; ++i) {
      now += 50'000;
      reader.begin_tick();
      if (seek.due(now)) {
        seek.step(gt, reader, now);
        seek.took(900);
      }
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  const auto near_of = [&](std::size_t i, float distance) {
    Tape::Near n;
    n.handle = 0x0000'0011'0000'0000ull + i + 1;
    n.at = chrs[i].at;
    n.entity = static_cast<std::uint32_t>(7000 + i);
    n.param = static_cast<std::uint32_t>(30000000 + i);
    n.distance = distance;
    return n;
  };
  seek.mark(now);
  // Three near: the second's distance reads -1 (the game's own way with the character at hand), and it is seated
  // first, ahead of the one at 2 m; the third, at 6 m, has the slot after them (no root here asks for it).
  std::vector<Tape::Near> nears = {near_of(0, 2.0f), near_of(1, -1.0f), near_of(2, 6.0f)};
  seek.nearby(nears);
  // No prompt yet: nothing at hand.
  run(10);
  CHECK(seek.found().hand_changes == 0);
  // The prompt is for the fourth character, which the near list does not tell at all.
  w.mem.put<std::uint64_t>(prompt + 0x148, chrs[3].at);
  run(10);
  CHECK(seek.found().hand_changes == 1);
  // The talk: the pointer reads zero, and the character stays at hand.
  w.mem.put<std::uint64_t>(prompt + 0x148, 0);
  w.mem.put<std::uint32_t>(chrs[3].at + 0x1C8, 77);
  run(20);
  CHECK(seek.found().hand_changes == 1);
  CHECK(seek.found().hand_held >= 15);
  // After it the prompt is for another: the slot is theirs.
  w.mem.put<std::uint64_t>(prompt + 0x148, chrs[2].at);
  run(10);
  seek.mark(now);
  run(60);

  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  CHECK(f.hand_changes == 2);
  CHECK(f.hand_drops == 0);
  CHECK(f.guards_broken == 0);
  const Replay r(tape);
  REQUIRE_FALSE(r.bad);
  REQUIRE(r.ended);
  REQUIRE(r.roots.size() == 5);
  // The hand's root was at the fourth character through the talk (the number written then is on the tape), and
  // is at the third at the end; its part moved with it.
  CHECK(r.targets[0].at == chrs[2].at);
  CHECK(r.targets[0].moves == 2);
  REQUIRE(r.targets[0].values.count(0x1C8 / 4) == 1);
  CHECK(r.targets[1].at == chrs[2].part);
  float pos = 0;
  std::memcpy(&pos, &r.targets[1].fields[0x70 / 4], 4);
  CHECK(pos == doctest::Approx(15.0f));
  // The near slots: the one whose distance reads negative first, then the nearest of the others.
  CHECK(r.targets[2].at == chrs[1].at);
  CHECK(r.targets[3].at == chrs[0].at);
  CHECK(f.slot_changes == 3);  // the near slots alone: the hand's changes are counted apart
}

TEST_CASE("in game: in a region whose number reads as text a word is spared only where the tape holds a target on "
          "the page it points into") {
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200);
  const std::u16string name = u"Wanderer";
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, name);
  // Objects in the region 0x41 (the letter A as a unit): a string that ends "..A" and a NUL could be an address
  // there.
  const std::uint64_t root_at = 0x0000'0041'0000'1000ull, unheld = 0x0000'0041'0000'3600ull,
                      held = 0x0000'0041'0000'5000ull;
  w.mem.map(root_at, std::vector<std::byte>(0x400));
  w.mem.map(unheld & ~0xFFFull, std::vector<std::byte>(0x1000));
  w.mem.map(held, std::vector<std::byte>(0x1000));
  w.mem.put<std::uint64_t>(w.at("st_menus"), root_at);
  const char16_t east[] = {0x4E00, 0x4E01, 0x4E02, 0x4E03};
  for (std::size_t i = 0; i < 4; ++i) {
    w.mem.put<std::uint16_t>(root_at + 0x100 + i * 2, east[i]);
    w.mem.put<std::uint16_t>(root_at + 0x300 + i * 2, east[i]);
  }
  w.mem.put<std::uint64_t>(root_at + 0x108, unheld);       // after a run, to a page the tape holds nothing on
  w.mem.put<std::uint64_t>(root_at + 0x200, held);         // a pointer the rule leaves alone: followed, and held
  w.mem.put<std::uint64_t>(root_at + 0x308, held + 0x610); // after a run, into the held object's page
  w.mem.put<std::uint32_t>(held + 0x20, 5);
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.name_units = 16;
  o.roots = {{Tape::kStatic, 1010, rva(w.at("st_menus")), 0, 0, 0x400, 1, 8, Tape::kHotAlways}};
  o.spare_pointers = true;
  o.first_span = 1;
  o.last_span = 2;
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 70'000'000;
  std::vector<std::byte> tape;
  const auto run = [&](int tenths) {
    for (int i = 0; i < tenths; ++i) {
      now += 100'000;
      reader.begin_tick();
      if (seek.due(now)) {
        seek.step(gt, reader, now);
        seek.took(900);
      }
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  seek.mark(now);
  run(30);
  seek.mark(now);
  run(40);
  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  CHECK(f.spared_by_page >= 1);
  CHECK(f.spare_probes == 0);  // nothing is read to ask in such a region
  CHECK(f.spare_waits >= 1);   // the word to the page that is not held is asked about again at each reading
  const Replay r(tape);
  REQUIRE_FALSE(r.bad);
  REQUIRE(r.targets[0].spared.size() == 1);
  CHECK(r.targets[0].spared[0] == 0x308 / 8);
  CHECK(r.targets[0].fields[0x108 / 4] == 0);  // the run went out to the zero unit in the middle of the word
  const std::uint64_t kept = std::uint64_t{r.targets[0].fields[0x308 / 4]} |
                             (std::uint64_t{r.targets[0].fields[0x30C / 4]} << 32);
  CHECK(kept == held + 0x610);
  CHECK(r.child(0, 0x108 / 8) == r.targets.size());  // never followed
  REQUIRE(r.child(0, 0x200 / 8) < r.targets.size());
  CHECK(r.targets[r.child(0, 0x200 / 8)].fields[0x20 / 4] == 5);
}

TEST_CASE("in game: a target that moves is not spared a word that points into the page it held before the move "
          "(the thirty-first round's refusal)") {
  FakeWorld w;
  w.world();
  const auto rva = [&](std::uint64_t at) { return static_cast<std::uint32_t>(at - w.base); };
  const std::uint64_t save = w.mem.alloc(0x100), sheet = w.mem.alloc(0x200);
  const std::u16string name = u"Wanderer";
  w.mem.put<std::uint64_t>(w.at("st_save_data"), save);
  w.mem.put<std::uint64_t>(save + 0x10, sheet);
  w.mem.put_utf16(sheet + 0x9C, name);
  // Two places for one object, on two pages of the region 0x41, and nothing else of the tape's on either page.
  const std::uint64_t first = 0x0000'0041'0000'1000ull, second = 0x0000'0041'0000'9000ull;
  w.mem.map(first, std::vector<std::byte>(0x1000));
  w.mem.map(second, std::vector<std::byte>(0x1000));
  const char16_t east[] = {0x4E00, 0x4E01, 0x4E02, 0x4E03};
  for (const std::uint64_t at : {first, second}) {
    for (std::size_t i = 0; i < 4; ++i) w.mem.put<std::uint16_t>(at + 0x300 + i * 2, east[i]);
    w.mem.put<std::uint32_t>(at + 0x20, 7);
  }
  // In its first place the word after the run points into the object's own page: held, by the object itself.
  w.mem.put<std::uint64_t>(first + 0x308, first + 0x80);
  // In its second place the same word still points into the first page, which the tape holds nothing on by then.
  w.mem.put<std::uint64_t>(second + 0x308, first + 0x80);
  w.mem.put<std::uint64_t>(w.at("st_menus"), first);
  Tape::Options o;
  o.image = &w.sys->image();
  o.image_base = w.base;
  o.image_size = w.sys->image().size();
  o.save_slot = rva(w.at("st_save_data"));
  o.sheet_word = 0x10;
  o.name_at = 0x9C;
  o.name_units = 16;
  o.roots = {{Tape::kStatic, 1010, rva(w.at("st_menus")), 0, 0, 0x400, 0, 0, Tape::kHotAlways}};
  o.spare_pointers = true;
  o.first_span = 1;
  o.last_span = 2;
  Tape seek(o);
  GuardedReader reader(*w.sys, ReadBudget{4096, 8u << 20});
  const auto gt = en::proto::GameThread::issue();
  std::uint64_t now = 70'000'000;
  std::vector<std::byte> tape;
  const auto run = [&](int tenths) {
    for (int i = 0; i < tenths; ++i) {
      now += 100'000;
      reader.begin_tick();
      if (seek.due(now)) {
        seek.step(gt, reader, now);
        seek.took(900);
      }
      const std::vector<std::byte> more = seek.drain();
      tape.insert(tape.end(), more.begin(), more.end());
    }
  };
  seek.mark(now);
  run(20);
  {
    // Where it stands first, the word is spared: the tape's records hold the object on that page.
    const Replay r(tape);
    REQUIRE_FALSE(r.bad);
    REQUIRE(r.targets[0].spared.size() == 1);
    CHECK(r.targets[0].spared[0] == 0x308 / 8);
  }
  w.mem.put<std::uint64_t>(w.at("st_menus"), second);  // the object moves
  run(20);
  seek.mark(now);
  run(40);
  const lodestar::TapeFound f = seek.found();
  CHECK(f.done);
  const Replay r(tape);
  REQUIRE_FALSE(r.bad);
  CHECK(r.targets[0].at == second);
  // Told in the records' own order (the address first, the spared words after), no look of the tape has the word
  // spared at the second place: a reader of the records finds no target held on the first page any more.
  CHECK(r.targets[0].spared.empty());
  CHECK(r.targets[0].fields[0x308 / 4] == 0);  // taken out with the run, as any word that is no pointer by the rule
  CHECK(r.spared_unheld == 0);
  CHECK(r.targets[0].fields[0x20 / 4] == 7);
}
