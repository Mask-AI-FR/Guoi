// What floats next to a place in the text: suggestions and help.
#pragma once

#include "editor/card_room.hpp"
#include "editor/view.hpp"

#include <bamboo/ui/element.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::editor {

struct Pane;

class Cards {
public:
    struct Shown {
        std::string id;
        Card card;
        std::optional<CardPlace> place;             // where the last build put it, if it could be seen
        bamboo::NodeId node = bamboo::kInvalidNode; // in the tree of that build
    };

    void show(std::string_view id, Card card); // a new one goes on top
    bool hide(std::string_view id);            // true when it was there
    [[nodiscard]] bool shown(std::string_view id) const;
    [[nodiscard]] const std::vector<Shown>& all() const { return m_shown; }

    void follow(const std::vector<text::Change>& changes);
    // Builds the cards into `frame`, which begins where the code does and must
    // not clip: they may hang out of it.
    void draw(Pane& pane, bamboo::Element& frame);
    // While the text glides nothing is built; the cards are moved along by hand.
    void scrolled_to(float top);

private:
    void find_places(const Pane& pane);

    std::vector<Shown> m_shown;
    float m_built_at = 0; // the scroll place of the last build
};

} // namespace guoi::editor
