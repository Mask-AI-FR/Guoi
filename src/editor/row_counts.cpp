#include "editor/row_counts.hpp"

#include <algorithm>
#include <numeric>

namespace guoi::editor {

namespace {
constexpr std::size_t kBlockLines = 512;
int sum(const std::vector<int>& counts) { return std::accumulate(counts.begin(), counts.end(), 0); }
} // namespace

void RowCounts::assign(const std::vector<int>& counts) {
    m_blocks.clear();
    for (std::size_t at = 0; at < counts.size(); at += kBlockLines) {
        const auto first = counts.begin() + static_cast<std::ptrdiff_t>(at);
        const auto last = counts.begin() + static_cast<std::ptrdiff_t>(std::min(at + kBlockLines, counts.size()));
        Block block{{first, last}, 0};
        block.rows = sum(block.counts);
        m_blocks.push_back(std::move(block));
    }
    m_stale = true;
}

void RowCounts::refresh() const {
    if (!m_stale) return;
    m_lines_before.assign(1, 0);
    m_rows_before.assign(1, 0);
    for (const Block& block : m_blocks) {
        m_lines_before.push_back(m_lines_before.back() + static_cast<int>(block.counts.size()));
        m_rows_before.push_back(m_rows_before.back() + block.rows);
    }
    m_stale = false;
}

std::size_t RowCounts::block_of_line(int line) const {
    refresh();
    const auto after = std::upper_bound(m_lines_before.begin(), m_lines_before.end(), line);
    const auto index = static_cast<std::size_t>(std::max<std::ptrdiff_t>(after - m_lines_before.begin() - 1, 0));
    return std::min(index, m_blocks.size() - 1);
}

void RowCounts::split(std::size_t block) {
    if (m_blocks[block].counts.size() <= 2 * kBlockLines) return;
    std::vector<int> all = std::move(m_blocks[block].counts);
    std::vector<Block> parts;
    for (std::size_t at = 0; at < all.size(); at += kBlockLines) {
        const auto first = all.begin() + static_cast<std::ptrdiff_t>(at);
        const auto last = all.begin() + static_cast<std::ptrdiff_t>(std::min(at + kBlockLines, all.size()));
        parts.push_back({{first, last}, std::accumulate(first, last, 0)});
    }
    const auto place = m_blocks.erase(m_blocks.begin() + static_cast<std::ptrdiff_t>(block));
    m_blocks.insert(place, std::make_move_iterator(parts.begin()), std::make_move_iterator(parts.end()));
}

void RowCounts::replace(int first, int removed, const std::vector<int>& counts) {
    if (m_blocks.empty()) {
        assign(counts);
        return;
    }
    const std::size_t start = block_of_line(first);
    const std::size_t end = removed > 0 ? block_of_line(first + removed - 1) : start;
    const auto inside_start = static_cast<std::ptrdiff_t>(first - m_lines_before[start]);
    const auto inside_end = static_cast<std::ptrdiff_t>(first + removed - m_lines_before[end]);
    std::vector<int>& kept = m_blocks[start].counts;
    std::vector<int> rest(m_blocks[end].counts.begin() + std::min<std::ptrdiff_t>(inside_end, std::ssize(m_blocks[end].counts)), m_blocks[end].counts.end());
    kept.resize(static_cast<std::size_t>(std::min<std::ptrdiff_t>(inside_start, std::ssize(kept))));
    kept.insert(kept.end(), counts.begin(), counts.end());
    kept.insert(kept.end(), rest.begin(), rest.end());
    m_blocks[start].rows = sum(kept);
    m_blocks.erase(m_blocks.begin() + static_cast<std::ptrdiff_t>(start) + 1, m_blocks.begin() + static_cast<std::ptrdiff_t>(end) + 1);
    if (m_blocks[start].counts.empty() && m_blocks.size() > 1) m_blocks.erase(m_blocks.begin() + static_cast<std::ptrdiff_t>(start));
    else split(start);
    m_stale = true;
}

int RowCounts::before(int line) const {
    if (m_blocks.empty()) return 0;
    const std::size_t block = block_of_line(line);
    const std::vector<int>& counts = m_blocks[block].counts;
    const int inside = std::clamp(line - m_lines_before[block], 0, static_cast<int>(counts.size()));
    return std::accumulate(counts.begin(), counts.begin() + inside, m_rows_before[block]);
}

int RowCounts::of(int line) const {
    if (m_blocks.empty()) return 1;
    const std::size_t block = block_of_line(line);
    const int inside = line - m_lines_before[block];
    if (inside < 0 || inside >= static_cast<int>(m_blocks[block].counts.size())) return 1;
    return m_blocks[block].counts[static_cast<std::size_t>(inside)];
}

RowCounts::Place RowCounts::at(int row) const {
    if (m_blocks.empty()) return {};
    refresh();
    const auto after = std::upper_bound(m_rows_before.begin(), m_rows_before.end(), std::max(row, 0));
    const auto index = static_cast<std::size_t>(std::max<std::ptrdiff_t>(after - m_rows_before.begin() - 1, 0));
    const std::size_t block = std::min(index, m_blocks.size() - 1);
    int left = std::max(row, 0) - m_rows_before[block];
    int line = m_lines_before[block];
    for (const int count : m_blocks[block].counts) {
        if (left < count) return {line, left};
        left -= count;
        ++line;
    }
    return {m_lines_before.back() - 1, std::max(of(m_lines_before.back() - 1) - 1, 0)};
}

} // namespace guoi::editor
