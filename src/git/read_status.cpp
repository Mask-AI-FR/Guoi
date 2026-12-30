#include "git/read_status.hpp"

#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "platform/files.hpp"
#include "project/order.hpp"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <unordered_set>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

// Takes the text up to a sign, and the sign, off the front.
std::string_view take(std::string_view& rest, char sign) {
    const std::size_t end = std::min(rest.find(sign), rest.size());
    const std::string_view part = rest.substr(0, end);
    rest.remove_prefix(std::min(end + 1, rest.size()));
    return part;
}

int number(std::string_view digits) {
    int out = 0;
    std::from_chars(digits.data(), digits.data() + digits.size(), out);
    return out;
}

void read_header(Listing& out, std::string_view line) {
    const std::string_view name = take(line, ' ');
    if (name == "branch.oid" && line != "(initial)") out.commit = line;
    if (name == "branch.head" && line != "(detached)") out.branch = line;
    if (name == "branch.upstream") out.upstream = line;
    if (name != "branch.ab") return;
    std::string_view ahead = take(line, ' ');
    if (ahead.starts_with('+')) ahead.remove_prefix(1);
    if (line.starts_with('-')) line.remove_prefix(1);
    out.counted = true;
    out.ahead = number(ahead);
    out.behind = number(line);
}

// "1 XY sub mH mI mW hH hI path", with a score before the path for "2", and
// "u XY sub m1 m2 m3 mW h1 h2 h3 path".
Entry read_entry(char kind, std::string_view line) {
    Entry out;
    const std::string_view letters = take(line, ' ');
    if (letters.size() == 2) {
        out.index = letters[0];
        out.disk = letters[1];
    }
    out.conflict = kind == 'u';
    out.own_project = take(line, ' ').starts_with('S');
    const int rest = kind == 'u' ? 7 : kind == '2' ? 6 : 5;
    for (int i = 0; i < rest; ++i) take(line, ' ');
    out.path = line;
    return out;
}

// Git itself never lists a name that leads out of the folder. A prepared list in
// a downloaded folder can, and undoing that "change" would move a file of yours.
bool stays_inside(std::string_view path) {
    if (path.starts_with('/')) return false;
    while (!path.empty()) {
        const std::string_view part = take(path, '/');
        if (part == ".." || part == ".git") return false;
    }
    return true;
}

// The settings of a folder can send Git to files somewhere else, in your home
// for example. Undoing, other branches and new commits would then write there.
// Empty: the files are here.
std::string other_folder(const std::string& root, const Settings& settings) {
    const std::string named = settings.value("core.worktree");
    if (named.empty()) return {}; // nearly always, so Git is asked only when it matters
    const Reply reply = look(root, {.words = {"rev-parse", "--show-toplevel"}});
    const std::string place = reply.output.substr(0, reply.output.find('\n'));
    std::error_code error;
    if (good(reply) && fs::equivalent(place, root, error)) return {};
    // Fails closed: a place that is not clearly this folder is another one.
    return place.empty() ? named : place;
}

std::string reason_to_stay_out(const std::string& root, const Settings& settings) {
    // Fails closed: without the settings we do not know which programs a
    // folder would have us run.
    if (!settings.readable()) return failure(settings.failure(), Doing::looking).words;
    const std::string place = other_folder(root, settings);
    if (place.empty()) return {};
    return "The settings of this project send Git to another folder: " + platform::shown(place) +
           ". Guoi stays out, because your files there could be changed. To use Git here, delete the line with worktree in the file .git/config.";
}

int count_unpushed(const std::string& root, const std::string& remote) {
    const Reply reply = look(root, {.words = {"rev-list", "--count", "HEAD", "--not", "--remotes=" + remote}});
    return good(reply) ? number(std::string_view(reply.output).substr(0, reply.output.find('\n'))) : 0;
}

