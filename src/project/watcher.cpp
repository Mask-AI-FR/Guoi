#include "project/watcher.hpp"

#include "platform/files.hpp"
#include "project/listing.hpp"

#include <poll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/vfs.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>

namespace guoi::project {

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

// Events that come close together are told as one.
constexpr auto kQuiet = milliseconds(60);
constexpr auto kLongest = milliseconds(400);
// A log that grows all the time must not keep the window busy.
constexpr auto kGrowing = milliseconds(1000);

// Each watched folder costs the system about a kilobyte that it never swaps
// out, and other programs want some too.
constexpr std::size_t kMostWatches = 20'000;

constexpr std::uint32_t kMoves = IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO;
constexpr std::uint32_t kEvents = kMoves | IN_CLOSE_WRITE | IN_MODIFY | IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR | IN_EXCL_UNLINK;

// What other computers do on a shared disk never reaches this one.
bool on_other_computer(const std::string& folder) {
    struct statfs info {};
    if (::statfs(folder.c_str(), &info) != 0) return false;
    constexpr std::array<std::uint32_t, 5> kShared = {0x6969 /* NFS */, 0xFF534D42 /* CIFS */, 0xFE534D42 /* SMB2 */,
                                                      0x65735546 /* FUSE */, 0x01021997 /* 9P */};
    return std::find(kShared.begin(), kShared.end(), static_cast<std::uint32_t>(info.f_type)) != kShared.end();
}

// Of Git's own files only the ones that say "a commit or a switch happened".
bool matters_to_git(std::string_view name) {
    constexpr std::array<std::string_view, 6> kNames = {"HEAD", "index", "MERGE_HEAD", "ORIG_HEAD", "FETCH_HEAD", "packed-refs"};
    return std::find(kNames.begin(), kNames.end(), name) != kNames.end();
}

} // namespace

struct Watcher::State {
    std::function<void(News)> tell;
    int events = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    int wake = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    std::size_t most = 0;
    std::atomic<bool> stop = false;
    std::atomic<bool> all = true;

    struct Watch {
        int number = 0;
        Need need = Need::nice;
    };
    std::mutex mutex; // for the two below
    std::unordered_map<int, std::string> folder_of;
    std::map<std::string, Watch> watch_of; // ordered, so that what is below a folder is together

    // Only for the watcher's thread.
    std::set<std::string> moved, written, growing;
    bool lost = false;
    Clock::time_point first, last;     // of the events that are not told yet
    Clock::time_point grows_since, told;

    std::thread thread;

    ~State() {
        if (events >= 0) ::close(events);
        if (wake >= 0) ::close(wake);
    }

    // Says no when the system has no room for more, or no such folder.
    bool add(const std::string& folder, Need need);
    void remove(const std::string& folder);
    bool give_one_up();

    void run();
    [[nodiscard]] bool anything() const { return lost || !moved.empty() || !written.empty(); }
    [[nodiscard]] std::optional<milliseconds> wait_time() const;
    void read_events();
    [[nodiscard]] std::string path_of(const inotify_event& event);
    void sort_in(const std::string& path, std::uint32_t what);
    void tell_news();
};

bool Watcher::State::add(const std::string& folder, Need need) {
    const int watch = ::inotify_add_watch(events, folder.c_str(), kEvents);
    if (watch < 0) {
        if (errno == ENOSPC || errno == ENOMEM) all = false;
        return false;
    }
    // The same folder under a new name keeps its number.
    if (const auto known = folder_of.find(watch); known != folder_of.end() && known->second != folder) watch_of.erase(known->second);
    folder_of[watch] = folder;
    watch_of[folder] = {watch, need};
    return true;
}

void Watcher::State::remove(const std::string& folder) {
    const auto found = watch_of.find(folder);
    if (found == watch_of.end()) return;
    ::inotify_rm_watch(events, found->second.number);
    folder_of.erase(found->second.number);
    watch_of.erase(found);
}

// One that nobody looks at; from the end, because the folder where Git says that
// something was committed comes first. Says no when there is none.
bool Watcher::State::give_one_up() {
    const auto spare = std::find_if(watch_of.rbegin(), watch_of.rend(), [](const auto& one) { return one.second.need == Need::nice; });
    if (spare == watch_of.rend()) return false;
    remove(std::string(spare->first));
    all = false;
    return true;
}

std::optional<milliseconds> Watcher::State::wait_time() const {
    Clock::time_point due;
    if (anything()) due = std::min(last + kQuiet, first + kLongest);
    else if (!growing.empty()) due = std::max(told + kGrowing, grows_since + kQuiet);
    else return std::nullopt;
    return std::max(milliseconds(0), std::chrono::ceil<milliseconds>(due - Clock::now()));
}

void Watcher::State::run() {
    std::array<pollfd, 2> handles = {{{events, POLLIN, 0}, {wake, POLLIN, 0}}};
    while (!stop) {
        const auto wait = wait_time();
        if (wait && wait->count() == 0) {
            tell_news();
            continue;
        }
        ::poll(handles.data(), handles.size(), wait ? static_cast<int>(wait->count()) : -1);
        if (handles[0].revents & POLLIN) read_events();
        else if (handles[0].revents != 0) {
            // Fails open: the tree still works, it is read again when the
            // window comes back.
            all = false;
            return;
        }
    }
}

