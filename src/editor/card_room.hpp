// Where cards go: right under or over their lines, inside the window, and never
// on top of each other.
#pragma once

#include "editor/view.hpp"

#include <bamboo/core/frame.hpp>

#include <optional>
#include <vector>

namespace guoi::editor {

struct CardPlace {
    bamboo::Rect box; // in pixels of the code area
    bool above = false;
    float away = 0; // the space between it and its line
};

// The room that all cards share: what one card gets, the next ones cannot have.
class CardRoom {
public:
    // Both as they are in the window. A card may hang out of the code, but not
    // out of the window.
    CardRoom(const bamboo::Rect& code, const bamboo::Rect& window);

    // `letter` is where the card belongs, in pixels of the code area, `before`
    // where the card is already: it stays on that side while it fits. Nothing
    // when its letter is not seen, or when the cards before it left no room.
    [[nodiscard]] std::optional<CardPlace> give(const bamboo::Rect& letter, const Card& card, const std::optional<CardPlace>& before = {});

private:
    [[nodiscard]] std::optional<CardPlace> find(const bamboo::Rect& letter, const Card& card, const std::optional<CardPlace>& before) const;
    [[nodiscard]] CardPlace squeeze(const bamboo::Rect& letter, bamboo::Rect box) const;
    [[nodiscard]] std::optional<CardPlace> beyond_others(const bamboo::Rect& letter, bamboo::Rect box) const;
    // Without its own line under it, too.
    [[nodiscard]] bool is_free(const bamboo::Rect& box, const bamboo::Rect& letter) const;
    [[nodiscard]] bamboo::Rect line_of(const bamboo::Rect& letter) const { return {0, letter.y, m_code.w, letter.h}; }

    bamboo::Rect m_code;
    bamboo::Rect m_room; // the window without its edges, in pixels of the code area
    std::vector<bamboo::Rect> m_taken;
};

} // namespace guoi::editor
