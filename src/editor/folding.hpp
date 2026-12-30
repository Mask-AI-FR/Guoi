// Which parts of a file are folded. They move along when the text changes, and
// open by themselves when something inside must be seen.
#pragma once

#include "syntax/syntax.hpp"
#include "text/text.hpp"

#include <vector>

namespace guoi::editor {

class Folding {
public:
    void fold(syntax::Fold part);
    void unfold(int first_line);
    void clear() { m_folded.clear(); }

    [[nodiscard]] bool empty() const { return m_folded.empty(); }
    // The folded part that starts at this line, if any.
    [[nodiscard]] const syntax::Fold* at(int first_line) const;
    [[nodiscard]] bool hides(int line) const;
    // Opens every part that hides the line. True when there was one.
    bool reveal(int line);

    void follow(const std::vector<text::Change>& changes);
    // The language knows better where a part ends, such as before its closing
    // bracket. A part never gets longer by that: a line somebody writes below it,
    // and which belongs to it, would vanish under their hands.
    void refresh(const std::vector<syntax::Fold>& known);

    // Those that are not inside another folded one, in order.
    [[nodiscard]] std::vector<syntax::Fold> outer() const;

private:
    std::vector<syntax::Fold> m_folded; // by first line, one per first line, may be inside each other
};

} // namespace guoi::editor
