// Draws the rows of the code that are in the window, and a few around them.
#pragma once

#include "editor/bars.hpp"
#include "editor/input_method.hpp"
#include "editor/pane.hpp"

#include <bamboo/ui/element.hpp>

#include <optional>
#include <vector>

namespace guoi::editor {

// The rows one build draws, and where they are.
struct Scene {
    Pane& pane;
    int first_row = 0;
    std::vector<Layout::Row> rows;
    std::vector<Bar> bars;
    float width = 0;
    std::optional<Composing> composing; // letters that are not in the text yet

    [[nodiscard]] float y_of(int row) const { return static_cast<float>(row - first_row) * pane.screen.sizes().row; }
    [[nodiscard]] int end_row() const { return first_row + static_cast<int>(rows.size()); }
    [[nodiscard]] float height() const { return static_cast<float>(rows.size()) * pane.screen.sizes().row; }
};

[[nodiscard]] Scene scene_of(Pane& pane);

// What one row shows of a longer piece of text, in cells of the row.
struct RowPart {
    int row = 0;
    int from = 0;
    int to = 0;
    bool goes_on = false; // up to the end of the line, and further
};
[[nodiscard]] std::vector<RowPart> row_parts(const Scene& scene, text::Position from, text::Position to);

// Everything of these rows. The parent is as tall as the whole text.
[[nodiscard]] bamboo::Element draw_rows(const Scene& scene);

// The numbers and the bars beside them.
void draw_margin(const Scene& scene, bamboo::Element& block);
// What is behind the letters: the line of the caret, selected text, matches.
void draw_backgrounds(const Scene& scene, bamboo::Element& block);
// Lines under errors and advice. The text starts at `inset` inside `body`.
void draw_marks(const Scene& scene, bamboo::Element& body, float inset);

// The small button at the end of a folded line, in the code area. Empty width
// when the line is not folded.
[[nodiscard]] bamboo::Rect fold_button(const Pane& pane, int line);

} // namespace guoi::editor
