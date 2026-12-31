#include "platform/unfinished.hpp"

#include <chrono>
#include <condition_variable>
#include <mutex>

namespace guoi::platform {

namespace {

constexpr auto kLongestWait = std::chrono::minutes(1);

struct Unfinished {
    std::mutex mutex;
    std::condition_variable none_left;
    int count = 0;
};

Unfinished& unfinished() {
    // Never destroyed: a helper thread may still be at work while the app closes.
    static auto* all = new Unfinished;
    return *all;
}

void begin_one() {
    const std::lock_guard lock(unfinished().mutex);
    ++unfinished().count;
}

void end_one() {
    const std::lock_guard lock(unfinished().mutex);
    if (--unfinished().count == 0) unfinished().none_left.notify_all();
}

} // namespace

std::shared_ptr<void> must_finish() {
    begin_one();
    return {nullptr, [](void*) { end_one(); }};
}

// Fails open: after the longest wait the app ends all the same. What hung until
// then would hang for ever, and a save changes the old file only at its end.
void wait_for_the_unfinished() {
    std::unique_lock lock(unfinished().mutex);
    unfinished().none_left.wait_for(lock, kLongestWait, [] { return unfinished().count == 0; });
}

} // namespace guoi::platform
