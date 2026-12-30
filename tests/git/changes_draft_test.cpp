#include "git/changes_draft.hpp"

#include <doctest/doctest.h>

using namespace guoi::git;

namespace {

Status three_files() {
    Status out;
    out.files = {{.path = "/r/a"}, {.path = "/r/b"}, {.path = "/r/new", .what = What::added}};
    return out;
}

} // namespace

TEST_CASE("every file goes in until it is left out") {
    const Status status = three_files();
    Draft draft{.message = "Change"};
    CHECK(chosen_files(draft, status).size() == 3);
    CHECK(commit_button(draft, status, false).words == "Commit 3 files");
    draft.left_out.insert("/r/b");
    CHECK(chosen_files(draft, status) == std::vector<std::string>{"/r/a", "/r/new"});
    CHECK(commit_button(draft, status, false).words == "Commit 2 of 3 files");
}

TEST_CASE("the button says why it cannot be pressed") {
    const Status status = three_files();
    Draft draft;
    CHECK_FALSE(commit_button(draft, status, false).enabled);
    CHECK(commit_button(draft, status, false).tip == "Write what you changed first");
    draft.message = "Change";
    CHECK(commit_button(draft, status, false).enabled);
    CHECK_FALSE(commit_button(draft, status, true).enabled);
    draft.left_out = {"/r/a", "/r/b", "/r/new"};
    CHECK_FALSE(commit_button(draft, status, false).enabled);
    CHECK(commit_button(draft, status, false).tip == "Choose at least one file first");
}

TEST_CASE("a merge takes what Git has ready for it, other files stay a choice") {
    Status status = three_files();
    status.files.push_back({.path = "/r/both", .what = What::conflict, .prepared = true});
    status.files.push_back({.path = "/r/theirs", .what = What::added, .prepared = true});
    status.busy = "merge";
    const Draft draft{.message = "Join", .left_out = {"/r/a", "/r/new", "/r/both", "/r/theirs"}};
    CHECK(chosen_files(draft, status) == std::vector<std::string>{"/r/b", "/r/both", "/r/theirs"});
    CHECK(commit_button(draft, status, false).words == "Finish the merge");
}

TEST_CASE("going on with a rebase takes every file Git knows and no other, and needs no message") {
    Status status = three_files();
    status.busy = "rebase";
    const Draft draft{.left_out = {"/r/a"}};
    CHECK(chosen_files(draft, status) == std::vector<std::string>{"/r/a", "/r/b"});
    for (const FileChange& change : status.files) CHECK_FALSE(can_choose(status, change));
    CHECK(commit_button(draft, status, false).enabled);
}

TEST_CASE("a file that was left out and is gone is chosen again when it comes back") {
    Status status = three_files();
    Draft draft{.message = "Change", .left_out = {"/r/a", "/r/b"}};
    status.files.erase(status.files.begin());
    forget_gone_files(draft, status);
    CHECK(draft.left_out == std::set<std::string>{"/r/b"});
}
