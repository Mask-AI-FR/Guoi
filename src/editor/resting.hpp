// Notices when the pointer rests on a word, and when it is gone again. Going
// from the word to the help that opened for it is not leaving.
#pragma once

#include "text/text.hpp"

#include <bamboo/core/app.hpp>

namespace guoi::editor {

struct Pane;

class Resting {
public:
    // The code is drawn now. After each drawing the window says again where the
    // pointer is, although nobody moved it: a file that opens under it, or a
    // side bar that shifts the code, does not ask for help.
    void drawn(const bamboo::Ui& ui) { m_seen_at = ui.pointer_position(); }
    // Where the pointer is in the code area.
    void move(Pane& pane, float x, float y);
    // It left the code or a card.
    void leave(Pane& pane);
    void enter_card() {
        ++m_turn;
        m_leaving = false;
    }
    // Typing, scrolling and clicking end it at once. Nothing new begins before
    // the pointer really moves: who types does not ask for help.
    void stop(Pane& pane);

private:
    void tell_rests(Pane& pane, int turn); // unless something happened since that turn
    void end_soon(Pane& pane); // not at once: it may be on its way to the card
    void tell_left(Pane& pane);

    text::Range m_word;   // under the pointer
    bool m_over = false;  // m_word means something
    bool m_told = false;  // the owner knows that the pointer rests there
    bool m_leaving = false;
    bamboo::PointerPosition m_seen_at; // in the window; only another place is a movement
    int m_turn = 0; // an old timer does nothing
};

} // namespace guoi::editor
