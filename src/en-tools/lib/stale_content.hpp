// The content compiled into this program against the content folder beside it. Scenes and exports play the built-in
// content, so an engine built before a change of a prompt or a character would play the old one and say nothing.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace en::tools {

// The files whose text differs from the built-in one's (line ends aside), those the folder lacks and new ones of
// a kind the program holds there, by their names inside `content` ("personas/kale.toml"), sorted. None where the
// folder isn't there.
std::vector<std::string> stale_content(const std::filesystem::path& content);

// What `stale_content` finds, as one line for the console; empty where there is nothing to say.
std::string stale_note(const std::vector<std::string>& files);

}  // namespace en::tools
