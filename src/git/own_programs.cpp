#include "git/own_programs.hpp"

#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/program_lines.hpp"
#include "platform/files.hpp"
#include "settings/trust.hpp"

#include <algorithm>
#include <filesystem>
#include <set>
#include <sstream>
#include <string_view>
#include <utility>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMostProjects = 50; // each one more takes a few milliseconds before every commit
constexpr std::size_t kMostOfAList = 1u << 20;

// Git LFS puts such hooks into every project that uses it. They start only Git
// LFS, which somebody installed; the words between say that it is missing. They stand
// in "", where no other sign can start something.
bool is_of_git_lfs(const std::string& name, const fs::path& hook) {
    const auto text = platform::read_file(hook, 4096);
    if (!text) return false;
    std::string_view rest = std::string_view(*text).substr(0, text->find_last_not_of('\n') + 1);
    constexpr std::string_view kStart = "#!/bin/sh\ncommand -v git-lfs >/dev/null 2>&1 || { ";
    const std::string end = "\"; exit 2; }\ngit lfs " + name + " \"$@\"";
    if (rest.size() < kStart.size() + end.size() || !rest.starts_with(kStart) || !rest.ends_with(end)) return false;
    rest = rest.substr(kStart.size(), rest.size() - kStart.size() - end.size());
    for (const std::string_view says : {"echo >&2 \"", "printf >&2 \"\\n%s\\n\\n\" \""}) {
        if (rest.starts_with(says)) return rest.find_first_of("\"$`\n", says.size()) == std::string_view::npos && !rest.ends_with('\\');
    }
    return false;
}

struct Search {
    std::string root; // where it began
    OwnPrograms found;
    std::set<fs::path> seen;

    void add(const std::string& name) {
        if (!name.empty() && std::find(found.names.begin(), found.names.end(), name) == found.names.end()) found.names.push_back(name);
    }
    void could_not(const std::string& words) {
        if (found.problem.empty()) found.problem = "Guoi " + words;
    }
    [[nodiscard]] std::string place(const fs::path& path) const {
        const fs::path here = path.lexically_relative(root);
        return here.empty() || *here.begin() == ".." ? platform::shown(path) : printable(here.string());
    }
};

// One repository: the one that is open, or one that lies in it.
struct Project {
    std::string root;
    fs::path git;      // Git's own folder
    fs::path shared;   // the same, or that of the first working folder: hooks are only there
    Environment there; // what Git has to be told before it answers here
    Settings settings;
    std::vector<Setting> lines; // that only this folder has
};

bool is_missing(const std::error_code& error) { return error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory; }

// As Git itself tells. HEAD can be a link to a branch that is kept in another way, so
// it counts also when it leads to nothing.
bool is_git_folder(const fs::path& folder) {
    std::error_code error; // what cannot be found is not here
    if (!fs::exists(fs::symlink_status(folder / "HEAD", error))) return false;
    return fs::exists(folder / "commondir", error) || (fs::exists(folder / "objects", error) && fs::exists(folder / "refs", error));
}

// Git starts a file here when it is executable and has the name of an event. No
// such name has a dot in it, so "pre-commit.sample" and "pre-commit.old" stay quiet.
void look_for_hooks(Search& search, const fs::path& folder) {
    constexpr fs::perms kRuns = fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec;
    std::vector<std::string> names;
    std::error_code error;
    for (fs::directory_iterator entry(folder, error), end; !error && entry != end; entry.increment(error)) {
        const std::string name = entry->path().filename().string();
        std::error_code gone; // when it vanishes while we look, Git does not find it either
        const fs::file_status status = entry->status(gone);
        if (name.find('.') != std::string::npos || !fs::is_regular_file(status) || (status.permissions() & kRuns) == fs::perms::none) continue;
        if (!is_of_git_lfs(name, entry->path())) names.push_back(printable(name));
    }
    if (error && !is_missing(error)) search.could_not("is not allowed to open the folder " + search.place(folder));
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) search.add(name);
}

bool is_same_folder(const fs::path& a, const fs::path& b) {
    std::error_code error; // then they count as two, and both are asked about
    return fs::equivalent(a, b, error);
}

