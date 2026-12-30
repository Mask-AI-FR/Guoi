// The problems of the project in the order of the list: files with the worst
// ones first, and in each file errors before warnings, then by line.
#pragma once

#include "editor/view.hpp"

#include <map>
#include <string>
#include <vector>

namespace guoi::lsp {

struct FileProblems {
    std::string path;
    std::vector<editor::Mark> marks;
    int errors = 0;
    int warnings = 0;
};

// Hints, such as "this name is not used", only grey out code; they are no problems.
[[nodiscard]] std::vector<FileProblems> in_order(const std::map<std::string, std::vector<editor::Mark>>& problems);

// "2 errors, 1 warning"
[[nodiscard]] std::string counted_problems(int errors, int warnings);

} // namespace guoi::lsp
