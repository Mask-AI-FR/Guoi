// The words in the message field. While it has the keyboard it holds them itself,
// so every change that does not come from typing has to reach it.
#include "bakery.hpp"
#include "open_folder.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

constexpr const char* kHint = "What did you change?";

std::string last_message(const std::string& root) { return Sandbox::git(root, {"log", "-1", "--format=%s"}); }

// A merge that stopped at a place in conflict.
std::string stopped_merge(const Sandbox& box) {
    const std::string root = box.repository("bakery");
    Sandbox::write(root + "/z.txt", "bread 1\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake"});
    Sandbox::write(root + "/z.txt", "bread 2\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/z.txt", "bread 3\n");
    Sandbox::commit_all(root);
    CHECK(Sandbox::attempt(root, {"merge", "cake"}).code != 0);
    return root;
}

} // namespace

TEST_CASE("after a commit the field is empty, and the next message begins anew") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root, 560, 520);
    if (!open.stage.works()) return;
    open.stage.right_click("prices.py");
    REQUIRE(open.stage.click("Commit only this file"));
    open.stage.click(kHint);
    open.stage.type("Round the prices");
    open.stage.press(keys::kEnter, keys::kCtrl);
    open.rest();
    CHECK(last_message(root) == "Round the prices\n");
    CHECK_FALSE(open.stage.shows("Round the prices"));
    CHECK(open.stage.shows(kHint));
    open.stage.type("Say hello");
    CHECK(open.stage.shows("Say hello"));
}

TEST_CASE("the words of a merge leave the field with the merge") {
    const Sandbox box;
    const std::string root = stopped_merge(box);
    OpenFolder open(root, 560, 700);
    if (!open.stage.works()) return;
    open.stage.click("Merge branch 'cake'");
    open.stage.click("Give up");
    open.stage.press(keys::kEnter);
    CHECK(open.stage.keyboard() == "commit message"); // it goes back to where it was
    open.rest();
    CHECK_FALSE(open.stage.shows("Merge branch"));
    CHECK(Sandbox::read(root + "/z.txt") == "bread 3\n");
}

TEST_CASE("a merge brings its words into the empty field that has the keyboard") {
    const Sandbox box;
    const std::string root = stopped_merge(box);
    Sandbox::git(root, {"merge", "--abort"});
    Sandbox::write(root + "/new.txt", "1\n");
    OpenFolder open(root, 560, 700);
    if (!open.stage.works()) return;
    open.stage.click(kHint);
    CHECK(Sandbox::attempt(root, {"merge", "cake"}).code != 0);
    open.look_again();
    CHECK(open.stage.shows("Merge branch 'cake'"));
    open.stage.type(" with the cakes");
    CHECK(open.stage.shows("Merge branch 'cake' with the cakes"));
}

TEST_CASE("each project keeps its own message while the keyboard stays in the field") {
    const Sandbox box;
    for (const char* name : {"bakery", "garden"}) {
        const std::string root = box.repository(std::string("work/") + name);
        Sandbox::write(root + "/a.txt", "1\n");
        Sandbox::commit_all(root);
        Sandbox::write(root + "/a.txt", "2\n");
    }
    OpenFolder open((box.path / "work").string(), 560, 520);
    if (!open.stage.works()) return;
    open.stage.click(kHint);
    open.stage.type("Bake");
    open.repositories.choose((box.path / "work/garden").string());
    open.stage.draw();
    CHECK_FALSE(open.stage.shows("Bake"));
    open.stage.type("Dig");
    open.repositories.choose((box.path / "work/bakery").string());
    open.stage.draw();
    CHECK(open.stage.shows("Bake"));
    CHECK_FALSE(open.stage.shows("Dig"));
}
