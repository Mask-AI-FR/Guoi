#include "platform/tasks.hpp"

#include <doctest/doctest.h>
#include <unistd.h>

#include <fstream>
#include <memory>
#include <vector>

using namespace guoi::platform;

#if !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__) // the checkers keep what is free to find mistakes

namespace {

long own_megabytes() {
    long all = 0;
    long here = 0;
    long shared = 0;
    std::ifstream("/proc/self/statm") >> all >> here >> shared;
    return (here - shared) * ::sysconf(_SC_PAGESIZE) >> 20;
}

} // namespace

TEST_CASE("what finished work leaves free goes back to the system when nothing new comes") {
    std::unique_ptr<char[]> stays; // the last of many small things: what lies below it is free, but cannot go by itself
    long full = 0;
    in_background([&stays, &full] {
        std::vector<std::unique_ptr<char[]>> things(150'000);
        for (auto& thing : things) thing = std::make_unique<char[]>(1000);
        full = own_megabytes();
        stays = std::move(things.back());
    });
    settle();
    for (int tries = 0; tries < 80 && own_megabytes() > full - 100; ++tries) ::usleep(100'000);
    CHECK(full - own_megabytes() > 100);
}

#endif
