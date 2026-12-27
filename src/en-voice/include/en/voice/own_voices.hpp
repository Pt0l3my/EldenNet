#pragma once
// The player's own voices (O277; proposal 0022): one collection of voice files for everybody, and whose voice each
// character, and the player, speaks with instead of their own. A file is a voice by its name, with the stretch that is
// used of it and what that stretch says; anybody may be given it, and more than one. It lies as `<name> (<number>).wav`
// in the voices folder's `custom`, with the list of them all beside it. Those that an EldenNet before this one kept for
// each character (`<person>\<number>.wav` there) stay where they lie and are voices of the collection.
//
// Pure, one thread's: what is to be written, removed or read is told by take_files(), take_kept() and want().
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
  static constexpr std::size_t kFilesMost = 200;
  static constexpr std::size_t kNameMost = 60;    // bytes of a voice's name
  static constexpr std::size_t kWordsMost = 600;  // of a stretch: far more than ten seconds hold

  struct Part {
    Stretch at;
    std::string words;  // what is said there, where the player wrote it
    bool operator==(const Part&) const = default;
  };
  struct File {
    std::uint32_t number = 0;  // from 1; one that is gone leaves its number unused
    std::string name;          // as the pages call it: the file's own, and no other voice's
    std::string at;            // where it lies, below `custom`
    std::uint32_t length_ms = 0;
    std::vector<Part> parts;  // one at least
    std::uint32_t part = 0;   // the one a voice is made from
    // It is there, and no voice came of it: it couldn't be read, or its stretch gives none. It isn't asked for again
    // until the player does something with it. Not kept in the list: the next start tries it anew.
    bool unread = false;
    std::shared_ptr<const Sample> sample;  // of its part, once it has been read for somebody who speaks from it
  };
  struct Person {
    std::uint32_t use = 0;  // the file they were given, by its number; 0: none
    bool on = false;        // whether they speak from it
    std::string like;       // without it: somebody else's voice, by their id
    bool operator==(const Person&) const = default;
  };

  // Whether a list is one that read_kept() takes. Any other must not be written over: it may be all there is of what
  // the player has told of their files.
  [[nodiscard]] static bool is_list(std::string_view json);
  void read_kept(std::string_view json);
  // A sound that lies in the folder, listed or not: no file of ours gets its name. After read_kept().
  void lies(std::string_view file_name);
  [[nodiscard]] std::optional<std::string> take_kept();  // whenever it has changed since the last call

  // The collection. A file that is added is nobody's voice yet: it is called by its own name, without its ending and
  // what no file's name can hold, and with a number where another has that name. Nothing where there is no room.
  std::optional<std::uint32_t> add(VoiceFile file, std::string_view name);
  bool remove(std::uint32_t number);  // from the disk too; whoever spoke from it has their own voice again
  bool next_part(std::uint32_t number);
  bool say(std::uint32_t number, std::string_view words);  // what its stretch says
  bool hear(std::uint32_t number);  // its stretch, once: the sound comes from take_heard()
  [[nodiscard]] std::optional<Sound> take_heard() { return std::exchange(heard_, std::nullopt); }

  // Who speaks with what; false where there is nobody or nothing of the kind.
  bool choose(std::string_view id, std::uint32_t number);  // and they speak from it at once
  bool turn(std::string_view id, bool on);                 // the file they were given, on and off
  bool take_off(std::string_view id);                      // they have none any more; the file stays
  bool like(std::string_view id, std::string_view other);  // the file they were given is off then
  bool none(std::string_view id);  // neither a file nor another's voice: the one they were given is off

  // A file whose sound is wanted from the disk, by its number, and what was read there. Nothing: it is there and can't
  // be read now, and stays. gone(): it isn't there any more, and is off the list. Only remove() takes one from the disk.
  [[nodiscard]] std::optional<std::uint32_t> want() const;
  void told(std::uint32_t number, std::optional<Sound> sound);
  void gone(std::uint32_t number);

  struct Out {
    std::uint32_t number = 0;
    std::string at;
    std::string wav;  // empty: remove it
  };
  [[nodiscard]] std::vector<Out> take_files() { return std::exchange(out_, {}); }

  [[nodiscard]] const std::vector<File>& files() const noexcept { return files_; }
  [[nodiscard]] const File* file(std::uint32_t number) const noexcept;
  [[nodiscard]] const Person* person(std::string_view id) const noexcept;
  [[nodiscard]] const std::map<std::string, Person, std::less<>>& people() const noexcept { return people_; }
  // Goes up with each change that a page shows, and with each change of whose voice somebody has.
  [[nodiscard]] std::uint64_t change() const noexcept { return change_; }
  [[nodiscard]] std::uint64_t samples_change() const noexcept { return samples_change_; }

  // Everyone's samples with the player's files and choices put in: `game` are those there are without them.
  using Samples = std::map<std::string, std::shared_ptr<const Sample>, std::less<>>;
  void put_into(Samples& game) const;

 private:
  [[nodiscard]] File* find(std::uint32_t number) noexcept;
  [[nodiscard]] Person* find(std::string_view id) noexcept;
  [[nodiscard]] Person* one(std::string_view id);  // made where there is room for one more
  [[nodiscard]] bool spoken(std::uint32_t number) const noexcept;
  [[nodiscard]] std::string free_name(std::string_view name) const;
  [[nodiscard]] std::optional<std::uint32_t> free_number() const;
  void changed(bool voice);
  void drop(std::uint32_t number);
  void make(File& f);
  void rest();

  std::vector<File> files_;  // by their numbers
  std::map<std::string, Person, std::less<>> people_;
  std::uint32_t next_ = 1;
  std::set<std::uint32_t> lying_;  // the numbers of the names in the folder (lies())
  std::uint32_t open_ = 0;  // the file whose sound is held: the last one that was read or added
  Sound sound_;
  std::uint32_t hear_ = 0;
  std::optional<Sound> heard_;
  std::vector<Out> out_;
  bool kept_changed_ = false;
  std::uint64_t change_ = 1, samples_change_ = 1;
};

}  // namespace en::voice
