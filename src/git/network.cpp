// Push and pull. Both use the keys and passwords Git already has; none is ever
// asked for, shown or kept here.
#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"

#include <algorithm>
#include <charconv>

namespace guoi::git {

namespace {

constexpr double kSlowServer = 1200; // seconds, for a big project on a slow line

std::string first_line(const Reply& reply) { return good(reply) ? reply.output.substr(0, reply.output.find('\n')) : std::string(); }

int number_of(const Reply& reply) {
    int out = 0;
    const std::string line = first_line(reply);
    std::from_chars(line.data(), line.data() + line.size(), out);
    return out;
}

// The branch we are in, where it goes, and where new commits come from.
struct Way {
    std::string branch;
    std::string remote;    // push goes there
    std::string place;     // the same, for people
    std::string source;    // new commits come from there, for people
    std::string follows;   // "refs/heads/main", the branch they come from; empty when there is none yet
    std::string push_rule; // what the user told Git about push; empty: nothing
    bool other_name = false; // it follows a branch of another name on the server it is pushed to
    bool own_way = false;    // the user told Git how to join commits from both sides
};

Way find_way(const std::string& root) {
    Way out;
    out.branch = first_line(look(root, {.words = {"symbolic-ref", "--quiet", "--short", "HEAD"}}));
    const Settings settings = Settings::of(root);
    const std::string branch = "branch." + out.branch + ".";
    out.remote = settings.remote_for(out.branch);
    out.place = settings.place_of(out.remote);
    out.source = settings.source_for(out.branch);
    out.follows = settings.value(branch + "merge");
    out.push_rule = settings.value("push.default");
    // A list of names for this server counts more than any rule.
    const bool as_told = out.push_rule == "upstream" || out.push_rule == "tracking" || out.push_rule == "current" || !settings.value("remote." + out.remote + ".push").empty();
    out.other_name = !as_told && settings.value(branch + "remote") == out.remote && !out.follows.empty() && branch_of(out.follows) != out.branch;
    for (const std::string& key : {std::string("pull.rebase"), std::string("pull.ff"), branch + "rebase"}) out.own_way = out.own_way || !settings.value(key).empty();
    return out;
}

std::string last_commit(const std::string& root) { return first_line(look(root, {.words = {"rev-parse", "--quiet", "--verify", "HEAD"}})); }

std::vector<std::string> files_in_conflict(const std::string& root) {
    std::vector<std::string> out;
    for (const Entry& entry : read_listing(root).listing.entries) {
        if (entry.conflict) out.push_back(entry.path);
    }
    return out;
}

Outcome not_in_branch() { return {false, "You are not in a branch. Make a new branch first, then try again.", Next::make_branch}; }

// Why nothing can be pushed from here. Good when it can.
Outcome ready_to_push(const std::string& root, const Way& way) {
    if (way.branch.empty()) return not_in_branch();
    if (way.remote.empty()) return {false, "This project is only on this computer. It has no server to push to yet."};
    if (last_commit(root).empty()) return {false, "There is nothing to push yet. Make a commit first."};
    return {true, {}};
}

Outcome push_with(const std::string& root, const Way& way, std::vector<std::string> words) {
    const int waiting = number_of(look(root, {.words = {"rev-list", "--count", "HEAD", "--not", "--remotes=" + way.remote}}));
    const Reply reply = tell(root, {.words = std::move(words), .seconds = kSlowServer});
    if (!good(reply)) return failure(reply, Doing::pushing, way.place);
    return {true, waiting > 0 ? "Pushed " + count(waiting, "commit", "commits") + " to " + way.place + "." : "Everything is on " + way.place + "."};
}

std::vector<std::string> words_for_new(const Way& way) { return {"push", "--quiet", "--set-upstream", "--end-of-options", way.remote, "HEAD:refs/heads/" + way.branch}; }

} // namespace

Outcome push_branch(const std::string& root) {
    const Way way = find_way(root);
    if (Outcome ready = ready_to_push(root, way); !ready.good) return ready;
    // A branch that belongs nowhere yet gets a place of its own.
    if (way.follows.empty()) return push_with(root, way, words_for_new(way));
    // A branch made from the server's main follows that main. Its commits would
    // land there, half done and for everybody, so this is asked first.
    if (way.other_name) {
        const std::string other = branch_of(way.follows);
        return {false, way.branch + " follows " + other + " on " + way.place + ". Push it as a new branch, so " + other + " stays as it is.", Next::push_as_new};
    }
    // Where it goes is Git's to know. Two old rules are left out: they push all
    // branches at once, or none, and this is about the one on screen.
    std::vector<std::string> words = {"push", "--quiet", "--end-of-options", way.remote};
    if (way.push_rule == "matching" || way.push_rule == "nothing") words.insert(words.begin(), {"-c", "push.default=simple"});
    return push_with(root, way, std::move(words));
}

Outcome push_as_new_branch(const std::string& root) {
    const Way way = find_way(root);
    if (Outcome ready = ready_to_push(root, way); !ready.good) return ready;
    return push_with(root, way, words_for_new(way));
}

Outcome pull_branch(const std::string& root) {
    const Way way = find_way(root);
    if (way.branch.empty()) return not_in_branch();
    if (way.remote.empty()) return {false, "This project is only on this computer. There is no server to get commits from."};
    if (way.follows.empty()) return {false, "This branch was never pushed, so there is nothing to get."};
    const std::string before = last_commit(root);
    std::vector<std::string> words = {"-c", "core.quotePath=false", "pull", "--quiet", "--no-edit"};
    // Joining both sides keeps every commit as it was made. Whoever told Git to
    // do it another way gets that.
    if (!way.own_way) words.emplace_back("--no-rebase");
    const Reply reply = tell(root, {.words = std::move(words), .seconds = kSlowServer});
    const int fetched = before.empty() ? 0 : number_of(look(root, {.words = {"rev-list", "--count", "@{upstream}", "--not", before}}));
    if (!good(reply)) {
        const std::vector<std::string> open = files_in_conflict(root);
        if (open.empty()) return failure(reply, Doing::pulling, way.source);
        const std::string then = unfinished(root) == "rebase" ? "go on" : "commit";
        return {false, "The new commits are here, but " + names(open) + (open.size() == 1 ? " was" : " were") + " changed on both sides. " + how_to_solve(open, then)};
    }
    if (before == last_commit(root)) return {true, "You already have the newest commits."};
    return {true, fetched > 0 ? "Got " + count(fetched, "new commit", "new commits") + " from " + way.source + "." : "You have the newest commits now."};
}

} // namespace guoi::git
