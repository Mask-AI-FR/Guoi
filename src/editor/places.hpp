// Where places in the text go when it is edited: cursors, underlines, folded
// parts and search results all move along with it.
#pragma once

#include "text/text.hpp"

#include <vector>

namespace guoi::editor {

// What happens to a place exactly where new text is put in.
enum class Stick {
    before, // the new text comes after it
    behind  // the new text comes before it, as with a caret while typing
};

[[nodiscard]] std::size_t moved(std::size_t place, const text::Change& change, Stick stick = Stick::behind);
[[nodiscard]] text::Position moved(text::Position place, const text::Change& change, Stick stick = Stick::behind);

// The same for edits that have not happened yet and all speak about the text as
// it is now.
class Moves {
public:
    Moves() = default;
    // `edits` in the order of the text, without overlaps.
    explicit Moves(const std::vector<text::Edit>& edits);
    void add(std::size_t at, std::size_t removed, std::size_t inserted); // behind all others
    [[nodiscard]] std::size_t operator()(std::size_t place, Stick stick = Stick::behind) const;

private:
    struct Stop {
        std::size_t at = 0;
        std::size_t removed = 0;
        std::size_t inserted = 0;
        std::size_t new_at = 0; // where `at` is after all edits before this one
    };
    std::vector<Stop> m_stops;
};

// Edits in the order of the text, inside a text of `size` bytes, without
// overlaps and without those that change nothing. Two at one place keep the
// order they came in.
[[nodiscard]] std::vector<text::Edit> in_order(std::vector<text::Edit> edits, std::size_t size);

} // namespace guoi::editor
