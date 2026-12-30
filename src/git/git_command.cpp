#include "git/git_command.hpp"

#include "git/plain_words.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <thread>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

// Set when Guoi was started by Git itself, for example as its editor. They
// would send our commands to another repository.
const std::vector<std::string>& names_to_hide() {
    static const std::vector<std::string> names = {
        "GIT_ALTERNATE_OBJECT_DIRECTORIES", "GIT_CONFIG", "GIT_CONFIG_PARAMETERS", "GIT_CONFIG_COUNT",
        "GIT_OBJECT_DIRECTORY", "GIT_DIR", "GIT_WORK_TREE", "GIT_IMPLICIT_WORK_TREE", "GIT_GRAFT_FILE",
        "GIT_INDEX_FILE", "GIT_NO_REPLACE_OBJECTS", "GIT_REPLACE_REF_BASE", "GIT_PREFIX", "GIT_SHALLOW_FILE",
        "GIT_COMMON_DIR", "GIT_LITERAL_PATHSPECS", "GIT_NAMESPACE"};
    return names;
}

// Git may not look for a repository above this place. When the `.git` of a folder
// is broken, or only looks like one, it would take the repository around it: then
// files of another project are shown, undone and committed as if they were here.
std::string border_of(const std::string& root) {
    std::error_code error;
    const std::string around = fs::canonical(root, error).parent_path().string();
    // Git reads this as a list with ":" between. A path with that sign in it is
    // said in another way: the folder above the one where Git runs.
    return around.find(':') == std::string::npos ? around : "/proc/self/cwd/..";
}

Reply run_git(const std::string& root, std::vector<std::string> first, Words words) {
    platform::Command command;
    command.words = std::move(first);
    command.words.insert(command.words.end(), std::make_move_iterator(words.words.begin()), std::make_move_iterator(words.words.end()));
    command.folder = root;
    command.input = std::move(words.input);
    command.environment = std::move(words.environment);
    command.environment.emplace_back("GIT_CEILING_DIRECTORIES", border_of(root));
    for (const std::string& name : names_to_hide()) {
        const bool wanted = std::any_of(command.environment.begin(), command.environment.end(), [&name](const auto& pair) { return pair.first == name; });
        if (!wanted) command.hidden.push_back(name);
    }
    return platform::run(command, words.seconds, words.most_output);
}

// "filter.lfs.clean" -> "lfs"
std::string filter_name(std::string_view key) {
    constexpr std::string_view kStart = "filter.";
    const std::size_t end = key.rfind('.');
    if (!key.starts_with(kStart) || end < kStart.size()) return {};
    return std::string(key.substr(kStart.size(), end - kStart.size()));
}

// Git LFS starts more programs before it takes a file in, when the settings name
// them. It does not tell big letters from small ones, so neither do we.
bool adds_program_to_lfs(std::string_view key) {
    constexpr std::string_view kStart = "lfs.extension.";
    return key.size() > kStart.size() && std::equal(kStart.begin(), kStart.end(), key.begin(), [](char a, char b) { return a == (b >= 'A' && b <= 'Z' ? b - 'A' + 'a' : b); });
}

} // namespace

bool good(const Reply& reply) { return reply.started && !reply.timed_out && reply.code == 0; }

Reply look(const std::string& root, Words words) {
    // Hooks are files in a folder. A newer Git also takes them from the settings, and
    // those need a switch of their own. This is the only one that a look can start.
    std::vector<std::string> first = {"git", "--no-optional-locks", "--no-pager",
                                      "-c", "core.fsmonitor=false", "-c", "core.hooksPath=/dev/null", "-c", "hook.post-index-change.enabled=false",
                                      "-c", "core.quotePath=false"};
    // Added at the end: when a name is there twice, the first one counts, and
    // that is the caller's.
    words.environment.insert(words.environment.end(), {
        {"LC_ALL", "C"}, {"LANGUAGE", ""}, {"GIT_TERMINAL_PROMPT", "0"},
        // Each path means exactly that one file, whatever signs are in its name.
        {"GIT_LITERAL_PATHSPECS", "1"},
        // A folder can say that parts of it are still on a server, and how to
        // fetch them. Looking must not follow that.
        {"GIT_NO_LAZY_FETCH", "1"}, {"GIT_ALLOW_PROTOCOL", "none"}});
    return run_git(root, std::move(first), std::move(words));
}

