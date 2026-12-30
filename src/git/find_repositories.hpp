// Where the repositories of an opened folder are: the folder itself, the one it
// lies in, and those up to two levels below.
#pragma once

#include <string>
#include <vector>

namespace guoi::git {

struct Found {
    std::vector<std::string> roots; // by name
    std::string own;                // the one the folder is, or lies in; may be empty
};

// Reads folders and asks Git what is ignored. Helper threads only.
[[nodiscard]] Found find_repositories(const std::string& folder);

} // namespace guoi::git
