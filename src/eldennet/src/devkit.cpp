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
  constexpr std::array<std::string_view, std::variant_size_v<msg::Question>> kWords = {
      "open",  "no_game",  "check", "maps",  "tile",   "tables", "text", "packs", "pack", "image",
      "lines", "speakers", "says",  "sound", "models", "model",  "view", "words", "file", "file_sound",
      "silence", "small", "choices", "pictured"};
  static_assert(!kWords.back().empty(), "a question without its word: they stand in the order of msg::Question");
  return kWords[q.index()];
}

// The page's word for an image's form.
std::string_view word_of(msg::PackFound::Format f) noexcept {
  using Format = msg::PackFound::Format;
  switch (f) {
    case Format::Other: return "Not known";
    case Format::Bc1: return "BC1";
    case Format::Bc2: return "BC2";
    case Format::Bc3: return "BC3";
    case Format::Bc4: return "BC4";
    case Format::Bc5: return "BC5";
    case Format::Bc6: return "BC6";
    case Format::Bc7: return "BC7";
    case Format::Rgba8: return "RGBA8";
    case Format::Bgra8: return "BGRA8";
    case Format::Bgr8: return "BGR8";
  }
  return "Not known";
}

// A picture's number as the pages have it; none for one that no page could ask for.
std::optional<std::int32_t> number_of(std::optional<std::uint32_t> n) noexcept {
  if (!n || *n > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) return std::nullopt;
  return static_cast<std::int32_t>(*n);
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

bool is_tile(const msg::Question& q) noexcept {
  return std::holds_alternative<msg::Tile>(q) || std::holds_alternative<msg::Image>(q) ||
         std::holds_alternative<msg::View>(q);
}

}  // namespace

static_assert(msg::kParts == overlay::kDevkitParts);
static_assert(msg::kPlaces == overlay::kDevkitPlaces);
static_assert(static_cast<int>(msg::Map::Base) == static_cast<int>(overlay::DevkitSheet::Base) &&
              static_cast<int>(msg::Map::Under) == static_cast<int>(overlay::DevkitSheet::Under) &&
              static_cast<int>(msg::Map::Expansion) == static_cast<int>(overlay::DevkitSheet::Expansion));
static_assert(Devkit::kMostTiles + 8 <= msg::kMostWaiting);
static_assert(msg::kViewTurns == overlay::kDevkitTurns && msg::kViewTilts == overlay::kDevkitTilts &&
              msg::kViewLevels == overlay::kDevkitPicturePlaces.size() &&
              msg::view_tiles(0) == overlay::kDevkitPicturePlaces.front());
static_assert(static_cast<int>(msg::Part::Model) == static_cast<int>(overlay::DevkitPart::Model));
static_assert(static_cast<int>(msg::Binder::Items) == static_cast<int>(overlay::DevkitBinder::Items) &&
              static_cast<int>(msg::Binder::Menus) == static_cast<int>(overlay::DevkitBinder::Menus) &&
              overlay::kDevkitBinders == 2);

NextAnswer next_answer(std::string_view in, std::size_t& at) {
  std::array<char, msg::kLengthsBytes> begin{};
  if (in.size() - at < begin.size()) return {};
  std::copy_n(in.data() + at, begin.size(), begin.begin());
  const auto lengths = msg::answer_lengths(begin);
  if (!lengths) return {NextAnswer::Got::Broken, {}};
  if (in.size() - at - begin.size() < lengths->head + lengths->body) return {};
  at += begin.size();
  auto answer = msg::read_answer(in.substr(at, lengths->head), in.substr(at + lengths->head, lengths->body));
  at += lengths->head + lengths->body;
  if (!answer) return {NextAnswer::Got::Broken, {}};
  return {NextAnswer::Got::Whole, std::move(*answer)};
}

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
    if (is_tile(a.question)) drawn_.push_back({a.reply, {}});
  }
  waiting_.clear();
  in_.clear();
  ask_text_.reset();
  ask_picture_.reset();
  ask_model_.reset();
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
  (void)ask(msg::Open{game_}, now);
}

bool Devkit::ask(msg::Question question, std::uint64_t now) {
  if (!process_.give(msg::bytes_of(question))) {
    stop(Facts::Why::Ended, now);
    return false;
  }
  if (waiting_.empty()) oldest_since_ = now;
  waiting_.push_back({std::move(question), now, 0, 0, {}});
  return true;
}

