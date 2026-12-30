#include "settings/late_file.hpp"

#include "platform/tasks.hpp"

#include <condition_variable>
#include <mutex>
#include <optional>

namespace guoi::settings {

struct LateFile::State {
    platform::fs::path path;
    std::function<void(const std::string&)> failed;
    mutable std::mutex mutex;
    std::condition_variable done;
    std::optional<std::string> waiting; // to be written next
    std::string newest;                 // while busy: what the file will say
    bool busy = false;
    std::uint64_t stamp = 0;            // of the file as we know it
};

LateFile::LateFile(platform::fs::path path, std::function<void(const std::string&)> failed) : m_state(std::make_shared<State>()) {
    m_state->path = std::move(path);
    m_state->failed = std::move(failed);
    m_state->stamp = platform::stamp(m_state->path);
}

const platform::fs::path& LateFile::path() const { return m_state->path; }

platform::Result<std::string> LateFile::text() const {
    {
        const std::lock_guard lock(m_state->mutex);
        if (m_state->busy) return m_state->newest;
    }
    return platform::read_file(m_state->path, 4u << 20);
}

void LateFile::write(std::string text) {
    {
        const std::lock_guard lock(m_state->mutex);
        m_state->newest = text;
        m_state->waiting = std::move(text);
        if (m_state->busy) return; // the one at work takes it along
        m_state->busy = true;
    }
    platform::in_background([state = m_state] { write_newest(state); });
}

void LateFile::write_newest(const std::shared_ptr<State>& state) {
    std::unique_lock lock(state->mutex);
    while (state->waiting) {
        const std::string text = *std::exchange(state->waiting, std::nullopt);
        lock.unlock();
        const auto written = platform::write_private_file(state->path, text);
        const std::uint64_t stamp = platform::stamp(state->path);
        lock.lock();
        state->stamp = stamp;
        if (written) continue;
        // Open: the app goes on with the choice, it is only not kept.
        platform::on_window([state, reason = written.reason()] { state->failed(reason); });
    }
    state->busy = false;
    state->done.notify_all();
}

bool LateFile::changed_outside() {
    const std::lock_guard lock(m_state->mutex);
    if (m_state->busy) return false;
    const std::uint64_t now = platform::stamp(m_state->path);
    return std::exchange(m_state->stamp, now) != now;
}

void LateFile::finish() {
    std::unique_lock lock(m_state->mutex);
    m_state->done.wait(lock, [this] { return !m_state->busy; });
}

} // namespace guoi::settings
