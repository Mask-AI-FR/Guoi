// Going on with a merge, or something like it, that stopped because both sides
// changed the same lines. Also the start of a new repository.
#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"

#include <filesystem>
#include <fstream>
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

} // namespace

bool others_wait(const std::string& root, const std::string& busy) {
    const fs::path place = git_folder(root);
    std::ifstream held(place / (busy == "revert" ? "REVERT_HEAD" : "CHERRY_PICK_HEAD"));
    std::ifstream list(place / "sequencer" / "todo"); // "pick 1ad44f8 Sell cake", the one that stopped first
    std::string commit;
    std::string word;
    std::string first;
    if (!(held >> commit) || !(list >> word >> first)) return false;
    if (!commit.starts_with(first)) return false; // left behind by something nobody finished, maybe weeks ago
    std::getline(list, word);
    return static_cast<bool>(list >> word);
}

Outcome go_on(const std::string& root, std::vector<std::string> words, const std::string& done) {
    const Reply reply = tell(root, {.words = std::move(words), .seconds = kLongWork});
    if (reply.output.find("CONFLICT") != std::string::npos) return {false, "The next commit has places in conflict too. Open the files, choose what stays, then press the button."};
    if (!good(reply)) return failure(reply, Doing::finishing);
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
    std::vector<std::string> words = {"init", "--quiet"};
    if (Settings::of(folder).value("init.defaultbranch").empty()) words.emplace_back("--initial-branch=main");
    const Reply reply = tell(folder, {.words = std::move(words)});
    if (!good(reply)) return failure(reply, Doing::creating);
    return {true, "Git is on. Write a sentence and make the first commit."};
}

} // namespace guoi::git
