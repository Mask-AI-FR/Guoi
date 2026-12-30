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

TEST_CASE("a command that is not possible now leaves the key alone") {
    CHECK_FALSE(find(sample(), press('M', kCtrl), Holder::code));
}