std::vector<FileChange> to_files(const std::string& root, const Listing& listing, const std::unordered_map<std::string, Numbers>& numbers) {
    std::vector<FileChange> out;
    out.reserve(listing.entries.size());
    std::unordered_set<std::string_view> taken_out;
    for (const Entry& entry : listing.entries) {
        const auto what = what_happened(entry);
        // A file taken out of Git but kept in the folder comes a second time, as
        // a new one.
        if (!what || (entry.untracked && taken_out.contains(entry.path))) continue;
        if (*what == What::deleted) taken_out.insert(entry.path);
        FileChange change;
        change.path = root + "/" + entry.path;
        if (*what == What::renamed) change.from = root + "/" + entry.from;
        change.what = *what;
        change.own_project = entry.own_project;
        change.prepared = entry.prepared();
        if (const auto found = numbers.find(entry.path); found != numbers.end()) {
            change.added = found->second.added;
            change.removed = found->second.removed;
            change.binary = found->second.binary;
        }
        out.push_back(std::move(change));
    }
    sort_like_tree(out);
    return out;
}

Fresh ask_listing(const std::string& root, Environment environment) {
    Fresh out;
    // Submodules only count when they stand at another commit: looking into them
    // would run Git with settings of theirs that nobody checked.
    const Reply reply = look(root, {.words = {"status", "--porcelain=v2", "-z", "--branch", "--untracked-files=all", "--ignore-submodules=dirty", "--find-renames"},
                                    .environment = std::move(environment)});
    out.good = good(reply);
    if (out.good) out.listing = parse_listing(reply.output);
    else out.problem = failure(reply, Doing::looking).words;
    return out;
}

std::unordered_map<std::string, Numbers> ask_numbers(const std::string& root, const Listing& listing, Environment environment) {
    const bool any_known = std::any_of(listing.entries.begin(), listing.entries.end(), [](const Entry& entry) { return !entry.untracked; });
    if (!any_known || listing.commit.empty()) return {};
    // Git would also write the new dates of files into its list, although a look may
    // not: that takes the lock from a command in a terminal, and starts a hook.
    const Reply reply = look(root, {.words = {"-c", "diff.autoRefreshIndex=false", "diff", "--numstat", "-z", "--no-ext-diff", "--no-textconv", "--ignore-submodules=dirty", "--find-renames", "HEAD", "--"},
                                    .environment = std::move(environment)});
    // The list is right without the numbers too, so a failure only leaves them out.
    return good(reply) ? parse_numbers(reply.output) : std::unordered_map<std::string, Numbers>();
}

// Where we are, and how far from the server.
void fill_place(Status& out, const std::string& root, const Listing& listing, const Settings& settings) {
    out.commit = listing.commit;
    out.in_branch = !listing.branch.empty();
    out.branch = out.in_branch ? listing.branch : listing.commit.substr(0, 7);
    out.upstream = listing.upstream;
    out.ahead = listing.ahead;
    out.behind = listing.behind;
    out.remote = settings.remote_for(listing.branch);
    out.place = out.remote.empty() ? std::string() : settings.place_of(out.remote);
    out.source = settings.source_for(listing.branch);
    // Git counts from the branch this one follows. That says nothing about a
    // push when there is none, when it is gone from the server, or when push
    // goes to another server.
    const bool says_nothing = !listing.counted || settings.value("branch." + listing.branch + ".remote") != out.remote;
    const bool can_push = out.in_branch && !out.remote.empty() && !out.commit.empty();
    if (says_nothing && can_push) out.ahead = count_unpushed(root, out.remote);
    out.knows_author = settings.knows_author();
}

} // namespace

Listing parse_listing(std::string_view bytes) {
    Listing out;
    while (!bytes.empty()) {
        std::string_view line = take(bytes, '\0');
        if (line.size() < 3) continue;
        const char kind = line[0];
        line.remove_prefix(2);
        if (kind == '#') read_header(out, line);
        if (kind == '1' || kind == '2' || kind == 'u') out.entries.push_back(read_entry(kind, line));
        if (kind == '2') out.entries.back().from = take(bytes, '\0');
        // A folder here holds a repository of its own, which is shown apart.
        if (kind == '?' && !line.ends_with('/')) out.entries.push_back({.path = std::string(line), .untracked = true});
    }
    std::erase_if(out.entries, [](const Entry& entry) { return !stays_inside(entry.path) || !stays_inside(entry.from); });
    return out;
}

