// The list of changes, used the way a person does.
#include "bakery.hpp"
#include "git/changes_list.hpp"
#include "git/changes_state.hpp"
#include "git/plain_words.hpp"
#include "open_folder.hpp"
#include "settings/trust.hpp"
#include "support/seen.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

std::string last_message(const std::string& root) { return Sandbox::git(root, {"log", "-1", "--format=%s"}); }
std::string commits(const std::string& root) { return Sandbox::git(root, {"rev-list", "--count", "HEAD"}); }
std::string changed(const std::string& root) { return Sandbox::git(root, {"status", "--porcelain"}); }

} // namespace

TEST_CASE("the button waits for a sentence, then one click saves the changed files") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    CHECK(open.stage.shows("Commit 2 files"));

    open.stage.click("Commit 2 files");
    open.rest();
    CHECK(commits(root) == "1\n");
    open.stage.hover("Commit 2 files");
    open.stage.wait(1);
    CHECK(open.stage.shows("First write what you changed"));

    open.write_message("Round the prices");
    open.stage.click("Commit 2 files");
    open.rest();
    CHECK(last_message(root) == "Round the prices\n");
    CHECK(changed(root).empty());
    CHECK_MESSAGE(open.stage.shows("Commit saved."), open.stage.words());
    CHECK_FALSE(open.stage.shows("Commit 2 files"));
    // The pointer still rests where the button was, and nothing hangs there.
    open.stage.wait(1);
    open.stage.draw();
    CHECK_FALSE(open.stage.shows("Git is still working"));
}

TEST_CASE("a file without its tick stays out of the commit") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    open.click_tick("orders.py");
    REQUIRE(open.stage.shows("Commit 1 of 2 files"));
    CHECK(open.asked.empty()); // the tick is not the row
    // Its name is paler now, but it can be read: that of "faint" is measured in the test of the colours.
    CHECK(test::painted_in(bamboo::detail::frame(), "orders.py", look::tokens().faint));
    CHECK(test::painted_in(bamboo::detail::frame(), "prices.py", look::tokens().soft));
    open.click_tick("prices.py");
    CHECK(open.stage.shows("Commit")); // nothing is chosen
    open.stage.click("Commit");
    open.rest();
    CHECK(commits(root) == "1\n");
    open.click_tick("prices.py");
    open.stage.click("Commit 1 of 2 files");
    open.rest();
    CHECK(commits(root) == "2\n");
    CHECK(changed(root) == " M shop/orders.py\n");
    CHECK(open.stage.shows("What did you change?")); // empty again, for the next one
    // What was left out stays left out: it may be something that never goes in.
    open.write_message("Add a receipt");
    CHECK_FALSE(open.stage.shows("Commit 1 file"));
    open.click_tick("orders.py");
    open.stage.click("Commit 1 file");
    open.rest();
    CHECK(changed(root).empty());
}

TEST_CASE("Ctrl+Enter saves, from the sentence and from the list") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    open.stage.press(keys::kEnter, keys::kCtrl);
    open.rest();
    CHECK(last_message(root) == "Round the prices\n");

    Sandbox::write(root + "/README.md", "# The bakery\n");
    open.look_again();
    open.write_message("Name it");
    open.stage.click("README.md"); // a look at the file does not end the writing
    CHECK(open.stage.keyboard() == "commit message");
    open.stage.press(keys::kTab); // to the button
    open.stage.press(keys::kTab);
    CHECK(open.stage.keyboard() == "changes list");
    open.stage.press(keys::kEnter, keys::kCtrl);
    open.rest();
    CHECK(last_message(root) == "Name it\n");
}

TEST_CASE("the arrow keys walk through the files and show them, Space takes one out") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.stage.click("orders.py");
    REQUIRE(open.asked == std::vector<std::string>{root + "/shop/orders.py"});
    CHECK(open.stage.keyboard() == "changes list");
    open.stage.press(keys::kDown);
    CHECK(open.asked.size() == 1); // a held key runs past files without asking for each
    open.stage.press(keys::kDown); // there are only two
    open.stage.wait(1);
    REQUIRE(open.asked.size() == 2);
    CHECK(open.asked.back() == root + "/shop/prices.py");
    open.stage.press(keys::kEnter); // again: now the difference gets the keyboard
    CHECK(open.asked.size() == 3);
    open.stage.press(' ');
    CHECK(open.stage.shows("Commit 1 of 2 files"));
    open.stage.press(' ');
    CHECK(open.stage.shows("Commit 2 files"));
}

TEST_CASE("from an empty message the arrow keys go into the list, from a sentence they do not") {
    const Sandbox box;
    OpenFolder open(make_bakery(box));
    if (!open.stage.works()) return;
    open.changes.focus_message();
    open.stage.draw();
    REQUIRE(open.stage.keyboard() == kMessageField);
    open.stage.press(keys::kEnter);
    CHECK(open.stage.shows("What did you change?")); // still empty: no blank first line
    open.stage.press(keys::kDown);
    CHECK(open.stage.keyboard() == kChangesList);
    open.stage.wait(0.2f);
    REQUIRE(open.asked.size() == 1);
    open.stage.press(keys::kDown);
    open.stage.wait(0.2f);
    REQUIRE(open.asked.size() == 2);
    CHECK(open.asked[0] != open.asked[1]);
    open.write_message("Round the prices");
    open.stage.press(keys::kUp);
    CHECK(open.stage.keyboard() == kMessageField);
}

