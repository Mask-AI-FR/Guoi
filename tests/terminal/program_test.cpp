#include "platform/shell.hpp"
#include "terminal/family.hpp"
#include "terminal/program.hpp"

#include <doctest/doctest.h>

#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <mutex>

using namespace guoi::terminal;

namespace {

constexpr auto kLongest = std::chrono::seconds(10); // only a broken test waits that long

// A program and what it has said so far.
struct Watched {
    std::mutex mutex;
    std::condition_variable news;
    std::string words;
    int code = -1;
    bool ended = false;
    bool gone = false;
    std::unique_ptr<Program> program;

    explicit Watched(const std::string& command, const std::string& folder = "/", std::vector<std::string> words_before = {"sh"}) {
        std::vector<std::string> all = std::move(words_before);
        if (!command.empty()) all.insert(all.end(), {"-c", command});
        const auto tell = [this](auto change) {
            const std::lock_guard lock(mutex);
            change();
            news.notify_all();
        };
        program = Program::start({"/bin/sh", all, folder, {{"PS1", "$ "}}, {80, 24}},
                                 {[=, this](std::string_view bytes) { tell([&] { words += bytes; }); return std::string(); },
                                  [=, this](int with) { tell([&] { code = with; ended = true; }); },
                                  [=, this] { tell([&] { gone = true; }); }});
    }
    ~Watched() { program.reset(); } // before the members its callbacks use

    [[nodiscard]] bool wait(const std::function<bool()>& until) {
        std::unique_lock lock(mutex);
        return news.wait_for(lock, kLongest, until);
    }
    [[nodiscard]] bool says(const std::string& wanted) {
        return wait([&] { return words.find(wanted) != std::string::npos; });
    }
    [[nodiscard]] bool ends() {
        return wait([&] { return ended; });
    }
    // The number behind "name=" in its words. A shell also repeats what was
    // typed, where no number stands there.
    [[nodiscard]] pid_t number(const std::string& name) {
        pid_t out = 0;
        REQUIRE(wait([&] {
            for (std::size_t at = 0; out == 0 && (at = words.find(name + "=", at)) != std::string::npos;) {
                at += name.size() + 1;
                if (words.find('\n', at) != std::string::npos) out = std::atoi(words.c_str() + at);
            }
            return out != 0;
        }));
        return out;
    }
};

bool alive(pid_t id) { return !name_of(id).empty(); }

// For what nobody tells us about.
bool soon(const std::function<bool()>& check) {
    const auto end = std::chrono::steady_clock::now() + kLongest;
    while (!check()) {
        if (std::chrono::steady_clock::now() > end) return false;
        ::usleep(2000);
    }
    return true;
}

} // namespace

TEST_CASE("a program in a terminal writes, reads and ends") {
    Watched sh("echo \"hello $(tput cols 2>/dev/null)\"; stty size; read name; echo \"hi $name\"; exit 3");
    REQUIRE(sh.program);
    CHECK(sh.says("24 80\r\n"));
    sh.program->write("Zoé\r");
    CHECK(sh.says("hi Zoé"));
    REQUIRE(sh.ends());
    CHECK(sh.code == 3);
}

TEST_CASE("a program learns about a new size") {
    Watched sh("trap 'stty size; exit 0' WINCH; echo ready; while :; do sleep 0.05; done");
    REQUIRE(sh.says("ready"));
    sh.program->resize({101, 33});
    CHECK(sh.says("33 101"));
    CHECK(sh.ends());
}

TEST_CASE("it starts in its folder, and at home when that one is gone") {
    const std::string home = std::getenv("HOME");
    Watched there("pwd; echo end", "/usr");
    CHECK(there.says("/usr\r\n"));
    Watched gone("pwd; echo end", "/no/such/folder");
    CHECK(gone.says(home + "\r\n"));
}

