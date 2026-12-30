#include "git/repository.hpp"

#include "git/changes_draft.hpp"
#include "git/own_programs.hpp"
#include "git/plain_words.hpp"
#include "git/program_question.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <chrono>
#include <deque>
#include <optional>
#include <unordered_map>
#include <utility>

namespace guoi::git {

namespace {

// Many repositories can have news at the same moment. Only a few are read at a
// time, so helper threads stay free for what somebody is waiting for.
class Turns {
public:
    void take(std::function<void()> task) {
        if (m_free == 0) return m_waiting.push_back(std::move(task));
        --m_free;
        task();
    }
    void give_back() {
        if (m_waiting.empty()) {
            ++m_free;
            return;
        }
        const std::function<void()> next = std::move(m_waiting.front());
        m_waiting.pop_front();
        next();
    }

private:
    int m_free = 3;
    std::deque<std::function<void()>> m_waiting;
};

Turns& reading_turns() {
    static Turns turns;
    return turns;
}

struct Read {
    Status status;
    float seconds = 0;
};

Read read_with_clock(const std::string& root) {
    const auto start = std::chrono::steady_clock::now();
    Read out{.status = read_status(root)};
    out.seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
    return out;
}

// A build can change files for minutes. The longer Git needs to look, the
// longer we leave it alone after.
float pause_after(float seconds) { return std::clamp(4 * seconds, 0.2f, 3.0f); }

struct Job {
    std::string words;             // what it does, for the screen
    std::string action;            // what somebody pressed; empty when Git starts no program for it
    std::function<Outcome()> step; // on a helper thread
    Repository::Answer answer;
};

struct Done {
    Outcome outcome;
    Status status;
    OwnPrograms asks; // when there are any, nothing was done yet
};

// Looks each time: the settings can change while the folder is open.
Done run(const std::string& root, const std::function<Outcome()>& step, bool asks_first) {
    std::string reason = reason_to_stay_out(root);
    if (!reason.empty()) return {.outcome = {false, std::move(reason)}, .status = read_status(root), .asks = {}};
    OwnPrograms found = asks_first ? own_programs(root) : OwnPrograms{};
    if (found.any()) return {.outcome = {}, .status = {}, .asks = std::move(found)};
    Outcome outcome = step();
    return {.outcome = std::move(outcome), .status = read_status(root), .asks = {}};
}

} // namespace

struct Repository::State : std::enable_shared_from_this<Repository::State> {
    std::string root;
    std::function<void()> changed;
    Status status;
    std::unordered_map<std::string_view, const FileChange*> by_path; // points into status.files
    bool reading = false;
    bool pausing = false;
    bool again = false; // something happened since the last look
    int round = 0;      // goes up with each command: what was read before it is old
    bool at_work = false;
    std::string doing;  // while at_work
    std::deque<Job> jobs;
    bool said_yes = false; // to the programs of this folder, since it was opened

    void tell_window() const {
        if (changed) changed();
    }

    bool take(Status fresh) {
        if (!fresh.problem.empty()) {
            // The last list stays. An empty one would say that everything is saved.
            Status kept = status;
            kept.known = !kept.files.empty();
            kept.problem = std::move(fresh.problem);
            fresh = std::move(kept);
        }
        if (fresh == status) return false;
        status = std::move(fresh);
        by_path.clear();
        for (const FileChange& change : status.files) by_path.emplace(change.path, &change);
        return true;
    }

    void refresh() {
        again = true;
        if (reading || pausing || at_work) return;
        reading = true;
        reading_turns().take([self = shared_from_this()] {
            self->again = false;
            platform::in_background([root = self->root] { return read_with_clock(root); },
                                    [self, round = self->round](Read read) {
                                        reading_turns().give_back();
                                        self->finish_reading(std::move(read), round);
                                    });
        });
    }

    void finish_reading(Read read, int started_in) {
        reading = false;
        if (started_in == round && take(std::move(read.status))) tell_window();
        pausing = true;
        platform::after(pause_after(read.seconds), [self = shared_from_this()] {
            self->pausing = false;
            if (self->again) self->refresh();
        });
    }

    void add_job(Job job) {
        jobs.push_back(std::move(job));
        next_job();
    }

    void next_job() {
        if (at_work || jobs.empty()) return;
        at_work = true;
        ++round;
        Job job = std::move(jobs.front());
        jobs.pop_front();
        doing = job.words;
        tell_window();
        auto work = [root = root, step = job.step, asks_first = !said_yes && !job.action.empty()] { return run(root, step, asks_first); };
        // The answer comes even when the folder was closed meanwhile: somebody
        // pressed a button and wants to know.
        platform::in_background(std::move(work), [self = shared_from_this(), job = std::move(job)](Done done) {
            self->at_work = false;
            self->doing.clear();
            if (done.asks.any()) self->ask_first(job, done.asks);
            else self->finish_job(job, std::move(done));
            self->next_job();
            if (self->again) self->refresh();
        });
    }

