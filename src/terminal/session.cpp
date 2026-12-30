#include "terminal/session.hpp"

#include "platform/shell.hpp"
#include "platform/tasks.hpp"
#include "terminal/notes.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>
#include <utility>

namespace guoi::terminal {

namespace {

// Longest piece the window may have to wait for, some two milliseconds.
constexpr std::size_t kPiece = 2048;
constexpr double kFrame = 1.0 / 60;
constexpr double kUnwatched = 0.3; // enough for the name on its tab
// Modes a program may leave behind when it is stopped: they would turn the
// mouse and the arrow keys into strange signs.
constexpr std::string_view kTidy = "\x1b[!p\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1004l\x1b[?1006l\x1b[?2004l";

// Not a question of time: on a busy computer a shell may need long to fail.
bool failed_before_use(const End& end) { return end.code != 0 && !end.asked && end.unused; }

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

Program::Start start_of(const Session::Start& start) {
    const platform::Shell shell = platform::users_shell();
    if (!start.command.empty()) {
        // This shell reads none of the user's files, so it is told their folders.
        return {shell.path, {shell.name, "-c", start.command}, start.folder, {{"PATH", platform::program_folders()}}, start.size};
    }
    // The dash makes it a login shell, which reads all of the user's settings.
    return {shell.path, {"-" + shell.name}, start.folder, {}, start.size};
}

} // namespace

struct Session::State : std::enable_shared_from_this<Session::State> {
    State(const Start& start, Hooks with) : is_command(!start.command.empty()), hooks(std::move(with)), screen(start.size) { screen.colour = start.colour; }

    const bool is_command;
    Hooks hooks;
    std::atomic<bool> window_waits = false;
    std::atomic<bool> told = false; // the window knows that there is news
    std::atomic<bool> rang = false;
    std::atomic<bool> asked = false;
    std::atomic<bool> used = false; // something was typed or pasted
    std::atomic<bool> gone = false;
    double begun = now();

    // Only the window thread.
    bool closed = false; // the Session is gone, and this only lives until its last callback is over
    bool watched = true;
    double last_news = 0;
    int turns = 0; // how many of them are open now
    std::optional<End> end;

    std::mutex mutex; // for the screen
    Screen screen;
    std::unique_ptr<Program> program; // the last one here: its thread uses all of the above

