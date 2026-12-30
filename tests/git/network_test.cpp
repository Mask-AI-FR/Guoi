#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "sandbox.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

// A server, and two people who each have a copy.
struct Two {
    Sandbox box;
    std::string server;
    std::string ada;
    std::string bob;

    Two() {
        server = (box.path / "server.git").string();
        box.git(box.path, {"init", "--quiet", "--bare", server});
        ada = box.repository("ada");
        box.write(ada + "/a.txt", "1\n2\n3\n");
        box.commit_all(ada);
        box.git(ada, {"remote", "add", "origin", server});
        REQUIRE(push_branch(ada).good);
        bob = (box.path / "bob").string();
        box.git(box.path, {"clone", "--quiet", server, bob});
        box.git(bob, {"config", "user.name", "Bob Test"});
        box.git(bob, {"config", "user.email", "bob@example.org"});
    }

    void change(const std::string& root, const std::string& file, const std::string& text) const {
        box.write(root + "/" + file, text);
        box.commit_all(root, "Change " + file);
    }
};

} // namespace

TEST_CASE("the first push gives the branch its place, later ones say how much went") {
    const Two two;
    Status status = read_status(two.ada);
    CHECK(status.upstream == "origin/main");
    CHECK(status.ahead == 0);
    two.change(two.ada, "a.txt", "1\n2\nthree\n");
    two.change(two.ada, "b.txt", "1\n");
    status = read_status(two.ada);
    CHECK(status.ahead == 2);
    CHECK(status.remote == "origin");
    const Outcome outcome = push_branch(two.ada);
    CHECK(outcome.good);
    CHECK(outcome.words == "Pushed 2 commits to origin.");
    CHECK(read_status(two.ada).ahead == 0);
    CHECK(push_branch(two.ada).words == "Everything is on origin.");
}

TEST_CASE("a new branch counts its commits before it was ever pushed") {
    const Two two;
    CHECK(make_branch(two.ada, "my new idea").good);
    two.change(two.ada, "b.txt", "1\n");
    const Status status = read_status(two.ada);
    CHECK(status.branch == "my-new-idea");
    CHECK(status.upstream.empty());
    CHECK(status.ahead == 1);
    CHECK_FALSE(pull_branch(two.ada).good);
    CHECK(push_branch(two.ada).good);
    CHECK(read_status(two.ada).upstream == "origin/my-new-idea");
    CHECK(two.box.git(two.server, {"rev-parse", "main"}) != two.box.git(two.server, {"rev-parse", "my-new-idea"}));
}

TEST_CASE("a push that somebody else was faster with is refused and explained") {
    const Two two;
    two.change(two.bob, "b.txt", "1\n");
    REQUIRE(push_branch(two.bob).good);
    two.change(two.ada, "a.txt", "1\n2\nthree\n");
    const Outcome refused = push_branch(two.ada);
    CHECK_FALSE(refused.good);
    CHECK(refused.words == "Somebody pushed before you. Get the new commits first, then push again.");
    const Outcome pulled = pull_branch(two.ada);
    CHECK(pulled.good);
    CHECK(pulled.words == "Got 1 new commit from origin.");
    CHECK(two.box.read(two.ada + "/b.txt") == "1\n");
    CHECK(push_branch(two.ada).good);
}

TEST_CASE("a branch made from the server's main is never pushed onto that main") {
    const Two two;
    two.box.git(two.ada, {"switch", "--quiet", "--create", "feature", "origin/main"});
    two.change(two.ada, "b.txt", "half done\n");
    const std::string before = two.box.git(two.server, {"rev-parse", "main"});
    const Outcome refused = push_branch(two.ada);
    CHECK_FALSE(refused.good);
    CHECK(refused.words == "feature follows main on origin. Push it as a new branch, so main stays as it is.");
    CHECK(refused.next == Next::push_as_new);
    CHECK(two.box.git(two.server, {"rev-parse", "main"}) == before);
    CHECK(push_as_new_branch(two.ada).words == "Pushed 1 commit to origin.");
    CHECK(two.box.git(two.server, {"rev-parse", "main"}) == before);
    const Status status = read_status(two.ada);
    CHECK(status.upstream == "origin/feature");
    CHECK(status.ahead == 0);
}

TEST_CASE("whoever told Git to push onto the followed branch gets that") {
    const Two two;
    two.box.git(two.ada, {"switch", "--quiet", "--create", "feature", "origin/main"});
    two.box.git(two.ada, {"config", "push.default", "upstream"});
    two.change(two.ada, "b.txt", "1\n");
    CHECK(push_branch(two.ada).good);
    CHECK(two.box.git(two.server, {"rev-parse", "main"}) == two.box.git(two.ada, {"rev-parse", "HEAD"}));
}

TEST_CASE("with a copy of somebody's project, push goes to the copy and new commits come from the original") {
    const Two two;
    const std::string copy = (two.box.path / "copy.git").string();
    two.box.git(two.box.path, {"clone", "--quiet", "--bare", two.server, copy});
    two.box.git(two.ada, {"remote", "add", "mine", copy});
    two.box.git(two.ada, {"fetch", "--quiet", "mine"});
    two.box.git(two.ada, {"config", "remote.pushDefault", "mine"});
    two.box.git(two.ada, {"switch", "--quiet", "--create", "feature", "origin/main"});
    two.change(two.ada, "b.txt", "1\n");
    CHECK(read_status(two.ada).ahead == 1);
    CHECK(push_branch(two.ada).words == "Pushed 1 commit to mine.");
    CHECK(two.box.git(copy, {"rev-parse", "feature"}) == two.box.git(two.ada, {"rev-parse", "HEAD"}));
    CHECK(two.box.git(copy, {"rev-parse", "main"}) == two.box.git(two.server, {"rev-parse", "main"}));
    CHECK(read_status(two.ada).ahead == 0);
    CHECK(read_status(two.ada).source == "origin");
    two.change(two.bob, "c.txt", "1\n");
    REQUIRE(push_branch(two.bob).good);
    CHECK(pull_branch(two.ada).words == "Got 1 new commit from origin.");
}

