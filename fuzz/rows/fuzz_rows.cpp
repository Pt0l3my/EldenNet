// en_fuzz_rows: the order in which a person's own list is read (the shell's rows_read.hpp), between the game's thread,
// which reads flags, and the devkit's reader, a process that may answer late, twice, never, or with nonsense. The input
// is a run of doings, a byte each and what that one takes. A finding, besides an exception and any sanitizer report:
// entries told of somebody who isn't wanted, or that were not in the newest answer; goods behind an entry that isn't
// told; more questions than are allowed; one that says other flags than were read; a word that our log would black out;
// a reading that neither ends nor is given up.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/shell/logline.hpp"
#include "en/shell/rows_read.hpp"

namespace {

using namespace en;
using namespace en::shell;
using proto::TalkAsk;
using proto::TalkTold;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

struct In {
  const std::uint8_t* at;
  std::size_t left;
  std::uint32_t byte() {
    if (left == 0) return 0;
    --left;
    return *at++;
  }
};

class Person {
 public:
  void run(In in) {
    while (in.left != 0) {
      doing(in);
      look();
    }
    // Left to itself, whatever was asked is given up in time.
    for (int i = 0; i < 4; ++i) {
      now_ += kTalkReadMs + 1;
      r_.tick(now_);
      look();
    }
    if (whom_ && waits_ && now_ - asked_ms_ > 3 * kTalkReadMs) fail("a question that nobody gives up");
  }

 private:
  void doing(In& in) {
    switch (in.byte() % 8) {
      case 0: {
        const std::uint32_t who = in.byte() % 12;
        std::optional<proto::ChrHandle> body;
        if (who != 0) body = proto::ChrHandle{who};
        const TalkWhose whose{who, 7, who / 2};
        if (body != whom_) {
          held_.clear();
          shops_.clear();
          waits_ = false;
          asks_.clear();
        }
        whom_ = body;
        r_.want(body, whose, now_);
        break;
      }
      case 1:
      case 2: {  // the game's thread answers the oldest ask, or something of its own
        TalkTold t;
        const std::uint32_t how = in.byte();
        if (!asks_.empty()) {
          t.ref = asks_.front().ref;
          asks_.erase(asks_.begin());
        }
        if (how % 16 == 0) t.ref = how;
        t.got = how % 16 == 1 ? TalkTold::Got::Unread : TalkTold::Got::Read;
        t.set = in.byte() * 0x01010101u;
        r_.told(t, now_);
        break;
      }
      case 3:
      case 4: {
        const std::uint32_t how = in.byte();
        const std::uint32_t ref = how % 16 == 0 ? how : question_.ref;
        const bool newest = waits_ && ref == question_.ref;
        std::optional<RowsFound> f;
        if (how % 16 != 1) f = answer(in);
        if (newest) {
          waits_ = false;
          coming_ = f ? f->rows : std::vector<core::TalkRow>{};
          shops_ = f ? f->shops : std::vector<ShopRows>{};
        }
        r_.found(ref, std::move(f), now_);
        break;
      }
      default:
        now_ += in.byte() * 50;
        r_.tick(now_);
        break;
    }
  }

  static RowsFound answer(In& in) {
    RowsFound f;
    f.lists = in.byte();
    f.all = in.byte();
    f.mute = in.byte();
    for (std::uint32_t n = in.byte() % 12; n != 0; --n) {
      core::TalkRow row;
      row.entry = in.byte();
      row.words = std::string(in.byte(), 'w');
      row.leads = static_cast<core::TalkRow::Leads>(in.byte() % 5);
      if (row.leads == core::TalkRow::Leads::Shop) f.shops.push_back({row.entry, in.byte(), in.byte()});
      f.rows.push_back(std::move(row));
    }
    for (std::uint32_t n = in.byte() % 40; n != 0; --n) f.asks.push_back(in.byte() * 0x01000193u);
    for (std::uint32_t n = in.byte(); n != 0; --n) f.needs.push_back(in.byte() * 257 + n % 3);
    f.more = in.byte() % 2 != 0;
    return f;
  }

  void look() {
    while (const auto a = r_.ask()) {
      if (!whom_ || a->ids.empty() || (a->ref & kRowsRefs) == 0) fail("flags asked for nobody, or none");
      asks_.push_back(*a);
      asked_ms_ = now_;
    }
    if (const auto q = r_.question()) {
      if (!whom_ || (q->ref & kRowsRefs) == 0) fail("a question about nobody");
      if (r_.question()) fail("a question given out twice");
      question_ = *q;
      waits_ = true;
      asked_ms_ = now_;
    }
    if (const auto rows = r_.rows()) {
      if (!whom_ || rows->rows.body != *whom_) fail("entries of somebody who isn't wanted");
      if (!rows->rows.rows.empty() && rows->rows.rows != coming_) fail("entries that were not in the newest answer");
      held_ = rows->rows.rows;
    }
    for (int entry = 0; entry < 256; ++entry) {
      const auto goods = r_.shop_of(entry);
      if (!goods) continue;
      const bool told = std::ranges::any_of(held_, [&](const core::TalkRow& t) {
        return t.entry == entry && t.leads == core::TalkRow::Leads::Shop;
      });
      if (!told) fail("goods behind an entry that isn't told");
    }
    for (const RowsReading::Note& n : r_.notes()) {
      if (n.questions > kRowsQuestions) fail("more questions than are allowed");
      if (!is_word(n.what) || (!n.asks.empty() && !is_word(n.asks))) fail("a word that our log would black out");
      if (n.what != "known") waits_ = false;
    }
  }

  RowsReading r_;
  std::optional<proto::ChrHandle> whom_;
  RowsQuestion question_;
  bool waits_ = false;
  std::uint64_t now_ = 1'000, asked_ms_ = 0;
  std::vector<TalkAsk> asks_;
  std::vector<core::TalkRow> coming_, held_;
  std::vector<ShopRows> shops_;
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  Person{}.run(In{data, size});
  return 0;
}
