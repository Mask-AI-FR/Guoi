#include "project/index.hpp"

#include "platform/tasks.hpp"
#include "project/catalog.hpp"
#include "project/listing.hpp"
#include "project/news.hpp"
#include "project/rank.hpp"
#include "project/rules.hpp"
#include "project/scan.hpp"
#include "project/watcher.hpp"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <utility>

namespace guoi::project {

namespace {

using Paths = std::vector<std::string>;

// More changes than this at once are told as "anything".
constexpr std::size_t kMostPaths = 1000;
constexpr std::size_t kMostRecent = 40;

std::string tidy(const std::string& path) {
    std::string out = std::filesystem::path(path).lexically_normal().string();
    while (out.size() > 1 && out.ends_with('/')) out.pop_back();
    return out;
}

} // namespace

struct Index::State : std::enable_shared_from_this<State> {
    explicit State(std::string folder) : root(std::move(folder)), catalog(root) {}

    const std::string root;

    // ── Any thread ───────────────────────────────────────────────────────
    Catalog catalog;
    std::shared_ptr<Scan> scan;
    std::shared_ptr<Watcher> watcher;
    std::atomic<std::uint64_t> tickets = 0; // drawn before a folder is read
    std::atomic<std::uint64_t> newest = 0;  // the number of the last question
    std::once_flag top_once;
    RulesPtr top;
    std::mutex news_mutex; // for the two below
    std::optional<Watcher::News> news;
    bool news_busy = false;
    mutable std::mutex files_mutex; // for the two below
    mutable std::weak_ptr<const Paths> files;
    mutable std::weak_ptr<const Catalog::Folders> files_of;

    // ── Window thread only ───────────────────────────────────────────────
    struct Shown {
        std::shared_ptr<const std::vector<Entry>> entries;
        std::string trouble;
        std::uint64_t ticket = 0; // 0: never read
        bool asked = false;       // is read right now, or up to date
    };
    std::function<void(const Paths&)> changed;
    std::vector<std::function<void(const Paths&)>> listeners;
    std::unordered_map<std::string, Shown> shown;
    std::uint64_t version = 1;
    std::vector<std::string> recent; // from the root, the last one first
    bool complete = false;           // every folder was read once
    std::vector<std::function<void()>> when_complete;

    [[nodiscard]] RulesPtr top_rules();
    [[nodiscard]] Fresh read(const std::string& path, Watcher::Need need, const RulesPtr& above);
    void watch_repository(const std::string& folder);
    void wait_for_root();
    void start();
    void rescan(const std::string& path);
    void tell_again();
    void take_in(Watcher::News more);
    void work_through_news();

