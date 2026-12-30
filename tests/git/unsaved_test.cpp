// Words somebody typed and did not save: Git does not see them, the person does.
#include "bakery.hpp"
#include "open_folder.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

std::string in_last_commit(const std::string& root, const std::string& path) { return Sandbox::git(root, {"show", "HEAD:" + path}); }
std::string commits(const std::string& root) { return Sandbox::git(root, {"rev-list", "--count", "HEAD"}); }

const std::string kPrices = "shop/prices.py";

} // namespace

TEST_CASE("a commit that would miss typed words asks first, and Enter saves them") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root, 560);
    if (!open.stage.works()) return;
    open.typed[root + "/" + kPrices] = "BREAD = 2\n";
    open.write_message("Bread costs 2");
    open.stage.press(keys::kEnter, keys::kCtrl);
    open.rest();
    REQUIRE_MESSAGE(open.stage.shows("Save prices.py first?"), open.stage.words());
    CHECK(commits(root) == "1\n");
    open.stage.press(keys::kEnter);
    open.rest();
    CHECK(in_last_commit(root, kPrices) == "BREAD = 2\n");
    CHECK(open.typed.empty());
    CHECK_MESSAGE(open.stage.shows("Commit saved."), open.stage.words());
}

TEST_CASE("the commit can go without the typed words, and they stay in the editor") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    const std::string on_disk = Sandbox::read(root + "/" + kPrices);
    OpenFolder open(root, 560);
    if (!open.stage.works()) return;
    open.typed[root + "/" + kPrices] = "BREAD = 2\n";
    open.write_message("Round the prices");
    open.stage.click("Commit 2 files");
    open.rest();
    REQUIRE_MESSAGE(open.stage.click("Commit without it"), open.stage.words());
    open.rest();
    CHECK(commits(root) == "2\n");
    CHECK(in_last_commit(root, kPrices) == on_disk);
    CHECK(open.typed.size() == 1);
}

TEST_CASE("nothing is committed when the words could not be saved") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root, 560);
    if (!open.stage.works()) return;
    open.typed[root + "/" + kPrices] = "BREAD = 2\n";
    open.disk_is_full = true;
    open.write_message("Bread costs 2");
    open.stage.click("Commit 2 files");
    open.rest();
    open.stage.click("Save and commit");
    open.rest();
    CHECK(commits(root) == "1\n");
    CHECK_MESSAGE(open.stage.shows("Nothing is committed yet, because prices.py could not be saved."), open.stage.words());
    CHECK(open.stage.shows("Bread costs 2")); // the sentence is still there for the next try
}

TEST_CASE("typed words in a file that does not go in are no reason to ask") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    open.typed[root + "/" + kPrices] = "BREAD = 2\n";
    open.typed[root + "/README.md"] = "# The bakery\n"; // no change on disk, so not in the list
    open.click_tick("prices.py");
    open.write_message("Add a receipt");
    open.stage.click("Commit 1 of 2 files");
    open.rest();
    CHECK(commits(root) == "2\n");
    CHECK(open.typed.size() == 2);
}

TEST_CASE("without a change on disk the page tells about typed words, not that everything is saved") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::commit_all(root);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    REQUIRE_MESSAGE(open.stage.shows("Everything is saved in Git."), open.stage.words());
    open.typed[root + "/" + kPrices] = "BREAD = 2\n";
    open.stage.draw();
    CHECK_MESSAGE(open.stage.shows("prices.py is not saved yet."), open.stage.words());
    CHECK_FALSE(open.stage.shows("Everything is saved in Git."));
    open.stage.click("Save");
    open.stage.wait(4); // there is a pause between two looks
    open.rest();
    CHECK_MESSAGE(open.stage.shows("Commit 1 file"), open.stage.words());
    CHECK(open.typed.empty());
}
