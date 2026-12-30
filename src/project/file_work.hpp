// Making, renaming and moving files and folders. Nothing is ever overwritten.
// All of it touches the disk: helper threads only.
#pragma once

#include "platform/result.hpp"

#include <string>
#include <string_view>

namespace guoi::project {

// An empty file or a folder. Makes the folders above it when they are missing.
[[nodiscard]] platform::Result<platform::Done> make_file(const std::string& path);
[[nodiscard]] platform::Result<platform::Done> make_folder(const std::string& path);
// A new name, a new place, or both. Refuses when something is there already.
[[nodiscard]] platform::Result<platform::Done> move_file(const std::string& from, const std::string& to);

// What is wrong with a typed name, in words for the screen; empty when it can be
// used. `folders` allows "a/b/c.txt", which makes the folders a and b.
[[nodiscard]] std::string trouble_with_name(std::string_view name, bool folders);

} // namespace guoi::project
