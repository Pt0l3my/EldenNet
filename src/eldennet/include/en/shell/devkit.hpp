#pragma once
// The dashboard's side of the devkit's reader (proposal 0013 §13): when eldennet-devkit.exe runs, what it is asked, and
// when it is given up. The process and its pipes stand behind ReaderProcess (win/reader.cpp), so that the rules are
// tested without one.
//
// - It runs while the player's agreement stands and one of the tools is open. It ends at once when the agreement is
//   taken back, and a few seconds after the last tool closed, as a page that is loaded again closes for a moment.
// - After it stopped by itself, or was stopped for what it said or for saying nothing, only the player starts another.
// - What it says is held to the messages' rules (en/dk/messages.hpp), and beyond them: the first answer is to `open`,
//   and each later one is to the question asked longest ago. Anything else ends it.
// - T6 steps this and never waits: the questions are short and few, so the pipe always has room for them, and an answer
//   is taken as far as it has come.
// - A map's tile is asked for as soon as a view wants it, several at a time, and each is answered: with none when the
//   reader is gone, or has as many questions as it takes. So is one of the picture's square (picture.hpp), which is made
//   of one of the reader's; when another picture is shown by the time that comes, there is none.
// - For the log there are the question's word, how long it took and a word for how it went, and nothing an answer holds.
//   The tiles are told together, as there are hundreds.
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/dk/messages.hpp"
#include "en/overlay/devkit.hpp"
#include "en/shell/picture.hpp"

namespace en::shell {

class ReaderProcess {
 public:
  enum class Started : std::uint8_t { Yes, NoProgram, No };
  virtual ~ReaderProcess() = default;
  // A new process, with a pipe each way; the one before it is over (end).
  virtual Started start() = 0;
  // The whole of it at once, or false.
  virtual bool give(std::string_view bytes) = 0;
  // Adds what has come, and waits for nothing; false once there is nothing left and no more will come.
  virtual bool take(std::string& into) = 0;
  // Closes the pipes and ends it. Its exit code, when it had ended by itself.
  virtual std::optional<std::uint32_t> end() = 0;
};

// The next whole answer in what has come, from `at` on, which moves past it: Short while its end isn't there yet, and
// Broken for what no reader of ours says.
struct NextAnswer {
  enum class Got : std::uint8_t { Whole, Short, Broken } got = Got::Short;
  dk::messages::Answer answer{};
};
[[nodiscard]] NextAnswer next_answer(std::string_view in, std::size_t& at);

class Devkit {
 public:
  using Facts = overlay::DevkitFacts;

  static constexpr std::uint64_t kLingerMs = 5'000;     // after the last tool closed
  static constexpr std::uint64_t kOpenMs = 30'000;      // for the answer to `open`
  static constexpr std::uint64_t kAnswerMs = 10'000;    // for each other, from when it was the oldest waiting
  static constexpr std::uint64_t kWordsMs = 60'000;     // for EldenNet's own texts against all of the game's
  static constexpr std::uint64_t kTilesMs = 30'000;     // the least between two of the log's lines on tiles
  // Tiles that wait for their answers, the maps', the pictures' and the models' together: the reader takes 18 questions,
  // and the self-test or what follows it, the list of maps, a list of tables, a text, the list of pictures, a pack, the
  // count of models and a model may wait beside them. GraceUI has eight at most in hand.
  static constexpr std::size_t kMostTiles = 10;

  // `label` is this build's, which the reader's own must be (en/dk/messages.hpp's Ready); `game` is the full path of the
  // game's executable as UTF-8, or empty when it isn't known.
  Devkit(ReaderProcess& process, std::string label, std::string game);

  // Each wake: whether the reader may run, and which tools are open.
  struct Open {
    bool test = false;   // Tools › Devkit
    bool texts = false;  // Tools › Game texts
    bool map = false;    // Tools › Game map
    bool pictures = false;  // Tools › Game pictures
    bool models = false;    // Tools › Game models
    [[nodiscard]] bool any() const noexcept { return test || texts || map || pictures || models; }
  };
  void step(bool allowed, Open open, std::uint64_t now);
  // The player asked: at the next step the reader is started anew, so that a game updated meanwhile is read as it now
  // is, and the open tools ask their questions again, the self-test's among them. Nothing while one opens the game or
  // checks it.
  void check() noexcept { again_ = true; }
  // The player asked for a text: the one asked for last is shown, once the reader has answered.
  void show(const overlay::DevkitAsk& text) noexcept { ask_text_ = text; }
  // The same of a picture.
  void look(const overlay::DevkitPictureAsk& picture) noexcept { ask_picture_ = picture; }
  // The same of a character's model, and of the side it is seen from.
  void turn(const overlay::DevkitModelAsk& model) noexcept { ask_model_ = model; }
  // A tile a view wants: asked for now, and its answer among take_tiles' once it is here, a tile without pixels when
  // there is none or it could not be read.
  void draw(const overlay::DevkitTileAsked& tile, std::uint64_t now);
  [[nodiscard]] std::vector<overlay::DevkitTileDrawn> take_tiles();
  // The dashboard ends.
  void close(std::uint64_t now);

