#pragma once
// The bigger search model as the player's choice (O284; proposal 0023 R7): whether they picked it, its file, and the
// fetch that their press begins. Until it is here, and whenever it can't be used, EldenNet's own small one serves.
//
// - **Fetched at a press alone:** when it is picked on the page, or by Fetch there. Never by itself: a start with it
//   picked and its file away says so on the page, no more.
// - **One file, one address, one sum** (bigger_model). Whatever else comes from there is thrown away.
// - **The work** (the fetch, the sum, the opening) is one job at a time, on a thread of the caller's: `do_search_job`.
//   What it says comes back through `told` and `ended`.
// - No path and no address goes into a log or onto the page: the page names the site alone.
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "en/llm/fetch.hpp"
#include "en/overlay/search_model.hpp"
#include "en/recall/model.hpp"

namespace en::shell {

struct PublishedModel {
  std::string url;
  std::uint64_t size = 0;
  std::string sum;   // SHA-256, lower-case hex
  std::string file;  // what it is called in our folder
};
// Bekko Embedding v1 a25m (MIT, by hotchpotch), one byte a number, as its author publishes it, at one revision.
[[nodiscard]] const PublishedModel& bigger_model();

enum class SearchWork : std::uint8_t {
  Fetch,   // and then Open
  Open,
  Remove,  // the file, and what a fetch left of it
};
struct SearchEnd {
  SearchWork work = SearchWork::Open;
  llm::FetchEnd fetch = llm::FetchEnd::Here;      // Fetch: how it went
  std::shared_ptr<const recall::Model> model;     // the opened one; none where it couldn't be
  std::uint64_t have = 0;                         // of the file, on the disk now
};
// On the caller's thread, until it is done. `go_on` is told how much is there, some times a second, and that much
// again once it is only checked and opened; false stops a fetch.
[[nodiscard]] SearchEnd do_search_job(SearchWork work, const PublishedModel& model, const std::filesystem::path& folder,
                                      llm::TransportFactory* net, const std::function<bool(std::uint64_t)>& go_on);

class SearchModel {
 public:
  // `have`: what stands of the file on the disk (on_disk), looked at once at the start.
  void begin(const PublishedModel& model, std::uint64_t have, bool picked);
  [[nodiscard]] static std::uint64_t on_disk(const PublishedModel& model, const std::filesystem::path& folder);

  void pick(bool bigger);  // the setting changed while EldenNet runs: the player's press
  void ask(overlay::SearchAsk what);
  // The next job to do, once none runs; the caller then runs it and gives its end to `ended`.
  [[nodiscard]] std::optional<SearchWork> next();
  void told(std::uint64_t have) noexcept;
  void ended(SearchEnd end);
  // Whether the job that runs is to be stopped.
  [[nodiscard]] bool stopping() const noexcept { return stop_; }

  // The model that serves in place of EldenNet's own, or none.
  [[nodiscard]] std::shared_ptr<const recall::Model> serving() const { return picked_ ? open_ : nullptr; }
  [[nodiscard]] const overlay::SearchFacts& facts() const noexcept { return facts_; }

 private:
  void show();

  std::uint64_t size_ = 0;
  std::uint64_t have_ = 0;
  bool picked_ = false;
  bool stop_ = false;
  bool unread_ = false;  // its file stands there and can't be opened
  bool held_ = false;    // it couldn't be removed
  std::optional<llm::FetchEnd> last_;  // how the last fetch ended, where it brought nothing
  std::optional<SearchWork> wanted_, running_;
  std::shared_ptr<const recall::Model> open_;
  overlay::SearchFacts facts_;
};

}  // namespace en::shell
