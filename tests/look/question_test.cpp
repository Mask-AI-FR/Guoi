#include "look/stage_page.hpp"

#include "keys/keys.hpp"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <utility>

using namespace guoi;

namespace {

struct Page {
    std::string given;
    std::string name = "notes";

    look::Question rename() {
        look::Question out{.title = "Rename prices.py", .body = "Two other files use this name."};
        out.wants_text = true;
        out.text = "prices.py";
        out.check = [](const std::string& text) { return text == "basket.py" ? std::string("There is a file with this name") : std::string(); };
        out.answers = {{.words = "Rename", .main = true, .click = [this] { given = look::answer_text(); }}, {.words = "Cancel"}};
        return out;
    }

    look::Question remove() {
        return {.title = "Delete 3 files?",
                .answers = {{.words = "Keep", .click = [this] { given = "keep"; }},
                            {.words = "Delete", .main = true, .click = [this] { given = "delete"; }, .risky = true}}};
    }

    bamboo::Element build(bamboo::Ui& ui) {
        bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(300)).gap(6);
        return out.child(look::field(ui, {.key = "name", .value = name, .change = [this](const std::string& text) { name = text; }}));
    }
};

} // namespace

TEST_CASE("Enter gives the main answer, Escape gives none") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    look::ask(page.remove());
    stage.draw();
    CHECK(look::overlay_open());
    CHECK(stage.shows("Delete 3 files?"));
    stage.press(keys::kEnter);
    CHECK(page.given == "delete");
    CHECK_FALSE(look::overlay_open());

    page.given.clear();
    look::ask(page.remove());
    stage.draw();
    stage.press(keys::kEscape);
    CHECK(page.given.empty());
    CHECK_FALSE(look::overlay_open());
}

// A page over the whole window whose own words are short: the buttons once kept
// the width they had been given while the question was measured against it.
TEST_CASE("the words of a question are whole, whatever stands behind it") {
    const auto width_over = [](const std::function<bamboo::Element()>& behind) {
        look::close_overlays();
        test::Stage stage([&](bamboo::Ui& ui) { return bamboo::div().size_full().flex_col().child(behind()).child(look::overlays(ui)); });
        if (!stage.works()) return 0.0f;
        look::ask({.title = "Stop what runs here?", .answers = {{.words = "Stop and close", .main = true, .click = [] {}}, {.words = "Cancel"}}});
        stage.draw();
        return stage.place_of("Stop and close").w;
    };
    const auto words = [] { return look::label("Some words", look::tokens().text); };
    const float whole = width_over([] { return bamboo::div().h(bamboo::px(20)); });
    CHECK(width_over([&] { return bamboo::div().flex_row().child(words()); }) == whole);
    CHECK(width_over([&] { return bamboo::div().flex_col().child(words()); }) == whole);
}

TEST_CASE("Tab stays inside the question and Enter presses the button it is on") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    look::ask(page.remove());
    stage.draw();
    stage.press(keys::kTab);
    CHECK(stage.keyboard() == "look/button/Keep");
    stage.press(keys::kTab);
    CHECK(stage.keyboard() == "look/button/Delete");
    stage.press(keys::kTab); // around, not to the field behind
    CHECK(stage.keyboard() == "look/button/Keep");
    stage.press(keys::kTab, keys::kShift);
    CHECK(stage.keyboard() == "look/button/Delete");
    stage.press(keys::kTab);
    stage.press(keys::kEnter);
    CHECK(page.given == "keep");
}

TEST_CASE("the keyboard goes back to where it was") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.click("notes");
    CHECK(stage.keyboard() == "name");
    look::ask(page.remove());
    stage.draw();
    CHECK(stage.keyboard() == "look/question");
    stage.press(keys::kEscape);
    CHECK(stage.keyboard() == "name");
    stage.type("!");
    CHECK(page.name == "notes!");
}

TEST_CASE("what is ready only now takes no letters from a question, and has the keyboard after it") {
    Page page;
    std::string wants;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) {
        if (!wants.empty()) ui.request_focus(std::exchange(wants, {}));
        return page.build(ui).child(bamboo::div().key("late").focusable().w(bamboo::px(20)).h(bamboo::px(20)));
    }));
    if (!stage.works()) return;
    look::ask(page.rename());
    stage.draw();
    stage.type("ba");
    wants = "late";
    stage.draw();
    CHECK(stage.keyboard() == "look/question/text");
    stage.type("g");
    CHECK(look::answer_text() == "bag.py");
    stage.press(keys::kEnter);
    CHECK(page.given == "bag.py");
    CHECK(stage.keyboard() == "late");

    stage.click("notes");
    look::ask(page.remove());
    stage.draw();
    wants = "late";
    stage.draw();
    CHECK(stage.keyboard() == "look/question");
    stage.press(keys::kEscape);
    CHECK(stage.keyboard() == "late");
}

TEST_CASE("a question for a name has its first part selected, ready to be typed over") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    look::ask(page.rename());
    stage.draw();
    CHECK(stage.keyboard() == "look/question/text");
    stage.type("costs");
    stage.press(keys::kEnter);
    CHECK(page.given == "costs.py");
}

TEST_CASE("a question for a command has all of it selected") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    look::Question question = page.rename();
    question.text = "python3 shop/main.py";
    look::ask(std::move(question));
    stage.draw();
    stage.type("make");
    stage.press(keys::kEnter);
    CHECK(page.given == "make");
}

TEST_CASE("a wrong name says why and cannot be given") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    look::ask(page.rename());
    stage.draw();
    CHECK_FALSE(stage.shows("There is a file with this name"));
    stage.type("basket");
    CHECK(stage.shows("There is a file with this name"));
    stage.press(keys::kEnter);
    CHECK(page.given.empty());
    stage.click("Rename");
    CHECK(page.given.empty());
    CHECK(look::overlay_open());
    stage.type("s");
    CHECK_FALSE(stage.shows("There is a file with this name"));
    stage.click("Rename");
    CHECK(page.given == "baskets.py");
}

TEST_CASE("an answer can ask the next question, and the keyboard still finds its way back") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.click("notes");
    look::ask({.title = "First", .answers = {{.words = "Next", .main = true, .click = [&] { look::ask(page.remove()); }}}});
    stage.draw();
    stage.press(keys::kEnter);
    CHECK(stage.shows("Delete 3 files?"));
    CHECK_FALSE(stage.shows("First"));
    stage.press(keys::kEscape);
    CHECK(stage.keyboard() == "name");
}

TEST_CASE("a click beside the question changes nothing") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    look::ask(page.remove());
    stage.draw();
    stage.click(5, 5);
    CHECK(look::overlay_open());
    CHECK(page.given.empty());
    stage.press(keys::kEnter);
    CHECK(page.given == "delete");
}

TEST_CASE("a question without answers can still be closed") {
    test::Stage stage(test::with_overlays([](bamboo::Ui&) { return bamboo::div(); }));
    if (!stage.works()) return;
    look::ask({.title = "This is so"});
    stage.draw();
    REQUIRE(stage.click("OK"));
    CHECK_FALSE(look::overlay_open());
}
