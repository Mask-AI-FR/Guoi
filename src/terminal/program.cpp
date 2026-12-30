#include "terminal/program.hpp"

#include "platform/pidfd.hpp"
#include "platform/process.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <thread>

namespace guoi::terminal {

namespace {

constexpr int kStepWhileEnding = 50; // milliseconds
// After the program itself has ended: something it left behind may write for ever.
constexpr std::size_t kLastWords = 1u << 20;
// Answers of the screen that wait to be read. A program that asks for ever and
// never reads would fill the memory. One that reads never has this many.
constexpr std::size_t kMostAnswers = 1u << 16;

struct Handle {
    int number = -1;
    Handle() = default;
    explicit Handle(int from) : number(from) {}
    ~Handle() { close(); }
    Handle(Handle&& other) noexcept : number(std::exchange(other.number, -1)) {}
    Handle& operator=(Handle&& other) noexcept {
        if (this != &other) {
            close();
            number = std::exchange(other.number, -1);
        }
        return *this;
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    void close() {
        if (number >= 0) ::close(number);
        number = -1;
    }
};

// What other terminals say about themselves, and what belongs to one window:
// a program in here would believe it.
bool is_about_another_terminal(std::string_view name) {
    static constexpr std::string_view kNames[] = {"TERMINFO", "TERM_PROGRAM_VERSION", "VTE_VERSION", "TMUX", "TMUX_PANE", "STY", "WINDOW",
        "WINDOWID", "COLUMNS", "LINES", "SHLVL", "OLDPWD", "INSIDE_EMACS", "COLORFGBG", "TILIX_ID", "XDG_ACTIVATION_TOKEN", "DESKTOP_STARTUP_ID"};
    static constexpr std::string_view kBeginnings[] = {"KONSOLE_", "KITTY_", "ALACRITTY_", "WEZTERM_", "GNOME_TERMINAL_", "GHOSTTY_", "VSCODE_",
        "ZED_", "GUOI_", "BAMBOO_"};
    return std::find(std::begin(kNames), std::end(kNames), name) != std::end(kNames) ||
           std::any_of(std::begin(kBeginnings), std::end(kBeginnings), [name](std::string_view begin) { return name.starts_with(begin); });
}

std::vector<std::string> environment_of(const Program::Start& start) {
    std::vector<std::pair<std::string, std::string>> own = {
        {"TERM", "xterm-256color"}, {"COLORTERM", "truecolor"}, {"TERM_PROGRAM", "guoi"}, {"PWD", start.folder}};
    own.insert(own.end(), start.environment.begin(), start.environment.end());
    std::vector<std::string> out;
    for (const std::string& text : platform::environment()) {
        const std::string_view name = std::string_view(text).substr(0, text.find('='));
        const bool replaced = std::any_of(own.begin(), own.end(), [name](const auto& pair) { return pair.first == name; });
        if (!replaced && !is_about_another_terminal(name)) out.push_back(text);
    }
    for (const auto& [name, value] : own) out.push_back(name + "=" + value);
    return out;
}

std::vector<char*> pointers(std::vector<std::string>& texts) {
    std::vector<char*> out;
    out.reserve(texts.size() + 1);
    for (std::string& text : texts) out.push_back(text.data());
    out.push_back(nullptr);
    return out;
}

void set_size(int terminal, Size size) {
    winsize out{};
    out.ws_col = static_cast<unsigned short>(std::clamp(size.columns, 1, 9999));
    out.ws_row = static_cast<unsigned short>(std::clamp(size.rows, 1, 9999));
    ::ioctl(terminal, TIOCSWINSZ, &out); // the kernel tells the program
}

// Our side of a new terminal, and the name of the other one.
std::pair<Handle, std::string> open_terminal(Size size) {
    Handle ours(::posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC));
    std::array<char, 64> name{};
    if (ours.number < 0 || ::grantpt(ours.number) != 0 || ::unlockpt(ours.number) != 0 ||
        ::ptsname_r(ours.number, name.data(), name.size()) != 0) {
        return {};
    }
    termios modes{};
    if (::tcgetattr(ours.number, &modes) == 0) {
        modes.c_iflag |= IUTF8; // so that Backspace takes a whole "é" away
        // Ctrl+S would stop the output until Ctrl+Q. In an editor it is a
        // habit, and a terminal that says nothing any more looks broken.
        modes.c_iflag &= ~static_cast<tcflag_t>(IXON);
        ::tcsetattr(ours.number, TCSANOW, &modes);
    }
    set_size(ours.number, size);
    ::fcntl(ours.number, F_SETFL, O_NONBLOCK);
    return {std::move(ours), name.data()};
}

// The number of the new program, or -1.
pid_t launch(const Program::Start& start, const std::string& terminal) {
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attributes;
    posix_spawn_file_actions_init(&actions);
    posix_spawnattr_init(&attributes);
    // The first terminal that a new session opens becomes its own.
    posix_spawn_file_actions_addopen(&actions, 0, terminal.c_str(), O_RDWR, 0);
    posix_spawn_file_actions_adddup2(&actions, 0, 1);
    posix_spawn_file_actions_adddup2(&actions, 0, 2);
    posix_spawn_file_actions_addclosefrom_np(&actions, 3);
    if (!start.folder.empty()) posix_spawn_file_actions_addchdir_np(&actions, start.folder.c_str());
    sigset_t none;
    sigset_t all;
    sigemptyset(&none);
    sigfillset(&all);
    posix_spawnattr_setsigmask(&attributes, &none);
    posix_spawnattr_setsigdefault(&attributes, &all);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
    std::vector<std::string> words = start.words;
    std::vector<std::string> environment = environment_of(start);
    pid_t id = -1;
    const int failed = ::posix_spawn(&id, start.path.c_str(), &actions, &attributes, pointers(words).data(), pointers(environment).data());
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    return failed == 0 ? id : -1;
}

std::string home_folder() {
    const char* home = std::getenv("HOME");
    return home && *home ? home : "/";
}

} // namespace

struct Program::State {
    pid_t id = -1;
    Handle terminal;
    Handle exit; // readable when the program itself has ended
    Handle wake_out;
    Handle wake_in;
    Listener listener;