    void finish_job(const Job& job, Done done) {
        take(std::move(done.status));
        tell_window();
        if (job.answer) job.answer(std::move(done.outcome));
    }

    // What waits behind this command waits for the same yes. Without one all of it is
    // forgotten: whoever said "Not now" expects nothing to happen later.
    void ask_first(const Job& job, const OwnPrograms& found) {
        std::deque<Job> held = std::exchange(jobs, {});
        held.push_front(job);
        tell_window(); // it does not work now
        const std::string name = root.substr(root.find_last_of('/') + 1);
        ask_about_programs(name, found, job.action, [self = shared_from_this(), held = std::move(held)] { self->go_on(held); });
    }

    // The yes counts at once, and even when it cannot be written down: somebody did
    // say it. Then the next window asks again.
    void go_on(const std::deque<Job>& held) {
        said_yes = true;
        platform::in_background([root = root] { return trust_programs(root); }, [self = shared_from_this()](const platform::Result<platform::Done>& kept) {
            if (!kept) say_yes_is_not_kept(kept.reason());
            self->tell_window(); // smart help waits for the same yes, and looks when the window is drawn
        });
        jobs.insert(jobs.begin(), held.begin(), held.end());
        next_job();
    }
};

Repository::Repository(std::string root, std::function<void()> changed) : m_state(std::make_shared<State>()) {
    while (root.size() > 1 && root.ends_with('/')) root.pop_back();
    m_state->root = std::move(root);
    m_state->changed = std::move(changed);
}

// Commands that wait still run to their end: they were asked for.
Repository::~Repository() { m_state->changed = nullptr; }

const std::string& Repository::root() const { return m_state->root; }
std::string Repository::name() const { return m_state->root.substr(m_state->root.find_last_of('/') + 1); }
const Status& Repository::status() const { return m_state->status; }
void Repository::refresh() { m_state->refresh(); }
bool Repository::working() const { return m_state->at_work || !m_state->jobs.empty(); }
std::string Repository::doing() const { return m_state->doing; }

const FileChange* Repository::change_of(const std::string& path) const {
    const auto found = m_state->by_path.find(path);
    return found == m_state->by_path.end() ? nullptr : found->second;
}

void Repository::versions(const std::string& path, std::function<void(Versions)> answer) {
    std::optional<FileChange> change;
    if (const FileChange* found = change_of(path)) change = *found;
    platform::in_background([root = m_state->root, path, change = std::move(change)] { return read_versions(root, change ? &*change : nullptr, path); }, std::move(answer));
}

void Repository::commit(const std::string& message, const std::vector<std::string>& paths, Answer answer) {
    m_state->add_job({"Saving", words_for_commit(m_state->status.busy), [root = m_state->root, message, paths] { return commit_files(root, message, paths); }, std::move(answer)});
}

void Repository::undo_changes(const std::string& path, Answer answer) {
    const FileChange* change = change_of(path);
    m_state->add_job({"Undoing", words_for_undo(change ? change->what : What::changed), [root = m_state->root, path] { return undo_file(root, path); }, std::move(answer)});
}

void Repository::set_author(const std::string& name, const std::string& email, Answer answer) {
    m_state->add_job({"Saving", {}, [root = m_state->root, name, email] { return write_author(root, name, email); }, std::move(answer)});
}

void Repository::branches(std::function<void(std::vector<std::string>)> answer) {
    all_branches([answer = std::move(answer)](std::vector<Branch> all) {
        std::vector<std::string> names;
        for (Branch& branch : all) names.push_back(std::move(branch.name));
        answer(std::move(names));
    });
}

void Repository::all_branches(std::function<void(std::vector<Branch>)> answer) {
    platform::in_background([root = m_state->root] { return list_branches(root); }, std::move(answer));
}

void Repository::switch_to(const std::string& branch, Answer answer) {
    m_state->add_job({"Going to the branch", "Go to the branch", [root = m_state->root, branch] { return switch_branch(root, branch); }, std::move(answer)});
}

void Repository::create_branch(const std::string& name, Answer answer) {
    m_state->add_job({"Making the branch", "Make branch", [root = m_state->root, name] { return make_branch(root, name); }, std::move(answer)});
}

void Repository::push(Answer answer) {
    m_state->add_job({"Pushing", "Push", [root = m_state->root] { return push_branch(root); }, std::move(answer)});
}

void Repository::push_as_new(Answer answer) {
    m_state->add_job({"Pushing", "Push as new branch", [root = m_state->root] { return push_as_new_branch(root); }, std::move(answer)});
}

void Repository::pull(Answer answer) {
    m_state->add_job({"Getting new commits", "Get new commits", [root = m_state->root] { return pull_branch(root); }, std::move(answer)});
}

void Repository::finish(Answer answer) {
    m_state->add_job({"Finishing", words_for_commit(m_state->status.busy), [root = m_state->root] { return finish_started(root); }, std::move(answer)});
}

void Repository::give_up(Answer answer) {
    m_state->add_job({"Going back", "Give up", [root = m_state->root] { return give_up_started(root); }, std::move(answer)});
}

} // namespace guoi::git
