#include "platform/tasks.hpp"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace guoi::platform {

namespace {

struct WindowQueue {
    std::mutex mutex;
    std::deque<std::function<void()>> tasks;
    WindowHooks hooks;
};

WindowQueue& window_queue() {
    // Never destroyed: a helper thread may still post while the app closes.
    static auto* queue = new WindowQueue;
    return *queue;
}

class Helpers {
public:
    Helpers() {
        const unsigned count = std::clamp(std::thread::hardware_concurrency() / 2, 2u, 6u);
        for (unsigned i = 0; i < count; ++i) std::thread([this] { serve(); }).detach();
    }

    void add(std::function<void()> task) {
        {
            const std::lock_guard lock(m_mutex);
            m_tasks.push_back(std::move(task));
            ++m_open;
        }
        m_ready.notify_one();
    }

    void wait_idle() {
        std::unique_lock lock(m_mutex);
        m_idle.wait(lock, [this] { return m_open == 0; });
    }

private:
    void serve() {
        while (true) {
            std::function<void()> task;
            {
                std::unique_lock lock(m_mutex);
                m_ready.wait(lock, [this] { return !m_tasks.empty(); });
                task = std::move(m_tasks.front());
                m_tasks.pop_front();
            }
            task();
            task = nullptr; // what it holds must be gone before it counts as done
            const std::lock_guard lock(m_mutex);
            if (--m_open == 0) m_idle.notify_all();
        }
    }

    std::mutex m_mutex;
    std::condition_variable m_ready;
    std::condition_variable m_idle;
    std::deque<std::function<void()>> m_tasks;
    int m_open = 0;
};

Helpers& helpers() {
    // Never destroyed: the threads end with the process.
    static auto* pool = new Helpers;
    return *pool;
}

} // namespace

void on_window(std::function<void()> task) {
    WindowQueue& queue = window_queue();
    std::function<void()> wake;
    {
        const std::lock_guard lock(queue.mutex);
        queue.tasks.push_back(std::move(task));
        wake = queue.hooks.wake;
    }
    if (wake) wake();
}

void in_background(std::function<void()> task) { helpers().add(std::move(task)); }

void repaint() {
    if (const auto& hook = window_queue().hooks.repaint) hook();
}

void after(float seconds, std::function<void()> task) {
    if (const auto& hook = window_queue().hooks.after) hook(seconds, std::move(task));
    else on_window(std::move(task));
}

void set_window_hooks(WindowHooks hooks) {
    WindowQueue& queue = window_queue();
    std::function<void()> wake;
    {
        const std::lock_guard lock(queue.mutex);
        queue.hooks = std::move(hooks);
        // Work that was done before the window was there has nobody else to tell it.
        if (!queue.tasks.empty()) wake = queue.hooks.wake;
    }
    if (wake) wake();
}

int run_window_tasks() {
    WindowQueue& queue = window_queue();
    std::deque<std::function<void()>> tasks;
    {
        const std::lock_guard lock(queue.mutex);
        tasks.swap(queue.tasks);
    }
    for (auto& task : tasks) task();
    return static_cast<int>(tasks.size());
}

void settle() {
    do helpers().wait_idle();
    while (run_window_tasks() > 0);
}

} // namespace guoi::platform
