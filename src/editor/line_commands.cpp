#include "editor/line_commands.hpp"

#include "editor/batch.hpp"
#include "editor/indent.hpp"
#include "editor/line_blocks.hpp"
#include "editor/typing.hpp"

#include <algorithm>
#include <string>

namespace guoi::editor {

using text::Edit;

namespace {

std::string lines_of(const text::Text& text, int first, int last) { return text.slice(text.line_start(first), text.line_end(last)); }

// Swaps a block with the visible line above or below it.
void add_move(const Pane& pane, LineBlock block, bool up, std::vector<Edit>& edits) {
    const text::Text& text = pane.text();
    if (up) {
        if (block.first == 0) return;
        const int above = pane.layout.row(pane.layout.row_of_line(block.first) - 1).line;
        const std::string other = lines_of(text, above, block.first - 1);
        edits.push_back({text.line_start(above), other.size() + 1, ""});
        if (block.last + 1 < text.line_count()) edits.push_back({text.line_start(block.last + 1), 0, other + "\n"});
        else edits.push_back({text.size(), 0, "\n" + other});
        return;
    }
    if (block.last + 1 >= text.line_count()) return;
    const syntax::Fold* part = pane.layout.folding().at(block.last + 1);
    const int below = part ? std::min(part->last_line, text.line_count() - 1) : block.last + 1;
    const std::string other = lines_of(text, block.last + 1, below);
    edits.push_back({text.line_start(block.first), 0, other + "\n"});
    edits.push_back({text.line_end(block.last), other.size() + 1, ""});
}

} // namespace

void indent_lines(Pane& pane) {
    pane.act([&] {
        std::vector<Edit> edits;
        for (const LineBlock& block : touched_lines(pane)) {
            for (int line = block.first; line <= block.last; ++line) {
                const std::size_t start = pane.text().line_start(line);
                const bool empty = pane.text().line_end(line) == start;
                if (!empty || block.first == block.last) edits.push_back({start, 0, indent_step(pane.options)});
            }
        }
        change_lines(pane, std::move(edits));
    });
}

void outdent_lines(Pane& pane) {
    pane.act([&] {
        std::vector<Edit> edits;
        for (const LineBlock& block : touched_lines(pane)) {
            for (int number = block.first; number <= block.last; ++number) {
                const std::string line = pane.text().line(number);
                std::size_t size = 0;
                while (size < static_cast<std::size_t>(std::max(pane.options.tab_size, 1)) && size < line.size() && line[size] == ' ') ++size;
                if (size < line.size() && line[size] == '\t' && static_cast<int>(size) < pane.options.tab_size) ++size;
                if (size > 0) edits.push_back({pane.text().line_start(number), size, ""});
            }
        }
        change_lines(pane, std::move(edits));
    });
}

void move_lines(Pane& pane, bool up) {
    pane.act([&] {
        std::vector<Edit> edits;
        for (const LineBlock& block : touched_lines(pane)) add_move(pane, block, up, edits);
        if (!edits.empty()) pane.change(std::move(edits), {});
    });
}

void copy_lines(Pane& pane, bool up) {
    pane.act([&] {
        std::vector<Edit> edits;
        std::vector<Cursor> after = pane.document.cursors();
        std::size_t added = 0;
        auto cursor = after.begin();
        for (const LineBlock& block : touched_lines(pane)) {
            const std::string copy = lines_of(pane.text(), block.first, block.last) + "\n";
            const std::size_t end = pane.text().line_end(block.last);
            for (; cursor != after.end() && cursor->from() <= end; ++cursor) {
                const std::size_t shift = added + (up ? 0 : copy.size());
                *cursor = {cursor->anchor + shift, cursor->head + shift};
            }
            added += copy.size();
            edits.push_back({pane.text().line_start(block.first), 0, copy});
        }
        pane.change(std::move(edits), std::move(after));
    });
}

void delete_lines(Pane& pane) {
    pane.act([&] {
        const text::Text& text = pane.text();
        std::vector<Edit> edits;
        std::vector<text::Position> carets;
        int gone = 0;
        for (const LineBlock& block : touched_lines(pane)) {
            carets.push_back({block.first - gone, 0});
            gone += block.last - block.first + 1;
            const bool to_end = block.last + 1 >= text.line_count();
            const std::size_t start = to_end && block.first > 0 ? text.line_end(block.first - 1) : text.line_start(block.first);
            edits.push_back({start, (to_end ? text.size() : text.line_start(block.last + 1)) - start, ""});
        }
        if (carets.size() == 1) carets.front().column = pane.caret().column;
        pane.change(std::move(edits), {});
        std::vector<Cursor> after;
        for (const text::Position& caret : carets) {
            const std::size_t place = pane.text().offset({std::min(caret.line, pane.text().line_count() - 1), caret.column});
            after.push_back({place, place});
        }
        pane.document.set_cursors(std::move(after));
    });
}

void join_lines(Pane& pane) {
    pane.act([&] {
        const text::Text& text = pane.text();
        std::vector<Edit> edits;
        for (const LineBlock& block : touched_lines(pane)) {
            const int last = std::max(block.last, block.first + 1);
            for (int line = block.first; line < last && line + 1 < text.line_count(); ++line) {
                const std::string before = text.line(line);
                const std::string next = text.line(line + 1);
                const std::size_t words = before.find_last_not_of(" \t") == std::string::npos ? before.size() : before.find_last_not_of(" \t") + 1;
                const std::size_t indent = indent_of(next).size();
                const std::size_t start = text.line_start(line) + words;
                const bool space = words > 0 && indent < next.size() && next[indent] != ')';
                edits.push_back({start, text.line_start(line + 1) + indent - start, space ? " " : ""});
            }
        }
        pane.change(std::move(edits), {});
    });
}

void new_line(Pane& pane, bool above) {
    pane.act([&] {
        Batch batch;
        int done = -1;
        for (const Cursor& cursor : std::vector<Cursor>(pane.document.cursors())) {
            const text::Position place = pane.text().position(cursor.head);
            if (place.line == done) continue;
            done = place.line;
            const std::string line = pane.text().line(place.line);
            const std::string indent(indent_of(line));
            if (above) {
                batch.put(pane.text().line_start(place.line), 0, indent + "\n", {indent.size(), indent.size()});
                continue;
            }
            const bool deeper = opened_by(pane, {place.line, static_cast<int>(line.size())}, line, "").deeper;
            batch.put(pane.text().line_end(place.line), 0, "\n" + indent + (deeper ? indent_step(pane.options) : ""));
        }
        batch.run(pane);
    });
}

void select_lines(Pane& pane) {
    pane.act([&] {
        std::vector<Cursor> cursors = pane.document.cursors();
        for (Cursor& cursor : cursors) {
            const std::size_t start = pane.text().line_start(pane.text().line_at(cursor.from()));
            const int last = pane.text().line_at(cursor.to());
            cursor = {start, last + 1 < pane.text().line_count() ? pane.text().line_start(last + 1) : pane.text().size()};
        }
        pane.document.set_cursors(std::move(cursors));
    }, Screen::Reveal::exact);
}

void sort_lines(Pane& pane) {
    const auto lower = [](std::string text) {
        for (char& letter : text) letter = letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter | 0x20) : letter;
        return text;
    };
    pane.act([&] {
        std::vector<Edit> edits;
        std::vector<Cursor> after;
        for (const LineBlock& block : touched_lines(pane)) {
            std::vector<std::pair<std::string, std::string>> lines;
            for (int line = block.first; line <= block.last; ++line) {
                std::string bytes = pane.text().line(line);
                lines.emplace_back(lower(bytes), bytes);
            }
            std::stable_sort(lines.begin(), lines.end());
            std::string sorted = lines.front().second;
            for (std::size_t i = 1; i < lines.size(); ++i) sorted += "\n" + lines[i].second;
            const std::size_t start = pane.text().line_start(block.first);
            after.push_back({start, start + sorted.size()});
            edits.push_back({start, sorted.size(), std::move(sorted)});
        }
        pane.change(std::move(edits), std::move(after));
    });
}

} // namespace guoi::editor
