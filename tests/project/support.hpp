// A small project in a folder of its own that goes away after the test.
#pragma once

#include "platform/files.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <latch>
#include <memory>
#include <string>
#include <thread>

namespace guoi::test {

namespace fs = std::filesystem;

struct Project {
    fs::path outside; // around the project, for things that are not part of it
    fs::path path;

    Project() {
        std::string name = (fs::temp_directory_path() / "guoi-test-XXXXXX").string();
        outside = fs::canonical(::mkdtemp(name.data()));
        path = outside / "bakery";
        fs::create_directory(path);
        // The settings of the person who runs the tests must not change them.
        ::setenv("HOME", outside.c_str(), 1);
        ::setenv("XDG_CONFIG_HOME", (outside / "config").c_str(), 1);
        ::setenv("GIT_CONFIG_NOSYSTEM", "1", 1);
        ::unsetenv("GIT_CONFIG_GLOBAL");
    }
    ~Project() { fs::remove_all(outside); }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    std::string write(const std::string& name, const std::string& text = "text\n") const {
        const fs::path file = path / name;
        REQUIRE(platform::write_file(file, text));
        return file.string();
    }
    [[nodiscard]] std::string full(const std::string& name) const { return (path / name).string(); }
    [[nodiscard]] std::string text(const std::string& name) const {
        const auto bytes = platform::read_file(path / name);
        return bytes ? *bytes : "(" + bytes.reason() + ")";
    }
};

// While one is there, everything that goes to a helper thread has to wait, as on
// a slow disk. Waiting for it meanwhile (`soon`, `sees`) would never end.
class SlowDisk {
public:
    SlowDisk() {
        constexpr int kMostHelpers = 6; // see platform/tasks.cpp
        for (int i = 0; i < kMostHelpers; ++i) platform::in_background([over = m_over] { over->wait(); });
    }
    ~SlowDisk() { m_over->count_down(); }
    SlowDisk(const SlowDisk&) = delete;
    SlowDisk& operator=(const SlowDisk&) = delete;

private:
    std::shared_ptr<std::latch> m_over = std::make_shared<std::latch>(1);
};

// Changes on disk are noticed by a thread of its own, a moment later. How long
// that is depends on the computer: a busy one with a checker needs seconds.
inline bool soon(const std::function<bool()>& true_now) {
    for (const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20); std::chrono::steady_clock::now() < end;) {
        platform::settle();
        if (true_now()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

} // namespace guoi::test