TEST_CASE("it sees our terminal, not the one the app was started from") {
    ::setenv("TMUX", "/tmp/tmux", 1);
    ::setenv("KITTY_WINDOW_ID", "1", 1);
    ::setenv("GUOI_LIGHT", "1", 1);
    Watched sh("echo \"[$TERM $COLORTERM $TERM_PROGRAM$TMUX$KITTY_WINDOW_ID$GUOI_LIGHT]\"");
    CHECK(sh.says("[xterm-256color truecolor guoi]"));
    for (const char* name : {"TMUX", "KITTY_WINDOW_ID", "GUOI_LIGHT"}) ::unsetenv(name);
}

TEST_CASE("Ctrl+C ends what runs in front, not the shell") {
    Watched sh("", "/", {"-sh"});
    REQUIRE(sh.says("$ "));
    CHECK(sh.program->in_front() == sh.program->id());
    sh.program->write("echo $0; sleep 1000\r");
    CHECK(sh.says("-sh\r\n"));
    CHECK(soon([&] { return name_of(sh.program->in_front()) == "sleep"; }));
    sh.program->write("\x03");
    CHECK(soon([&] { return sh.program->in_front() == sh.program->id(); }));
    CHECK_FALSE(sh.ended);
    sh.program->write("cd /usr; exit 4\r");
    REQUIRE(sh.ends());
    CHECK(sh.code == 4);
}

TEST_CASE("the folder a shell is in") {
    Watched sh("cd /usr; echo there; read line");
    REQUIRE(sh.says("there"));
    CHECK(folder_of(sh.program->id()) == "/usr");
    CHECK(folder_of(999999999).empty());
    CHECK(name_of(999999999).empty());
}

TEST_CASE("a program is called what people call it") {
    const auto words = [](std::initializer_list<std::string_view> list) {
        std::string out;
        for (const std::string_view word : list) out.append(word).push_back('\0');
        return out;
    };
    CHECK(full_name("node-MainThread", words({"node", "server.js"})) == "node");
    CHECK(full_name("MainThread", words({"/usr/lib/browser/browser", "--new-window"})) == "browser");
    CHECK(full_name("tmux: client", words({"tmux", "attach"})) == "tmux");
    // The system cut these after 15 letters.
    CHECK(full_name("next-server (v1", words({"next-server (v16/shop)"})) == "next-server (v16/shop)");
    CHECK(full_name("count-the-bread", words({"/opt/bin/count-the-breads-of-today", "--all"})) == "count-the-breads-of-today");
    // A title that tells a whole story is no name.
    CHECK(full_name("serves the brea", words({"serves the bread of today to everybody who comes in before noon"})) == "serves the brea");
    // A script runs inside of another program, but it has the name.
    CHECK(full_name("pytest", words({"/usr/bin/python3", "-s", "/usr/bin/pytest", "-q"})) == "pytest");
    CHECK(full_name("zsh", words({"-zsh"})) == "zsh");
    CHECK(full_name("sleep", "") == "sleep"); // it is about to end, and its words are gone already
    CHECK(full_name("", "").empty());
}

TEST_CASE("a program that edits its line itself is told from one that leaves it to the system") {
    Watched own("echo plain; read line; stty -icanon; echo own; read line");
    REQUIRE(own.says("plain"));
    CHECK_FALSE(own.program->edits_its_line());
    own.program->write("\n");
    REQUIRE(own.says("own"));
    CHECK(own.program->edits_its_line());
}

TEST_CASE("the end of a program by a signal is told as such") {
    Watched sh("kill -SEGV $$");
    REQUIRE(sh.ends());
    CHECK(sh.code == 128 + SIGSEGV);
}

TEST_CASE("stopping ends everything a program has started, wherever it hides") {
    Watched sh("sleep 1001 & echo one=$!; setsid sleep 1002 & echo two=$!; (trap '' TERM; sleep 1003; sleep 1004) & echo three=$!; wait; echo over");
    const pid_t one = sh.number("one");
    const pid_t two = sh.number("two");
    const pid_t three = sh.number("three");
    CHECK(alive(one));
    CHECK(alive(three));
    CHECK(started_from(sh.program->id()).size() >= 4);
    sh.program->end(Ending::Way::stop, 0.3);
    CHECK(sh.wait([&] { return sh.gone; }));
    CHECK(sh.ended);
    CHECK_FALSE(alive(one));
    CHECK_FALSE(alive(two));
    CHECK_FALSE(alive(three));
    CHECK_FALSE(alive(sh.program->id()));
}

