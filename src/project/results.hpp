// What a search found, as the rows of a list: each file, and its matches under
// it while the file is open. Knows nothing about drawing.
#pragma once

#include "project/hits.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace guoi::project {

struct FileHits {
    std::size_t place = 0; // among all files of the project, for the order
    std::string path;      // full
    std::string shown;     // from the root
    std::vector<Hit> hits;
    bool open = true;
};

class Results {
public:
    void clear();
    // They may come in any order; the list stays in the order of the project.
    void add(std::vector<FileHits> more);
    // What some files (full paths) have now. Without any hits their row goes too.
    void change(std::unordered_map<std::string, std::vector<Hit>> now);
    void set_open(std::size_t file, bool open);
    // Closes the files that were closed there.
    void close_like(const Results& before);

    [[nodiscard]] const std::vector<FileHits>& files() const { return m_files; }
    [[nodiscard]] std::size_t hits() const { return m_hits; }
    [[nodiscard]] bool empty() const { return m_files.empty(); }

    struct Row {
        std::size_t file = 0;
        std::optional<std::size_t> hit; // none: the row of the file itself
        friend bool operator==(const Row&, const Row&) = default;
    };
    [[nodiscard]] std::size_t rows() const { return m_rows; }
    [[nodiscard]] Row row(std::size_t number) const;
    [[nodiscard]] std::size_t number_of(const Row& row) const;

    // A row by what it is about, for finding it again when others came or went.
    struct Spot {
        std::size_t place = 0; // of the file
        std::string path;
        std::optional<text::Position> start; // of the match
    };
    [[nodiscard]] Spot spot_of(const Row& row) const;
    // The same row, or what took its place. None when nothing is left.
    [[nodiscard]] std::optional<Row> nearest(const Spot& spot) const;
    // The same row and no other.
    [[nodiscard]] std::optional<Row> find(const Spot& spot) const;

private:
    void count();

    std::vector<FileHits> m_files;
    std::vector<std::size_t> m_first_rows; // where each file starts
    std::size_t m_rows = 0;
    std::size_t m_hits = 0;
};

} // namespace guoi::project
