// Where the project of a file begins. Reads folders: helper threads only.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace guoi::lsp {

// The outermost folder inside `root` that holds one of the `marks`, such as
// "go.mod" or "*.sln". One server then sees all parts of the project. Without a
// mark it is `root` itself. Empty when that would be the home folder or more: a
// server would read everything a person owns.
[[nodiscard]] std::string project_folder(const std::filesystem::path& root, const std::filesystem::path& file, const std::vector<std::string>& marks);

struct Packages {
    std::string owner; // the folder that has them; empty without any, or when it would be the home folder
    std::vector<std::string> folders;
};

// Where the packages for a Python file are: in a folder such as .venv next to
// it or further up, inside `root`. The server can read them there without
// running the Python inside.
[[nodiscard]] Packages python_packages(const std::filesystem::path& root, const std::filesystem::path& file);

} // namespace guoi::lsp
