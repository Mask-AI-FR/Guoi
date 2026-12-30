// What a stage is made of. Only its own two files need it: stage.cpp (drawing,
// keyboard, time) and stage_pointer.cpp (pointer, dragging, wheel).
#pragma once

#include "support/screen.hpp"
#include "support/seen.hpp"
#include "support/stage.hpp"
#include "support/stage_ui.hpp"

#include <bamboo/core/dragdrop.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace guoi::test {

using bamboo::Node;
using bamboo::NodeId;

struct Timer {
    float at = 0;
    std::function<void()> task;
};

inline bamboo::Frame& frame() { return bamboo::detail::frame(); }

// The first ancestor, itself included, that `wanted` says yes to.
template <class Wanted> Node* upwards(NodeId from, Wanted wanted) {
    for (NodeId id = from; id != bamboo::kInvalidNode; id = frame().node(id).parent) {
        if (wanted(frame().node(id))) return &frame().node(id);
    }
    return nullptr;
}

struct Stage::State {
    std::function<bamboo::Element(bamboo::Ui&)> view;
    StageUi ui;
    bamboo::Embedded* screen = nullptr;
    std::vector<std::uint8_t> pixels;
    std::vector<Timer> timers;
    float now = 0;
    int builds = 0;
    std::string text; // of the field that has the keyboard, and what is selected in it
    std::size_t from = 0;
    std::size_t to = 0;
    bamboo::DragSession carried;
    std::string held; // the surface that follows the pointer

    void draw_once();
    void draw();
    void grant_wish();
    void show_what_it_holds();
    void enter();
    void move_to(float x, float y);
    bool press_left();
    bool in_surface(int key, int mods);
    void in_field(int key, int mods);
    void put(std::string_view words);
    [[nodiscard]] bool take_global(const bamboo::GlobalKeyEvent& event);
    void press(bamboo::GlobalKeyEvent event);
};

} // namespace guoi::test
