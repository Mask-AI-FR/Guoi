#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <filesystem>
#include <unordered_set>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

constexpr double kHooksMayTake = 900; // seconds; some projects run all their tests in a hook

// What the user chose, as Git sees it now. Paths count from the root.
struct Chosen {
    std::vector<std::string> put_in;    // as they are on disk, gone ones too
    std::vector<std::string> fresh;     // Git does not know these yet; also in put_in
    std::vector<std::string> taken_out; // out of Git on purpose, but still in the folder
    [[nodiscard]] bool empty() const { return put_in.empty() && taken_out.empty(); }
};

bool on_disk(const std::string& root, const std::string& path) {
    std::error_code error;
    return fs::exists(fs::symlink_status(fs::path(root) / path, error));
}

bool is_among(const std::vector<std::string>& paths, const std::string& path) { return std::find(paths.begin(), paths.end(), path) != paths.end(); }

Chosen sort_out(const std::string& root, const Listing& listing, const std::vector<std::string>& paths) {
    Chosen out;
    std::unordered_set<std::string> wanted;
    for (const std::string& path : paths) wanted.insert(inside(root, path));
    std::unordered_set<std::string> kept;
    const auto leave = [&](const std::string& path) {
        if (!on_disk(root, path)) return out.put_in.push_back(path);
        out.taken_out.push_back(path);
        kept.insert(path);
    };
    for (const Entry& entry : listing.entries) {
        // A file that left Git but not the folder is listed a second time as new.
        if (!wanted.contains(entry.path) || kept.contains(entry.path)) continue;
        if (entry.index == 'D') {
            leave(entry.path);
            continue;
        }
        if (!entry.from.empty() && (entry.index == 'R' || entry.disk == 'R')) leave(entry.from);
        out.put_in.push_back(entry.path);
        if (entry.untracked) out.fresh.push_back(entry.path);
    }
    return out;
}

// Git leaves these lines around both versions of a place in conflict.
bool has_conflict_lines(const std::string& path) {
    const auto bytes = platform::read_file(path);
    if (!bytes) return false;
    const auto line_starts_with = [&bytes](std::string_view sign) {
        return bytes->starts_with(sign) || bytes->find("\n" + std::string(sign)) != std::string::npos;
    };
    return line_starts_with("<<<<<<< ") && line_starts_with(">>>>>>> ");
}

Words with_paths(std::vector<std::string> words, const std::vector<std::string>& paths) {
    words.insert(words.end(), {"--pathspec-from-file=-", "--pathspec-file-nul"});
    return {.words = std::move(words), .input = path_list(paths)};
}

std::vector<std::string> commit_words(const std::string& message) {
    // The message is taken as typed: "#12 fixed" must not count as a remark.
    return {"commit", "--quiet", "--cleanup=whitespace", "--message=" + message};
}

std::string null_separated(const std::vector<std::string>& paths) {
    std::string out;
    for (const std::string& path : paths) (out += path).push_back('\0');
    return out;
}

// `git commit --only` takes every file as it is on disk, so it would put a file
// back into Git that was taken out but kept in the folder, a file with
// passwords for example. This makes the same commit from a list of its own.
Reply commit_with_own_list(const std::string& root, const std::string& message, const Chosen& chosen) {
    const std::string list = git_folder(root) + "/guoi-index";
    const Environment own = {{"GIT_INDEX_FILE", list}};
    std::error_code ignored; // a list left behind is only a few bytes, and is written anew each time
    // A link with this name in a downloaded folder would send the list to another file.
    fs::remove(list, ignored);
    Reply reply = tell(root, {.words = {"read-tree", "HEAD"}, .environment = own});
    if (good(reply)) reply = tell(root, {.words = {"update-index", "--add", "--remove", "-z", "--stdin"}, .input = null_separated(chosen.put_in), .environment = own});
    if (good(reply)) reply = tell(root, {.words = {"update-index", "--force-remove", "-z", "--stdin"}, .input = null_separated(chosen.taken_out), .environment = own});
    if (good(reply)) reply = tell(root, {.words = commit_words(message), .environment = own, .seconds = kHooksMayTake});
    fs::remove(list, ignored);
    if (!good(reply)) return reply;
    std::vector<std::string> all = chosen.put_in;
    all.insert(all.end(), chosen.taken_out.begin(), chosen.taken_out.end());
    (void)tell(root, with_paths({"reset", "--quiet"}, all)); // the commit is made; `status` shows when this failed
    return reply;
}

Reply commit_chosen(const std::string& root, const std::string& message, const Chosen& chosen) {
    if (!chosen.taken_out.empty()) return commit_with_own_list(root, message, chosen);
    if (!chosen.fresh.empty()) {
        if (Reply reply = tell(root, with_paths({"add", "--intent-to-add"}, chosen.fresh)); !good(reply)) return reply;
    }
    std::vector<std::string> words = commit_words(message);
    words.emplace_back("--only");
    Words commit = with_paths(std::move(words), chosen.put_in);
    commit.seconds = kHooksMayTake;
    Reply reply = tell(root, std::move(commit));
    // New files must not stay half known to Git after a commit that was refused.
    if (!good(reply) && !chosen.fresh.empty()) (void)tell(root, with_paths({"reset", "--quiet"}, chosen.fresh));
    return reply;
}

