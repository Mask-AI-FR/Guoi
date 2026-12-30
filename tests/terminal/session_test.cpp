#include "keys/keys.hpp"
#include "terminal/real_programs.hpp"
#include "terminal/notes.hpp"
#include "terminal/session.hpp"

#include <doctest/doctest.h>

#include <memory>

using namespace guoi;
using namespace guoi::terminal;
using test::seconds_now;
using test::soon;

namespace {

std::string words_on(const Session& session) {
    const Session::Turn screen(session);
    std::string out;
    for (std::int64_t row = screen->first_row(); row < screen->end_row(); ++row) {
        const std::string words = text_of(screen->row(row));
        if (!words.empty()) out += words + "\n";
    }
    return out;
}

struct Run {
    int changes = 0;
    int bells = 0;
    int ends = 0;
    bool gone = false;
    std::unique_ptr<Session> session;

    explicit Run(const std::string& command, const std::string& folder = "/") {
        session = std::make_unique<Session>(Session::Start{folder, command, {60, 12}, {}},
                                            Session::Hooks{[this] { ++changes; }, [this] { ++bells; }, [this] { ++ends; }, [this] { gone = true; }});
    }
    [[nodiscard]] bool ended() {
        return soon([this] { return !session->running(); });
    }
    [[nodiscard]] bool says(const std::string& words) {
        return soon([&] { return words_on(*session).find(words) != std::string::npos; });
    }
    void type(std::string_view words) const {
        const Session::Turn screen(*session);
        for (const char sign : words) sign == '\n' ? (void)screen->key(257, 0) : screen->sign(static_cast<char32_t>(sign), 0);
    }
};

} // namespace

TEST_CASE("Ctrl+S does not freeze what a program writes") {
    const test::Home home("session-test");
    Run run("cat");
    run.type("bread\n");
    REQUIRE(run.says("bread\nbread\n")); // what was typed, and what the program made of it
    Session::Turn(*run.session)->sign('s', keys::kCtrl);
    run.type("cake\n");
    CHECK(run.says("cake\n"));
}

TEST_CASE("how long something took, in words") {
    CHECK(duration(0) == "0.0 s");
    CHECK(duration(2.14) == "2.1 s");
    CHECK(duration(59.9) == "59.9 s");
    CHECK(duration(59.97) == "1 min 0 s");
    CHECK(duration(192.4) == "3 min 12 s");
    CHECK(duration(3900) == "1 h 5 min");
}

TEST_CASE("how something ended, in words") {
    CHECK(words_for({0, 2.1, false}) == "Finished in 2.1 s");
    CHECK(words_for({1, 2.1, false}) == "Stopped with code 1");
    CHECK(words_for({0, 12, true}) == "Stopped after 12.0 s");
    CHECK(words_for({143, 12, true}) == "Stopped after 12.0 s");
    CHECK(words_for({130, 3, false}) == "Stopped after 3.0 s"); // Ctrl+C
    CHECK(words_for({139, 0.2, false}) == "Crashed after 0.2 s");
    CHECK(words_for({127, 0.2, false}) == "Stopped with code 127");
}

TEST_CASE("a command shows itself, its words and how it ended") {
    const test::Home home("session-test");
    Run run("echo hello");
    CHECK(run.session->busy());
    REQUIRE(run.ended());
    const std::string words = words_on(*run.session);
    CHECK(words.starts_with("$ echo hello\nhello\nFinished in 0."));
    CHECK(run.ends == 1);
    CHECK(run.changes > 0);
    CHECK(run.session->code() == 0);
    CHECK_FALSE(run.session->busy());
}

TEST_CASE("a command that fails, crashes or is stopped says so") {
    const test::Home home("session-test");
    Run failing("printf 'no end of line'; exit 3");
    Run crashing("kill -SEGV $$");
    Run stopped("echo ready; sleep 100");
    REQUIRE(failing.ended());
    CHECK(words_on(*failing.session) == "$ printf 'no end of line'; exit 3\nno end of line\nStopped with code 3\n");
    CHECK(failing.session->code() == 3);
    REQUIRE(crashing.ended());
    CHECK(words_on(*crashing.session).find("Crashed after") != std::string::npos);
    REQUIRE(stopped.says("\nready"));
    stopped.session->end(Ending::Way::stop, 2);
    REQUIRE(soon([&] { return stopped.gone; }));
    CHECK(words_on(*stopped.session).find("Stopped after") != std::string::npos);
    CHECK_FALSE(stopped.session->running());
}

TEST_CASE("a program that is stopped leaves no strange modes behind") {
    const test::Home home("session-test");
    Run run("printf 'before\\r\\n\\033[?1049h\\033[?1000h\\033[?25l\\033[2;5rfull screen'; exit 1");
    REQUIRE(run.ended());
    CHECK(words_on(*run.session).ends_with("before\nStopped with code 1\n"));
    const Session::Turn screen(*run.session);
    CHECK_FALSE(screen->full_screen());
    CHECK_FALSE(screen->wants_mouse());
    CHECK(screen->caret().shown);
}

