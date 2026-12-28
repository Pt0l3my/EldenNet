#pragma once
// The answers of the dashboard's reader (proposal 0013 §13.4) to the questions of en/dk/messages.hpp, from the player's
// own game. It keeps what was read last, the tiles' list, one text binder, the icons' list and one icon's pack, which
// characters have a model and one of these with its colours, the materials that lead to these, where the talks' scripts
// lie and one of them, which rows each speaks, who stands on a few maps, and where the voices' recordings lie. No sound
// is kept. Used by one thread.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/icons.hpp"
#include "en/dk/model_view.hpp"
#include "en/dk/map_tiles.hpp"
#include "en/dk/messages.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/player_game.hpp"
#include "en/dk/talk_scripts.hpp"
#include "en/dk/text.hpp"
#include "en/dk/texture.hpp"
#include "en/dk/voice_banks.hpp"
#include "en/dk/voice_people.hpp"

namespace en::dk::child {

class Reader {
 public:
  // The fault is the word the messages have for it.
  [[nodiscard]] static proto::Expected<Reader, messages::Outcome> open(const std::filesystem::path& executable);

  [[nodiscard]] messages::Ready ready(std::string label, bool lowered) const;
  // Never Open's, which this object is the answer to, nor those of a file of the player's (handed_file.hpp). Nothing the
  // game's files hold makes it throw; an answer that could not be made is a Fault with the question's id.
  [[nodiscard]] messages::Answer answer(const messages::Question& question);

 private:
  template <class T>
  using Read = proto::Expected<T, messages::Outcome>;

  struct Drawn {  // the tiles, and those that the game draws with the whole map found, sorted by tile_key
    MapTiles tiles;
    std::vector<TileName> names;
  };
  struct Table {
    std::int32_t number = 0;
    TextTable table;
  };
  struct Texts {  // the binder's tables point into its bytes, which stay where they are
    TextBinder binder = TextBinder::Items;
    std::vector<std::byte> bytes;
    std::vector<Table> tables;
    std::uint32_t refused = 0;
    // Of a number, in the first of these tables that has a text for it.
    [[nodiscard]] std::optional<std::string> words(std::span<const std::int32_t> in, std::int32_t number) const;
  };

  struct Picture {
    std::string name;
    messages::Outcome why = messages::Outcome::Ok;  // how it reads, and whether it can be shown
    dk::Image image;
  };
  struct OnePack {  // its images point into its bytes, which stay where they are
    std::uint32_t number = 0;
    std::vector<std::byte> bytes;
    std::vector<Picture> pictures;  // kMostImages at most
    std::uint32_t more = 0;
  };

  struct OneModel {  // and one picture of it, whose model, normals and colours stay where they are
    std::uint32_t number = 0;
    dk::Model model;
    ModelNormals normals;
    ModelColours colours;
    messages::View from;  // what the picture is of: its piece, its turn and its tilt
    std::optional<ModelPicture> picture;
  };

  explicit Reader(PlayerGame game) noexcept : game_(std::move(game)) {}

  [[nodiscard]] GameFiles files() const noexcept;
  [[nodiscard]] Read<std::vector<TileName>> whole_tiles() const;  // as the masks have them
  [[nodiscard]] Read<const Drawn*> drawn();
  [[nodiscard]] Read<messages::TileDrawn> draw(const TileName& tile);
  [[nodiscard]] Read<const Texts*> texts(TextBinder binder);
  [[nodiscard]] Read<const Icons*> icons();
  [[nodiscard]] Read<const OnePack*> pack(std::uint32_t number);
  [[nodiscard]] Read<const std::vector<std::uint16_t>*> characters();
  [[nodiscard]] const Materials* materials();
  [[nodiscard]] Read<OneModel*> model(std::uint32_t number);
  [[nodiscard]] messages::Outcome piece_of(MapId map, bool model) const;

  // Answers out of the script of the talk that a question asks for, or tells that there is none.
  template <class Found, class Asked, class Answer>
  [[nodiscard]] messages::Answer of_talk(const Asked& question, Answer&& answer);

  [[nodiscard]] messages::Answer reply(const messages::Check& question);
  [[nodiscard]] messages::Answer reply(const messages::Maps& question);
  [[nodiscard]] messages::Answer reply(const messages::Tile& question);
  [[nodiscard]] messages::Answer reply(const messages::Tables& question);
  [[nodiscard]] messages::Answer reply(const messages::Text& question);
  [[nodiscard]] messages::Answer reply(const messages::Packs& question);
  [[nodiscard]] messages::Answer reply(const messages::Pack& question);
  [[nodiscard]] messages::Answer reply(const messages::Image& question);
  [[nodiscard]] messages::Answer reply(const messages::Small& question);
  [[nodiscard]] messages::Answer reply(const messages::Pictured& question);
  [[nodiscard]] messages::Answer reply(const messages::Models& question);
  [[nodiscard]] messages::Answer reply(const messages::Model& question);
  [[nodiscard]] messages::Answer reply(const messages::View& question);
  [[nodiscard]] messages::Answer reply(const messages::Lines& question);
  [[nodiscard]] messages::Answer reply(const messages::Choices& question);
  [[nodiscard]] messages::Answer reply(const messages::Speakers& question);
  [[nodiscard]] messages::Answer reply(const messages::Says& question);
  [[nodiscard]] messages::Answer reply(const messages::Sound& question);
  [[nodiscard]] messages::Answer reply(const messages::Silence& question);
  [[nodiscard]] messages::Answer reply(const messages::Words& question);
  [[nodiscard]] Read<const VoiceBanks*> banks();
  // The banks once they know how the voices of the talk texts are named, the expansion's among them.
  [[nodiscard]] Read<const VoiceBanks*> named_banks();
  // With whose bodies they are and whose lines: the first look takes every map and every talk.
  [[nodiscard]] Read<VoicePeople*> people();
  // Of the talk sheet, the rows that each talk there is names; read once.
  [[nodiscard]] const std::map<std::uint32_t, std::vector<std::int64_t>>& named();

  PlayerGame game_;
  std::optional<Drawn> drawn_;
  std::optional<Texts> texts_;
  std::optional<Icons> icons_;
  std::optional<OnePack> pack_;
  std::optional<std::vector<std::uint16_t>> characters_;
  std::optional<Materials> materials_;  // none also when they can't be read; asked for once
  bool materials_known_ = false;
  std::unique_ptr<OneModel> model_;
  struct Talks {  // on its own, for a map of the standard library's may throw when it moves
    TalkScripts scripts;
    Standing standing;
    std::optional<std::map<std::uint32_t, std::vector<std::int64_t>>> named;  // of the sheet, by every talk there is
    std::optional<VoiceBanks> banks;
    std::optional<std::vector<std::int32_t>> spoken;  // the talk texts' numbers, once `banks` has learnt their names
    std::optional<VoicePeople> people;
    std::uint32_t unread = 0;           // maps, and talks or binders of them, met on the way to `named` and `people`
  };
  std::unique_ptr<Talks> talks_ = std::make_unique<Talks>();
};

}  // namespace en::dk::child
