#include "editor/clipboard.hpp"

#include "editor/batch.hpp"
#include "editor/indent.hpp"
#include "editor/line_blocks.hpp"
#include "editor/line_commands.hpp"
#include "text/columns.hpp"
#include "text/encoding.hpp"

#include <bamboo/core/primary_selection.hpp>

#include <algorithm>
#include <climits>
#include <optional>
#include <string>

namespace guoi::editor {

namespace {

// What the clipboard cannot tell: how the text was copied. Shared by all files,
// and only used while the clipboard still holds this very text.
struct Copied {
    std::string text;
    std::vector<std::string> parts; // one per cursor
    int first_indent = 0;           // cells before the first copied letter's line
    bool whole_lines = false;
};

Copied& last_copy() {
    static Copied copied;
    return copied;
}

bool any_selected(const std::vector<Cursor>& cursors) {
    return std::any_of(cursors.begin(), cursors.end(), [](const Cursor& cursor) { return !cursor.empty(); });
}

int indent_cells(std::string_view line, int tab_size) { return text::cell_of_byte(line, static_cast<int>(indent_of(line).size()), tab_size); }

Copied copied_now(const Pane& pane) {
    Copied out;
    const std::vector<Cursor>& cursors = pane.document.cursors();
    out.whole_lines = std::all_of(cursors.begin(), cursors.end(), [](const Cursor& cursor) { return cursor.empty(); });
    if (out.whole_lines) {
        for (const LineBlock& block : touched_lines(pane)) {
            out.parts.push_back(pane.text().slice(pane.text().line_start(block.first), pane.text().line_end(block.last)) + "\n");
            out.text += out.parts.back();
        }
        return out;
    }
    for (const Cursor& cursor : cursors) {
        if (cursor.empty()) continue;
        if (!out.parts.empty()) out.text += "\n";
        out.parts.push_back(pane.text().slice(cursor.from(), cursor.to()));
        out.text += out.parts.back();
    }
    const std::size_t start = std::find_if(cursors.begin(), cursors.end(), [](const Cursor& cursor) { return !cursor.empty(); })->from();
    out.first_indent = indent_cells(pane.text().line(pane.text().line_at(start)), pane.options.tab_size);
    return out;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    std::size_t start = 0;
    for (std::size_t end = text.find('\n'); end != std::string::npos; end = text.find('\n', start)) {
        out.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    out.push_back(text.substr(start));
    return out;
}

// How far the first line stood from the left before it was copied. Programs
// only hand over the text, so without our own note it is read off the next line.
int first_indent(const std::vector<std::string>& lines, const std::optional<Copied>& own, const Options& options) {
    if (const int cells = indent_cells(lines.front(), options.tab_size); cells > 0) return cells;
    if (own) return own->first_indent;
    const auto next = std::find_if(lines.begin() + 1, lines.end(), [](const std::string& line) { return indent_of(line).size() < line.size(); });
    if (next == lines.end()) return 0;
    const std::size_t last = lines.front().find_last_not_of(" \t");
    const bool opens = last != std::string::npos && std::string_view(":{([").find(lines.front()[last]) != std::string_view::npos;
    return std::max(indent_cells(*next, options.tab_size) - (opens ? options.tab_size : 0), 0);
}

std::string indent_of_cells(int cells, const Options& options) {
    if (!options.tabs) return std::string(static_cast<std::size_t>(std::max(cells, 0)), ' ');
    const int tabs = std::max(cells, 0) / std::max(options.tab_size, 1);
    return std::string(static_cast<std::size_t>(tabs), '\t') + std::string(static_cast<std::size_t>(std::max(cells, 0) - tabs * options.tab_size), ' ');
}

// Moves all lines of `text` by as much as its first line moves.
std::string fitted(const Pane& pane, const std::string& text, const Cursor& cursor, const std::optional<Copied>& own) {
    const text::Position place = pane.text().position(cursor.from());
    if (place.column == 0 || text.find('\n') == std::string::npos) return text;
    std::vector<std::string> lines = lines_of(text);
    const std::string before = pane.text().line(place.line).substr(0, static_cast<std::size_t>(place.column));
    const bool in_indent = indent_of(before).size() == before.size();
    const int distance = indent_cells(before, pane.options.tab_size) - first_indent(lines, own, pane.options);
    if (in_indent) lines.front().erase(0, indent_of(lines.front()).size());
    std::string out = lines.front();
    for (auto line = lines.begin() + 1; line != lines.end(); ++line) {
        const std::size_t indent = indent_of(*line).size();
        out += "\n";
        if (indent == line->size()) continue; // an empty line needs no indent
        out += indent_of_cells(indent_cells(*line, pane.options.tab_size) + distance, pane.options) + line->substr(indent);
    }
    return out;
}

void put_lines_above(Pane& pane, const std::string& text) {
    pane.act([&] {
        std::vector<text::Edit> edits;
        for (const LineBlock& block : touched_lines(pane)) edits.push_back({pane.text().line_start(block.first), 0, text});
        pane.change(std::move(edits), {});
    });
}

// `own` is our note about this text, when it was copied here.
void paste_words(Pane& pane, const std::string& bytes, const std::optional<Copied>& own) {
    if (bytes.empty()) return;
    const std::string text = text::cleaned(bytes);
    const std::vector<Cursor> cursors = pane.document.cursors();
    if (own && own->whole_lines && !any_selected(cursors)) return put_lines_above(pane, text);
    // As many parts as cursors: each gets its own.
    std::vector<std::string> parts = own ? own->parts : std::vector<std::string>{};
    if (cursors.size() > 1 && parts.size() != cursors.size()) parts = lines_of(text);
    const bool one_each = cursors.size() > 1 && parts.size() == cursors.size();
    pane.act([&] {
        Batch batch;
        for (std::size_t i = 0; i < cursors.size(); ++i) {
            const std::string& part = one_each ? parts[i] : text;
            batch.put(cursors[i].from(), cursors[i].to() - cursors[i].from(), fitted(pane, part, cursors[i], own));
        }
        batch.run(pane);
    });
}

} // namespace

void copy(Pane& pane) {
    if (!pane.ui) return;
    last_copy() = copied_now(pane);
    pane.ui->set_clipboard_text(last_copy().text);
}

void cut(Pane& pane) {
    if (!pane.ui) return;
    copy(pane);
    if (last_copy().whole_lines) return delete_lines(pane);
    pane.act([&] {
        Batch batch;
        for (const Cursor& cursor : std::vector<Cursor>(pane.document.cursors())) batch.put(cursor.from(), cursor.to() - cursor.from(), "");
        batch.run(pane);
    });
}

void paste(Pane& pane) {
    if (!pane.ui) return;
    const std::string bytes = pane.ui->get_clipboard_text();
    paste_words(pane, bytes, last_copy().text == bytes ? std::optional(last_copy()) : std::nullopt);
}

void offer_selection(const Pane& pane) {
    if (any_selected(pane.document.cursors())) bamboo::set_primary_selection(copied_now(pane).text);
}

void paste_selection(Pane& pane, text::Position place) {
    const std::string bytes = bamboo::primary_selection();
    if (bytes.empty()) return;
    const std::size_t at = pane.text().offset(place);
    pane.act([&] { pane.document.set_cursors({{at, at}}); }, Screen::Reveal::none);
    paste_words(pane, bytes, std::nullopt);
}

} // namespace guoi::editor
