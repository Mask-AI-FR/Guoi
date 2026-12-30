#include "terminal/notes.hpp"

#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdio>

namespace guoi::terminal {

namespace {

constexpr const char* kQuiet = "\x1b[90m";
constexpr const char* kProblem = "\x1b[31m";
constexpr const char* kPlain = "\x1b[0m";

bool is_crash(int signal) { return signal == SIGSEGV || signal == SIGABRT || signal == SIGBUS || signal == SIGFPE || signal == SIGILL; }
// Ctrl+C, or a polite request from somewhere.
bool is_stop(int signal) { return signal == SIGINT || signal == SIGTERM || signal == SIGHUP || signal == SIGKILL; }

// Its words are shown as they are, whatever is in them.
std::string shown(const std::string& words) {
    std::string out;
    for (const char byte : words) {
        if (byte == '\n') out += "\r\n  ";
        else if (static_cast<unsigned char>(byte) >= 0x20 && byte != 0x7F) out += byte;
        else out += ' ';
    }
    return out;
}

} // namespace

bool went_well(const End& end) { return end.asked || end.code == 0 || is_stop(end.code - 128); }

std::string duration(double seconds) {
    if (seconds < 59.95) {
        char out[32];
        std::snprintf(out, sizeof out, "%.1f s", std::max(seconds, 0.0));
        return out;
    }
    const auto whole = static_cast<long long>(std::llround(seconds));
    if (whole < 3600) return std::to_string(whole / 60) + " min " + std::to_string(whole % 60) + " s";
    return std::to_string(whole / 3600) + " h " + std::to_string(whole % 3600 / 60) + " min";
}

std::string words_for(const End& end) {
    if (end.asked) return "Stopped after " + duration(end.seconds);
    if (end.code == 0) return "Finished in " + duration(end.seconds);
    if (is_crash(end.code - 128)) return "Crashed after " + duration(end.seconds);
    if (is_stop(end.code - 128)) return "Stopped after " + duration(end.seconds);
    return "Stopped with code " + std::to_string(end.code);
}

std::string command_note(const std::string& command) {
    return std::string(kQuiet) + "$ " + kPlain + "\x1b[1m" + shown(command) + kPlain + "\r\n";
}

std::string end_note(const End& end, bool line_is_empty) {
    return std::string(line_is_empty ? "" : "\r\n") + (went_well(end) ? kQuiet : kProblem) + words_for(end) + kPlain;
}

std::string problem_note(const std::string& words) { return kProblem + shown(words) + kPlain; }

} // namespace guoi::terminal
