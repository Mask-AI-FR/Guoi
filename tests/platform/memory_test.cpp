#include "platform/memory.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>
#include <unistd.h>

#include <atomic>
#include <fstream>
#include <memory>
#include <thread>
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

// Two helpers that ran out of work together brought the program down here: but only
// with the memory checker, and only the first time, so this is the first test that asks.
TEST_CASE("several helpers can tidy up at the same moment") {
    constexpr int kHelpers = 4;
    std::atomic<int> here = 0;
    {
        std::vector<std::jthread> helpers;
        for (int i = 0; i < kHelpers; ++i) {
            helpers.emplace_back([&here] {
                ++here;
                while (here < kHelpers) {} // nobody sleeps, so that all go on in the same moment
                give_memory_back();
            });
        }
    }
    CHECK(here == kHelpers);
}
