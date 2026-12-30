// What was scrolled far down and then has less to show. Only the rows on screen
// are built, so these must be chosen by where the end is now and not by where it was.
#include "bakery.hpp"
#include "git/diff_view.hpp"
#include "keys/keys.hpp"
#include "open_folder.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

// So many lines, all of them changed.
Versions changed_lines(int count, const std::string& was, const std::string& is) {
    std::string before;
    std::string now;
    for (int i = 1; i <= count; ++i) {
        before += was + " " + std::to_string(i) + "\n";
        now += is + " " + std::to_string(i) + "\n";
    }
    Versions out;
    out.before = text::Text(before);
    out.now = text::Text(now);
    return out;
}

} // namespace

TEST_CASE("a difference that was scrolled to its end shows the shorter one that comes next") {
    DiffView view("/shop/shorter.txt", changed_lines(200, "bread", "cake"), "On disk", "Here");
    test::Stage stage([&view](bamboo::Ui& ui) { return bamboo::div().flex_col().size_full().child(view.build(ui)); }, 900, 400);
    if (!stage.works()) return;
    const auto rest = [&stage] {
        platform::settle();
        stage.draw();
        platform::settle(); // the colours come last
        stage.draw();
    };
    rest();
    view.focus();
    stage.draw();
    stage.press(keys::kEnd);
    REQUIRE_MESSAGE(stage.shows("cake 200"), stage.words());
    view.show(changed_lines(2, "bread", "pie"));
    rest();
    CHECK_MESSAGE(stage.shows("bread 1"), stage.words());
    CHECK(stage.shows("pie 2"));
}

TEST_CASE("a list of changes that was scrolled to its end shows the few files that are left") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    for (int i = 10; i < 90; ++i) Sandbox::write(root + "/cakes/cake-" + std::to_string(i) + ".txt", "cake\n");
    OpenFolder open(root);
    if (!open.stage.works()) return;
    REQUIRE_MESSAGE(open.stage.click("cake-10.txt"), open.stage.words());
    open.stage.press(keys::kEnd);
    REQUIRE_MESSAGE(open.stage.shows("prices.py"), open.stage.words());
    REQUIRE_FALSE(open.stage.shows("cake-10.txt"));
    // Somebody commits the cakes in a terminal.
    Sandbox::git(root, {"add", "cakes"});
    Sandbox::git(root, {"commit", "--quiet", "--message", "Bake eighty cakes"});
    open.look_again();
    CHECK_MESSAGE(open.stage.shows("orders.py"), open.stage.words());
    CHECK(open.stage.shows("prices.py"));
}