Reply tell(const std::string& root, Words words) {
    words.environment.insert(words.environment.end(), {
        // English messages, so we can tell what went wrong, but still UTF-8 for
        // the hooks and filters that Git starts.
        {"LC_ALL", "C.UTF-8"}, {"LANGUAGE", ""}, {"GIT_TERMINAL_PROMPT", "0"}, {"GIT_PAGER", "cat"},
        // Nobody could write in an editor of a terminal, or close it.
        {"GIT_EDITOR", "true"}, {"GIT_SEQUENCE_EDITOR", "true"},
        // Without a terminal ssh would wait for an answer nobody can give. This
        // way it asks with a window when the desktop has one for it, or stops.
        {"SSH_ASKPASS_REQUIRE", "force"}});
    // Some want the whole difference in the editor while they write about it. Here is
    // no editor, and to make that difference Git can start programs of the folder.
    const std::vector<std::string> first = {"git", "--no-pager", "-c", "commit.verbose=false"};
    constexpr int kTries = 8;
    constexpr auto kMoment = std::chrono::milliseconds(150);
    Reply reply = run_git(root, first, words);
    // Another program may be busy here, for a moment most of the time. Git then
    // stops before it does anything, so asking again is safe.
    for (int i = 1; i < kTries && !good(reply) && reply.errors.find("index.lock': File exists") != std::string::npos; ++i) {
        std::this_thread::sleep_for(kMoment);
        reply = run_git(root, first, words);
    }
    return reply;
}

bool is_known_filter(std::string_view key, std::string_view value) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kKnown = {{
        {"filter.lfs.clean", "git-lfs clean -- %f"}, {"filter.lfs.smudge", "git-lfs smudge -- %f"},
        {"filter.lfs.smudge", "git-lfs smudge --skip -- %f"}, {"filter.lfs.process", "git-lfs filter-process"},
        {"filter.lfs.process", "git-lfs filter-process --skip"}, {"filter.lfs.required", "true"}}};
    return std::find(kKnown.begin(), kKnown.end(), std::pair{key, value}) != kKnown.end();
}

std::string branch_of(std::string_view ref) {
    constexpr std::string_view kStart = "refs/heads/";
    if (ref.starts_with(kStart)) ref.remove_prefix(kStart.size());
    return std::string(ref);
}

std::string path_list(const std::vector<std::string>& paths) {
    std::string out;
    for (const std::string& path : paths) {
        out += ":(top,literal)" + path;
        out.push_back('\0');
    }
    return out;
}

Settings Settings::of(const std::string& root, Environment environment) {
    Reply reply = look(root, {.words = {"config", "--list", "--show-scope", "-z"}, .environment = std::move(environment)});
    if (good(reply)) return parse(reply.output);
    Settings out;
    out.m_failure = std::move(reply);
    return out;
}

Settings Settings::parse(std::string_view listed) {
    Settings out;
    out.m_readable = true;
    const auto next = [&listed] {
        const std::size_t end = std::min(listed.find('\0'), listed.size());
        const std::string_view part = listed.substr(0, end);
        listed.remove_prefix(std::min(end + 1, listed.size()));
        return part;
    };
    while (!listed.empty()) {
        const std::string_view scope = next();
        const std::string_view entry = next();
        if (scope == "command") continue; // only what look() itself turns off: nobody set that
        const std::size_t end = entry.find('\n');
        // A name without a value means "yes" to Git.
        out.m_entries.push_back({std::string(entry.substr(0, end)),
                                 end == std::string_view::npos ? "true" : std::string(entry.substr(end + 1)),
                                 scope == "local" || scope == "worktree"});
    }
    return out;
}

std::string Settings::value(std::string_view key) const {
    const auto found = std::find_if(m_entries.rbegin(), m_entries.rend(), [key](const Setting& entry) { return entry.key == key; });
    return found == m_entries.rend() ? std::string() : found->value;
}

