#include "git/read_status.hpp"
#include "git/work.hpp"
#include "sandbox.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

// "M a.txt|D b.txt|": what the last commit did.
std::string last_commit(const Sandbox& box, const std::string& root) {
    std::string out = box.git(root, {"-c", "core.quotePath=false", "show", "--name-status", "--format=", "--find-renames"});
    std::replace(out.begin(), out.end(), '\t', ' ');
    std::replace(out.begin(), out.end(), '\n', '|');
    return out;
}

std::string staged(const Sandbox& box, const std::string& root) { return box.git(root, {"diff", "--cached", "--name-only"}); }

std::string with_two_files(const Sandbox& box, const std::string& name = "shop") {
    const std::string root = box.repository(name);
    box.write(root + "/a.txt", "1\n");
    box.write(root + "/b.txt", "1\n");
    box.commit_all(root);
    return root;
}

} // namespace

TEST_CASE("only the chosen files are committed, as they are on disk") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.write(root + "/a.txt", "staged\n");
    box.git(root, {"add", "a.txt"});
    box.write(root + "/a.txt", "newest\n");
    box.write(root + "/b.txt", "2\n");
    box.write(root + "/c.txt", "new\n");
    const Outcome outcome = commit_files(root, "Change a and add c", {root + "/a.txt", root + "/c.txt"});
    CHECK(outcome.good);
    CHECK(last_commit(box, root) == "M a.txt|A c.txt|");
    CHECK(box.git(root, {"show", "HEAD:a.txt"}) == "newest\n");
    CHECK(box.git(root, {"log", "-1", "--format=%s"}) == "Change a and add c\n");
    const Status status = read_status(root);
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].path == root + "/b.txt");
}

TEST_CASE("what else was prepared for a commit stays prepared") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.write(root + "/b.txt", "2\n");
    box.write(root + "/new.txt", "2\n");
    box.git(root, {"add", "b.txt", "new.txt"});
    box.write(root + "/a.txt", "2\n");
    CHECK(commit_files(root, "Only a", {root + "/a.txt"}).good);
    CHECK(last_commit(box, root) == "M a.txt|");
    CHECK(staged(box, root) == "b.txt\nnew.txt\n");
}

TEST_CASE("deleted and renamed files are committed whole") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/old.txt", "one\ntwo\nthree\nfour\n");
    box.write(root + "/gone.txt", "1\n");
    box.write(root + "/removed.txt", "1\n2\n");
    box.commit_all(root);
    box.git(root, {"mv", "old.txt", "new.txt"});
    fs::remove(root + "/gone.txt");
    box.git(root, {"rm", "--quiet", "removed.txt"});
    CHECK(commit_files(root, "Tidy", {root + "/new.txt", root + "/gone.txt", root + "/removed.txt"}).good);
    CHECK(last_commit(box, root) == "D gone.txt|R100 old.txt new.txt|D removed.txt|");
    CHECK(read_status(root).files.empty());
}

TEST_CASE("a file taken out of Git but kept in the folder leaves Git and stays on disk") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.write(root + "/other.txt", "something else\n");
    box.git(root, {"add", "other.txt"});
    box.git(root, {"rm", "--quiet", "--cached", "a.txt"});
    box.write(root + "/b.txt", "2\n");
    CHECK(commit_files(root, "Forget a", {root + "/a.txt", root + "/b.txt"}).good);
    CHECK(last_commit(box, root) == "D a.txt|M b.txt|");
    CHECK(box.read(root + "/a.txt") == "1\n");
    CHECK(staged(box, root) == "other.txt\n");
    CHECK_FALSE(fs::exists(root + "/.git/guoi-index"));
}

TEST_CASE("the first commit works, and files with odd names too") {
    const Sandbox box;
    const std::string root = box.repository("new");
    const std::vector<std::string> names = {"with space.txt", "\"q\".txt", "caf\u00e9.txt", "two\nlines.txt", "-dash.txt", "*.txt", ":(top)x.txt", "[a].txt"};
    std::vector<std::string> paths;
    for (const std::string& name : names) {
        box.write(root + "/" + name, "1\n");
        paths.push_back(root + "/" + name);
    }
    box.write(root + "/left out.txt", "1\n");
    CHECK(commit_files(root, "Start", paths).good);
    const Status status = read_status(root);
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].path == root + "/left out.txt");
}

TEST_CASE("a message is kept as typed") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.write(root + "/a.txt", "2\n");
    CHECK(commit_files(root, "#12 is fixed\n\nWith \"quotes\" and a second part", {root + "/a.txt"}).good);
    CHECK(box.git(root, {"log", "-1", "--format=%B"}) == "#12 is fixed\n\nWith \"quotes\" and a second part\n\n");
}

TEST_CASE("without a message or an author nothing is committed, and the words say why") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.write(root + "/a.txt", "2\n");
    CHECK_FALSE(commit_files(root, "  \n", {root + "/a.txt"}).good);
    box.git(root, {"config", "--unset", "user.email"});
    CHECK_FALSE(read_status(root).knows_author);
    const Outcome refused = commit_files(root, "Change", {root + "/a.txt"});
    CHECK_FALSE(refused.good);
    CHECK(refused.words == "Git needs your name and e-mail first.");
    CHECK_FALSE(write_author(root, "Ada", "no address").good);
    CHECK(write_author(root, "Ada", "ada@example.org").good);
    CHECK(read_status(root).knows_author);
    CHECK(commit_files(root, "Change", {root + "/a.txt"}).good);
    CHECK(box.read(box.path / "gitconfig").find("ada") == std::string::npos);
}

