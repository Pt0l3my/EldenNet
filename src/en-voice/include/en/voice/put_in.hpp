#pragma once
// Sound files that the player puts into a character's folder by hand (O277; proposal 0022 §3): which of them is to be
// taken next, and when to look. While somebody's page is open their folder is looked at every two seconds; a file is
// taken once it stands as it stood at the look before, for one that is still being copied grows. One that couldn't be
// taken is left alone until it changes, or the game starts again. Pure: the DLL looks, reads and moves.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace en::voice {

class PutIn {
 public:
  static constexpr std::uint64_t kEveryMs = 2'000;
  static constexpr std::size_t kMost = 200;  // files looked at in one folder
  static constexpr std::size_t kTriedMost = 1'000;
  struct File {
    std::wstring name;
    std::uint64_t size = 0;
    std::uint64_t written = 0;  // by the disk's clock, whatever its unit
    bool operator==(const File&) const = default;
  };

  // Whether a file in a character's folder is one that the player put there: a sound file by its ending, and none of
  // EldenNet's own, which are called by numbers.
  [[nodiscard]] static bool theirs(std::wstring_view name) noexcept;

  // Whose folder is to be looked at now, `person` being the one whose page is open (empty for none); once in kEveryMs,
  // and at once for another person.
  [[nodiscard]] std::optional<std::string> look(std::string_view person, std::uint64_t now);
  // What stands there: the file to be taken now, if one is; by name, one at a time.
  [[nodiscard]] std::optional<File> seen(std::string_view person, std::vector<File> files);
  // It was taken, or couldn't be: not to be asked for again as it is.
  void tried(std::string_view person, File file);
  // It couldn't be taken for now (nobody was there to read it): asked for again after a while.
  void later(std::uint64_t now) noexcept { rests_until_ = now + 30'000; }

 private:
  struct Tried {
    std::string person;
    File file;
  };
  std::string person_;
  std::uint64_t next_ = 0, rests_until_ = 0;
  std::vector<File> before_;  // of person_
  std::vector<Tried> tried_;
};

}  // namespace en::voice