    void begin(const Start& start);
    std::string feed(std::string_view bytes);
    void write_note(int code);
    void tell();
    void bring_news();
    void report_end(const End& how);
    void call(const std::function<void()>& hook) const {
        if (!closed && hook) hook();
    }
    [[nodiscard]] pid_t in_front() const { return program && !end ? program->in_front() : 0; }
};

void Session::State::begin(const Start& start) {
    if (is_command) (void)feed(command_note(start.command));
    const Program::Start how = start_of(start);
    program = Program::start(how, {[this](std::string_view bytes) { return feed(bytes); },
                                   [this](int code) { write_note(code); },
                                   [this] {
                                       gone = true;
                                       platform::on_window([weak = weak_from_this()] {
                                           if (const auto own = weak.lock()) own->call(own->hooks.gone);
                                       });
                                   }});
    if (program) return;
    gone = true;
    (void)feed(problem_note("This program could not be started: " + how.path));
    report_end({127, 0, false, true});
}

// On the program's thread. Gives back what the screen answers.
std::string Session::State::feed(std::string_view bytes) {
    std::string answers;
    while (!bytes.empty()) {
        const std::string_view piece = bytes.substr(0, kPiece);
        bytes.remove_prefix(piece.size());
        window_waits.wait(true); // it goes first, or it could wait for ever
        const std::lock_guard lock(mutex);
        screen.feed(piece);
        answers += screen.take_answers();
        if (screen.take_bell()) rang = true;
    }
    tell();
    return answers;
}

// On the program's thread, after its last words.
void Session::State::write_note(int code) {
    const End how{code, now() - begun, asked, !used};
    if (is_command || failed_before_use(how)) {
        bool full_screen = false;
        bool line_is_empty = false;
        {
            const std::lock_guard lock(mutex);
            full_screen = screen.full_screen();
        }
        (void)feed(std::string(full_screen ? "\x1b[?1049l" : "") + std::string(kTidy));
        {
            const std::lock_guard lock(mutex);
            line_is_empty = screen.caret().cell == 0;
        }
        (void)feed(end_note(how, line_is_empty));
    }
    report_end(how);
}

void Session::State::report_end(const End& how) {
    platform::on_window([weak = weak_from_this(), how] {
        const auto own = weak.lock();
        if (!own) return;
        own->end = how;
        own->call(own->hooks.ended);
    });
}

void Session::State::tell() {
    if (told.exchange(true)) return;
    platform::on_window([weak = weak_from_this()] {
        if (const auto own = weak.lock()) own->bring_news();
    });
}

void Session::State::bring_news() {
    const double rest = last_news + (watched ? kFrame : kUnwatched) - now();
    if (rest > 0.001) {
        return platform::after(static_cast<float>(rest), [weak = weak_from_this()] {
            if (const auto own = weak.lock()) own->bring_news();
        });
    }
    last_news = now();
    told = false; // from here on there can be newer ones
    if (rang.exchange(false)) call(hooks.bell);
    call(hooks.changed);
}

Session::Session(const Start& start, Hooks hooks) : m_state(std::make_shared<State>(start, std::move(hooks))) { m_state->begin(start); }

Session::~Session() { m_state->closed = true; }

Session::Turn::Turn(const Session& session) : m_session(session), m_screen(session.m_state->screen) {
    if (m_session.m_state->turns++ > 0) return;
    m_session.m_state->window_waits = true;
    m_session.m_state->mutex.lock();
}

Session::Turn::~Turn() {
    State& state = *m_session.m_state;
    if (--state.turns > 0) return;
    std::string answers = m_screen.take_answers();
    if (!answers.empty()) state.used = true;
    state.mutex.unlock();
    state.window_waits = false;
    state.window_waits.notify_one();
    if (state.program) state.program->write(std::move(answers));
}

std::int64_t Session::resize(Size size, std::int64_t follow) {
    const bool at_prompt = m_state->program && m_state->program->edits_its_line();
    const std::int64_t out = at_prompt ? Turn(*this)->resize_at_prompt(size, follow) : Turn(*this)->resize(size, follow);
    if (m_state->program) m_state->program->resize(size);
    return out;
}

void Session::set_watched(bool watched) {
    if (m_state->watched == watched) return;
    m_state->watched = watched;
    if (!watched || !m_state->told) return;
    m_state->last_news = 0; // nobody waits for the rest of a long pause
    platform::on_window([weak = std::weak_ptr(m_state)] {
        if (const auto own = weak.lock()) own->bring_news();
    });
}

void Session::end(Ending::Way way, double patience) {
    m_state->asked = true;
    if (m_state->program) m_state->program->end(way, patience);
}

bool Session::is_command() const { return m_state->is_command; }
bool Session::running() const { return !m_state->end; }
int Session::code() const { return m_state->end ? m_state->end->code : 0; }
double Session::seconds() const { return m_state->end ? m_state->end->seconds : now() - m_state->begun; }
bool Session::failed() const { return m_state->end && !went_well(*m_state->end); }
bool Session::never_began() const { return m_state->end && failed_before_use(*m_state->end); }
bool Session::was_stopped() const { return m_state->asked; }
bool Session::is_gone() const { return m_state->gone; }

bool Session::busy() const {
    if (m_state->is_command) return running();
    const pid_t front = m_state->in_front();
    return front != 0 && front != m_state->program->id();
}

std::string Session::program_name() const { return name_of_group(m_state->in_front()); }
std::string Session::folder() const { return m_state->program && running() ? folder_of(m_state->program->id()) : std::string(); }

} // namespace guoi::terminal