TEST_CASE("a check of the project can stop a commit, and then nothing is half done") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    const std::string hook = root + "/.git/hooks/pre-commit";
    box.write(hook, "#!/bin/sh\necho 'a.txt: the line is too long' >&2\nexit 1\n");
    fs::permissions(hook, fs::perms::owner_all);
    box.write(root + "/a.txt", "2\n");
    box.write(root + "/c.txt", "new\n");
    const Outcome outcome = commit_files(root, "Change", {root + "/a.txt", root + "/c.txt"});
    CHECK_FALSE(outcome.good);
    CHECK(outcome.words.find("a.txt: the line is too long") != std::string::npos);
    CHECK(outcome.words.starts_with("A check of this project"));
    CHECK(staged(box, root).empty());
    CHECK(read_status(root).files.size() == 2);
}

TEST_CASE("a merge is committed whole, and only once every place is solved") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.git(root, {"switch", "--quiet", "--create", "other"});
    box.write(root + "/a.txt", "theirs\n");
    box.write(root + "/from other.txt", "1\n");
    box.commit_all(root);
    box.git(root, {"switch", "--quiet", "main"});
    box.write(root + "/a.txt", "ours\n");
    box.commit_all(root);
    CHECK(box.attempt(root, {"merge", "other"}).code != 0);

    const Outcome too_early = commit_files(root, "Join", {root + "/a.txt"});
    CHECK_FALSE(too_early.good);
    CHECK(too_early.words == "a.txt still has places in conflict. Open it, choose what stays, then commit.");
    box.write(root + "/a.txt", "both\n");
    box.write(root + "/not asked.txt", "1\n");
    CHECK(finish_started(root).good);
    CHECK(box.git(root, {"log", "-1", "--format=%s"}) == "Merge branch 'other'\n");
    CHECK(box.git(root, {"show", "HEAD:a.txt"}) == "both\n");
    const Status status = read_status(root);
    CHECK(status.busy.empty());
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].path == root + "/not asked.txt");
}

TEST_CASE("work that has no part in a merge goes in only when it is chosen") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.git(root, {"switch", "--quiet", "--create", "other"});
    box.write(root + "/a.txt", "theirs\n");
    box.commit_all(root);
    box.git(root, {"switch", "--quiet", "main"});
    box.write(root + "/a.txt", "ours\n");
    box.commit_all(root);
    box.write(root + "/b.txt", "half done\n");
    CHECK(box.attempt(root, {"merge", "other"}).code != 0);
    box.write(root + "/a.txt", "both\n");
    SUBCASE("left out") {
        CHECK(commit_files(root, "Join", {root + "/a.txt"}).good);
        CHECK(box.git(root, {"show", "HEAD:b.txt"}) == "1\n");
        CHECK(read_status(root).files.size() == 1);
    }
    SUBCASE("chosen") {
        CHECK(commit_files(root, "Join", {root + "/a.txt", root + "/b.txt"}).good);
        CHECK(box.git(root, {"show", "HEAD:b.txt"}) == "half done\n");
        CHECK(read_status(root).files.empty());
    }
    CHECK(box.git(root, {"show", "HEAD:a.txt"}) == "both\n");
    CHECK(read_status(root).busy.empty());
}

TEST_CASE("a file with both versions still in it is not committed, also without a merge") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.write(root + "/a.txt", "put aside\n");
    box.git(root, {"stash", "--quiet"});
    box.write(root + "/a.txt", "newer\n");
    box.commit_all(root);
    CHECK(box.attempt(root, {"stash", "pop"}).code != 0);
    REQUIRE(read_status(root).busy.empty());
    box.write(root + "/b.txt", "2\n");
    const Outcome refused = commit_files(root, "Both", {root + "/a.txt", root + "/b.txt"});
    CHECK_FALSE(refused.good);
    CHECK(refused.words == "a.txt still has places in conflict. Open it, choose what stays, then commit.");
    CHECK(commit_files(root, "Only b", {root + "/b.txt"}).good);
    CHECK(last_commit(box, root) == "M b.txt|");
    box.write(root + "/a.txt", "both\n");
    CHECK(commit_files(root, "Solved", {root + "/a.txt"}).good);
    CHECK(box.git(root, {"show", "HEAD:a.txt"}) == "both\n");
    CHECK(read_status(root).files.empty());
}

TEST_CASE("a rebase in conflict can be finished") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.git(root, {"switch", "--quiet", "--create", "mine"});
    box.write(root + "/a.txt", "mine\n");
    box.commit_all(root, "Mine");
    box.git(root, {"switch", "--quiet", "main"});
    box.write(root + "/a.txt", "main\n");
    box.commit_all(root, "Main");
    box.git(root, {"switch", "--quiet", "mine"});
    CHECK(box.attempt(root, {"rebase", "main"}).code != 0);
    CHECK(read_status(root).busy == "rebase");
    CHECK_FALSE(finish_started(root).good);
    box.write(root + "/a.txt", "both\n");
    const Outcome outcome = finish_started(root);
    INFO(outcome.words);
    CHECK(outcome.good);
    CHECK(box.git(root, {"log", "-2", "--format=%s"}) == "Mine\nMain\n");
    CHECK(read_status(root).branch == "mine");
}

TEST_CASE("a lock that another program holds for a moment is waited for") {
    const Sandbox box;
    const std::string root = with_two_files(box);
    box.write(root + "/a.txt", "2\n");
    box.write(root + "/.git/index.lock", "");
    platform::in_background([root] {
        ::usleep(300'000);
        fs::remove(root + "/.git/index.lock");
    });
    CHECK(commit_files(root, "Change", {root + "/a.txt"}).good);
}
