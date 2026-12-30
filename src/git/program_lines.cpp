#include "git/program_lines.hpp"

#include "git/plain_words.hpp"

#include <algorithm>
#include <array>

namespace guoi::git {

namespace {

// "credential.https://example.org.helper": the first word, the last one, and all
// that stands between them.
struct Key {
    std::string_view section;
    std::string_view middle;
    std::string_view name;
};

Key parts_of(std::string_view key) {
    const std::size_t first = key.find('.');
    const std::size_t last = key.rfind('.');
    if (first == std::string_view::npos) return {.section = key, .middle = {}, .name = {}};
    return {.section = key.substr(0, first), .middle = first == last ? std::string_view() : key.substr(first + 1, last - first - 1), .name = key.substr(last + 1)};
}

// How a setting names a program.
enum class Way {
    command,
    monitor,       // a command, or only yes or no
    after_a_mark,  // a command with "!" in front, or the name of a way to update
    password_helper,
    kind_of_server,
    more_settings, // another file that can have all of these
};

struct Rule {
    std::string_view section;
    std::string_view name;
    Way way = Way::command;
};

// What makes Git start a program, from the manual of Git 2.98 (git help config).
// Left out is what Guoi never makes Git start: editors and pagers, which tell()
// turns off, and what belongs to other commands, such as aliases, trailers and
// tools that show differences.
constexpr std::array<Rule, 23> kRules = {{
    {"core", "sshcommand"}, {"core", "askpass"}, {"core", "gitproxy"}, {"core", "alternaterefscommand"}, {"core", "fsmonitor", Way::monitor},
    {"filter", "clean"}, {"filter", "smudge"}, {"filter", "process"}, {"merge", "driver"},
    {"gpg", "program"}, {"gpg", "defaultkeycommand"}, {"gc", "recentobjectshook"}, {"hook", "command"},
    {"remote", "uploadpack"}, {"remote", "receivepack"}, {"remote", "vcs", Way::kind_of_server}, {"credential", "helper", Way::password_helper},
    {"submodule", "update", Way::after_a_mark}, {"include", "path", Way::more_settings}, {"includeif", "path", Way::more_settings},
    // Git LFS runs these, and Git runs Git LFS.
    {"lfs", "clean"}, {"lfs", "smudge"}, {"lfs", "path"}}};

bool is_yes_or_no(std::string_view value) {
    constexpr std::array<std::string_view, 8> kWords = {"true", "yes", "on", "1", "false", "no", "off", "0"};
    return std::find(kWords.begin(), kWords.end(), value) != kWords.end();
}

bool has_only(std::string_view text, std::string_view signs) {
    return std::all_of(text.begin(), text.end(), [signs](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || signs.find(c) != std::string_view::npos; });
}

// "cache --timeout=600": Git puts "git credential-" in front, so this is a helper that
// somebody has on their computer, and not one that came along. Not so with a sign
// that means more to a shell.
bool is_known_helper(std::string_view value) {
    const std::string_view name = value.substr(0, value.find(' '));
    return !name.empty() && has_only(name, "-_") && has_only(value, "-_=./~ ");
}

} // namespace

std::string program_in(std::string_view command) {
    command.remove_prefix(std::min(command.find_first_not_of(" \t\n!"), command.size()));
    std::string_view word = command.substr(0, command.find_first_of(" \t\n"));
    // Some tools put their name in quotes: "git-crypt" clean.
    const bool in_quotes = word.size() > 2 && (word.front() == '"' || word.front() == '\'') && word.back() == word.front();
    if (in_quotes) word = word.substr(1, word.size() - 2);
    // Something like "f() { ... }" has no name that says anything.
    const bool is_name = !word.empty() && !word.ends_with('/') && word.find_first_of("(){}[]$`'\"=;|&<>*?\\") == std::string_view::npos;
    return is_name ? file_name(word) : std::string("a command of its own");
}

std::string command_in_address(std::string_view address) {
    constexpr std::string_view kStart = "ext::";
    return address.starts_with(kStart) ? program_in(address.substr(kStart.size())) : std::string();
}

std::string started_by(const Setting& line) {
    if (line.value.empty() || is_known_filter(line.key, line.value)) return {};
    const Key key = parts_of(line.key);
    const std::string_view value = line.value;
    for (const std::string_view address : {value, key.middle}) { // in the middle: url.<address>.insteadOf
        if (std::string command = command_in_address(address); !command.empty()) return command;
    }
    const auto rule = std::find_if(kRules.begin(), kRules.end(), [&key](const Rule& one) { return one.section == key.section && one.name == key.name; });
    if (rule == kRules.end()) return {};
    switch (rule->way) {
    // "merge.ours.driver = true" is a known way to say "keep mine": that program does nothing.
    case Way::command: return value == "true" ? std::string() : program_in(value);
    case Way::monitor: return is_yes_or_no(value) ? std::string() : program_in(value);
    case Way::after_a_mark: return value.starts_with('!') ? program_in(value) : std::string();
    case Way::password_helper: return is_known_helper(value) ? std::string() : program_in(value);
    case Way::kind_of_server: return "git-remote-" + printable(value);
    case Way::more_settings: return "whatever " + file_name(value) + " names";
    }
    return {};
}

} // namespace guoi::git
