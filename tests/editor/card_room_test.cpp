// Where the cards beside the code go, alone and together.
#include "editor/card_room.hpp"
#include "editor/hands.hpp"

#include <doctest/doctest.h>

using guoi::editor::Card;
using guoi::editor::CardRoom;
using guoi::test::Hands;

namespace {

const bamboo::Rect kCode{100, 50, 600, 300};
const bamboo::Rect kWindow{0, 0, 800, 600};

Card card(float width, float height, bool above = false) { return {{0, 0}, above, width, height, {}, -15}; }

std::optional<bamboo::Rect> place_alone(const bamboo::Rect& letter, const Card& card) {
    const auto place = CardRoom(kCode, kWindow).give(letter, card);
    return place ? std::optional(place->box) : std::nullopt;
}

std::string lines(int count) {
    std::string out;
    for (int i = 0; i < count; ++i) out += "word\n";
    return out;
}

// Rows of 21 pixels in a window of 420, and 3 pixels between a line and a card.
float over(int line, float height) { return 4 + 21 * static_cast<float>(line) - 3 - height; }
float under(int line) { return 4 + 21 * static_cast<float>(line + 1) + 3; }

// What one works with, and what explains.
void show_list(Hands& hands, int line, float height) {
    hands.view.show_card("list", {{line, 0}, false, 300, height, [](bamboo::Ui&) { return bamboo::div().key("in the list"); }});
    hands.build();
}
void show_help(Hands& hands, int line, float height) {
    hands.view.show_card("help", {{line, 0}, true, 300, height, [](bamboo::Ui&) { return bamboo::div().key("in the help"); }});
    hands.build();
}

float top_of(const Hands& hands, std::string_view card) {
    const auto place = hands.card_with(card);
    REQUIRE_MESSAGE(place, card << " is not on the screen");
    return place->y;
}

} // namespace

TEST_CASE("a card stands under its line, its words under the code") {
    const auto place = place_alone({60, 40, 8, 20}, card(300, 200));
    REQUIRE(place);
    CHECK(place->x == 45);
    CHECK(place->y == 63);
}

TEST_CASE("a card may hang out of the code, but never out of the window") {
    // Below the code area is a terminal: there is room.
    CHECK(place_alone({60, 280, 8, 20}, card(300, 200))->y == 303);
    // Here it would leave the window at the bottom, so it goes above.
    CHECK(place_alone({60, 280, 8, 20}, card(300, 250))->y == 280 - 3 - 250);
    // At the right edge it moves to the left.
    CHECK(place_alone({590, 40, 8, 20}, card(300, 100))->x == 800 - 8 - 300 - 100);
}

TEST_CASE("a card that is too high for both sides is still seen from its top to its end") {
    CHECK(place_alone({60, 200, 8, 20}, card(300, 500))->y == 600 - 8 - 500 - 50);
    CHECK(place_alone({60, 270, 8, 20}, card(300, 500))->y == 8 - 50);
}

TEST_CASE("a card that belongs above goes below when there is no room") {
    CHECK(place_alone({60, 200, 8, 20}, card(300, 100, true))->y == 97);
    CHECK(place_alone({60, 0, 8, 20}, card(300, 100, true))->y == 23);
}

TEST_CASE("a card is hidden while its place is scrolled away") {
    CHECK_FALSE(place_alone({60, -30, 8, 20}, card(300, 100)));
    CHECK_FALSE(place_alone({60, 310, 8, 20}, card(300, 100)));
    CHECK_FALSE(place_alone({-80, 40, 8, 20}, card(300, 100)));
}

TEST_CASE("the help makes room for a list that has none below its line") {
    Hands hands(lines(100));
    show_help(hands, 15, 60);
    CHECK(top_of(hands, "in the help") == over(15, 60));
    show_list(hands, 15, 200);
    CHECK(top_of(hands, "in the list") == over(15, 200));
    CHECK(top_of(hands, "in the help") == under(15));
    // It does not jump back for the moment until the next list.
    hands.view.hide_card("list");
    hands.build();
    CHECK(top_of(hands, "in the help") == under(15));
    show_list(hands, 15, 200);
    CHECK(top_of(hands, "in the list") == over(15, 200));
    CHECK(top_of(hands, "in the help") == under(15));
}

