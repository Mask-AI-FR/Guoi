// The programs of a terminal: the one it was opened for, and everything that
// one started. Read from /proc.
#pragma once

#include <sys/types.h>

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::terminal {

struct Member {
    pid_t id = 0;
    pid_t parent = 0;
    pid_t group = 0; // programs started with one line of a shell
    pid_t session = 0;
    pid_t in_front = 0; // the group that has the keyboard of its terminal
    unsigned long long begun = 0; // with `id` it means one program for ever: numbers come back
};

// What runs in the terminal that `leader` was started for, itself included.
[[nodiscard]] std::vector<Member> in_terminal_of(pid_t leader);
// The same, and what those started outside of the terminal.
[[nodiscard]] std::vector<Member> started_from(pid_t leader);

// Empty when it is gone.
[[nodiscard]] std::string name_of(pid_t id);
[[nodiscard]] std::string folder_of(pid_t id);
// What people call it. The system keeps 15 letters of a name, and a program can
// name its first thread, which counts as its own name: with Node each one would
// be "node-MainThread". `words` is what it was started with, each ends with \0.
[[nodiscard]] std::string full_name(const std::string& name, std::string_view words);
// Of the first program in it that is still there: in "cat a | less" that is less.
[[nodiscard]] std::string name_of_group(pid_t group);

// Ends the programs of a terminal: asks first, and insists when the patience is over.
class Ending {
public:
    enum class Way {
        stop,   // all of them, and what they started elsewhere
        hang_up // like closing any terminal: what nohup put in the background goes on
    };
    Ending(pid_t leader, Way way, double patience);
    // To be called again and again, some fifty milliseconds apart. False when
    // nothing is left, or when what is left can not be ended.
    bool step();

private:
    [[nodiscard]] std::vector<Member> left() const;
    void ask(const std::vector<Member>& members);

    using Clock = std::chrono::steady_clock;
    pid_t m_leader;
    pid_t m_in_front = 0; // when it began: nobody has the keyboard once the shell is gone
    Way m_way;
    Clock::time_point m_insist;
    std::vector<Member> m_asked;
};

} // namespace guoi::terminal
