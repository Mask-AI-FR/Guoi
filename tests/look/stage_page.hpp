// The start of every behaviour test here: a stage with the overlays on top and
// nothing left open from the test before.
#pragma once

#include "look/widgets.hpp"
#include "support/stage.hpp"

#include <functional>
#include <utility>

namespace guoi::test {

inline std::function<bamboo::Element(bamboo::Ui&)> with_overlays(std::function<bamboo::Element(bamboo::Ui&)> view) {
    look::close_overlays();
    return [view = std::move(view)](bamboo::Ui& ui) {
        bamboo::Element root = bamboo::div().flex_col().size_full().p(20).gap(10).items_start().bg(look::tokens().frame);
        return root.child(view(ui)).child(look::overlays(ui));
    };
}

} // namespace guoi::test
