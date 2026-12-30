// Gets a server from the internet, after somebody clicked on Install. All of it
// goes into a new folder that takes its place only when everything is right, so
// a broken download leaves nothing behind.
#pragma once

#include "lsp/recipe.hpp"
#include "platform/result.hpp"
#include "platform/tasks.hpp"

#include <filesystem>
#include <functional>
#include <string>

namespace guoi::lsp {

// Blocks for as long as it takes: only on a thread of its own. `step` hears what
// is happening, such as "Downloading 12 of 34 MB".
[[nodiscard]] platform::Result<platform::Done> install(const Recipe& recipe, const std::filesystem::path& home, const platform::Cancel& cancel,
                                                       const std::function<void(const std::string& step)>& step);

// Takes a server away again, and what is left of its older versions.
[[nodiscard]] platform::Result<platform::Done> uninstall(const Recipe& recipe, const std::filesystem::path& home);

// "34 MB", "900 KB"
[[nodiscard]] std::string shown_size(std::uint64_t bytes);

} // namespace guoi::lsp
