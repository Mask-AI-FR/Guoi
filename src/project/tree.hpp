// The rows of the file tree from top to bottom: every open folder with what is
// inside it. Knows nothing about drawing.
#pragma once

#include "project/index.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace guoi::project {

class Tree {
public:
    // Which folders are open is remembered for each project while the app runs.
    explicit Tree(Index& index);

    struct Row {
        // What a row is when it is no file and no folder: a word about the open
        // folder above it.
        enum class Note { none, empty, trouble };
        const Entry* entry = nullptr; // null for notes; lives as long as the rows
        int depth = 0;
        bool open = false; // an open folder
        Note note = Note::none;
        std::string folder; // the folder a note is about
    };
    // Up to date with the disk and with what is open. The rows, and what they
    // point to, stay valid until something changes and this is called again.
    [[nodiscard]] const std::vector<Row>& rows();
    // True when rows() is about to give something else than last_rows().
    [[nodiscard]] bool stale() const { return m_changed || m_read_version != m_index.version(); }
    [[nodiscard]] const std::vector<Row>& last_rows() const { return m_rows; }

    [[nodiscard]] bool is_open(const std::string& folder) const { return m_open->contains(folder); }
    void set_open(const std::string& folder, bool open);
    // Opens every folder above a file or folder.
    void open_above(const std::string& path);
    // The same folders stay open under their new name.
    void moved(const std::string& from, const std::string& to);

    [[nodiscard]] std::optional<std::size_t> place_of(const std::string& path);

private:
    void add_folder(const std::string& folder, int depth);

    Index& m_index;
    std::shared_ptr<std::set<std::string>> m_open;
    std::vector<Row> m_rows;
    // Keep alive what the rows point to.
    std::vector<std::shared_ptr<const std::vector<Entry>>> m_listings;
    std::uint64_t m_read_version = 0; // of the index
    bool m_changed = true;
};

} // namespace guoi::project
