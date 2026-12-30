// Going back from a merge, or something like it, that stopped in the middle. Git
// then takes away what was typed since, without a word. Here that goes to the
// trash first, and what has nothing to do with the merge stays where it is.
#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <optional>
#include <set>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

constexpr double kLongWork = 900; // seconds

using Names = std::set<std::string>;

// The files that are not the same on both sides, or nothing when Git cannot tell.
// One side given: the other one is the disk.
std::optional<Names> different(const std::string& root, const std::vector<std::string>& sides) {
    std::vector<std::string> words = {"diff", "--name-only", "--no-renames", "--no-ext-diff", "-z"};
    words.insert(words.end(), sides.begin(), sides.end());
    words.emplace_back("--"); // these are versions, even when a file has such a name
    const Reply reply = look(root, {.words = std::move(words), .environment = Settings::of(root).without_own_filters()});
    if (!good(reply)) return std::nullopt;
    Names out;
    for (std::string_view rest = reply.output; !rest.empty();) {
        const std::string_view name = rest.substr(0, rest.find('\0'));
        rest.remove_prefix(std::min(name.size() + 1, rest.size()));
        out.emplace(name);
    }
    return out;
}

struct InTheWay {
    std::vector<std::string> typed; // gone after going back, so a copy goes to the trash first
    std::vector<std::string> later; // of these, typed in after `git add`: Git refuses to go back over them
    std::vector<std::string> apart; // in Git's list, but not part of the merge
};

// Git writes down what it wrote itself before it stopped, as AUTO_MERGE, and right
// after that the mark of what stopped. `git stash pop` writes that note anew, and so
// does a `git merge` that could not begin, this time with the typed lines inside.
// So it only counts when the mark came just after it: 0.1 to 0.7 ms as a rule, and
// 93 ms with 1,500 files in conflict.
bool note_is_from_the_stop(const std::string& root, const std::string& busy) {
    const fs::path place = git_folder(root);
    std::error_code missing;
    const auto note = fs::last_write_time(place / "AUTO_MERGE", missing);
    if (missing) return false;
    const auto mark = fs::last_write_time(place / mark_of(busy), missing);
    return !missing && note <= mark && mark - note < std::chrono::seconds(1);
}

// What stopped, and what that note says about it.
struct Stop {
    bool puts_back_all = false;  // a rebase does, all others only the files in Git's list
    std::optional<Names> typed;  // different from the note; nothing without one that counts
    std::optional<Names> merged; // what the note has otherwise than the last commit
};

Stop look_at_stop(const std::string& root, const std::string& busy) {
    Stop out{.puts_back_all = busy == "rebase"};
    if (!note_is_from_the_stop(root, busy)) return out;
    out.typed = different(root, {"AUTO_MERGE"});
    out.merged = different(root, {"HEAD", "AUTO_MERGE"});
    return out;
}

bool stays_as_it_is(const Entry& entry, const Stop& stop) { return entry.untracked || (!entry.prepared() && !stop.puts_back_all); }

bool is_apart(const Entry& entry, const Stop& stop) {
    if (entry.only_named()) return true;
    return !stop.puts_back_all && !entry.conflict && stop.merged && !stop.merged->contains(entry.path);
}

// What is different from Git's note was typed. Without one that counts everything
// that changed does: a copy too many is better than a line too few.
InTheWay in_the_way(const Listing& listing, const Stop& stop) {
    InTheWay out;
    for (const Entry& entry : listing.entries) {
        if (stays_as_it_is(entry, stop)) continue;
        if (is_apart(entry, stop)) {
            out.apart.push_back(entry.path);
            if (!entry.from.empty()) out.apart.push_back(entry.from);
            continue;
        }
        if (stop.typed && !stop.typed->contains(entry.path)) continue;
        out.typed.push_back(entry.path);
        if (!stop.puts_back_all && !entry.conflict && entry.disk != '.') out.later.push_back(entry.path);
    }
    return out;
}

// False for a file that was deleted, and for a folder: that is a project of its
// own, and Git leaves it as it is.
bool can_be_copied(const std::string& root, const std::string& path) {
    std::error_code error;
    const auto kind = fs::symlink_status(fs::path(root) / path, error).type();
    return kind != fs::file_type::not_found && kind != fs::file_type::directory;
}

Outcome clear_the_way(const std::string& root, const InTheWay& way) {
    const auto told = [&root](std::vector<std::string> words, const std::vector<std::string>& paths) {
        if (paths.empty()) return Outcome{true, {}};
        words.insert(words.end(), {"--pathspec-from-file=-", "--pathspec-file-nul"});
        const Reply reply = tell(root, {.words = std::move(words), .input = path_list(paths)});
        return good(reply) ? Outcome{true, {}} : failure(reply, Doing::finishing);
    };
    const Outcome out = told({"reset", "--quiet"}, way.apart);
    return out.good ? told({"add", "--all"}, way.later) : out;
}

std::string where_it_is(const std::vector<std::string>& kept) {
    if (kept.empty()) return {};
    return kept.size() == 1 ? " Your version of " + names(kept) + " is in the trash." : " Your versions of " + names(kept) + " are in the trash.";
}

} // namespace

Outcome give_up_started(const std::string& root) {
    const std::string busy = unfinished(root);
    if (busy.empty()) return {true, "Everything is finished here."};
    const Fresh fresh = read_listing(root);
    if (!fresh.good) return {false, fresh.problem};
    InTheWay way = in_the_way(fresh.listing, look_at_stop(root, busy));
    std::erase_if(way.typed, [&root](const std::string& path) { return !can_be_copied(root, path); });
    for (const std::string& file : way.typed) {
        // Closed: without a copy nothing is given up.
        if (const auto kept = platform::copy_to_trash(fs::path(root) / file); !kept) return {false, "Nothing was changed. " + kept.reason() + "."};
    }
    if (const Outcome clear = clear_the_way(root, way); !clear.good) return clear;
    const Words abort{.words = {busy, "--abort"}, .seconds = kLongWork};
    Reply reply = tell(root, abort);
    // Beside a list of commits that nobody finished picking long ago, the first
    // time only takes away that list.
    if (good(reply) && !unfinished(root).empty()) reply = tell(root, abort);
    if (!good(reply)) return failure(reply, Doing::finishing);
    return {true, "Everything is as it was before." + where_it_is(way.typed)};
}

} // namespace guoi::git
