#include "keys/keys.hpp"

#include <doctest/doctest.h>

using namespace guoi::keys;

namespace {

bamboo::GlobalKeyEvent press(int key, int mods) {
    bamboo::GlobalKeyEvent event;
    event.key = key;
    event.mods = mods;
    return event;
}

std::vector<Command> sample() {
    return {{"code.next", "Next match", chords({"Ctrl+D"}), [] {}, {}, Focus::code},
            {"app.find", "Find a file", chords({"Ctrl+K"}), [] {}, {}, Focus::any},
            {"app.panel", "Terminal", chords({"Ctrl+J"}), [] {}, {}, Focus::everywhere},
            {"app.never", "Never", chords({"Ctrl+M"}), [] {}, [] { return false; }, Focus::any}};
}

} // namespace

TEST_CASE("a shortcut works only where its command belongs") {
    const std::vector<Command> commands = sample();
    REQUIRE(find(commands, press('D', kCtrl), Holder::code));
    CHECK(find(commands, press('D', kCtrl), Holder::code)->id == "code.next");
    CHECK_FALSE(find(commands, press('D', kCtrl), Holder::other));
    CHECK(find(commands, press('K', kCtrl), Holder::other));
    CHECK_FALSE(find(commands, press('K', kCtrl), Holder::terminal));
    CHECK(find(commands, press('J', kCtrl), Holder::terminal));
}

TEST_CASE("in a terminal programs keep their keys, and the others mean the same as everywhere") {
    const auto works = [](std::string_view keys, const bamboo::GlobalKeyEvent& event) {
        const std::vector<Command> one = {{"app.one", "One", chords({keys}), [] {}, {}, Focus::any}};
        REQUIRE(find(one, event, Holder::other));
        return find(one, event, Holder::terminal) != nullptr;
    };
    CHECK(works("Ctrl+Shift+F", press('F', kCtrl | kShift)));
    CHECK(works("Ctrl+Tab", press(kTab, kCtrl)));
    CHECK(works("Ctrl+,", press(',', kCtrl)));
    CHECK(works("Ctrl+-", press('-', kCtrl)));
    CHECK(works("Ctrl+0", press('0', kCtrl)));

    CHECK_FALSE(works("Ctrl+F", press('F', kCtrl)));
    CHECK_FALSE(works("Ctrl+PageDown", press(kPageDown, kCtrl)));
    CHECK_FALSE(works("Alt+Left", press(kLeft, kAlt)));
    CHECK_FALSE(works("Alt+Z", press('Z', kAlt)));
    CHECK_FALSE(works("F1", press(kF1, 0)));
}

TEST_CASE("a key can work at a prompt and still belong to a program that fills the terminal") {
    const std::vector<Command> commands = {{"app.find", "Find anything", chords({"Ctrl+K"}), [] {}, {}, Focus::prompt},
                                           {"app.files", "Files", chords({"Ctrl+Shift+E"}), [] {}, {}, Focus::any},
                                           {"tab.close", "Close", chords({"Ctrl+Shift+W"}), [] {}, {}, Focus::terminal}};
    CHECK(find(commands, press('K', kCtrl), Holder::code));
    CHECK(find(commands, press('K', kCtrl), Holder::terminal));
    CHECK_FALSE(find(commands, press('K', kCtrl), Holder::program));
    CHECK(find(commands, press('E', kCtrl | kShift), Holder::program)); // no program could tell it from Ctrl+E
    CHECK(find(commands, press('W', kCtrl | kShift), Holder::program)); // it is still a terminal
}

TEST_CASE("a command that is not possible now leaves the key alone") {
    CHECK_FALSE(find(sample(), press('M', kCtrl), Holder::code));
}
