#include "git/word_difference.hpp"

#include <algorithm>
#include <cctype>

namespace guoi::git {

namespace {

constexpr float kAlike = 0.5f;           // from here on two lines count as the same one, changed
constexpr std::size_t kLongestLine = 2000; // bytes; longer ones were made by a program

bool is_space(char sign) { return sign == ' ' || sign == '\t'; }
bool is_word(char sign) {
    const auto byte = static_cast<unsigned char>(sign);
    return byte >= 0x80 || std::isalnum(byte) || sign == '_';
}

std::string_view without_break(std::string_view line) {
    if (line.ends_with('\n')) line.remove_suffix(1);
    return line;
}

// Words, runs of spaces, and single signs.
std::vector<std::string_view> split_words(std::string_view line) {
    std::vector<std::string_view> out;
    for (std::size_t at = 0; at < line.size();) {
        std::size_t end = at + 1;
        const auto run = [&](auto same) { while (end < line.size() && same(line[end])) ++end; };
        if (is_word(line[at])) run(is_word);
        else if (is_space(line[at])) run(is_space);
        out.push_back(line.substr(at, end - at));
        at = end;
    }
    return out;
}

// The words of a line without order or spaces: enough to see fast how alike
// two lines are.
struct Bag {
    std::vector<std::string_view> words; // sorted
    std::size_t size = 0;                // bytes
};

Bag bag_of(std::string_view line) {
    Bag out;
    if (line.size() > kLongestLine) return out;
    for (const std::string_view word : split_words(line)) {
        if (is_space(word.front())) continue;
        out.words.push_back(word);
        out.size += word.size();
    }
    std::sort(out.words.begin(), out.words.end());
    return out;
}

// 1: the same words. 0: none in common.
float alike(const Bag& one, const Bag& other) {
    if (one.size == 0 || other.size == 0) return 0;
    std::size_t shared = 0;
    for (std::size_t i = 0, j = 0; i < one.words.size() && j < other.words.size();) {
        const int order = one.words[i].compare(other.words[j]);
        if (order == 0) {
            shared += one.words[i].size();
            ++i;
            ++j;
        } else if (order < 0) ++i;
        else ++j;
    }
    return 2.0f * static_cast<float>(shared) / static_cast<float>(one.size + other.size);
}

std::vector<Bag> bags_of(const std::vector<std::string_view>& lines) {
    std::vector<Bag> out;
    out.reserve(lines.size());
    for (const std::string_view line : lines) out.push_back(bag_of(without_break(line)));
    return out;
}

// The pairs in order that are most alike together: a table with the best sum
// for each number of lines taken from both sides, then the way back through it.
std::vector<LinePair> best_pairs(const std::vector<Bag>& before, const std::vector<Bag>& now) {
    const std::size_t width = now.size() + 1;
    std::vector<float> best((before.size() + 1) * width, 0);
    std::vector<float> likeness(before.size() * now.size());
    for (std::size_t i = 0; i < before.size(); ++i) {
        for (std::size_t j = 0; j < now.size(); ++j) {
            const float value = alike(before[i], now[j]);
            likeness[i * now.size() + j] = value;
            const float paired = value >= kAlike ? best[i * width + j] + value : 0;
            best[(i + 1) * width + j + 1] = std::max({paired, best[i * width + j + 1], best[(i + 1) * width + j]});
        }
    }
    std::vector<LinePair> out;
    std::size_t i = before.size();
    std::size_t j = now.size();
    while (i > 0 && j > 0) {
        const float here = best[i * width + j];
        if (here == best[(i - 1) * width + j]) --i;
        else if (here == best[i * width + j - 1]) --j;
        else out.push_back({static_cast<int>(--i), static_cast<int>(--j)});
    }
    std::reverse(out.begin(), out.end());
    return out;
}

// Where each word of a line starts, and the end of the last one.
std::vector<int> starts_of(const std::vector<std::string_view>& words) {
    std::vector<int> out = {0};
    for (const std::string_view word : words) out.push_back(out.back() + static_cast<int>(word.size()));
    return out;
}

// Two marks with only a space or one sign between them read as one.
void add_piece(std::vector<Piece>& pieces, Piece piece) {
    constexpr int kTiny = 1;
    if (piece.from == piece.to) return;
    if (!pieces.empty() && piece.from - pieces.back().to <= kTiny) pieces.back().to = piece.to;
    else pieces.push_back(piece);
}

void trim_spaces(std::vector<Piece>& pieces, std::string_view line) {
    for (Piece& piece : pieces) {
        while (piece.from < piece.to && is_space(line[static_cast<std::size_t>(piece.from)])) ++piece.from;
        while (piece.from < piece.to && is_space(line[static_cast<std::size_t>(piece.to - 1)])) --piece.to;
    }
    std::erase_if(pieces, [](const Piece& piece) { return piece.from == piece.to; });
}

bool covers_most(const std::vector<Piece>& pieces, std::string_view line) {
    constexpr float kMost = 0.75f;
    int marked = 0;
    for (const Piece& piece : pieces) marked += piece.to - piece.from;
    const std::size_t start = std::min(line.find_first_not_of(" \t"), line.size());
    return static_cast<float>(marked) > kMost * static_cast<float>(line.size() - start);
}

} // namespace

WordMarks changed_words(std::string_view before, std::string_view now) {
    before = without_break(before);
    now = without_break(now);
    if (before.size() > kLongestLine || now.size() > kLongestLine) return {};
    const std::vector<std::string_view> old_words = split_words(before);
    const std::vector<std::string_view> new_words = split_words(now);
    const std::vector<int> old_starts = starts_of(old_words);
    const std::vector<int> new_starts = starts_of(new_words);
    const auto at = [](const std::vector<int>& starts, int word) { return starts[static_cast<std::size_t>(word)]; };
    WordMarks out;
    for (const Block& block : line_difference(old_words, new_words)) {
        add_piece(out.before, {at(old_starts, block.before), at(old_starts, block.before + block.removed)});
        add_piece(out.now, {at(new_starts, block.now), at(new_starts, block.now + block.added)});
    }
    WordMarks trimmed = out;
    trim_spaces(trimmed.before, before);
    trim_spaces(trimmed.now, now);
    // When only spaces changed, they are the news and stay marked.
    if (!trimmed.before.empty() || !trimmed.now.empty()) out = std::move(trimmed);
    if (covers_most(out.before, before) && covers_most(out.now, now)) return {};
    return out;
}

std::vector<LinePair> pair_lines(const std::vector<std::string_view>& before, const std::vector<std::string_view>& now) {
    constexpr std::size_t kBiggestTable = 40'000; // cells
    const std::vector<Bag> old_bags = bags_of(before);
    const std::vector<Bag> new_bags = bags_of(now);
    const bool table = before.size() * now.size() <= kBiggestTable;
    if (before.size() != now.size()) return table ? best_pairs(old_bags, new_bags) : std::vector<LinePair>();
    std::vector<LinePair> out;
    for (std::size_t i = 0; i < before.size(); ++i) {
        if (alike(old_bags[i], new_bags[i]) >= kAlike) out.push_back({static_cast<int>(i), static_cast<int>(i)});
    }
    return out.size() == before.size() || !table ? out : best_pairs(old_bags, new_bags);
}

AllMarks mark_words(const std::vector<std::string_view>& before, const std::vector<std::string_view>& now, const std::vector<Block>& blocks) {
    AllMarks out;
    const auto part = [](const std::vector<std::string_view>& lines, int from, int count) {
        const auto start = lines.begin() + from;
        return std::vector<std::string_view>(start, start + count);
    };
    for (const Block& block : blocks) {
        if (block.removed == 0 || block.added == 0) continue;
        for (const LinePair& pair : pair_lines(part(before, block.before, block.removed), part(now, block.now, block.added))) {
            const int old_line = block.before + pair.before;
            const int new_line = block.now + pair.now;
            out.pairs.push_back({old_line, new_line});
            WordMarks marks = changed_words(before[static_cast<std::size_t>(old_line)], now[static_cast<std::size_t>(new_line)]);
            if (!marks.before.empty()) out.before[old_line] = std::move(marks.before);
            if (!marks.now.empty()) out.now[new_line] = std::move(marks.now);
        }
    }
    return out;
}

} // namespace guoi::git
