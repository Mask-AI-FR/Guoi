// The code area in pixels: how big letters and rows are, which part of the text
// is seen, and which place is under the pointer.
#pragma once

#include "editor/layout.hpp"

#include <bamboo/core/app.hpp>

#include <optional>
#include <string>
#include <utility>

namespace guoi::editor {

// Everything grows with the letters. At the size of the drawing (12.5) these
// are its numbers: rows of 20, numbers up to 34, the bar at 42, text at 56.
struct Sizes {
    float font = 13;
    float row = 21;
    float cell = 7.8f;
    float numbers = 35;  // right edge of the line numbers
    float bar = 43;      // left edge of the bar beside them
    float text = 57;     // where the text starts
    float lift = 2;      // empty space above the letters inside a row
};
[[nodiscard]] Sizes sizes_for(float font_size, int line_count);

class Screen {
public:
    Screen(const Layout& layout, std::string scroll_key);

    static constexpr float kTop = 4;
    static constexpr int kSpareRows = 20; // built outside the window, for smooth scrolling

    [[nodiscard]] const std::string& scroll_key() const { return m_scroll_key; }
    [[nodiscard]] const Sizes& sizes() const { return m_sizes; }

    // At the start of each build: sizes, then where to scroll to. What came out
    // only while drawing would make the text jump at the next drawing.
    void measure(bamboo::Ui& ui, float font_size);
    void settle();
    // The place of the code area in the window. True when it is new. A caret that
    // was seen is still seen when a panel opens below it.
    bool set_area(bamboo::Rect area, text::Position caret);
    [[nodiscard]] const bamboo::Rect& area() const { return m_area; }
    [[nodiscard]] float height() const;
    [[nodiscard]] int cells_across() const; // of text that fits beside the numbers

    // Something covers the top right corner, this high. The text can be scrolled
    // out from under it, and stays where it is when it comes and goes.
    void set_room_above(float room);

    // In the content.
    [[nodiscard]] float top_of(int row) const { return kTop + m_room + static_cast<float>(row) * m_sizes.row; }
    [[nodiscard]] float content_height() const;
    [[nodiscard]] bool all_seen() const; // the whole text is in the window: nothing to scroll
    [[nodiscard]] float scroll_y() const;
    [[nodiscard]] float scroll_x() const { return m_left; }
    void scroll_x_to(float left);
    void scroll_y_to(float top) { m_wanted_top = top; }
    // A wheel turn glides for a moment, and nothing new is drawn meanwhile.
    // What the user types must be seen at once, so it ends the glide.
    void stop_gliding();
    void forget_widest() { m_widest_known = false; } // the text changed: settle() measures it again
    [[nodiscard]] float widest_x() const; // the most that scroll_x can be

    [[nodiscard]] int first_row() const; // the first one seen, even in part
    [[nodiscard]] int top_row() const;   // the same, but one that is cut in half does not count
    [[nodiscard]] int last_row() const;
    // The rows to draw, those just outside the window too: first and one past the last.
    [[nodiscard]] std::pair<int, int> drawn_rows() const;
    [[nodiscard]] int row_at(float y) const; // in the code area; may be outside the text

    [[nodiscard]] text::Position place_at(float x, float y) const;
    // Where a place is, in the code area. The width is that of one character.
    [[nodiscard]] bamboo::Rect rect_of(text::Position place) const;

    enum class Reveal {
        none,    // stay where the window is
        nearest, // as little scrolling as possible, with a row to spare
        exact,   // the same without the spare row: what the mouse touches must not move
        middle,  // in the middle when it is not in the window yet
        top      // as the first line
    };
    void reveal(text::Position place, Reveal how);

    // A place of the text and how far below the upper edge of the window it is,
    // to put it back there after rows came or went above it or got another
    // height. Nothing at the start of the text: there the window stays at the start.
    struct Held {
        text::Position place;
        float y = 0;
    };
    [[nodiscard]] std::optional<Held> hold(text::Position place) const;
    [[nodiscard]] std::optional<Held> hold_top() const; // the first row in the window
    void put_back(const Held& held);
    [[nodiscard]] bool sees(text::Position place) const; // its row, even in part
    // Up or down only: along the start of the lines people read.
    void keep_seen(text::Position place);

private:
    struct Wish {
        text::Position place;
        Reveal how = Reveal::nearest;
    };
    [[nodiscard]] float top_for(const Wish& wish) const;
    [[nodiscard]] float left_for(const Wish& wish) const;
    void settle_top();
    void settle_left();
    [[nodiscard]] bool fits() const; // the whole text would fit into the window

    const Layout& m_layout;
    std::string m_scroll_key;
    bamboo::Ui* m_ui = nullptr;
    Sizes m_sizes;
    bamboo::Rect m_area{};
    float m_left = 0;
    float m_room = 0; // free space above the text
    float m_stays = 0; // how far a text that fits can be scrolled all the same
    int m_widest = 0; // in cells, of the lines drawn since the text changed
    bool m_widest_known = false;
    std::optional<float> m_wanted_top; // taken over at the next build
    std::optional<Wish> m_wish;
};

} // namespace guoi::editor