    std::mutex mutex; // for the three below
    std::string to_write;
    std::optional<Ending> asked_end;
    bool leave = false;

    // Only the thread of the program uses these.
    std::string writing;
    std::size_t answered = 0; // bytes of answers since `writing` was empty
    std::optional<Ending> ending;
    bool silent = false; // nobody can write to the terminal any more
    bool ended = false;
    bool reaped = false; // its number may mean another program from now on
    std::thread thread;

    void wake() {
        const char byte = 0;
        (void)!::write(wake_out.number, &byte, 1); // full means it will wake up anyway
    }
    struct News {
        bool orders = false;
        bool can_write = false;
        bool words = false;
        bool end = false;
    };
    void run();
    std::optional<News> wait_for_news();
    bool take_orders();
    bool read_some(std::string& buffer);
    void write_some();
    void see_end(std::string& buffer);
    void finish_ending(std::string& buffer);
    void end_what_is_left();
    void reap();
};

void Program::State::run() {
    std::string buffer(16384, '\0');
    while (const std::optional<News> news = wait_for_news()) {
        if (news->orders && !take_orders()) break;
        if (news->can_write) write_some();
        if (news->words) silent = !read_some(buffer);
        if (news->end) see_end(buffer);
        if (ending && (reaped || !ending->step())) finish_ending(buffer);
    }
    end_what_is_left();
}

// Nothing when waiting itself fails: better no terminal than a thread that turns for ever.
std::optional<Program::State::News> Program::State::wait_for_news() {
    std::array<pollfd, 3> waits{{{wake_in.number, POLLIN, 0},
                                 {silent ? -1 : terminal.number, static_cast<short>(writing.empty() ? POLLIN : POLLIN | POLLOUT), 0},
                                 {ended ? -1 : exit.number, POLLIN, 0}}};
    if (::poll(waits.data(), waits.size(), ending ? kStepWhileEnding : -1) < 0 && errno != EINTR) return std::nullopt;
    return News{waits[0].revents != 0, (waits[1].revents & POLLOUT) != 0, (waits[1].revents & (POLLIN | POLLHUP | POLLERR)) != 0, waits[2].revents != 0};
}

// False when it is time to go.
bool Program::State::take_orders() {
    std::array<char, 64> bytes;
    while (::read(wake_in.number, bytes.data(), bytes.size()) > 0) {}
    const std::lock_guard lock(mutex);
    writing += std::exchange(to_write, {});
    if (asked_end) ending = std::exchange(asked_end, std::nullopt);
    return !leave;
}

// False when nobody can write to the terminal any more.
bool Program::State::read_some(std::string& buffer) {
    const ssize_t got = ::read(terminal.number, buffer.data(), buffer.size());
    if (got > 0) {
        const std::string answers = listener.output(std::string_view(buffer.data(), static_cast<std::size_t>(got)));
        if (writing.empty()) answered = 0;
        answered += answers.size();
        // Only answers are dropped, never what somebody typed.
        if (answered <= kMostAnswers) writing += answers;
    }
    return got > 0 || (got < 0 && (errno == EAGAIN || errno == EINTR));
}

void Program::State::write_some() {
    const ssize_t written = ::write(terminal.number, writing.data(), writing.size());
    if (written > 0) writing.erase(0, static_cast<std::size_t>(written));
    else if (errno != EAGAIN && errno != EINTR) writing.clear(); // nobody will read it
}

void Program::State::see_end(std::string& buffer) {
    siginfo_t end{};
    // Its number stays taken until reap(): it still names the terminal's other programs.
    if (::waitid(P_PIDFD, static_cast<id_t>(exit.number), &end, WEXITED | WNOHANG | WNOWAIT) != 0 || end.si_pid == 0) return;
    ended = true;
    for (std::size_t seen = 0; seen < kLastWords;) {
        const ssize_t got = ::read(terminal.number, buffer.data(), buffer.size());
        if (got <= 0) break;
        (void)listener.output(std::string_view(buffer.data(), static_cast<std::size_t>(got))); // nobody is left to read an answer
        seen += static_cast<std::size_t>(got);
    }
    if (in_terminal_of(id).empty()) reap();
    listener.ended(end.si_code == CLD_EXITED ? end.si_status : 128 + end.si_status);
}

void Program::State::finish_ending(std::string& buffer) {
    ending.reset();
    if (!ended) see_end(buffer);
    if (ended) reap(); // others may have been there when it ended
    if (listener.gone) listener.gone();
}

// Whoever destroys a Program has asked before, or has no time to.
void Program::State::end_what_is_left() {
    for (Ending now(id, Ending::Way::hang_up, 0); !reaped && now.step();) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    reap();
}

void Program::State::reap() {
    if (reaped) return;
    int status = 0;
    while (::waitpid(id, &status, 0) < 0 && errno == EINTR) {}
    reaped = true;
}

std::unique_ptr<Program> Program::start(const Start& start, Listener listener) {
    auto state = std::make_unique<State>();
    state->listener = std::move(listener);
    std::array<int, 2> ends{};
    if (::pipe2(ends.data(), O_CLOEXEC | O_NONBLOCK) != 0) return nullptr;
    state->wake_in = Handle(ends[0]);
    state->wake_out = Handle(ends[1]);
    auto [terminal, name] = open_terminal(start.size);
    if (terminal.number < 0) return nullptr;
    state->terminal = std::move(terminal);
    state->id = launch(start, name);
    if (state->id < 0) { // most likely the folder is gone: at home then, better than nothing
        Start again = start;
        again.folder = home_folder();
        state->id = launch(again, name);
    }
    if (state->id < 0) return nullptr;
    state->exit = Handle(::pidfd_open(state->id, 0));
    state->thread = std::thread([own = state.get()] { own->run(); });
    return std::unique_ptr<Program>(new Program(std::move(state)));
}

Program::Program(std::unique_ptr<State> state) : m_state(std::move(state)) {}

Program::~Program() {
    {
        const std::lock_guard lock(m_state->mutex);
        m_state->leave = true;
    }
    m_state->wake();
    m_state->thread.join();
}

void Program::write(std::string bytes) {
    if (bytes.empty()) return;
    {
        const std::lock_guard lock(m_state->mutex);
        m_state->to_write += bytes;
    }
    m_state->wake();
}

void Program::resize(Size size) { set_size(m_state->terminal.number, size); }

void Program::end(Ending::Way way, double patience) {
    {
        const std::lock_guard lock(m_state->mutex);
        m_state->asked_end.emplace(m_state->id, way, patience);
    }
    m_state->wake();
}

pid_t Program::id() const { return m_state->id; }

pid_t Program::in_front() const { return std::max<pid_t>(::tcgetpgrp(m_state->terminal.number), 0); }

bool Program::edits_its_line() const {
    termios settings{};
    // No answer counts as no: long lines are then treated as those of any program.
    return ::tcgetattr(m_state->terminal.number, &settings) == 0 && !(settings.c_lflag & ICANON);
}

} // namespace guoi::terminal
