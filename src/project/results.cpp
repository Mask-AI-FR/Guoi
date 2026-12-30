#include "project/results.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace guoi::project {

void Results::clear() {
    m_files.clear();
    count();
}

void Results::add(std::vector<FileHits> more) {
    std::ranges::sort(more, {}, &FileHits::place);
    const auto middle = static_cast<std::ptrdiff_t>(m_files.size());
    m_files.insert(m_files.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
    std::inplace_merge(m_files.begin(), m_files.begin() + middle, m_files.end(),
                       [](const FileHits& a, const FileHits& b) { return a.place < b.place; });
    count();
}

void Results::change(std::unordered_map<std::string, std::vector<Hit>> now) {
    std::erase_if(m_files, [&now](FileHits& file) {
        const auto found = now.find(file.path);
        if (found == now.end()) return false;
        file.hits = std::move(found->second);
        return file.hits.empty();
    });
    count();
}

void Results::set_open(std::size_t file, bool open) {
    m_files[file].open = open;
    count();
}

void Results::close_like(const Results& before) {
    std::unordered_set<std::string_view> closed;
    for (const FileHits& file : before.m_files) {
        if (!file.open) closed.insert(file.path);
    }
    if (closed.empty()) return;
    for (FileHits& file : m_files) file.open = !closed.contains(file.path);
    count();
}

void Results::count() {
    m_first_rows.clear();
    m_rows = 0;
    m_hits = 0;
    for (const FileHits& file : m_files) {
        m_first_rows.push_back(m_rows);
        m_rows += 1 + (file.open ? file.hits.size() : 0);
        m_hits += file.hits.size();
    }
}

Results::Row Results::row(std::size_t number) const {
    const auto after = std::upper_bound(m_first_rows.begin(), m_first_rows.end(), number);
    const auto file = static_cast<std::size_t>(after - m_first_rows.begin()) - 1;
    const std::size_t inside = number - m_first_rows[file];
    return {file, inside == 0 ? std::nullopt : std::optional(inside - 1)};
}

std::size_t Results::number_of(const Row& row) const {
    return m_first_rows[row.file] + (row.hit && m_files[row.file].open ? *row.hit + 1 : 0);
}

Results::Spot Results::spot_of(const Row& row) const {
    const FileHits& file = m_files[row.file];
    return {file.place, file.path, row.hit ? std::optional(file.hits[*row.hit].range.start) : std::nullopt};
}

std::optional<Results::Row> Results::nearest(const Spot& spot) const {
    if (m_files.empty()) return std::nullopt;
    const auto by_place = std::ranges::lower_bound(m_files, spot.place, {}, &FileHits::place);
    auto file = by_place;
    // After another search the same file can have another place.
    if (file == m_files.end() || file->path != spot.path) file = std::ranges::find(m_files, spot.path, &FileHits::path);
    const bool gone = file == m_files.end();
    if (gone && by_place == m_files.end()) return row(m_rows - 1);
    if (gone) file = by_place;
    const auto number = static_cast<std::size_t>(file - m_files.begin());
    if (!spot.start || !file->open) return Row{number, std::nullopt};
    if (gone) return Row{number, 0};
    const auto start = [](const Hit& hit) { return hit.range.start; };
    const auto hit = std::ranges::lower_bound(file->hits, *spot.start, {}, start);
    return Row{number, std::min(static_cast<std::size_t>(hit - file->hits.begin()), file->hits.size() - 1)};
}

std::optional<Results::Row> Results::find(const Spot& spot) const {
    const std::optional<Row> row = nearest(spot);
    if (!row) return row;
    const Spot there = spot_of(*row);
    return there.path == spot.path && there.start == spot.start ? row : std::nullopt;
}

} // namespace guoi::project
