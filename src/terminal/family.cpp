#include "terminal/family.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <climits>
#include <optional>
#include <string_view>

namespace guoi::terminal {

namespace {

constexpr auto kGiveUp = std::chrono::seconds(2); // after insisting: a program that waits for a broken disk can not end
constexpr std::size_t kLettersKept = 15; // of a name, by the system
constexpr std::size_t kLongestName = 40; // some titles tell a whole story, too long for a tab or a question
constexpr int kFirstWords = 4; // in "python3 -s /usr/bin/pytest" the script comes early

std::string of(pid_t id, const char* file) { return "/proc/" + std::to_string(id) + "/" + file; }

// Files in /proc are small, and written at the moment they are read.
std::string content(const std::string& path) {
    const int file = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file < 0) return {};
    std::string out(4096, '\0');
    const ssize_t got = ::read(file, out.data(), out.size());
    ::close(file);
    out.resize(static_cast<std::size_t>(std::max<ssize_t>(got, 0)));
    return out;
}

template <class Number>
Number number_in(std::string_view text) {
    Number out{};
    std::from_chars(text.data(), text.data() + text.size(), out);
    return out;
}

// "12 (name) S 1 12 12 ...": the name may hold spaces and brackets of its own.
std::optional<Member> read_member(pid_t id) {
    const std::string text = content(of(id, "stat"));
    const std::size_t name_end = text.rfind(')');
    if (name_end == std::string::npos) return std::nullopt;
    std::array<std::string_view, 20> words; // from the third on, as proc(5) counts them
    std::string_view rest = std::string_view(text).substr(std::min(name_end + 2, text.size()));
    for (std::string_view& word : words) {
        const std::size_t end = std::min(rest.find(' '), rest.size());
        word = rest.substr(0, end);
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    if (words[0] == "Z" || words[0] == "X") return std::nullopt; // over; only its number is still there
    return Member{id, number_in<pid_t>(words[1]), number_in<pid_t>(words[2]), number_in<pid_t>(words[3]),
                  number_in<pid_t>(words[5]), number_in<unsigned long long>(words[19])};
}

std::vector<Member> everybody() {
    std::vector<Member> out;
    DIR* folder = ::opendir("/proc");
    if (!folder) return out;
    while (const dirent* entry = ::readdir(folder)) {
        const pid_t id = number_in<pid_t>(entry->d_name);
        if (id <= 0) continue;
        if (const auto member = read_member(id)) out.push_back(*member);
    }
    ::closedir(folder);
    return out;
}

bool has(const std::vector<Member>& members, const Member& wanted) {
    return std::any_of(members.begin(), members.end(), [&](const Member& member) { return member.id == wanted.id && member.begun == wanted.begun; });
}

bool ignores_hang_up(pid_t id) {
    const std::string text = content(of(id, "status"));
    constexpr std::string_view kTitle = "SigIgn:\t";
    const std::size_t place = text.find(kTitle);
    if (place == std::string::npos) return false;
    unsigned long long ignored = 0;
    const char* begin = text.data() + place + kTitle.size();
    std::from_chars(begin, text.data() + text.size(), ignored, 16);
    return ignored & (1ULL << (SIGHUP - 1));
}

std::string_view file_in(std::string_view word) { return word.substr(word.rfind('/') + 1); } // all of it without a slash

bool is_kept_as(std::string_view word, std::string_view name) { return word.size() <= kLongestName && word.substr(0, kLettersKept) == name; }

// Programs can name themselves as they like, also with a line break.
std::string full_name_of(pid_t id) {
    std::string out = full_name(name_of(id), content(of(id, "cmdline")));
    std::replace_if(out.begin(), out.end(), [](unsigned char sign) { return sign < ' '; }, ' ');
    return out;
}

} // namespace

std::vector<Member> in_terminal_of(pid_t leader) {
    std::vector<Member> out = everybody();
    std::erase_if(out, [leader](const Member& member) { return member.session != leader; });
    return out;
}

std::vector<Member> started_from(pid_t leader) {
    const std::vector<Member> all = everybody();
    std::vector<Member> out;
    const auto belongs = [&](const Member& member) {
        return member.session == leader || member.id == leader ||
               std::any_of(out.begin(), out.end(), [&](const Member& other) { return other.id == member.parent; });
    };
    // Again until nobody new is found: a child can stand before its parent.
    for (std::size_t before = 1; before != out.size();) {
        before = out.size();
        for (const Member& member : all) {
            if (!has(out, member) && belongs(member)) out.push_back(member);
        }
    }
    return out;
}

std::string name_of(pid_t id) {
    std::string out = content(of(id, "comm"));
    if (out.ends_with('\n')) out.pop_back();
    return out;
}

std::string folder_of(pid_t id) {
    std::array<char, PATH_MAX> path;
    const ssize_t size = ::readlink(of(id, "cwd").c_str(), path.data(), path.size());
    return size > 0 ? std::string(path.data(), static_cast<std::size_t>(size)) : std::string();
}

std::string full_name(const std::string& name, std::string_view words) {
    const std::string_view program = file_in(words.substr(0, words.find('\0')));
    for (int i = 0; i < kFirstWords && !words.empty(); ++i) {
        const std::string_view word = words.substr(0, words.find('\0'));
        // Some write a title over their first word, and that may hold a slash.
        if (is_kept_as(word, name)) return std::string(word);
        if (is_kept_as(file_in(word), name)) return std::string(file_in(word));
        words.remove_prefix(std::min(word.size() + 1, words.size()));
    }
    // Some programs leave their own name out of it.
    const bool is_a_thread = !program.empty() && (name.starts_with(program) || name == "MainThread");
    return is_a_thread ? std::string(program) : name;
}

std::string name_of_group(pid_t group) {
    if (group <= 0) return {};
    if (std::string first = full_name_of(group); !first.empty()) return first; // nearly always
    for (const Member& member : everybody()) {
        if (member.group == group) return full_name_of(member.id);
    }
    return {};
}

Ending::Ending(pid_t leader, Way way, double patience)
    : m_leader(leader), m_way(way), m_insist(Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(patience))) {}

