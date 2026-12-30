#include "git/changes_list.hpp"
#include "git/diff_view.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "open_folder.hpp"
#include "sandbox.hpp"

using namespace guoi;
using namespace guoi::git;

TEST_CASE("a changed file goes back, and the changed one is in the trash") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/src/a.txt", "saved\n");
    box.write(root + "/b.txt", "saved\n");
    box.commit_all(root);
    box.write(root + "/src/a.txt", "staged\n");
    box.git(root, {"add", "--all"});
    box.write(root + "/src/a.txt", "my work\n");
    box.write(root + "/b.txt", "other work\n");
    const Outcome outcome = undo_file(root, root + "/src/a.txt");
    CHECK(outcome.good);
    CHECK(outcome.words == "a.txt is as in your last commit again. Your version is in the trash.");
    CHECK(box.read(root + "/src/a.txt") == "saved\n");
    CHECK(box.in_trash("a.txt") == "my work\n");
    const Status status = read_status(root);
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].path == root + "/b.txt");
}

TEST_CASE("a new file goes to the trash, known to Git or not") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.commit_all(root);
    box.write(root + "/-new *.txt", "one\n");
    box.write(root + "/added.txt", "two\n");
    box.git(root, {"add", "added.txt"});
    CHECK(undo_file(root, root + "/-new *.txt").good);
    CHECK(undo_file(root, root + "/added.txt").good);
    CHECK(box.trash() == std::vector<std::string>{"-new *.txt", "added.txt"});
    CHECK(box.in_trash("added.txt") == "two\n");
    CHECK(read_status(root).files.empty());
}

TEST_CASE("a deleted file comes back") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.write(root + "/b.txt", "1\n");
    box.commit_all(root);
    fs::remove(root + "/a.txt");
    box.git(root, {"rm", "--quiet", "b.txt"});
    CHECK(undo_file(root, root + "/a.txt").words == "a.txt is back.");
    CHECK(undo_file(root, root + "/b.txt").good);
    CHECK(box.read(root + "/a.txt") == "1\n");
    CHECK(read_status(root).files.empty());
    CHECK(box.trash().empty());
}

TEST_CASE("a renamed file gets its old name and text back") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/old.txt", "one\ntwo\nthree\nfour\nfive\nsix\n");
    box.commit_all(root);
    box.git(root, {"mv", "old.txt", "new.txt"});
    box.write(root + "/new.txt", "one\ntwo\nthree\nfour\nfive\n6\n");
    CHECK(undo_file(root, root + "/new.txt").good);
    CHECK(box.read(root + "/old.txt") == "one\ntwo\nthree\nfour\nfive\nsix\n");
    CHECK_FALSE(fs::exists(root + "/new.txt"));
    CHECK(box.in_trash("new.txt") == "one\ntwo\nthree\nfour\nfive\n6\n");
    CHECK(read_status(root).files.empty());
}

TEST_CASE("without a trash nothing is undone") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "saved\n");
    box.commit_all(root);
    box.write(root + "/a.txt", "my work\n");
    box.write(box.path / "data", "a file where the trash should be");
    const Outcome outcome = undo_file(root, root + "/a.txt");
    CHECK_FALSE(outcome.good);
    CHECK(box.read(root + "/a.txt") == "my work\n");
}

TEST_CASE("undo works before the first commit") {
    const Sandbox box;
    const std::string root = box.repository("new");
    box.write(root + "/a.txt", "1\n");
    box.git(root, {"add", "a.txt"});
    CHECK(undo_file(root, root + "/a.txt").good);
    CHECK(read_status(root).files.empty());
    CHECK(box.in_trash("a.txt") == "1\n");
}

TEST_CASE("a project inside the project is not undone from here, and nobody is asked about it") {
    const Sandbox box;
    const std::string cake = box.repository("cake");
    box.write(cake + "/a.txt", "1\n");
    box.commit_all(cake);
    const std::string root = box.repository("shop");
    box.git(root, {"-c", "protocol.file.allow=always", "submodule", "--quiet", "add", cake, "cake"});
    box.commit_all(root);
    box.write(root + "/cake/a.txt", "2\n");
    box.git(root + "/cake", {"config", "user.name", "Ada Test"});
    box.git(root + "/cake", {"config", "user.email", "ada@example.org"});
    box.commit_all(root + "/cake");
    OpenFolder open(root, 560);
    if (!open.stage.works()) return;
    open.stage.click("cake");
    REQUIRE(open.stage.keyboard() == kChangesList);
    open.stage.press(keys::kDelete);
    open.rest();
    CHECK_FALSE(open.stage.shows("Undo your changes in cake?"));
    CHECK_MESSAGE(open.stage.shows("cake is a project of its own. Undo its changes there."), open.stage.words());

    DiffView difference(open.repositories.of(root + "/README.md"), root + "/cake", {});
    test::Stage page([&difference](bamboo::Ui& ui) { return difference.build(ui); }, 900, 300);
    platform::settle();
    page.draw();
    CHECK_MESSAGE(page.shows("This folder is a project of its own"), page.words());
    CHECK_MESSAGE(page.shows("It stands at another commit than before."), page.words());
    CHECK_FALSE(page.shows("Undo changes"));
}
