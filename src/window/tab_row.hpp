// The row of tabs above the code.
#pragma once

#include "window/tabs.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <utility>

namespace guoi::window {

class TabRow {
public:
    struct Hooks {
        std::function<void(int tab)> show;
        std::function<void(int tab)> keep; // a double click: this file stays
        std::function<void(int tab)> close;
        std::function<void(int tab, int place)> move;
        std::function<void(int tab, float x, float y)> menu;
    };
    explicit TabRow(Hooks hooks) : m_hooks(std::move(hooks)) {}

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui, Tabs& tabs);

private:
    [[nodiscard]] bamboo::Element one(bamboo::Ui& ui, const Tab& tab, const TabName& name, bool chosen);
    void add_pointer(bamboo::Ui& ui, bamboo::Element& element, int tab);
    void dropped(const Tabs& tabs, const bamboo::DropEvent& drop);
    void bring_into_view(bamboo::Ui& ui, bamboo::Rect tab);

    Hooks m_hooks;
    int m_under_pointer = 0;
    int m_shown = 0;
    int m_tries = 0; // left, to bring the shown tab into view
    std::pair<float, float> m_widths; // of the shown tab and of the room, at the last look
    bamboo::Rect m_room;
};

} // namespace guoi::window