std::unordered_map<std::string, Numbers> parse_numbers(std::string_view bytes) {
    std::unordered_map<std::string, Numbers> out;
    while (!bytes.empty()) {
        std::string_view line = take(bytes, '\0');
        const std::string_view added = take(line, '\t');
        const std::string_view removed = take(line, '\t');
        const Numbers numbers{number(added), number(removed), added == "-"};
        if (!line.empty()) {
            out[std::string(line)] = numbers;
            continue;
        }
        take(bytes, '\0'); // a renamed file: the old name, then the new one
        out[std::string(take(bytes, '\0'))] = numbers;
    }
    return out;
}

// More branches than usual: the job is this list of all states a file has in Git.
std::optional<What> what_happened(const Entry& entry) {
    if (entry.conflict) return What::conflict;
    if (entry.untracked) return What::added;
    const bool new_there = entry.index == 'A' || entry.index == 'C' || entry.only_named();
    if (new_there && entry.disk == 'D') return std::nullopt;
    if (new_there) return What::added;
    if (entry.index == 'D' || entry.disk == 'D') return What::deleted;
    if (entry.index == 'R' || entry.disk == 'R') return What::renamed;
    return What::changed;
}

void sort_like_tree(std::vector<FileChange>& files) {
    const auto before = [](std::string_view a, std::string_view b) {
        while (true) {
            const std::size_t end_a = a.find('/');
            const std::size_t end_b = b.find('/');
            const bool folder_a = end_a != std::string_view::npos;
            const bool folder_b = end_b != std::string_view::npos;
            const std::string_view part_a = a.substr(0, end_a);
            const std::string_view part_b = b.substr(0, end_b);
            if (folder_a != folder_b) return folder_a;
            if (part_a != part_b) return project::comes_before(part_a, part_b);
            if (!folder_a) return false;
            a.remove_prefix(end_a + 1);
            b.remove_prefix(end_b + 1);
        }
    };
    std::sort(files.begin(), files.end(), [&before](const FileChange& a, const FileChange& b) {
        const bool first_a = a.what == What::conflict;
        const bool first_b = b.what == What::conflict;
        return first_a != first_b ? first_a : before(a.path, b.path);
    });
}

std::string mark_of(const std::string& busy) {
    if (busy == "merge") return "MERGE_HEAD";
    if (busy == "cherry-pick") return "CHERRY_PICK_HEAD";
    return busy == "revert" ? "REVERT_HEAD" : "REBASE_HEAD";
}

std::string unfinished(const std::string& root) {
    const fs::path place = git_folder(root);
    std::error_code error;
    if (fs::exists(place / "rebase-merge", error) || fs::exists(place / "rebase-apply", error)) return "rebase";
    for (const char* busy : {"merge", "cherry-pick", "revert"}) {
        if (fs::exists(place / mark_of(busy), error)) return busy;
    }
    return {};
}

std::string proposed_message(const std::string& root) {
    const auto text = platform::read_file(fs::path(git_folder(root)) / "MERGE_MSG", 65536);
    return text ? text->substr(0, text->find('\n')) : std::string();
}

std::string reason_to_stay_out(const std::string& root) { return reason_to_stay_out(root, Settings::of(root)); }

Fresh read_listing(const std::string& root) {
    const Settings settings = Settings::of(root);
    if (std::string reason = reason_to_stay_out(root, settings); !reason.empty()) return {.problem = std::move(reason)};
    return ask_listing(root, settings.without_own_filters());
}

Status read_status(const std::string& root) {
    Status out;
    const Settings settings = Settings::of(root);
    out.problem = reason_to_stay_out(root, settings);
    if (!out.problem.empty()) return out;
    const Environment environment = settings.without_own_filters();
    const Fresh fresh = ask_listing(root, environment);
    if (!fresh.good) {
        out.problem = fresh.problem;
        return out;
    }
    out.known = true;
    fill_place(out, root, fresh.listing, settings);
    out.busy = unfinished(root);
    if (!out.busy.empty()) out.proposed_message = proposed_message(root);
    out.files = to_files(root, fresh.listing, ask_numbers(root, fresh.listing, environment));
    return out;
}

} // namespace guoi::git
