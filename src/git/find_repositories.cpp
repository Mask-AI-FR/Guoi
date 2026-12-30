#include "git/find_repositories.hpp"

#include "git/git_command.hpp"
#include "project/order.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <set>
#include <string_view>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

constexpr int kLevels = 2;
constexpr int kMostFolders = 5000; // somebody may open the whole home folder

bool is_repository(const fs::path& folder) {
    std::error_code error;
    return fs::exists(fs::path(git_folder(folder.string())) / "HEAD", error);
}

// Folders that tools fill by themselves. What lies in them was not written here.
bool is_filled_by_tools(std::string_view name) {
    constexpr std::array<std::string_view, 8> kNames = {"node_modules", "vendor", "target", "dist", "build", "venv", "__pycache__", "bower_components"};
    return name.starts_with('.') || std::find(kNames.begin(), kNames.end(), name) != kNames.end();
}

struct Search {
    std::vector<std::string> roots;
    int looked_at = 0;
};

void look_below(const fs::path& folder, int levels, Search& search) {
    std::error_code error;
    for (fs::directory_iterator entry(folder, fs::directory_options::skip_permission_denied, error), end; !error && entry != end; entry.increment(error)) {
        std::error_code gone; // a folder may vanish while we look; then it is no folder
        if (entry->is_symlink(gone) || !entry->is_directory(gone) || is_filled_by_tools(entry->path().filename().native())) continue;
        if (++search.looked_at > kMostFolders) return;
        if (is_repository(entry->path())) search.roots.push_back(entry->path().string());
        if (levels > 1) look_below(entry->path(), levels - 1, search);
    }
}

bool lies_in(const std::string& path, const std::string& root) { return path.size() > root.size() && path.starts_with(root) && (root == "/" || path[root.size()] == '/'); }

std::string around(const std::string& path, const std::vector<std::string>& roots) {
    std::string out;
    for (const std::string& root : roots) {
        if (lies_in(path, root) && root.size() > out.size()) out = root;
    }
    return out;
}

// Which of these paths the repository was told to leave alone. When Git cannot
// say, none: one repository too many on screen does no harm.
std::set<std::string> ignored_ones(const std::string& root, const std::vector<std::string>& paths) {
    const std::string start = root == "/" ? root : root + "/";
    std::string input;
    // With "./" in front no name can look like one of Git's own patterns. This
    // command does not know the usual way to say that.
    for (const std::string& path : paths) (input += "./" + path.substr(start.size())).push_back('\0');
    const Reply reply = look(root, {.words = {"check-ignore", "-z", "--stdin"}, .input = std::move(input), .environment = {{"GIT_LITERAL_PATHSPECS", "0"}}});
    std::set<std::string> out;
    if (!good(reply)) return out;
    std::string_view rest = reply.output;
    while (!rest.empty()) {
        const std::string_view path = rest.substr(0, rest.find('\0'));
        if (path.starts_with("./")) out.insert(start + std::string(path.substr(2)));
        rest.remove_prefix(std::min(path.size() + 1, rest.size()));
    }
    return out;
}

void drop_ignored(std::vector<std::string>& roots) {
    std::map<std::string, std::vector<std::string>> inside_of;
    for (const std::string& root : roots) {
        if (const std::string outer = around(root, roots); !outer.empty()) inside_of[outer].push_back(root);
    }
    std::set<std::string> ignored;
    for (const auto& [outer, inner] : inside_of) ignored.merge(ignored_ones(outer, inner));
    std::erase_if(roots, [&ignored](const std::string& root) {
        return std::any_of(ignored.begin(), ignored.end(), [&root](const std::string& one) { return root == one || lies_in(root, one); });
    });
}

// The folder itself, or the nearest one above it that does not ignore it.
std::string find_own(const std::string& folder) {
    for (fs::path at = folder; ; at = at.parent_path()) {
        const std::string root = at.string();
        if (is_repository(at)) return root == folder || ignored_ones(root, {folder}).empty() ? root : std::string();
        if (at == at.parent_path()) return {};
    }
}

} // namespace

Found find_repositories(const std::string& folder) {
    Found out;
    out.own = find_own(folder);
    Search search;
    if (!out.own.empty()) search.roots.push_back(out.own);
    look_below(folder, kLevels, search);
    drop_ignored(search.roots);
    out.roots = std::move(search.roots);
    std::sort(out.roots.begin(), out.roots.end(), [](const std::string& a, const std::string& b) {
        const std::string_view name_a = std::string_view(a).substr(a.rfind('/') + 1);
        const std::string_view name_b = std::string_view(b).substr(b.rfind('/') + 1);
        return name_a != name_b ? project::comes_before(name_a, name_b) : a < b;
    });
    return out;
}

} // namespace guoi::git
