// The names of all files of the project that are not hidden, for finding and
// searching. A few bytes per file, so a big project stays light.
#pragma once

#include "project/listing.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::project {

class Catalog {
public:
    struct Folder {
        std::string path;                  // from the root, with a slash at the end; "" for the root
        std::string names;                 // of its files, one after the other
        std::vector<std::uint32_t> ends;   // where each name ends
        std::vector<std::uint64_t> letters; // which letters each name has, see letters_of()
        std::uint64_t path_letters = 0;
        std::vector<std::uint32_t> links;  // the numbers of the files that are links
        std::vector<std::string> inside;   // the folders in it that are not hidden, full paths

        [[nodiscard]] std::size_t count() const { return ends.size(); }
        [[nodiscard]] std::string_view name(std::size_t number) const;
    };
    using Folders = std::vector<std::shared_ptr<const Folder>>;

    explicit Catalog(std::string root);

    // Keeps the files of one folder. Gives back the folders in it that were
    // known before and are gone or hidden now. `ticket` was drawn right before
    // reading and goes up all the time: of two helpers that read the same
    // folder, the one that started later is right. Any thread.
    std::vector<std::string> put(const std::string& path, const Listing& listing, std::uint64_t ticket);
    // Forgets a folder and everything below it.
    void drop(const std::string& path);
    // Forgets what is below `path` and was not read since `ticket` was drawn.
    void drop_older(const std::string& path, std::uint64_t ticket);
    [[nodiscard]] bool knows(const std::string& path) const;
    [[nodiscard]] std::shared_ptr<const Folder> folder(const std::string& path) const;

    // Everything, in the order of the tree. Costs nothing to keep.
    [[nodiscard]] std::shared_ptr<const Folders> now() const;

    // One bit per letter, so that most files are left out with one look.
    [[nodiscard]] static std::uint64_t letters_of(std::string_view text);

private:
    // Folders come before the files next to them, so what is inside a folder
    // comes before its own files.
    struct TreeOrder {
        bool operator()(const std::string& a, const std::string& b) const;
    };
    struct Kept {
        std::shared_ptr<const Folder> folder;
        std::uint64_t ticket = 0;
    };
    using Map = std::map<std::string, Kept, TreeOrder>;
    [[nodiscard]] std::string from_root(const std::string& path) const;
    // False for a folder that went away while somebody still read it.
    [[nodiscard]] bool still_there(const std::string& key, const std::string& path) const;
    // The first folder below `key` (or `key` itself) and the end of that part.
    [[nodiscard]] std::pair<Map::iterator, Map::iterator> below(const std::string& key);

    std::string m_root; // with a slash at the end
    mutable std::mutex m_mutex;
    Map m_folders;
    mutable std::shared_ptr<const Folders> m_now; // empty when something changed
};

// The full path of every file. A link to another file of the project is left
// out: that file is there already.
[[nodiscard]] std::vector<std::string> all_files(const Catalog::Folders& folders, const std::string& root);

} // namespace guoi::project