TEST_CASE("the user's shell takes commands, and knows what it runs and where") {
    const test::Home home("session-test");
    Run shell("", (home.folder / "shop").string());
    REQUIRE(shell.says(">")); // without the space behind it
    CHECK(shell.session->folder() == std::filesystem::canonical(home.folder / "shop"));
    CHECK(soon([&] { return !shell.session->busy(); }));
    shell.type("sleep 60\n");
    CHECK(soon([&] { return shell.session->busy() && shell.session->program_name() == "sleep"; }));
    {
        const Session::Turn screen(*shell.session);
        screen->sign(U'c', 2);
    }
    CHECK(soon([&] { return !shell.session->busy(); }));
    shell.type("cd .. && printf '\\a'\n");
    CHECK(soon([&] { return shell.session->folder() == std::filesystem::canonical(home.folder) && shell.bells == 1; }));
    shell.type("exit\n");
    REQUIRE(shell.ended());
    CHECK(words_on(*shell.session).find("Finished") == std::string::npos); // a shell needs no words at its end
}

TEST_CASE("a program that names its first thread, as Node does, keeps its own name") {
    const test::Home home("session-test");
    Run shell("", home.folder.string());
    REQUIRE(shell.says(">"));
    shell.type("/bin/sh -c 'printf sh-MainThread > /proc/$$/comm; echo renamed; read line'\n");
    REQUIRE(soon([&] { return test::wrote(words_on(*shell.session), "renamed"); }));
    CHECK(shell.session->program_name() == "sh");
}

TEST_CASE("a name with a line break in it stays on one line") {
    const test::Home home("session-test");
    const std::filesystem::path script = home.folder / "two\nlines";
    std::ofstream(script) << "#!/bin/sh\necho begun\nread line\n";
    std::filesystem::permissions(script, std::filesystem::perms::owner_all);
    Run shell("", home.folder.string());
    REQUIRE(shell.says(">"));
    shell.type("./two*\n");
    REQUIRE(soon([&] { return test::wrote(words_on(*shell.session), "begun"); }));
    CHECK(shell.session->program_name() == "two lines");
}

TEST_CASE("a new width joins the rows of a long line, but not while a program edits it itself") {
    const test::Home home("session-test");
    Run writing("printf %070d 0; read line");
    Run editing("stty -icanon; printf %070d 0; read line");
    const std::string row(60, '0');
    const std::string rest(10, '0');
    for (Run* run : {&writing, &editing}) {
        REQUIRE(run->says("\n" + row + "\n" + rest + "\n"));
        run->session->resize({90, 12}, 0);
    }
    CHECK(words_on(*writing.session).find("\n" + row + rest + "\n") != std::string::npos);
    CHECK(words_on(*editing.session).find("\n" + row + "\n" + rest + "\n") != std::string::npos);
}

TEST_CASE("a program that writes without end does not stop the window") {
    const test::Home home("session-test");
    Run run("yes 'a line that is long enough to be some work'");
    REQUIRE(run.says("some work\n"));
    const double begin = seconds_now();
    double longest = 0;
    for (int i = 0; i < 60; ++i) {
        const double before = seconds_now();
        (void)words_on(*run.session);
        longest = std::max(longest, seconds_now() - before);
        ::usleep(500);
    }
    MESSAGE("longest wait: " << longest * 1000 << " ms");
    CHECK(longest < 0.25); // some milliseconds, but the computer may have other work
    run.changes = 0;
    const double counted = seconds_now();
    while (seconds_now() < counted + 0.5) {
        platform::run_window_tasks();
        ::usleep(200);
    }
    CHECK(run.changes > 3);
    CHECK(run.changes <= 34); // not more than the screen can show
    run.session->set_watched(false);
    platform::run_window_tasks();
    run.changes = 0;
    while (seconds_now() < begin + 2) {
        platform::run_window_tasks();
        ::usleep(200);
    }
    CHECK(run.changes <= 8);
}

TEST_CASE("a folder or a shell that is not there") {
    const test::Home home("session-test");
    Run lost("pwd", "/this/folder/is/gone");
    REQUIRE(lost.ended());
    CHECK(words_on(*lost.session).find(home.folder.filename().string()) != std::string::npos); // at home then
    ::setenv("SHELL", "/no/such/shell", 1);
    Run other("echo works");
    REQUIRE(other.ended());
    CHECK(words_on(*other.session).find("\nworks\n") != std::string::npos);
}

TEST_CASE("a terminal can be closed from its own callback") {
    const test::Home home("session-test");
    std::unique_ptr<Session> session;
    session = std::make_unique<Session>(Session::Start{"/", "echo a; sleep 100", {40, 5}, {}}, Session::Hooks{[&] { session.reset(); }, {}, {}, {}});
    CHECK(soon([&] { return !session; }));
}
