// What to do about changes on disk: which folders to read again, which ones are
// new, gone, or have other rules now.
#pragma once

#include "project/catalog.hpp"
#include "project/listing.hpp"
#include "project/scan.hpp"
#include "project/watcher.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace guoi::project {

// A folder that was just read.
struct Fresh {
    std::string path;
    Listing listing;
    std::uint64_t ticket = 0; // goes up; the later of two is right
};

// What the window thread learns from it.
struct Update {
    std::vector<Fresh> read;
    std::vector<std::string> stale; // these folders and all below must be read again
    std::vector<std::string> paths; // what changed; nothing when anything may have
};

void add_news(Watcher::News& all, Watcher::News more);

// For one round of news, or one folder of the scan. Runs on a helper thread.
struct Reader {
    const std::string& root;
    Catalog& catalog;
    Scan& scan;
    Watcher& watcher;
    std::function<Fresh(const std::string& path)> read = {};
    std::function<void(const std::string& path)> rescan = {}; // with all below it
    std::function<void()> tell_again = {}; // once new folders were read

    [[nodiscard]] Update take_in(const Watcher::News& news);
    // What the scan does with each folder.
    [[nodiscard]] Listing read_for_scan(const std::string& folder);

private:
    void look_into(const std::string& folder, const std::vector<std::string>& moved, Update& update);
    void forget(const std::string& folder);
};

} // namespace guoi::project
