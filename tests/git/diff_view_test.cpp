// The view of the differences of one file, used the way a person does.
#include "bakery.hpp"
#include "git/diff_view.hpp"
#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "support/seen.hpp"
#include "support/stage.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

struct Seen {
    std::shared_ptr<Repository> repository;
    std::vector<std::pair<std::string, int>> opened;
    std::unique_ptr<DiffView> view;
    test::Stage stage;

    Seen(const std::string& root, const std::string& file, int width = 900, int height = 400) : stage([this](bamboo::Ui& ui) { return page(ui); }, width, height) {
        repository = std::make_shared<Repository>(root, [] { platform::repaint(); });
        repository->refresh();
        platform::settle();
        view = std::make_unique<DiffView>(repository, root + "/" + file, [this](const std::string& path, int line) { opened.emplace_back(path, line); });
        look::close_overlays();
        rest();
    }
    explicit Seen(std::unique_ptr<DiffView> given) : view(std::move(given)), stage([this](bamboo::Ui& ui) { return page(ui); }, 900, 400) { rest(); }

    bamboo::Element page(bamboo::Ui& ui) const {
        bamboo::Element out = bamboo::div().flex_col().size_full();
        if (view) out.child(view->build(ui));
        return out.child(look::overlays(ui));
    }
    void rest() {
        platform::settle();
        stage.draw();
        platform::settle(); // the colours come last
        stage.draw();
    }
    // Of the row a text stands in.
    [[nodiscard]] float height_of(std::string_view words) const { return stage.place_of(words).y; }
    // The switch is the last sign in the bar when all is in sight.
    void press_side_by_side(int width) {
        constexpr int kUndoButton = 113;
        stage.click(static_cast<float>(width - 10 - kUndoButton - 8 - 14), 20);
    }
};

// Two hundred lines with a change near the start and one near the end.
std::string make_long_file(const Sandbox& box) {
    const std::string root = box.repository("long");
    std::string text;
    for (int i = 1; i <= 200; ++i) text += "line " + std::to_string(i) + "\n";
    Sandbox::write(root + "/long.txt", text);
    Sandbox::commit_all(root);
    text.replace(text.find("line 20\n"), 8, "first change\n");
    text.replace(text.find("line 180\n"), 9, "second change\n");
    Sandbox::write(root + "/long.txt", text);
    return root;
}

} // namespace

TEST_CASE("both texts of a changed line are there, with the file and its folder above") {
    const Sandbox box;
    Seen seen(make_bakery(box), "shop/prices.py");
    if (!seen.stage.works()) return;
    CHECK(seen.stage.shows("prices.py"));
    CHECK(seen.stage.shows("in shop"));
    CHECK_MESSAGE(seen.stage.shows("    return int(price * (1 + rate))"), seen.stage.words());
    CHECK(seen.stage.shows("    return round(price * (1 + rate))"));
    CHECK(seen.height_of("    return int(price * (1 + rate))") < seen.height_of("    return round(price * (1 + rate))"));
}

TEST_CASE("a click on a line number goes to that line of the file, and so does a double click") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Seen seen(root, "shop/prices.py");
    if (!seen.stage.works()) return;
    seen.stage.click(20, seen.height_of("    return round(price * (1 + rate))") + 5);
    REQUIRE(seen.opened.size() == 1);
    CHECK(seen.opened[0].first == root + "/shop/prices.py");
    CHECK(seen.opened[0].second == 7); // the first line is 0
    // The old line is gone: the one that came in its place.
    seen.stage.click(20, seen.height_of("    return int(price * (1 + rate))") + 5);
    CHECK(seen.opened.back().second == 7);
    // The mouse says so: a hand over the number, the sign for text over the line, an arrow over the bar above.
    const float line = seen.height_of("    return round(price * (1 + rate))") + 5;
    const auto icon_at = [](float x, float y) { return test::mouse_icon_at(bamboo::detail::frame(), x, y); };
    const std::vector<bamboo::Cursor> icons = {icon_at(20, line), icon_at(300, line), icon_at(450, 20)};
    CHECK(icons == std::vector<bamboo::Cursor>{bamboo::Cursor::Hand, bamboo::Cursor::IBeam, bamboo::Cursor::Arrow});
}

