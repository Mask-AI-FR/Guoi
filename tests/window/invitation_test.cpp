// The one message about smart help.
#include "window/invitation.hpp"

#include "lsp/recipe.hpp"
#include "whole_window.hpp"
#include "window/text_file.hpp"

#include <doctest/doctest.h>

#include <memory>

using namespace guoi;

namespace {

constexpr const char* kPython = "Guoi can find errors in Python and suggest names while you write.";

// A helper that Guoi could make here, so that no test needs the internet.
lsp::Recipe helper_for(const std::string& language) {
    lsp::Recipe out;
    out.id = out.home = language + "-helper";
    out.name = "Helper";
    out.version = "1.0";
    out.from = "example.com";
    out.languages = {language};
    out.own = {"sh", "{home}/server.sh"};
    out.build = {"true"};
    return out;
}

struct Room {
    test::OwnHome home;
    std::vector<lsp::Recipe> recipes = {helper_for("python"), helper_for("lua")};
    std::unique_ptr<test::Stage> stage;
    std::unique_ptr<lsp::Servers> servers;
    window::Invitation invitation;
    int number = 0;

    Room() {
        look::close_overlays();
        stage = std::make_unique<test::Stage>([](bamboo::Ui& ui) { return bamboo::div().size_full().child(look::overlays(ui)); });
        servers = std::make_unique<lsp::Servers>(home.path(), lsp::Servers::Hooks{[](const std::string&) {}, [] {}, {}}, &recipes);
    }
    ~Room() {
        platform::settle();
        look::close_overlays();
        servers.reset();
        stage.reset();
    }

    // Somebody writes the first letter in a file of this name.
    void write_in(const std::string& name) {
        window::TextFile::Hooks hooks;
        hooks.moved = [] {};
        hooks.changed = [this](window::TextFile& file) { invitation.typed(*servers, file); };
        window::TextFile file({++number, home.path() + "/" + name, {}}, *servers, hooks);
        platform::settle(); // now Guoi knows that the helper is not here
        file.document().apply({{0, 0, "x"}}, {{1, 1}});
        platform::settle();
        stage->draw();
    }
};

} // namespace

TEST_CASE("who begins to write reads once that there is smart help, and one press leads to it") {
    Room room;
    if (!room.stage->works()) return;
    room.write_in("main.py");
    REQUIRE(room.stage->shows(kPython));
    CHECK(settings::remembered().invited == std::vector<std::string>{"python-helper"});
    REQUIRE(room.stage->click("Get smart help"));
    CHECK(room.stage->shows("Get smart help for Python?"));
    CHECK(room.stage->shows("Install")); // nothing comes without this second yes
}

TEST_CASE("the invitation comes once for a language, also after the next start, and once in a window") {
    Room room;
    if (!room.stage->works()) return;
    room.write_in("main.py");
    look::close_overlays();
    room.write_in("prices.py");
    room.write_in("oven.lua");
    CHECK_FALSE(room.stage->shows("Get smart help"));
    room.invitation = {}; // the next start
    room.write_in("orders.py");
    CHECK_FALSE(room.stage->shows("Get smart help"));
    room.write_in("oven.lua");
    CHECK(room.stage->shows("Guoi can find errors in Lua and suggest names while you write."));
}

TEST_CASE("no invitation where nothing could come, or where somebody said no to all of it") {
    Room room;
    if (!room.stage->works()) return;
    room.write_in("notes.txt");
    CHECK_FALSE(room.stage->shows("Get smart help"));
    room.servers->set_enabled(false);
    room.write_in("main.py");
    CHECK_FALSE(room.stage->shows("Get smart help"));
    CHECK(settings::remembered().invited.empty());
}
