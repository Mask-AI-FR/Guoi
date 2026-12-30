#include "syntax/line_colours.hpp"

#include <algorithm>
#include <utility>

namespace guoi::syntax {

namespace {

constexpr int kBlock = 256;

// Where a byte of a line ends up when the part from `start` to `old_end`
// becomes the part from `start` to `new_end`.
int moved(int at, int start, int old_end, int new_end) {
    if (at <= start) return at;
    if (at >= old_end) return at + new_end - old_end;
    return start;
}

void move_in_line(std::vector<Span>& spans, const text::Change& change, bool goes_on) {
    const int start = change.start.column;
    const int old_end = change.old_end.column;
    const int new_end = change.new_end.column;
    for (Span& span : spans) {
        const bool grows = goes_on && span.to == start && start == old_end;
        // A piece that starts where the text goes in moves away from it.
        const bool pushed = span.from == start && start == old_end;
        span.from = pushed ? new_end : moved(span.from, start, old_end, new_end);
        span.to = grows ? new_end : moved(span.to, start, old_end, new_end);
    }
    std::erase_if(spans, [](const Span& span) { return span.from >= span.to; });
}

// The part of a line before `column`.
std::vector<Span> before(const std::vector<Span>& spans, int column) {
    std::vector<Span> out;
    for (Span span : spans) {
        span.to = std::min(span.to, column);
        if (span.from < span.to) out.push_back(span);
    }
    return out;
}

// The part behind `column`, as it looks when that column becomes `now`.
std::vector<Span> behind(const std::vector<Span>& spans, int column, int now) {
    std::vector<Span> out;
    for (Span span : spans) {
        span.from = std::max(span.from, column) + now - column;
        span.to += now - column;
        if (span.from < span.to) out.push_back(span);
    }
    return out;
}

} // namespace

void LineColours::reset(int count) {
    m_blocks.clear();
    m_count = count;
    m_near_block = 0;
    m_near_line = 0;
    for (int left = count; left > 0; left -= kBlock) m_blocks.push_back({std::min(left, kBlock), {}});
}

LineColours::Place LineColours::place(int line) const {
    if (line < m_near_line || m_near_block >= m_blocks.size()) {
        m_near_block = 0;
        m_near_line = 0;
    }
    while (m_near_block + 1 < m_blocks.size() && line >= m_near_line + m_blocks[m_near_block].count) {
        m_near_line += m_blocks[m_near_block].count;
        ++m_near_block;
    }
    return {m_near_block, line - m_near_line};
}

const LineColours::Row* LineColours::row(int line) const {
    if (line < 0 || line >= m_count) return nullptr;
    const Place at = place(line);
    const Block& block = m_blocks[at.block];
    return block.rows.empty() ? nullptr : &block.rows[static_cast<std::size_t>(at.row)];
}

LineColours::Row& LineColours::open_row(int line) {
    const Place at = place(line);
    Block& block = m_blocks[at.block];
    if (block.rows.empty()) block.rows.resize(static_cast<std::size_t>(block.count));
    return block.rows[static_cast<std::size_t>(at.row)];
}

const std::vector<Span>* LineColours::find(int line) const {
    const Row* found = row(line);
    return found && found->known ? &found->spans : nullptr;
}

void LineColours::set(int line, std::vector<Span> spans) {
    if (line < 0 || line >= m_count) return;
    Row& row = open_row(line);
    row.known = true;
    row.spans = std::move(spans);
}

void LineColours::forget(Lines lines) {
    for (int line = std::max(lines.first, 0); line < std::min(lines.last, m_count);) {
        const Place at = place(line);
        Block& block = m_blocks[at.block];
        const int start = line - at.row;
        const int end = std::min(lines.last, start + block.count);
        if (at.row == 0 && end == start + block.count) block.rows.clear();
        for (int i = line; i < end && !block.rows.empty(); ++i) block.rows[static_cast<std::size_t>(i - start)] = {};
        line = end;
    }
}

std::vector<Lines> LineColours::unknown(Lines within) const {
    std::vector<Lines> out;
    const int last = std::min(within.last, m_count);
    for (int line = std::max(within.first, 0); line < last;) {
        const Place at = place(line);
        const Block& block = m_blocks[at.block];
        // A block without rows is unknown as a whole, else look line by line.
        const int next = block.rows.empty() ? std::min(last, line - at.row + block.count) : line + 1;
        const bool known = !block.rows.empty() && block.rows[static_cast<std::size_t>(at.row)].known;
        if (!known && !out.empty() && out.back().last == line) out.back().last = next;
        else if (!known) out.push_back({line, next});
        line = next;
    }
    return out;
}

void LineColours::erase(int first, int last) {
    while (first < last) {
        const Place at = place(first);
        Block& block = m_blocks[at.block];
        const int count = std::min(last - first, block.count - at.row);
        if (!block.rows.empty()) {
            const auto from = block.rows.begin() + at.row;
            block.rows.erase(from, from + count);
        }
        block.count -= count;
        m_count -= count;
        last -= count;
        if (block.count == 0) {
            m_blocks.erase(m_blocks.begin() + static_cast<std::ptrdiff_t>(at.block));
            m_near_block = 0;
            m_near_line = 0;
        }
    }
}

void LineColours::insert(int at, int count, bool known) {
    if (count <= 0) return;
    if (m_blocks.empty()) m_blocks.emplace_back();
    const Place where = place(at);
    Block& block = m_blocks[where.block];
    if (known && block.rows.empty()) block.rows.resize(static_cast<std::size_t>(block.count));
    if (known || !block.rows.empty()) {
        block.rows.insert(block.rows.begin() + where.row, static_cast<std::size_t>(count), Row{known, {}});
    }
    block.count += count;
    m_count += count;
    split(where.block);
}

void LineColours::split(std::size_t index) {
    if (m_blocks[index].count <= 2 * kBlock) return;
    Block whole = std::move(m_blocks[index]);
    std::vector<Block> parts;
    for (int from = 0; from < whole.count; from += kBlock) {
        Block part{std::min(kBlock, whole.count - from), {}};
        if (!whole.rows.empty()) {
            const auto start = whole.rows.begin() + from;
            part.rows.assign(std::make_move_iterator(start), std::make_move_iterator(start + part.count));
        }
        parts.push_back(std::move(part));
    }
    const auto place = m_blocks.erase(m_blocks.begin() + static_cast<std::ptrdiff_t>(index));
    m_blocks.insert(place, std::make_move_iterator(parts.begin()), std::make_move_iterator(parts.end()));
}

void LineColours::move_inside_line(const text::Change& change, bool goes_on) {
    const int line = change.start.line;
    if (const Row* found = row(line); found && found->known) move_in_line(open_row(line).spans, change, goes_on);
}

void LineColours::move(const text::Change& change, bool goes_on) {
    const int first = change.start.line;
    const int old_last = change.old_end.line;
    const int new_last = change.new_end.line;
    if (first < 0 || old_last >= m_count) return;
    if (first == old_last && first == new_last) return move_inside_line(change, goes_on);
    const Row* head = row(first);
    const Row* tail = row(old_last);
    const bool known = head && head->known;
    std::vector<Span> start = known ? before(head->spans, change.start.column) : std::vector<Span>();
    std::vector<Span> end;
    if (tail && tail->known) end = behind(tail->spans, change.old_end.column, change.new_end.column);
    erase(first + 1, old_last + 1);
    insert(first + 1, new_last - first, known);
    if (!known) return;
    if (new_last == first) start.insert(start.end(), end.begin(), end.end());
    else set(new_last, std::move(end));
    set(first, std::move(start));
}

} // namespace guoi::syntax
