// Going on with a merge, or something like it, that stopped because both sides
// changed the same lines. Also the start of a new repository.
#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "platform/files.hpp"

#include <filesystem>
#include <sstream>
#include <utility>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

constexpr double kLongWork = 900; // seconds

Outcome go_on_with_rebase(const std::string& root) {
    const Fresh fresh = read_listing(root);
    if (!fresh.good) return {false, fresh.problem};
    const std::vector<std::string> open = still_in_conflict(root, fresh.listing);
    if (!open.empty()) return {false, names(open) + (open.size() == 1 ? " still has" : " still have") + " places in conflict. " + how_to_solve(open, "go on")};
    std::vector<std::string> stage;
    for (const Entry& entry : fresh.listing.entries) {
        if (entry.conflict || (!entry.untracked && entry.disk != '.')) stage.push_back(entry.path);
    }
    if (!stage.empty()) {
        const Reply added = tell(root, {.words = {"add", "--all", "--pathspec-from-file=-", "--pathspec-file-nul"}, .input = path_list(stage)});
        if (!good(added)) return failure(added, Doing::finishing);
    }
    return go_on(root, {"rebase", "--continue"}, "Done. Your commits are on top of the new ones.");
}

// The commits Git picks, or takes back, in one go: the one that stopped, then the
// ones that wait behind it.
std::vector<std::string> commits_in_a_row(const std::string& root) {
    std::vector<std::string> out;
    const auto list = platform::read_start(fs::path(git_folder(root)) / "sequencer" / "todo", 65536);
    if (!list) return out;
    std::istringstream lines(*list);
    for (std::string line; std::getline(lines, line);) { // "pick 1ad44f8 Sell cake"
        std::istringstream words(line);
        std::string what;
        std::string commit;
        words >> what >> commit;
        // A downloaded folder can bring its own list, and these end up in a command
        // for the terminal. So only what looks like the number of a commit counts.
        const bool is_number = !commit.empty() && commit.find_first_not_of("0123456789abcdef") == std::string::npos;
        if (is_number && (what == "pick" || what == "revert")) out.push_back(commit);
    }
    return out;
}

// When a commit in the row could not even begin, Git leaves it out without a word
// once it is told to go on. So Git forgets the row here, and the person gets the
// command that brings in what is left. Open: when that fails, only the reason is said.
Outcome with_a_way_out(const std::string& root, const std::string& busy, std::vector<std::string> left, Outcome stopped) {
    if (left.empty() || !unfinished(root).empty() || !good(tell(root, {.words = {busy, "--quit"}}))) return stopped;
    stopped.words += " Then run git " + busy;
    for (const std::string& commit : left) stopped.words += " " + commit;
    stopped.words += " in the terminal.";
    return stopped;
}

} // namespace

bool others_wait(const std::string& root, const std::string& busy) {
    const auto held = platform::read_start(fs::path(git_folder(root)) / mark_of(busy), 64);
    const std::vector<std::string> row = commits_in_a_row(root);
    // A row that begins with another commit was left behind, maybe weeks ago, by
    // something nobody finished.
    return held && row.size() > 1 && held->starts_with(row.front());
}

Outcome go_on(const std::string& root, std::vector<std::string> words, const std::string& done) {
    const std::string busy = words.front();
    const std::vector<std::string> row = commits_in_a_row(root);
    const Reply reply = tell(root, {.words = std::move(words), .seconds = kLongWork});
    if (reply.output.find("CONFLICT") != std::string::npos) return {false, "The next commit has places in conflict too. Open the files, choose what stays, then press the button."};
    if (!good(reply)) {
        std::vector<std::string> left = commits_in_a_row(root);
        if (left == row && !left.empty()) left.erase(left.begin()); // that one is done, Git only did not get to the next
        return with_a_way_out(root, busy, std::move(left), failure(reply, Doing::finishing));
    }
    if (unfinished(root).empty()) return {true, done};
    // A rebase can be told to stop at a commit, so that somebody can change it.
    return {true, "Git stopped at the next commit, as it was told to. Press the button to go on."};
}

Outcome finish_started(const std::string& root) {
    const std::string busy = unfinished(root);
    if (busy.empty()) return {true, "Everything is finished here."};
    if (busy == "rebase") return go_on_with_rebase(root);
    return commit_files(root, proposed_message(root), {});
}

Outcome make_repository(const std::string& folder) {
    // The folder can have a part of a `.git` already, with hooks in it. Nobody was asked
    // about those yet.
    std::vector<std::string> words = {"-c", "core.hooksPath=/dev/null", "-c", "hook.reference-transaction.enabled=false", "init", "--quiet"};
    if (Settings::of(folder).value("init.defaultbranch").empty()) words.emplace_back("--initial-branch=main");
    const Reply reply = tell(folder, {.words = std::move(words)});
    if (!good(reply)) return failure(reply, Doing::creating);
    return {true, "Git is on. Write a sentence and make the first commit."};
}

} // namespace guoi::git