void Devkit::draw(const overlay::DevkitTileAsked& tile, std::uint64_t now) {
  const auto none = [&] { drawn_.push_back({tile.reply, {}}); };
  const auto waiting = std::count_if(waiting_.begin(), waiting_.end(), [](const Asked& a) { return is_tile(a.question); });
  if (facts_.state != Facts::State::Open || static_cast<std::size_t>(waiting) >= kMostTiles) return none();
  const overlay::DevkitTile& t = tile.tile;
  if (t.sheet == overlay::DevkitSheet::Model) {  // the reader's tiles are the square's own
    // None while another model is read: the reader keeps one, and would read the last one again for this tile. The
    // answer brings a new view, whose tiles are asked for anew.
    const overlay::DevkitModelAsk* const of = facts_.models.reading ? nullptr : overlay::devkit_model(facts_.models);
    if (of == nullptr || !ask(msg::View{next_id(), static_cast<std::uint32_t>(of->number), of->piece, of->turn,
                                        of->tilt, t.level, t.column, t.row}, now)) {
      return none();
    }
    waiting_.back().reply = tile.reply;
    waiting_.back().turn = facts_.models.views;
    return;
  }
  if (t.sheet != overlay::DevkitSheet::Picture) {
    if (!ask(msg::Tile{next_id(), static_cast<msg::Map>(t.sheet), t.level, t.column, t.row}, now)) return none();
    waiting_.back().reply = tile.reply;
    return;
  }
  const overlay::DevkitPictures& pictures = facts_.pictures;
  const overlay::DevkitPictures::Image* const image = overlay::devkit_picture(pictures);
  if (image == nullptr) return none();
  const auto cut = picture_cut({image->width, image->height, image->levels}, t.level, t.column, t.row);
  if (!cut) return none();  // beside the picture
  const overlay::DevkitPictureAsk& of = pictures.shown->ask;
  if (!ask(msg::Image{next_id(), msg::Pictures::Icons, static_cast<std::uint32_t>(of.number), of.image, cut->level,
                      cut->column, cut->row}, now)) {
    return none();
  }
  waiting_.back().reply = tile.reply;
  waiting_.back().turn = pictures.turn;
  waiting_.back().cut = *cut;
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
    (void)ask(msg::Check{next_id()}, now);
  }
  if (open.test && facts_.checked && !facts_.own.known && !facts_.own.comparing) {
    facts_.own.comparing = true;
    if (!ask(msg::Words{next_id()}, now)) return;
  }
  if (open.map && !facts_.map.known && !facts_.map.reading && facts_.state == Facts::State::Open) {
    facts_.map.reading = true;
    (void)ask(msg::Maps{next_id()}, now);
  }
  overlay::DevkitTexts& texts = facts_.texts;
  if (open.texts && !texts.listing) {
    for (std::size_t i = 0; i < texts.binders.size() && facts_.state == Facts::State::Open && !texts.listing; ++i) {
      if (texts.binders[i].known) continue;
      texts.listing = true;
      (void)ask(msg::Tables{next_id(), static_cast<msg::Binder>(i)}, now);
    }
  }
  if (ask_text_ && !texts.reading && facts_.state == Facts::State::Open) {
    text_ = *std::exchange(ask_text_, std::nullopt);
    texts.reading = true;
    // A table's first text: what lies after a number below them all.
    (void)ask(msg::Text{next_id(), static_cast<msg::Binder>(text_.binder), text_.table,
                        text_.number.value_or(std::numeric_limits<std::int32_t>::min())}, now);
  }
  if (facts_.state == Facts::State::Open) ask_for_pictures(open, now);
  if (facts_.state == Facts::State::Open) ask_for_models(open, now);
}

void Devkit::ask_for_pictures(Open open, std::uint64_t now) {
  overlay::DevkitPictures& pictures = facts_.pictures;
  if (open.pictures && !pictures.known && !pictures.listing) {
    pictures.listing = true;
    if (!ask(msg::Packs{next_id(), msg::Pictures::Icons}, now)) return;
  }
  if (!ask_picture_ || pictures.reading) return;
  picture_ = *std::exchange(ask_picture_, std::nullopt);
  auto& shown = pictures.shown;
  if (shown && shown->why == DevkitFault::None && shown->has && shown->ask.number == picture_.number) {
    if (shown->ask.image == picture_.image) return;
    shown->ask.image = picture_.image;  // another picture of the same pack, whose list is here
    pictures.turn = ++turns_;
    pictures.failed = 0;
    pictures.last = DevkitFault::None;
    return;
  }
  pictures.reading = true;
  (void)ask(msg::Pack{next_id(), msg::Pictures::Icons, static_cast<std::uint32_t>(picture_.number)}, now);
}