std::vector<std::string> Settings::remotes() const {
    std::vector<std::string> out;
    for (const Setting& entry : m_entries) {
        constexpr std::string_view kStart = "remote.";
        constexpr std::string_view kEnd = ".url";
        if (!entry.key.starts_with(kStart) || !entry.key.ends_with(kEnd) || entry.key.size() <= kStart.size() + kEnd.size()) continue;
        std::string name = entry.key.substr(kStart.size(), entry.key.size() - kStart.size() - kEnd.size());
        if (std::find(out.begin(), out.end(), name) == out.end()) out.push_back(std::move(name));
    }
    return out;
}

std::string Settings::remote_for(const std::string& branch) const {
    for (const std::string& chosen : {value("branch." + branch + ".pushremote"), value("remote.pushdefault"), value("branch." + branch + ".remote")}) {
        if (!chosen.empty() && chosen != ".") return chosen;
    }
    const std::vector<std::string> all = remotes();
    if (all.empty()) return {};
    return std::find(all.begin(), all.end(), "origin") != all.end() ? "origin" : all.front();
}

std::string Settings::place_of(const std::string& remote) const {
    const std::string name = name_of_place(value("remote." + remote + ".url"));
    return name.empty() ? remote : name;
}

std::string Settings::source_for(const std::string& branch) const {
    const std::string asked = value("branch." + branch + ".remote");
    if (asked == ".") return branch_of(value("branch." + branch + ".merge"));
    return place_of(asked.empty() ? remote_for(branch) : asked);
}

bool Settings::knows_author() const {
    const auto known = [this](const char* key, const char* name) {
        const char* given = std::getenv(name);
        return (given && *given) || !value(key).empty();
    };
    return known("user.name", "GIT_AUTHOR_NAME") && known("user.email", "GIT_AUTHOR_EMAIL");
}

std::vector<Setting> Settings::only_here() const {
    std::set<std::pair<std::string_view, std::string_view>> of_the_user;
    for (const Setting& entry : m_entries) {
        if (!entry.own) of_the_user.emplace(entry.key, entry.value);
    }
    std::vector<Setting> out;
    for (const Setting& entry : m_entries) {
        // A path to more settings counts from the file it stands in. So the same words
        // mean another file here, unless they begin at the top or at home.
        const bool is_near = entry.key.starts_with("include") && !entry.value.starts_with('/') && !entry.value.starts_with('~');
        if (entry.own && (is_near || !of_the_user.contains({entry.key, entry.value}))) out.push_back(entry);
    }
    return out;
}

Environment Settings::without_own_filters() const {
    std::set<std::string> names;
    for (const Setting& entry : m_entries) {
        if (!entry.own) continue;
        if (!is_known_filter(entry.key, entry.value)) names.insert(filter_name(entry.key));
        if (adds_program_to_lfs(entry.key)) names.insert("lfs");
    }
    names.erase(std::string());
    Environment out;
    int count = 0;
    const auto set = [&](const std::string& key, const std::string& value) {
        out.emplace_back("GIT_CONFIG_KEY_" + std::to_string(count), key);
        out.emplace_back("GIT_CONFIG_VALUE_" + std::to_string(count++), value);
    };
    for (const std::string& name : names) {
        for (const char* what : {"clean", "smudge", "process"}) set("filter." + name + "." + what, "");
        set("filter." + name + ".required", "false");
    }
    if (count > 0) out.emplace_back("GIT_CONFIG_COUNT", std::to_string(count));
    return out;
}

std::string git_folder(const std::string& root) {
    const fs::path place = fs::path(root) / ".git";
    std::error_code error;
    if (fs::is_directory(place, error)) return place.string();
    const auto text = platform::read_file(place, 65536);
    constexpr std::string_view kStart = "gitdir: ";
    if (!text || !text->starts_with(kStart)) return place.string();
    const std::string target = text->substr(kStart.size(), text->find_first_of("\r\n") - kStart.size());
    return (fs::path(root) / target).lexically_normal().string();
}

} // namespace guoi::git
