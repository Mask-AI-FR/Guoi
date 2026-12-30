// A program that thinks it talks to a screen and a keyboard, which are ours.
#pragma once

#include "terminal/family.hpp"
#include "terminal/screen.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::terminal {

class Program {
public:
    struct Start {
        std::string path;
        std::vector<std::string> words; // what it sees as its own name comes first
        std::string folder;             // the home folder when this one is gone
        std::vector<std::pair<std::string, std::string>> environment; // on top of ours
        Size size;
    };
    // Called from a thread of the program's own.
    struct Listener {
        // What it wrote. Gives back an answer for it, or nothing.
        std::function<std::string(std::string_view bytes)> output;
        std::function<void(int code)> ended; // the program itself, once; more than 128: a signal
        std::function<void()> gone;          // after stop() or hang_up(): nothing is left
    };

    // Nothing when it could not be started.
    [[nodiscard]] static std::unique_ptr<Program> start(const Start& start, Listener listener);
    // Ends what is still there without asking it. No callback comes after it.
    ~Program();
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;

    // None of these wait.
    void write(std::string bytes);
    void resize(Size size);
    // Asks everything that was started here to end; insists after `patience` seconds.
    void end(Ending::Way way, double patience);

    [[nodiscard]] pid_t id() const;
    // The program that has the keyboard now, which is this one when it waits
    // for a command. 0 when nobody has it.
    [[nodiscard]] pid_t in_front() const;
    // That program edits its line itself, sign by sign: a shell at its prompt,
    // Python, a shell at the other end of ssh. Others leave this to the system.
    [[nodiscard]] bool edits_its_line() const;

private:
    struct State;
    explicit Program(std::unique_ptr<State> state);
    std::unique_ptr<State> m_state;
};

} // namespace guoi::terminal