TEST_CASE("a project without a name asks for it once, then saves") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::git(root, {"config", "--unset", "user.name"});
    Sandbox::git(root, {"config", "--unset", "user.email"});
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    open.stage.click("Commit 2 files");
    open.rest();
    CHECK(commits(root) == "1\n");
    REQUIRE_MESSAGE(open.stage.shows("Your name"), open.stage.words());
    CHECK(open.stage.keyboard() == "author name");
    open.stage.type("Ada Baker");
    open.stage.press(keys::kTab);
    CHECK(open.stage.keyboard() == "author email");
    open.stage.type("ada@example.org");
    open.stage.press(keys::kEnter);
    open.rest();
    open.rest();
    CHECK(Sandbox::git(root, {"log", "-1", "--format=%an %ae %s"}) == "Ada Baker ada@example.org Round the prices\n");
    CHECK_FALSE(open.stage.shows("Your name"));
}

TEST_CASE("after a commit it offers to push, and says when that is done") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::git(box.path, {"init", "--quiet", "--bare", "server.git"});
    Sandbox::git(root, {"remote", "add", "origin", (box.path / "server.git").string()});
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    open.stage.click("Commit 2 files");
    open.rest();
    // The first commit of the project was never pushed either.
    REQUIRE_MESSAGE(open.stage.shows("Commit saved. 2 commits are only on this computer."), open.stage.words());
    open.stage.click("Push 2 commits");
    open.rest();
    CHECK_MESSAGE(open.stage.shows("Pushed 2 commits to origin."), open.stage.words());
    CHECK(Sandbox::git(box.path / "server.git", {"log", "-1", "--format=%s", "main"}) == "Round the prices\n");

    Sandbox::write(root + "/shop/prices.py", "BREAD = 1\n");
    open.look_again();
    open.write_message("Only bread is left");
    open.stage.click("Commit 1 file");
    open.rest();
    CHECK_MESSAGE(open.stage.shows("Commit saved. Push it to origin?"), open.stage.words());
}

TEST_CASE("a branch that follows another one is pushed as a new branch, after a word about it") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    const std::string server = (box.path / "server.git").string();
    Sandbox::git(box.path, {"init", "--quiet", "--bare", server});
    Sandbox::git(root, {"remote", "add", "origin", server});
    Sandbox::git(root, {"push", "--quiet", "--set-upstream", "origin", "main"});
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake", "origin/main"});
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.write_message("Prices for cake");
    open.stage.click("Commit 2 files");
    open.rest();
    REQUIRE_MESSAGE(open.stage.click("Push 1 commit"), open.stage.words());
    open.rest();
    CHECK_MESSAGE(open.stage.shows("cake follows main on origin."), open.stage.words());
    REQUIRE_MESSAGE(open.stage.click("Push as new branch"), open.stage.words());
    open.rest();
    CHECK_MESSAGE(open.stage.shows("Pushed 1 commit to origin."), open.stage.words());
    CHECK(Sandbox::git(server, {"log", "-1", "--format=%s", "cake"}) == "Prices for cake\n");
    CHECK(Sandbox::git(server, {"rev-list", "--count", "main"}) == "1\n");
}

TEST_CASE("one button starts Git in a folder that has none") {
    const Sandbox box;
    const std::string plain = (box.path / "plain").string();
    Sandbox::write(plain + "/letter.txt", "Hello\n");
    OpenFolder open(plain);
    if (!open.stage.works()) return;
    REQUIRE(open.stage.shows("This folder is not saved in Git yet"));
    open.stage.click("Start with Git");
    open.rest();
    open.rest();
    CHECK_MESSAGE(open.stage.shows("letter.txt"), open.stage.words());
    CHECK(open.stage.shows("new"));
}

TEST_CASE("several projects in one folder: the row at the top goes from one to the next") {
    const Sandbox box;
    const std::string bread = box.repository("street/bread");
    const std::string fish = box.repository("street/fish");
    Sandbox::write(bread + "/oven.txt", "hot\n");
    Sandbox::commit_all(bread);
    Sandbox::write(fish + "/ice.txt", "cold\n");
    OpenFolder open((box.path / "street").string());
    open.rest();
    if (!open.stage.works()) return;
    CHECK_MESSAGE(open.stage.shows("ice.txt"), open.stage.words()); // the one with changes comes first
    REQUIRE(open.stage.click("fish"));
    REQUIRE(open.stage.click("bread"));
    CHECK(open.stage.shows("Everything is saved in Git"));
    CHECK_FALSE(open.stage.shows("ice.txt"));
}