    void ask_for(const std::string& path);
    void store(Fresh fresh);
    void show(Update update);
    void finish_first_scan();
    [[nodiscard]] std::shared_ptr<const Paths> list_files(); // any thread
};

// ── Helper threads ──────────────────────────────────────────────────────────

RulesPtr Index::State::top_rules() {
    std::call_once(top_once, [this] { top = Rules::above(root, patterns_everywhere()); });
    return top;
}

// Watches first and reads then, so that nothing gets lost in between.
Fresh Index::State::read(const std::string& path, Watcher::Need need, const RulesPtr& above) {
    watcher->watch(path, need);
    const std::uint64_t ticket = ++tickets;
    Fresh fresh{path, read_folder(path, above), ticket};
    if (fresh.listing.marks.repository) watch_repository(path);
    if (path == root && !fresh.listing.trouble.empty()) wait_for_root();
    return fresh;
}

// While the project is gone, for example to be cloned again, the folder above
// tells when it is back.
void Index::State::wait_for_root() {
    std::error_code error;
    if (std::filesystem::exists(root, error)) return;
    watcher->forget(root);
    watcher->watch(parent_of(root), Watcher::Need::must);
}

void Index::State::watch_repository(const std::string& folder) {
    // In a submodule .git is a small file, and what it points to is watched by
    // nobody: Git is then asked again when a file changes.
    const std::string git = (folder == "/" ? "" : folder) + "/.git";
    std::error_code error;
    if (!std::filesystem::is_directory(git, error)) return;
    watcher->watch(git, Watcher::Need::nice);
    watcher->watch(git + "/info", Watcher::Need::nice);
}

void Index::State::start() {
    scan->add(root, top_rules(), [weak = weak_from_this()] {
        platform::on_window([weak] {
            if (const auto state = weak.lock()) state->finish_first_scan();
        });
    });
}

// Reads a folder and all below it again, then forgets what is no longer there.
void Index::State::rescan(const std::string& path) {
    if (!catalog.knows(path) && path != root) return;
    const std::uint64_t began = ++tickets;
    scan->add(path, Rules::above(top_rules(), root, path), [weak = weak_from_this(), path, began] {
        const auto state = weak.lock();
        if (!state) return;
        state->catalog.drop_older(path, began);
        state->tell_again();
    });
}

// The news of a new folder, or of other rules, comes before files() is right.
void Index::State::tell_again() {
    platform::on_window([weak = weak_from_this()] {
        const auto state = weak.lock();
        if (!state) return;
        for (const auto& listener : state->listeners) listener({});
    });
}

// One helper at a time works on news, in the order they came.
void Index::State::take_in(Watcher::News more) {
    // See wait_for_root(): its other files do not matter.
    const auto outside = [this](const std::string& path) { return !is_inside(path, root); };
    std::erase_if(more.moved, outside);
    std::erase_if(more.written, outside);
    if (more.moved.empty() && more.written.empty() && !more.lost) return;
    {
        const std::lock_guard lock(news_mutex);
        if (news) add_news(*news, std::move(more));
        else news = std::move(more);
        if (std::exchange(news_busy, true)) return;
    }
    platform::in_background([state = shared_from_this()] { state->work_through_news(); });
}

void Index::State::work_through_news() {
    while (true) {
        Watcher::News next;
        {
            const std::lock_guard lock(news_mutex);
            if (!news) {
                news_busy = false;
                return;
            }
            next = std::move(*std::exchange(news, std::nullopt));
        }
        Reader reader{root, catalog, *scan, *watcher};
        reader.read = [this](const std::string& path) { return read(path, Watcher::Need::nice, Rules::above(top_rules(), root, path)); };
        reader.rescan = [this](const std::string& path) { rescan(path); };
        reader.tell_again = [weak = weak_from_this()] {
            if (const auto state = weak.lock()) state->tell_again();
        };
        platform::on_window([weak = weak_from_this(), update = std::make_shared<Update>(reader.take_in(next))] {
            if (const auto state = weak.lock()) state->show(std::move(*update));
        });
    }
}

// ── Window thread ───────────────────────────────────────────────────────────

void Index::State::ask_for(const std::string& path) {
    platform::in_background(
        [state = shared_from_this(), path] {
            return state->read(path, Watcher::Need::must, Rules::above(state->top_rules(), state->root, path));
        },
        [weak = weak_from_this()](Fresh fresh) {
            const auto state = weak.lock();
            if (!state) return;
            const Paths paths = {fresh.path};
            state->store(std::move(fresh));
            platform::repaint();
            if (state->changed) state->changed(paths);
        });
}

void Index::State::store(Fresh fresh) {
    const auto found = shown.find(fresh.path);
    if (found == shown.end() || fresh.ticket < found->second.ticket) return;
    Shown& now = found->second;
    if (now.ticket == 0 || *now.entries != fresh.listing.entries || now.trouble != fresh.listing.trouble) ++version;
    now.entries = std::make_shared<const std::vector<Entry>>(std::move(fresh.listing.entries));
    now.trouble = std::move(fresh.listing.trouble);
    now.ticket = fresh.ticket;
}

void Index::State::show(Update update) {
    for (const std::string& above : update.stale) {
        for (auto& [path, folder] : shown) {
            if (!is_inside(path, above)) continue;
            folder.asked = false;
            ++version;
        }
    }
    for (Fresh& fresh : update.read) store(std::move(fresh));
    platform::repaint();
    if (update.paths.size() > kMostPaths) update.paths.clear();
    if (changed) changed(update.paths);
    for (const auto& listener : listeners) listener(update.paths);
}

void Index::State::finish_first_scan() {
    complete = true;
    for (const auto& then : std::exchange(when_complete, {})) then();
}

// ── The outside ─────────────────────────────────────────────────────────────

Index::Index(std::string root, std::function<void(const Paths&)> changed) : m_state(std::make_shared<State>(tidy(root))) {
    m_state->changed = std::move(changed);
    const std::weak_ptr<State> weak = m_state;
    // The watcher's thread hands over at once: if it held the state, it could
    // be the last one to let go, and would have to wait for its own end.
    m_state->watcher = std::make_shared<Watcher>([weak](Watcher::News news) {
        platform::in_background([weak, news = std::move(news)] {
            if (const auto state = weak.lock()) state->take_in(news);
        });
    });
    m_state->scan = std::make_shared<Scan>(m_state->root, [weak](const std::string& path, const RulesPtr& above) {
        const auto state = weak.lock();
        if (!state) return Listing{};
        Fresh fresh = state->read(path, Watcher::Need::nice, above);
        for (const std::string& gone : state->catalog.put(path, fresh.listing, fresh.ticket)) {
            state->catalog.drop(gone);
            state->watcher->forget(gone);
        }
        return std::move(fresh.listing);
    });
    // The top of the tree first: that is what the person waits for.
    static_cast<void>(listing(m_state->root));
    platform::in_background([state = m_state] { state->start(); });
}

Index::~Index() {
    m_state->scan->stop();
    ++m_state->newest;
    m_state->changed = nullptr;
    m_state->listeners.clear();
    m_state->when_complete.clear();
}

const std::string& Index::root() const { return m_state->root; }

const std::vector<Entry>& Index::folder(const std::string& path) { return *listing(path); }

std::shared_ptr<const std::vector<Entry>> Index::listing(const std::string& path) {
    static const auto nothing = std::make_shared<const std::vector<Entry>>();
    State::Shown& shown = m_state->shown[path];
    if (!shown.entries) shown.entries = nothing;
    if (!std::exchange(shown.asked, true)) m_state->ask_for(path);
    return shown.entries;
}

bool Index::ready(const std::string& path) const {
    const auto found = m_state->shown.find(path);
    return found != m_state->shown.end() && found->second.ticket != 0;
}

std::string Index::trouble(const std::string& path) const {
    const auto found = m_state->shown.find(path);
    return found == m_state->shown.end() ? std::string() : found->second.trouble;
}

std::uint64_t Index::version() const { return m_state->version; }

void Index::find(const std::string& typed, int most, std::function<void(std::vector<Found>)> answer) {
    const std::uint64_t number = ++m_state->newest;
    Question asked{pasted_path(typed, m_state->root).value_or(typed), most, m_state->recent};
    const auto ask = [weak = std::weak_ptr<State>(m_state), number, question = std::move(asked), answer = std::move(answer)] {
        const auto state = weak.lock();
        if (!state || number != state->newest) return;
        platform::in_background(
            [state, number, question] {
                auto found = best_files(*state->catalog.now(), question, [&] { return number != state->newest; });
                for (Found& one : found) one.path = path_in(state->root, one.shown);
                return found;
            },
            [weak, number, answer](std::vector<Found> found) {
                const auto now = weak.lock();
                if (now && number == now->newest) answer(std::move(found));
            });
    };
    ask();
    if (!m_state->complete) m_state->when_complete.push_back(ask);
}

std::shared_ptr<const Paths> Index::State::list_files() {
    const auto folders = catalog.now();
    const std::lock_guard lock(files_mutex);
    if (auto known = files.lock(); known && files_of.lock() == folders) return known;
    auto all = std::make_shared<const Paths>(all_files(*folders, root));
    files = all;
    files_of = folders;
    return all;
}

std::shared_ptr<const Paths> Index::files() const { return m_state->list_files(); }

void Index::list_files(std::function<void(std::shared_ptr<const Paths>)> then) const {
    platform::in_background([state = m_state] { return state->list_files(); }, std::move(then));
}

void Index::also_tell(std::function<void(const Paths&)> listener) { m_state->listeners.push_back(std::move(listener)); }

void Index::when_complete(std::function<void()> then) {
    if (m_state->complete) then();
    else m_state->when_complete.push_back(std::move(then));
}

void Index::opened(const std::string& path) {
    if (!is_inside(path, m_state->root) || path == m_state->root) return;
    std::vector<std::string>& recent = m_state->recent;
    const std::string shown = from_root(path, m_state->root);
    std::erase(recent, shown);
    recent.insert(recent.begin(), shown);
    if (recent.size() > kMostRecent) recent.pop_back();
}

void Index::touched(const Paths& paths) { m_state->take_in({.moved = paths}); }

void Index::refresh() {
    // Without a watch on it the project is gone, or was a moment ago.
    if (!m_state->watcher->sees_all() || !m_state->watcher->watches(m_state->root)) m_state->take_in({.lost = true});
}

} // namespace guoi::project
