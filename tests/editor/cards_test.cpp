#include "editor/hands.hpp"

#include <doctest/doctest.h>

using guoi::test::Hands;

namespace {

std::string lines(int count) {
    std::string out;
    for (int i = 0; i < count; ++i) out += "word\n";
    return out;
}

} // namespace

TEST_CASE("cards are shown, built at every repaint, and hidden") {
    Hands hands(lines(100));
    int built = 0;
    hands.view.show_card("list", {{2, 0}, false, 100, 50, [&](bamboo::Ui&) {
                                      ++built;
                                      return bamboo::div().key("inside");
                                  }});
    CHECK(hands.view.card_shown("list"));
    hands.build();
    CHECK(hands.on_screen("inside"));
    hands.build();
    CHECK(built == 2);
    hands.view.scroll_to_line(50);
    hands.build();
    CHECK_FALSE(hands.on_screen("inside"));
    CHECK(hands.view.card_shown("list"));
    hands.view.scroll_to_line(0);
    hands.build();
    CHECK(hands.on_screen("inside"));
    hands.view.hide_card("list");
    hands.build();
    CHECK_FALSE(hands.on_screen("inside"));
}

TEST_CASE("resting on a word asks for help, leaving it says so") {
    Hands hands("name = value  \n");
    std::string heard;
    hands.view.on_rest = [&](guoi::text::Position at) { heard += "rest " + std::to_string(at.column) + ","; };
    hands.view.on_leave = [&] { heard += "leave,"; };
    hands.rest({0, 9});
    CHECK(heard.empty()); // not at once
    hands.wait();
    CHECK(heard == "rest 7,");
    hands.rest({0, 8}); // still the same word
    hands.wait();
    CHECK(heard == "rest 7,");
    hands.rest({0, 13}); // over nothing
    CHECK(heard == "rest 7,");
    hands.wait();
    CHECK(heard == "rest 7,leave,");
}

TEST_CASE("typing ends the rest at once, and passing over words asks nothing") {
    Hands hands("one two three");
    std::string heard;
    hands.view.on_rest = [&](guoi::text::Position) { heard += "rest,"; };
    hands.view.on_leave = [&] { heard += "leave,"; };
    hands.rest({0, 1});
    hands.rest({0, 5});
    hands.leave_code();
    hands.wait();
    CHECK(heard.empty());
    hands.rest({0, 1});
    hands.wait();
    hands.type("x");
    CHECK(heard == "rest,leave,");
}

TEST_CASE("a pointer that lies still over the code while somebody types asks nothing") {
    Hands hands("one two three");
    int asked = 0;
    hands.view.on_rest = [&](guoi::text::Position) { ++asked; };
    hands.rest({0, 5});
    hands.click({0, 5});
    hands.type("x");
    hands.wait();
    CHECK(asked == 0);
    hands.rest({0, 6});
    hands.wait();
    CHECK(asked == 1);
}

TEST_CASE("a pointer that nobody moved asks nothing, whatever comes under it") {
    Hands hands("one two three four five");
    int asked = 0;
    hands.view.on_rest = [&](guoi::text::Position) { ++asked; };
    hands.find_pointer({0, 5}); // the file was opened with the keyboard
    hands.wait();
    CHECK(asked == 0);
    hands.shift(-40); // the side bar was closed: another word is there now
    hands.wait();
    CHECK(asked == 0);
    hands.rest({0, 1});
    hands.wait();
    CHECK(asked == 1);
    hands.press(guoi::keys::kRight);
    hands.find_pointer({0, 9}); // it was moved over another file, then this one came back
    hands.wait();
    CHECK(asked == 1);
}

TEST_CASE("a window that comes to the pointer asks nothing before the pointer moves") {
    Hands hands("one two three");
    int asked = 0;
    hands.view.on_rest = [&](guoi::text::Position) { ++asked; };
    // It was drawn without a pointer. Then the window hears where that is.
    const auto [x, y] = hands.pixel({0, 5});
    hands.ui.pointer = {x, y, true};
    const auto hear = hands.code().on_hover_move;
    hear(x, y);
    hands.wait();
    CHECK(asked == 0);
    hands.rest({0, 6});
    hands.wait();
    CHECK(asked == 1);
}

TEST_CASE("no help is asked for a word of a file that is not shown any more") {
    Hands hands("one two three");
    int asked = 0;
    hands.view.on_rest = [&](guoi::text::Position) { ++asked; };
    hands.rest({0, 5});
    hands.hide(); // the next file, with the keyboard, before the moment was over
    hands.wait();
    CHECK(asked == 0);
}

TEST_CASE("marks move along with the text around them") {
    Hands hands("one two\nthree¦");
    hands.view.set_marks({{{{1, 0}, {1, 5}}, guoi::editor::Mark::Level::error, "wrong", "", ""}, {{{0, 4}, {0, 7}}, guoi::editor::Mark::Level::hint, "advice", "", ""}});
    hands.document.apply({{0, 0, "zero\n"}, {4, 0, "x"}});
    REQUIRE(hands.view.marks().size() == 2);
    CHECK(hands.view.marks()[0].message == "advice");
    CHECK(hands.view.marks()[0].range == guoi::text::Range{{1, 5}, {1, 8}});
    CHECK(hands.view.marks()[1].range == guoi::text::Range{{2, 0}, {2, 5}});
    hands.document.apply({{5, hands.document.text().size() - 5, ""}});
    hands.build();
    CHECK(hands.view.marks()[1].range.empty());
}
