// What the "open" dialog knows about folders. No drawing here.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::window {

struct FolderEntry {
    std::string name;
    bool folder = false;
    friend bool operator==(const FolderEntry&, const FolderEntry&) = default;
};
struct FolderContent {
    std::string path;
    std::vector<FolderEntry> entries; // folders first, then by name
    std::string trouble;              // why it cannot be shown, in plain words
};
// Blocks: helper threads only.
[[nodiscard]] FolderContent read_folder(const std::string& path);

// What stands in the path field: the folder to show, and the start of a name in it.
struct TypedPath {
    std::string folder; // full, without a slash at the end (but "/")
    std::string name;
    friend bool operator==(const TypedPath&, const TypedPath&) = default;
};
[[nodiscard]] TypedPath cut_path(std::string_view typed, const std::string& home);
// The field begins with a folder already. Whoever types or pastes "/etc/hosts"
// or "~/Music" behind it means that place, so a path may begin anew.
[[nodiscard]] std::string from_last_beginning(const std::string& typed);
// While saving, the ending in the field is only a suggestion. Whoever types or
// pastes an ending in front of it ("oven.py" before ".txt") means that one, not
// both. `before` and `now` are the name before and after the change.
[[nodiscard]] bool has_own_ending(const std::string& before, const std::string& now, const std::string& suggested);
[[nodiscard]] std::string joined(const std::string& folder, const std::string& name);
[[nodiscard]] std::string folder_above(const std::string& folder);

// The entries that fit a name being typed: those that start with it, then those
// with it inside. Names with a dot in front show only when a dot is typed.
[[nodiscard]] std::vector<FolderEntry> fitting(const std::vector<FolderEntry>& entries, const std::string& name);

// Folders to jump to. `before` holds projects opened earlier: the folders they
// lie in are where the next one probably is.
struct KnownPlace {
    std::string words;
    std::string icon;
    std::string path;
};
// Blocks: helper threads only.
[[nodiscard]] std::vector<KnownPlace> known_places(const std::vector<std::string>& before);

} // namespace guoi::window