TEST_CASE("a thin row stands for the equal lines and opens them") {
    const Sandbox box;
    Seen seen(make_long_file(box), "long.txt");
    if (!seen.stage.works()) return;
    CHECK(seen.stage.shows("first change"));
    CHECK_FALSE(seen.stage.shows("line 10"));
    REQUIRE(seen.stage.click("16 lines"));
    CHECK(seen.stage.shows("line 10"));
    CHECK_FALSE(seen.stage.shows("16 lines"));
}

TEST_CASE("F7 goes from change to change, and Enter opens the line") {
    const Sandbox box;
    Seen seen(make_long_file(box), "long.txt", 900, 200);
    if (!seen.stage.works()) return;
    seen.view->focus();
    seen.stage.draw();
    seen.stage.press(keys::kF1 + 6);
    seen.stage.press(keys::kF1 + 6);
    CHECK_MESSAGE(seen.stage.shows("second change"), seen.stage.words());
    seen.stage.press(keys::kEnter);
    REQUIRE(seen.opened.size() == 1);
    CHECK(seen.opened[0].second == 179);
    seen.stage.press(keys::kUp, keys::kAlt); // the same on a keyboard without F keys
    seen.stage.press(keys::kEnter);
    CHECK(seen.opened.back().second == 19);
    seen.stage.press(keys::kDown, keys::kAlt);
    seen.stage.press(keys::kEnter);
    CHECK(seen.opened.back().second == 179);
    seen.stage.press(keys::kF1 + 6, keys::kShift);
    seen.stage.press(keys::kNumberPadEnter);
    CHECK(seen.opened.back().second == 19);
}

TEST_CASE("the keys move the lines: by one, by a screen, to the end and back to the start") {
    std::string old_lines;
    std::string new_lines;
    for (int i = 101; i <= 200; ++i) {
        old_lines += "old " + std::to_string(i) + "\n";
        new_lines += "new " + std::to_string(i) + "\n";
    }
    Versions versions;
    versions.before = text::Text(old_lines);
    versions.now = text::Text(new_lines);
    Seen seen(std::make_unique<DiffView>("/shop/list.txt", versions, "On disk", "Here"));
    if (!seen.stage.works()) return;
    seen.view->focus();
    seen.stage.draw();
    const float start = seen.height_of("old 105");
    const float row = seen.height_of("old 106") - start;
    seen.stage.press(keys::kDown);
    seen.stage.press(keys::kDown);
    CHECK(seen.height_of("old 105") == start - 2 * row);
    seen.stage.press(keys::kUp);
    CHECK(seen.height_of("old 105") == start - row);
    seen.stage.press(keys::kUp, keys::kCtrl); // this one belongs to the window
    CHECK(seen.height_of("old 105") == start - row);
    seen.stage.press(keys::kEnd);
    CHECK_MESSAGE(seen.stage.shows("new 200"), seen.stage.words());
    seen.stage.press(keys::kHome);
    CHECK(seen.height_of("old 105") == start);
    seen.stage.press(keys::kPageDown);
    CHECK_FALSE(seen.stage.shows("old 105"));
    seen.stage.press(keys::kPageUp);
    CHECK(seen.height_of("old 105") == start);
}

TEST_CASE("the window has the next change among its commands, for when the keyboard is somewhere else") {
    const Sandbox box;
    Seen seen(make_long_file(box), "long.txt", 900, 200);
    if (!seen.stage.works()) return;
    const std::vector<keys::Command> commands = seen.view->commands();
    const auto next = std::ranges::find(commands, "difference.next", &keys::Command::id);
    REQUIRE(next != commands.end());
    CHECK(keys::shown(next->chords.front()) == "F7");
    REQUIRE(next->enabled());
    next->run();
    next->run();
    seen.stage.draw();
    CHECK_MESSAGE(seen.stage.shows("second change"), seen.stage.words());
}

