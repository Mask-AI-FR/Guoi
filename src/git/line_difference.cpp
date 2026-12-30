#include "git/line_difference.hpp"

#include "git/shortest_way.hpp"

#include <algorithm>
#include <limits>
#include <unordered_map>

namespace guoi::git {

namespace {

constexpr int kNone = -1;

// Equal lines get equal numbers, so the rest compares numbers only.
struct Numbered {
    std::vector<int> before;
    std::vector<int> now;
    int different = 0;
};

Numbered number_lines(const std::vector<std::string_view>& before, const std::vector<std::string_view>& now) {
    std::unordered_map<std::string_view, int> known;
    known.reserve(before.size() + now.size());
    const auto number = [&known](const std::vector<std::string_view>& lines) {
        std::vector<int> out;
        out.reserve(lines.size());
        for (const std::string_view line : lines) out.push_back(known.try_emplace(line, static_cast<int>(known.size())).first->second);
        return out;
    };
    Numbered out{.before = number(before), .now = number(now)};
    out.different = static_cast<int>(known.size());
    return out;
}

// Pairs equal lines. Lines that are there only once in both texts say more than
// a brace or an empty line, so they are paired first; the shortest way is only
// looked for between them.
class Pairing {
public:
    Pairing(const Numbered& lines, std::int64_t most_steps)
        : m_lines(lines), m_steps_left(most_steps), m_partner(lines.before.size(), kNone),
          m_seen(static_cast<std::size_t>(lines.different)) {}

    // For each old line the new one it stayed, or kNone.
    std::vector<int> run() {
        pair({0, static_cast<int>(m_lines.before.size()), 0, static_cast<int>(m_lines.now.size())}, 0);
        return std::move(m_partner);
    }

private:
    struct Seen {
        int before = 0; // how often
        int now = 0;
        int now_at = 0; // where last
    };
    struct Anchor {
        int before = 0;
        int now = 0;
        int previous = kNone;
    };

    static std::size_t index(int at) { return static_cast<std::size_t>(at); }
    [[nodiscard]] int old_line(int at) const { return m_lines.before[index(at)]; }
    [[nodiscard]] int new_line(int at) const { return m_lines.now[index(at)]; }

    void pair(Part part, int depth) {
        constexpr int kDeepest = 64;
        while (!part.one_side() && old_line(part.before) == new_line(part.now)) m_partner[index(part.before++)] = part.now++;
        while (!part.one_side() && old_line(part.before_end - 1) == new_line(part.now_end - 1)) m_partner[index(--part.before_end)] = --part.now_end;
        if (part.one_side()) return;
        m_steps_left -= part.size();
        if (m_steps_left < 0) return;
        count(part);
        const std::vector<Anchor> anchors = depth < kDeepest ? find_anchors(part) : std::vector<Anchor>();
        if (anchors.empty()) {
            const auto [before, now] = shared_lines(part);
            forget(part);
            pair_shortest(before, now);
            return;
        }
        forget(part);
        Part gap = part;
        for (const Anchor& anchor : anchors) {
            gap.before_end = anchor.before;
            gap.now_end = anchor.now;
            pair(gap, depth + 1);
            m_partner[index(anchor.before)] = anchor.now;
            gap.before = anchor.before + 1;
            gap.now = anchor.now + 1;
        }
        gap.before_end = part.before_end;
        gap.now_end = part.now_end;
        pair(gap, depth + 1);
    }

    void count(const Part& part) {
        for (int i = part.before; i < part.before_end; ++i) ++m_seen[index(old_line(i))].before;
        for (int j = part.now; j < part.now_end; ++j) {
            Seen& seen = m_seen[index(new_line(j))];
            ++seen.now;
            seen.now_at = j;
        }
    }

    void forget(const Part& part) {
        for (int i = part.before; i < part.before_end; ++i) m_seen[index(old_line(i))] = {};
        for (int j = part.now; j < part.now_end; ++j) m_seen[index(new_line(j))] = {};
    }