void look_at_hooks(Search& search, const Project& project) {
    const fs::path usual = project.shared / "hooks";
    const std::string named = project.settings.value("core.hookspath");
    if (named.empty() || is_same_folder(fs::path(project.root) / named, usual)) return look_for_hooks(search, usual);
    // Another folder. One that this project names counts even while it is empty: a pull
    // can fill it, and start what it brought.
    const bool named_here = std::any_of(project.lines.begin(), project.lines.end(), [&named](const Setting& line) { return line.key == "core.hookspath" && line.value == named; });
    if (named_here && named != "/dev/null") return search.add("the scripts in " + printable(named));
    // The user's own folder holds the user's own hooks. But ".githooks" for every
    // project is a folder in each of them.
    if (!named.starts_with('/') && !named.starts_with('~')) look_for_hooks(search, fs::path(project.root) / named);
}

// A rebase that stopped can have commands in its list, and "Go on" runs them.
void look_at_rebase(Search& search, const Project& project) {
    const fs::path list = project.git / "rebase-merge" / "git-rebase-todo";
    std::error_code error; // then Git cannot read it either, and does not go on
    if (!fs::exists(list, error)) return;
    const auto text = platform::read_file(list, kMostOfAList);
    if (!text) return search.could_not("cannot read what is left of the rebase");
    std::istringstream lines(*text);
    for (std::string line; std::getline(lines, line);) { // "exec make test"
        std::istringstream words(line);
        std::string what;
        std::string command;
        words >> what;
        std::getline(words, command);
        if (what == "exec" || what == "x") search.add(program_in(command));
    }
}

// Submodules that are here. Git goes into them by itself, to see what changed or to
// get what is missing, and there their own settings count.
std::vector<std::string> projects_in(Search& search, const Project& project) {
    std::vector<std::string> out;
    if (project.git == fs::path(project.root)) return out; // no files, so no projects among them
    constexpr std::size_t kMost = 256u << 20; // two million files, which only the largest projects have
    const Reply reply = look(project.root, {.words = {"ls-files", "--stage", "-z"}, .most_output = kMost});
    if (!good(reply)) search.could_not("cannot read which files Git knows here");
    std::string_view rest = reply.output;
    while (!rest.empty()) {
        const std::string_view entry = rest.substr(0, rest.find('\0')); // "160000 1ad44f8... 0\tcakes"
        rest.remove_prefix(std::min(entry.size() + 1, rest.size()));
        if (!entry.starts_with("160000 ")) continue;
        std::string inner = project.root + "/" + std::string(entry.substr(std::min(entry.find('\t') + 1, entry.size())));
        std::error_code error; // what cannot be found is not here
        if (fs::exists(fs::path(inner) / ".git", error)) out.push_back(std::move(inner));
    }
    return out;
}

// A line can say that Git keeps a submodule somewhere else than usual.
std::vector<std::string> kept_elsewhere(const Project& project) {
    std::vector<std::string> out;
    for (const Setting& line : project.lines) {
        const fs::path place = fs::path(project.root) / line.value;
        if (line.key.starts_with("submodule.") && line.key.ends_with(".gitdir") && is_git_folder(place)) out.push_back(place.string());
    }
    return out;
}

// What Git keeps of a submodule stays when the folder of it is empty or gone, and a pull
// still gets what is new for it. The name can have "/" in it, and a stranger can hide one
// inside another, so this looks into every folder.
std::vector<std::string> kept_projects(Search& search, const Project& project) {
    std::vector<std::string> out = kept_elsewhere(project);
    const fs::path modules = project.git / "modules";
    std::error_code error;
    fs::recursive_directory_iterator entry(modules, error);
    if (is_missing(error)) return out; // nearly always
    for (; !error && entry != fs::recursive_directory_iterator(); entry.increment(error)) {
        std::error_code gone; // then Git does not find it either
        if (!entry->is_directory(gone)) continue;
        if (entry->is_symlink(gone)) search.could_not("does not follow the link " + search.place(entry->path()));
        else if (is_git_folder(entry->path())) out.push_back(entry->path().string());
    }
    if (error) search.could_not("cannot look at everything in " + search.place(modules));
    return out;
}

// Very old projects have a file for each server: "URL: ./server.git".
void add_from_old_files(const fs::path& folder, std::set<std::string>& addresses) {
    std::error_code error; // nearly always, because there is no such folder
    for (fs::directory_iterator entry(folder, error), end; !error && entry != end; entry.increment(error)) {
        const auto text = platform::read_start(entry->path(), 65536);
        std::istringstream lines(text ? *text : std::string());
        constexpr std::string_view kMark = "URL: ";
        for (std::string line; std::getline(lines, line);) addresses.insert(line.starts_with(kMark) ? line.substr(kMark.size()) : line);
    }
}