TEST_CASE("help that opens while a list is there finds a free place and moves nothing") {
    Hands hands(lines(100));
    show_list(hands, 15, 200);
    show_help(hands, 15, 60);
    CHECK(top_of(hands, "in the list") == over(15, 200));
    CHECK(top_of(hands, "in the help") == under(15));
    hands.view.hide_card("list");
    hands.view.hide_card("help");
    show_list(hands, 1, 200); // no room above
    show_help(hands, 1, 60);
    CHECK(top_of(hands, "in the list") == under(1));
    CHECK(top_of(hands, "in the help") == under(1) + 200 + 3);
}

TEST_CASE("a list stays on its side when it gets shorter") {
    Hands hands(lines(100));
    show_list(hands, 15, 200);
    show_list(hands, 15, 40);
    CHECK(top_of(hands, "in the list") == over(15, 40));
    show_list(hands, 15, 200);
    CHECK(top_of(hands, "in the list") == over(15, 200));
    hands.view.hide_card("list");
    show_list(hands, 15, 40); // the next list begins on its own side
    CHECK(top_of(hands, "in the list") == under(15));
    show_list(hands, 15, 200);
    CHECK(top_of(hands, "in the list") == over(15, 200));
}

TEST_CASE("without room on either side the help stands beyond the list, or waits") {
    Hands hands(lines(100));
    show_help(hands, 17, 60);
    show_list(hands, 17, 200);
    CHECK(top_of(hands, "in the list") == over(17, 200));
    CHECK(top_of(hands, "in the help") == over(17, 200) - 3 - 60);
    show_list(hands, 17, 340);
    CHECK(top_of(hands, "in the list") == over(17, 340));
    CHECK_FALSE(hands.on_screen("in the help"));
    hands.view.hide_card("list");
    hands.build();
    CHECK(top_of(hands, "in the help") == over(17, 60));
}

TEST_CASE("help beyond a list does not move with every letter that makes the list shorter") {
    Hands hands(lines(100));
    show_help(hands, 17, 60);
    show_list(hands, 17, 200);
    const float place = top_of(hands, "in the help");
    show_list(hands, 17, 100);
    CHECK(top_of(hands, "in the help") == place);
    hands.ui.set_scroll_offset("test/scroll", 21);
    hands.build();
    CHECK(top_of(hands, "in the help") == place - 21); // it moves with the text
    hands.ui.set_scroll_offset("test/scroll", 0);
    show_list(hands, 17, 202); // two pixels more: they would nearly touch
    CHECK(top_of(hands, "in the help") == place - 2);
    show_list(hands, 17, 220);
    CHECK(top_of(hands, "in the help") == over(17, 220) - 3 - 60);
}

TEST_CASE("no card covers the line that a list belongs to") {
    Hands hands(lines(100));
    show_help(hands, 12, 60); // a call that began two lines earlier
    show_list(hands, 14, 200);
    CHECK(top_of(hands, "in the list") == over(14, 200));
    CHECK(top_of(hands, "in the help") == under(14));
}

TEST_CASE("no card covers its own line, whatever is in the way") {
    CardRoom room(kCode, kWindow);
    REQUIRE(room.give({60, 46, 8, 20}, card(300, 100)));
    // Two lines above that list, and no room above: it would cover the list's
    // line, or its own when it stands over that one.
    const auto help = room.give({60, 4, 8, 20}, card(300, 60, true));
    REQUIRE(help);
    CHECK(help->box.y == 46 + 20 + 3 + 100 + 3);
}

TEST_CASE("scrolling moves the cards that are seen, and nothing else") {
    Hands hands(lines(100));
    const auto moved = [&] {
        bamboo::Frame& frame = bamboo::detail::frame();
        int count = 0;
        for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(frame.node_count()); ++id) count += frame.node(id).rect.y != 0 ? 1 : 0;
        return count;
    };
    show_help(hands, 2, 60);
    hands.glide(10);
    CHECK(moved() == 2); // the card and what is in it
    hands.view.scroll_to_line(50);
    hands.build();
    hands.glide(10);
    CHECK(moved() == 0);
}
