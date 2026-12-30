// Ending what was started in a terminal: commits that are picked or taken back,
// a merge, a rebase.
#include "git/changes_state.hpp"
#include "git/read_status.hpp"
#include "git/work.hpp"
#include "open_folder.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

// Two commits wait in the branch cake, and one in the branch pie. "Sell cake" and
// "Sell pie" change the same line as the last commit in main.
std::string shop(const Sandbox& box) {
    const std::string root = box.repository("shop");
    Sandbox::write(root + "/prices.py", "bread = 1\n");
    Sandbox::commit_all(root, "Start");
    Sandbox::git(root, {"switch", "--quiet", "--create", "pie"});
    Sandbox::write(root + "/prices.py", "pie = 5\n");
    Sandbox::commit_all(root, "Sell pie");
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake", "main"});
    Sandbox::write(root + "/prices.py", "cake = 10\n");
    Sandbox::commit_all(root, "Sell cake");
    Sandbox::write(root + "/layers.py", "layers = 3\n");
    Sandbox::commit_all(root, "Count the layers");
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/prices.py", "bread = 2\n");
    Sandbox::commit_all(root, "Raise the price");
    return root;
}

std::string sentences(const std::string& root) { return Sandbox::git(root, {"log", "--format=%s"}); }

void check_done(const Outcome& outcome, const std::string& root) {
    INFO(outcome.words);
    CHECK(outcome.good);
    CHECK(read_status(root).busy.empty());
}

} // namespace

TEST_CASE("when several commits are picked in one go, the others follow the one that stopped") {
    const Sandbox box;
    const std::string root = shop(box);
    CHECK(Sandbox::attempt(root, {"cherry-pick", "cake~1", "cake"}).code != 0);
    REQUIRE(read_status(root).busy == "cherry-pick");
    Sandbox::write(root + "/prices.py", "bread = 2\ncake = 10\n");
    const Outcome outcome = commit_files(root, "Sell cake too", {});
    check_done(outcome, root);
    CHECK(outcome.words == "All commits are saved");
    CHECK(sentences(root) == "Count the layers\nSell cake too\nRaise the price\nStart\n");
    CHECK(Sandbox::read(root + "/layers.py") == "layers = 3\n");
}

TEST_CASE("the next picked commit can stop too, and says so") {
    const Sandbox box;
    const std::string root = shop(box);
    CHECK(Sandbox::attempt(root, {"cherry-pick", "cake~1", "pie"}).code != 0);
    Sandbox::write(root + "/prices.py", "bread = 2\ncake = 10\n");
    const Outcome first = commit_files(root, "Sell cake too", {});
    CHECK_FALSE(first.good);
    CHECK(first.words == "The next commit has places in conflict too. Open the files, choose what stays, then press the button.");
    CHECK(read_status(root).proposed_message == "Sell pie");
    Sandbox::write(root + "/prices.py", "bread = 2\ncake = 10\npie = 5\n");
    check_done(commit_files(root, "Sell pie too", {}), root);
    CHECK(sentences(root) == "Sell pie too\nSell cake too\nRaise the price\nStart\n");
}

TEST_CASE("commits that nobody finished picking long ago stay out of a later one") {
    const Sandbox box;
    const std::string root = shop(box);
    CHECK(Sandbox::attempt(root, {"cherry-pick", "cake~1", "cake"}).code != 0);
    Sandbox::git(root, {"reset", "--quiet", "--hard"});
    CHECK(Sandbox::attempt(root, {"cherry-pick", "pie"}).code != 0);
    SUBCASE("finished") {
        Sandbox::write(root + "/prices.py", "bread = 2\npie = 5\n");
        const Outcome outcome = commit_files(root, "Sell pie too", {});
        check_done(outcome, root);
        CHECK(outcome.words == "Commit saved");
        CHECK(sentences(root) == "Sell pie too\nRaise the price\nStart\n");
    }
    SUBCASE("given up") {
        check_done(give_up_started(root), root);
        CHECK(sentences(root) == "Raise the price\nStart\n");
        CHECK(Sandbox::read(root + "/prices.py") == "bread = 2\n");
    }
}

TEST_CASE("solving a conflict may leave nothing to commit") {
    const Sandbox box;
    const std::string root = shop(box);
    std::string kept = "bread = 2\n";
    SUBCASE("of a picked commit") { CHECK(Sandbox::attempt(root, {"cherry-pick", "cake~1"}).code != 0); }
    SUBCASE("of a commit that is taken back") {
        kept = "bread = 3\n";
        Sandbox::write(root + "/prices.py", kept);
        Sandbox::commit_all(root, "Raise it again");
        CHECK(Sandbox::attempt(root, {"revert", "--no-edit", "HEAD~1"}).code != 0);
        REQUIRE(read_status(root).busy == "revert");
    }
    const std::string before = sentences(root);
    Sandbox::write(root + "/prices.py", kept);
    Sandbox::write(root + "/note.txt", "not part of it\n");
    const Outcome outcome = commit_files(root, "Whatever", {});
    check_done(outcome, root);
    CHECK(outcome.words == "Nothing was left to commit. Everything is finished here.");
    CHECK(sentences(root) == before);
    CHECK(Sandbox::read(root + "/note.txt") == "not part of it\n");
}

