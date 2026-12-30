#include "lsp/problems_order.hpp"

#include <algorithm>
#include <tuple>

namespace guoi::lsp {

namespace {

using Level = editor::Mark::Level;

std::string counted(int count, const char* one, const char* many) { return std::to_string(count) + " " + (count == 1 ? one : many); }

} // namespace

std::vector<FileProblems> in_order(const std::map<std::string, std::vector<editor::Mark>>& problems) {
    std::vector<FileProblems> out;
    for (const auto& [path, marks] : problems) {
        FileProblems file{.path = path, .marks = {}};
        std::copy_if(marks.begin(), marks.end(), std::back_inserter(file.marks), [](const editor::Mark& mark) { return mark.level != Level::hint; });
        if (file.marks.empty()) continue;
        std::stable_sort(file.marks.begin(), file.marks.end(), [](const editor::Mark& a, const editor::Mark& b) { return std::tie(a.level, a.range.start) < std::tie(b.level, b.range.start); });
        const auto count = [&file](Level level) { return static_cast<int>(std::count_if(file.marks.begin(), file.marks.end(), [level](const editor::Mark& mark) { return mark.level == level; })); };
        file.errors = count(Level::error);
        file.warnings = count(Level::warning);
        out.push_back(std::move(file));
    }
    // The map is in the order of the paths, which stays for files that are as bad.
    std::stable_sort(out.begin(), out.end(), [](const FileProblems& a, const FileProblems& b) { return a.marks.front().level < b.marks.front().level; });
    return out;
}

std::string counted_problems(int errors, int warnings) {
    if (errors == 0 && warnings == 0) return "No errors";
    if (warnings == 0) return counted(errors, "error", "errors");
    if (errors == 0) return counted(warnings, "warning", "warnings");
    return counted(errors, "error", "errors") + ", " + counted(warnings, "warning", "warnings");
}

} // namespace guoi::lsp
