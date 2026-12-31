// The app ends without waiting for its helper threads. Work that must not stop
// half way says so here, such as a save, or a new name in many files.
#pragma once

#include <memory>

namespace guoi::platform {

// The app does not end as long as somebody keeps what this gives. Any thread.
[[nodiscard]] std::shared_ptr<void> must_finish();

// For the end of the app: waits until nobody keeps one. A minute at most, because
// a network drive that hangs must not keep the app for ever.
void wait_for_the_unfinished();

} // namespace guoi::platform
