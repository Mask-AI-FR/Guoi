#include "platform/process.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <stdlib.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <string>
#include <thread>

using namespace guoi::platform;

TEST_CASE("a program gives its output, errors and code") {
    const Finished done = run({{"sh", "-c", "cat; echo bad >&2; exit 3"}, {}, {}, "hello"});
    CHECK(done.started);
    CHECK(done.code == 3);
    CHECK(done.output == "hello");
    CHECK(done.errors == "bad\n");
}

TEST_CASE("folder, environment and arguments arrive as they are") {
    CHECK(run({{"pwd"}, "/usr"}).output == "/usr\n");
    CHECK(run({{"sh", "-c", "echo $A"}, {}, {{"A", "b c"}}}).output == "b c\n");
    CHECK(run({{"printf", "%s", "$(whoami); *"}}).output == "$(whoami); *");
}

TEST_CASE("a name in our environment can be hidden from a program") {
    Command command{{"sh", "-c", "echo ${HOME:-none}"}};
    CHECK(run(command).output != "none\n");
    command.hidden = {"HOME"};
    CHECK(run(command).output == "none\n");
}

TEST_CASE("a program gets what was set when the app began, not what a library sets for a moment") {
    // In a process of its own: what is kept stays kept, for the other tests too.
    const pid_t child = ::fork();
    if (child == 0) {
        ::setenv("GUOI_TEST", "ours", 1);
        keep_environment();
        ::setenv("GUOI_TEST", "of a library", 1);
        ::setenv("GUOI_TEST_TOO", "of a library", 1);
        ::_exit(run({{"sh", "-c", "echo $GUOI_TEST $GUOI_TEST_TOO"}}).output == "ours\n" ? 0 : 1);
    }
    int status = -1;
    REQUIRE(::waitpid(child, &status, 0) == child);
    CHECK(status == 0);
}

TEST_CASE("a program can be asked to step back while the computer is busy") {
    const int ours = ::getpriority(PRIO_PROCESS, 0);
    Command command{{"sh", "-c", "read go; nice"}, {}, {}, "go\n"};
    CHECK(run(command).output == std::to_string(ours) + "\n");
    command.nice = 5;
    CHECK(run(command).output == std::to_string(std::max(ours, 5)) + "\n");
}

TEST_CASE("stepping back also counts where the kernel shares the processors between sessions") {
    const auto group = [](int nice) {
        Command command{{"sh", "-c", "read go; cat /proc/self/autogroup"}, {}, {}, "go\n"};
        command.nice = nice;
        return run(command).output;
    };
    if (group(0).empty()) return; // not a kernel that does this
    // It takes one such wish in a tenth of a second, from all programs together.
    bool stepped_back = false;
    for (int i = 0; i < 50 && !stepped_back; ++i) {
        stepped_back = group(5).ends_with("nice 5\n");
        if (!stepped_back) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CHECK(stepped_back);
}

TEST_CASE("a program can not ask anything in the terminal the app was started from") {
    // The leader of a session of its own: that session has no terminal.
    const std::string words = run({{"sh", "-c", "read -r all < /proc/$$/stat; set -- $all; echo $1 $6"}}).output;
    const std::size_t space = words.find(' ');
    REQUIRE(space != std::string::npos);
    CHECK(words.substr(0, space) + "\n" == words.substr(space + 1));
}

TEST_CASE("a program started alone gets its words and folder and is not waited for") {
    std::string folder = (std::filesystem::temp_directory_path() / "guoi-alone-XXXXXX").string();
    REQUIRE(::mkdtemp(folder.data()));
    const auto start = std::chrono::steady_clock::now();
    CHECK(start_alone({{"sh", "-c", "printf %s \"$1\" > half; mv half note; sleep 5", "sh", "a b"}, folder}));
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
    std::string words;
    for (int i = 0; i < 200 && words.empty(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        std::ifstream(folder + "/note") >> std::noskipws >> std::setw(10) >> words;
    }
    CHECK(words.starts_with("a"));
    CHECK_FALSE(start_alone({{"guoi-no-such-program"}}));
    CHECK_FALSE(start_alone({{"sh"}, folder + "/nothing"}));
    std::filesystem::remove_all(folder);
}

TEST_CASE("a missing program does not start") {
    CHECK_FALSE(run({{"guoi-no-such-program"}}).started);
    CHECK_FALSE(run({{}}).started);
}

TEST_CASE("a slow program is stopped, a background one is not waited for") {
    const auto start = std::chrono::steady_clock::now();
    CHECK(run({{"sleep", "20"}}, 0.2).timed_out);
    CHECK(run({{"sh", "-c", "sleep 20 & echo done"}}).output == "done\n");
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
}

TEST_CASE("much input and output at the same time") {
    const std::string big(3'000'000, 'x');
    CHECK(run({{"cat"}, {}, {}, big}).output == big);
}

TEST_CASE("a running program answers, and its end is told") {
    std::mutex mutex;
    std::condition_variable news;
    std::string output;
    int code = -1;
    const auto process = Process::start({{"sh", "-c", "read a; echo got $a; exit 5"}},
        {[&](std::string_view part) { const std::lock_guard lock(mutex); output += part; },
         {},
         [&](int ended) { const std::lock_guard lock(mutex); code = ended; news.notify_all(); }});
    REQUIRE(process);
    CHECK(process->write("this\n"));
    std::unique_lock lock(mutex);
    CHECK(news.wait_for(lock, std::chrono::seconds(5), [&] { return code != -1; }));
    CHECK(output == "got this\n");
    CHECK(code == 5);
}

TEST_CASE("leaving stops the program") {
    const auto start = std::chrono::steady_clock::now();
    { const auto process = Process::start({{"sleep", "30"}}, {}); REQUIRE(process); }
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
}

TEST_CASE("background work hands its result to the window thread") {
    int result = 0;
    in_background([] { return 6 * 7; }, [&result](int value) { result = value; });
    settle();
    CHECK(result == 42);
}
