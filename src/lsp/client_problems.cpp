// The problems of the files. Older servers tell them by themselves, newer ones
// want to be asked after each change, and some do both at once.
#include "lsp/answers.hpp"
#include "lsp/client.hpp"
#include "lsp/uri.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <iterator>

namespace guoi::lsp {

namespace {

using json::Value;

constexpr float kAfterTyping = 0.3f; // a pause in typing, not every letter
constexpr float kForProblems = 30;
constexpr float kNextTry = 2;        // a busy server says "ask again later"
constexpr int kMostTries = 5;

// The same mistake told twice: in both ways, or by rust-analyzer and then by the
// compiler it runs, each in its own words.
bool is_same(const editor::Mark& a, const editor::Mark& b) {
    if (a.range != b.range || a.level != b.level) return false;
    return a.message == b.message || (a.source != b.source && !a.code.empty() && a.code == b.code);
}

} // namespace

// ── what the server tells by itself ─────────────────────────────────────────

void Client::take_problems(const Conversation::Params& params) {
    const std::string path = path_of((*params)["uri"].as_string());
    if (path.empty()) return;
    const int turn = m_problems[path].told_turn = ++m_problem_turn;
    const Units units = m_abilities.units;
    const auto file = m_files.find(path);
    std::function<std::vector<editor::Mark>()> read;
    if (file == m_files.end()) {
        read = [params, path, units] {
            Places places(Library({}).text(path), units);
            return read_marks((*params)["diagnostics"], places, path);
        };
    } else {
        const Value& version = (*params)["version"];
        const KnownFile::Past past = file->second.past(version.is_number() ? std::optional(static_cast<int>(version.as_int())) : std::nullopt);
        read = [params, path, units, past, now = file->second.text()] {
            Places places(past.then, units);
            std::vector<editor::Mark> marks = read_marks((*params)["diagnostics"], places, path);
            for (editor::Mark& mark : marks) mark.range = moved(mark.range, past, now);
            return marks;
        };
    }
    platform::in_background(read, [weak = weak_from_this(), path, turn](std::vector<editor::Mark> marks) {
        const auto self = weak.lock();
        if (!self) return;
        const auto problems = self->m_problems.find(path);
        if (problems == self->m_problems.end() || problems->second.told_turn != turn) return; // a newer list is on its way
        problems->second.told = std::move(marks);
        self->show_problems(path);
    });
}

void Client::show_problems(const std::string& path) {
    const Problems& problems = m_problems[path];
    // An answer is there while one types, a compiler speaks only after saving:
    // the words of the answer stay.
    std::vector<editor::Mark> all = problems.asked;
    std::copy_if(problems.told.begin(), problems.told.end(), std::back_inserter(all), [&problems](const editor::Mark& mark) {
        return std::none_of(problems.asked.begin(), problems.asked.end(), [&mark](const editor::Mark& other) { return is_same(mark, other); });
    });
    m_hooks.problems(path, std::move(all));
}

void Client::forget_problems() {
    ++m_problem_round;
    m_unasked.clear();
    for (const auto& [path, problems] : std::exchange(m_problems, {})) m_hooks.problems(path, {});
}

// ── what it answers when asked ──────────────────────────────────────────────

// `first` is the file somebody works on now. The others change with it when
// they use what is written there.
void Client::ask_for_problems_soon(const std::string& first, bool all) {
    if (m_state != State::ready || !m_abilities.problems_on_request) return;
    if (all || m_abilities.problems_between_files) {
        m_unasked.clear();
        for (const auto& [path, file] : m_files) m_unasked.push_back(path);
    }
    std::erase(m_unasked, first);
    if (!first.empty()) m_unasked.push_back(first); // the last one is asked first
    m_problem_tries = 0;
    ask_for_problems_after(kAfterTyping);
}

void Client::ask_for_problems_after(float seconds) {
    platform::after(seconds, [weak = weak_from_this(), round = ++m_problem_round] {
        const auto self = weak.lock();
        if (self && self->m_problem_round == round) self->ask_for_problems();
    });
}

// One file after the other, so that a slow server is never buried in questions.
void Client::ask_for_problems() {
    while (!m_unasked.empty() && !m_files.contains(m_unasked.back())) m_unasked.pop_back();
    if (m_unasked.empty() || m_state != State::ready) return;
    const std::string path = m_unasked.back();
    m_unasked.pop_back();
    const KnownFile& file = m_files.at(path);
    Value params = about(path);
    if (!m_abilities.problems_name.empty()) params.set("identifier", m_abilities.problems_name);
    const auto read = [path, places = Places(file.text(), m_abilities.units)](const Conversation::Params& answer) mutable { return read_marks((*answer)["items"], places, path); };
    ask("textDocument/diagnostic", std::move(params), kForProblems, read,
        [weak = weak_from_this(), path, version = file.version(), round = m_problem_round](std::optional<std::vector<editor::Mark>> marks) {
            const auto self = weak.lock();
            if (!self) return;
            if (marks) self->answered_problems(path, version, std::move(*marks));
            if (self->m_problem_round != round) return; // somebody typed: it starts over soon
            if (marks) return self->ask_for_problems();
            if (++self->m_problem_tries > kMostTries) return;
            self->m_unasked.push_back(path);
            self->ask_for_problems_after(kNextTry);
        });
}

void Client::answered_problems(const std::string& path, int version, std::vector<editor::Mark> marks) {
    const auto file = m_files.find(path);
    Problems& problems = m_problems[path];
    if (file == m_files.end() || version < problems.asked_version) return;
    problems.asked_version = version;
    const KnownFile::Past past = file->second.past(version);
    for (editor::Mark& mark : marks) mark.range = moved(mark.range, past, file->second.text());
    problems.asked = std::move(marks);
    show_problems(path);
}

} // namespace guoi::lsp