TEST_CASE("a new file in the way of the next commit is named, and nothing of it is lost") {
    const Sandbox box;
    const std::string root = shop(box);
    const std::string words = "layers.py is new here, and the next commit brings a file with the same name. Move yours to another place first.";
    Outcome stopped;
    SUBCASE("of a rebase") {
        Sandbox::git(root, {"switch", "--quiet", "cake"});
        CHECK(Sandbox::attempt(root, {"rebase", "main"}).code != 0);
        Sandbox::write(root + "/prices.py", "bread = 2\ncake = 10\n");
        Sandbox::write(root + "/layers.py", "mine\n");
        stopped = finish_started(root);
        CHECK(stopped.words == words);
        CHECK(Sandbox::read(root + "/layers.py") == "mine\n");
        fs::remove(root + "/layers.py");
        check_done(finish_started(root), root);
        CHECK(sentences(root) == "Count the layers\nSell cake\nRaise the price\nStart\n");
    }
    SUBCASE("of several picked ones") {
        CHECK(Sandbox::attempt(root, {"cherry-pick", "cake~1", "cake"}).code != 0);
        Sandbox::write(root + "/prices.py", "bread = 2\ncake = 10\n");
        Sandbox::write(root + "/layers.py", "mine\n");
        stopped = commit_files(root, "Sell cake", {});
        const std::string left = Sandbox::git(root, {"log", "-1", "--format=%h", "cake"}).substr(0, 7);
        CHECK(stopped.words == words + " Then run git cherry-pick " + left + " in the terminal.");
        CHECK(Sandbox::read(root + "/layers.py") == "mine\n");
        fs::remove(root + "/layers.py");
        Sandbox::git(root, {"cherry-pick", left});
        CHECK(sentences(root) == "Count the layers\nSell cake\nRaise the price\nStart\n");
    }
    CHECK_FALSE(stopped.good);
}

TEST_CASE("only numbers of commits get into the command that is shown") {
    const Sandbox box;
    const std::string root = shop(box);
    CHECK(Sandbox::attempt(root, {"cherry-pick", "cake~1", "cake"}).code != 0);
    Sandbox::write(root + "/prices.py", "bread = 2\ncake = 10\n");
    // A folder can come from anywhere, with its list prepared.
    const std::string list = root + "/.git/sequencer/todo";
    Sandbox::write(list, Sandbox::read(list) + "pick $(touch${IFS}oven) Sell nothing\n");
    const Outcome stopped = commit_files(root, "Sell cake", {});
    CHECK_FALSE(stopped.good);
    const std::string left = Sandbox::git(root, {"log", "-1", "--format=%h", "cake"}).substr(0, 7);
    CHECK(stopped.words.ends_with(" Then run git cherry-pick " + left + " in the terminal."));
}

TEST_CASE("a merge without any change left is a commit all the same") {
    const Sandbox box;
    const std::string root = shop(box);
    CHECK(Sandbox::attempt(root, {"merge", "pie"}).code != 0);
    Sandbox::write(root + "/prices.py", "bread = 2\n");
    check_done(commit_files(root, "Leave out the pie", {}), root);
    CHECK(Sandbox::git(root, {"log", "-1", "--format=%s"}) == "Leave out the pie\n");
    CHECK(Sandbox::git(root, {"branch", "--no-merged"}) == "  cake\n");
}

TEST_CASE("the arrow keys rest while a merge has no changed file to walk to") {
    const Sandbox box;
    const std::string root = shop(box);
    CHECK(Sandbox::attempt(root, {"merge", "pie"}).code != 0);
    Sandbox::write(root + "/prices.py", "bread = 2\n");
    Sandbox::git(root, {"add", "prices.py"});
    OpenFolder open(root);
    if (!open.stage.works()) return;
    REQUIRE_MESSAGE(open.stage.shows("Finish the merge"), open.stage.words());
    open.changes.focus_message();
    open.stage.draw();
    REQUIRE(open.stage.keyboard() == kMessageField);
    open.stage.press('A', keys::kCtrl);
    open.stage.press(keys::kBackspace);
    REQUIRE_MESSAGE(open.stage.shows("What did you change?"), open.stage.words());
    open.stage.press(keys::kDown);
    open.stage.press(keys::kUp);
    CHECK(open.stage.keyboard() == kMessageField);
}

