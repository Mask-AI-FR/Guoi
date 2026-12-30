#include "lsp/project_folder.hpp"

#include "lsp/watched_files.hpp"
#include "platform/files.hpp"

#include <algorithm>

namespace guoi::lsp {

namespace fs = std::filesystem;

namespace {

constexpr int kMostEntries = 2000;

bool holds(const fs::path& folder, const std::string& mark) {
    std::error_code error; // what cannot be read holds nothing
    if (mark.find('*') == std::string::npos) return fs::exists(folder / mark, error);
    int seen = 0;
    for (fs::directory_iterator entry(folder, error), end; !error && entry != end && ++seen < kMostEntries; entry.increment(error)) {
        if (matches_glob(mark, entry->path().filename().string())) return true;
    }
    return false;
}

bool holds_any(const fs::path& folder, const std::vector<std::string>& marks) {
    return std::any_of(marks.begin(), marks.end(), [&folder](const std::string& mark) { return holds(folder, mark); });
}

bool is_inside(const fs::path& path, const fs::path& folder) {
    return !folder.empty() && std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
}

// The home folder, and everything it is in.
bool is_too_much(const fs::path& folder) { return is_inside(platform::home_folder(), folder); }

std::vector<std::string> packages_in(const fs::path& folder) {
    std::vector<std::string> out;
    for (const char* name : {".venv", "venv", "env"}) {
        std::error_code error; // no packages then
        for (fs::directory_iterator entry(folder / name / "lib", error), end; !error && entry != end; entry.increment(error)) {
            const fs::path packages = entry->path() / "site-packages";
            std::error_code missing; // of this one, the next may have them
            if (entry->path().filename().string().starts_with("python") && fs::is_directory(packages, missing)) out.push_back(packages.string());
        }
    }
    return out;
}

} // namespace

std::string project_folder(const fs::path& root, const fs::path& file, const std::vector<std::string>& marks) {
    if (is_inside(file, root)) {
        fs::path folder = root;
        const fs::path rest = file.parent_path().lexically_relative(root);
        if (!is_too_much(folder) && holds_any(folder, marks)) return folder.string();
        for (const fs::path& part : rest) {
            if (part == ".") continue;
            folder /= part;
            if (!is_too_much(folder) && holds_any(folder, marks)) return folder.string();
        }
    }
    return root.empty() || is_too_much(root) ? std::string() : root.string();
}

Packages python_packages(const fs::path& root, const fs::path& file) {
    for (fs::path folder = file.parent_path(); is_inside(folder, root); folder = folder.parent_path()) {
        std::vector<std::string> found = packages_in(folder);
        if (!found.empty()) return {is_too_much(folder) ? std::string() : folder.string(), std::move(found)};
        if (folder == folder.parent_path()) break;
    }
    return {};
}

} // namespace guoi::lsp
