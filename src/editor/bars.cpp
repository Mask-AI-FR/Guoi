#include "editor/bars.hpp"

#include <algorithm>

namespace guoi::editor {

using syntax::Fold;
using syntax::SymbolKind;

namespace {

bool is_function(SymbolKind kind) { return kind == SymbolKind::function || kind == SymbolKind::method; }

struct Part {
    Fold lines;
    int title = 0; // the line that stays when it is folded
};

// Not always the first one: "@dataclass" alone would not say which class it is.
Part part_of(const syntax::Symbol& symbol) {
    const int name = symbol.name_range.start.line;
    return {{symbol.first_line, symbol.last_line}, name > symbol.first_line && name <= symbol.last_line ? name : symbol.first_line};
}

// A function inside another one does not get a bar of its own: the outer one is
// what the reader is in. Headings count only where there is no code.
std::vector<Part> parts_of(const std::vector<syntax::Symbol>& symbols, const std::vector<Fold>& folds) {
    std::vector<Part> out;
    int end_of_function = -1;
    for (const syntax::Symbol& symbol : symbols) {
        const bool counts = is_function(symbol.kind) || symbol.kind == SymbolKind::type;
        if (!counts || symbol.first_line <= end_of_function) continue;
        if (is_function(symbol.kind)) end_of_function = symbol.last_line;
        out.push_back(part_of(symbol));
    }
    if (!out.empty()) return out;
    for (const syntax::Symbol& symbol : symbols) {
        if (symbol.kind == SymbolKind::heading) out.push_back(part_of(symbol));
    }
    if (!out.empty()) return out;
    for (const Fold& fold : folds) out.push_back({fold, fold.first_line});
    return out;
}

bool blank(const text::Text& text, int line) { return text.line(line).find_first_not_of(" \t") == std::string::npos; }

// Cuts parts that contain others, so that every line has at most one bar.
class Cutter {
public:
    Cutter(const text::Text& text, int first_line, int last_line) : m_text(text), m_first(first_line), m_last(last_line) {}

    void add(Part part) {
        while (!m_open.empty() && m_open.back().part.lines.last_line < part.lines.first_line) close();
        if (!m_open.empty()) {
            part.lines.last_line = std::min(part.lines.last_line, m_open.back().part.lines.last_line);
            put(m_open.back(), part.lines.first_line - 1);
        }
        m_open.push_back({part, part.lines.first_line, true});
    }

    std::vector<Bar> done() {
        while (!m_open.empty()) close();
        std::sort(m_out.begin(), m_out.end(), [](const Bar& a, const Bar& b) { return a.first_line < b.first_line; });
        return std::move(m_out);
    }

private:
    struct Open {
        Part part;
        int next = 0;       // the first line that has no bar yet
        bool first = true;  // nothing of it was put yet
    };

    void close() {
        const int last = m_open.back().part.lines.last_line;
        put(m_open.back(), last);
        m_open.pop_back();
        if (!m_open.empty()) m_open.back().next = std::max(m_open.back().next, last + 1);
    }

    void put(Open& open, int last) {
        const int first = open.next;
        const bool start = std::exchange(open.first, false);
        if (last < first || last < m_first || first > m_last) return;
        Bar bar{first, last, {open.part.title, open.part.lines.last_line}};
        // Between two functions of a class there are only empty lines most of
        // the time; a bar beside those would say nothing.
        while (!start && bar.first_line <= bar.last_line && blank(m_text, bar.first_line)) ++bar.first_line;
        while (!start && bar.last_line >= bar.first_line && blank(m_text, bar.last_line)) --bar.last_line;
        if (bar.first_line <= bar.last_line) m_out.push_back(bar);
    }

    const text::Text& m_text;
    int m_first;
    int m_last;
    std::vector<Open> m_open;
    std::vector<Bar> m_out;
};

} // namespace

std::vector<Bar> bars(const std::vector<syntax::Symbol>& symbols, const std::vector<Fold>& folds, const text::Text& text, int first_line, int last_line) {
    Cutter cutter(text, first_line, last_line);
    for (const Part& part : parts_of(symbols, folds)) cutter.add(part);
    return cutter.done();
}

const Bar* bar_at(const std::vector<Bar>& bars, int line) {
    const auto after = std::partition_point(bars.begin(), bars.end(), [line](const Bar& bar) { return bar.first_line <= line; });
    if (after == bars.begin()) return nullptr;
    const Bar& bar = *std::prev(after);
    return line <= bar.last_line ? &bar : nullptr;
}

} // namespace guoi::editor
