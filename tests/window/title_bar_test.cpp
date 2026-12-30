#include "window/title_bar.hpp"

#include "look/widgets.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

namespace {

// Rests on each place at the right end, one button after the other, and
// collects what the tips say.
std::string tips_at_the_right(bamboo::WindowAbilities desktop) {
    look::close_overlays();
    test::Stage stage([desktop](bamboo::Ui& ui) {
        window::TitleBar bar;
        bar.folder = "bakery";
        bar.room = window::title_room(ui.width(), {});
        bar.desktop = desktop;
        bamboo::Element root = bamboo::div().flex_col().size_full();
        return root.child(window::title_bar(ui, bar)).child(look::overlays(ui));
    });
    if (!stage.works()) return {};
    std::string out;
    for (const float from_right : {82.0f, 52.0f, 22.0f}) {
        stage.hover(400, 300);
        stage.wait(1);
        stage.hover(900 - from_right, 24);
        stage.wait(1);
        for (const char* words : {"Minimise", "Fill the screen", "Close"}) {
            if (stage.shows(words)) out += std::string(words) + ", ";
        }
    }
    return out;
}

} // namespace

TEST_CASE("the window buttons are only those the desktop knows something for") {
    const std::string usual = tips_at_the_right({});
    if (usual.empty()) return; // no graphics driver here
    CHECK(usual == "Minimise, Fill the screen, Close, ");
    CHECK(tips_at_the_right({.minimize = false}) == "Fill the screen, Close, ");
    // Full screen takes its place.
    CHECK(tips_at_the_right({.minimize = false, .maximize = false}) == "Fill the screen, Close, ");
}
