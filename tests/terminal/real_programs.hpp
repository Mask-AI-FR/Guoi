// For the tests that start real programs: a home of their own, and waiting for
// what a program does. Only a broken test waits long.
#pragma once

#include "platform/tasks.hpp"

#include <stdlib.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

namespace guoi::test {

inline double seconds_now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Asks again and again, with real time in between.
inline bool soon(const std::function<bool()>& check, double longest = 10) {
    for (const double end = seconds_now() + longest; !check();) {
        if (seconds_now() > end) return false;
        platform::run_window_tasks();
        ::usleep(1000);
    }
    return true;
}

// Something a program wrote. The command that is shown above it may hold the
// same words, and is there before the program even begins.
inline bool wrote(const std::string& all, const std::string& words) { return ("\n" + all).find("\n" + words) != std::string::npos; }

// A shell without anybody's settings, in an empty home with one project. The
// system has settings for all shells too, and those of Ubuntu change the prompt.
struct Home {
    std::filesystem::path folder;
    explicit Home(const std::string& name) : folder(std::filesystem::temp_directory_path() / ("guoi-" + name + "-" + std::to_string(::getpid()))) {
        std::filesystem::create_directories(folder / "shop");
        const std::filesystem::path shell = folder / "sh";
        std::ofstream(shell) << "#!/bin/sh\n[ $# -eq 0 ] || exec /bin/sh \"$@\"\nexec env 'PS1=> ' /bin/sh -i\n";
        std::filesystem::permissions(shell, std::filesystem::perms::owner_all);
        ::setenv("SHELL", shell.c_str(), 1);
        ::setenv("HOME", folder.c_str(), 1);
        ::unsetenv("ENV");
    }
    ~Home() { std::filesystem::remove_all(folder); }
    Home(const Home&) = delete;
    Home& operator=(const Home&) = delete;
    [[nodiscard]] std::string shop() const { return folder / "shop"; }
};

} // namespace guoi::test
