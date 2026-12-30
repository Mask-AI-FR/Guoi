#include "window/in_order.hpp"

#include "platform/tasks.hpp"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <utility>

namespace guoi::window {

struct InOrder::State {
    std::mutex mutex;
    std::condition_variable done;
    std::deque<std::function<void()>> tasks;
    bool working = false;

    void work() {
        std::unique_lock lock(mutex);
        while (!tasks.empty()) {
            const std::function<void()> task = std::move(tasks.front());
            tasks.pop_front();
            lock.unlock();
            task();
            lock.lock();
        }
        working = false;
        done.notify_all();
    }
};

InOrder::InOrder() : m_state(std::make_shared<State>()) {}

void InOrder::add(std::function<void()> task) {
    {
        const std::lock_guard lock(m_state->mutex);
        m_state->tasks.push_back(std::move(task));
        if (std::exchange(m_state->working, true)) return;
    }
    platform::in_background([state = m_state] { state->work(); });
}

void InOrder::finish() {
    std::unique_lock lock(m_state->mutex);
    m_state->done.wait(lock, [this] { return !m_state->working; });
}

} // namespace guoi::window