void Devkit::ask_for_models(Open open, std::uint64_t now) {
  overlay::DevkitModels& models = facts_.models;
  if (open.models && !models.known && !models.listing) {
    models.listing = true;
    if (!ask(msg::Models{next_id()}, now)) return;
  }
  if (!ask_model_ || models.reading) return;
  const overlay::DevkitModelAsk wanted = *std::exchange(ask_model_, std::nullopt);
  auto& shown = models.shown;
  if (shown && shown->why == DevkitFault::None && shown->has && shown->ask.number == wanted.number) {
    if (shown->ask == wanted) return;
    shown->ask = wanted;  // another view of the same model, which the reader still has
    models.views = ++views_;
    models.failed = 0;
    models.last = DevkitFault::None;
    return;
  }
  models.reading = wanted;
  (void)ask(msg::Model{next_id(), static_cast<std::uint32_t>(wanted.number)}, now);
}

void Devkit::read(std::uint64_t now) {
  const bool more = process_.take(in_);
  std::size_t at = 0;
  for (;;) {
    NextAnswer next = next_answer(in_, at);
    if (next.got == NextAnswer::Got::Broken) return stop(Facts::Why::Broken, now);
    if (next.got == NextAnswer::Got::Short) break;
    if (!take(next.answer, now)) return;  // stopped
  }
  in_.erase(0, at);
  if (!more) return stop(Facts::Why::Ended, now);
  if (!waiting_.empty()) {
    const msg::Question& first = waiting_.front().question;
    const std::uint64_t patience = std::holds_alternative<msg::Open>(first)    ? kOpenMs
                                   : std::holds_alternative<msg::Words>(first) ? kWordsMs
                                                                               : kAnswerMs;
    if (now - oldest_since_ >= patience) return stop(Facts::Why::NoAnswer, now);
  }
}

bool Devkit::take(msg::Answer& answer, std::uint64_t now) {
  const auto broken = [&] {
    stop(Facts::Why::Broken, now);
    return false;
  };
  if (waiting_.empty() || msg::id_of(answer) != msg::id_of(waiting_.front().question)) return broken();
  const Asked first = std::move(waiting_.front());
  const msg::Question& asked = first.question;
  const std::uint64_t took = now - first.at;
  waiting_.pop_front();
  oldest_since_ = now;
  if (is_tile(asked)) return take_tile(first, took, answer) || broken();
  const auto* fault = std::get_if<msg::Fault>(&answer);
  const auto* pack = std::get_if<msg::PackFound>(&answer);  // it says itself how the pack read
  const auto* model = std::get_if<msg::ModelFound>(&answer);  // and so does this one
  const msg::Outcome how = fault != nullptr   ? fault->why
                           : pack != nullptr  ? pack->why
                           : model != nullptr ? model->why
                                              : msg::Outcome::Ok;
  notes_.push_back({Note::What::Asked, word_of(asked), msg::to_string(how), took, {}});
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
  if (std::holds_alternative<msg::Words>(asked)) return take_words(answer) || broken();
  if (std::holds_alternative<msg::Maps>(asked)) return take_maps(answer) || broken();
  if (const auto* tables = std::get_if<msg::Tables>(&asked)) return take_tables(*tables, answer) || broken();
  if (const auto* text = std::get_if<msg::Text>(&asked)) return take_text(*text, answer) || broken();
  if (std::holds_alternative<msg::Packs>(asked)) return take_packs(answer) || broken();
  if (std::holds_alternative<msg::Pack>(asked)) return take_pack(answer) || broken();
  if (std::holds_alternative<msg::Models>(asked)) return take_models(answer) || broken();
  if (std::holds_alternative<msg::Model>(asked)) return take_model(answer) || broken();
  return broken();
}

bool Devkit::take_words(msg::Answer& answer) {
  using Kind = overlay::DevkitOwnWords::Kind;
  static_assert(static_cast<int>(msg::WordsFound::Kind::Part) == static_cast<int>(Kind::Part) &&
                static_cast<int>(msg::WordsFound::Kind::Whole) == static_cast<int>(Kind::Whole) &&
                static_cast<int>(msg::WordsFound::Kind::Name) == static_cast<int>(Kind::Name));
  overlay::DevkitOwnWords& own = facts_.own;
  own.comparing = false;
  own.known = true;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    own.why = fault_of(fault->why);
    return true;
  }
  auto* found = std::get_if<msg::WordsFound>(&answer);
  if (found == nullptr) return false;
  own.files = found->files, own.words = found->words, own.texts = found->texts;
  own.lines = found->lines, own.names = found->names;
  for (auto& p : found->places) {
    own.places.push_back({std::move(p.file), p.line, p.word, p.words, p.texts, static_cast<Kind>(p.kind)});
  }
  Note note;
  note.what = Note::What::Own;
  note.ms = found->millis;
  note.own = own;
  notes_.push_back(std::move(note));
  return true;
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

bool Devkit::take_packs(const msg::Answer& answer) {
  overlay::DevkitPictures& pictures = facts_.pictures;
  pictures.listing = false;
  pictures.known = true;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    pictures.why = fault_of(fault->why);
    return true;
  }
  const auto* found = std::get_if<msg::PacksFound>(&answer);
  if (found == nullptr) return false;
  pictures.count = found->packs;
  pictures.first = number_of(found->first);
  return true;
}

