#include "keys/keys.hpp"

#include <doctest/doctest.h>

#include <vector>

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

TEST_CASE("a slash that needs Shift is found: the key says what is printed below it") {
    std::vector<Command> commands;
    commands.push_back({.id = "comment", .title = "Comment lines", .chords = chords({"Ctrl+/"}), .run = [] {}, .enabled = {}, .focus = Focus::code});
    const auto found = [&commands](int key, int mods, char32_t label) {
        const Command* command = find(commands, press(key, mods, label), Holder::code);
        return command ? command->id : std::string();
    };
    CHECK(found('.', kCtrl | kShift, U':') == "comment"); // a French keyboard
    CHECK(found('7', kCtrl | kShift, U'7') == "comment"); // a German one
    CHECK(found('7', kCtrl | kShift, U'è').empty());
    CHECK(found('7', kCtrl, U'7').empty());
    // Who gives exactly these keys to something else gets that.
    commands.push_back({.id = "own", .title = "My own", .chords = chords({"Ctrl+Shift+:"}), .run = [] {}, .enabled = {}, .focus = Focus::any});
    CHECK(found('.', kCtrl | kShift, U':') == "own");
}

TEST_CASE("signs follow what is printed on the key") {
    const Chord comment = *parse("Ctrl+/");
    CHECK(matches(comment, press('/', kCtrl, U'/')));
    CHECK_FALSE(matches(comment, press('/', kCtrl, U'!'))); // another keyboard
    CHECK(matches(*parse("Ctrl+-"), press('6', kCtrl, U'-')));
    CHECK_FALSE(matches(*parse("Ctrl+K"), press('K', kCtrl | kShift)));
    CHECK(matches(*parse("Ctrl+Enter"), press(kNumberPadEnter, kCtrl)));
}

TEST_CASE("the number pad is as good as the other keys for a shortcut") {
    CHECK(matches(*parse("Ctrl++"), press(kNumberPadPlus, kCtrl)));
    CHECK(matches(*parse("Ctrl+-"), press(kNumberPadMinus, kCtrl)));
    CHECK(matches(*parse("Ctrl+/"), press(kNumberPadDivide, kCtrl)));
    CHECK(matches(*parse("Ctrl+0"), press(kNumberPad0, kCtrl)));
    CHECK_FALSE(matches(*parse("Ctrl+0"), press(kNumberPad0 + 1, kCtrl)));
    CHECK_FALSE(matches(*parse("Ctrl++"), press(kNumberPadPlus, 0))); // that types a '+'
}
