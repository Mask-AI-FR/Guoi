#include "terminal/helpers.hpp"

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "platform/shell.hpp"
#include "support/stage.hpp"
#include "terminal/terminals.hpp"

#include <doctest/doctest.h>

#include <signal.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace guoi;

namespace {

// The panel as the window shows it, used with the keys and the mouse.
struct Panel {
    const test::Home home{"terminals-test"};
    bool shown = true;
    std::vector<int> codes; // of runs that ended by themselves
    std::unique_ptr<terminal::Terminals> terminals;
    std::unique_ptr<test::Stage> stage;

    Panel() {
        look::close_overlays(); // of a test before this one
        terminals = std::make_unique<terminal::Terminals>(
            home.shop(), terminal::Terminals::Hooks{[this] { shown = false; }, [this](int code) { codes.push_back(code); }});
        terminals->focus();
        stage = std::make_unique<test::Stage>([this](bamboo::Ui& ui) {
            bamboo::Element out = bamboo::div().flex_col().size_full();
            if (shown) out.child(terminals->build(ui));
            return out.child(look::overlays(ui));
        });
    }
    ~Panel() { terminals.reset(); } // before what its callbacks use

    // Lets real time pass until it is so.
    bool soon(const std::function<bool()>& check) {
        return test::soon([&] {
            stage->wait(0.05f);
            stage->draw();
            return check();
        });
    }
    bool shows(const std::string& words) {
        return soon([&] { return stage->shows(words); });
    }
    bool lets_go_of(const std::string& words) {
        return soon([&] { return !stage->shows(words); });
    }
    // The words of a tab stand alone; those in the terminal have a prompt before them.
    bool has_tab(const std::string& name) {
        return soon([&] { return ("\n" + stage->words() + "\n").find("\n" + name + "\n") != std::string::npos; });
    }
    void enter(const std::string& line) {
        stage->type(line);
        stage->press(keys::kEnter);
    }
    // The words of an end stand on the screen a moment before the window is told.
    bool at_rest(const std::string& name) {
        return soon([&] { return !terminals->running(name); });
    }
    bool was_told(const std::vector<int>& ends) {
        return soon([&] { return codes == ends; });
    }
};

#define NEEDS_A_SCREEN(panel) \
    if (!(panel).stage->works()) return

} // namespace

TEST_CASE("the first terminal opens by itself, in the project, with the keyboard") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    CHECK(panel.shows("shop"));
    CHECK(panel.shows(">"));
    CHECK(panel.terminals->focused());
    panel.enter("echo $((40 + 2)) in ${PWD##*/}");
    CHECK(panel.shows("42 in shop"));
    CHECK(panel.terminals->busy().empty());
}

TEST_CASE("a tab is called after its program or its folder") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows(">"));
    panel.enter("sleep 50");
    CHECK(panel.has_tab("sleep"));
    CHECK(panel.terminals->busy() == std::vector<std::string>{"sleep"});
    panel.stage->press('C', keys::kCtrl);
    CHECK(panel.has_tab("shop"));
    CHECK(panel.terminals->busy().empty());
    panel.enter("cd ..");
    CHECK(panel.has_tab("Home"));

    panel.terminals->add(panel.home.shop());
    panel.terminals->add(panel.home.shop());
    CHECK(panel.has_tab("shop"));
    CHECK(panel.has_tab("shop 2"));
}

TEST_CASE("the own name of a tab stays, and an empty one brings the first back") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows("shop"));
    REQUIRE(panel.stage->right_click("shop"));
    REQUIRE(panel.stage->click("Rename"));
    panel.stage->type("Bread");
    panel.stage->press(keys::kEnter);
    CHECK(panel.stage->shows("Bread"));
    CHECK(panel.soon([&] { return panel.terminals->focused(); }));
    panel.enter("cd /");
    CHECK(panel.stage->shows("Bread"));

    REQUIRE(panel.stage->right_click("Bread"));
    REQUIRE(panel.stage->click("Rename"));
    panel.stage->press(keys::kBackspace);
    panel.stage->press(keys::kEnter);
    CHECK(panel.lets_go_of("Bread"));
}

