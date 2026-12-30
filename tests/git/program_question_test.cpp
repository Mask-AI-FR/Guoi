// "Let this project run its own programs?", asked before the first thing that Git
// changes in a folder that brought programs along.
#include "bakery.hpp"
#include "keys/keys.hpp"
#include "open_folder.hpp"
#include "own_program.hpp"
#include "settings/trust.hpp"

#include <unistd.h>

using namespace guoi;
using namespace guoi::git;

namespace {

using Names = std::vector<std::string>;

constexpr const char* kTitle = "Let this project run its own programs?";
constexpr int kWide = 700; // a question needs more room than the side bar has

// The shop of the drawing. Whoever made it left a program in it.
struct Prepared {
    Sandbox box;
    Marks marks{box};
    std::string root = make_bakery(box);

    Prepared() { put_hook(root, "pre-commit", marks.command("pre-commit")); }
    // All that a command of Git could change.
    [[nodiscard]] std::string everything() const {
        std::string out = Sandbox::read(root + "/.git/index");
        for (const Names& words : {Names{"for-each-ref"}, Names{"status", "--porcelain", "--branch"}, Names{"stash", "list"}}) {
            Names all = {"--no-optional-locks", "-c", "core.hooksPath=/dev/null"};
            all.insert(all.end(), words.begin(), words.end());
            out += Sandbox::git(root, all);
        }
        return out;
    }
    [[nodiscard]] std::string last_commit() const { return Sandbox::git(root, {"log", "-1", "--format=%s", "--name-only"}); }
};

} // namespace

TEST_CASE("a commit waits for the yes, and then goes on with the sentence and the ticks that were there") {
    const Prepared shop;
    OpenFolder open(shop.root, kWide);
    if (!open.stage.works()) return;
    CHECK_FALSE(open.stage.shows(kTitle)); // looking at things asks nothing
    open.click_tick("orders.py");
    open.write_message("Round the prices");
    open.stage.click("Commit 1 of 2 files");
    open.rest();
    REQUIRE_MESSAGE(open.stage.shows(kTitle), open.stage.words());
    CHECK_MESSAGE(open.stage.shows("The folder bakery tells Git to start pre-commit."), open.stage.words());
    CHECK(shop.marks.all() == Names{});
    CHECK(shop.last_commit() == "Open the shop\n\nREADME.md\nshop/orders.py\nshop/prices.py\n");

    open.stage.click("Commit");
    open.rest();
    CHECK(shop.marks.all() == Names{"pre-commit"});
    CHECK(shop.last_commit() == "Round the prices\n\nshop/prices.py\n");
    CHECK_MESSAGE(open.stage.shows("Commit saved"), open.stage.words());
}

TEST_CASE("after \"Not now\" and Escape everything is as before, and somebody can go on writing") {
    const Prepared shop;
    OpenFolder open(shop.root, kWide);
    if (!open.stage.works()) return;
    open.click_tick("orders.py");
    open.write_message("Round");
    const std::string before = shop.everything();
    for (const std::string more : {" the", " prices"}) {
        CAPTURE(more);
        open.stage.press(keys::kEnter, keys::kCtrl);
        open.rest();
        REQUIRE_MESSAGE(open.stage.shows(kTitle), open.stage.words());
        if (more == " the") open.stage.press(keys::kEscape);
        else open.stage.click("Not now");
        open.rest();
        CHECK_FALSE(open.stage.shows(kTitle));
        CHECK(shop.marks.all() == Names{});
        CHECK(shop.everything() == before);
        CHECK_FALSE(settings::is_trusted(shop.root));
        open.stage.type(more); // the keyboard is back in the sentence
        CHECK_MESSAGE(open.stage.shows("Commit 1 of 2 files"), open.stage.words());
    }
    CHECK_MESSAGE(open.stage.shows("Round the prices"), open.stage.words());
}

