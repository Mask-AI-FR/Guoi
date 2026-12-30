#include "git/repositories.hpp"

#include "git/find_repositories.hpp"
#include "git/work.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <set>

namespace guoi::git {

struct Repositories::State : std::enable_shared_from_this<Repositories::State> {
    std::string folder;
    std::function<void()> changed;
    std::vector<std::shared_ptr<Repository>> all;
    std::string own;    // the folder's own repository, or the one it lies in
    std::string chosen; // by somebody, or by us once every one was read
    bool looked = false;
    bool looking = false;
    bool look_again = false;

    [[nodiscard]] std::shared_ptr<Repository> at(const std::string& root) const {
        const auto found = std::find_if(all.begin(), all.end(), [&root](const auto& one) { return one->root() == root; });
        return found == all.end() ? nullptr : *found;
    }

    // What to show while nobody chose: the folder's own, else one with changes.
    [[nodiscard]] std::shared_ptr<Repository> pick() const {
        if (const auto mine = at(own)) return mine;
        const auto busy = std::find_if(all.begin(), all.end(), [](const auto& one) { return !one->status().files.empty(); });
        if (busy != all.end()) return *busy;
        return all.empty() ? nullptr : all.front();
    }

    void news() {
        // One that Git cannot read has answered too: more will not come.
        const bool all_answered = std::all_of(all.begin(), all.end(), [](const auto& one) { return one->status().known || !one->status().problem.empty(); });
        // From now on it stays: after a commit the view must not jump away.
        if (chosen.empty() && looked && all_answered && !all.empty()) chosen = pick()->root();
        if (changed) changed();
    }

    void take(Found found) {
        looked = true;
        own = std::move(found.own);
        std::vector<std::shared_ptr<Repository>> fresh;
        std::vector<std::shared_ptr<Repository>> unread;
        for (const std::string& root : found.roots) {
            auto one = at(root);
            if (!one) {
                one = std::make_shared<Repository>(root, [weak = weak_from_this()] {
                    if (const auto self = weak.lock()) self->news();
                });
                unread.push_back(one);
            }
            fresh.push_back(std::move(one));
        }
        all = std::move(fresh);
        if (!at(chosen)) chosen.clear();
        for (const auto& one : unread) one->refresh();
        news();
    }

    void look_for_them() {
        if (looking) {
            look_again = true;
            return;
        }
        looking = true;
        look_again = false;
        platform::in_background([folder = folder] { return find_repositories(folder); }, [weak = weak_from_this()](Found found) {
            const auto self = weak.lock();
            if (!self) return;
            self->looking = false;
            self->take(std::move(found));
            if (self->look_again) self->look_for_them();
        });
    }

    void refresh_all() {
        const auto first = chosen.empty() ? pick() : at(chosen);
        if (first) first->refresh();
        for (const auto& one : all) {
            if (one != first) one->refresh();
        }
    }
};

Repositories::Repositories(std::string folder, std::function<void()> changed) : m_state(std::make_shared<State>()) {
    while (folder.size() > 1 && folder.ends_with('/')) folder.pop_back();
    m_state->folder = std::move(folder);
    m_state->changed = std::move(changed);
    m_state->look_for_them();
}

Repositories::~Repositories() { m_state->changed = nullptr; }

const std::vector<std::shared_ptr<Repository>>& Repositories::all() const { return m_state->all; }
bool Repositories::looked() const { return m_state->looked; }

std::shared_ptr<Repository> Repositories::of(const std::string& path) const {
    std::shared_ptr<Repository> nearest;
    for (const auto& one : m_state->all) {
        const std::string& root = one->root();
        const bool holds = path.size() > root.size() && path.starts_with(root) && (root == "/" || path[root.size()] == '/');
        if (holds && (!nearest || root.size() > nearest->root().size())) nearest = one;
    }
    // A folder with a repository of its own counts as a file of the one around it.
    return nearest ? nearest : m_state->at(path);
}

std::shared_ptr<Repository> Repositories::current() const { return m_state->chosen.empty() ? m_state->pick() : m_state->at(m_state->chosen); }

void Repositories::choose(const std::string& root) {
    if (root == m_state->chosen || !m_state->at(root)) return;
    m_state->chosen = root;
    m_state->news();
}

void Repositories::refresh(const std::vector<std::string>& paths) {
    if (paths.empty()) {
        m_state->refresh_all();
        m_state->look_for_them();
        return;
    }
    std::set<std::shared_ptr<Repository>> touched;
    bool unknown = false;
    for (const std::string& path : paths) {
        const auto one = of(path);
        if (one) touched.insert(one);
        unknown = unknown || !one;
    }
    for (const auto& one : touched) one->refresh();
    // Something outside of all of them: maybe a new one, just made or fetched.
    if (unknown) m_state->look_for_them();
}

const FileChange* Repositories::change_of(const std::string& path) const {
    const auto one = of(path);
    return one ? one->change_of(path) : nullptr;
}

int Repositories::changed_files() const {
    int out = 0;
    for (const auto& one : m_state->all) out += static_cast<int>(one->status().files.size());
    return out;
}

void Repositories::create(Repository::Answer answer) {
    auto work = [folder = m_state->folder] {
        Outcome outcome = make_repository(folder);
        return std::pair{std::move(outcome), find_repositories(folder)};
    };
    platform::in_background(std::move(work), [weak = std::weak_ptr(m_state), answer = std::move(answer)](std::pair<Outcome, Found> result) {
        if (const auto state = weak.lock()) state->take(std::move(result.second));
        answer(std::move(result.first));
    });
}

} // namespace guoi::git
