#include "en/llm/fetch.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <optional>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace en::llm {
namespace {

using std::chrono::milliseconds;
using std::chrono::steady_clock;
namespace fs = std::filesystem;

constexpr milliseconds kLook{200};                         // how often the caller is asked whether to go on
constexpr int kHopsMax = 5;                                // from one address to the next
constexpr std::uint64_t kRoomLeft = 64 * 1024 * 1024;      // what the disk keeps free beside the file
constexpr std::string_view kHere[] = {"http://127.0.0.1", "http://localhost", "http://[::1]"};

// A server on this PC: the address goes on with its port, or its path.
bool on_this_pc(std::string_view url) {
  return std::any_of(std::begin(kHere), std::end(kHere), [&](std::string_view h) {
    return url.starts_with(h) && (url.size() == h.size() || url[h.size()] == ':' || url[h.size()] == '/');
  });
}

bool safe(std::string_view from, std::string_view url) {
  return url.starts_with("https://") || (on_this_pc(from) && on_this_pc(url));
}

std::string_view header(const std::vector<HttpHeader>& headers, std::string_view name) {
  for (const HttpHeader& h : headers) {
    if (h.name == name) return h.value;
  }
  return {};
}

// "bytes 100-199/200": it begins at 100, of 200 in all.
struct Range {
  std::uint64_t from = 0, all = 0;
};
std::optional<Range> range_of(std::string_view s) {
  constexpr std::string_view kBytes = "bytes ";
  const std::size_t dash = s.find('-'), slash = s.find('/');
  if (!s.starts_with(kBytes) || dash == s.npos || slash == s.npos || slash < dash) return std::nullopt;
  const auto number = [](std::string_view n) -> std::optional<std::uint64_t> {
    std::uint64_t out = 0;
    const auto [end, wrong] = std::from_chars(n.data(), n.data() + n.size(), out);
    if (wrong != std::errc() || end != n.data() + n.size()) return std::nullopt;
    return out;
  };
  const auto from = number(s.substr(kBytes.size(), dash - kBytes.size()));
  const auto all = number(s.substr(slash + 1));
  if (!from || !all) return std::nullopt;
  return Range{*from, *all};
}

std::uint64_t size_at(const fs::path& path) {
  std::error_code no;
  const auto n = fs::file_size(path, no);
  return no ? 0 : static_cast<std::uint64_t>(n);
}

// How one question to the server ended.
enum class Asked { Whole, Lost, Again, Stopped, Busy, Refused, NotIt, NoRoom };

class Fetch {
 public:
  Fetch(const FetchAsk& ask, TransportFactory& net, const std::function<bool(std::uint64_t)>& go_on)
      : ask_(ask), net_(net), go_on_(go_on), part_(ask.to) {
    part_ += ".part";
  }

  FetchEnd run() {
    std::error_code no;
    fs::create_directories(ask_.to.parent_path(), no);
    if (!fs::is_directory(ask_.to.parent_path(), no)) return FetchEnd::NoRoom;
    if (size_at(part_) > ask_.size) fs::remove(part_, no);
    const fs::space_info room = fs::space(ask_.to.parent_path(), no);
    if (!no && room.available < ask_.size - size_at(part_) + kRoomLeft) return FetchEnd::NoRoom;
    int lost = 0;
    bool again = false;
    while (size_at(part_) < ask_.size) {
      const std::uint64_t before = size_at(part_);
      switch (question(before)) {
        case Asked::Whole: break;
        case Asked::Stopped: return FetchEnd::Stopped;
        case Asked::Busy: return FetchEnd::Busy;
        case Asked::Refused: return FetchEnd::Refused;
        case Asked::NoRoom: return FetchEnd::NoRoom;
        case Asked::NotIt: return away();
        case Asked::Again:  // it doesn't go on where the part ends: from the front, once
          fs::remove(part_, no);
          if (std::exchange(again, true)) return FetchEnd::Refused;
          break;
        case Asked::Lost:
          if (size_at(part_) > before) lost = 0;
          if (++lost >= ask_.tries) return FetchEnd::NoConnection;
          if (!rest(ask_.pause * (1 << std::min(lost - 1, 4)))) return FetchEnd::Stopped;
          break;
      }
    }
    if (!go_on_(ask_.size)) return FetchEnd::Stopped;
    if (!ask_.right(part_)) return away();
    fs::rename(part_, ask_.to, no);
    return no ? FetchEnd::NoRoom : FetchEnd::Here;
  }

