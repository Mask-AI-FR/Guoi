#include "platform/memory.hpp"

#include <malloc.h>
#include <unistd.h>

#include <cstdio>
#include <mutex>

namespace guoi::platform {

namespace {

constexpr long kWorthIt = 64L << 20;

// What the program has of the computer's memory, without what it shares with others.
long own_memory() {
    std::FILE* const file = std::fopen("/proc/self/statm", "re");
    if (!file) return 0;
    long all = 0;
    long shared = 0;
    const int found = std::fscanf(file, "%*d %ld %ld", &all, &shared);
    std::fclose(file);
    return found == 2 ? (all - shared) * ::sysconf(_SC_PAGESIZE) : 0;
}

// What it has and does not use.
long free_inside() {
    const struct mallinfo2 now = ::mallinfo2();
    return own_memory() - static_cast<long>(now.uordblks + now.hblkhd);
}

} // namespace

// The allocator only gives back what is free at the end of a pile, and each thread
// has a pile of its own: one small thing that stays keeps everything below it.
void give_memory_back() {
    // One thread at a time: a second one would only do the same work once more. And when
    // another allocator serves the program (the memory checker's, or one the user put in
    // front), the C library sets its own up at this first question, which two at once break.
    static std::mutex busy;
    const std::unique_lock alone(busy, std::try_to_lock);
    if (!alone) return;
    static long cannot_go = 0; // asking for that again and again would be work for nothing
    if (free_inside() < cannot_go + kWorthIt) return;
    ::malloc_trim(0);
    cannot_go = free_inside();
}

} // namespace guoi::platform
