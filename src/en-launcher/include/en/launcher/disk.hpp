#pragma once
// What a file was given, on the disk itself. Windows holds it back in memory for some seconds, and a rename is on the
// disk earlier: a PC that loses its power just after one may have the new file with nothing in it, and the old one is
// gone. So whatever takes the place of something is asked to be on the disk first.
#include <filesystem>

namespace en::launcher {

// False where the disk can't be asked: the file isn't there, or lies on a stick or a network folder that refuses.
// Nobody needs to stop for that: the file is then as safe as it was before there was this.
bool put_on_disk(const std::filesystem::path& file) noexcept;

}  // namespace en::launcher