 private:
  FetchEnd away() const {
    std::error_code no;
    fs::remove(part_, no);
    return FetchEnd::NotIt;
  }

  // Waits, unless the caller stops it.
  bool rest(milliseconds time) const {
    for (const auto end = steady_clock::now() + time; steady_clock::now() < end;) {
      if (!go_on_(size_at(part_))) return false;
      std::this_thread::sleep_for(std::min(kLook, time));
    }
    return true;
  }

  // Asks for what is missing from `from` on, wherever the server sends us, and writes it behind the part.
  Asked question(std::uint64_t from) {
    const std::unique_ptr<Transport> line = net_.open();
    if (!line) return Asked::Lost;
    std::string url = ask_.url;
    if (!safe(ask_.url, url)) return Asked::Refused;
    for (int hop = 0; hop <= kHopsMax; ++hop) {
      HttpRequest r;
      r.method = "GET";
      r.url = url;
      r.headers = {{"User-Agent", "EldenNet"}, {"Accept-Encoding", "identity"}};
      if (from > 0) r.headers.push_back({"Range", "bytes=" + std::to_string(from) + "-"});
      std::string next;
      const Asked a = answer(*line, line->start(r), from, url, next);
      if (next.empty()) return a;
      url = std::move(next);
    }
    return Asked::Refused;
  }

  // One exchange to its end. `next`: where it sends us on to instead.
  Asked answer(Transport& line, int exchange, std::uint64_t from, const std::string& url, std::string& next) {
    std::ofstream out;
    std::uint64_t there = from;
    auto heard = steady_clock::now();
    const auto end = [&](Asked how) {
      line.cancel(exchange);
      return how;
    };
    for (std::vector<TransportEvent> events;; events.clear()) {
      if (!go_on_(there)) return end(Asked::Stopped);
      line.wait(std::min(kLook, ask_.idle), events);
      for (const TransportEvent& e : events) {
        if (e.exchange != exchange) continue;
        heard = steady_clock::now();
        switch (e.kind) {
          case TransportEventKind::Head:
            if (e.status >= 300 && e.status < 400) {
              next = sent_on(url, std::string(header(e.headers, "location")));
              return end(Asked::Refused);  // unless there is a next address
            }
            if (e.status == 429 || e.status >= 500) return end(Asked::Busy);
            if (e.status == 416) return end(Asked::Again);
            if (e.status == 206) {
              const auto r = range_of(header(e.headers, "content-range"));
              if (!r || r->from != from || r->all != ask_.size) return end(Asked::Again);
            } else if (e.status == 200) {
              there = 0;  // all of it, whatever was asked for
            } else {
              return end(Asked::Refused);
            }
            out.open(part_, std::ios::binary | (there == 0 ? std::ios::trunc : std::ios::app));
            if (!out) return end(Asked::NoRoom);
            break;
          case TransportEventKind::Data:
            if (e.data.size() > ask_.size - there) return end(Asked::NotIt);
            if (!out.write(e.data.data(), static_cast<std::streamsize>(e.data.size()))) return end(Asked::NoRoom);
            there += e.data.size();
            break;
          case TransportEventKind::Done:
          case TransportEventKind::Failed:
            if (out.is_open()) {
              out.close();
              if (!out) return Asked::NoRoom;
            }
            return there == ask_.size ? Asked::Whole : Asked::Lost;
        }
      }
      if (steady_clock::now() - heard > ask_.idle) return end(Asked::Lost);
    }
  }

  const FetchAsk& ask_;
  TransportFactory& net_;
  const std::function<bool(std::uint64_t)>& go_on_;
  fs::path part_;
};

}  // namespace

std::string sent_on(const std::string& from, const std::string& location) {
  if (location.empty() || location.size() > 8192) return {};
  std::string to = location;
  if (location.starts_with("//")) return {};
  if (location.front() == '/') {
    const std::size_t host = from.find("://");
    if (host == from.npos) return {};
    to = from.substr(0, from.find('/', host + 3)) + location;
  }
  return safe(from, to) ? to : std::string();
}

FetchEnd fetch_file(const FetchAsk& ask, TransportFactory& net, const std::function<bool(std::uint64_t)>& go_on) {
  return Fetch(ask, net, go_on).run();
}

}  // namespace en::llm
