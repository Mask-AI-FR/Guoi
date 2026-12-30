// The menu behind the branch name, used the way a person does.
#include "bakery.hpp"
#include "git/branch_menu.hpp"
#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "support/stage.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

struct Seen {
    std::shared_ptr<Repository> repository;
    int changes_shown = 0;
    test::Stage stage;

    explicit Seen(const std::string& root) : repository(std::make_shared<Repository>(root, [] { platform::repaint(); })), stage([](bamboo::Ui& ui) { return bamboo::div().size_full().child(look::overlays(ui)); }, 700, 600) {
        look::close_overlays();
        repository->refresh();
        rest();
    }
    void rest() {
        platform::settle();
        stage.draw();
    }
    void open() {
        open_branch_menu(repository, 20, 580, [this] { ++changes_shown; });
        rest();
    }
};

std::string branch(const std::string& root) { return Sandbox::git(root, {"branch", "--show-current"}); }

} // namespace

TEST_CASE("the menu shows where we are and the other branches, newest first") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::commit_all(root);
    Sandbox::git(root, {"branch", "old-idea", "HEAD~1"});
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake"});
    Sandbox::write(root + "/cake.txt", "sweet\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Seen seen(root);
    if (!seen.stage.works()) return;
    seen.open();
    REQUIRE_MESSAGE(seen.stage.shows("cake"), seen.stage.words());
    CHECK(seen.stage.place_of("main").y < seen.stage.place_of("cake").y);
    CHECK(seen.stage.place_of("cake").y < seen.stage.place_of("old-idea").y);
    CHECK_FALSE(seen.stage.shows("Push")); // there is no server
    seen.stage.click("cake");
    seen.rest();
    CHECK(branch(root) == "cake\n");
    CHECK_MESSAGE(seen.stage.shows("You are in cake now."), seen.stage.words());
}

TEST_CASE("where Git cannot read the project, whoever asks for its branches hears why") {
    const Sandbox box;
    const std::string root = box.repository("broken");
    Sandbox::write(root + "/.git/config", "[core\n");
    Seen seen(root);
    if (!seen.stage.works()) return;
    seen.open();
    CHECK_MESSAGE(seen.stage.shows("The settings of Git cannot be read."), seen.stage.words());
    CHECK_FALSE(seen.stage.shows("New branch"));
}

TEST_CASE("Git does not go to a branch where work would be lost, and one press shows that work") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::git(root, {"stash", "--quiet"});
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake"});
    Sandbox::write(root + "/shop/prices.py", "CAKE = 1\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/shop/prices.py", "BREAD = 1\n");
    Seen seen(root);
    if (!seen.stage.works()) return;
    seen.open();
    seen.stage.click("cake");
    seen.rest();
    CHECK(branch(root) == "main\n");
    CHECK(Sandbox::read(root + "/shop/prices.py") == "BREAD = 1\n");
    REQUIRE_MESSAGE(seen.stage.shows("Show changes"), seen.stage.words());
    seen.stage.click("Show changes");
    CHECK(seen.changes_shown == 1);
}

TEST_CASE("a new branch takes a name with spaces and starts where we are") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Seen seen(root);
    if (!seen.stage.works()) return;
    seen.open();
    REQUIRE(seen.stage.click("New branch"));
    seen.stage.type("my new cake");
    seen.stage.press(keys::kEnter);
    seen.rest();
    CHECK(branch(root) == "my-new-cake\n");
    CHECK(Sandbox::git(root, {"status", "--porcelain"}) == " M shop/orders.py\n M shop/prices.py\n"); // the work came along
}

TEST_CASE("push and get new commits show how much there is, and do it") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::git(box.path, {"init", "--quiet", "--bare", "server.git"});
    Sandbox::git(root, {"remote", "add", "origin", (box.path / "server.git").string()});
    Seen seen(root);
    if (!seen.stage.works()) return;
    seen.open();
    CHECK_MESSAGE(seen.stage.shows("not on origin yet"), seen.stage.words());
    seen.stage.click("Push");
    seen.rest();
    CHECK(Sandbox::git(box.path / "server.git", {"rev-list", "--count", "main"}) == "1\n");
    seen.open();
    CHECK(seen.stage.shows("nothing new"));
    CHECK(seen.stage.click("Get new commits"));
    seen.rest();
    CHECK_MESSAGE(seen.stage.shows("You already have the newest commits."), seen.stage.words());
}

TEST_CASE("more than ten branches: the others are one press away") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    for (int i = 10; i < 34; ++i) Sandbox::git(root, {"branch", "idea-" + std::to_string(i)});
    Seen seen(root);
    if (!seen.stage.works()) return;
    seen.open();
    CHECK_FALSE(seen.stage.shows("idea-33"));
    REQUIRE_MESSAGE(seen.stage.click("All 24 branches"), seen.stage.words());
    seen.stage.press(keys::kEnd);
    seen.stage.press(keys::kEnter);
    seen.rest();
    CHECK(branch(root) == "idea-33\n");
}

TEST_CASE("the window may offer its own list for all branches, where typing narrows it") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    for (int i = 10; i < 34; ++i) Sandbox::git(root, {"branch", "idea-" + std::to_string(i)});
    Seen seen(root);
    if (!seen.stage.works()) return;
    std::vector<look::MenuItem> given;
    open_branch_menu(seen.repository, 20, 580, {.choose = [&given](const std::string&, std::vector<look::MenuItem> branches) { given = std::move(branches); }});
    seen.rest();
    REQUIRE(seen.stage.click("All 24 branches"));
    REQUIRE(given.size() == 24);
    const auto idea = std::ranges::find(given, "idea-17", &look::MenuItem::words);
    REQUIRE(idea != given.end());
    idea->run();
    seen.rest();
    CHECK(branch(root) == "idea-17\n");
}

TEST_CASE("in a folder with several projects the menu says which one it is about") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Seen seen(root);
    if (!seen.stage.works()) return;
    seen.open();
    CHECK_MESSAGE(!seen.stage.shows("in shop"), seen.stage.words());
    look::close_overlays();
    open_branch_menu(seen.repository, 20, 580, {.project = "shop"});
    seen.rest();
    REQUIRE_MESSAGE(seen.stage.shows("in shop"), seen.stage.words());
    CHECK(seen.stage.place_of("in shop").y == doctest::Approx(seen.stage.place_of("main").y).epsilon(0.02));
}
