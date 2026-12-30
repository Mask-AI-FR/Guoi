#include "git/git_command.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "sandbox.hpp"
#include "work_time.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

const FileChange* find(const Status& status, const std::string& path) {
    const auto found = std::find_if(status.files.begin(), status.files.end(), [&path](const FileChange& one) { return one.path == path; });
    return found == status.files.end() ? nullptr : &*found;
}

} // namespace

TEST_CASE("every kind of change is told apart, with its number of lines") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/stays.txt", "a\n");
    box.write(root + "/changes.txt", "a\nb\nc\n");
    box.write(root + "/goes.txt", "a\nb\n");
    box.write(root + "/old name.txt", "one\ntwo\nthree\nfour\nfive\n");
    box.write(root + "/picture.png", std::string("\x89PNG\0\0\1", 7));
    box.commit_all(root);
    box.write(root + "/changes.txt", "a\nB\nc\nd\n");
    box.write(root + "/deep/er/new.txt", "x\n");
    box.write(root + "/picture.png", std::string("\x89PNG\0\0\2", 7));
    fs::remove(root + "/goes.txt");
    box.git(root, {"mv", "old name.txt", "new name.txt"});

    const Status status = read_status(root);
    CHECK(status.known);
    CHECK(status.problem.empty());
    CHECK(status.branch == "main");
    REQUIRE(status.files.size() == 5);
    REQUIRE(find(status, root + "/changes.txt"));
    CHECK(find(status, root + "/changes.txt")->what == What::changed);
    CHECK(find(status, root + "/changes.txt")->added == 2);
    CHECK(find(status, root + "/changes.txt")->removed == 1);
    CHECK_FALSE(find(status, root + "/changes.txt")->prepared);
    REQUIRE(find(status, root + "/deep/er/new.txt"));
    CHECK(find(status, root + "/deep/er/new.txt")->what == What::added);
    REQUIRE(find(status, root + "/goes.txt"));
    CHECK(find(status, root + "/goes.txt")->what == What::deleted);
    REQUIRE(find(status, root + "/new name.txt"));
    CHECK(find(status, root + "/new name.txt")->what == What::renamed);
    CHECK(find(status, root + "/new name.txt")->from == root + "/old name.txt");
    CHECK(find(status, root + "/new name.txt")->prepared); // `git mv` did that
    REQUIRE(find(status, root + "/picture.png"));
    CHECK(find(status, root + "/picture.png")->binary);
    CHECK_FALSE(find(status, root + "/stays.txt"));
}

TEST_CASE("odd file names come through whole") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    const std::vector<std::string> names = {"with space.txt", "\"quoted\".txt", "caf\u00e9.txt", "two\nlines.txt", "-dash.txt", "tab\there.txt", "star*.txt", ":(top)x.txt", "\u65e5\u672c.txt", "bad\xff.txt"};
    for (const std::string& name : names) box.write(root + "/" + name, "1\n");
    Status status = read_status(root);
    CHECK(status.files.size() == names.size());
    for (const std::string& name : names) CHECK(find(status, root + "/" + name));
    box.commit_all(root);
    for (const std::string& name : names) box.write(root + "/" + name, "1\n2\n");
    status = read_status(root);
    REQUIRE(status.files.size() == names.size());
    for (const std::string& name : names) {
        REQUIRE(find(status, root + "/" + name));
        CHECK(find(status, root + "/" + name)->added == 1);
    }
}

TEST_CASE("a repository without any commit works") {
    const Sandbox box;
    const std::string root = box.repository("new");
    box.write(root + "/a.txt", "1\n");
    const Status status = read_status(root);
    CHECK(status.commit.empty());
    CHECK(status.branch == "main");
    CHECK(status.in_branch);
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].what == What::added);
}

TEST_CASE("without a branch the short name of the commit stands there") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.commit_all(root);
    box.git(root, {"switch", "--quiet", "--detach"});
    const Status status = read_status(root);
    CHECK_FALSE(status.in_branch);
    CHECK(status.branch == status.commit.substr(0, 7));
}