// Where this project is pulled from and pushed to.
std::set<std::string> addresses_of(Search& search, const Project& project) {
    std::set<std::string> out;
    // As Git uses them, after every rule in the settings: "origin\t./server.git (push)".
    const Reply reply = look(project.root, {.words = {"remote", "-v"}, .environment = project.there});
    if (!good(reply)) search.could_not("cannot read where this project is pushed to");
    std::istringstream lines(reply.output);
    for (std::string line; std::getline(lines, line);) {
        const std::size_t start = line.find('\t') + 1;
        out.insert(line.substr(start, line.rfind(" (") - start));
    }
    // A branch can have an address in the place of a name.
    for (const Setting& line : project.lines) {
        const bool of_a_branch = line.key.starts_with("branch.") && (line.key.ends_with(".remote") || line.key.ends_with(".pushremote"));
        if (of_a_branch || line.key == "remote.pushdefault") out.insert(line.value);
    }
    for (const char* folder : {"remotes", "branches"}) add_from_old_files(project.shared / folder, out);
    return out;
}

// A server can be a folder that came along. A push then starts the hooks in there.
std::vector<std::string> servers_in(Search& search, const Project& project) {
    std::vector<std::string> out;
    std::error_code error; // what cannot be found is not here
    const fs::path border = fs::weakly_canonical(search.root, error);
    for (std::string address : addresses_of(search, project)) {
        search.add(command_in_address(address));
        constexpr std::string_view kFile = "file://";
        if (address.starts_with(kFile)) address.erase(0, kFile.size());
        address.erase(address.find_last_not_of('/') + 1);
        if (address.empty()) continue;
        for (const char* end : {"", ".git"}) { // Git finds "server.git" for "./server" too
            const fs::path place = fs::weakly_canonical(fs::path(project.root) / (address + end), error);
            const bool is_repository = is_git_folder(place) || fs::exists(place / ".git", error);
            const bool came_along = std::mismatch(border.begin(), border.end(), place.begin(), place.end()).first == border.end();
            if (is_repository && came_along) out.push_back(place.string());
        }
    }
    return out;
}

Project open_project(const std::string& root, const fs::path& git) {
    Project out{.root = root, .git = git, .shared = git, .there = {}, .settings = {}, .lines = {}};
    // Git's own folder can belong to files that are gone, and then Git refuses to
    // answer in it. Told like this it does not look for them.
    if (git == fs::path(root)) out.there = {{"GIT_DIR", "."}, {"GIT_WORK_TREE", "."}};
    const auto first = platform::read_start(git / "commondir", 4096);
    if (first) out.shared = (git / first->substr(0, first->find_first_of("\r\n"))).lexically_normal();
    out.settings = Settings::of(root, out.there);
    out.lines = out.settings.only_here();
    return out;
}

void look_into(Search& search, const std::string& root) {
    fs::path git = git_folder(root);
    if (!is_git_folder(git) && is_git_folder(root)) git = root;
    std::error_code error; // then two names of one folder count twice, which does no harm
    const fs::path real = fs::weakly_canonical(git, error);
    if (!search.seen.insert(error ? git : real).second) return;
    // `.git` and not the folder: somebody may trust only that of their home folder.
    if (settings::is_trusted(fs::path(root) / ".git")) return;
    if (search.seen.size() > kMostProjects) return search.could_not("looks into " + std::to_string(kMostProjects) + " projects at most, and here are more");
    const Project project = open_project(root, git);
    if (!project.settings.readable()) return search.could_not("cannot read the settings of " + file_name(root));
    look_at_hooks(search, project);
    for (const Setting& line : project.lines) search.add(started_by(line));
    look_at_rebase(search, project);
    for (const std::string& inner : projects_in(search, project)) look_into(search, inner);
    // After those, because it finds the same ones again, and a yes for one of them holds.
    for (const std::string& inner : kept_projects(search, project)) look_into(search, inner);
    for (const std::string& inner : servers_in(search, project)) look_into(search, inner);
}

} // namespace

OwnPrograms own_programs(const std::string& root) {
    Search search{.root = root, .found = {}, .seen = {}};
    look_into(search, root);
    return std::move(search.found);
}

platform::Result<platform::Done> trust_programs(const std::string& root) {
    // For a home folder only Git's own folder in it: everything else there may have
    // come from anywhere.
    return settings::trust(settings::holds_home(root) ? fs::path(root) / ".git" : fs::path(root));
}

} // namespace guoi::git