    // The longest row of single lines that comes in the same order in both.
    std::vector<Anchor> find_anchors(const Part& part) const {
        std::vector<Anchor> all;
        std::vector<int> ends; // ends[n]: the row of n + 1 lines that ends earliest in the new text
        for (int i = part.before; i < part.before_end; ++i) {
            const Seen& seen = m_seen[index(old_line(i))];
            if (seen.before != 1 || seen.now != 1) continue;
            const auto longer = std::lower_bound(ends.begin(), ends.end(), seen.now_at, [&all](int one, int at) { return all[index(one)].now < at; });
            all.push_back({i, seen.now_at, longer == ends.begin() ? kNone : *(longer - 1)});
            const int added = static_cast<int>(all.size()) - 1;
            if (longer == ends.end()) ends.push_back(added);
            else *longer = added;
        }
        std::vector<Anchor> out;
        for (int at = ends.empty() ? kNone : ends.back(); at != kNone; at = all[index(at)].previous) out.push_back(all[index(at)]);
        std::reverse(out.begin(), out.end());
        return out;
    }

    // Lines the other side has too. All others changed for sure, and leaving
    // them out makes the search short.
    std::pair<std::vector<int>, std::vector<int>> shared_lines(const Part& part) const {
        std::pair<std::vector<int>, std::vector<int>> out;
        for (int i = part.before; i < part.before_end; ++i) {
            if (m_seen[index(old_line(i))].now > 0) out.first.push_back(i);
        }
        for (int j = part.now; j < part.now_end; ++j) {
            if (m_seen[index(new_line(j))].before > 0) out.second.push_back(j);
        }
        return out;
    }

    void pair_shortest(const std::vector<int>& before, const std::vector<int>& now) {
        if (before.empty() || now.empty()) return;
        std::vector<int> old_lines;
        std::vector<int> new_lines;
        for (const int i : before) old_lines.push_back(old_line(i));
        for (const int j : now) new_lines.push_back(new_line(j));
        ShortestWay way(old_lines, new_lines, m_steps_left);
        way.walk({0, static_cast<int>(before.size()), 0, static_cast<int>(now.size())},
                 [&](int i, int j) { m_partner[index(before[index(i)])] = now[index(j)]; });
    }

    const Numbered& m_lines;
    std::int64_t m_steps_left;
    std::vector<int> m_partner;
    std::vector<Seen> m_seen; // per number of a line, empty between two uses
};

std::vector<Block> blocks_between(const std::vector<int>& partner, int now_count) {
    std::vector<Block> out;
    int now = 0;
    const int before_count = static_cast<int>(partner.size());
    for (int before = 0; before < before_count || now < now_count;) {
        int next = before;
        while (next < before_count && partner[static_cast<std::size_t>(next)] == kNone) ++next;
        const int next_now = next < before_count ? partner[static_cast<std::size_t>(next)] : now_count;
        if (next > before || next_now > now) out.push_back({before, next - before, now, next_now - now});
        before = next + 1;
        now = next_now + 1;
    }
    return out;
}

// How many columns a line begins to the right, or kNone for an empty one.
int indent_of(std::string_view line) {
    int columns = 0;
    for (const char sign : line) {
        if (sign == ' ') ++columns;
        else if (sign == '\t') columns += 4;
        else return sign == '\n' || sign == '\r' ? kNone : columns;
    }
    return kNone;
}

// How well a border reads just before line `at`: lower is better. Best is a
// line far to the left that follows an empty one, where a new piece starts.
int border_cost(const std::vector<std::string_view>& lines, int at) {
    constexpr int kFarthest = 20;
    constexpr int kEmptyHere = 60;
    constexpr int kNoEmptyBefore = 15;
    constexpr int kClosing = 30;
    constexpr int kColumn = 10;
    const int count = static_cast<int>(lines.size());
    const auto indent = [&lines](int line) { return indent_of(lines[static_cast<std::size_t>(line)]); };
    int cost = at > 0 && indent(at - 1) != kNone ? kNoEmptyBefore : 0;
    if (at >= count) return cost;
    if (indent(at) == kNone) cost += kEmptyHere;
    for (int line = at; line < std::min(at + kFarthest, count); ++line) {
        const int columns = indent(line);
        if (columns == kNone) continue;
        const char first = lines[static_cast<std::size_t>(line)][lines[static_cast<std::size_t>(line)].find_first_not_of(" \t")];
        const bool closes = first == '}' || first == ')' || first == ']';
        return cost + kColumn * columns + (closes ? kClosing : 0);
    }
    return cost;
}

// When a function is added between two others, the same difference can start at
// its first line or at the last line of the one before. This moves such borders
// to where they read best.
class Borders {
public:
    Borders(const Numbered& numbers, const std::vector<std::string_view>& before, const std::vector<std::string_view>& now)
        : m_numbers(numbers), m_before(before), m_now(now) {}

