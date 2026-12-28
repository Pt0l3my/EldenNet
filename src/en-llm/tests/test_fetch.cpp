// The bigger search model's fetch (fetch.hpp) with each real transport and a server on this PC: whole, sent on to
// another address, cut off and gone on with, stopped, and everything that isn't the file that was meant.
#include <doctest.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "en/llm/fetch.hpp"
#include "local_server.hpp"

using namespace en::llm;
using namespace en::llm::test;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

using Make = std::shared_ptr<TransportFactory> (*)();

std::vector<Make> transports() {
  std::vector<Make> list;
#ifdef EN_WITH_CURL
  list.push_back(&make_curl_transport_factory);
#endif
#ifdef _WIN32
  list.push_back(&make_winhttp_transport_factory);
#endif
  return list;
}

const std::string& the_file() {
  static const std::string bytes = [] {
    std::string s(300'000, '\0');
    std::uint32_t n = 7;
    for (char& c : s) c = static_cast<char>((n = n * 1103515245 + 12345) >> 16);
    return s;
  }();
  return bytes;
}

std::string read(const fs::path& path) {
  std::ifstream f(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// A folder of the test's own, empty, and gone afterwards.
struct Folder {
  fs::path path;
  Folder() {
    static std::atomic<int> n{0};
    path = fs::temp_directory_path() / ("en_fetch_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)) + "_" +
                                        std::to_string(++n));
    fs::remove_all(path);
  }
  ~Folder() {
    std::error_code no;
    fs::remove_all(path, no);
  }
};

std::string at(int port, const std::string& path) { return "http://127.0.0.1:" + std::to_string(port) + path; }

FetchAsk ask_for(const std::string& url, const Folder& folder) {
  FetchAsk a;
  a.url = url;
  a.size = the_file().size();
  a.to = folder.path / "search" / "big.model";
  a.right = [](const fs::path& p) { return read(p) == the_file(); };
  a.idle = 1500ms;
  a.pause = 10ms;
  return a;
}

fs::path part_of(const FetchAsk& a) { return fs::path(a.to) += ".part"; }

bool always(std::uint64_t) { return true; }

std::string head(const std::string& status, std::size_t length, const std::string& more = "") {
  return "HTTP/1.1 " + status + "\r\nContent-Length: " + std::to_string(length) + "\r\nConnection: close\r\n" + more +
         "\r\n";
}

// The file as a server that knows ranges gives it, `most` bytes of what was asked for before the line breaks.
bool give(Connection& c, const SeenRequest& r, std::size_t most = std::string::npos) {
  const std::string range = r.header("range");
  const std::size_t from = range.empty() ? 0 : std::stoul(range.substr(6));  // "bytes=N-"
  const std::string rest = the_file().substr(from);
  const std::string all = std::to_string(the_file().size());
  const std::string last = std::to_string(the_file().size() - 1);
  const std::string said = "Content-Range: bytes " + std::to_string(from) + "-" + last + "/" + all + "\r\n";
  c.send(range.empty() ? head("200 OK", rest.size()) : head("206 Partial Content", rest.size(), said));
  c.send(std::string_view(rest).substr(0, most));
  return false;
}

}  // namespace

TEST_CASE("fetch: the file comes whole, from the address the server sends on to, and only the question is sent") {
  for (const Make make : transports()) {
    LocalServer far([](Connection& c, const SeenRequest& r) { return give(c, r); });
    LocalServer near([&](Connection& c, const SeenRequest& r) {
      if (r.target == "/first") return c.send(head("307 Temporary Redirect", 0, "Location: /second\r\n")), false;
      return c.send(head("302 Found", 0, "Location: " + at(far.port(), "/file?signed=1") + "\r\n")), false;
    });
    Folder folder;
    const FetchAsk a = ask_for(at(near.port(), "/first"), folder);
    std::uint64_t last = 0;
    const auto net = make();
    CHECK(fetch_file(a, *net, [&](std::uint64_t n) { return last = n, true; }) == FetchEnd::Here);
    CHECK(read(a.to) == the_file());
    CHECK_FALSE(fs::exists(part_of(a)));
    CHECK(last == the_file().size());
    REQUIRE(near.seen().size() == 2);
    REQUIRE(far.seen().size() == 1);
    const SeenRequest r = far.seen().front();
    CHECK(r.method == "GET");
    CHECK(r.target == "/file?signed=1");
    CHECK(r.body.empty());
    CHECK(r.header("user-agent") == "EldenNet");
    for (const char* name : {"authorization", "cookie", "referer", "range", "from"}) {
      CAPTURE(name);
      CHECK_FALSE(r.has_header(name));
    }
  }
}

TEST_CASE("fetch: a line that breaks is taken up again where it broke, and from the front where the server can't") {
  for (const Make make : transports()) {
    std::atomic<int> n{0};
    LocalServer server([&](Connection& c, const SeenRequest& r) {
      return give(c, r, ++n < 3 ? 90'000 : std::string::npos);
    });
    Folder folder;
    const FetchAsk a = ask_for(at(server.port(), "/f"), folder);
    const auto net = make();
    CHECK(fetch_file(a, *net, always) == FetchEnd::Here);
    CHECK(read(a.to) == the_file());
    const auto seen = server.seen();
    REQUIRE(seen.size() == 3);
    CHECK_FALSE(seen[0].has_header("range"));
    CHECK(seen[1].header("range") == "bytes=90000-");
    CHECK(seen[2].header("range") == "bytes=180000-");

    std::atomic<int> m{0};
    LocalServer plain([&](Connection& c, const SeenRequest&) {
      c.send(head("200 OK", the_file().size()));
      c.send(std::string_view(the_file()).substr(0, ++m < 3 ? 90'000 : std::string::npos));
      return false;
    });
    Folder other;
    const FetchAsk b = ask_for(at(plain.port(), "/f"), other);
    CHECK(fetch_file(b, *net, always) == FetchEnd::Here);
    CHECK(read(b.to) == the_file());
    CHECK(plain.seen().size() == 3);
  }
}

TEST_CASE("fetch: stopped, it keeps what came, and goes on from there the next time") {
  for (const Make make : transports()) {
    Signal enough;
    std::atomic<bool> all{false};
    LocalServer server([&](Connection& c, const SeenRequest& r) {
      if (all) return give(c, r);
      give(c, r, 50'000);
      enough.wait_for(5s);  // the line stays open, and nothing more comes
      return false;
    });
    Folder folder;
    const FetchAsk a = ask_for(at(server.port(), "/f"), folder);
    const auto net = make();
    CHECK(fetch_file(a, *net, [](std::uint64_t n) { return n < 50'000; }) == FetchEnd::Stopped);
    enough.notify();
    CHECK_FALSE(fs::exists(a.to));
    CHECK(read(part_of(a)) == the_file().substr(0, 50'000));
    all = true;
    std::vector<std::uint64_t> told;
    CHECK(fetch_file(a, *net, [&](std::uint64_t n) { return told.push_back(n), true; }) == FetchEnd::Here);
    REQUIRE_FALSE(told.empty());
    CHECK(told.front() == 50'000);
    CHECK(server.seen().back().header("range") == "bytes=50000-");
    CHECK(read(a.to) == the_file());
  }
}

TEST_CASE("fetch: a line on which nothing comes any more is lost, and a server that is never there is told so") {
  for (const Make make : transports()) {
    std::atomic<int> n{0};
    Signal over;
    LocalServer server([&](Connection& c, const SeenRequest& r) {
      if (++n > 1) return give(c, r);
      give(c, r, 1000);
      over.wait_for(5s);
      return false;
    });
    Folder folder;
    FetchAsk a = ask_for(at(server.port(), "/f"), folder);
    a.idle = 300ms;
    const auto net = make();
    CHECK(fetch_file(a, *net, always) == FetchEnd::Here);
    over.notify();
    CHECK(n == 2);
    CHECK(read(a.to) == the_file());

    Folder other;
    FetchAsk b = ask_for(at(unused_port(), "/f"), other);
    b.tries = 2;
    CHECK(fetch_file(b, *net, always) == FetchEnd::NoConnection);
    int asked = 0;
    b.pause = 60s;  // between two tries it stops at once too
    CHECK(fetch_file(b, *net, [&](std::uint64_t) { return ++asked < 5; }) == FetchEnd::Stopped);
  }
}

TEST_CASE("fetch: what isn't the file that was meant is thrown away, and each no of a server has its word") {
  for (const Make make : transports()) {
    const auto net = make();
    std::string other = the_file();
    other[200'000] ^= 1;
    const auto with = [&](const LocalServer::Handler& h, std::string_view stood = {}) {
      LocalServer server(h);
      Folder folder;
      FetchAsk a = ask_for(at(server.port(), "/f"), folder);
      a.tries = 2;
      if (!stood.empty()) {
        fs::create_directories(a.to.parent_path());
        std::ofstream(part_of(a), std::ios::binary) << stood;
      }
      const FetchEnd end = fetch_file(a, *net, always);
      CHECK(fs::exists(a.to) == (end == FetchEnd::Here));
      if (end == FetchEnd::NotIt) CHECK_FALSE(fs::exists(part_of(a)));
      if (end == FetchEnd::Here) CHECK(read(a.to) == the_file());
      return end;
    };
    const auto say = [](std::string answer) {
      return [answer](Connection& c, const SeenRequest&) { return c.send(answer), false; };
    };
    CHECK(with(say(head("200 OK", other.size()) + other)) == FetchEnd::NotIt);
    CHECK(with(say(head("200 OK", other.size() + 1) + other + "x")) == FetchEnd::NotIt);
    CHECK(with(say(head("200 OK", 4) + "none")) == FetchEnd::NoConnection);  // too short, and again
    CHECK(with(say(head("404 Not Found", 4) + "none")) == FetchEnd::Refused);
    CHECK(with(say(head("401 Unauthorized", 0))) == FetchEnd::Refused);
    CHECK(with(say(head("429 Too Many Requests", 4) + "wait")) == FetchEnd::Busy);
    CHECK(with(say(head("503 Service Unavailable", 0))) == FetchEnd::Busy);
    CHECK(with(say(head("302 Found", 0))) == FetchEnd::Refused);  // to nowhere
    CHECK(with(say(head("302 Found", 0, "Location: http://example.invalid/f\r\n"))) == FetchEnd::Refused);
    CHECK(with(say(head("302 Found", 0, "Location: /f\r\n"))) == FetchEnd::Refused);  // round and round
    // A part that stands there: of another file, longer than the file, and one the server won't go on with.
    const auto whole = [](Connection& c, const SeenRequest& r) { return give(c, r); };
    CHECK(with(whole, std::string(1000, 'x')) == FetchEnd::NotIt);
    CHECK(with(whole, std::string(the_file().size() + 5, 'x')) == FetchEnd::Here);
    CHECK(with(whole, the_file()) == FetchEnd::Here);
    const auto from_front = [](Connection& c, const SeenRequest& r) {
      if (r.has_header("range")) return c.send(head("416 Range Not Satisfiable", 0)), false;
      return give(c, r);
    };
    CHECK(with(from_front, the_file().substr(0, 1000)) == FetchEnd::Here);
    const auto other_range = [](Connection& c, const SeenRequest& r) {
      if (!r.has_header("range")) return give(c, r);
      return c.send(head("206 Partial Content", 4, "Content-Range: bytes 0-3/4\r\n") + "none"), false;
    };
    CHECK(with(other_range, the_file().substr(0, 1000)) == FetchEnd::Here);
  }
}

TEST_CASE("fetch: a disk that can't take it") {
  for (const Make make : transports()) {
    LocalServer server([](Connection& c, const SeenRequest& r) { return give(c, r); });
    Folder folder;
    fs::create_directories(folder.path);
    std::ofstream(folder.path / "search") << "a file where the folder ought to be";
    const auto net = make();
    CHECK(fetch_file(ask_for(at(server.port(), "/f"), folder), *net, always) == FetchEnd::NoRoom);
    FetchAsk huge = ask_for(at(server.port(), "/f"), folder);
    huge.to = folder.path / "big.model";
    huge.size = std::uint64_t{1} << 60;
    CHECK(fetch_file(huge, *net, always) == FetchEnd::NoRoom);
    CHECK(server.seen().empty());
  }
}

TEST_CASE("fetch: where a server may send us on to") {
  CHECK(sent_on("https://a.example/x/y", "https://b.example/z?k=1") == "https://b.example/z?k=1");
  CHECK(sent_on("https://a.example/x/y", "/z") == "https://a.example/z");
  CHECK(sent_on("https://a.example", "/z") == "https://a.example/z");
  CHECK(sent_on("http://127.0.0.1:81/x", "http://localhost:82/y") == "http://localhost:82/y");
  CHECK(sent_on("http://127.0.0.1:81/x", "https://b.example/") == "https://b.example/");
  for (const char* no : {"", "http://b.example/z", "http://127.0.0.1/z", "//b.example/z", "z", "ftp://b.example/z",
                         "file:///etc/hosts", "HTTP://b.example"}) {
    CAPTURE(no);
    CHECK(sent_on("https://a.example/x", no).empty());
  }
  CHECK(sent_on("http://127.0.0.1:81/x", "http://127.0.0.1.b.example/").empty());
  CHECK(sent_on("http://127.0.0.1:81/x", "http://localhost@b.example/").empty());
  CHECK(sent_on("https://a.example/x", "https://b.example/" + std::string(9000, 'a')).empty());
}
