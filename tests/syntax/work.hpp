// How much work something is, in processor time: other programs on the
// computer then change nothing about the result.
#pragma once

#include <ctime>

namespace guoi::test {

// The checkers look at every step, also inside tree-sitter.
#if defined(__SANITIZE_THREAD__)
inline constexpr int kSlower = 25;
#elif defined(__SANITIZE_ADDRESS__)
inline constexpr int kSlower = 10;
#else
inline constexpr int kSlower = 1;
#endif

inline double milliseconds_of(clockid_t clock) {
    timespec now{};
    clock_gettime(clock, &now);
    return static_cast<double>(now.tv_sec) * 1e3 + static_cast<double>(now.tv_nsec) / 1e6;
}

} // namespace guoi::test
