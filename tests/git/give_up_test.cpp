// Going back from a merge that stopped. Git throws away what was typed since, so
// each of these looks where the typed lines went.
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "sandbox.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

// Two sides that both changed README.md. prices.py changed in different places,
// from_cake.py comes from the other side, and orders.py has no part in it.
std::string two_sides(const Sandbox& box) {
    const std::string root = box.repository("shop");
    Sandbox::write(root + "/README.md", "# Bakery\n");
    Sandbox::write(root + "/prices.py", "bread = 1\n\n\n\n\n\ncake = 9\n");
    Sandbox::write(root + "/orders.py", "orders = []\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake"});
    Sandbox::write(root + "/README.md", "# Bakery with cake\n");
    Sandbox::write(root + "/prices.py", "bread = 1\n\n\n\n\n\ncake = 10\n");
    Sandbox::write(root + "/from_cake.py", "layers = 3\n");
    Sandbox::commit_all(root, "Sell cake");
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/README.md", "# Bakery with bread\n");
    Sandbox::write(root + "/prices.py", "bread = 2\n\n\n\n\n\ncake = 9\n");
    Sandbox::commit_all(root, "Sell bread");
    return root;
}

void add_line(const std::string& file, const std::string& line) { Sandbox::write(file, Sandbox::read(file) + line + "\n"); }

void check_as_before(const std::string& root) {
    CHECK(unfinished(root).empty());
    CHECK(Sandbox::read(root + "/README.md") == "# Bakery with bread\n");
    CHECK(Sandbox::read(root + "/prices.py") == "bread = 2\n\n\n\n\n\ncake = 9\n");
    CHECK_FALSE(fs::exists(root + "/from_cake.py"));
}

} // namespace

TEST_CASE("giving up a merge keeps what was typed to solve it in the trash") {
    const Sandbox box;
    const std::string root = two_sides(box);
    CHECK(Sandbox::attempt(root, {"merge", "cake"}).code != 0);
    Sandbox::write(root + "/README.md", "half solved\n");
    SUBCASE("still in conflict") {}
    SUBCASE("marked as solved in a terminal") { Sandbox::git(root, {"add", "README.md"}); }
    const Outcome outcome = give_up_started(root);
    CHECK(outcome.good);
    CHECK(outcome.words == "Everything is as it was before. Your version of README.md is in the trash.");
    check_as_before(root);
    CHECK(box.in_trash("README.md") == "half solved\n");
    CHECK(read_status(root).files.empty());
}

TEST_CASE("giving up a merge nobody typed in leaves the trash alone") {
    const Sandbox box;
    const std::string root = two_sides(box);
    CHECK(Sandbox::attempt(root, {"merge", "cake"}).code != 0);
    CHECK(give_up_started(root).words == "Everything is as it was before.");
    check_as_before(root);
    CHECK(box.trash().empty());
}

TEST_CASE("giving up a merge leaves lines alone that have nothing to do with it") {
    const Sandbox box;
    const std::string root = two_sides(box);
    add_line(root + "/orders.py", "# typed before the merge");
    CHECK(Sandbox::attempt(root, {"merge", "cake"}).code != 0);
    Sandbox::write(root + "/new.txt", "a new file\n");
    SUBCASE("only on disk") {}
    SUBCASE("told to Git in a terminal") { Sandbox::git(root, {"add", "--all"}); }
    SUBCASE("told to Git, and typed on") {
        Sandbox::git(root, {"add", "--all"});
        add_line(root + "/orders.py", "# typed later");
    }
    const Outcome outcome = give_up_started(root);
    INFO(outcome.words);
    CHECK(outcome.good);
    check_as_before(root);
    CHECK(Sandbox::read(root + "/orders.py").starts_with("orders = []\n# typed before the merge\n"));
    CHECK(Sandbox::read(root + "/new.txt") == "a new file\n");
}

