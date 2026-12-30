// Opens a downloaded archive with the programs every Linux has (tar, unzip,
// gzip). Nothing it holds may land outside the folder meant for it. Blocks.
#pragma once

#include "lsp/recipe.hpp"
#include "platform/result.hpp"

#include <filesystem>
#include <string>

namespace guoi::lsp {

// `archive` is used up. `into` is a folder for tar and zip, a program otherwise.
[[nodiscard]] platform::Result<platform::Done> unpack(const std::filesystem::path& archive, const Download& download, const std::filesystem::path& into);

// False when something in the folder points out of it, or is no file at all.
[[nodiscard]] bool stays_in_place(const std::filesystem::path& folder);
// False for names such as "/etc/passwd" and "a/../../b", one per line.
[[nodiscard]] bool are_safe_names(const std::string& listing);

} // namespace guoi::lsp
