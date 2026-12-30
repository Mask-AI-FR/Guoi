#include "project/news.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace guoi::project {

namespace {

// The folder whose rules this file changes. Empty for all other files.
std::string rules_changed_in(const std::string& path) {
    for (const std::string_view name : {"/.gitignore", "/.git", "/.git/info/exclude"}) {
        if (path.ends_with(name)) return path.size() == name.size() ? "/" : path.substr(0, path.size() - name.size());
    }
    return {};
}

// The folders whose rules are not what they were.
std::set<std::string> other_rules_in(const Watcher::News& news) {
    std::set<std::string> folders;
    for (const auto* paths : {&news.moved, &news.written}) {
        for (const std::string& path : *paths) {
            if (const std::string folder = rules_changed_in(path); !folder.empty()) folders.insert(folder);
        }
    }
    return folders;
}

bool inside_git(const std::string& path) { return path.ends_with("/.git") || path.find("/.git/") != std::string::npos; }

} // namespace

void add_news(Watcher::News& all, Watcher::News more) {
    std::move(more.moved.begin(), more.moved.end(), std::back_inserter(all.moved));
    std::move(more.written.begin(), more.written.end(), std::back_inserter(all.written));
    all.lost = all.lost || more.lost;
}

Update Reader::take_in(const Watcher::News& news) {
    Update update;
    const bool other_root = std::ranges::find(news.moved, root) != news.moved.end();
    // The project went, or came back: what is watched is not the folder of this name.
    if (other_root) watcher.forget(parent_of(root));
    if (news.lost || other_root) {
        rescan(root);
        update.stale.push_back(root);
        look_into(root, {}, update); // the rest follows, but this is on screen
        return update;
    }
    std::map<std::string, std::vector<std::string>> moved_in;
    for (const std::string& path : news.moved) {
        if (is_inside(path, root) && !inside_git(path)) moved_in[parent_of(path)].push_back(path);
    }
    for (const auto& [folder, moved] : moved_in) look_into(folder, moved, update);
    for (const std::string& folder : other_rules_in(news)) {
        rescan(folder);
        update.stale.push_back(folder);
    }
    update.paths = news.moved;
    update.paths.insert(update.paths.end(), news.written.begin(), news.written.end());
    return update;
}

// The folder is known from the beginning, not only when it was read. News that
// comes meanwhile counts for known folders only: it would be lost, and this older
// reading would be the last one.
Listing Reader::read_for_scan(const std::string& folder) {
    catalog.put(folder, {}, 0);
    Fresh fresh = read(folder);
    for (const std::string& gone : catalog.put(folder, fresh.listing, fresh.ticket)) forget(gone);
    return std::move(fresh.listing);
}

void Reader::forget(const std::string& folder) {
    catalog.drop(folder);
    watcher.forget(folder);
}

// `moved` came to this folder or left it, or both: a folder that was deleted and
// made again looks the same from here, but nothing in it is.
void Reader::look_into(const std::string& folder, const std::vector<std::string>& moved, Update& update) {
    Fresh fresh = read(folder);
    const bool known = catalog.knows(folder);
    if (known) {
        for (const std::string& gone : catalog.put(folder, fresh.listing, fresh.ticket)) forget(gone);
    }
    for (const std::string& path : moved) {
        update.stale.push_back(path);
        if (catalog.knows(path)) forget(path);
    }
    for (const Entry& entry : fresh.listing.entries) {
        const bool new_here = known && entry.folder && !entry.ignored && !catalog.knows(entry.path);
        if (new_here) scan.add(entry.path, fresh.listing.rules, tell_again);
    }
    update.read.push_back(std::move(fresh));
}

} // namespace guoi::project
