#include "editor/row_text.hpp"

#include "look/tokens.hpp"
#include "text/columns.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

using syntax::Kind;
using syntax::Span;

// Walks the colours of a line from left to right.
class Colours {
public:
    Colours(const std::vector<Span>& spans, int column) : m_end(spans.end()) {
        m_at = std::partition_point(spans.begin(), spans.end(), [column](const Span& span) { return span.to <= column; });
    }
    [[nodiscard]] Kind at(int column) {
        while (m_at != m_end && m_at->to <= column) ++m_at;
        return m_at != m_end && m_at->from <= column ? m_at->kind : Kind::plain;
    }

private:
    std::vector<Span>::const_iterator m_at;
    std::vector<Span>::const_iterator m_end;
};

class Writer {
public:
    void write(std::string_view bytes, Kind kind, bool underline = false) {
        const bool same = !m_out.runs.empty() && kind == m_kind && underline == m_underline;
        if (!same) start(kind, underline);
        m_out.runs.back().text += bytes;
        m_out.text += bytes;
    }
    RowText done(int cell) {
        m_out.cell = cell;
        return std::move(m_out);
    }

private:
    void start(Kind kind, bool underline) {
        bamboo::TextRun run;
        run.color = look::code_colour(kind);
        run.italic = kind == Kind::emphasis;
        run.underline = underline;
        if (kind == Kind::strong || kind == Kind::heading) run.weight = bamboo::FontWeight::Bold;
        m_out.runs.push_back(std::move(run));
        m_kind = kind;
        m_underline = underline;
    }

    RowText m_out;
    Kind m_kind = Kind::plain;
    bool m_underline = false;
};

// An escape code or another sign without a shape gets the small picture Unicode has for it.
std::string visible(char32_t control) {
    if (control < 0x20) return text::encode(0x2400 + control);
    return text::encode(control == 0x7F ? U'\u2421' : U'\uFFFD');
}

} // namespace

RowText row_text(const Line& line, const Layout::Row& row, const std::vector<Span>& colours, int from, int to, const Unfinished* unfinished) {
    const std::string_view bytes = line.bytes();
    const int skipped = std::max(from - row.indent, 0);
    int column = std::max(line.column_at(static_cast<float>(row.first_cell + skipped), false), row.from);
    int cell = line.cell_of(column);
    const int start = cell - row.first_cell + row.indent;
    const int end = row.first_cell + to - row.indent;
    Colours kinds(colours, column);
    Writer writer;
    while (cell < end) {
        if (unfinished && unfinished->column == column) writer.write(unfinished->text, Kind::plain, true);
        if (column >= row.to) break;
        const text::Shown next = text::shown_at(bytes, column, cell, line.tab_size());
        const std::string_view character = bytes.substr(static_cast<std::size_t>(column), static_cast<std::size_t>(next.next - column));
        const char32_t codepoint = text::decode(character, 0).codepoint;
        if (codepoint == U'\t') writer.write(std::string(static_cast<std::size_t>(next.cells), ' '), Kind::plain);
        else if (text::is_control(codepoint)) writer.write(visible(codepoint), Kind::comment);
        else writer.write(character, kinds.at(column));
        column = next.next;
        cell += next.cells;
    }
    return writer.done(start);
}

} // namespace guoi::editor
