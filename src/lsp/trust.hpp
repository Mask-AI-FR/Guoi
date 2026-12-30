// Some servers run parts of a project to understand it, such as its build
// scripts. A project may come from a stranger, so they wait until somebody said
// once that they trust this folder. Reads and writes the disk: helper threads only.
#pragma once

#include "platform/result.hpp"

#include <filesystem>

namespace guoi::lsp {

// Also true for a folder inside a trusted one.
[[nodiscard]] bool is_trusted(const std::filesystem::path& folder);
[[nodiscard]] platform::Result<platform::Done> trust(const std::filesystem::path& folder);

} // namespace guoi::lsp
