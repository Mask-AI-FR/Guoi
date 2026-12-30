#include "lsp/farewell.hpp"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace guoi::lsp {

namespace {

constexpr std::chrono::milliseconds kToGoByItself(300);
constexpr std::chrono::milliseconds kAtTheEnd(700);

struct Door {
    std::mutex mutex;
    std::condition_variable empty;
    int leaving = 0;
};

// Runs when the app ends: main() has returned, the window is gone.
struct LastLook {
    Door& door;
    ~LastLook() {
        std::unique_lock lock(door.mutex);
        door.empty.wait_for(lock, kAtTheEnd, [this] { return door.leaving == 0; });
    }
};

Door& door() {
    // Never destroyed: a thread that takes longer may still come by.
    static auto* only = new Door;
    static const LastLook last_look{*only};
    return *only;
}

} // namespace

void on_its_own(std::function<void()> work) {
    Door& out = door();
    {
        const std::lock_guard lock(out.mutex);
        ++out.leaving;
    }
    std::thread([&out, work = std::move(work)]() mutable {
        work();
        work = nullptr; // what it holds must be gone before it counts as done
        const std::lock_guard lock(out.mutex);
        if (--out.leaving == 0) out.empty.notify_all();
    }).detach();
}

void see_off(std::unique_ptr<platform::Process> process) {
    on_its_own([leaving = std::shared_ptr(std::move(process))] {
        // A write fails once the program has ended.
        for (auto waited = std::chrono::milliseconds(0); waited < kToGoByItself && leaving->write(""); waited += std::chrono::milliseconds(20)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    });
}

} // namespace guoi::lsp