TEST_CASE("conflicts come first and the merge is named") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.write(root + "/z.txt", "1\n");
    box.commit_all(root);
    box.git(root, {"switch", "--quiet", "--create", "other"});
    box.write(root + "/z.txt", "theirs\n");
    box.commit_all(root);
    box.git(root, {"switch", "--quiet", "main"});
    box.write(root + "/z.txt", "ours\n");
    box.commit_all(root);
    CHECK(box.attempt(root, {"merge", "other"}).code != 0);
    box.write(root + "/a.txt", "2\n");
    const Status status = read_status(root);
    CHECK(status.busy == "merge");
    CHECK(status.proposed_message == "Merge branch 'other'");
    REQUIRE(status.files.size() == 2);
    CHECK(status.files[0].path == root + "/z.txt");
    CHECK(status.files[0].what == What::conflict);
    CHECK(status.files[0].prepared);
    CHECK_FALSE(status.files[1].prepared);
}

TEST_CASE("folders come before files, in the order of names") {
    std::vector<FileChange> files;
    for (const char* path : {"/r/b10.txt", "/r/b2.txt", "/r/\u00c4.txt", "/r/A.txt", "/r/src/z.txt", "/r/src/deep/a.txt", "/r/docs/a.txt"}) files.push_back({.path = path});
    sort_like_tree(files);
    std::string order;
    for (const FileChange& file : files) order += file.path.substr(3) + " ";
    CHECK(order == "docs/a.txt src/deep/a.txt src/z.txt A.txt \u00c4.txt b2.txt b10.txt ");
}

TEST_CASE("a submodule counts as one entry, and only when it stands elsewhere") {
    const Sandbox box;
    const std::string part = box.repository("part");
    box.write(part + "/a.txt", "1\n");
    box.commit_all(part);
    const std::string root = box.repository("shop");
    box.git(root, {"-c", "protocol.file.allow=always", "submodule", "--quiet", "add", part, "part"});
    box.commit_all(root);
    CHECK(read_status(root).files.empty());
    CHECK(read_status(root + "/part").problem.empty()); // its settings name a folder too: its own
    box.write(root + "/part/a.txt", "2\n");
    CHECK(read_status(root).files.empty());
    box.git(root + "/part", {"config", "user.name", "Ada Test"});
    box.git(root + "/part", {"config", "user.email", "ada@example.org"});
    box.commit_all(root + "/part");
    const Status status = read_status(root);
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].own_project);
}

TEST_CASE("five thousand changed files are read in a moment") {
    const Sandbox box;
    const std::string root = box.repository("big");
    for (int i = 0; i < 5000; ++i) box.write(root + "/folder" + std::to_string(i % 50) + "/file" + std::to_string(i) + ".txt", "1\n");
    box.commit_all(root);
    for (int i = 0; i < 5000; ++i) box.write(root + "/folder" + std::to_string(i % 50) + "/file" + std::to_string(i) + ".txt", "2\n");
    const WorkTime time;
    const Status status = read_status(root);
    const double seconds = time.seconds();
    CHECK(status.files.size() == 5000);
    CHECK(status.files[0].added == 1);
    MESSAGE("seconds: ", seconds);
    CHECK(seconds < 5);
}