void Watcher::State::read_events() {
    alignas(inotify_event) std::array<char, 64 * 1024> buffer;
    const ssize_t size = ::read(events, buffer.data(), buffer.size());
    const std::lock_guard lock(mutex);
    for (ssize_t at = 0; at < size;) {
        const auto* event = reinterpret_cast<const inotify_event*>(buffer.data() + at);
        at += static_cast<ssize_t>(sizeof(inotify_event) + event->len);
        if (event->mask & IN_Q_OVERFLOW) sort_in({}, event->mask);
        else if (const std::string path = path_of(*event); !path.empty()) sort_in(path, event->mask);
    }
}

// Empty for what nobody needs to know.
std::string Watcher::State::path_of(const inotify_event& event) {
    const auto found = folder_of.find(event.wd);
    if (found == folder_of.end()) return {};
    const std::string folder = found->second;
    if (event.mask & IN_IGNORED) {
        watch_of.erase(folder);
        folder_of.erase(found);
        return {};
    }
    if (event.len == 0) return folder;
    const std::string_view name = event.name;
    // While a file is saved, a second one exists for a moment.
    if (name.find(".guoi-") != std::string_view::npos) return {};
    if (folder.ends_with("/.git") && !matters_to_git(name)) return {};
    return (folder == "/" ? folder : folder + "/") + std::string(name);
}

void Watcher::State::sort_in(const std::string& path, std::uint32_t what) {
    const auto now = Clock::now();
    if ((what & (kMoves | IN_CLOSE_WRITE | IN_DELETE_SELF | IN_MOVE_SELF | IN_Q_OVERFLOW)) == 0) {
        if (growing.empty()) grows_since = now;
        growing.insert(path);
        return;
    }
    if (!anything()) first = now;
    last = now;
    if (what & IN_Q_OVERFLOW) lost = true;
    else if ((what & IN_CLOSE_WRITE) || path.find("/.git/") != std::string::npos) written.insert(path);
    else moved.insert(path);
}

void Watcher::State::tell_news() {
    News news;
    written.merge(growing);
    for (const std::string& path : written) {
        if (!moved.contains(path)) news.written.push_back(path);
    }
    news.moved.assign(moved.begin(), moved.end());
    news.lost = std::exchange(lost, false);
    moved.clear();
    written.clear();
    growing.clear();
    told = Clock::now();
    tell(std::move(news));
}

std::size_t Watcher::fair_share() {
    const auto bytes = platform::read_file("/proc/sys/fs/inotify/max_user_watches", 100);
    const long allowed = bytes ? std::strtol(bytes->c_str(), nullptr, 10) : 8192;
    return std::clamp<std::size_t>(static_cast<std::size_t>(std::max(allowed, 0L)) / 2, 64, kMostWatches);
}

Watcher::Watcher(std::function<void(News)> tell, std::size_t most) : m_state(std::make_unique<State>()) {
    m_state->tell = std::move(tell);
    m_state->most = most;
    // Fails open: when the system allows no watching at all, sees_all() says so.
    if (m_state->events < 0 || m_state->wake < 0) m_state->all = false;
    else m_state->thread = std::thread([state = m_state.get()] { state->run(); });
}

Watcher::~Watcher() {
    m_state->stop = true;
    const std::uint64_t one = 1;
    if (m_state->wake >= 0 && ::write(m_state->wake, &one, sizeof one) < 0) m_state->all = false;
    if (m_state->thread.joinable()) m_state->thread.join();
}

bool Watcher::watch(const std::string& folder, Need need) {
    if (on_other_computer(folder)) m_state->all = false;
    const std::lock_guard lock(m_state->mutex);
    if (const auto known = m_state->watch_of.find(folder); known != m_state->watch_of.end()) {
        if (need == Need::must) known->second.need = need; // it came on the screen since
        return true;
    }
    const bool room = m_state->watch_of.size() < m_state->most || (need == Need::must && m_state->give_one_up());
    if (room && m_state->add(folder, need)) return true;
    if (!room) m_state->all = false;
    return need == Need::must && m_state->give_one_up() && m_state->add(folder, need);
}

void Watcher::forget(const std::string& folder) {
    const std::lock_guard lock(m_state->mutex);
    std::vector<std::string> gone;
    for (auto one = m_state->watch_of.lower_bound(folder); one != m_state->watch_of.end() && one->first.starts_with(folder); ++one) {
        if (is_inside(one->first, folder)) gone.push_back(one->first);
    }
    for (const std::string& path : gone) m_state->remove(path);
}

bool Watcher::watches(const std::string& folder) const {
    const std::lock_guard lock(m_state->mutex);
    return m_state->watch_of.contains(folder);
}

bool Watcher::sees_all() const { return m_state->all; }

} // namespace guoi::project
