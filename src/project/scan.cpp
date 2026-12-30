#include "project/scan.hpp"

#include "platform/tasks.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <string_view>
#include <utility>

namespace guoi::project {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kWorkers = 3;
constexpr auto kTurn = std::chrono::milliseconds(15);

// What the system shows here looks like files but never ends. Only met by
// somebody who opens the whole computer.
constexpr std::array<std::string_view, 4> kNotFiles = {"/proc", "/sys", "/dev", "/run"};

// A link can lead there out of any project. Not to /run: sticks are found in it.
bool never_ends(const std::string& path) { return is_inside(path, "/proc") || is_inside(path, "/sys") || is_inside(path, "/dev"); }

} // namespace

void Scan::add(std::string path, RulesPtr above, std::function<void()> after) {
    {
        const std::lock_guard lock(m_mutex);
        if (m_stopped) return;
        m_waiting.push_back({std::move(path), std::move(above)});
        if (after) m_after.push_back(std::move(after));
    }
    start_workers();
}

void Scan::stop() {
    const std::lock_guard lock(m_mutex);
    m_stopped = true;
    m_waiting.clear();
    m_after.clear();
}

void Scan::start_workers() {
    int more = 0;
    {
        const std::lock_guard lock(m_mutex);
        more = std::clamp(static_cast<int>(m_waiting.size()), 0, kWorkers - m_working);
        m_working += more;
    }
    for (int i = 0; i < more; ++i) platform::in_background([self = shared_from_this()] { self->work(); });
}

// Counts this worker out in the same moment it finds nothing to do, so a
// folder that is added right then starts a new one.
std::optional<Scan::Waiting> Scan::take() {
    std::vector<std::function<void()>> after;
    {
        const std::lock_guard lock(m_mutex);
        if (!m_waiting.empty()) {
            Waiting next = std::move(m_waiting.front());
            m_waiting.pop_front();
            return next;
        }
        if (--m_working == 0) after.swap(m_after);
    }
    for (const auto& task : after) task();
    return std::nullopt;
}

void Scan::work() {
    const auto until = Clock::now() + kTurn;
    while (const auto next = take()) {
        read(*next);
        if (Clock::now() < until) continue;
        platform::in_background([self = shared_from_this()] { self->work(); });
        return;
    }
}

void Scan::read(const Waiting& next) {
    const Listing listing = m_read(next.path, next.above);
    std::vector<Waiting> inside;
    for (const Entry& entry : listing.entries) {
        if (worth_reading(entry)) inside.push_back({entry.path, listing.rules});
    }
    if (inside.empty()) return;
    {
        const std::lock_guard lock(m_mutex);
        if (m_stopped) return;
        std::move(inside.begin(), inside.end(), std::back_inserter(m_waiting));
    }
    // This worker takes one of them itself.
    if (inside.size() > 1) start_workers();
}

bool Scan::worth_reading(const Entry& entry) {
    if (!entry.folder || entry.ignored) return false;
    if (std::find(kNotFiles.begin(), kNotFiles.end(), entry.path) != kNotFiles.end()) return false;
    return !entry.link || worth_following(entry.path);
}

// A link into the project shows files that are there already, one to a folder
// around the project would never end, and two links to the same place are one
// too many.
bool Scan::worth_following(const std::string& link) {
    const std::string there = real_path(link);
    const std::string root = real_path(m_root);
    if (there.empty() || never_ends(there) || is_inside(there, root) || is_inside(root, there)) return false;
    const std::lock_guard lock(m_mutex);
    for (const auto& [known, place] : m_followed) {
        if (known != link && (is_inside(there, place) || is_inside(place, there))) return false;
    }
    m_followed[link] = there;
    return true;
}

} // namespace guoi::project
