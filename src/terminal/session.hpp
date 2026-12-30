// One terminal without its pixels: a program, the screen it writes on, and the
// thread between them. Everything here belongs to the window thread.
#pragma once

#include "terminal/program.hpp"
#include "terminal/screen.hpp"

#include <functional>
#include <memory>
#include <string>

namespace guoi::terminal {

class Session {
public:
    struct Start {
        std::string folder;
        std::string command; // empty: the user's shell, waiting for commands
        Size size;
        std::function<Colour(int number)> colour; // see Screen; called on another thread
    };
    // They come through platform::on_window(), never in the middle of a call.
    struct Hooks {
        std::function<void()> changed; // something new on the screen
        std::function<void()> bell;
        std::function<void()> ended;   // the program; its words stay
        std::function<void()> gone;    // after end(): nothing it started is left
    };
    Session(const Start& start, Hooks hooks);
    ~Session(); // ends what is left, without asking it
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // The screen, for as long as this lives. The program waits meanwhile, so
    // keep it for less than a frame. One inside of another does no harm.
    class Turn {
    public:
        explicit Turn(const Session& session);
        ~Turn(); // hands over what the screen wants to say to the program
        Turn(const Turn&) = delete;
        Turn& operator=(const Turn&) = delete;
        Screen* operator->() const { return &m_screen; }
        Screen& operator*() const { return m_screen; }

    private:
        const Session& m_session;
        Screen& m_screen;
    };

    // Returns the new number of the row `follow`, see Screen.
    std::int64_t resize(Size size, std::int64_t follow);
    // News about a terminal that nobody looks at come more rarely.
    void set_watched(bool watched);
    void end(Ending::Way way, double patience);

    [[nodiscard]] bool is_command() const; // it was started for one command
    [[nodiscard]] bool running() const;    // the program itself
    [[nodiscard]] int code() const;        // once it has ended
    [[nodiscard]] double seconds() const;  // how long it ran, or runs already
    [[nodiscard]] bool failed() const;     // it ended with an error of its own
    // It failed before anybody used it: a shell with a broken setting, say. Its
    // words are the only help there is, so they should stay on the screen.
    [[nodiscard]] bool never_began() const;
    [[nodiscard]] bool was_stopped() const; // with end()
    [[nodiscard]] bool is_gone() const; // like the hook, for somebody who waits
    // Something works in it: a command, or what the shell has started.
    [[nodiscard]] bool busy() const;
    // What has the keyboard: the shell itself, or the program it runs.
    [[nodiscard]] std::string program_name() const;
    [[nodiscard]] std::string folder() const; // where the shell is now

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::terminal
