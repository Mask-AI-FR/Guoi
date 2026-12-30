#include "keys/keys.hpp"

#include <doctest/doctest.h>

using namespace guoi::keys;

namespace {
bamboo::GlobalKeyEvent press(int key, int mods, char32_t label = 0) {
    bamboo::GlobalKeyEvent event;
    event.key = key;
    event.mods = mods;
    event.label = label;
    return event;
}
} // namespace

TEST_CASE("shortcuts are read and shown") {
    CHECK(shown(*parse("Ctrl+Shift+K")) == "Ctrl Shift K");
    CHECK(shown(*parse("alt+up")) == "Alt ↑");
    CHECK(shown(*parse("F12")) == "F12");
    CHECK(shown(*parse("Ctrl+/")) == "Ctrl /");
    CHECK(shown(*parse("Ctrl++")) == "Ctrl +");
    CHECK_FALSE(parse("Ctrl+"));
    CHECK_FALSE(parse("Ctrl+Nope"));
    CHECK_FALSE(parse("F13"));
    CHECK_FALSE(parse(""));
}

TEST_CASE("signs follow what is printed on the key") {
    const Chord comment = *parse("Ctrl+/");
    CHECK(matches(comment, press('/', kCtrl, U'/')));
    CHECK_FALSE(matches(comment, press('/', kCtrl, U'!'))); // another keyboard
    CHECK(matches(*parse("Ctrl+-"), press('6', kCtrl, U'-')));
    CHECK_FALSE(matches(*parse("Ctrl+K"), press('K', kCtrl | kShift)));
    CHECK(matches(*parse("Ctrl+Enter"), press(kNumberPadEnter, kCtrl)));
}