TEST_CASE("one yes is enough for a folder, also in the next window") {
    const Prepared shop;
    for (const std::string message : {"Round the prices", "Sell cake", "Sell pie"}) {
        CAPTURE(message);
        const bool first = message == "Round the prices";
        OpenFolder open(shop.root, kWide); // a new one each time
        if (!open.stage.works()) return;
        open.write_message(message);
        open.stage.press(keys::kEnter, keys::kCtrl);
        open.rest();
        CHECK(open.stage.shows(kTitle) == first);
        if (first) open.stage.press(keys::kEnter);
        open.rest();
        CHECK(Sandbox::git(shop.root, {"log", "-1", "--format=%s"}) == message + "\n");
        Sandbox::write(shop.root + "/README.md", message);
    }
    // Two in the same window.
    OpenFolder open(shop.root, kWide);
    open.write_message("Open on Sunday");
    open.stage.press(keys::kEnter, keys::kCtrl);
    open.rest();
    CHECK_FALSE(open.stage.shows(kTitle));
    CHECK(shop.last_commit() == "Open on Sunday\n\nREADME.md\n");
}

TEST_CASE("nobody is asked in a folder they trust already, for smart help for example") {
    const Prepared shop;
    REQUIRE(settings::trust(shop.box.path));
    OpenFolder open(shop.root, kWide);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    open.stage.click("Commit 2 files");
    open.rest();
    CHECK_FALSE(open.stage.shows(kTitle));
    CHECK(shop.marks.all() == Names{"pre-commit"});
}

TEST_CASE("the question names three programs at most, and says when there may be more") {
    const Prepared shop;
    OpenFolder open(shop.root, kWide);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    const auto asked = [&open](const std::string& words) {
        open.stage.press(keys::kEnter, keys::kCtrl);
        open.rest();
        CHECK_MESSAGE(open.stage.shows(words), open.stage.words());
        open.stage.press(keys::kEscape);
    };
    put_hook(shop.root, "pre-push", "true");
    asked("The folder bakery tells Git to start pre-commit and pre-push.");
    put_hook(shop.root, "commit-msg", "true");
    asked("The folder bakery tells Git to start commit-msg, pre-commit and pre-push.");
    Sandbox::git(shop.root, {"config", "core.sshCommand", "./ssh"});
    Sandbox::git(shop.root, {"config", "core.askPass", "./" + std::string(60, 'a')});
    asked("The folder bakery tells Git to start commit-msg, pre-commit, pre-push and 2 more.");
    fs::remove_all(shop.root + "/.git/hooks");
    asked("The folder bakery tells Git to start ssh and " + std::string(40, 'a') + "\u2026.");
    if (::geteuid() == 0) return; // nothing is closed to this one
    put_hook(shop.root, "pre-commit", "true");
    fs::permissions(shop.root + "/.git/hooks", fs::perms::owner_exec);
    asked("There may be more, because Guoi is not allowed to open the folder .git/hooks.");
    Sandbox::git(shop.root, {"config", "--remove-section", "core"});
    asked("Guoi is not allowed to open the folder .git/hooks, so it cannot say what the folder bakery tells Git to start.");
    fs::permissions(shop.root + "/.git/hooks", fs::perms::owner_all);
}

TEST_CASE("settings that Git cannot read start nothing at all, and the reason is said") {
    const Prepared shop;
    OpenFolder open(shop.root, kWide);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    Sandbox::write(shop.root + "/.git/config", "[core\n");
    open.stage.click("Commit 2 files");
    open.rest();
    CHECK_FALSE(open.stage.shows(kTitle));
    CHECK_MESSAGE(open.stage.shows("config"), open.stage.words());
    CHECK(open.stage.shows("Round the prices"));
    CHECK(shop.marks.all() == Names{});
}

TEST_CASE("a yes that cannot be written down still counts in this window") {
    const Prepared shop;
    shop.box.write(shop.box.path / "data/guoi", "a file stands where the folder should be");
    OpenFolder open(shop.root, kWide);
    if (!open.stage.works()) return;
    open.write_message("Round the prices");
    open.stage.click("Commit 2 files");
    open.rest();
    open.stage.click("Commit");
    open.rest();
    CHECK(shop.last_commit() == "Round the prices\n\nshop/orders.py\nshop/prices.py\n");
    CHECK_MESSAGE(open.stage.shows("Guoi will ask again next time"), open.stage.words());
    Sandbox::write(shop.root + "/README.md", "# The bakery\n");
    open.look_again();
    open.write_message("Name it");
    open.stage.click("Commit 1 file");
    open.rest();
    CHECK_FALSE(open.stage.shows(kTitle));
    CHECK(shop.last_commit() == "Name it\n\nREADME.md\n");
}
