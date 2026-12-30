#include "project/listing.hpp"

#include "platform/files.hpp"
#include "project/order.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>

#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <memory>
#include <string_view>
#include <system_error>
#include <utility>

namespace guoi::project {

namespace {

// More rows than this help nobody, and each one costs memory.
constexpr std::size_t kMostEntries = 200'000;

struct Closer {
    void operator()(DIR* folder) const { ::closedir(folder); }
};

std::string words_for(int code) {
    if (code == EACCES || code == EPERM) return "You are not allowed to look into this folder";
    if (code == ENOENT || code == ENOTDIR) return "This folder no longer exists";
    return "This folder cannot be read: " + std::system_category().message(code);
}

// Says what an entry is. Links are looked through: a link to a folder is a folder.
Entry entry_of(DIR* folder, const dirent& raw) {
    Entry entry;
    entry.name = raw.d_name;
    entry.folder = raw.d_type == DT_DIR;
    entry.link = raw.d_type == DT_LNK;
    if (raw.d_type == DT_DIR || raw.d_type == DT_REG) return entry;
    struct stat info {};
    const bool there = ::fstatat(::dirfd(folder), raw.d_name, &info, 0) == 0;
    entry.folder = there && S_ISDIR(info.st_mode);
    entry.special = !there || (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode));
    return entry;
}

// A link that leads to a folder it is in itself would never end.
bool leads_back(const std::string& path) {
    struct stat info {};
    if (::lstat(path.c_str(), &info) != 0 || !S_ISLNK(info.st_mode)) return false;
    const std::string there = real_path(path);
    const std::string here = real_path(std::filesystem::path(path).parent_path().string());
    return !there.empty() && is_inside(here, there);
}

} // namespace

std::string parent_of(const std::string& path) {
    const std::size_t slash = path.rfind('/');
    return slash == 0 || slash == std::string::npos ? "/" : path.substr(0, slash);
}

std::string name_of(const std::string& path) { return path.substr(path.rfind('/') + 1); }

std::string path_in(const std::string& folder, const std::string& name) { return (folder == "/" ? folder : folder + "/") + name; }

std::string from_root(const std::string& path, const std::string& root) { return path.substr(root == "/" ? 1 : root.size() + 1); }

std::optional<std::string> pasted_path(std::string_view typed, const std::string& root) {
    if (typed.starts_with("./")) return std::string(typed.substr(2));
    std::string path(typed);
    if (typed.starts_with("~/")) path = path_in(platform::home_folder().string(), path.substr(2));
    if (!is_inside(path, root)) return std::nullopt;
    return path == root ? std::string() : from_root(path, root);
}

std::string real_path(const std::string& path) {
    std::error_code error;
    const std::filesystem::path real = std::filesystem::canonical(path, error);
    return error ? std::string() : real.string();
}

bool is_inside(std::string_view path, std::string_view folder) {
    if (!path.starts_with(folder)) return false;
    return path.size() == folder.size() || folder.ends_with('/') || path[folder.size()] == '/';
}

Listing read_folder(const std::string& path, const RulesPtr& above) {
    Listing out;
    out.rules = above;
    if (leads_back(path)) {
        out.trouble = "This link leads back to a folder above it";
        return out;
    }
    const std::unique_ptr<DIR, Closer> folder(::opendir(path.c_str()));
    if (!folder) {
        out.trouble = words_for(errno);
        return out;
    }
    while (const dirent* raw = ::readdir(folder.get())) {
        const std::string_view name = raw->d_name;
        if (name == "." || name == "..") continue;
        if (name == ".git") {
            out.marks.repository = true;
            continue;
        }
        if (name == ".gitignore") out.marks.gitignore = raw->d_type != DT_LNK && raw->d_type != DT_DIR;
        if (out.entries.size() == kMostEntries) {
            out.trouble = "This folder has too many files to show them all";
            break;
        }
        out.entries.push_back(entry_of(folder.get(), *raw));
    }
    out.rules = above->inside(path, out.marks);
    const std::string start = path == "/" ? path : path + "/";
    for (Entry& entry : out.entries) {
        entry.path = start + entry.name;
        entry.ignored = out.rules->hides(entry.path, entry.folder);
    }
    std::sort(out.entries.begin(), out.entries.end(), [](const Entry& a, const Entry& b) {
        return a.folder != b.folder ? a.folder : comes_before(a.name, b.name);
    });
    return out;
}

} // namespace guoi::project