bool project_checks_commits(const std::string& root) {
    const Reply reply = tell(root, {.words = {"rev-parse", "--git-path", "hooks"}});
    const fs::path place = fs::path(root) / reply.output.substr(0, reply.output.find('\n'));
    std::error_code error;
    return fs::exists(place / "pre-commit", error) || fs::exists(place / "commit-msg", error);
}

std::string why_refused(const std::string& root, const Reply& reply) {
    const std::string words = failure(reply, Doing::committing).words;
    const bool unknown = words.starts_with("The commit did not work.");
    if (!unknown || !project_checks_commits(root)) return words;
    return "A check of this project stopped the commit. It says: " + said(reply.errors.empty() ? reply.output : reply.errors);
}

// Git refuses to commit a part of a merge: all of it goes in, and of the other
// files those that were chosen.
Outcome prepare_unfinished(const std::string& root, const Listing& listing, const Chosen& chosen) {
    std::vector<std::string> stage = chosen.fresh;
    for (const Entry& entry : listing.entries) {
        if (entry.untracked || (!entry.conflict && entry.disk == '.')) continue; // chosen new ones are in already
        if (entry.prepared() || is_among(chosen.put_in, entry.path)) stage.push_back(entry.path);
    }
    if (stage.empty()) return {true, {}}; // without a name Git would take every file there is
    const Reply reply = tell(root, with_paths({"add", "--all"}, stage));
    return good(reply) ? Outcome{true, {}} : failure(reply, Doing::committing);
}

Outcome commit_unfinished(const std::string& root, const std::string& busy, const std::string& message) {
    // Solving can leave nothing of a commit that is picked or taken back. Git then
    // waits until it is told to leave that one out. Only a merge may be empty.
    const bool nothing_left = busy != "merge" && good(look(root, {.words = {"diff", "--cached", "--quiet", "--no-ext-diff", "HEAD", "--"}}));
    if (nothing_left) return go_on(root, {busy, "--skip"}, "Nothing was left to commit. Everything is finished here.");
    const bool others = others_wait(root, busy);
    const Reply reply = tell(root, {.words = commit_words(message), .seconds = kHooksMayTake});
    if (!good(reply)) return {false, why_refused(root, reply)};
    return others ? go_on(root, {busy, "--continue"}, "All commits are saved") : Outcome{true, "Commit saved"};
}

} // namespace

std::vector<std::string> still_in_conflict(const std::string& root, const Listing& listing) {
    std::vector<std::string> out;
    for (const Entry& entry : listing.entries) {
        if (entry.conflict && has_conflict_lines(root + "/" + entry.path)) out.push_back(entry.path);
    }
    return out;
}

std::string inside(const std::string& root, const std::string& path) {
    return path.size() > root.size() + 1 && path.starts_with(root) && path[root.size()] == '/' ? path.substr(root.size() + 1) : path;
}

Outcome commit_files(const std::string& root, const std::string& message, const std::vector<std::string>& paths) {
    if (message.find_first_not_of(" \t\r\n") == std::string::npos) return {false, "First write what you changed."};
    if (!Settings::of(root).knows_author()) return {false, "Git needs your name and e-mail first."};
    const Fresh fresh = read_listing(root);
    if (!fresh.good) return {false, fresh.problem};
    const Chosen chosen = sort_out(root, fresh.listing, paths);
    const std::string busy = unfinished(root); // when it says something, Git takes no single files
    std::vector<std::string> open = still_in_conflict(root, fresh.listing);
    // `git stash pop` leaves files in conflict too, without a merge.
    if (busy.empty()) std::erase_if(open, [&chosen](const std::string& path) { return !is_among(chosen.put_in, path); });
    if (!open.empty()) return {false, names(open) + (open.size() == 1 ? " still has" : " still have") + " places in conflict. " + how_to_solve(open, "commit")};
    if (!busy.empty()) {
        const Outcome ready = prepare_unfinished(root, fresh.listing, chosen);
        return ready.good ? commit_unfinished(root, busy, message) : ready;
    }
    if (chosen.empty()) return {false, "Nothing to commit. These files are already saved."};
    const Reply reply = commit_chosen(root, message, chosen);
    if (!good(reply)) return {false, why_refused(root, reply)};
    return {true, "Commit saved"};
}

Outcome write_author(const std::string& root, const std::string& name, const std::string& email) {
    if (name.find_first_not_of(" \t") == std::string::npos) return {false, "Write your name first."};
    if (email.find('@') == std::string::npos) return {false, "Write your e-mail first. It has an @ in it."};
    for (const auto& [key, value] : {std::pair{"user.name", name}, std::pair{"user.email", email}}) {
        const Reply reply = tell(root, {.words = {"config", "--local", key, value}});
        if (!good(reply)) return {false, "Your name could not be saved. Git says: " + said(reply.errors)};
    }
    return {true, "Git knows you now"};
}

} // namespace guoi::git