  [[nodiscard]] const Facts& facts() const noexcept { return facts_; }

  struct Note {
    enum class What : std::uint8_t { Started, Asked, Stopped, Closed, Tiles, Own };
    What what = What::Started;
    std::string_view asked;              // the question's word
    std::string_view how;                // "ok", a fault's word, or why it stopped
    std::uint64_t ms = 0;                // since it was asked, or since the start; of Tiles, the slowest's
    std::optional<std::uint32_t> exit;   // of a process that had ended by itself
    std::uint32_t tiles = 0;             // of Tiles: how many were answered since the last such note
    std::uint32_t failed = 0;            // and how many of them could not be read, `how` being the last one's word
    std::optional<overlay::DevkitOwnWords> own = std::nullopt;  // of Own: what the comparison found
  };
  [[nodiscard]] std::vector<Note> take_notes();

 private:
  struct Asked {
    dk::messages::Question question;
    std::uint64_t at = 0;
    std::uint64_t reply = 0;  // a tile's
    std::uint32_t turn = 0;   // of a picture's or a model's tile: the picture or the view it is of
    PictureCut cut;           // and, of a picture's, what is made of the answer
  };
  void start(std::uint64_t now);
  // False when it took no question, and is stopped.
  bool ask(dk::messages::Question question, std::uint64_t now);
  void ask_for_pictures(Open open, std::uint64_t now);
  void ask_for_models(Open open, std::uint64_t now);
  // What the open tools still need asked, one question of a kind at a time.
  void ask_for(Open open, std::uint64_t now);
  std::uint32_t next_id() noexcept;
  void forget();  // what was asked and not answered, the tiles among it answered with none
  void note_tiles(std::uint64_t now);
  void read(std::uint64_t now);
  // One answer; false when it isn't the one that was due.
  bool take(dk::messages::Answer& answer, std::uint64_t now);
  bool take_words(dk::messages::Answer& answer);
  bool take_tables(const dk::messages::Tables& asked, const dk::messages::Answer& answer);
  bool take_text(const dk::messages::Text& asked, dk::messages::Answer& answer);
  bool take_maps(const dk::messages::Answer& answer);
  bool take_packs(const dk::messages::Answer& answer);
  bool take_pack(dk::messages::Answer& answer);
  bool take_models(const dk::messages::Answer& answer);
  bool take_model(const dk::messages::Answer& answer);
  bool take_tile(const Asked& asked, std::uint64_t took, const dk::messages::Answer& answer);
  void stop(Facts::Why why, std::uint64_t now);

  ReaderProcess& process_;
  std::string label_, game_;
  Facts facts_;
  std::deque<Asked> waiting_;      // for their answers, the oldest first
  std::uint64_t oldest_since_ = 0;  // when the first of them became so
  std::uint64_t started_ = 0;
  std::uint64_t open_until_ = 0;    // the last wake with a tool open, and kLingerMs
  std::uint32_t next_id_ = 1;
  std::string in_;                  // what has come and is not yet a whole message
  bool again_ = false;              // the player asked for a check
  std::optional<overlay::DevkitAsk> ask_text_;  // a text not yet asked for
  overlay::DevkitAsk text_;                     // the one the reader is asked for
  std::optional<overlay::DevkitPictureAsk> ask_picture_;  // likewise
  overlay::DevkitPictureAsk picture_;
  std::optional<overlay::DevkitModelAsk> ask_model_;  // likewise; the one asked for is the facts' own
  std::uint32_t openings_ = 0;                  // of the game, so far
  std::uint32_t turns_ = 0;                     // pictures shown, so far
  std::uint32_t views_ = 0;                     // and views of models
  std::vector<overlay::DevkitTileDrawn> drawn_;  // for take_tiles
  Note tiles_;                                   // since the log's last line on them
  std::uint64_t tiles_noted_ = 0;                // when that was
  std::vector<Note> notes_;
};

}  // namespace en::shell
