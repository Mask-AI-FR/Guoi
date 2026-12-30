// What the view says after a command when no file is left to commit: what came of
// it, and what is still to do.
#include "bakery.hpp"
#include "open_folder.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

// The bakery, with a place on a server that nothing was sent to yet.
std::string make_bakery_with(const std::string& server, const Sandbox& box) {
    const std::string root = make_bakery(box);
    Sandbox::git(root, {"remote", "add", "origin", server});
    return root;
}

} // namespace

TEST_CASE("when a push does not work, the reason stands above what is left to do") {
    const Sandbox box;
    const std::string root = make_bakery_with((box.path / "gone.git").string(), box);
    Sandbox::commit_all(root, "Round the prices");
    OpenFolder open(root, 320);
    if (!open.stage.works()) return;
    REQUIRE_MESSAGE(open.stage.click("Push 2 commits"), open.stage.words());
    open.rest();
    REQUIRE_MESSAGE(open.stage.shows("origin does not have this project any more."), open.stage.words());
    REQUIRE_MESSAGE(open.stage.shows("2 commits are only on this computer."), open.stage.words());
    CHECK(open.stage.place_of("origin does not have this project any more.").y < open.stage.place_of("2 commits are only on this computer.").y);
    CHECK(open.stage.shows("Push 2 commits"));
}

TEST_CASE("after getting new commits it says how many, and still offers to push") {
    const Sandbox box;
    const std::string server = (box.path / "server.git").string();
    Sandbox::git(box.path, {"init", "--quiet", "--bare", server});
    const std::string root = make_bakery_with(server, box);
    Sandbox::git(root, {"push", "--quiet", "--set-upstream", "origin", "main"});
    Sandbox::commit_all(root, "Round the prices");
    const std::string other = (box.path / "other").string();
    Sandbox::git(box.path, {"clone", "--quiet", "--branch", "main", server, other});
    Sandbox::git(other, {"config", "user.name", "Bob Test"});
    Sandbox::git(other, {"config", "user.email", "bob@example.org"});
    Sandbox::write(other + "/cake.txt", "cake\n");
    Sandbox::commit_all(other, "Bake a cake");
    Sandbox::git(other, {"push", "--quiet"});
    Sandbox::git(root, {"fetch", "--quiet"});

    OpenFolder open(root, 320);
    if (!open.stage.works()) return;
    REQUIRE_MESSAGE(open.stage.click("Get 1 new commit"), open.stage.words());
    open.rest();
    CHECK_MESSAGE(open.stage.shows("Got 1 new commit from origin."), open.stage.words());
    CHECK_MESSAGE(open.stage.shows("Push 2 commits"), open.stage.words()); // the one from before, and the one that joins both
}

TEST_CASE("after a push it says so in one place, not twice") {
    const Sandbox box;
    const std::string server = (box.path / "server.git").string();
    Sandbox::git(box.path, {"init", "--quiet", "--bare", server});
    const std::string root = make_bakery_with(server, box);
    Sandbox::commit_all(root, "Round the prices");
    OpenFolder open(root, 320);
    if (!open.stage.works()) return;
    REQUIRE_MESSAGE(open.stage.click("Push 2 commits"), open.stage.words());
    open.rest();
    const std::string words = open.stage.words();
    const std::size_t first = words.find("Pushed 2 commits to origin.");
    CHECK_MESSAGE(first != std::string::npos, words);
    CHECK_MESSAGE(words.find("Pushed 2 commits to origin.", first + 1) == std::string::npos, words);
}
