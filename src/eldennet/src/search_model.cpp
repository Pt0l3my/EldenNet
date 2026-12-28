// The bigger search model as the player's choice (search_model.hpp).
#include "en/shell/search_model.hpp"

#include <algorithm>
#include <fstream>
#include <system_error>
#include <utility>
#include <vector>

#include "en/core/sum.hpp"

namespace en::shell {
namespace {

namespace fs = std::filesystem;
using Facts = overlay::SearchFacts;
using llm::FetchEnd;

std::uint64_t size_of(const fs::path& file) {
  std::error_code none;
  const std::uintmax_t n = fs::file_size(file, none);
  return none ? 0 : n;
}

fs::path part_of(fs::path file) { return file += ".part"; }

bool has_sum(const fs::path& file, const std::string& sum) {
  std::ifstream in(file, std::ios::binary);
  core::Sum all;
  std::vector<char> piece(std::size_t{1} << 20);
  while (in) {
    in.read(piece.data(), static_cast<std::streamsize>(piece.size()));
    all.add(std::string_view(piece.data(), static_cast<std::size_t>(in.gcount())));
  }
  return in.eof() && all.hex() == sum;
}

Facts::Trouble trouble_of(FetchEnd end) {
  switch (end) {
    case FetchEnd::Here:
      break;
    case FetchEnd::Stopped:
      return Facts::Trouble::Stopped;
    case FetchEnd::NoConnection:
      return Facts::Trouble::NoConnection;
    case FetchEnd::Busy:
      return Facts::Trouble::Busy;
    case FetchEnd::Refused:
      return Facts::Trouble::Refused;
    case FetchEnd::NotIt:
      return Facts::Trouble::NotIt;
    case FetchEnd::NoRoom:
      return Facts::Trouble::NoRoom;
  }
  return Facts::Trouble::None;
}

}  // namespace

const PublishedModel& bigger_model() {
  static const PublishedModel& model = *new PublishedModel{  // never destroyed, as whatever the DLL holds
      "https://huggingface.co/hotchpotch/bekko-embedding-v1-a25m-GGUF/resolve/"
      "e66a79ccc629ecce20a9c54c55bf3d5a8d7a4b13/bekko-embedding-v1-a25m-Q8_0.gguf",
      137'000'384, "f905325002c0ac60729f0abefaf5ea515a8e233f74fe07445ec2a613b5694795", "bekko-embedding-v1-a25m.gguf"};
  return model;
}

SearchEnd do_search_job(SearchWork work, const PublishedModel& model, const fs::path& folder,
                        llm::TransportFactory* net, const std::function<bool(std::uint64_t)>& go_on) {
  const fs::path file = folder / model.file;
  SearchEnd out;
  out.work = work;
  std::error_code none;
  if (work == SearchWork::Remove) {
    fs::remove(file, none);
    fs::remove(part_of(file), none);
    out.have = SearchModel::on_disk(model, folder);
    return out;
  }
  if (work == SearchWork::Fetch) {
    fs::create_directories(folder, none);
    llm::FetchAsk ask;
    ask.url = model.url;
    ask.size = model.size;
    ask.to = file;
    ask.right = [&](const fs::path& came) { return has_sum(came, model.sum); };
    out.fetch = net == nullptr ? FetchEnd::NoConnection : llm::fetch_file(ask, *net, go_on);
  }
  out.have = SearchModel::on_disk(model, folder);
  if (out.fetch == FetchEnd::Here && out.have == model.size) {
    if (auto opened = recall::Model::open_file(file)) out.model = *std::move(opened);
  }
  return out;
}

std::uint64_t SearchModel::on_disk(const PublishedModel& model, const fs::path& folder) {
  const fs::path file = folder / model.file;
  if (size_of(file) == model.size) return model.size;
  const std::uint64_t part = size_of(part_of(file));
  return std::min(part, model.size - 1);  // a whole one that was never checked isn't the file yet
}

void SearchModel::begin(const PublishedModel& model, std::uint64_t have, bool picked) {
  size_ = model.size;
  have_ = have;
  picked_ = picked;
  if (picked_ && have_ == size_) wanted_ = SearchWork::Open;
  show();
}

void SearchModel::pick(bool bigger) {
  if (bigger == picked_) return;
  picked_ = bigger;
  last_.reset();
  if (bigger) {
    wanted_ = have_ == size_ && !unread_ ? SearchWork::Open : SearchWork::Fetch;
  } else {
    open_.reset();
    wanted_.reset();
    if (running_ == SearchWork::Fetch) stop_ = true;
  }
  show();
}

void SearchModel::ask(overlay::SearchAsk what) {
  if (!overlay::search_can(facts_, what)) return;
  switch (what) {
    case overlay::SearchAsk::Fetch:
      last_.reset();
      wanted_ = SearchWork::Fetch;
      break;
    case overlay::SearchAsk::Stop:
      wanted_.reset();
      stop_ = running_ == SearchWork::Fetch;
      break;
    case overlay::SearchAsk::Remove:
      wanted_ = SearchWork::Remove;
      break;
  }
  show();
}

std::optional<SearchWork> SearchModel::next() {
  if (running_ || !wanted_) return std::nullopt;
  running_ = std::exchange(wanted_, std::nullopt);
  stop_ = false;
  held_ = false;
  if (running_ == SearchWork::Fetch && have_ == size_) have_ = 0;  // one that couldn't be read is fetched anew
  show();
  return running_;
}

void SearchModel::told(std::uint64_t have) noexcept {
  if (running_ != SearchWork::Fetch) return;
  have_ = have;
  facts_.have = have;
  facts_.state = have < size_ ? Facts::State::Fetching : Facts::State::Checking;
}

void SearchModel::ended(SearchEnd end) {
  running_.reset();
  stop_ = false;
  have_ = end.have;
  if (end.work == SearchWork::Remove) {
    held_ = have_ != 0;
    unread_ = false;
    last_.reset();
  } else if (end.fetch != FetchEnd::Here) {
    last_ = end.fetch;
  } else {
    last_.reset();
    unread_ = end.model == nullptr;
    if (picked_) open_ = std::move(end.model);
  }
  show();
}

void SearchModel::show() {
  using State = Facts::State;
  using Trouble = Facts::Trouble;
  facts_.picked = picked_;
  facts_.have = have_;
  facts_.size = size_;
  facts_.trouble = Trouble::None;
  const std::optional<SearchWork> work = running_ ? running_ : wanted_;
  if (work) {
    facts_.state = *work == SearchWork::Remove                       ? State::Removing
                   : *work == SearchWork::Open || (running_ && have_ == size_) ? State::Checking
                                                                     : State::Fetching;
    return;
  }
  facts_.state = have_ == size_ && !unread_ ? State::Here : State::Away;
  facts_.trouble = held_ ? Trouble::Held : last_ ? trouble_of(*last_) : unread_ ? Trouble::Unread : Trouble::None;
}

}  // namespace en::shell
