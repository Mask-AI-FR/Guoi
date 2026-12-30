// A card next to the code that is as high as what is in it, up to a limit;
// from there on it scrolls. The height is known only after bamboui laid the
// card out once, so for one picture it is there but cannot be seen.
#pragma once

#include "editor/view.hpp"

#include <functional>
#include <memory>
#include <string>

namespace guoi::lsp {

class FittedCard {
public:
    struct Content {
        text::Position at;
        float width = 0;
        float shift = 0; // see editor::Card
        std::function<bamboo::Element(bamboo::Ui&)> build;
    };

    // `id` is unique in the window. The view must live longer.
    FittedCard(editor::View& view, std::string id);
    ~FittedCard();
    FittedCard(const FittedCard&) = delete;
    FittedCard& operator=(const FittedCard&) = delete;

    void show(Content content); // instead of what it shows now
    void hide();
    [[nodiscard]] bool shown() const;

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::lsp