TEST_CASE("a merge with a conflict says what to do, shows those files first and is finished with the same button") {
    const Sandbox box;
    const std::string root = box.repository("bakery");
    Sandbox::write(root + "/a.txt", "one\n");
    Sandbox::write(root + "/z.txt", "bread 1\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "--create", "other"});
    Sandbox::write(root + "/a.txt", "two\n");
    Sandbox::write(root + "/z.txt", "bread 2\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/z.txt", "bread 3\n");
    Sandbox::commit_all(root);
    CHECK(Sandbox::attempt(root, {"merge", "other"}).code != 0);

    OpenFolder open(root, 260, 700);
    if (!open.stage.works()) return;
    CHECK_MESSAGE(open.stage.shows("A merge is not finished."), open.stage.words());
    CHECK(open.stage.shows("conflict"));
    CHECK(open.stage.place_of("z.txt").y < open.stage.place_of("a.txt").y);
    // The words Git would write are there already.
    CHECK(open.stage.shows("Merge branch 'other'"));
    open.stage.click("Finish the merge");
    open.rest();
    CHECK_MESSAGE(open.stage.shows("z.txt"), open.stage.words()); // the marks of the conflict are still in it

    Sandbox::write(root + "/z.txt", "bread 5\n");
    open.look_again();
    open.stage.click("Finish the merge");
    open.rest();
    CHECK_MESSAGE(changed(root).empty(), open.stage.words());
    CHECK(Sandbox::git(root, {"log", "-1", "--format=%P"}).size() > 60); // two parents
}

TEST_CASE("giving up a merge asks first") {
    const Sandbox box;
    const std::string root = box.repository("bakery");
    Sandbox::write(root + "/z.txt", "bread 1\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "--create", "other"});
    Sandbox::write(root + "/z.txt", "bread 2\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/z.txt", "bread 3\n");
    Sandbox::commit_all(root);
    CHECK(Sandbox::attempt(root, {"merge", "other"}).code != 0);
    OpenFolder open(root, 560, 700);
    if (!open.stage.works()) return;
    open.stage.click("Give up");
    REQUIRE(open.stage.shows("Give up the merge?"));
    open.stage.press(keys::kEnter);
    open.rest();
    CHECK(changed(root).empty());
    CHECK(Sandbox::read(root + "/z.txt") == "bread 3\n");
    CHECK_FALSE(open.stage.shows("Merge branch")); // the words of the merge went with it
}

TEST_CASE("undoing from the menu of a row asks first and keeps the text in the trash") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root, 560, 520);
    if (!open.stage.works()) return;
    open.stage.right_click("prices.py");
    REQUIRE(open.stage.click("Undo changes"));
    REQUIRE(open.stage.shows("Undo your changes in prices.py?"));
    open.stage.press(keys::kEscape);
    open.rest();
    CHECK(changed(root) == " M shop/orders.py\n M shop/prices.py\n");

    open.stage.right_click("prices.py");
    open.stage.click("Undo changes");
    open.stage.press(keys::kEnter);
    open.rest();
    CHECK(changed(root) == " M shop/orders.py\n");
    CHECK(box.trash() == std::vector<std::string>{"prices.py"});
}

TEST_CASE("the menu of a row opens the file, copies its path and chooses only this one") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root, 560, 520);
    if (!open.stage.works()) return;
    open.stage.right_click("prices.py");
    open.stage.click("Open file");
    CHECK(open.opened == std::vector<std::string>{root + "/shop/prices.py"});
    open.stage.right_click("prices.py");
    open.stage.click("Copy path");
    CHECK(open.stage.clipboard() == root + "/shop/prices.py");
    open.stage.right_click("prices.py");
    open.stage.click("Commit only this file");
    CHECK(open.stage.shows("Commit 1 of 2 files"));
}

TEST_CASE("what went wrong stays on the screen until the next try") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::write(root + "/.git/hooks/pre-commit", "#!/bin/sh\necho 'the oven is still cold' >&2\nexit 1\n");
    std::filesystem::permissions(root + "/.git/hooks/pre-commit", std::filesystem::perms::owner_all);
    REQUIRE(settings::trust(root)); // so nobody is asked whether that may run
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    open.stage.click("Commit 2 files");
    open.rest();
    CHECK_MESSAGE(open.stage.shows("the oven is still cold"), open.stage.words());
    CHECK(open.stage.shows("Round the prices")); // nothing that was typed is lost
    open.stage.wait(60);
    CHECK(open.stage.shows("the oven is still cold"));
}

TEST_CASE("the view rests while nothing happens") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.stage.wait(5);
    const int before = open.stage.builds();
    open.stage.wait(60);
    CHECK(open.stage.builds() == before);
}

TEST_CASE("the commands of the view are off while they make no sense") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    const auto enabled = [&open](std::string_view id) {
        for (const keys::Command& command : open.changes.commands()) {
            if (command.id == id) return command.enabled();
        }
        return false;
    };
    CHECK_FALSE(enabled("changes.commit")); // no sentence yet
    CHECK_FALSE(enabled("changes.push"));   // nowhere to push to
    CHECK(enabled("changes.branch"));
    open.write_message("Round the prices");
    CHECK(enabled("changes.commit"));
}
