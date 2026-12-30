// How long a piece of work takes this program and the Git it runs, however busy
// the computer is with other things. For tests that say "in a moment".
#pragma once

#include <sys/times.h>
#include <unistd.h>

namespace guoi::git {

class WorkTime {
public:
    [[nodiscard]] double seconds() const { return (worked() - m_start) / kSlower; }

private:
// The checkers look at every step.
#if defined(__SANITIZE_THREAD__)
    static constexpr double kSlower = 15; // measured: 11 to 14 times
#elif defined(__SANITIZE_ADDRESS__)
    static constexpr double kSlower = 10;
#else
    static constexpr double kSlower = 1;
#endif
    static double worked() {
        struct tms spent {};
        ::times(&spent);
        return static_cast<double>(spent.tms_utime + spent.tms_stime + spent.tms_cutime + spent.tms_cstime) / static_cast<double>(::sysconf(_SC_CLK_TCK));
    }

    double m_start = worked();
};

} // namespace guoi::git
