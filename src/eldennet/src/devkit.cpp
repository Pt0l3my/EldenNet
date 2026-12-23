// The dashboard's side of the devkit's reader (devkit.hpp).
#include "en/shell/devkit.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>
#include <variant>

namespace en::shell {
namespace {

namespace msg = dk::messages;
using overlay::DevkitFault;
using Facts = overlay::DevkitFacts;

DevkitFault fault_of(msg::Outcome o) noexcept {
  switch (o) {
    case msg::Outcome::Ok: return DevkitFault::None;
    case msg::Outcome::NotFound: return DevkitFault::NotFound;
    case msg::Outcome::Busy: return DevkitFault::Busy;
    case msg::Outcome::Io: return DevkitFault::Io;
    case msg::Outcome::Malformed: return DevkitFault::Malformed;
    case msg::Outcome::Damaged: return DevkitFault::Damaged;
    case msg::Outcome::TooLarge: return DevkitFault::TooLarge;
    case msg::Outcome::Unsupported: return DevkitFault::Unsupported;
    case msg::Outcome::NoKey: return DevkitFault::NoKey;
    case msg::Outcome::NoOodle: return DevkitFault::NoOodle;
    case msg::Outcome::Stopped: return DevkitFault::Stopped;
    case msg::Outcome::Failed: return DevkitFault::Failed;
  }
  return DevkitFault::Failed;
}

std::string_view word_of(const msg::Question& q) noexcept {
  constexpr std::array<std::string_view, std::variant_size_v<msg::Question>> kWords = {"open", "check",  "maps",
                                                                                       "tile", "tables", "text"};
  return kWords[q.index()];
}

std::string_view word_of(Facts::Why w) noexcept {
  switch (w) {
    case Facts::Why::None: return "none";
    case Facts::Why::NoProgram: return "no_program";
    case Facts::Why::NoStart: return "no_start";
    case Facts::Why::NoGame: return "no_game";
    case Facts::Why::Release: return "release";
    case Facts::Why::Broken: return "broken";
    case Facts::Why::NoAnswer: return "no_answer";
    case Facts::Why::Ended: return "ended";
  }
  return "none";
}

}  // namespace

static_assert(msg::kParts == overlay::kDevkitParts);
static_assert(msg::kPlaces == overlay::kDevkitPlaces);
static_assert(static_cast<int>(msg::Map::Base) == static_cast<int>(overlay::DevkitSheet::Base) &&
              static_cast<int>(msg::Map::Under) == static_cast<int>(overlay::DevkitSheet::Under) &&
              static_cast<int>(msg::Map::Expansion) == static_cast<int>(overlay::DevkitSheet::Expansion));
static_assert(Devkit::kMostTiles + 4 <= msg::kMostWaiting);
static_assert(static_cast<int>(msg::Part::Model) == static_cast<int>(overlay::DevkitPart::Model));
static_assert(static_cast<int>(msg::Binder::Items) == static_cast<int>(overlay::DevkitBinder::Items) &&
              static_cast<int>(msg::Binder::Menus) == static_cast<int>(overlay::DevkitBinder::Menus) &&
              overlay::kDevkitBinders == 2);

Devkit::Devkit(ReaderProcess& process, std::string label, std::string game)
    : process_(process), label_(std::move(label)), game_(std::move(game)) {}

std::vector<Devkit::Note> Devkit::take_notes() { return std::exchange(notes_, {}); }

std::vector<overlay::DevkitTileDrawn> Devkit::take_tiles() { return std::exchange(drawn_, {}); }

void Devkit::close(std::uint64_t now) {
  note_tiles(now);
  if (facts_.state == Facts::State::Opening || facts_.state == Facts::State::Open) {
    notes_.push_back({Note::What::Closed, {}, "ok", now - started_, process_.end()});
  }
  facts_ = {};
  forget();
}

void Devkit::forget() {
  for (const Asked& a : waiting_) {
    if (std::holds_alternative<msg::Tile>(a.question)) drawn_.push_back({a.reply, {}});
  }
  waiting_.clear();
  in_.clear();
  ask_text_.reset();
}

void Devkit::note_tiles(std::uint64_t now) {
  if (tiles_.tiles == 0) return;
  notes_.push_back(std::exchange(tiles_, {}));
  tiles_noted_ = now;
}

void Devkit::stop(Facts::Why why, std::uint64_t now) {
  note_tiles(now);
  const DevkitFault game = facts_.game;
  notes_.push_back({Note::What::Stopped, {}, word_of(why), now - started_, process_.end()});
  facts_ = {};
  facts_.state = Facts::State::Stopped;
  facts_.why = why;
  facts_.game = game;
  forget();
}

void Devkit::start(std::uint64_t now) {
  started_ = now;
  facts_ = {};
  if (game_.empty()) {
    facts_.game = DevkitFault::NotFound;
    return stop(Facts::Why::NoGame, now);
  }
  switch (process_.start()) {
    case ReaderProcess::Started::Yes: break;
    case ReaderProcess::Started::NoProgram: return stop(Facts::Why::NoProgram, now);
    case ReaderProcess::Started::No: return stop(Facts::Why::NoStart, now);
  }
  notes_.push_back({Note::What::Started, {}, "ok", 0, {}});
  facts_.state = Facts::State::Opening;
  ask(msg::Open{game_}, now);
}

void Devkit::ask(msg::Question question, std::uint64_t now, std::uint64_t reply) {
  if (!process_.give(msg::bytes_of(question))) return stop(Facts::Why::Ended, now);
  if (waiting_.empty()) oldest_since_ = now;
  waiting_.push_back({std::move(question), now, reply});
}

void Devkit::draw(const overlay::DevkitTileAsked& tile, std::uint64_t now) {
  const auto waiting = std::count_if(waiting_.begin(), waiting_.end(), [](const Asked& a) {
    return std::holds_alternative<msg::Tile>(a.question);
  });
  if (facts_.state != Facts::State::Open || static_cast<std::size_t>(waiting) >= kMostTiles) {
    drawn_.push_back({tile.reply, {}});
    return;
  }
  const overlay::DevkitTile& t = tile.tile;
  const std::size_t before = waiting_.size();
  ask(msg::Tile{next_id(), static_cast<msg::Map>(t.sheet), t.level, t.column, t.row}, now, tile.reply);
  if (waiting_.size() != before + 1) drawn_.push_back({tile.reply, {}});  // it took no question, and is stopped
}

void Devkit::step(bool allowed, Open open, std::uint64_t now) {
  const bool again = std::exchange(again_, false);
  if (!allowed) {
    if (facts_.state != Facts::State::Closed) close(now);
    return;
  }
  if (open.any()) open_until_ = now + kLingerMs;
  if (again && (facts_.state == Facts::State::Stopped || (facts_.state == Facts::State::Open && !facts_.checking))) {
    close(now);
  }
  switch (facts_.state) {
    case Facts::State::Stopped: return;
    case Facts::State::Closed:
      if (open.any()) start(now);
      return;
    case Facts::State::Opening:
    case Facts::State::Open: break;
  }
  if (now >= open_until_) return close(now);
  read(now);
  if (facts_.state == Facts::State::Open) ask_for(open, now);
  if (now - tiles_noted_ >= kTilesMs) note_tiles(now);
}

std::uint32_t Devkit::next_id() noexcept {
  const std::uint32_t id = next_id_;
  next_id_ = next_id_ == std::numeric_limits<std::uint32_t>::max() ? 1 : next_id_ + 1;
  return id;
}

void Devkit::ask_for(Open open, std::uint64_t now) {
  if (open.test && !facts_.checked && !facts_.checking) {
    facts_.checking = true;
    ask(msg::Check{next_id()}, now);
  }
  if (open.map && !facts_.map.known && !facts_.map.reading && facts_.state == Facts::State::Open) {
    facts_.map.reading = true;
    ask(msg::Maps{next_id()}, now);
  }
  overlay::DevkitTexts& texts = facts_.texts;
  if (open.texts && !texts.listing) {
    for (std::size_t i = 0; i < texts.binders.size() && facts_.state == Facts::State::Open && !texts.listing; ++i) {
      if (texts.binders[i].known) continue;
      texts.listing = true;
      ask(msg::Tables{next_id(), static_cast<msg::Binder>(i)}, now);
    }
  }
  if (ask_text_ && !texts.reading && facts_.state == Facts::State::Open) {
    text_ = *std::exchange(ask_text_, std::nullopt);
    texts.reading = true;
    // A table's first text: what lies after a number below them all.
    ask(msg::Text{next_id(), static_cast<msg::Binder>(text_.binder), text_.table,
                  text_.number.value_or(std::numeric_limits<std::int32_t>::min())}, now);
  }
}

void Devkit::read(std::uint64_t now) {
  const bool more = process_.take(in_);
  std::size_t at = 0;
  while (in_.size() - at >= msg::kLengthsBytes) {
    std::array<char, msg::kLengthsBytes> begin{};
    std::copy_n(in_.data() + at, begin.size(), begin.begin());
    const auto lengths = msg::answer_lengths(begin);
    if (!lengths) return stop(Facts::Why::Broken, now);
    if (in_.size() - at - begin.size() < lengths->head + lengths->body) break;
    at += begin.size();
    const std::string_view whole(in_);
    auto answer = msg::read_answer(whole.substr(at, lengths->head), whole.substr(at + lengths->head, lengths->body));
    at += lengths->head + lengths->body;
    if (!answer) return stop(Facts::Why::Broken, now);
    if (!take(*answer, now)) return;  // stopped
  }
  in_.erase(0, at);
  if (!more) return stop(Facts::Why::Ended, now);
  if (!waiting_.empty()) {
    const bool opening = std::holds_alternative<msg::Open>(waiting_.front().question);
    if (now - oldest_since_ >= (opening ? kOpenMs : kAnswerMs)) return stop(Facts::Why::NoAnswer, now);
  }
}

bool Devkit::take(msg::Answer& answer, std::uint64_t now) {
  const auto broken = [&] {
    stop(Facts::Why::Broken, now);
    return false;
  };
  if (waiting_.empty() || msg::id_of(answer) != msg::id_of(waiting_.front().question)) return broken();
  const msg::Question asked = std::move(waiting_.front().question);
  const std::uint64_t took = now - waiting_.front().at, reply = waiting_.front().reply;
  waiting_.pop_front();
  oldest_since_ = now;
  if (std::holds_alternative<msg::Tile>(asked)) return take_tile(reply, took, answer) || broken();
  const auto* fault = std::get_if<msg::Fault>(&answer);
  notes_.push_back({Note::What::Asked, word_of(asked), msg::to_string(fault != nullptr ? fault->why : msg::Outcome::Ok),
                    took, {}});
  if (std::holds_alternative<msg::Open>(asked)) {
    if (fault != nullptr) {
      facts_.game = fault_of(fault->why);
      stop(Facts::Why::NoGame, now);
      return false;
    }
    const auto* ready = std::get_if<msg::Ready>(&answer);
    if (ready == nullptr) return broken();
    if (ready->label != label_) {
      stop(Facts::Why::Release, now);
      return false;
    }
    facts_.state = Facts::State::Open;
    facts_.opened = ++openings_;
    facts_.version = ready->game;
    facts_.archives = ready->archives;
    facts_.usable = ready->usable;
    facts_.oodle = fault_of(ready->oodle);
    facts_.lowered = ready->lowered;
    return true;
  }
  if (std::holds_alternative<msg::Check>(asked)) {
    facts_.checking = false;
    facts_.checked = true;
    if (fault != nullptr) {
      facts_.parts.fill(fault_of(fault->why));
      facts_.millis = 0;
      return true;
    }
    const auto* checked = std::get_if<msg::Checked>(&answer);
    if (checked == nullptr) return broken();
    std::transform(checked->parts.begin(), checked->parts.end(), facts_.parts.begin(), fault_of);
    facts_.millis = checked->millis;
    return true;
  }
  if (std::holds_alternative<msg::Maps>(asked)) return take_maps(answer) || broken();
  if (const auto* tables = std::get_if<msg::Tables>(&asked)) return take_tables(*tables, answer) || broken();
  if (const auto* text = std::get_if<msg::Text>(&asked)) return take_text(*text, answer) || broken();
  return broken();
}

bool Devkit::take_maps(const msg::Answer& answer) {
  overlay::DevkitMap& map = facts_.map;
  map.reading = false;
  map.known = true;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    map.why = fault_of(fault->why);
    return true;
  }
  const auto* found = std::get_if<msg::MapsFound>(&answer);
  if (found == nullptr) return false;
  map.places = {found->base, found->under, found->expansion};
  return true;
}