TEST_CASE("a check of the project can refuse the end of a merge, and its words are shown") {
    const Sandbox box;
    const std::string root = shop(box);
    CHECK(Sandbox::attempt(root, {"merge", "pie"}).code != 0);
    Sandbox::write(root + "/prices.py", "bread = 2\npie = 5\n");
    const std::string hook = root + "/.git/hooks/pre-commit";
    Sandbox::write(hook, "#!/bin/sh\necho 'prices.py has no tests' >&2\nexit 1\n");
    fs::permissions(hook, fs::perms::owner_all);
    const Outcome refused = commit_files(root, "Join", {});
    CHECK_FALSE(refused.good);
    CHECK(refused.words == "A check of this project stopped the commit. It says: prices.py has no tests");
    CHECK(read_status(root).busy == "merge");
    fs::remove(hook);
    check_done(commit_files(root, "Join", {}), root);
}

TEST_CASE("going on with a rebase leaves new files where they are") {
    const Sandbox box;
    const std::string root = shop(box);
    Sandbox::git(root, {"switch", "--quiet", "cake"});
    CHECK(Sandbox::attempt(root, {"rebase", "main"}).code != 0);
    Sandbox::write(root + "/prices.py", "bread = 2\ncake = 10\n");
    Sandbox::write(root + "/note.txt", "only for me\n");
    check_done(finish_started(root), root);
    CHECK(sentences(root) == "Count the layers\nSell cake\nRaise the price\nStart\n");
    const Status after = read_status(root);
    REQUIRE(after.files.size() == 1);
    CHECK(after.files[0].path == root + "/note.txt");
}

TEST_CASE("a file Git knows only by name goes along with what is finished") {
    const Sandbox box;
    const std::string root = shop(box);
    std::string how = "merge";
    SUBCASE("a merge") {}
    SUBCASE("a rebase") { how = "rebase"; }
    CHECK(Sandbox::attempt(root, {how, "pie"}).code != 0);
    Sandbox::write(root + "/prices.py", "bread = 2\npie = 5\n");
    Sandbox::write(root + "/note.txt", "a new page\n");
    Sandbox::git(root, {"add", "--intent-to-add", "note.txt"});
    const Status status = read_status(root);
    const auto note = std::find_if(status.files.begin(), status.files.end(), [&root](const FileChange& change) { return change.path == root + "/note.txt"; });
    REQUIRE(note != status.files.end());
    CHECK(note->prepared);
    check_done(how == "merge" ? commit_files(root, "Join", {}) : finish_started(root), root);
    CHECK(Sandbox::git(root, {"show", "HEAD:note.txt"}) == "a new page\n");
}

TEST_CASE("the list says what was started, and the question what giving up takes away") {
    const Sandbox box;
    const std::string root = shop(box);
    std::string started;
    std::string typed;
    SUBCASE("a merge") {
        CHECK(Sandbox::attempt(root, {"merge", "pie"}).code != 0);
        started = "A merge is not finished.";
        typed = "What you typed into the files of the merge goes to the trash.";
    }
    SUBCASE("a rebase") {
        CHECK(Sandbox::attempt(root, {"rebase", "pie"}).code != 0);
        started = "Your commits are being moved on top of newer ones.";
        typed = "What you typed since then goes to the trash.";
    }
    SUBCASE("a picked commit") {
        CHECK(Sandbox::attempt(root, {"cherry-pick", "pie"}).code != 0);
        started = "A commit is being copied to this branch.";
        typed = "What you typed into the files of that commit goes to the trash.";
    }
    SUBCASE("a commit that is taken back") {
        Sandbox::write(root + "/prices.py", "bread = 3\n");
        Sandbox::commit_all(root, "Raise it again");
        CHECK(Sandbox::attempt(root, {"revert", "--no-edit", "HEAD~1"}).code != 0);
        started = "A commit is being taken back.";
        typed = "What you typed into the files of that commit goes to the trash.";
    }
    OpenFolder open(root, 560, 700);
    if (!open.stage.works()) return;
    CHECK(open.stage.shows(started));
    open.stage.click("Give up");
    CHECK(open.stage.shows(typed));
    open.stage.press(keys::kEnter);
    open.rest();
    CHECK(open.stage.shows("Everything is as it was before."));
    CHECK(read_status(root).busy.empty());
}

TEST_CASE("where the typed lines went is said, also when commits wait for a push") {
    const Sandbox box;
    const std::string root = shop(box);
    Sandbox::git(box.path, {"init", "--quiet", "--bare", "server.git"});
    Sandbox::git(root, {"remote", "add", "origin", (box.path / "server.git").string()});
    CHECK(Sandbox::attempt(root, {"merge", "pie"}).code != 0);
    Sandbox::write(root + "/prices.py", "half solved\n");
    OpenFolder open(root, 560, 700);
    if (!open.stage.works()) return;
    open.stage.click("Give up");
    open.stage.press(keys::kEnter);
    open.rest();
    CHECK(open.stage.shows("Your version of prices.py is in the trash."));
    CHECK(open.stage.shows("2 commits are only on this computer."));
}
