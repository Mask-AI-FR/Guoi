#include "window/folder_content.hpp"

#include "platform/files.hpp"

#include <unistd.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <utility>

namespace guoi::window {

namespace {

namespace fs = std::filesystem;

char small(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

std::string small(std::string_view words) {
    std::string out(words);
    std::ranges::transform(out, out.begin(), [](char c) { return small(c); });
    return out;
}

// "part 2" before "part 10", as people count.
bool comes_before(const std::string& a, const std::string& b) {
    std::size_t i = 0;
    std::size_t j = 0;
    const auto is_digit = [](char c) { return c >= '0' && c <= '9'; };
    while (i < a.size() && j < b.size()) {
        if (is_digit(a[i]) && is_digit(b[j])) {
            const auto number = [&is_digit](const std::string& text, std::size_t& at) {
                while (at < text.size() && text[at] == '0') ++at;
                const std::size_t from = at;
                while (at < text.size() && is_digit(text[at])) ++at;
                return text.substr(from, at - from);
            };
            const std::string left = number(a, i);
            const std::string right = number(b, j);
            if (left.size() != right.size()) return left.size() < right.size();
            if (left != right) return left < right;
            continue;
        }
        if (small(a[i]) != small(b[j])) return small(a[i]) < small(b[j]);
        ++i;
        ++j;
    }
    return a.size() - i < b.size() - j;
}

std::string reason_of(const std::error_code& error) {
    if (error == std::errc::permission_denied) return "You are not allowed to look into this folder";
    if (error == std::errc::no_such_file_or_directory) return "There is no such folder";
    if (error == std::errc::not_a_directory) return "This is a file, not a folder";
    return error.message();
}

std::string trimmed(std::string_view words) {
    const std::size_t first = words.find_first_not_of(" \t");
    return first == std::string_view::npos ? std::string() : std::string(words.substr(first));
}

// The folders of the desktop have names in the language of the person:
// "Bureau", "Téléchargements". They stand in this file as XDG_DESKTOP_DIR="$HOME/Bureau".
std::string named_folder(const std::string& settings, std::string_view name, const std::string& home) {
    const std::string key = "XDG_" + std::string(name) + "_DIR=\"";
    const std::size_t at = settings.find(key);
    if (at == std::string::npos) return {};
    const std::size_t from = at + key.size();
    std::string path = settings.substr(from, settings.find('"', from) - from);
    if (path.starts_with("$HOME")) path = home + path.substr(5);
    while (path.size() > 1 && path.ends_with('/')) path.pop_back();
    return path;
}

} // namespace

FolderContent read_folder(const std::string& path) {
    FolderContent out{path, {}, {}};
    std::error_code error;
    fs::directory_iterator at(path, error);
    if (error) {
        out.trouble = reason_of(error);
        return out;
    }
    for (; at != fs::directory_iterator(); at.increment(error)) {
        if (error) break; // what was read so far is still worth showing
        std::error_code ignored; // a link that leads nowhere is shown as a file
        out.entries.push_back({at->path().filename().string(), at->is_directory(ignored)});
    }
    std::ranges::sort(out.entries, [](const FolderEntry& a, const FolderEntry& b) {
        return a.folder != b.folder ? a.folder : comes_before(a.name, b.name);
    });
    return out;
}

TypedPath cut_path(std::string_view typed, const std::string& home) {
    std::string path = trimmed(typed);
    if (path == "~") path = home + "/";
    else if (path.starts_with("~/")) path = home + path.substr(1);
    else if (!path.starts_with('/')) path = home + "/" + path;
    const std::size_t slash = path.rfind('/');
    // Also takes out "..", so going up is one more way to type.
    std::string folder = fs::path(path.substr(0, slash + 1)).lexically_normal().string();
    while (folder.size() > 1 && folder.ends_with('/')) folder.pop_back();
    return {std::move(folder), path.substr(slash + 1)};
}

std::string from_last_beginning(const std::string& typed) {
    const auto behind = [&typed](std::string_view sign) {
        const std::size_t at = typed.rfind(sign);
        return at == std::string::npos ? 0 : at + 1;
    };
    return typed.substr(std::max(behind("//"), behind("/~/")));
}

bool has_own_ending(const std::string& before, const std::string& now, const std::string& suggested) {
    if (suggested.empty() || !before.ends_with(suggested) || !now.ends_with(suggested)) return false;
    const std::string_view old_name(before.data(), before.size() - suggested.size());
    const std::string_view name(now.data(), now.size() - suggested.size());
    const std::size_t dot = name.rfind('.');
    const auto same = static_cast<std::size_t>(std::ranges::mismatch(old_name, name).in2 - name.begin());
    if (dot == std::string_view::npos || dot < same) return false; // no dot, or not a new one
    // With the end of the old name behind it, it is a dot in the middle of a name.
    const std::string_view behind = name.substr(dot + 1);
    return behind.empty() || !old_name.ends_with(behind);
}

std::string joined(const std::string& folder, const std::string& name) { return folder.ends_with('/') ? folder + name : folder + "/" + name; }

std::string folder_above(const std::string& folder) {
    const std::string above = fs::path(folder).parent_path().string();
    return above.empty() ? "/" : above;
}

std::vector<FolderEntry> fitting(const std::vector<FolderEntry>& entries, const std::string& name) {
    std::vector<FolderEntry> starts;
    std::vector<FolderEntry> inside;
    const std::string wanted = small(name);
    for (const FolderEntry& entry : entries) {
        if (entry.name.starts_with('.') && !name.starts_with('.')) continue;
        const std::string there = small(entry.name);
        if (there.starts_with(wanted)) starts.push_back(entry);
        else if (there.find(wanted) != std::string::npos) inside.push_back(entry);
    }
    starts.insert(starts.end(), inside.begin(), inside.end());
    return starts;
}

std::vector<KnownPlace> known_places(const std::vector<std::string>& before) {
    std::vector<KnownPlace> out;
    std::error_code error;
    const auto add = [&](const std::string& path, std::string words, std::string icon) {
        const bool known = std::ranges::any_of(out, [&](const KnownPlace& place) { return place.path == path; });
        if (path.empty() || known || !fs::is_directory(path, error)) return;
        out.push_back({words.empty() ? fs::path(path).filename().string() : std::move(words), std::move(icon), path});
    };
    const std::string home = platform::home_folder().string();
    add(home, "Home", "Home");
    std::size_t parents = 0;
    for (const std::string& project : before) {
        if (parents == 3) break;
        const std::size_t known = out.size();
        add(folder_above(project), {}, "Folder");
        parents += out.size() - known;
    }
    const auto settings = platform::read_file(platform::config_folder().parent_path() / "user-dirs.dirs", 1u << 16);
    if (settings) {
        for (const std::string_view name : {"DESKTOP", "DOCUMENTS", "DOWNLOAD"}) add(named_folder(*settings, name, home), {}, "Folder");
    }
    add("/", "This computer", "Computer");
    // Where Linux puts disks and sticks that were plugged in.
    const char* user = std::getenv("USER");
    for (const std::string& above : {"/run/media/" + std::string(user ? user : ""), std::string("/mnt")}) {
        for (const fs::directory_entry& disk : fs::directory_iterator(above, error)) add(disk.path().string(), {}, "HardDrive");
    }
    return out;
}

} // namespace guoi::window