TEST_CASE("giving up a merge works after typing into a file that came with it") {
    const Sandbox box;
    const std::string root = two_sides(box);
    CHECK(Sandbox::attempt(root, {"merge", "cake"}).code != 0);
    add_line(root + "/from_cake.py", "cream = 2");
    add_line(root + "/prices.py", "cream = 4");
    SUBCASE("only on disk") {}
    SUBCASE("told to Git in a terminal") { Sandbox::git(root, {"add", "--all"}); }
    const Outcome outcome = give_up_started(root);
    INFO(outcome.words);
    CHECK(outcome.good);
    check_as_before(root);
    CHECK(box.in_trash("from_cake.py") == "layers = 3\ncream = 2\n");
    CHECK(box.in_trash("prices.py") == "bread = 2\n\n\n\n\n\ncake = 10\ncream = 4\n");
}

TEST_CASE("giving up leaves a file alone that Git knows only by name") {
    const Sandbox box;
    const std::string root = two_sides(box);
    std::string how = "merge";
    SUBCASE("a merge") {}
    SUBCASE("a rebase") { how = "rebase"; }
    CHECK(Sandbox::attempt(root, {how, "cake"}).code != 0);
    Sandbox::write(root + "/new.txt", "a new file\n");
    Sandbox::git(root, {"add", "--intent-to-add", "new.txt"});
    const Outcome outcome = give_up_started(root);
    INFO(outcome.words);
    CHECK(outcome.good);
    check_as_before(root);
    CHECK(Sandbox::read(root + "/new.txt") == "a new file\n");
    CHECK(box.trash().empty());
}

TEST_CASE("giving up a rebase keeps every typed line in the trash") {
    const Sandbox box;
    const std::string root = two_sides(box);
    CHECK(Sandbox::attempt(root, {"rebase", "cake"}).code != 0);
    REQUIRE(unfinished(root) == "rebase");
    add_line(root + "/orders.py", "# typed meanwhile");
    const Outcome outcome = give_up_started(root);
    INFO(outcome.words);
    CHECK(outcome.good);
    check_as_before(root);
    CHECK(Sandbox::read(root + "/orders.py") == "orders = []\n");
    CHECK(box.in_trash("orders.py") == "orders = []\n# typed meanwhile\n");
    CHECK(box.trash().size() == 1);
}

// Git's own note about what it wrote is written anew by these commands, this time
// with the typed line inside.
TEST_CASE("giving up finds a typed line after a terminal put it aside and back") {
    const Sandbox box;
    const std::string root = two_sides(box);
    std::string how = "rebase";
    std::vector<std::string> later = {"stash"};
    SUBCASE("in a rebase") {}
    SUBCASE("in a rebase, by a merge that could not begin") { later = {"merge", "main"}; }
    SUBCASE("in a merge, with work from before it") {
        how = "merge";
        add_line(root + "/orders.py", "# typed before the merge");
        Sandbox::git(root, {"stash"});
        later.clear();
    }
    CHECK(Sandbox::attempt(root, {how, "cake"}).code != 0);
    Sandbox::write(root + "/README.md", "# Bakery with both\n");
    Sandbox::git(root, {"add", "README.md"});
    if (how == "rebase") add_line(root + "/orders.py", "# typed");
    if (!later.empty()) CHECK((Sandbox::attempt(root, later).code == 0) == (later.front() == "stash"));
    if (later.empty() || later.front() == "stash") Sandbox::git(root, {"stash", "pop"});
    Sandbox::git(root, {"add", "orders.py"});
    REQUIRE(unfinished(root) == how);
    REQUIRE(Sandbox::read(root + "/orders.py").find("# typed") != std::string::npos);
    const Outcome outcome = give_up_started(root);
    INFO(outcome.words);
    CHECK(outcome.good);
    check_as_before(root);
    CHECK((Sandbox::read(root + "/orders.py") + box.in_trash("orders.py")).find("# typed") != std::string::npos);
    CHECK(box.in_trash("README.md") == "# Bakery with both\n");
}