bool Devkit::take_pack(msg::Answer& answer) {
  overlay::DevkitPictures& pictures = facts_.pictures;
  pictures.reading = false;
  overlay::DevkitPictures::Shown shown;
  shown.ask = picture_;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    shown.why = fault_of(fault->why);
  } else {
    auto* found = std::get_if<msg::PackFound>(&answer);
    if (found == nullptr) return false;
    shown.has = found->quality.has_value();
    shown.low = found->quality == msg::PackFound::Quality::Low;
    shown.why = fault_of(found->why);
    shown.before = number_of(found->before);
    shown.after = number_of(found->after);
    shown.more = found->more;
    for (auto& i : found->images) {
      shown.images.push_back({std::move(i.name), std::string(word_of(i.format)), i.width, i.height, i.levels, i.stored,
                              i.levels != 0});
    }
  }
  pictures.shown = std::move(shown);
  pictures.turn = ++turns_;
  pictures.failed = 0;
  pictures.last = DevkitFault::None;
  return true;
}

bool Devkit::take_models(const msg::Answer& answer) {
  overlay::DevkitModels& models = facts_.models;
  models.listing = false;
  models.known = true;
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    models.why = fault_of(fault->why);
    return true;
  }
  const auto* found = std::get_if<msg::ModelsFound>(&answer);
  if (found == nullptr) return false;
  models.count = found->models;
  models.first = number_of(found->first);
  return true;
}

bool Devkit::take_model(const msg::Answer& answer) {
  overlay::DevkitModels& models = facts_.models;
  if (!models.reading) return false;
  overlay::DevkitModels::Shown shown;
  shown.ask = *std::exchange(models.reading, std::nullopt);
  if (const auto* fault = std::get_if<msg::Fault>(&answer)) {
    shown.why = fault_of(fault->why);
  } else {
    const auto* found = std::get_if<msg::ModelFound>(&answer);
    if (found == nullptr) return false;
    shown.has = found->has;
    shown.why = fault_of(found->why);
    shown.before = number_of(found->before);
    shown.after = number_of(found->after);
    shown.size = found->size;
    shown.triangles = found->triangles;
    shown.more = found->more;
    for (const auto& p : found->pieces) shown.pieces.push_back({fault_of(p.why), p.corners, p.triangles, p.coloured});
  }
  models.shown = std::move(shown);
  models.views = ++views_;
  models.failed = 0;
  models.last = DevkitFault::None;
  return true;
}

bool Devkit::take_tile(const Asked& asked, std::uint64_t took, const msg::Answer& answer) {
  const auto* fault = std::get_if<msg::Fault>(&answer);
  const bool picture = std::holds_alternative<msg::Image>(asked.question);
  const bool shown = picture && facts_.pictures.shown && facts_.pictures.turn == asked.turn;
  const bool model = std::holds_alternative<msg::View>(asked.question);
  const bool seen = model && facts_.models.shown && facts_.models.views == asked.turn;  // the view is still the one shown
  drawn_.push_back({asked.reply, {}});
  if (const auto* tile = std::get_if<msg::TileDrawn>(&answer); tile != nullptr && !picture && !model) {
    drawn_.back().pixels.assign(tile->pixels.begin(), tile->pixels.end());
  } else if (const auto* image = std::get_if<msg::ImageDrawn>(&answer); image != nullptr && picture) {
    if (shown && !image->pixels.empty()) {
      const std::vector<std::uint8_t> pixels(image->pixels.begin(), image->pixels.end());
      drawn_.back().pixels = cut_picture(pixels, asked.cut);
    }
  } else if (const auto* view = std::get_if<msg::ViewDrawn>(&answer); view != nullptr && model) {
    if (seen) drawn_.back().pixels.assign(view->pixels.begin(), view->pixels.end());
  } else if (fault == nullptr) {
    return false;
  }
  tiles_.what = Note::What::Tiles;
  ++tiles_.tiles;
  tiles_.ms = std::max(tiles_.ms, took);
  if (tiles_.how.empty()) tiles_.how = msg::to_string(msg::Outcome::Ok);
  if (fault != nullptr) {
    tiles_.how = msg::to_string(fault->why);
    ++tiles_.failed;
    if (shown) {
      ++facts_.pictures.failed;
      facts_.pictures.last = fault_of(fault->why);
    } else if (seen) {
      ++facts_.models.failed;
      facts_.models.last = fault_of(fault->why);
    } else if (!picture && !model) {
      ++facts_.map.failed;
      facts_.map.last = fault_of(fault->why);
    }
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
