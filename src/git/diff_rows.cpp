#include "git/diff_rows.hpp"

#include <algorithm>

namespace guoi::git {

namespace {

constexpr int kAround = 3; // equal lines shown next to a change
constexpr int kTiny = 2;   // hiding so few would take as much room as showing them

struct Stretch { // equal lines between two changes
    int before = 0;
    int now = 0;
    int count = 0;
    bool first = false;
    bool last = false;
};

const Row& at(const std::vector<Row>& rows, int row) { return rows[static_cast<std::size_t>(row)]; }

void add_same(std::vector<Row>& rows, const Stretch& stretch, int from, int to) {
    for (int i = from; i < to; ++i) rows.push_back({RowKind::same, stretch.before + i, stretch.now + i, 0});
}

void add_stretch(std::vector<Row>& rows, const Stretch& stretch, const std::set<int>& opened) {
    const int head = stretch.first ? 0 : std::min(stretch.count, kAround);
    const int tail = stretch.last ? 0 : std::min(stretch.count - head, kAround);
    const int hidden = stretch.count - head - tail;
    const int start = stretch.before + head;
    const auto open = opened.lower_bound(start);
    if (hidden <= kTiny || (open != opened.end() && *open < start + hidden)) {
        add_same(rows, stretch, 0, stretch.count);
        return;
    }
    add_same(rows, stretch, 0, head);
    rows.push_back({RowKind::gap, start, stretch.now + head, hidden});
    add_same(rows, stretch, stretch.count - tail, stretch.count);
}

// From top to bottom. `add_change` puts the rows of one changed place.
template <class AddChange>
std::vector<Row> walk(const Comparison& comparison, const std::set<int>& opened, const AddChange& add_change) {
    std::vector<Row> out;
    int before = 0;
    int now = 0;
    for (const Block& block : comparison.blocks) {
        add_stretch(out, {before, now, block.before - before, before == 0 && now == 0, false}, opened);
        add_change(out, block);
        before = block.before + block.removed;
        now = block.now + block.added;
    }
    const int rest = std::min(static_cast<int>(comparison.before.size()) - before, static_cast<int>(comparison.now.size()) - now);
    add_stretch(out, {before, now, rest, comparison.blocks.empty(), true}, opened);
    return out;
}

// Lines that became none of the others. An old and a new one share a row all
// the same: that takes less room.
void add_unlike(std::vector<Row>& rows, LinePair from, const LinePair& to) {
    while (from.before < to.before || from.now < to.now) {
        const int before = from.before < to.before ? from.before++ : -1;
        const int now = from.now < to.now ? from.now++ : -1;
        rows.push_back({RowKind::changed, before, now, 0});
    }
}

} // namespace

std::vector<Row> rows_of(const Comparison& comparison, const std::set<int>& opened) {
    return walk(comparison, opened, [](std::vector<Row>& rows, const Block& block) {
        for (int i = 0; i < block.removed; ++i) rows.push_back({RowKind::removed, block.before + i, -1, 0});
        for (int i = 0; i < block.added; ++i) rows.push_back({RowKind::added, -1, block.now + i, 0});
    });
}

std::vector<Row> rows_side_by_side(const Comparison& comparison, const std::set<int>& opened) {
    auto pair = comparison.marks.pairs.begin();
    const auto last = comparison.marks.pairs.end();
    return walk(comparison, opened, [&pair, last](std::vector<Row>& rows, const Block& block) {
        const LinePair end{block.before + block.removed, block.now + block.added};
        LinePair next{block.before, block.now};
        for (; pair != last && pair->before < end.before; ++pair) {
            add_unlike(rows, next, *pair);
            rows.push_back({RowKind::changed, pair->before, pair->now, 0});
            next = {pair->before + 1, pair->now + 1};
        }
        add_unlike(rows, next, end);
    });
}

bool is_change(const Row& row) { return row.kind != RowKind::same && row.kind != RowKind::gap; }

int next_change(const std::vector<Row>& rows, int row) {
    const int count = static_cast<int>(rows.size());
    int next = std::max(row, -1) + 1;
    // Out of the change we stand in, then on to the next one.
    while (next > 0 && next < count && is_change(at(rows, next)) && is_change(at(rows, next - 1))) ++next;
    while (next < count && !is_change(at(rows, next))) ++next;
    return next < count ? next : -1;
}

int previous_change(const std::vector<Row>& rows, int row) {
    int next = std::min(row, static_cast<int>(rows.size())) - 1;
    while (next >= 0 && !is_change(at(rows, next))) --next;
    while (next > 0 && is_change(at(rows, next - 1))) --next;
    return next;
}

int end_of_change(const std::vector<Row>& rows, int row) {
    if (row < 0) return -1;
    while (row < static_cast<int>(rows.size()) && is_change(at(rows, row))) ++row;
    return row - 1;
}

int find_change(const std::vector<Row>& rows, const Row& line) {
    const auto found = std::find_if(rows.begin(), rows.end(), [&line](const Row& row) {
        const bool same_line = (line.before >= 0 && row.before == line.before) || (line.now >= 0 && row.now == line.now);
        return same_line && is_change(row);
    });
    if (found == rows.end()) return -1;
    int out = static_cast<int>(found - rows.begin());
    while (out > 0 && is_change(at(rows, out - 1))) --out;
    return out;
}

} // namespace guoi::git
