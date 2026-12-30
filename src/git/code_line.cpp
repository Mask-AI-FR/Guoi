#include "git/code_line.hpp"

#include "git/comparison.hpp"
#include "look/tokens.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <string>

namespace guoi::git {

namespace {

// Each tab becomes the spaces up to its next stop, and what hides is seen.
std::string for_the_eye(std::string_view line, int from, int to) {
    const std::string_view part = line.substr(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from));
    if (part.find('\t') == std::string_view::npos) return text::all_seen(part);
    std::string out;
    for (int at = from; at < to; ++at) {
        const char sign = line[static_cast<std::size_t>(at)];
        if (sign != '\t') {
            out.push_back(sign);
            continue;
        }
        const int cell = text::cell_of_byte(line, at, kTab);
        out.append(static_cast<std::size_t>(kTab - cell % kTab), ' ');
    }
    return text::all_seen(out);
}

// Never in the middle of a character.
int cut_at(std::string_view line) {
    std::size_t end = std::min(line.size(), static_cast<std::size_t>(kLongestShown));
    while (end > 0 && end < line.size() && (static_cast<unsigned char>(line[end]) & 0xC0) == 0x80) --end;
    return static_cast<int>(end);
}

} // namespace

CodeText code_text(std::string_view line, const std::vector<syntax::Span>& colours) {
    CodeText out;
    const int size = cut_at(line);
    const auto put = [&out](std::string text, bamboo::Color colour) {
        out.text += text;
        out.runs.push_back({.text = std::move(text), .color = colour});
    };
    const auto add = [&](int from, int to, bamboo::Color colour) {
        if (from < to) put(for_the_eye(line, from, to), colour);
    };
    int at = 0;
    for (const syntax::Span& span : colours) {
        const int from = std::clamp(span.from, at, size);
        const int to = std::clamp(span.to, from, size);
        add(at, from, look::tokens().text);
        add(from, to, look::code_colour(span.kind));
        at = to;
    }
    add(at, size, look::tokens().text);
    if (size < static_cast<int>(line.size())) put("\u2026", look::tokens().faint);
    return out;
}

Cells cells_of(std::string_view line, const Piece& piece) {
    const int size = cut_at(line);
    return {text::cell_of_byte(line, std::min(piece.from, size), kTab), text::cell_of_byte(line, std::min(piece.to, size), kTab)};
}

} // namespace guoi::git
