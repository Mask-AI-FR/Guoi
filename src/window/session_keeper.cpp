#include "window/session_keeper.hpp"

#include "platform/tasks.hpp"

#include <utility>

namespace guoi::window {

namespace {

constexpr float kPause = 8;

} // namespace

void SessionKeeper::changed() {
    if (std::exchange(m_waiting, true)) return;
    platform::after(kPause, m_lifetime.guard([this] {
        m_waiting = false;
        m_disk.add([file = m_file, session = m_collect()] { write_session(file, session); });
    }));
}

void SessionKeeper::write_and_wait() {
    m_disk.add([file = m_file, session = m_collect()] { write_session(file, session); });
    m_disk.finish();
}

} // namespace guoi::window