TEST_CASE("the arrows for the next change are there only when not all is in sight") {
    const Sandbox box;
    Seen longer(make_long_file(box), "long.txt", 900, 200);
    if (!longer.stage.works()) return;
    longer.stage.click(900 - 10 - 113 - 8 - 14, 20); // the arrow down, left of "Undo changes"
    longer.stage.click(900 - 10 - 113 - 8 - 14, 20);
    CHECK_MESSAGE(longer.stage.shows("second change"), longer.stage.words());
    Seen shorter(make_bakery(box), "shop/prices.py");
    shorter.stage.hover(900 - 10 - 113 - 8 - 14, 20);
    shorter.stage.wait(2);
    CHECK_FALSE(shorter.stage.shows("Next change (F7)"));
}

TEST_CASE("with enough room the old line and the new one stand side by side") {
    const Sandbox box;
    Seen seen(make_bakery(box), "shop/prices.py", 1300);
    if (!seen.stage.works()) return;
    const bamboo::Rect before = seen.stage.place_of("    return int(price * (1 + rate))");
    const bamboo::Rect now = seen.stage.place_of("    return round(price * (1 + rate))");
    CHECK_MESSAGE(before.y == now.y, seen.stage.words());
    CHECK(before.x < 650);
    CHECK(now.x > 650);
    CHECK(seen.stage.shows("Last commit"));
    CHECK(seen.stage.shows("Now"));
    seen.stage.click(650 + 20, now.y + 5); // the number of the new line
    REQUIRE(seen.opened.size() == 1);
    CHECK(seen.opened[0].second == 7);
    seen.stage.resize(1000, 400); // too narrow for two
    CHECK(seen.height_of("    return int(price * (1 + rate))") < seen.height_of("    return round(price * (1 + rate))"));
    CHECK_FALSE(seen.stage.shows("Last commit"));
}

TEST_CASE("who prefers one column gets it with one press, for the next file too") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Seen seen(root, "shop/prices.py", 1300);
    if (!seen.stage.works()) return;
    seen.press_side_by_side(1300);
    CHECK(seen.height_of("    return int(price * (1 + rate))") < seen.height_of("    return round(price * (1 + rate))"));
    Seen next(root, "shop/prices.py", 1300);
    CHECK_FALSE(next.stage.shows("Last commit"));
    next.press_side_by_side(1300);
    CHECK(next.stage.shows("Last commit"));
}

TEST_CASE("one column stays the choice after a restart") {
    const Sandbox box;
    const fs::path remembered = box.path / "state/guoi/remembered.json";
    fs::create_directories(remembered.parent_path());
    Sandbox::write(remembered, R"({"changes_side_by_side": false})"); // from yesterday
    Seen seen(make_bakery(box), "shop/prices.py", 1300);
    if (!seen.stage.works()) return;
    CHECK_FALSE(seen.stage.shows("Last commit"));
    seen.press_side_by_side(1300);
    CHECK(seen.stage.shows("Last commit"));
    settings::finish_remembered();
    CHECK(Sandbox::read(remembered).find("\"changes_side_by_side\": true") != std::string::npos);
}

TEST_CASE("a new file has nothing to stand beside, so it takes the whole width") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::write(root + "/shop/fresh.txt", "a new line\n");
    Seen seen(root, "shop/fresh.txt", 1300);
    if (!seen.stage.works()) return;
    CHECK(seen.stage.shows("a new line"));
    CHECK_FALSE(seen.stage.shows("Last commit"));
}

