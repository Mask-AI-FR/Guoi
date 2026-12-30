// Where every piece of text is on the screen, counted in rows and cells: the
// lines, minus the folded ones, plus the pieces of those too long for the
// window when long lines go on below. It knows nothing about pixels.
#pragma once

#include "editor/folding.hpp"
#include "editor/line.hpp"
#include "editor/row_counts.hpp"
#include "text/text.hpp"

#include <unordered_map>
#include <vector>

namespace guoi::editor {

class Layout {
public:
    explicit Layout(text::Text text);

    struct Row {
        int line = 0;
        int piece = 0;      // 0 = the first row of the line
        int from = 0;       // bytes of the line in this row
        int to = 0;
        int first_cell = 0; // the cell of the line where this row starts
        int indent = 0;     // empty cells before a piece that goes on
        bool last = true;   // the line ends in this row
    };
    struct Spot {
        int row = 0;
        int cell = 0;
    };

    [[nodiscard]] const text::Text& text() const { return m_text; }
    [[nodiscard]] int rows() const;
    [[nodiscard]] Row row(int number) const;
    // The first row of a line. A hidden line gives that of the line that hides it.
    [[nodiscard]] int row_of_line(int line) const;
    [[nodiscard]] Spot spot(text::Position place) const;
    // The place at a cell of a row; the nearer side of a character when `nearest` is set.
    [[nodiscard]] text::Position place(int row, float cell, bool nearest = true) const;
    // Stays valid until the text changes or forget_lines() is called.
    [[nodiscard]] const Line& line(int number) const;
    void forget_lines() const { m_lines.clear(); }
    [[nodiscard]] std::size_t lines_kept() const { return m_lines.size(); }

    // `width` is what fits into the window, in cells; 0 = lines are never broken.
    void set_shape(int tab_size, int width);
    [[nodiscard]] int tab_size() const { return m_tab_size; }
    [[nodiscard]] int width() const { return m_width; }
    void changed(const text::Text& now, const std::vector<text::Change>& changes);

    [[nodiscard]] const Folding& folding() const { return m_folding; }
    void fold(syntax::Fold part);
    void unfold(int first_line);
    void unfold_all();
    void fold_all(const std::vector<syntax::Fold>& parts);
    bool reveal(int line); // opens what hides the line
    void refresh_folds(const std::vector<syntax::Fold>& known);

private:
    struct Kept {
        Line line;
        Pieces pieces;
    };
    // One folded part, with the sums that turn rows into lines and back.
    struct Hidden {
        int first_line = 0;
        int last_line = 0;
        int next_row = 0;     // the row after the line that stays visible
        int rows_through = 0; // rows hidden by this part and all before it
    };
    [[nodiscard]] const Kept& kept(int number) const;
    [[nodiscard]] int full_row(int line) const { return m_counts.empty() ? line : m_counts.before(line); }
    [[nodiscard]] const Hidden* hiding(int line) const;
    [[nodiscard]] std::vector<int> count(int first, int last) const;
    void follow_counts(const std::vector<text::Change>& changes);
    void hide();

    text::Text m_text;
    int m_tab_size = 4;
    int m_width = 0;
    RowCounts m_counts; // empty while every line is one row
    Folding m_folding;
    std::vector<Hidden> m_hidden;
    mutable std::unordered_map<int, Kept> m_lines;
};

} // namespace guoi::editor