std::vector<Member> Ending::left() const {
    if (m_way == Way::stop) {
        std::vector<Member> out = started_from(m_leader);
        // Those whose parent ended first can not be found any more, but we know them.
        for (const Member& member : m_asked) {
            const auto now = read_member(member.id);
            if (now && now->begun == member.begun && !has(out, *now)) out.push_back(*now);
        }
        return out;
    }
    std::vector<Member> out = in_terminal_of(m_leader);
    // What works in front ends, whatever it ignores: that is what closing means.
    std::erase_if(out, [this](const Member& member) {
        return member.id != m_leader && member.group != m_in_front && ignores_hang_up(member.id);
    });
    return out;
}

void Ending::ask(const std::vector<Member>& members) {
    // The leader comes last when the rest shall stop: with it goes the
    // terminal, and the others would be cut off instead of asked.
    const bool first_ones_gone = std::none_of(members.begin(), members.end(), [this](const Member& member) {
        return member.id != m_leader && (m_asked.empty() || has(m_asked, member));
    });
    const bool leader_waits = m_way == Way::stop && !first_ones_gone;
    // A shell would start the next command of its line as soon as this one ends.
    if (leader_waits && name_of(m_leader).ends_with("sh")) ::kill(m_leader, SIGSTOP);
    const auto asked_before = static_cast<std::ptrdiff_t>(m_asked.size());
    const auto cleans_up = [&](const Member& member) { // what somebody starts after they were asked
        return std::any_of(m_asked.begin(), m_asked.begin() + asked_before, [&](const Member& other) { return other.id == member.parent; });
    };
    for (const Member& member : members) {
        if (has(m_asked, member) || cleans_up(member)) continue;
        if (leader_waits && member.id == m_leader) continue;
        ::kill(member.id, m_way == Way::stop ? SIGTERM : SIGHUP);
        ::kill(member.id, SIGCONT); // one that was paused with Ctrl+Z could not hear it
        m_asked.push_back(member);
    }
}

bool Ending::step() {
    if (m_in_front == 0) {
        for (const Member& member : in_terminal_of(m_leader)) m_in_front = std::max(m_in_front, member.in_front);
    }
    const std::vector<Member> members = left();
    if (members.empty()) return false;
    const auto now = Clock::now();
    if (now < m_insist) {
        ask(members);
        return true;
    }
    for (const Member& member : members) ::kill(member.id, SIGKILL);
    return now < m_insist + kGiveUp;
}

} // namespace guoi::terminal
