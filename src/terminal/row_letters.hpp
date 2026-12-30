// The letters of one row, as few pieces of text as possible. Every piece starts
// at its own cell, so signs stay in their columns whatever a font thinks of them.
#pragma once

#include "terminal/line.hpp"

#include <bamboo/core/app.hpp>

#include <string>
#include <vector>

namespace guoi::terminal {

struct Pane;

class RowLetters {
public:
    struct Look {
        bamboo::Color colour;
        Style style; // only what concerns the letters
    };
    struct Piece {
        int cell = 0;
        std::string text;
        std::vector<bamboo::TextRun> runs;
    };

    // `cells` is how many the sign takes in the terminal.
    void add(char32_t sign, int cell, int cells, const Look& look);
    // Puts the accents of the row on their signs and gives back what there is to draw.
    [[nodiscard]] std::vector<Piece> take(const Line& row);

private:
    struct Sign {
        char32_t sign = 0;
        int cell = 0;
        int cells = 1;
        std::size_t look = 0;
    };
    std::vector<Sign> m_signs;
    std::vector<Look> m_looks;
};

[[nodiscard]] bamboo::Element text_of_piece(const Pane& pane, RowLetters::Piece& piece, float top);

} // namespace guoi::terminal
