#include "git/read_status.hpp"
#include "git/work.hpp"
#include "sandbox.hpp"

using namespace guoi;
using namespace guoi::git;

TEST_CASE("branches come newest first, those only on the server at the end") {
    const Sandbox box;
    const std::string server = (box.path / "server.git").string();
    box.git(box.path, {"init", "--quiet", "--bare", server});
    const std::string root = box.repository("shop");
    for (const char* name : {"main", "old", "feature/new"}) {
        if (std::string(name) != "main") box.git(root, {"switch", "--quiet", "--create", name});
        box.write(root + "/a.txt", name);
        box.commit_all(root);
    }
    box.git(root, {"remote", "add", "origin", server});
    box.git(root, {"push", "--quiet", "origin", "main", "old:only/there"});
    box.git(root, {"fetch", "--quiet"});
    std::string order;
    for (const Branch& branch : list_branches(root)) order += branch.name + (branch.remote.empty() ? "" : "@" + branch.remote) + " ";
    CHECK(order == "feature/new old main only/there@origin ");
    CHECK(switch_branch(root, "only/there").good);
    const Status status = read_status(root);
    CHECK(status.branch == "only/there");
    CHECK(status.upstream == "origin/only/there");
}

TEST_CASE("branches of the same age stand in the order people count") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.commit_all(root);
    for (const char* name : {"step-10", "step-9", "step-1"}) box.git(root, {"branch", name});
    std::string order;
    for (const Branch& branch : list_branches(root)) order += branch.name + " ";
    CHECK(order == "main step-1 step-9 step-10 ");
}

TEST_CASE("switching keeps work that is not in the way and refuses to lose the rest") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.write(root + "/b.txt", "1\n");
    box.commit_all(root);
    CHECK(make_branch(root, "other").good);
    box.write(root + "/a.txt", "2\n");
    box.commit_all(root);
    box.write(root + "/b.txt", "not saved\n");
    CHECK(switch_branch(root, "main").good);
    CHECK(box.read(root + "/b.txt") == "not saved\n");
    box.write(root + "/a.txt", "not saved\n");
    const Outcome refused = switch_branch(root, "other");
    CHECK_FALSE(refused.good);
    CHECK(refused.words == "You changed a.txt, and it is different in that branch. Commit your changes first, then switch.");
    CHECK(box.read(root + "/a.txt") == "not saved\n");
    CHECK(read_status(root).branch == "main");
}

TEST_CASE("a new branch takes the changes along") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.commit_all(root);
    box.write(root + "/a.txt", "2\n");
    CHECK(make_branch(root, "Try something: big").good);
    CHECK(read_status(root).branch == "Try-something-big");
    CHECK(box.read(root + "/a.txt") == "2\n");
    const Outcome twice = make_branch(root, "main");
    CHECK_FALSE(twice.good);
    CHECK(twice.words == "There is already a branch with this name.");
}

TEST_CASE("any typed name becomes one that Git takes") {
    CHECK(branch_name_from("my new idea") == "my-new-idea");
    CHECK(branch_name_from("  fix #12 ") == "fix-#12");
    CHECK(branch_name_from("-start") == "start");
    CHECK(branch_name_from("a..b//c~^:?*[\\d") == "a.b/c-d");
    CHECK(branch_name_from("caf\u00e9/menu") == "caf\u00e9/menu");
    CHECK(branch_name_from("x.lock") == "x");
    CHECK(branch_name_from("...").empty());
    CHECK(branch_name_from("@{-1}") == "1");
}
