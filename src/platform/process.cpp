#include "platform/process.hpp"

#include "platform/pidfd.hpp"
#include "platform/shell.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <optional>
#include <thread>

extern char** environ;

namespace guoi::platform {

namespace {

using Clock = std::chrono::steady_clock;

struct Pipe {
    int read = -1;
    int write = -1;
    Pipe() {
        std::array<int, 2> ends{};
        if (::pipe2(ends.data(), O_CLOEXEC) == 0) {
            read = ends[0];
            write = ends[1];
        }
    }
    ~Pipe() {
        close_read();
        close_write();
    }
    Pipe(const Pipe&) = delete;
    Pipe& operator=(const Pipe&) = delete;
    void close_read() { close(read); }
    void close_write() { close(write); }
    static void close(int& end) {
        if (end >= 0) ::close(end);
        end = -1;
    }
};

struct Child {
    pid_t id = -1;
    int exit = -1; // becomes readable when the program itself ends
    Pipe input;
    Pipe output;
    Pipe errors;
    Child() = default;
    ~Child() { Pipe::close(exit); }
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;
};

// Written before there is a second thread, and only read after that.
std::optional<std::vector<std::string>> g_kept_environment;

std::vector<std::string> environment_now() {
    std::vector<std::string> out;
    for (char** entry = environ; *entry; ++entry) out.emplace_back(*entry);
    return out;
}

// The folders of PATH that programs may come from. An empty or relative one
// means the folder somebody works in: a project, maybe of a stranger.
std::vector<std::string> safe_folders() {
    std::vector<std::string> out;
    const std::string folders = program_folders();
    for (std::string_view rest = folders; !rest.empty();) {
        const std::size_t end = std::min(rest.find(':'), rest.size());
        if (rest.front() == '/') out.emplace_back(rest.substr(0, end));
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    // An empty PATH would mean the folder of the project again.
    if (out.empty()) out = {"/usr/local/bin", "/usr/bin", "/bin"};
    return out;
}

// For what a program starts itself: Git looks for git-lfs there, and a
// language server for node.
std::string safe_path() {
    std::string out;
    for (const std::string& folder : safe_folders()) out += (out.empty() ? "PATH=" : ":") + folder;
    return out;
}

std::vector<std::string> environment_of(const Command& command) {
    std::vector<std::string> out;
    for (const std::string& text : environment()) {
        const std::string_view name = std::string_view(text).substr(0, text.find('='));
        const bool replaced = std::any_of(command.environment.begin(), command.environment.end(),
                                          [name](const auto& pair) { return pair.first == name; });
        const bool hidden = std::find(command.hidden.begin(), command.hidden.end(), name) != command.hidden.end();
        if (replaced || hidden) continue;
        out.push_back(name == "PATH" ? safe_path() : text);
    }
    for (const auto& [name, value] : command.environment) out.push_back(name + "=" + value);
    return out;
}

std::vector<char*> pointers(std::vector<std::string>& texts) {
    std::vector<char*> out;
    out.reserve(texts.size() + 1);
    for (std::string& text : texts) out.push_back(text.data());
    out.push_back(nullptr);
    return out;
}

// Refused when we step back further ourselves; the program then does it too.
// Any other failure is no harm: it only runs as fast as everything else.
void step_back(pid_t program, int nice) {
    ::setpriority(PRIO_PROCESS, static_cast<id_t>(program), nice);
    // Many kernels share the processors between the sessions first. There only
    // the number of the session counts, and this program has one of its own.
    std::ofstream("/proc/" + std::to_string(program) + "/autogroup") << nice;
}

// Starts the program in a session of its own. Stopping it then also stops what
// it started, and it can not ask for a password in the terminal that Guoi was
// started from: nobody would see that, and it would wait for ever.
bool launch(const Command& command, Child& child) {
    if (command.words.empty() || child.errors.write < 0 || child.output.write < 0 || child.input.read < 0) return false;
    const std::string program = find_program(command.words.front());
    if (program.empty()) return false;
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attributes;
    posix_spawn_file_actions_init(&actions);
    posix_spawnattr_init(&attributes);
    posix_spawn_file_actions_adddup2(&actions, child.input.read, 0);
    posix_spawn_file_actions_adddup2(&actions, child.output.write, 1);
    posix_spawn_file_actions_adddup2(&actions, child.errors.write, 2);
    if (!command.folder.empty()) posix_spawn_file_actions_addchdir_np(&actions, command.folder.c_str());
    sigset_t none;
    sigset_t usual;
    sigemptyset(&none);
    sigemptyset(&usual);
    sigaddset(&usual, SIGPIPE); // ours is ignored; the program expects the default
    posix_spawnattr_setsigmask(&attributes, &none);
    posix_spawnattr_setsigdefault(&attributes, &usual);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
    std::vector<std::string> words = command.words;
    std::vector<std::string> environment = environment_of(command);
    const int failed = ::posix_spawn(&child.id, program.c_str(), &actions, &attributes, pointers(words).data(),
                                     pointers(environment).data());
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    if (failed != 0) return false;
    if (command.nice > 0) step_back(child.id, command.nice);
    child.input.close_read();
    child.output.close_write();
    child.errors.close_write();
    for (const int end : {child.input.write, child.output.read, child.errors.read}) ::fcntl(end, F_SETFL, O_NONBLOCK);
    child.exit = ::pidfd_open(child.id, 0);
    return true;
}

int exit_code(int status) {
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return WIFSIGNALED(status) ? 128 + WTERMSIG(status) : -1;
}

int wait_for(pid_t id) {
    int status = 0;
    while (::waitpid(id, &status, 0) < 0 && errno == EINTR) {}
    return exit_code(status);
}

// Asks the whole group to end, then insists.
int stop(pid_t id) {
    ::kill(-id, SIGTERM);
    for (int i = 0; i < 20; ++i) {
        int status = 0;
        if (::waitpid(id, &status, WNOHANG) == id) {
            ::kill(-id, SIGKILL); // what it started may still run
            return exit_code(status);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ::kill(-id, SIGKILL);
    return wait_for(id);
}

// Reads what is there now. False at the end of the stream.
template <class Take>
bool drain(int handle, Take&& take) {
    std::array<char, 65536> buffer;
    while (true) {
        const ssize_t got = ::read(handle, buffer.data(), buffer.size());
        if (got == 0) return false;
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) return errno == EAGAIN;
        take(std::string_view(buffer.data(), static_cast<std::size_t>(got)));
        if (static_cast<std::size_t>(got) < buffer.size()) return true;
    }
}

// Writes what fits. False when the program no longer listens.
bool feed(int handle, std::string& bytes) {
    const ssize_t written = ::write(handle, bytes.data(), bytes.size());
    if (written < 0) return errno == EINTR || errno == EAGAIN;
    bytes.erase(0, static_cast<std::size_t>(written));
    return true;
}

void ignore_broken_pipes() {
    // Writing to a program that just ended must be an error, not the end of ours.
    static const bool once = (::signal(SIGPIPE, SIG_IGN), true);
    (void)once;
}

void take(Pipe& pipe, std::string& into) {
    if (!drain(pipe.read, [&into](std::string_view part) { into += part; })) pipe.close_read();
}

// Waits until the program says something or listens, at most `longest`
// milliseconds, and passes it on. Returns whether the program has ended.
bool pass_on(Child& child, std::string& input, Finished& out, int longest) {
    std::array<pollfd, 4> waits{{{child.output.read, POLLIN, 0}, {child.errors.read, POLLIN, 0},
                                 {child.input.write, POLLOUT, 0}, {child.exit, POLLIN, 0}}};
    if (::poll(waits.data(), waits.size(), longest) < 0) return false;
    const bool ended = waits[3].revents != 0;
    if (waits[0].revents || (ended && child.output.read >= 0)) take(child.output, out.output);
    if (waits[1].revents || (ended && child.errors.read >= 0)) take(child.errors, out.errors);
    if (waits[2].revents && (!feed(child.input.write, input) || input.empty())) child.input.close_write();
    return ended;
}

// Starting a program closes the pipe without a word; when it cannot be
// started, something is written into it.
bool stayed_silent(const Pipe& report) {
    char failed = 0;
    ssize_t got = 0;
    do got = ::read(report.read, &failed, 1);
    while (got < 0 && errno == EINTR);
    return got == 0;
}

} // namespace

void keep_environment() { g_kept_environment = environment_now(); }

std::vector<std::string> environment() { return g_kept_environment ? *g_kept_environment : environment_now(); }

std::string find_program(std::string_view name) {
    if (name.empty()) return {};
    if (name.find('/') != std::string_view::npos) {
        const std::string path(name);
        return ::access(path.c_str(), X_OK) == 0 ? path : std::string();
    }
    for (const std::string& folder : safe_folders()) {
        const std::string path = folder + "/" + std::string(name);
        if (::access(path.c_str(), X_OK) == 0) return path;
    }
    return {};
}

Finished run(const Command& command, double seconds, std::size_t most_output) {
    ignore_broken_pipes();
    Finished out;
    Child child;
    if (!launch(command, child)) return out;
    out.started = true;
    std::string input = command.input;
    if (input.empty()) child.input.close_write();
    const auto deadline = Clock::now() + std::chrono::duration<double>(seconds);
    // The end of the program counts, not the end of its output: something it
    // left running in the background may keep that open for ever.
    bool ended = false;
    while (!ended && (child.output.read >= 0 || child.errors.read >= 0)) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
        if (left <= 0 || out.output.size() + out.errors.size() > most_output) {
            out.timed_out = true;
            out.code = stop(child.id);
            return out;
        }
        ended = pass_on(child, input, out, static_cast<int>(std::min<long long>(left, 1000)));
    }
    out.code = wait_for(child.id);
    return out;
}

bool start_alone(const Command& command) {
    const std::string program = command.words.empty() ? std::string() : find_program(command.words.front());
    Pipe report; // see stayed_silent
    if (program.empty() || report.write < 0) return false;
    std::vector<std::string> words = command.words;
    std::vector<std::string> environment = environment_of(command);
    const std::vector<char*> word_pointers = pointers(words);
    const std::vector<char*> environment_pointers = pointers(environment);
    // Two steps, so that the program is nobody's child: it would otherwise stay
    // in the list of processes after its end, for as long as we live.
    const pid_t first = ::fork();
    if (first == 0) {
        // Only calls that are allowed between fork and exec from here on.
        ::setsid();
        const pid_t second = ::fork();
        if (second != 0) ::_exit(second < 0 ? 1 : 0);
        ::signal(SIGPIPE, SIG_DFL);
        const int nothing = ::open("/dev/null", O_RDWR);
        for (const int stream : {0, 1, 2}) ::dup2(nothing, stream);
        if (command.folder.empty() || ::chdir(command.folder.c_str()) == 0) ::execve(program.c_str(), word_pointers.data(), environment_pointers.data());
        (void)!::write(report.write, "x", 1);
        ::_exit(127);
    }
    report.close_write();
    return first >= 0 && wait_for(first) == 0 && stayed_silent(report);
}

struct Process::State {
    Child child;
    Pipe wake; // tells the thread that there is something to write, or to stop
    Listener listener;
    std::mutex mutex;
    std::string waiting;
    std::atomic<bool> stopping = false;
    std::atomic<bool> ended = false;
    std::thread thread;

