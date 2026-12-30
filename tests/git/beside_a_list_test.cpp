// A difference is a page of the window, beside the side bar. The list in there
// can be longer than the window, and must not take anything away from the page.
#include "git/diff_view.hpp"
#include "platform/tasks.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using namespace guoi::git;

namespace {

using bamboo::div;
using bamboo::px;

// Put together like the window: both parts share the height the title bar leaves.
struct Window {
    DiffView view;
    test::Stage stage;

    Window(const Versions& versions, float list)
        : view("/shop/list.txt", versions, "On disk", "Here"),
          stage([this, list](bamboo::Ui& ui) {
              bamboo::Element side = div().flex_col().w(px(240)).shrink(0).min_h(px(0)).child(div().h(px(list)).shrink(0));
              bamboo::Element page = div().flex_col().grow().min_w(px(0)).child(view.build(ui));
              bamboo::Element middle = div().flex_row().grow().min_h(px(0)).child(std::move(side)).child(std::move(page));
              return div().flex_col().size_full().child(div().h(px(48)).shrink(0)).child(std::move(middle));
          }, 900, 600) {
        platform::settle();
        stage.draw();
    }
};

} // namespace

TEST_CASE("a difference has the whole height of its page, however long the list beside it is") {
    Versions versions; // twice the same text: the page says so in its middle
    versions.before = text::Text("bread\n");
    versions.now = versions.before;
    float usual = 0;
    {
        const Window window(versions, 100);
        if (!window.stage.works()) return;
        usual = window.stage.place_of("No changes").y;
        REQUIRE_MESSAGE(usual > 250, window.stage.words());
    }
    const Window window(versions, 5000);
    CHECK(window.stage.place_of("No changes").y == usual);
}
