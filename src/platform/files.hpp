// Reading, writing and moving files, and where the app keeps its own.
#pragma once

#include "platform/result.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::platform {

namespace fs = std::filesystem;

// Bigger files are refused: they would fill the memory of the computer.
inline constexpr std::uintmax_t kLargestFile = 512ull * 1024 * 1024;

[[nodiscard]] Result<std::string> read_file(const fs::path& path, std::uintmax_t largest = kLargestFile);
// Only its first bytes, to see what a big file is.
[[nodiscard]] Result<std::string> read_start(const fs::path& path, std::size_t most);

// Writes a new file next to the old one and swaps them, so a crash or a full
// disk never leaves half a file. Keeps the permissions and the group, and follows
// a link to the file it points to. Where a new file would lose something, such as
// its owner or a second name, the old one is written over once the new text is
// safe beside it. Makes missing folders.
[[nodiscard]] Result<Done> write_file(const fs::path& path, std::string_view bytes);
// The same for the files people work on, where another program may write at any
// moment. With `known` only the file that has this stamp is replaced (0: none may
// be there). That is looked at right before, since a busy disk takes long to get
// the new text safe. Gives the stamp of what was written here, so whatever comes a
// moment later has another one. 0: it was not that file, and it stays as it is.
[[nodiscard]] Result<std::uint64_t> replace_file(const fs::path& path, std::string_view bytes, std::optional<std::uint64_t> known);
// The same for what the app keeps for itself, such as the names of the user's
// projects: new files and folders can only be read by the user. Many computers
// let everybody look into a home folder.
[[nodiscard]] Result<Done> write_private_file(const fs::path& path, std::string_view bytes);

// What lies in a folder, in no order. Nothing when it cannot be read, and what
// was read so far when that breaks off, such as on a disk that is pulled out.
[[nodiscard]] std::vector<fs::directory_entry> entries_in(const fs::path& folder);

// Changes when the file changes on disk. 0 when there is no such file.
[[nodiscard]] std::uint64_t stamp(const fs::path& path);

// Moves a file or folder to the desktop's trash, where it can be taken back. On
// another disk than the home folder, to the trash of that disk.
[[nodiscard]] Result<Done> move_to_trash(const fs::path& path);
// Puts a copy of a file there, before something replaces the file.
[[nodiscard]] Result<Done> copy_to_trash(const fs::path& path);

[[nodiscard]] fs::path home_folder();
[[nodiscard]] fs::path config_folder(); // ~/.config/guoi
[[nodiscard]] fs::path data_folder();   // ~/.local/share/guoi
[[nodiscard]] fs::path state_folder();  // ~/.local/state/guoi
[[nodiscard]] fs::path cache_folder();  // ~/.cache/guoi

// What came with the app: icons, language files, parsers.
[[nodiscard]] fs::path resource_folder();

// "~/project/file" for a path inside the home folder.
[[nodiscard]] std::string shown(const fs::path& path);

} // namespace guoi::platform
