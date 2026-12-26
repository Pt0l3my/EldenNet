// What a file was given, asked to be on the disk (disk.hpp), and what goes on where the disk can't be asked. That a
// loss of power leaves the old or the new one can't be shown here.
#include <doctest.h>

#include "en/launcher/disk.hpp"
#include "en/launcher/release_folder.hpp"
#include "support.hpp"

namespace fs = std::filesystem;
using namespace en::launcher;
using namespace en::launcher::test;

TEST_CASE("a file is asked to be on the disk, and one that isn't there can't be") {
  const TempDir dir;
  write_file(dir.path() / "a.toml", "a = 1");
  CHECK(put_on_disk(dir.path() / "a.toml"));
  CHECK(read_file(dir.path() / "a.toml") == "a = 1");
  CHECK_FALSE(put_on_disk(dir.path() / "b.toml"));
  CHECK_FALSE(fs::exists(dir.path() / "b.toml"));
}

TEST_CASE("a folder of a release goes in place, too, where one of its files can't be asked to be on the disk") {
  const TempDir dir;
  const fs::path carried = dir.path() / "carried";
  write_file(carried / "list", "one two");
  write_file(carried / "one", "new one");
  write_file(carried / "two", "new two");
  ReleaseFolder to;
  to.folder = dir.path() / "place";
  to.marker = "list";
  to.incoming = "incoming";
  to.aside = "aside";
  to.listed = [](const fs::path&) { return std::vector<std::string>{"one", "two"}; };
  write_file(to.folder / "list", "one two");
  write_file(to.folder / "one", "old one");
  // Gone between the check and the disk: the one way of refusing that every system has.
  const Replaced done = put_in_place(to, carried, {"one", "two"}, [](const fs::path& incoming) {
    const bool whole = read_file(incoming / "one") == "new one" && read_file(incoming / "two") == "new two";
    fs::remove(incoming / "two");
    return whole;
  });
  CHECK(std::string(done.failed_at).empty());
  CHECK(done.aside.empty());
  CHECK(read_file(to.folder / "one") == "new one");
  CHECK_FALSE(fs::exists(dir.path() / "incoming"));
  CHECK_FALSE(fs::exists(dir.path() / "aside"));
}
