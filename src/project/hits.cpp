#include "project/hits.hpp"
#include "text/columns.hpp"

#include <algorithm>

namespace guoi::project {

namespace {

// Bytes kept around a match. A line can be a whole program without a break.
constexpr std::size_t kBefore = 80;
constexpr std::size_t kAfter = 200;
constexpr std::size_t kLongestMatch = 300;
constexpr std::string_view kDots = "\u2026";

bool starts_character(char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }

// The nearest place at or before `at` that does not cut a character.
std::size_t whole(std::string_view line, std::size_t at) {
    while (at > 0 && at < line.size() && !starts_character(line[at])) --at;
    return at;
}

// Tabs and other signs without a picture would leave holes in a line of a list.
void tidy(std::string& line) {
    for (char& c : line) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) c = ' ';
    }
}

} // namespace

HitMaker::HitMaker(std::string_view text, bool with_groups)
    : m_text(text), m_with_groups(with_groups), m_end(std::min(text.find('\n'), text.size())) {}

// The end of the line is remembered: looking for it again for each match would
// take for ever in a file that is one long line.
text::Position HitMaker::go_to(std::size_t offset) {
    while (m_end < offset) {
        m_start = m_end + 1;
        m_end = std::min(m_text.find('\n', m_start), m_text.size());
        ++m_line;
    }
    return {m_line, static_cast<int>(offset - m_start)};
}

Hit HitMaker::make(const text::Match& match) {
    Hit out;
    out.range.start = go_to(match.start);
    const std::string_view line = m_text.substr(m_start, m_end - m_start);
    const std::size_t start = match.start - m_start;
    const std::size_t end = whole(line, std::min({match.end - m_start, line.size(), start + kLongestMatch}));
    const std::size_t first = std::min(line.find_first_not_of(" \t"), start);
    const std::size_t from = start > first + kBefore ? whole(line, start - kBefore) : first;
    const std::size_t to = whole(line, std::min(line.size(), end + kAfter));
    if (from > first) out.line = kDots;
    out.from = out.line.size() + start - from;
    out.to = out.line.size() + end - from;
    out.line += line.substr(from, to - from);
    if (to < line.size()) out.line += kDots;
    tidy(out.line);
    // A match can end in a later line. The next one never starts before that end.
    out.range.end = go_to(match.end);
    if (m_with_groups) out.groups.assign(match.groups.begin(), match.groups.end());
    return out;
}

std::vector<Hit> hits_in(std::string_view text, const text::SearchFor& wanted, std::size_t most) {
    std::vector<Hit> out;
    text::Matcher matcher(wanted);
    HitMaker maker(text, wanted.pattern);
    static_cast<void>(matcher.each(text, [&](const text::Match& match) {
        if (match.start != match.end) out.push_back(maker.make(match));
        return out.size() < most;
    }));
    return out;
}

float width_of(std::string_view words, LetterWidth letter) {
    float out = 0;
    for (std::size_t at = 0; at < words.size();) {
        const auto next = static_cast<std::size_t>(text::next_character(words, static_cast<int>(at)));
        out += letter(words.substr(at, next - at));
        at = next;
    }
    return out;
}

Hit fitted(const Hit& hit, float room, LetterWidth letter, float behind) {
    const std::string_view line = hit.line;
    const float before = width_of(line.substr(0, hit.from), letter);
    const float match = width_of(line.substr(hit.from, hit.to - hit.from), letter) + behind;
    const float after = width_of(line.substr(hit.to), letter);
    const float dots = letter(kDots);
    // What has no room behind the match is cut with dots too, and without a place
    // of their own they would take the last letters of the match.
    const float end = std::min(after, dots);
    if (before + match + end <= room) return hit;
    const float left = std::max(room - dots - match - end, 0.0f);
    float keep = std::max(left / 3, left - (after - end));
    std::size_t from = hit.from;
    while (from > 0) {
        const auto one = static_cast<std::size_t>(text::previous_character(line, static_cast<int>(from)));
        keep -= letter(line.substr(one, from - one));
        if (keep < 0) break;
        from = one;
    }
    if (from == 0) return hit; // nothing stands before the match that could be left out
    Hit out = hit;
    out.line = std::string(kDots) + hit.line.substr(from);
    out.from = kDots.size() + hit.from - from;
    out.to = kDots.size() + hit.to - from;
    return out;
}

std::size_t number_of(std::string_view text) { return std::hash<std::string_view>{}(text); }

} // namespace guoi::project