    std::vector<Block> tidy(std::vector<Block> blocks) const {
        std::vector<Block> out;
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            Block block = blocks[i];
            if (!pure(block)) {
                out.push_back(block);
                continue;
            }
            while (join_previous(out, block)) {}
            const bool last = i + 1 == blocks.size();
            if (!last && join_next(block, blocks[i + 1])) continue;
            // One equal line stays between two blocks, or they would read as one.
            const int above = out.empty() ? block.now : room_between(out.back(), block) - 1;
            const int below = last ? static_cast<int>(m_now.size()) - (block.now + block.added) : room_between(block, blocks[i + 1]) - 1;
            move(block, best_shift(block, above, below));
            out.push_back(block);
        }
        return out;
    }

private:
    static bool pure(const Block& block) { return (block.removed == 0) != (block.added == 0); }
    static bool same_kind(const Block& one, const Block& other) { return (one.removed == 0) == (other.removed == 0) && (one.added == 0) == (other.added == 0); }
    static int room_between(const Block& first, const Block& second) { return second.now - (first.now + first.added); }
    static void move(Block& block, int lines) {
        block.before += lines;
        block.now += lines;
    }

    // How far the block can go up (-1) or down (+1) within `room` equal lines
    // and still be the same difference.
    [[nodiscard]] int slack(const Block& block, int direction, int room) const {
        const std::vector<int>& lines = block.added > 0 ? m_numbers.now : m_numbers.before;
        const int start = block.added > 0 ? block.now : block.before;
        const int size = std::max(block.added, block.removed);
        int out = 0;
        while (out < room) {
            const int leaves = direction < 0 ? start + size - 1 - out : start + out;
            const int enters = direction < 0 ? start - 1 - out : start + size + out;
            if (lines[static_cast<std::size_t>(leaves)] != lines[static_cast<std::size_t>(enters)]) break;
            ++out;
        }
        return out;
    }

    // Two additions that can touch are one addition.
    bool join_previous(std::vector<Block>& out, Block& block) const {
        if (out.empty() || !same_kind(out.back(), block)) return false;
        const int room = room_between(out.back(), block);
        if (slack(block, -1, room) < room) return false;
        const Block previous = out.back();
        out.pop_back();
        block = {previous.before, previous.removed + block.removed, previous.now, previous.added + block.added};
        return true;
    }

    bool join_next(const Block& block, Block& next) const {
        const int room = room_between(block, next);
        if (!same_kind(block, next) || slack(block, +1, room) < room) return false;
        next = {block.before + room, block.removed + next.removed, block.now + room, block.added + next.added};
        return true;
    }

    [[nodiscard]] int best_shift(const Block& block, int room_up, int room_down) const {
        constexpr int kMostTries = 200;
        const int up = std::min(slack(block, -1, room_up), kMostTries);
        const int down = std::min(slack(block, +1, room_down), kMostTries);
        const std::vector<std::string_view>& lines = block.added > 0 ? m_now : m_before;
        const int start = block.added > 0 ? block.now : block.before;
        const int size = std::max(block.added, block.removed);
        int best = 0;
        int lowest = std::numeric_limits<int>::max();
        for (int shift = -up; shift <= down; ++shift) {
            const int cost = border_cost(lines, start + shift) + border_cost(lines, start + size + shift);
            if (cost > lowest) continue;
            lowest = cost;
            best = shift;
        }
        return best;
    }

    const Numbered& m_numbers;
    const std::vector<std::string_view>& m_before;
    const std::vector<std::string_view>& m_now;
};

} // namespace

std::vector<std::string_view> split_lines(std::string_view text) {
    std::vector<std::string_view> out;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size() - 1) + 1;
        out.push_back(text.substr(0, end));
        text.remove_prefix(end);
    }
    return out;
}

std::vector<Block> line_difference(const std::vector<std::string_view>& before, const std::vector<std::string_view>& now, std::int64_t most_steps) {
    const Numbered numbers = number_lines(before, now);
    const std::vector<int> partner = Pairing(numbers, most_steps).run();
    return Borders(numbers, before, now).tidy(blocks_between(partner, static_cast<int>(now.size())));
}

} // namespace guoi::git