    void nudge() const { (void)!::write(wake.write, "x", 1); }

    void serve() {
        std::string sending;
        bool running = true;
        while (running && !stopping) {
            {
                const std::lock_guard lock(mutex);
                sending += waiting;
                waiting.clear();
            }
            const int listening = sending.empty() ? -1 : child.input.write;
            std::array<pollfd, 5> waits{{{child.output.read, POLLIN, 0}, {child.errors.read, POLLIN, 0},
                                         {listening, POLLOUT, 0}, {wake.read, POLLIN, 0}, {child.exit, POLLIN, 0}}};
            if (::poll(waits.data(), waits.size(), -1) < 0) continue;
            if (waits[3].revents) drain(wake.read, [](std::string_view) {});
            if (stopping) break;
            running = waits[4].revents == 0;
            if (waits[0].revents) hand_over(child.output, listener.output);
            if (waits[1].revents) hand_over(child.errors, listener.errors);
            if (waits[2].revents && !feed(child.input.write, sending)) child.input.close_write();
        }
        end();
    }

    void end() {
        ended = true;
        const int code = stop(child.id);
        if (!stopping && listener.ended) listener.ended(code);
    }

    static void hand_over(Pipe& pipe, const std::function<void(std::string_view)>& take) {
        const bool open = drain(pipe.read, [&take](std::string_view part) {
            if (take) take(part);
        });
        if (!open) pipe.close_read();
    }
};

Process::Process(std::unique_ptr<State> state) : m_state(std::move(state)) {}

std::unique_ptr<Process> Process::start(const Command& command, Listener listener) {
    ignore_broken_pipes();
    auto state = std::make_unique<State>();
    if (state->wake.write < 0 || !launch(command, state->child)) return nullptr;
    state->listener = std::move(listener);
    State* raw = state.get();
    state->thread = std::thread([raw] { raw->serve(); });
    return std::unique_ptr<Process>(new Process(std::move(state)));
}

Process::~Process() {
    m_state->stopping = true;
    m_state->nudge();
    m_state->thread.join();
}

bool Process::write(std::string bytes) {
    if (m_state->ended) return false;
    {
        const std::lock_guard lock(m_state->mutex);
        m_state->waiting += bytes;
    }
    m_state->nudge();
    return true;
}

} // namespace guoi::platform