bool Devkit::take_tile(std::uint64_t reply, std::uint64_t took, const msg::Answer& answer) {
  const auto* fault = std::get_if<msg::Fault>(&answer);
  const auto* tile = std::get_if<msg::TileDrawn>(&answer);
  drawn_.push_back({reply, {}});
  if (tile != nullptr) drawn_.back().pixels.assign(tile->pixels.begin(), tile->pixels.end());
  if (fault == nullptr && tile == nullptr) return false;
  tiles_.what = Note::What::Tiles;
  ++tiles_.tiles;
  tiles_.ms = std::max(tiles_.ms, took);
  if (tiles_.how.empty()) tiles_.how = msg::to_string(msg::Outcome::Ok);
  if (fault != nullptr) {
    tiles_.how = msg::to_string(fault->why);
    ++tiles_.failed;
    ++facts_.map.failed;
    facts_.map.last = fault_of(fault->why);
  }
  return true;
}

bool Devkit::take_tables(const msg::Tables& asked, const msg::Answer& answer) {
  overlay::DevkitTexts& texts = facts_.texts;
  auto& binder = texts.binders[static_cast<std::size_t>(asked.binder)];
  texts.listing = false;
  binder.known = true;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    binder.why = fault_of(fault->why);
    return true;
  }
  const auto* found = std::get_if<msg::TablesFound>(&answer);
  if (found == nullptr) return false;
  for (const auto& t : found->tables) {
    texts.tables.push_back({static_cast<overlay::DevkitBinder>(asked.binder), t.table, t.numbers, t.texts});
  }
  return true;
}

bool Devkit::take_text(const msg::Text& asked, msg::Answer& answer) {
  using Has = overlay::DevkitTexts::Shown::Has;
  overlay::DevkitTexts& texts = facts_.texts;
  texts.reading = false;
  overlay::DevkitTexts::Shown shown;
  shown.ask = text_;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    shown.why = fault_of(fault->why);
    texts.shown = std::move(shown);
    return true;
  }
  auto* found = std::get_if<msg::TextFound>(&answer);
  if (found == nullptr) return false;
  if (!text_.number && found->has != msg::TextFound::Has::Text) {
    if (found->after && !ask_text_) {  // the table's first text, by its number now
      ask_text_ = text_;
      ask_text_->number = *found->after;
    }
    if (found->after) return true;
  } else {
    shown.ask.number = asked.number;
  }
  shown.has = found->has == msg::TextFound::Has::Text     ? Has::Text
              : found->has == msg::TextFound::Has::NoText ? Has::NoText
                                                          : Has::NoNumber;
  shown.before = found->before;
  shown.after = found->after;
  shown.text = std::move(found->text);
  texts.shown = std::move(shown);
  return true;
}

}  // namespace en::shell
