// The bigger search model as the player's choice (en/shell/search_model.hpp; O284, proposal 0023 R7): what a press
// begins, what a start doesn't, and what the page is told; with the tests' own tiny net in the place of the 137 MB.
#include <doctest.h>

#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "en/core/sum.hpp"
#include "en/shell/search_model.hpp"

using namespace en::shell;
namespace fs = std::filesystem;
namespace ov = en::overlay;
using State = ov::SearchFacts::State;
using Trouble = ov::SearchFacts::Trouble;
using en::llm::FetchEnd;

namespace {

std::string bytes_of(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

// A server that has one file, and as many answers of another kind first as `first` holds.
struct Shop : en::llm::TransportFactory {
  std::string file;
  std::deque<int> first;
  std::vector<std::string> asked;

  struct Line : en::llm::Transport {
    explicit Line(Shop& s) : shop(s) {}
    int start(const en::llm::HttpRequest& r) override {
      std::size_t from = 0;
      for (const auto& h : r.headers) {
        if (h.name == "Range") from = std::stoul(h.value.substr(6));
      }
      shop.asked.push_back(r.url);
      ++id;
      int status = from == 0 ? 200 : 206;
      if (!shop.first.empty()) status = shop.first.front(), shop.first.pop_front();
      en::llm::TransportEvent head{id, en::llm::TransportEventKind::Head, status, {}, {}, {}};
      if (status == 206) {
        head.headers.push_back({"content-range", "bytes " + std::to_string(from) + "-" +
                                                     std::to_string(shop.file.size() - 1) + "/" +
                                                     std::to_string(shop.file.size())});
      }
      events.push_back(head);
      if (status < 300) {
        for (std::size_t at = from; at < shop.file.size(); at += 1000) {
          events.push_back({id, en::llm::TransportEventKind::Data, 0, {}, shop.file.substr(at, 1000), {}});
        }
      }
      events.push_back({id, en::llm::TransportEventKind::Done, 0, {}, {}, {}});
      return id;
    }
    void cancel(int) override { events.clear(); }
    void wait(std::chrono::milliseconds, std::vector<en::llm::TransportEvent>& out) override {
      if (events.empty()) return;
      out.push_back(events.front());
      events.pop_front();
    }
    Shop& shop;
    int id = 0;
    std::deque<en::llm::TransportEvent> events;
  };
  std::unique_ptr<en::llm::Transport> open() override { return std::make_unique<Line>(*this); }
};

struct Place {
  Place() : folder(fs::temp_directory_path() / ("en-search-" + std::to_string(reinterpret_cast<std::uintptr_t>(this)))) {
    shop.file = bytes_of(fs::path(EN_RECALL_FIXTURES) / "tiny-modern.model");
    en::core::Sum sum;
    sum.add(shop.file);
    model = {"https://models.example.com/tiny", shop.file.size(), sum.hex(), "tiny.gguf"};
    fs::remove_all(folder);
  }
  ~Place() {
    std::error_code no;
    fs::remove_all(folder, no);
  }
  // Every job there is to do, one after the other, as the DLL's thread does them.
  void work(SearchModel& m) {
    while (const auto w = m.next()) {
      m.ended(do_search_job(*w, model, folder, &shop, [&](std::uint64_t have) {
        m.told(have);
        seen.push_back(m.facts().state);
        return !m.stopping() && !(stop_at != 0 && have >= stop_at);
      }));
    }
  }
  SearchModel begun(bool picked) {
    SearchModel m;
    m.begin(model, SearchModel::on_disk(model, folder), picked);
    return m;
  }
  fs::path folder;
  Shop shop;
  PublishedModel model;
  std::vector<State> seen;
  std::uint64_t stop_at = 0;
};

std::string state_of(const SearchModel& m, int row) {
  return ov::search_model_body(m.facts())["rows"][static_cast<std::size_t>(row)]["state"].get<std::string>();
}

}  // namespace

TEST_CASE("the bigger model's address, size and sum are pinned") {
  const PublishedModel& m = bigger_model();
  CHECK(m.url.starts_with("https://huggingface.co/"));
  CHECK(m.url.find("/resolve/main/") == std::string::npos);  // one revision, never whatever is newest
  CHECK(m.size == 137'000'384);
  CHECK(m.sum.size() == 64);
}

TEST_CASE("where EldenNet's own model is missing, its row says so, and what finds memories then") {
  ov::SearchFacts f;
  f.own = false;
  auto own = ov::search_model_body(f)["rows"][0];
  CHECK(own["mark"] == "Not here");
  CHECK(own["state"].get<std::string>().find("by their words alone") != std::string::npos);
  f.picked = true;
  f.state = State::Here;  // the bigger one serves
  own = ov::search_model_body(f)["rows"][0];
  CHECK(own["mark"] == "Not here");
  CHECK(own["state"].get<std::string>().find("by their words alone") == std::string::npos);
  f.own = true;
  CHECK_FALSE(ov::search_model_body(f)["rows"][0].contains("mark"));
}

TEST_CASE("picking it fetches it, checks it and has it serve; picking the small one again leaves the file") {
  Place p;
  SearchModel m = p.begun(false);
  p.work(m);
  CHECK(p.shop.asked.empty());
  CHECK(m.facts().state == State::Away);
  CHECK(state_of(m, 0) == "In use");
  CHECK_FALSE(ov::search_model_body(m.facts())["rows"][1].contains("fetch"));  // it is picked, not fetched

  m.pick(true);
  CHECK(m.facts().state == State::Fetching);
  CHECK(m.serving() == nullptr);
  p.work(m);
  CHECK(p.shop.asked == std::vector<std::string>{p.model.url});
  CHECK(std::count(p.seen.begin(), p.seen.end(), State::Fetching) > 2);
  CHECK(p.seen.back() == State::Checking);
  CHECK(m.facts().state == State::Here);
  REQUIRE(m.serving() != nullptr);
  CHECK(m.serving()->name() == "tiny");
  CHECK(state_of(m, 0) == "Not in use");
  CHECK(state_of(m, 1) == "In use");

  m.pick(false);
  p.work(m);
  CHECK(m.serving() == nullptr);
  CHECK(state_of(m, 1) == "On this PC, not in use");
  CHECK(fs::exists(p.folder / "tiny.gguf"));
  m.pick(true);  // it is here: nothing is asked of anybody
  p.work(m);
  CHECK(m.serving() != nullptr);
  CHECK(p.shop.asked.size() == 1);

  m.pick(false);
  m.ask(ov::SearchAsk::Remove);
  p.work(m);
  CHECK(m.facts().state == State::Away);
  CHECK(fs::is_empty(p.folder));
}

TEST_CASE("a start with it picked opens what is here, and fetches nothing") {
  Place p;
  SearchModel m = p.begun(true);
  p.work(m);
  CHECK(p.shop.asked.empty());
  CHECK(m.facts().state == State::Away);
  CHECK(m.serving() == nullptr);
  CHECK(ov::search_model_body(m.facts())["rows"][1].contains("fetch"));
  m.ask(ov::SearchAsk::Fetch);
  p.work(m);
  CHECK(m.serving() != nullptr);
  SearchModel next = p.begun(true);
  p.work(next);
  CHECK(next.serving() != nullptr);
  CHECK(p.shop.asked.size() == 1);
}

TEST_CASE("a fetch that is stopped keeps what came, and the next press goes on with it") {
  Place p;
  SearchModel m = p.begun(false);
  p.stop_at = 5000;
  m.pick(true);
  p.work(m);
  CHECK(m.facts().trouble == Trouble::Stopped);
  CHECK(m.facts().have >= 5000);
  CHECK(m.facts().have < p.model.size);
  const std::uint64_t had = m.facts().have;
  SearchModel next = p.begun(true);  // the game was closed meanwhile
  CHECK(next.facts().have == had);
  p.stop_at = 0;
  next.ask(ov::SearchAsk::Fetch);
  p.work(next);
  CHECK(next.serving() != nullptr);
  CHECK(bytes_of(p.folder / "tiny.gguf") == p.shop.file);
}

TEST_CASE("Stop, and the small one picked, end a fetch that runs") {
  Place p;
  SearchModel m = p.begun(false);
  m.pick(true);
  REQUIRE(m.next() == SearchWork::Fetch);
  CHECK(m.next() == std::nullopt);  // one at a time
  CHECK_FALSE(m.stopping());
  m.ask(ov::SearchAsk::Stop);
  CHECK(m.stopping());
  SearchEnd end;
  end.work = SearchWork::Fetch;
  end.fetch = FetchEnd::Stopped;
  m.ended(end);
  CHECK(m.next() == std::nullopt);
  m.ask(ov::SearchAsk::Fetch);
  REQUIRE(m.next() == SearchWork::Fetch);
  m.pick(false);
  CHECK(m.stopping());
  m.pick(true);  // and back before it had stopped: it is begun again
  m.ended(end);
  CHECK(m.next() == SearchWork::Fetch);
  CHECK_FALSE(m.stopping());
}

TEST_CASE("what goes wrong is said, and the small one serves") {
  struct Case {
    int answer;
    Trouble trouble;
    const char* words;
  };
  for (const Case& c : {Case{429, Trouble::Busy, "too much to do"}, Case{404, Trouble::Refused, "any more"}}) {
    Place p;
    p.shop.first = {c.answer};
    SearchModel m = p.begun(false);
    m.pick(true);
    p.work(m);
    CHECK(m.facts().trouble == c.trouble);
    CHECK(state_of(m, 1).find(c.words) != std::string::npos);
    CHECK(state_of(m, 0) == "In use");
    CHECK(m.serving() == nullptr);
    m.ask(ov::SearchAsk::Fetch);
    p.work(m);
    CHECK(m.serving() != nullptr);
  }
  Place p;  // another file of the same size
  p.shop.file[p.shop.file.size() / 2] ^= 1;
  SearchModel m = p.begun(false);
  m.pick(true);
  p.work(m);
  CHECK(m.facts().trouble == Trouble::NotIt);
  CHECK(fs::is_empty(p.folder));
}

TEST_CASE("a file that has gone bad on the disk is said, and fetched anew at a press") {
  Place p;
  fs::create_directories(p.folder);
  std::ofstream(p.folder / "tiny.gguf", std::ios::binary) << std::string(p.shop.file.size(), 'x');
  SearchModel m = p.begun(true);
  p.work(m);
  CHECK(m.facts().trouble == Trouble::Unread);
  CHECK(p.shop.asked.empty());
  m.ask(ov::SearchAsk::Fetch);
  p.work(m);
  CHECK(m.serving() != nullptr);
}
