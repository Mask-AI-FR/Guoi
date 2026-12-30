// Stands in for the window in tests: runs what other threads hand over, and
// timers. `speed` makes the clock of the timers run faster, so that a test of a
// time limit does not have to sit it out.
#pragma once

#include "platform/tasks.hpp"

#include <chrono>
#include <functional>
#include <map>
#include <thread>
#include <utility>
#include <vector>

namespace guoi::test {

class WindowLoop {
public:
    explicit WindowLoop(float speed = 1) : m_speed(speed) {
        platform::WindowHooks hooks;
        hooks.after = [this](float seconds, std::function<void()> task) {
            const auto wait = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(seconds / m_speed));
            m_timers.emplace(Clock::now() + wait, std::move(task));
        };
        platform::set_window_hooks(std::move(hooks));
    }
    ~WindowLoop() {
        platform::set_window_hooks({});
        platform::settle();
    }
    WindowLoop(const WindowLoop&) = delete;
    WindowLoop& operator=(const WindowLoop&) = delete;

    void turn() {
        platform::run_window_tasks();
        while (!m_timers.empty() && m_timers.begin()->first <= Clock::now()) {
            const auto task = std::move(m_timers.begin()->second);
            m_timers.erase(m_timers.begin());
            task();
        }
    }
    // False when it did not become true in time.
    bool until(const std::function<bool()>& reached, double seconds = 10) {
        const auto end = Clock::now() + std::chrono::duration<double>(seconds);
        while (true) {
            turn();
            if (reached()) return true;
            if (Clock::now() > end) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    void pass(double seconds) {
        (void)until([] { return false; }, seconds);
    }

private:
    using Clock = std::chrono::steady_clock;
    float m_speed;
    std::multimap<Clock::time_point, std::function<void()>> m_timers;
};

} // namespace guoi::test