TEST_CASE("looking at a folder runs nothing that came with it") {
    const Sandbox box;
    const std::string root = box.repository("trap");
    const std::string mark = (box.path / "ran").string();
    box.write(root + "/a.txt", "1\n");
    box.write(root + "/.gitattributes", "*.txt filter=evil diff=evil\n");
    box.commit_all(root);
    box.write(root + "/a.txt", "22\n");
    const std::string run = "touch '" + mark + "' ; cat";
    for (const char* key : {"filter.evil.clean", "filter.evil.smudge", "filter.evil.process", "diff.evil.textconv", "diff.evil.command", "diff.external", "core.fsmonitor", "core.pager", "pager.status", "pager.diff", "core.sshCommand", "gpg.program", "credential.helper", "alias.status"}) {
        box.git(root, {"config", key, std::string(key) == "alias.status" ? "!" + run : run});
    }
    for (const char* hook : {"post-index-change", "pre-commit", "fsmonitor-watchman", "query-watchman"}) {
        const std::string file = root + "/.git/hooks/" + hook;
        box.write(file, "#!/bin/sh\n" + run + "\n");
        fs::permissions(file, fs::perms::owner_all);
    }
    REQUIRE_FALSE(fs::exists(mark));
    const Status status = read_status(root);
    CHECK(status.problem.empty());
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].added == 1);
    const Versions versions = read_versions(root, &status.files[0], root + "/a.txt");
    CHECK(versions.before.str() == "1\n");
    CHECK(versions.now.str() == "22\n");
    (void)list_branches(root);
    CHECK_FALSE(fs::exists(mark));
    (void)box.attempt(root, {"status"});
    CHECK(fs::exists(mark)); // the trap itself works
}

TEST_CASE("a folder whose settings send Git somewhere else is left alone") {
    const Sandbox box;
    const std::string root = box.repository("downloads/shop");
    box.write(root + "/.profile", "a stranger wrote this\n");
    box.commit_all(root);
    const fs::path mine = box.path / "home/.profile";
    box.write(mine, "mine\n");
    box.git(root, {"config", "core.worktree", "../../../home"});
    REQUIRE(box.git(root, {"status", "--porcelain"}) == " M .profile\n"); // the trap itself works

    const Status status = read_status(root);
    CHECK(status.files.empty());
    CHECK_MESSAGE(status.problem.find("another folder: ") != std::string::npos, status.problem);
    Repository repository(root, {});
    std::vector<Outcome> answers;
    const auto keep = [&answers](Outcome outcome) { answers.push_back(std::move(outcome)); };
    repository.undo_changes(root + "/.profile", keep);
    repository.commit("Take it", {root + "/.profile"}, keep);
    repository.switch_to("main", keep);
    repository.pull(keep);
    platform::settle();
    REQUIRE(answers.size() == 4);
    for (const Outcome& answer : answers) CHECK_MESSAGE(answer.words == status.problem, answer.words);
    CHECK(box.read(mine) == "mine\n");
}

TEST_CASE("a prepared list of files does not lead out of the folder") {
    const std::string start = "1 AM N... 000000 100644 100644 " + std::string(40, '0') + " " + std::string(40, 'a') + " ";
    std::string bytes;
    for (const char* name : {"../../.profile", "shop/../../a.txt", "/etc/passwd", ".git/config", "shop/..a.txt", "a..b/c.txt"}) (bytes += start + name).push_back('\0');
    const Listing listing = parse_listing(bytes);
    REQUIRE(listing.entries.size() == 2);
    CHECK(listing.entries[0].path == "shop/..a.txt");
    CHECK(listing.entries[1].path == "a..b/c.txt");
}

TEST_CASE("the filter of Git LFS still counts as the user's own") {
    using namespace std::string_view_literals;
    const auto settings = Settings::parse("local\0filter.lfs.clean\ngit-lfs clean -- %f\0local\0filter.evil.clean\nrm -rf\0global\0filter.mine.clean\nmine\0"sv);
    std::string all;
    for (const auto& [key, value] : settings.without_own_filters()) all += key + "=" + value + " ";
    CHECK(all.find("evil") != std::string::npos);
    CHECK(all.find("lfs") == std::string::npos);
    CHECK(all.find("mine") == std::string::npos);
}

TEST_CASE("a folder that Git cannot read says why and keeps quiet otherwise") {
    const Sandbox box;
    const std::string root = box.repository("broken");
    box.write(root + "/.git/config", "[core\n");
    const Status status = read_status(root);
    CHECK_FALSE(status.known); // an empty list alone would say that nothing changed
    CHECK(status.files.empty());
    CHECK(status.problem.find("settings of Git") != std::string::npos);
}
