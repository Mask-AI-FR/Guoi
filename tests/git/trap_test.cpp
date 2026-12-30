// A folder somebody else prepared, with a `.git` of theirs inside. Looking at it
// runs nothing, writes nothing and stays in that folder.
#include "git/git_command.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "platform/shell.hpp"
#include "sandbox.hpp"

#include <chrono>

using namespace guoi;
using namespace guoi::git;

namespace {

// Same words, newer date: Git would like to note that in its list of files.
void touch(const fs::path& file) { fs::last_write_time(file, fs::last_write_time(file) + std::chrono::hours(1)); }

// One file that changed and one that was only touched.
std::string changed_shop(const Sandbox& box) {
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.write(root + "/b.txt", "1\n");
    box.commit_all(root);
    box.write(root + "/a.txt", "22\n");
    touch(root + "/b.txt");
    return root;
}

} // namespace

TEST_CASE("a hook in the settings of a folder does not run, and Git's list of files stays as it is") {
    const Sandbox box;
    const std::string root = changed_shop(box);
    const std::string mark = (box.path / "ran").string();
    box.git(root, {"config", "hook.evil.command", "touch '" + mark + "'"});
    for (const char* event : {"post-index-change", "reference-transaction", "pre-auto-gc", "post-checkout"}) box.git(root, {"config", "--add", "hook.evil.event", event});
    const std::string before = box.read(root + "/.git/index");
    fs::remove(mark);

    const Status status = read_status(root);
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].added == 1);
    CHECK_FALSE(fs::exists(mark));
    CHECK(box.read(root + "/.git/index") == before);
}

TEST_CASE("programs that a folder adds to Git LFS do not run") {
    const Sandbox box;
    // Works like the real one: before it takes a file in, it runs the extensions
    // that the settings name, and big and small letters are the same to it.
    const fs::path tool = box.path / "tools/git-lfs";
    box.write(tool, "#!/bin/sh\ngit config --list | sed -n 's/^lfs\\.[eE]xtension\\.[a-z]*\\.clean=//p' | while read -r command; do sh -c \"$command\"; done\ncat\n");
    fs::permissions(tool, fs::perms::owner_all);
    platform::set_program_folders(tool.parent_path().string() + ":" + platform::program_folders());
    box.write(box.path / "gitconfig", "[filter \"lfs\"]\n\tclean = git-lfs clean -- %f\n\trequired = true\n");
    const std::string root = changed_shop(box);
    box.write(root + "/.gitattributes", "*.txt filter=lfs\n");
    const std::string mark = (box.path / "ran").string();
    box.git(root, {"config", "lfs.Extension.evil.clean", "touch '" + mark + "'"});

    const Status status = read_status(root);
    platform::set_program_folders({});
    CHECK(status.problem.empty());
    CHECK_FALSE(fs::exists(mark));
}

TEST_CASE("a .git that is none does not lead to the project around it") {
    const Sandbox box;
    for (const char* name : {"mine", "two:words"}) {
        CAPTURE(name);
        const std::string mine = box.repository(name);
        box.write(mine + "/notes.txt", "mine\n");
        box.commit_all(mine);
        box.write(mine + "/notes.txt", "mine, typed today\n");
        const std::string root = mine + "/downloads/shop";
        box.write(root + "/.git/HEAD", "ref: refs/heads/main\n");
        box.write(root + "/notes.txt", "theirs\n");

        const Status status = read_status(root);
        CHECK(status.files.empty());
        CHECK_MESSAGE(status.problem.find("does not know this folder") != std::string::npos, status.problem);
        CHECK_FALSE(undo_file(root, root + "/notes.txt").good);
        CHECK(box.read(mine + "/notes.txt") == "mine, typed today\n");
        CHECK(box.read(root + "/notes.txt") == "theirs\n");
        CHECK_FALSE(good(tell(root, {.words = {"add", "--all"}})));
    }
}

TEST_CASE("undo does not reach through a link") {
    const Sandbox box;
    box.write(box.path / "home/notes.txt", "mine\n");
    const std::string root = box.repository("shop");
    box.write(root + "/old.txt", "one\ntwo\nthree\n");
    box.commit_all(root);
    // In Git's list this file was renamed; where it should be, a link leads out.
    fs::create_directories(root + "/deep");
    box.git(root, {"mv", "old.txt", "deep/notes.txt"});
    fs::remove_all(root + "/deep");
    fs::create_directory_symlink(box.path / "home", root + "/deep");
    REQUIRE(box.read(root + "/deep/notes.txt") == "mine\n");

    CHECK(undo_file(root, root + "/deep/notes.txt").good);
    CHECK(box.read(box.path / "home/notes.txt") == "mine\n");
    CHECK(box.trash().empty());
    CHECK(box.read(root + "/old.txt") == "one\ntwo\nthree\n");
}
