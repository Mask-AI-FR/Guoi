// The folders somebody trusts. Some language servers run parts of a project to
// understand it, and Git starts the programs a folder names. A project may come
// from a stranger, so both wait until somebody said once that they trust it.
// Reads and writes the disk: helper threads only, where nothing else is said.
#pragma once

#include "platform/result.hpp"

#include <filesystem>

namespace guoi::settings {

// Also true for a folder inside a trusted one.
[[nodiscard]] bool is_trusted(const std::filesystem::path& folder);
[[nodiscard]] platform::Result<platform::Done> trust(const std::filesystem::path& folder);

// The home folder, or one that it is in. A yes for that would be a yes for
// everything somebody ever downloaded, so ask about a smaller place.
[[nodiscard]] bool holds_home(const std::filesystem::path& folder);

// Goes up with every new yes. Who waits for one sees that it is time to look
// again, also when another part of Guoi asked. Any thread.
[[nodiscard]] int yes_count();

} // namespace guoi::settings
