#include "own_folder.hpp"
#include "sample_commands.hpp"

#include "look/themes.hpp"
#include "look/widgets.hpp"
#include "settings/settings_view.hpp"
#include "settings/theme_cards.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

namespace {

bamboo::Element page(bamboo::Ui& ui, bool& reset) {
    if (std::exchange(reset, false)) ui.set_scroll_offset("settings", 0);
    bamboo::Element root = bamboo::div().flex_col().size_full();
    root.child(settings::settings_page(ui, test::sample_commands(), {}, {}));
    return root.child(look::overlays(ui));
}

} // namespace

TEST_CASE("all sixteen themes are shown as cards, four to a row, and wrap in a narrow window") {
    const test::OwnFolder folder;
    look::close_overlays();
    bool reset = true;
    test::Stage wide([&reset](bamboo::Ui& ui) { return page(ui, reset); }, 900, 1200);
    if (!wide.works()) return;
    for (const look::Theme& theme : look::themes()) {
        CAPTURE(theme.name);
        CHECK(wide.shows(theme.name));
    }
    // Four cards per row in the 640 px column.
    const float first_row = wide.place_of("Guoi Dark").y;
    CHECK(wide.place_of("Ink").y == doctest::Approx(first_row));
    CHECK(wide.place_of("Tokyo Night").y > first_row + 50);
    const float light_row = wide.place_of("Guoi Light").y;
    CHECK(wide.place_of("GitHub Light").y == doctest::Approx(light_row));

    // In a narrow window cards wrap instead of running past the right edge.
    bool narrow_reset = true;
    test::Stage narrow([&narrow_reset](bamboo::Ui& ui) { return page(ui, narrow_reset); }, 480, 1400);
    if (!narrow.works()) return;
    for (const look::Theme& theme : look::themes()) {
        const bamboo::Rect box = narrow.place_of(theme.name);
        CHECK(box.x + box.w <= 480);
    }
    CHECK(narrow.place_of("Bamboo Night").y > narrow.place_of("Guoi Dark").y + 50);
}

TEST_CASE("clicking cards picks a theme, and following the desktop keeps one dark and one light choice") {
    const test::OwnFolder folder;
    look::close_overlays();
    bool reset = true;
    test::Stage stage([&reset](bamboo::Ui& ui) { return page(ui, reset); }, 900, 1200);
    if (!stage.works()) return;

    REQUIRE(stage.click("MaskAI"));
    CHECK(settings::current().theme == settings::Theme::dark);
    CHECK(settings::current().dark_theme == "maskai");

    REQUIRE(stage.click("Rice Paper"));
    CHECK(settings::current().theme == settings::Theme::light);
    CHECK(settings::current().light_theme == "rice");

    REQUIRE(stage.click("On"));
    CHECK(settings::current().theme == settings::Theme::system);

    REQUIRE(stage.click("Dracula"));
    CHECK(settings::current().theme == settings::Theme::system);
    CHECK(settings::current().dark_theme == "dracula");

    REQUIRE(stage.click("GitHub Light"));
    CHECK(settings::current().theme == settings::Theme::system);
    CHECK(settings::current().light_theme == "github-light");

    // Switching Follow the desktop off keeps the shade that is on screen now.
    settings::remembered().light_desktop = true;
    REQUIRE(stage.click("Off"));
    CHECK(settings::current().theme == settings::Theme::light);
    CHECK(settings::theme_id() == "github-light");
}