TEST_CASE("closing a tab asks first when something works in it") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows(">"));
    panel.enter("sleep 51");
    REQUIRE(panel.has_tab("sleep"));
    REQUIRE(panel.stage->right_click("sleep"));
    REQUIRE(panel.stage->click("Close"));
    CHECK(panel.stage->shows("Stop what runs in the terminal?"));
    CHECK(panel.stage->shows("sleep is still working. It ends when you go on."));
    REQUIRE(panel.stage->click("Cancel"));
    CHECK(panel.has_tab("sleep"));
    CHECK(panel.shown);

    REQUIRE(panel.stage->right_click("sleep"));
    REQUIRE(panel.stage->click("Close"));
    REQUIRE(panel.stage->click("Stop and close"));
    CHECK_FALSE(panel.shown); // it was the last one
    CHECK(panel.terminals->busy().empty());
}

TEST_CASE("a shell that ends takes its tab away, and the next one is shown") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows(">"));
    panel.enter("echo first one");
    REQUIRE(panel.shows("first one"));
    panel.terminals->add("/");
    REQUIRE(panel.lets_go_of("first one"));
    REQUIRE(panel.shows(">"));
    panel.enter("exit");
    CHECK(panel.shows("first one"));
    CHECK(panel.shown);
    CHECK(panel.terminals->focused());
    panel.enter("exit");
    CHECK_MESSAGE(panel.soon([&] { return !panel.shown; }), panel.stage->words());
}

TEST_CASE("a shell that can not begin keeps its words") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows(">"));
    const std::filesystem::path shell = panel.home.folder / "broken-shell";
    std::ofstream(shell) << "#!/bin/sh\necho it is broken\nsleep 2.1\nexit 3\n";
    std::filesystem::permissions(shell, std::filesystem::perms::owner_all);
    ::setenv("SHELL", shell.c_str(), 1);
    panel.terminals->add();
    CHECK(panel.shows("it is broken"));
    CHECK(panel.shows("Stopped with code 3"));
    CHECK(panel.stage->shows("it is broken"));
}

TEST_CASE("a shell that was used closes its tab, whatever its last command said") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows(">"));
    panel.enter("exit 3");
    CHECK_MESSAGE(panel.soon([&] { return !panel.shown; }), panel.stage->words());
}

TEST_CASE("a run says what it runs, and how it ended") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    panel.terminals->run("Run", "echo bread; sleep 0.1");
    CHECK(panel.terminals->running("Run"));
    CHECK(panel.shows("$ echo bread; sleep 0.1"));
    CHECK(panel.shows("Finished in "));
    CHECK(panel.at_rest("Run"));
    CHECK(panel.was_told({0}));

    panel.terminals->run("Run", "echo burnt; exit 4");
    CHECK(panel.shows("Stopped with code 4"));
    CHECK_FALSE(panel.stage->shows("bread")); // the same tab, begun again
    CHECK(panel.was_told({0, 4}));
}

TEST_CASE("a run finds the programs that only the user's shell knows") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    const std::filesystem::path tool = panel.home.folder / "tools" / "bake";
    std::filesystem::create_directories(tool.parent_path());
    std::ofstream(tool) << "#!/bin/sh\necho the oven is hot\n";
    std::filesystem::permissions(tool, std::filesystem::perms::owner_all);
    platform::set_program_folders(tool.parent_path().string() + ":" + platform::program_folders());
    panel.terminals->run("Run", "bake");
    CHECK(panel.shows("the oven is hot"));
    platform::set_program_folders({});
}

