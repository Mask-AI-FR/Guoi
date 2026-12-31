// Detecting how Guoi is installed, checking GitHub for a newer release, and
// downloading, verifying and installing it. Blocks: run on helper threads only.
#pragma once

#include "platform/result.hpp"
#include "platform/tasks.hpp"
#include "window/release_info.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace guoi::window {

// Current executable path with any Linux " (deleted)" suffix stripped.
[[nodiscard]] std::filesystem::path own_executable();

// How this copy of Guoi was installed: Arch package, Debian package, writable
// tarball/prefix, or a build/read-only copy that updates manually.
[[nodiscard]] InstallKind detect_install(const std::filesystem::path& exe_path);

struct ReleaseCheck {
    std::optional<ReleaseInfo> release;
    std::string error; // empty when GitHub answered cleanly
};
[[nodiscard]] ReleaseCheck fetch_latest_release(std::string_view current_version);

struct InstallOutcome {
    enum class Status { done, needs_terminal, cancelled, failed };
    Status status = Status::failed;
    std::string detail;               // error message, or the terminal command when needs_terminal
    std::filesystem::path staging;    // kept for cleanup when needs_terminal
};

struct InstallRequest {
    ReleaseInfo release;
    InstallKind kind = InstallKind::manual;
    std::filesystem::path exe_path;
};

[[nodiscard]] InstallOutcome download_and_install(const InstallRequest& request, const platform::Cancel& cancel,
                                                  const std::function<void(const std::string&)>& step);

// Atomically swaps Guoi's own files from an unpacked archive tree into `prefix`
// (such as ~/.local or a standalone folder), rolling back on any failure.
[[nodiscard]] platform::Result<platform::Done> install_archive_tree(const std::filesystem::path& unpacked,
                                                                    const std::filesystem::path& prefix);

} // namespace guoi::window
