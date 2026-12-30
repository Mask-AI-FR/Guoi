#include "editor/indent.hpp"
#include "editor/line_blocks.hpp"
#include "editor/line_commands.hpp"

#include <algorithm>
#include <climits>
#include <string>

namespace guoi::editor {

using text::Edit;

namespace {

// One line that takes part: empty ones are left alone.
struct Candidate {
    std::size_t start = 0; // of the line, in the text
    std::string bytes;
    std::size_t indent = 0;
};

std::vector<Candidate> candidates(const Pane& pane) {
    std::vector<Candidate> all;
    std::vector<Candidate> with_words;
    for (const LineBlock& block : touched_lines(pane)) {
        for (int line = block.first; line <= block.last; ++line) {
            std::string bytes = pane.text().line(line);
            const std::size_t indent = indent_of(bytes).size();
            all.push_back({pane.text().line_start(line), std::move(bytes), indent});
            if (indent < all.back().bytes.size()) with_words.push_back(all.back());
        }
    }
    return with_words.empty() ? all : with_words;
}

std::string_view words_of(const Candidate& line) { return std::string_view(line.bytes).substr(line.indent); }

void toggle_line_comments(const std::vector<Candidate>& lines, const std::string& sign, std::vector<Edit>& edits) {
    const bool all = std::all_of(lines.begin(), lines.end(), [&](const Candidate& line) { return words_of(line).starts_with(sign); });
    std::size_t least = SIZE_MAX;
    for (const Candidate& line : lines) least = std::min(least, line.indent);
    for (const Candidate& line : lines) {
        if (!all) {
            edits.push_back({line.start + least, 0, sign + " "});
            continue;
        }
        const bool space = words_of(line).substr(sign.size()).starts_with(' ');
        edits.push_back({line.start + line.indent, sign.size() + (space ? 1 : 0), ""});
    }
}

// Languages without a sign for "the rest of this line" (CSS, HTML) get every
// line wrapped on its own, so that a part can be taken back later.
void toggle_wrapped_comments(const std::vector<Candidate>& lines, const syntax::Language& language, std::vector<Edit>& edits) {
    const std::string& open = language.block_open;
    const std::string& close = language.block_close;
    const bool all = std::all_of(lines.begin(), lines.end(), [&](const Candidate& line) {
        return words_of(line).starts_with(open) && words_of(line).ends_with(close) && words_of(line).size() >= open.size() + close.size();
    });
    for (const Candidate& line : lines) {
        const std::size_t start = line.start + line.indent;
        const std::size_t end = line.start + line.bytes.size();
        if (!all) {
            edits.push_back({start, 0, open + " "});
            edits.push_back({end, 0, " " + close});
            continue;
        }
        const std::string_view inside = words_of(line).substr(open.size(), words_of(line).size() - open.size() - close.size());
        const std::size_t left = inside.starts_with(' ') ? 1 : 0;
        const std::size_t right = inside.size() > left && inside.ends_with(' ') ? 1 : 0;
        edits.push_back({start, open.size() + left, ""});
        edits.push_back({end - close.size() - right, close.size() + right, ""});
    }
}

} // namespace

void comment_lines(Pane& pane) {
    const syntax::Language& language = pane.syntax.language();
    if (language.line_comment.empty() && language.block_open.empty()) return;
    pane.act([&] {
        std::vector<Edit> edits;
        const std::vector<Candidate> lines = candidates(pane);
        if (!language.line_comment.empty()) toggle_line_comments(lines, language.line_comment, edits);
        else toggle_wrapped_comments(lines, language, edits);
        change_lines(pane, std::move(edits));
    });
}

} // namespace guoi::editor
