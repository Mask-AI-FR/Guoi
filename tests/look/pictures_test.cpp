// Pictures of every widget, to look at. Skipped unless asked for:
//   PICTURES=<folder> guoi_look_tests --no-skip -tc="picture*"
#include "support/picture.hpp"

#include "look/widget_page.hpp"

#include <doctest/doctest.h>

#include <cstdlib>
#include <string>

using namespace guoi;

namespace {

bamboo::Element whole(bamboo::Ui& ui, test::WidgetPage& page) {
    bamboo::Element root = bamboo::div().flex_col().size_full().bg(look::tokens().frame);
    return root.child(page.build(ui)).child(look::overlays(ui));
}

} // namespace

TEST_CASE("pictures of every widget" * doctest::skip()) {
    const char* folder = std::getenv("PICTURES");
    const std::string place = folder ? folder : ".";
    look::load_fonts();
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        test::WidgetPage page;
        const std::string name = place + (shade == look::Shade::dark ? "/widgets-dark.png" : "/widgets-light.png");
        CHECK(test::save_picture(name, 1280, 800, [&page](bamboo::Ui& ui) { return whole(ui, page); }));
    }
    look::choose(look::Shade::dark, look::Accent::green);
}
