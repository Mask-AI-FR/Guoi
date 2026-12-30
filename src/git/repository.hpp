// Git, through the git program on this computer. Every question runs on a
// helper thread and answers on the window thread.
#pragma once

#include "text/text.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::git {

enum class What { changed, added, deleted, renamed, conflict };

struct FileChange {
    std::string path; // full
    std::string from; // the old path of a renamed file
    What what = What::changed;
    int added = 0;    // lines
    int removed = 0;
    bool binary = false;
    bool own_project = false; // a folder with a repository of its own (a submodule)
    bool prepared = false;    // Git has it ready for the next commit, or it is in conflict: the end of a merge takes it along
    friend bool operator==(const FileChange&, const FileChange&) = default;
};

struct Status {
    // False until Git answered for the first time, and while it cannot answer and
    // there is no list from before: then nobody may say that nothing changed.
    bool known = false;
    std::string problem;   // why Git could not answer the last time, for the screen
    std::string commit;    // the last commit; empty when there was none yet
    std::string branch;    // or a short commit when no branch is checked out
    bool in_branch = true;
    std::string upstream;  // "origin/main", empty when the branch was never pushed
    std::string remote;    // where push() goes: "origin"; empty when there is no such place
    std::string place;     // the same for people: "GitHub", or the name when nothing better is known
    std::string source;    // where pull() asks, for people; not `place` in a copy of somebody's project
    int ahead = 0;         // commits to push
    int behind = 0;        // commits to pull, as far as the last pull or push could see
    bool knows_author = true; // Git has a name and an e-mail to write into commits
    std::string busy;      // "merge", "rebase", "cherry-pick", "revert": started and not finished
    std::string proposed_message; // what Git would write for the commit that ends it
    std::vector<FileChange> files; // conflicts first, then as in the tree of files
    friend bool operator==(const Status&, const Status&) = default;
};

// What would help next. The screen offers it as a button beside the words.
enum class Next { none, pull, commit, make_branch, push_as_new };

struct Outcome {
    bool good = false;
    std::string words; // what happened, or what went wrong and how to go on
    Next next = Next::none;
};

struct Branch {
    std::string name;
    std::string remote; // "origin" when it is only there; going to it brings it here
};

// The two texts of one changed file.
struct Versions {
    text::Text before; // the last commit
    text::Text now;    // on disk
    bool binary = false;
    bool too_big = false;     // neither text is there then
    std::string problem;      // why one of them could not be read; neither is there then
    bool was_there = true;    // false: a new file
    bool is_there = true;     // false: a deleted one
    std::string only;         // both texts are equal, and this is what did change
};

class Repository {
public:
    // `root` is a folder with .git in it. `changed` runs on the window thread
    // when status() has news.
    Repository(std::string root, std::function<void()> changed);
    ~Repository();
    Repository(const Repository&) = delete;
    Repository& operator=(const Repository&) = delete;

    [[nodiscard]] const std::string& root() const;
    [[nodiscard]] std::string name() const; // the folder's name
    [[nodiscard]] const Status& status() const;
    void refresh(); // cheap to call often: calls close together become one
    [[nodiscard]] const FileChange* change_of(const std::string& path) const;

    using Answer = std::function<void(Outcome)>;
    // The commands below that let Git start programs ask first when this folder
    // brought some along, once for each folder. After "Not now" no answer comes, and
    // everything is as if nobody had pressed the button.
    void versions(const std::string& path, std::function<void(Versions)> answer);
    // Commits these files as they are on disk, new and deleted ones included.
    // What else was prepared for a commit stays as it is. While a merge is not
    // finished, every changed file goes in: Git takes a merge whole or not at all.
    void commit(const std::string& message, const std::vector<std::string>& paths, Answer answer);
    // Puts a file back as it was in the last commit; a new file goes to the
    // trash. The changed file goes there too, so nothing is ever lost.
    void undo_changes(const std::string& path, Answer answer);
    // The name and e-mail Git writes into commits, for this repository only.
    void set_author(const std::string& name, const std::string& email, Answer answer);
    void branches(std::function<void(std::vector<std::string>)> answer); // newest first
    void all_branches(std::function<void(std::vector<Branch>)> answer);  // those only on a server at the end
    void switch_to(const std::string& branch, Answer answer);
    void create_branch(const std::string& name, Answer answer);
    void push(Answer answer);
    void push_as_new(Answer answer); // as a new branch there, under the name it has here
    void pull(Answer answer);
    // For what status().busy names: go on after the conflicts are solved, or go
    // back to where it was before it started.
    void finish(Answer answer);
    void give_up(Answer answer);
    // True while one of the commands above works.
    [[nodiscard]] bool working() const;
    // What that command does, for the screen: "Pushing". Empty: none works.
    [[nodiscard]] std::string doing() const;

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::git
