// Running other programs. Arguments go to the program as they are, never
// through a shell, so a file name can not turn into a command.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::platform {

struct Command {
    std::vector<std::string> words; // the program first; looked up in PATH
    std::string folder;             // empty = where the app was started
    std::vector<std::pair<std::string, std::string>> environment; // on top of ours
    std::string input;              // only for run()
    std::vector<std::string> hidden; // names in our environment the program must not see
    int nice = 0; // 1 to 19: how far it steps back while the computer is busy; not for start_alone()
};

struct Finished {
    bool started = false;   // false: there is no such program
    bool timed_out = false; // it was stopped
    int code = -1;          // 0 usually means success
    std::string output;
    std::string errors;
};

// Runs a program to its end. Blocks: only from a helper thread. Output past
// `most_output` bytes is dropped and the program is stopped.
[[nodiscard]] Finished run(const Command& command, double seconds = 60, std::size_t most_output = 64u << 20);

// The full path of a program in PATH, or nothing.
[[nodiscard]] std::string find_program(std::string_view name);

// From now on programs get the environment as it is at this moment. The app does
// this before anything else: while its window starts, the graphics library sets
// names of its own for a moment, on another thread, and a terminal or language
// server that starts just then would keep them.
void keep_environment();

// What programs get from us, as "NAME=value". Without keep_environment(), such
// as in tests, it is what is set now.
[[nodiscard]] std::vector<std::string> environment();

// Starts a program that lives on when this one ends, such as another window.
// Nobody hears from it again. False when it could not be started. Takes a few
// milliseconds: better from a helper thread.
[[nodiscard]] bool start_alone(const Command& command);

// A program that keeps running, such as a language server. The callbacks come
// from a thread of its own; use on_window() inside them. Destroying it stops
// the program and everything it started, and no callback comes after that.
class Process {
public:
    struct Listener {
        std::function<void(std::string_view)> output;
        std::function<void(std::string_view)> errors;
        std::function<void(int code)> ended;
    };

    // Nothing when the program could not be started.
    [[nodiscard]] static std::unique_ptr<Process> start(const Command& command, Listener listener);
    ~Process();
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    // Queues bytes for the program. Never blocks. False once it has ended.
    bool write(std::string bytes);

private:
    struct State;
    explicit Process(std::unique_ptr<State> state);
    std::unique_ptr<State> m_state;
};

} // namespace guoi::platform