TEST_CASE("a program that is asked to stop has time to clean up, with programs of its own") {
    const std::string work = "trap \"sleep 0.2 && echo tidy; exit 0\" TERM; echo ready; while :; do sleep 0.02; done";
    for (const std::string& command : {work, "sh -c '" + work + "'; :"}) {
        Watched sh(command);
        REQUIRE(sh.says("ready"));
        sh.program->end(Ending::Way::stop, 5);
        CHECK(sh.wait([&] { return sh.gone; }));
        CHECK(sh.words.find("tidy") != std::string::npos);
    }
}

TEST_CASE("after a stop the shell does not go on with the rest of its line") {
    Watched sh("echo ready; sleep 1000; echo next; sleep 1000");
    REQUIRE(sh.says("ready"));
    sh.program->end(Ending::Way::stop, 5);
    CHECK(sh.wait([&] { return sh.gone; }));
    CHECK(sh.words.find("next") == std::string::npos);
}

TEST_CASE("closing a terminal leaves alone what was started to stay") {
    Watched sh(""); // waits for commands: only such a shell has a background
    sh.program->write("(trap '' HUP; exec sleep 3) & echo stays=$!; sleep 1005 & echo goes=$!\n");
    const pid_t stays = sh.number("stays");
    const pid_t goes = sh.number("goes");
    REQUIRE(soon([&] { return name_of(stays) == "sleep"; }));
    sh.program->end(Ending::Way::hang_up, 0.5);
    CHECK(sh.wait([&] { return sh.gone; }));
    CHECK_FALSE(alive(goes));
    CHECK(alive(stays));
    ::kill(stays, SIGKILL);
}

TEST_CASE("a program that is thrown away is ended at once, with its children") {
    pid_t child = 0;
    {
        Watched sh("trap '' TERM; sleep 1006 & echo child=$!; wait");
        child = sh.number("child");
        CHECK(alive(child));
    }
    CHECK_FALSE(alive(child));
}

TEST_CASE("the end of a shell is told although something behind it still writes") {
    Watched sh("(while :; do echo tick; sleep 0.05; done) & exit 7");
    REQUIRE(sh.ends());
    CHECK(sh.code == 7);
}

TEST_CASE("a lot of output arrives whole") {
    Watched sh("head -c 20000000 /dev/zero | tr '\\0' x; echo; echo end");
    REQUIRE(sh.wait([&] { return sh.words.ends_with("end\r\n"); }));
    CHECK(sh.words.size() == 20000000 + 2 + 5);
}

TEST_CASE("a program that asks and never reads the answers does not fill the memory") {
    // It asks twenty million times what it could know, and reads only then.
    std::mutex mutex;
    std::condition_variable news;
    std::string words;
    const auto program = Program::start({"/bin/sh", {"sh", "-c", "stty raw -echo; head -c 20000000 /dev/zero; printf done; timeout --foreground 1 cat | wc -c; printf .end"}, "/", {}, {80, 24}},
                                        {[&](std::string_view bytes) {
                                             const std::lock_guard lock(mutex);
                                             if (bytes.back() != '\0') words += bytes;
                                             news.notify_all();
                                             return std::string(static_cast<std::size_t>(std::count(bytes.begin(), bytes.end(), '\0')), 'a');
                                         },
                                         [](int) {}, {}});
    REQUIRE(program);
    std::unique_lock lock(mutex);
    REQUIRE(news.wait_for(lock, kLongest, [&] { return words.find(".end") != std::string::npos; }));
    const std::size_t from = words.rfind("done") + 4;
    CHECK(std::atoi(words.c_str() + from) > 0);
    CHECK(std::atoi(words.c_str() + from) < 200'000);
}

TEST_CASE("the user's shell is one that can be started") {
    const guoi::platform::Shell shell = guoi::platform::users_shell();
    CHECK(::access(shell.path.c_str(), X_OK) == 0);
    CHECK(std::filesystem::path(shell.path).filename() == shell.name);
}