TEST_CASE("the change stays in sight when the columns come and go") {
    const Sandbox box;
    Seen seen(make_long_file(box), "long.txt", 1300, 200);
    if (!seen.stage.works()) return;
    seen.view->focus();
    seen.stage.draw();
    seen.stage.press(keys::kF1 + 6);
    seen.stage.press(keys::kF1 + 6);
    REQUIRE(seen.stage.shows("second change"));
    seen.stage.resize(1000, 200);
    CHECK_MESSAGE(seen.stage.shows("second change"), seen.stage.words());
    CHECK(seen.height_of("second change") < 200);
    seen.stage.press(keys::kEnter); // the keys still stand at it
    REQUIRE(seen.opened.size() == 1);
    CHECK(seen.opened[0].second == 179);
}

TEST_CASE("a long line moves under the arrow keys, and its number stays") {
    const std::string line = "price of " + std::string(200, 'x') + " bread";
    Versions versions;
    versions.before = text::Text("the first of the two lines\n" + line + "\n");
    versions.now = text::Text("the first of the two lines\n" + line + " and cake\n");
    Seen seen(std::make_unique<DiffView>("/shop/list.txt", versions, "On disk", "Here"));
    if (!seen.stage.works()) return;
    seen.view->focus();
    seen.stage.draw();
    const float text = seen.stage.place_of("the first of the two lines").x;
    const float number = seen.stage.place_of("1").x;
    seen.stage.press(keys::kRight);
    CHECK(seen.stage.place_of("the first of the two lines").x == text - 45);
    CHECK(seen.stage.place_of("1").x == number);
    for (int i = 0; i < 100; ++i) seen.stage.press(keys::kRight);
    const bamboo::Rect end = seen.stage.place_of(line + " and cake");
    CHECK(end.x + end.w > 860); // its end, with a little room behind it
    CHECK(end.x + end.w < 900);
    for (int i = 0; i < 100; ++i) seen.stage.press(keys::kLeft);
    CHECK(seen.stage.place_of("the first of the two lines").x == text);
}

TEST_CASE("a commit made somewhere else shows at once: nothing is different any more") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Seen seen(root, "shop/prices.py");
    if (!seen.stage.works()) return;
    Sandbox::commit_all(root, "Round the prices");
    seen.repository->refresh();
    seen.stage.wait(4);
    seen.rest();
    seen.rest();
    CHECK_MESSAGE(seen.stage.shows("No changes"), seen.stage.words());
    CHECK_FALSE(seen.stage.shows("Undo changes"));
}

TEST_CASE("a new file, a deleted file, a picture and a new name each say what they are") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::write(root + "/logo.png", std::string("\x89PNG\r\n\x1a\n\0\0\0", 11));
    Sandbox::write(root + "/shop/old.txt", "one\ntwo\nthree\nfour\n");
    Sandbox::write(root + "/shop/blank.txt", "");
    Sandbox::commit_all(root);
    Sandbox::write(root + "/logo.png", std::string("\x89PNG\r\n\x1a\n\0\0\1", 11));
    Sandbox::write(root + "/shop/fresh.txt", "a new line\n");
    Sandbox::write(root + "/shop/empty.txt", "");
    std::filesystem::remove(root + "/README.md");
    std::filesystem::remove(root + "/shop/blank.txt");
    Sandbox::git(root, {"mv", "shop/old.txt", "shop/better.txt"});

    Seen picture(root, "logo.png");
    if (!picture.stage.works()) return;
    CHECK_MESSAGE(picture.stage.shows("This picture changed"), picture.stage.words());
    Seen fresh(root, "shop/fresh.txt");
    CHECK(fresh.stage.shows("a new line"));
    Seen gone(root, "README.md");
    CHECK(gone.stage.shows("# Bakery"));
    gone.stage.click(20, gone.height_of("# Bakery") + 5);
    CHECK(gone.opened.empty()); // there is no file to go to
    Seen renamed(root, "shop/better.txt");
    CHECK_MESSAGE(renamed.stage.shows("Only the name changed"), renamed.stage.words());
    Seen empty(root, "shop/empty.txt");
    CHECK_MESSAGE(empty.stage.shows("This file is new and empty"), empty.stage.words());
    Seen blank(root, "shop/blank.txt");
    CHECK_MESSAGE(blank.stage.shows("This empty file was deleted"), blank.stage.words());
}

