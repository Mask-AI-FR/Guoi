// What Guoi itself writes into a terminal: the command it runs there, and how
// that ended. As bytes, like the words of any program.
#pragma once

#include <string>

namespace guoi::terminal {

struct End {
    int code = 0;        // more than 128: a signal ended it
    double seconds = 0;
    bool asked = false;  // somebody pressed Stop
    bool unused = false; // nobody had typed anything into it
};

// No error: it came to its end, or somebody stopped it.
[[nodiscard]] bool went_well(const End& end);
// "2.1 s", "3 min 12 s", "1 h 5 min".
[[nodiscard]] std::string duration(double seconds);
// "Finished in 2.1 s", "Stopped with code 1".
[[nodiscard]] std::string words_for(const End& end);

// The first line of a run: "$ npm test".
[[nodiscard]] std::string command_note(const std::string& command);
// The last one, on a line of its own.
[[nodiscard]] std::string end_note(const End& end, bool line_is_empty);
// Something went wrong before the program could say anything.
[[nodiscard]] std::string problem_note(const std::string& words);

} // namespace guoi::terminal
