#include "editor/card_room.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

constexpr float kGap = 3;    // between a card and its line, or another card
constexpr float kMargin = 8; // to the edges of the window

// They overlap, or have less than the gap between them.
bool too_near(const bamboo::Rect& a, const bamboo::Rect& b) {
    constexpr float kLeast = kGap - 0.5f; // half a pixel for rounding
    const bool across = a.x < b.x + b.w + kLeast && b.x < a.x + a.w + kLeast;
    return across && a.y < b.y + b.h + kLeast && b.y < a.y + a.h + kLeast;
}

float top_beside(const bamboo::Rect& other, float height, bool above, float away = kGap) {
    return above ? other.y - away - height : other.y + other.h + away;
}

} // namespace

CardRoom::CardRoom(const bamboo::Rect& code, const bamboo::Rect& window)
    : m_code(code), m_room{window.x - code.x + kMargin, window.y - code.y + kMargin, window.w - 2 * kMargin, window.h - 2 * kMargin} {}

std::optional<CardPlace> CardRoom::give(const bamboo::Rect& letter, const Card& card, const std::optional<CardPlace>& before) {
    const bool seen = letter.y + letter.h > 0 && letter.y < m_code.h && letter.x > -letter.w && letter.x < m_code.w;
    if (!seen) return std::nullopt;
    const std::optional<CardPlace> place = find(letter, card, before);
    if (!place) return std::nullopt;
    m_taken.push_back(place->box);
    // Its line is what somebody writes or reads just now: no card covers that.
    m_taken.push_back(line_of(letter));
    return place;
}

std::optional<CardPlace> CardRoom::find(const bamboo::Rect& letter, const Card& card, const std::optional<CardPlace>& before) const {
    const float rightmost = std::max(m_room.x + m_room.w - card.width, m_room.x);
    bamboo::Rect box{std::clamp(letter.x + card.shift, m_room.x, rightmost), 0, card.width, card.height};
    for (const bool above : {before ? before->above : card.above, card.above, !card.above}) {
        box.y = top_beside(letter, box.h, above);
        if (is_free(box, letter)) return CardPlace{box, above, kGap};
    }
    if (m_taken.empty()) return squeeze(letter, box);
    // A list gets shorter with each letter. The card beyond it does not move
    // along: somebody may be reading it.
    if (before) {
        box.y = top_beside(letter, box.h, before->above, before->away);
        if (is_free(box, letter)) return CardPlace{box, before->above, before->away};
    }
    return beyond_others(letter, box);
}

// Too high for both sides of the line: where more room is, over the line itself.
CardPlace CardRoom::squeeze(const bamboo::Rect& letter, bamboo::Rect box) const {
    const bool above = letter.y - m_room.y > m_room.y + m_room.h - letter.y - letter.h;
    const float lowest = std::max(m_room.y + m_room.h - box.h, m_room.y);
    box.y = std::clamp(top_beside(letter, box.h, above), m_room.y, lowest);
    return {box, above, kGap};
}

// On the far side of a card that is in the way, as near to its line as possible.
std::optional<CardPlace> CardRoom::beyond_others(const bamboo::Rect& letter, bamboo::Rect box) const {
    std::vector<CardPlace> places;
    for (const bamboo::Rect& other : m_taken) {
        for (const bool above : {true, false}) {
            box.y = top_beside(other, box.h, above);
            const bool over = box.y < letter.y;
            if (is_free(box, letter)) places.push_back({box, over, over ? letter.y - box.y - box.h : box.y - letter.y - letter.h});
        }
    }
    const auto nearest = std::min_element(places.begin(), places.end(), [](const CardPlace& a, const CardPlace& b) { return a.away < b.away; });
    return nearest == places.end() ? std::nullopt : std::optional(*nearest);
}

bool CardRoom::is_free(const bamboo::Rect& box, const bamboo::Rect& letter) const {
    if (box.y < m_room.y || box.y + box.h > m_room.y + m_room.h || too_near(box, line_of(letter))) return false;
    return std::none_of(m_taken.begin(), m_taken.end(), [&box](const bamboo::Rect& other) { return too_near(box, other); });
}

} // namespace guoi::editor