TEST_CASE("a run waits until the one before has really ended") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    // Like a server that needs its port back: a second one next to the first would fail.
    const std::string oven = "mkdir oven || exit 9; trap 'sleep 0.3; rmdir oven; exit 0' INT TERM; echo hot $$; while :; do sleep 0.05; done";
    panel.terminals->run("Run", oven);
    REQUIRE(panel.shows("hot "));
    const std::string before = panel.stage->words();
    panel.terminals->run("Run", oven);
    CHECK(panel.terminals->running("Run"));
    CHECK(panel.soon([&] { return panel.stage->shows("hot ") && panel.stage->words() != before && !panel.stage->shows("Stopped"); }));
    CHECK_FALSE(panel.stage->shows("code 9"));

    panel.terminals->stop("Run");
    CHECK(panel.shows("Stopped after"));
    CHECK(panel.at_rest("Run"));
    CHECK(panel.codes.empty()); // nobody needs to be told about what they stopped themselves
}

TEST_CASE("stopping a run ends what it started, too") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    panel.terminals->run("Run", "(sleep 52 & echo child=$!; wait) & wait");
    // At the begin of a line: the command itself, shown above it, has the same word.
    REQUIRE(panel.soon([&] { return panel.stage->words().find("\nchild=") != std::string::npos; }));
    const std::string words = panel.stage->words();
    const pid_t child = std::atoi(words.c_str() + words.find("\nchild=") + 7);
    REQUIRE(child > 0);
    REQUIRE(::kill(child, 0) == 0);
    CHECK(panel.terminals->busy() == std::vector<std::string>{"Run"});
    panel.terminals->stop("Run");
    CHECK(panel.soon([&] { return ::kill(child, 0) != 0; }));
}

TEST_CASE("a run that does not want to stop is ended by the second try") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    panel.terminals->run("Run", "trap '' TERM; echo deaf $((40 + 2)); while :; do sleep 0.05; done");
    REQUIRE(panel.shows("deaf 42"));
    panel.terminals->stop("Run");
    CHECK_FALSE(test::soon([&] { return !panel.terminals->running("Run"); }, 0.3));
    const double begin = test::seconds_now();
    panel.terminals->stop("Run");
    CHECK(panel.shows("Stopped after"));
    CHECK(test::seconds_now() - begin < 3); // not the five seconds it could have had
}

TEST_CASE("a run begins although nobody has opened the panel") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    panel.shown = false;
    panel.stage->draw();
    panel.terminals->run("Run", "echo hidden > seen; exit 5");
    CHECK(panel.soon([&] { return !panel.codes.empty(); }));
    CHECK(panel.codes == std::vector<int>{5});
    CHECK(std::filesystem::exists(panel.home.shop() + "/seen"));
}

TEST_CASE("the window can ask whether a program fills the terminal") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows(">"));
    CHECK_FALSE(panel.terminals->filled());
    panel.enter("printf '\\033[?1049h'; read line; printf '\\033[?1049l'"); // as vim and htop do
    CHECK(panel.soon([&] { return panel.terminals->filled(); }));
    panel.stage->press(keys::kEnter);
    CHECK(panel.soon([&] { return !panel.terminals->filled(); }));
}

TEST_CASE("the end of the terminals is the end of their programs") {
    Panel panel;
    NEEDS_A_SCREEN(panel);
    REQUIRE(panel.shows(">"));
    panel.enter("sh -c 'trap \"\" HUP TERM INT; echo pid=$$; while :; do sleep 0.05; done'"); // deaf to all of them
    REQUIRE(panel.shows("pid="));
    CHECK(panel.soon([&] { return panel.stage->words().find("\npid=") != std::string::npos; }));
    const std::string words = panel.stage->words();
    const pid_t deaf = std::atoi(words.c_str() + words.find("\npid=") + 5);
    REQUIRE(deaf > 0);
    const double begin = test::seconds_now();
    panel.terminals.reset();
    panel.shown = false;
    CHECK(test::seconds_now() - begin < 1.5);
    CHECK(test::soon([&] { return ::kill(deaf, 0) != 0; }, 1)); // the system tidies up after it
}