TEST_CASE("a branch that was removed on the server can be pushed again") {
    const Two two;
    REQUIRE(make_branch(two.ada, "idea").good);
    two.change(two.ada, "b.txt", "1\n");
    REQUIRE(push_branch(two.ada).good);
    two.box.git(two.server, {"branch", "--delete", "--force", "idea"});
    two.box.git(two.ada, {"fetch", "--quiet", "--prune"});
    two.change(two.ada, "b.txt", "2\n");
    CHECK(read_status(two.ada).ahead == 2);
    CHECK(push_branch(two.ada).words == "Pushed 2 commits to origin.");
    CHECK(read_status(two.ada).ahead == 0);
}

TEST_CASE("getting new commits says how many, and when there are none") {
    const Two two;
    CHECK(pull_branch(two.bob).words == "You already have the newest commits.");
    two.change(two.ada, "a.txt", "1\n2\nthree\n");
    two.change(two.ada, "b.txt", "1\n");
    REQUIRE(push_branch(two.ada).good);
    CHECK(pull_branch(two.bob).words == "Got 2 new commits from origin.");
}

TEST_CASE("both sides changed the same line: the words name the file and the way on") {
    const Two two;
    two.change(two.ada, "a.txt", "1\nada\n3\n");
    REQUIRE(push_branch(two.ada).good);
    two.change(two.bob, "a.txt", "1\nbob\n3\n");
    const Outcome outcome = pull_branch(two.bob);
    CHECK_FALSE(outcome.good);
    CHECK(outcome.words == "The new commits are here, but a.txt was changed on both sides. Open it, choose what stays, then commit.");
    const Status status = read_status(two.bob);
    CHECK(status.busy == "merge");
    REQUIRE(status.files.size() == 1);
    CHECK(status.files[0].what == What::conflict);
}

TEST_CASE("the words for one file in conflict and for several differ") {
    CHECK(how_to_solve({"a.txt"}, "commit") == "Open it, choose what stays, then commit.");
    CHECK(how_to_solve({"a.txt", "b.txt"}, "go on") == "Open them, choose what stays, then go on.");
}

TEST_CASE("work that is not saved is never run over by new commits") {
    const Two two;
    two.change(two.ada, "a.txt", "1\nada\n3\n");
    REQUIRE(push_branch(two.ada).good);
    two.box.write(two.bob + "/a.txt", "not saved\n");
    const Outcome outcome = pull_branch(two.bob);
    CHECK_FALSE(outcome.good);
    CHECK(outcome.words == "You changed a.txt, and the new commits change it too. Commit your changes first, then try again.");
    CHECK(two.box.read(two.bob + "/a.txt") == "not saved\n");
}

TEST_CASE("without a server, a branch or a commit the words say what is missing") {
    const Sandbox box;
    const std::string root = box.repository("alone");
    box.write(root + "/a.txt", "1\n");
    CHECK(push_branch(root).words == "This project is only on this computer. It has no server to push to yet.");
    box.git(root, {"remote", "add", "origin", (box.path / "nowhere").string()});
    CHECK(push_branch(root).words == "There is nothing to push yet. Make a commit first.");
    box.commit_all(root);
    CHECK(push_branch(root).words == "origin does not have this project any more.");
    box.git(root, {"switch", "--quiet", "--detach"});
    CHECK(push_branch(root).words == "You are not in a branch. Make a new branch first, then try again.");
}

TEST_CASE("a server that cannot be reached never waits for a password") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.commit_all(root);
    // Port 1 of this computer: nobody answers there.
    box.git(root, {"remote", "add", "origin", "http://somebody:hunter2@127.0.0.1:1/shop.git"});
    const Outcome outcome = push_branch(root);
    CHECK_FALSE(outcome.good);
    CHECK(outcome.words == "127.0.0.1 cannot be reached. Check the internet, then try again.");
}

TEST_CASE("no password of an address is ever shown") {
    CHECK(without_passwords("fatal: 'https://ada:secret@host.org/x.git' failed") == "fatal: 'https://host.org/x.git' failed");
    CHECK(without_passwords("https://token@host.org/a and ssh://git@host.org/b") == "https://host.org/a and ssh://host.org/b");
    const std::string long_one = said("fatal: unable to use 'https://ada:" + std::string(400, 'x') + "@host.org/a.git'");
    CHECK(long_one.find("xxx") == std::string::npos);
}

TEST_CASE("of what Git writes only the words that stay on the screen are shown") {
    CHECK(said("Rebasing (2/9)\rerror: the oven is cold\r\nhint: warm it up\n") == "the oven is cold");
}

TEST_CASE("servers are named as people know them") {
    CHECK(name_of_place("git@github.com:shop/bakery.git") == "GitHub");
    CHECK(name_of_place("https://ada:secret@gitlab.com/shop/bakery.git") == "GitLab");
    CHECK(name_of_place("ssh://git@code.example.org:2222/shop.git") == "code.example.org");
    CHECK(name_of_place("/srv/git/shop.git").empty());
    CHECK(name_of_place("../shop.git").empty());
    CHECK(name_of_place("file:///srv/git/shop.git").empty());
}