TEST_CASE("when there are no lines to compare, it says why") {
    const auto said = [](const Versions& versions) {
        const Seen seen(std::make_unique<DiffView>("/shop/list.txt", versions, "On disk", "Here"));
        return seen.stage.words();
    };
    if (!Seen(std::make_unique<DiffView>("/shop/list.txt", Versions{}, "On disk", "Here")).stage.works()) return;
    const auto says = [&said](const Versions& versions, std::string_view words) { return said(versions).find(words) != std::string::npos; };
    CHECK(says({.problem = "There is no right to read it."}, "This file cannot be compared"));
    CHECK(says({.problem = "There is no right to read it."}, "There is no right to read it."));
    CHECK(says({.too_big = true}, "This file is too big to compare here"));
    CHECK(says({.binary = true, .was_there = false}, "This file is new\n"));
    CHECK(says({.binary = true, .is_there = false}, "This file was deleted\n"));
    CHECK(says({.only = "Only the ends of the lines changed."}, "No line changed"));
    CHECK(says({}, "No changes"));
}

TEST_CASE("two given texts are compared under their own names, without anything to undo") {
    Versions versions;
    versions.before = text::Text("bread\ncake\n");
    versions.now = text::Text("bread\npie\n");
    Seen seen(std::make_unique<DiffView>("/shop/list.txt", versions, "On disk", "Here"));
    if (!seen.stage.works()) return;
    CHECK(seen.stage.shows("On disk"));
    CHECK(seen.stage.shows("Here"));
    CHECK(seen.stage.shows("cake"));
    CHECK(seen.stage.shows("pie"));
    CHECK_FALSE(seen.stage.shows("Undo changes"));
}

TEST_CASE("of two comparisons the newer one stays, also when the older one takes longer") {
    std::string old_lines;
    std::string new_lines;
    for (int i = 0; i < 30'000; ++i) {
        old_lines += "old " + std::to_string(i) + "\n";
        new_lines += "new " + std::to_string(i) + "\n";
    }
    Versions big;
    big.before = text::Text(old_lines);
    big.now = text::Text(new_lines);
    Versions small;
    small.before = text::Text("bread\ncake\n");
    small.now = text::Text("bread\npie\n");
    Seen seen(std::make_unique<DiffView>("/shop/list.txt", small, "On disk", "Here"));
    if (!seen.stage.works()) return;
    seen.view->show(std::move(big));
    seen.view->show(std::move(small));
    seen.rest();
    CHECK_MESSAGE(seen.stage.shows("pie"), seen.stage.words().substr(0, 200));
}

TEST_CASE("a change of fifty thousand lines builds only what is on screen") {
    const Sandbox box;
    const std::string root = box.repository("big");
    std::string before;
    std::string now;
    for (int i = 0; i < 50'000; ++i) {
        before += "old " + std::to_string(i) + "\n";
        now += "new " + std::to_string(i) + "\n";
    }
    Sandbox::write(root + "/big.txt", before);
    Sandbox::commit_all(root);
    Sandbox::write(root + "/big.txt", now);
    Seen seen(root, "big.txt");
    if (!seen.stage.works()) return;
    const std::string words = seen.stage.words();
    CHECK(std::count(words.begin(), words.end(), '\n') < 500);
    seen.view->focus();
    seen.stage.draw();
    seen.stage.press(keys::kEnd);
    CHECK_MESSAGE(seen.stage.shows("new 49999"), seen.stage.words().substr(0, 400));
}
