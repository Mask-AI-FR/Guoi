// Everything on screen lives on one thread, the window thread. Slow work goes
// to a few helper threads and hands its result back through on_window().
#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace guoi::platform {

// Runs `task` on the window thread, soon. Callable from any thread.
void on_window(std::function<void()> task);

// Runs `task` on a helper thread. It must not touch anything the window uses.
void in_background(std::function<void()> task);

// Runs `work` on a helper thread, then `done` with its result on the window thread.
template <class Work, class Done>
void in_background(Work work, Done done) {
    in_background([work = std::move(work), done = std::move(done)]() mutable {
        if constexpr (std::is_void_v<std::invoke_result_t<Work&>>) {
            work();
            on_window(std::move(done));
        } else {
            auto result = std::make_shared<std::invoke_result_t<Work&>>(work());
            on_window([result, done = std::move(done)]() mutable { done(std::move(*result)); });
        }
    });
}

// Asks the window to draw itself again. Free to call many times. Window thread.
void repaint();

// Runs `task` on the window thread after `seconds`.
void after(float seconds, std::function<void()> task);

// Tells background work that nobody waits for it any more. Copies share one
// state; keep one in the owner and cancel it when the owner goes away.
class Cancel {
public:
    void cancel() const { *m_cancelled = true; }
    [[nodiscard]] bool cancelled() const { return *m_cancelled; }

private:
    std::shared_ptr<std::atomic<bool>> m_cancelled = std::make_shared<std::atomic<bool>>(false);
};

// For the window itself, and for tests that have none.
struct WindowHooks {
    std::function<void()> wake;                              // any thread
    std::function<void()> repaint;                           // window thread
    std::function<void(float, std::function<void()>)> after; // window thread
};
void set_window_hooks(WindowHooks hooks);
// Runs what on_window() collected. Returns how many tasks ran.
int run_window_tasks();
// Waits until the helper threads are idle and every window task has run.
void settle();

} // namespace guoi::platform
