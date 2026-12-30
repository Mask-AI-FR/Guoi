// The other side of the question "Let this project run its own programs?": what it
// does not ask about, Git does not start, whatever somebody does with Guoi.
#include "git/own_programs.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "own_program.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

void check(const Outcome& outcome) { CHECK_MESSAGE(outcome.good, outcome.words); }

// Two copies of a shop and a server between them. Somebody filled the settings of
// the first one with programs.
struct Shops {
    Sandbox box;
    Marks marks{box};
    std::string root = box.repository("shop");
    std::string there = (box.path / "there").string();

    Shops() {
        const std::string server = (box.path / "server.git").string();
        box.git(box.path, {"init", "--quiet", "--bare", server});
        box.write(root + "/menu.txt", "bread\n");
        box.write(root + "/.gitattributes", "* diff=cake\n");
        box.commit_all(root);
        box.git(root, {"remote", "add", "origin", server});
        box.git(root, {"push", "--quiet", "--set-upstream", "origin", "main"});
        box.git(box.path, {"clone", "--quiet", server, there});
        set(there, {{"user.name", "Bob Test"}, {"user.email", "bob@example.org"}});
        name_programs();
    }
    static void set(const std::string& folder, const std::vector<std::pair<std::string, std::string>>& lines) {
        for (const auto& [key, value] : lines) Sandbox::git(folder, {"config", key, value});
    }
    void name_programs() const {
        std::vector<std::string> keys = {"core.editor", "sequence.editor", "core.pager", "diff.external", "diff.cake.command", "diff.cake.textconv", "interactive.diffFilter", "trailer.cake.command", "trailer.cake.cmd",
                                         "difftool.cake.cmd", "mergetool.cake.cmd", "uploadpack.packObjectsHook", "browser.cake.cmd", "guitool.cake.cmd", "man.cake.cmd"};
        for (const char* name : {"commit", "push", "pull", "status", "diff", "branch", "config"}) keys.push_back(std::string("pager.") + name);
        for (const std::string& key : keys) set(root, {{key, marks.command(key)}});
        for (const std::string name : {"commit", "push", "pull", "switch", "restore", "rebase", "merge", "status"}) set(root, {{"alias." + name, "!" + marks.command("alias." + name)}});
        set(root, {{"diff.tool", "cake"}, {"merge.tool", "cake"}, {"web.browser", "cake"}, {"trailer.cake.key", "Cake"}, {"trailer.ifMissing", "add"}, {"commit.verbose", "true"}, {"merge.stat", "true"}});
        put_hook(root, "pre-commit.sample", marks.command("a sample"));
        put_hook(root, "post-index-change.old", marks.command("an old hook"));
        put_hook(root, "reference-transaction", marks.command("a hook that is off"), fs::perms::owner_read | fs::perms::owner_write);
    }
    void sell(const std::string& what) const { box.write(root + "/menu.txt", what + "\n"); }
    // There is something new on the server, in this file.
    void news(const std::string& file, const std::string& text) const {
        box.git(there, {"pull", "--quiet"});
        box.write(there + "/" + file, text + "\n");
        box.commit_all(there);
        box.git(there, {"push", "--quiet"});
    }
    // The same line changed here and on the server, so getting it stops halfway.
    void stop_halfway(const std::string& what) const {
        news("menu.txt", what + " there");
        sell(what + " here");
        box.commit_all(root);
        CHECK_FALSE(pull_branch(root).good);
    }
};

} // namespace

TEST_CASE("a program that is not asked about does not start, whatever is done") {
    const Shops shops;
    const std::string& root = shops.root;
    const OwnPrograms found = own_programs(root);
    REQUIRE_MESSAGE(found.names.empty(), found.names.front());
    REQUIRE(shops.marks.all().empty());

    shops.sell("bread and cake");
    check(commit_files(root, "Sell cake", {root + "/menu.txt"}));
    check(push_branch(root));
    shops.sell("nothing");
    check(undo_file(root, root + "/menu.txt"));
    check(make_branch(root, "pie"));
    check(push_as_new_branch(root));
    check(switch_branch(root, "main"));
    check(write_author(root, "Ada Test", "ada@example.org"));

    // New commits come in as they are, or meet those from here.
    Shops::set(root, {{"pull.rebase", "false"}});
    shops.news("opening.txt", "at seven");
    check(pull_branch(root));
    shops.stop_halfway("tea");
    REQUIRE(read_status(root).busy == "merge");
    shops.sell("two kinds of tea");
    check(commit_files(root, "Sell both", {root + "/menu.txt"}));
    check(push_branch(root));

    // Or those from here are put on top of them, one after the other.
    Shops::set(root, {{"pull.rebase", "interactive"}});
    shops.stop_halfway("pie");
    REQUIRE(read_status(root).busy == "rebase");
    check(give_up_started(root));
    CHECK_FALSE(pull_branch(root).good);
    shops.sell("both pies");
    check(finish_started(root));
    CHECK(read_status(root).busy.empty());
    CHECK(shops.marks.all() == std::vector<std::string>{});
}

TEST_CASE("starting with Git runs nothing that somebody left in a half .git") {
    const Sandbox box;
    const Marks marks(box);
    const std::string root = (box.path / "shop").string();
    put_hook(root, "reference-transaction", marks.command("a hook"));
    box.write(root + "/.git/config", "[hook \"cake\"]\n\tevent = reference-transaction\n\tcommand = " + marks.command("a line") + "\n");
    check(make_repository(root));
    CHECK(marks.all() == std::vector<std::string>{});
    CHECK(own_programs(root).any()); // but the first commit asks
}
