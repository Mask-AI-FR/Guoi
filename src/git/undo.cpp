#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <filesystem>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

bool in_last_commit(const std::string& root, const std::string& path) {
    return good(look(root, {.words = {"cat-file", "-e", "HEAD:" + path}}));
}

Words with_path(std::vector<std::string> words, const std::string& path) {
    words.insert(words.end(), {"--pathspec-from-file=-", "--pathspec-file-nul"});
    return {.words = std::move(words), .input = path_list({path})};
}

// Git does not follow a link to a folder, so what lies behind one is not the file
// it speaks of. It can be one of yours, outside of the project.
bool behind_a_link(const std::string& root, const std::string& path) {
    fs::path place = root;
    std::error_code error;
    for (const fs::path& part : fs::path(path).parent_path()) {
        place /= part;
        if (fs::is_symlink(fs::symlink_status(place, error))) return true;
    }
    return false;
}

// Puts one path back as the last commit has it, or takes it away when that has
// none. What is on disk goes to the trash first; without that nothing happens.
Outcome put_back(const std::string& root, const std::string& path, bool known_to_git) {
    const fs::path place = fs::path(root) / path;
    const bool saved = in_last_commit(root, path);
    std::error_code error;
    const bool there = fs::exists(fs::symlink_status(place, error)) && !behind_a_link(root, path);
    if (there) {
        const auto kept = saved ? platform::copy_to_trash(place) : platform::move_to_trash(place);
        if (!kept) return {false, file_name(path) + " stays as it is. " + kept.reason() + "."};
    }
    if (saved) {
        const Reply reply = tell(root, with_path({"restore", "--source=HEAD", "--staged", "--worktree"}, path));
        if (!good(reply)) return failure(reply, Doing::undoing);
        return {true, there ? file_name(path) + " is as in your last commit again. Your version is in the trash." : file_name(path) + " is back."};
    }
    if (known_to_git) {
        const Reply reply = tell(root, with_path({"reset", "--quiet"}, path));
        if (!good(reply)) return failure(reply, Doing::undoing);
    }
    return {true, file_name(path) + " is in the trash."};
}

} // namespace

Outcome undo_file(const std::string& root, const std::string& path) {
    const Fresh fresh = read_listing(root);
    if (!fresh.good) return {false, fresh.problem};
    const std::string wanted = inside(root, path);
    const auto& entries = fresh.listing.entries;
    const auto entry = std::find_if(entries.begin(), entries.end(), [&wanted](const Entry& one) { return one.path == wanted; });
    if (entry == entries.end()) return {true, file_name(path) + " has no changes."};
    if (entry->own_project) return {false, file_name(path) + " is a project of its own. Undo its changes there."};
    const Outcome out = put_back(root, entry->path, !entry->untracked);
    if (!out.good || entry->from.empty() || entry->index == 'C') return out;
    const Outcome old_name = put_back(root, entry->from, true);
    return old_name.good ? Outcome{true, file_name(entry->from) + " has its old name and text again. Your version is in the trash."} : old_name;
}

} // namespace guoi::git
