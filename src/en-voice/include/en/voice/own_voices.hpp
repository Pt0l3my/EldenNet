#pragma once
// The voice files the player gave to the characters, and to themselves (O277; proposal 0022): whose each is, which one
// is in use, which stretch of it and what that stretch says. A file lies as `<person>\\<number>.wav` in the voices
// folder's `custom`, with the list of them all beside it; it has a number and never the name it came with. Pure, one
// thread's: what is to be written, removed or read is told by take_files(), take_kept() and want().
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/proto/speech.hpp"
#include "en/voice/files.hpp"

namespace en::voice {

inline constexpr std::string_view kPlayerVoice = proto::kPlayerVoice;  // no persona's id

class OwnVoices {
 public:
  static constexpr std::size_t kFilesEach = 20;
  static constexpr std::size_t kWordsMost = 600;  // of a stretch: far more than ten seconds hold

  struct Part {
    Stretch at;
    std::string words;  // what is said there, where the player wrote it
    bool operator==(const Part&) const = default;
  };
  struct File {
    std::uint32_t number = 0;  // among theirs, from 1; one that is gone leaves its number unused
    std::uint32_t length_ms = 0;
    std::vector<Part> parts;  // one at least
    std::uint32_t part = 0;   // the one a voice is made from
    // It is there, and no voice came of it: it couldn't be read, or its stretch gives none. It isn't asked for again
    // until the player does something with it. Not kept in the list: the next start tries it anew.
    bool unread = false;
    bool operator==(const File&) const = default;
  };
  struct Person {
    std::vector<File> files;
    std::uint32_t use = 0;                 // a file's number; 0: none of them
    std::string like;                      // or somebody else's voice, by their id
    std::uint32_t next = 1;                // the next file's number
    std::shared_ptr<const Sample> sample;  // of the file in use, once it has been read
  };

  // Whether a list is one that read_kept() takes. Any other must not be written over: it may be all there is of what
  // the player has told of their files.
  [[nodiscard]] static bool is_list(std::string_view json);
  void read_kept(std::string_view json);
  // A file that lies in somebody's folder, listed or not: its number is given to no other. After read_kept().
  void lies(std::string_view id, std::uint32_t number);
  [[nodiscard]] std::optional<std::string> take_kept();  // whenever it has changed since the last call

  // The player's doings; false, or nothing, where there is nobody or nothing of the kind. A file that is added is in
  // use from then on.
  std::optional<std::uint32_t> add(std::string_view id, VoiceFile file);
  bool use(std::string_view id, std::uint32_t number);
  bool remove(std::string_view id, std::uint32_t number);
  bool next_part(std::string_view id, std::uint32_t number);
  bool say(std::string_view id, std::uint32_t number, std::string_view words);  // what its stretch says
  bool like(std::string_view id, std::string_view other);
  bool none(std::string_view id);  // neither a file nor another's voice: as if the player had chosen nothing
  bool hear(std::string_view id, std::uint32_t number);  // its stretch, once: the sound comes from take_heard()
  [[nodiscard]] std::optional<Sound> take_heard() { return std::exchange(heard_, std::nullopt); }

  // A file whose sound is wanted from the disk, and what was read there. Nothing: it is there and can't be read now,
  // and stays theirs. gone(): it isn't there any more, and is off the list. Only remove() takes a file from the disk.
  struct Want {
    std::string id;
    std::uint32_t number = 0;
    bool operator==(const Want&) const = default;
  };
  [[nodiscard]] std::optional<Want> want() const;
  void told(const Want& of, std::optional<Sound> sound);
  void gone(const Want& of);

  struct Out {
    std::string id;
    std::uint32_t number = 0;
    std::string wav;  // empty: remove it
  };
  [[nodiscard]] std::vector<Out> take_files() { return std::exchange(files_, {}); }

  [[nodiscard]] const Person* person(std::string_view id) const noexcept;
  [[nodiscard]] const File* file(std::string_view id, std::uint32_t number) const noexcept;
  [[nodiscard]] const std::map<std::string, Person, std::less<>>& people() const noexcept { return people_; }
  // Goes up with each change that a page shows, and with each change of whose voice somebody has.
  [[nodiscard]] std::uint64_t change() const noexcept { return change_; }
  [[nodiscard]] std::uint64_t samples_change() const noexcept { return samples_change_; }

  // Everyone's samples with the player's files and choices put in: `game` are those there are without them.
  using Samples = std::map<std::string, std::shared_ptr<const Sample>, std::less<>>;
  void put_into(Samples& game) const;

 private:
  [[nodiscard]] Person* find(std::string_view id) noexcept;
  [[nodiscard]] File* find(std::string_view id, std::uint32_t number) noexcept;
  void changed(bool voice);
  void drop(Person& p, const Want& of);
  void make(Person& p, std::string_view id);

  std::map<std::string, Person, std::less<>> people_;
  std::optional<Want> open_;  // the file whose sound is held: the last one that was read or added
  Sound sound_;
  std::optional<Want> hear_;
  std::optional<Sound> heard_;
  std::vector<Out> files_;
  bool kept_changed_ = false;
  std::uint64_t change_ = 1, samples_change_ = 1;
};

}  // namespace en::voice
